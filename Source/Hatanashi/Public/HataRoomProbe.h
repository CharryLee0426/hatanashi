#pragma once
// Takes pictures of the rooms, measures frame times and records what a capsule can reach, all in the running game:
// -HataRoomShots=<list written by build_rooms.py --shots, or by validate_rooms.py --engine or --cover>. For a test, an entry of the list
// may also hold "run": console commands, and "hide": words; see FShot.
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HataRoomProbe.generated.h"

class ACameraActor;
class USceneComponent;

UCLASS()
class HATANASHI_API UHataRoomProbe : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	struct FShot
	{
		FString Map, Name;
		FVector Eye = FVector::ZeroVector;
		FRotator Aim = FRotator::ZeroRotator;
		float Fov = 90.0f;
		bool bMeasure = false, bCheck = false;
		TArray<FTransform> Bodies;     // the first one is the hero, the others stand in for enemies
		TArray<FString> Who;           // for every body the mesh it wears instead (the fifth value of a body, "SK_attendant"); empty: the stand-in
		TArray<FString> Run;           // optional "run": console commands before this picture; they stay in force
		TArray<FString> Hide;          // optional "hide": components whose "<actor label>.<name>" holds one of these words are left out of this picture
	};
	enum class EStep : uint8 { Open, Settle, Measure, Picture, Wait };

	bool ReadList(const FString& File);
	bool Tick(float DeltaSeconds);
	void Place(const FShot& Shot);
	bool RecordWalk(const FShot& Shot) const;
	bool RecordCover(const FShot& Shot) const;
	void Next(const FShot& Done, double Now);
	void Finish(int32 Code);

	TArray<FShot> Shots;
	FString OutputFolder;
	FTSTicker::FDelegateHandle Ticker;
	TWeakObjectPtr<ACameraActor> Camera;
	TArray<TWeakObjectPtr<AActor>> StandIns;
	TArray<TWeakObjectPtr<USceneComponent>> Hidden;
	int32 Current = 0;
	int32 Frames = 0;
	EStep Step = EStep::Open;
	double StepBegan = 0.0;
	TArray<double> FrameMs, GpuMs;
};
