#include "HataSmoke.h"
#include "Hatanashi.h"
#include "SmokeChecks.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Paths.h"
#include <cstdio>
#include <utility>

namespace
{
	std::string ToUtf8(const FString& Text)
	{
		return std::string(TCHAR_TO_UTF8(*Text));
	}

	bool ReadBytes(const FString& Path, std::string& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			return false;
		}
		Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
		return true;
	}
}

void HataSmoke::Say(const std::string& Line)
{
#if NO_LOGGING
	// Shipping builds compile the log out, so the packaging script reads these lines from standard output.
	std::fputs((Line + "\n").c_str(), stdout);
#else
	UE_LOG(LogHata, Display, TEXT("%s"), UTF8_TO_TCHAR(Line.c_str()));
#endif
}

hata::Result HataSmoke::CheckDataAndSave()
{
	const FString Root = FPaths::ProjectContentDir() / TEXT("Data");
	TArray<FString> Paths;
	IFileManager::Get().FindFilesRecursive(Paths, *Root, TEXT("*.json"), true, false);
	Paths.Sort();

	std::vector<hata::smoke::DataFile> Files;
	for (const FString& Path : Paths)
	{
		FString Relative = Path;
		FPaths::MakePathRelativeTo(Relative, *(Root + TEXT("/")));
		hata::smoke::DataFile File;
		File.path = ToUtf8(Relative);
		if (!ReadBytes(Path, File.text))
		{
			return hata::Result::Fail("cannot read " + File.path);
		}
		Files.push_back(std::move(File));
	}
	hata::Result Result = hata::smoke::CheckData(Files);
	if (!Result.ok)
	{
		return Result;
	}
	UE_LOG(LogHata, Display, TEXT("Smoke test loaded %d data files"), Paths.Num());

	const FString SavePath = FPaths::ProjectSavedDir() / TEXT("HataSmoke.json");
	const std::string Save = hata::smoke::SampleSave();
	const TArrayView64<const uint8> Bytes(reinterpret_cast<const uint8*>(Save.data()), static_cast<int64>(Save.size()));
	if (!FFileHelper::SaveArrayToFile(Bytes, *SavePath))
	{
		return hata::Result::Fail("cannot write " + ToUtf8(SavePath));
	}
	std::string Reloaded;
	const bool bRead = ReadBytes(SavePath, Reloaded);
	IFileManager::Get().Delete(*SavePath);
	return bRead ? hata::smoke::CheckReloadedSave(Reloaded) : hata::Result::Fail("cannot read back " + ToUtf8(SavePath));
}

void HataSmoke::SendPicture(const hata::smoke::Picture& Picture)
{
	for (const std::string& Line : hata::smoke::PictureLines(Picture))
	{
		Say(Line);
	}
}

void HataSmoke::Finish(const hata::Result& Result)
{
	Say(Result.ok ? std::string("HATA_SMOKE PASS") : "HATA_SMOKE FAIL " + Result.error);
#if NO_LOGGING
	std::fflush(stdout);
#else
	GLog->Flush();
#endif
	FPlatformMisc::RequestExitWithStatus(false, Result.ok ? 0 : 1);
}
