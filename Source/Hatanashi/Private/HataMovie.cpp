#include "HataMovie.h"
#include "Hatanashi.h"

#include "Async/Async.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogHataMovie, Log, All);

bool UHataMovie::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && FApp::CanEverRender() && FParse::Param(FCommandLine::Get(), TEXT("HataMovie"));
}

void UHataMovie::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("HataMovie"));
	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	IFileManager::Get().MakeDirectory(*Folder, true);
	FCoreDelegates::OnBeginFrame.AddUObject(this, &UHataMovie::BeginFrame);
	UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &UHataMovie::Keep);
	UE_LOG(LogHataMovie, Display, TEXT("HATA_MOVIE START %s"), *Folder);
}

void UHataMovie::Deinitialize()
{
	FCoreDelegates::OnBeginFrame.RemoveAll(this);
	UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
	UE_LOG(LogHataMovie, Display, TEXT("HATA_MOVIE END %d pictures kept, %d asked for"), Kept, Asked);
	Super::Deinitialize();
}

void UHataMovie::BeginFrame()
{
	if (++Frame % 2 == 0)
	{
		++Asked;
		FScreenshotRequest::RequestScreenshot(true);
	}
}

// The unattended player asks for pictures of its own. An extra one of those would make the film a frame longer, which nobody sees.
void UHataMovie::Keep(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (static_cast<int64>(Pixels.Num()) != static_cast<int64>(Width) * Height)
	{
		return;
	}
	const FString File = Folder / FString::Printf(TEXT("%06d.jpg"), Kept++);
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [File, Width, Height, Copy = Pixels]() mutable
	{
		TArray64<uint8> Jpeg;
		if (FImageUtils::CompressImage(Jpeg, TEXT("jpg"), FImageView(Copy.GetData(), Width, Height), 88))
		{
			FFileHelper::SaveArrayToFile(Jpeg, *File);
		}
	});
}
