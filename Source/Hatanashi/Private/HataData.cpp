#include "HataData.h"
#include "HataFlow.h"
#include "Hatanashi.h"
#include "HataUnits.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	hata::Result ReadDataFile(const FString& Path, const FString& Name, hata::JsonValue& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			return hata::Result::Fail("cannot read " + HataUnits::ToStd(Name));
		}
		const hata::Result Parsed = hata::ParseJson(std::string_view(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())), Out);
		return Parsed.ok ? Parsed : hata::Result::Fail(HataUnits::ToStd(Name) + ": " + Parsed.error);
	}

	TArray<FString> DataRoots()
	{
		TArray<FString> Roots{HataData::Folder()};
#if !UE_BUILD_SHIPPING
		FString Extra;
		if (FParse::Value(FCommandLine::Get(), TEXT("-HataExtraData="), Extra))
		{
			Roots.Add(FPaths::IsRelative(Extra) ? FPaths::ProjectDir() / Extra : Extra);
		}
#endif
		return Roots;
	}

	// The data of a chapter are written before its maps are built. Whoever plays the finished game must not walk from the end of the last
	// chapter onto empty ground, so there a chapter does not exist before every room of it has its map, and none that comes after such a one: he
	// would go past a hole in the story. -HataFinishedOnly shows the same in the editor. The first one is always there: without any chapter there is
	// no game.
	bool FinishedOnly()
	{
#if UE_BUILD_SHIPPING
		return true;
#else
		return FParse::Param(FCommandLine::Get(), TEXT("HataFinishedOnly"));
#endif
	}

	FString TextOf(const hata::JsonValue& Json, const char* Key)
	{
		const hata::JsonValue* Found = Json.Find(Key);
		return Found ? HataUnits::ToText(Found->string) : FString();
	}

	template <class TLeaves>
	void LeaveOut(hata::JsonValue& File, const char* Key, TLeaves Leaves)
	{
		const auto List = std::find_if(File.object.begin(), File.object.end(), [Key](const auto& One) { return One.first == Key; });
		if (List != File.object.end()) { std::erase_if(List->second.array, Leaves); }
	}

	void LeaveOutUnfinished(std::vector<hata::JsonValue>& Files)
	{
		TArray<FString> Gone;
		bool bFirst = true;
		for (hata::JsonValue& File : Files)
		{
			LeaveOut(File, "chapters", [&](const hata::JsonValue& Chapter)
			{
				const TArray<FString> Missing = HataData::RoomsWithoutMap(Chapter);
				const bool bLeave = !bFirst && (!Missing.IsEmpty() || !Gone.IsEmpty());
				bFirst = false;
				if (bLeave)
				{
					Gone.Add(TextOf(Chapter, "id"));
					UE_LOG(LogHata, Display, TEXT("%s is left out, %d of its rooms have no map yet%s%s"), *Gone.Last(), Missing.Num(), Missing.IsEmpty() ? TEXT(", but a chapter before it is left out") : TEXT(": "), *FString::Join(Missing, TEXT(", ")));
				}
				return bLeave;
			});
		}
	}
}

TArray<FString> HataData::RoomsWithoutMap(const hata::JsonValue& Chapter)
{
	TArray<FString> Out;
	const hata::JsonValue* Rooms = Chapter.Find("rooms");
	for (size_t i = 0; Rooms && i < Rooms->array.size(); ++i) { Out.Add(TextOf(Rooms->array[i], "id")); }
	const FString Grants = TextOf(Chapter, "promotesTo");
	if (Grants.IsEmpty() || Grants == TextOf(Chapter, "startRank"))      // as hata::IsLast has it
	{
		for (const std::string& Id : hata::EndingRooms()) { Out.Add(HataUnits::ToText(Id)); }
	}
	Out.RemoveAll([](const FString& Id) { return !UHataFlow::MapOf(Id).IsEmpty(); });
	return Out;
}

void HataData::LeaveOutStrays(std::vector<hata::JsonValue>& Files)
{
	TSet<FString> There, Gone;
	for (const hata::JsonValue& File : Files)
	{
		const hata::JsonValue* Chapters = File.Find("chapters");
		for (size_t i = 0; Chapters && i < Chapters->array.size(); ++i) { There.Add(TextOf(Chapters->array[i], "id")); }
	}
	for (hata::JsonValue& File : Files)
	{
		LeaveOut(File, "boons", [&There, &Gone](const hata::JsonValue& Boon)
		{
			const FString From = TextOf(Boon, "fromChapterId");
			const bool bLeave = !From.IsEmpty() && !There.Contains(From);
			if (bLeave) { Gone.Add(From); }
			return bLeave;
		});
	}
	for (const FString& Chapter : Gone) { UE_LOG(LogHata, Display, TEXT("the boons of %s are left out, the data have no such chapter"), *Chapter); }
}

FString HataData::Folder() { return FPaths::ProjectContentDir() / TEXT("Data"); }

hata::Result HataData::Read(const FString& Relative, hata::JsonValue& Out) { return ReadDataFile(Folder() / Relative, Relative, Out); }

hata::Result HataData::ForEach(const TCHAR* Below, TFunctionRef<hata::Result(const hata::JsonValue&)> Use, bool bNeeded)
{
	TSet<FString> Seen;                          // a file of the second folder gives way to the real one of the same name
	for (const FString& Root : DataRoots())
	{
		TArray<FString> Names;
		IFileManager::Get().FindFiles(Names, *(Root / Below / TEXT("*.json")), true, false);
		Names.Sort();
		for (const FString& Name : Names)
		{
			const FString Relative = FString(Below) / Name;
			bool bThere = false;
			Seen.Add(Name, &bThere);
			if (bThere)
			{
				continue;
			}
			hata::JsonValue Json;
			hata::Result Result = ReadDataFile(Root / Relative, Relative, Json);
			if (!Result.ok)
			{
				return Result;
			}
			Result = Use(Json);
			if (!Result.ok)
			{
				return hata::Result::Fail(HataUnits::ToStd(Relative) + ": " + Result.error);
			}
		}
	}
	return Seen.Num() || !bNeeded ? hata::Result{} : hata::Result::Fail("no data files in " + HataUnits::ToStd(Below));
}

hata::Result HataData::ReadRun(const hata::RunCatalog& Catalog, hata::RunContent& Out)
{
	std::vector<hata::JsonValue> Files;
	const hata::Result Result = ForEach(TEXT("run"), [&Files](const hata::JsonValue& Json)
	{
		Files.push_back(Json);
		return hata::Result{};
	});
	if (FinishedOnly())
	{
		LeaveOutUnfinished(Files);
	}
	LeaveOutStrays(Files);
	return Result.ok ? hata::LoadRunContent(Files, Catalog, Out) : Result;
}
