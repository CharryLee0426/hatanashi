#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Hata/Combat.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HataViewCheck.generated.h"

class AHataCharacter;

// Whether the player sees whom he fights, and the same fight once more for another camera. Together with -HataAutoplay=... -HataAutoplayFast:
//   -HataViewCheck=<name>   for every picture of a fight in which he is locked on: how much of the other one's chest the hero hides, what he carries on his
//                           back or somebody else, and whether it is in the picture at all; and what that costs: how steeply the camera looks down, how far
//                           a wall presses it in, and how many of the others stand outside the picture, or strike from there. One line for each room in the
//                           log, HATA_VIEW, and one for each picture in Saved/HataView/<name>.csv; Tools/QA/compare_views.py puts two of those files side by side
//   -HataViewKeep=<file>    writes down what he does in every step of the rules, as the rules get it, and whom he is locked on to
//   -HataViewPlay=<file>    gives them that instead of what the keys say. A new camera then looks at the very same fight; without this it would become
//                           another one, because a pushed stick means a direction of the camera
//   -HataViewShots=12:450-500+20:225-290   with a screen: a picture of each of these steps, arena:from-to as in the other file, in Saved/HataView/<name>.
//                           Nothing else is drawn, so it takes no longer than without
// Another camera is one with other numbers: -ini:Game:[/Script/Hatanashi.HataCharacter]:LockNearSide=0,... (the camera before 2026-12-25 is LockNearFrom,
// LockNearSide, LockNearHeight and LockNearArm all 0). With -HataAutoplayLooks the program that plays keeps turning the view at the man he is
// locked on to, as somebody does who does not trust the camera; it did so in every film up to chapter 4. When its device is the mouse that needs a screen:
// with -nullrhi a mouse does nothing. With -HataAutoplayLocks it locks on in every fight and not only to a boss who stands alone.
UCLASS()
class UHataViewCheck : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UHataViewCheck* Of(const AActor& Who);
	// Whether the world has to be drawn now: a picture is due soon, and the eyes need some seconds to get used to the light.
	static bool Draws(const UGameInstance& Game);
	// AHataCharacter::Feed, with what it is about to hand to the rules.
	void Pass(AHataCharacter& Hero, const hata::CombatWorld& World, hata::Vec2& Push, hata::Vec2& Aim);

private:
	// One step of the arena. Pressed: the kinds and moves of the buttons that went down.
	struct FStep
	{
		int32 Locked = -1;
		hata::Vec2 Push, Aim, At;
		bool bGuard = false, bBrace = false, bPlant = false;
		TArray<TPair<int32, std::string>> Pressed;
	};
	struct FRoom { int32 Pictures = 0, Hidden = 0, Banner = 0, Outside = 0, Near = 0, NearHidden = 0, Broken = 0, BrokenHidden = 0, Men = 0, MenOut = 0, Blows = 0, BlowsOut = 0; };      // Men: the other enemies, added up over the pictures; Blows: those of them who are about to strike

	struct FShots { int32 Arena; int64 From, To; };

	bool Look(float DeltaSeconds);
	void Read(const FString& File);
	void Keep(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	bool Due(int64 Sooner) const { return Shots.ContainsByPredicate([&](const FShots& One) { return One.Arena == Arenas && Steps >= One.From - Sooner && Steps <= One.To; }); }

	FTSTicker::FDelegateHandle Ticker;
	FDelegateHandle Begins;
	FString Name, Kept;                                          // of this check, and the file for the tape
	TMap<int64, FStep> Tape;
	TArray<FString> Written, Pictures;
	TMap<FString, FRoom> Rooms;
	TArray<FShots> Shots;
	TWeakObjectPtr<const UObject> Arena;                         // the last one whose steps were counted
	int64 Steps = 0, Looked = -1;
	int32 Arenas = 0, Frame = 0, Lost = 0;                       // Lost: the arena in which he no longer stands where he stood
	bool bPlays = false;
	hata::FighterId Before = -1;                                 // whom he was locked on to in the last picture, and what the camera did there
	FVector Eye = FVector::ZeroVector, Way = FVector::ForwardVector;
	double Off = 0.0;
};
