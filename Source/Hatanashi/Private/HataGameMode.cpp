#include "HataGameMode.h"
#include "HataCharacter.h"
#include "HataFlow.h"
#include "HataMarker.h"
#include "HataSmoke.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	constexpr int32 MaxSmokePictures = 30;
}

AHataGameMode::AHataGameMode()
{
	DefaultPawnClass = AHataCharacter::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
}

AActor* AHataGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	for (TActorIterator<AHataMarker> It(GetWorld()); It; ++It)
	{
		if (It->Kind == EHataMarker::PlayerStart)
		{
			return *It;
		}
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void AHataGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UHataFlow* Flow = bFlow ? GetGameInstance()->GetSubsystem<UHataFlow>() : nullptr;
	const APlayerController* Owner = GetWorld()->GetFirstPlayerController();
	AHataCharacter* Hero = Owner ? Cast<AHataCharacter>(Owner->GetPawn()) : nullptr;
	if (!Flow || !Hero)
	{
		return;
	}
	if (!bFlowStarted)
	{
		bFlowStarted = true;
		Flow->WorldReady(*GetWorld(), *Hero);
	}
	Flow->Tick(DeltaSeconds);
}

void AHataGameMode::StartPlay()
{
	Super::StartPlay();
	bFlow = UHataFlow::Wanted();
	if (bFlow)
	{
		// Every map comes out of the dark, the first one too. UHataFlow decides when.
		GetGameInstance()->GetSubsystem<UHataScreens>()->Fade(true, 0.0f, {});
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("HataSmoke")))
	{
		// The first pictures may be empty while shaders are still being prepared, so keep asking once a second.
		UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &AHataGameMode::JudgeSmokePicture);
		GetWorldTimerManager().SetTimer(SmokeTimer, this, &AHataGameMode::AskForSmokePicture, 1.0f, true, 3.0f);
	}
}

void AHataGameMode::AskForSmokePicture()
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Cast<AHataCharacter>(Player->GetPawn()))
	{
		SmokeProblem = TEXT("the player character did not spawn");
		FinishSmokeTest();
	}
	else if (FMath::Abs(FRotator::NormalizeAxis(Player->GetControlRotation().Pitch)) > 80.0)
	{
		SmokeProblem = TEXT("the camera points straight up or down although nobody played");
		FinishSmokeTest();
	}
	else if (++SmokePicturesAsked > MaxSmokePictures)
	{
		FinishSmokeTest();
	}
	else
	{
		FScreenshotRequest::RequestScreenshot(false, false);
	}
}

void AHataGameMode::JudgeSmokePicture(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	// FColor holds blue, green, red and alpha in this order on little-endian machines, which is what Shrink reads.
	const bool bComplete = Width > 0 && Height > 0 && static_cast<int64>(Pixels.Num()) == static_cast<int64>(Width) * Height;
	const hata::smoke::Picture Picture = hata::smoke::Shrink(bComplete ? reinterpret_cast<const uint8*>(Pixels.GetData()) : nullptr, Width, Height);
	const hata::Result Result = hata::smoke::CheckPicture(Picture);
	if (Result.ok || SmokePicturesAsked == MaxSmokePictures)
	{
		HataSmoke::SendPicture(Picture);     // also after the last try, so that a failure can be looked at
	}
	SmokeProblem = UTF8_TO_TCHAR(Result.error.c_str());
	if (Result.ok)
	{
		FinishSmokeTest();
	}
}

void AHataGameMode::FinishSmokeTest()
{
	GetWorldTimerManager().ClearTimer(SmokeTimer);
	UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
	HataSmoke::Finish(SmokeProblem.IsEmpty() ? HataSmoke::CheckDataAndSave() : hata::Result::Fail(TCHAR_TO_UTF8(*SmokeProblem)));
}
