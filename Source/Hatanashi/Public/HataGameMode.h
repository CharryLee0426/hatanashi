#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HataGameMode.generated.h"

// Hands every map to UHataFlow. With -HataSmoke it only takes a picture and checks data and saves.
UCLASS()
class HATANASHI_API AHataGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHataGameMode();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;      // the rooms have markers instead of PlayerStart actors

private:
	// Only used with -HataSmoke: ask the viewport for screenshots until one shows something, then check data and saves.
	void AskForSmokePicture();
	void JudgeSmokePicture(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	void FinishSmokeTest();

	bool bFlow = true;                           // off for tools that open maps to look at them
	bool bFlowStarted = false;
	FTimerHandle SmokeTimer;
	int32 SmokePicturesAsked = 0;
	FString SmokeProblem = TEXT("the viewport returned no picture");     // empty once a picture passed
};
