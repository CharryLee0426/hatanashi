// The catcher's fork fits whoever stands before it. The rules catch a man anywhere within the reach of the thrust, from an arm's length to three
// metres; the clips were made for one distance. So the shaft slides through his fists, as it does with whoever works with a long pole: the iron
// comes to a man's belt and no further, and as long as the fork only looks for him its points stay in front of him.
#include "HataFighterVisual.h"
#include "HataAnimClips.h"
#include "Hata/Combat.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	const TCHAR* const ForkMesh = TEXT("SM_Sasumata_A");
	// Centimetres along its X: the bottom of the U, and its points.
	constexpr double ForkMouth = 122.0, ForkPoints = 145.0;
	constexpr double ForkBelt = 13.0;                        // from the middle of a man to where the iron meets him
	constexpr double ForkShy = 8.0;                          // so far before him the points stay until the thrust comes
	constexpr double ForkLane = 42.0;                        // whoever is further beside the shaft than this is not before it
	// How far it slides: back until the left fist is at the iron, ahead until the right one is at the butt.
	constexpr double ForkBack = -100.0, ForkAhead = 16.0;
	constexpr double ForkYields = 20.0, ForkFollows = 7.0;   // centimetres a tick: out of a man at once, after him at the pace of an arm
	constexpr int32 ForkThrust = 3;                          // frames before the first tick that can hit, in which it already shoots ahead
}

void UHataFighterVisual::GiveWay(const hata::Fighter& Fighter, const FChoice& Choice, bool bHolds, float Ticks)
{
	using hata::Phase;
	if (!Main || !Body || !MainHeld || FCString::Strcmp(MainHeld->Mesh, ForkMesh) != 0 || (Choice.Clip && !HataAnim::HeldIn(*Choice.Clip).IsEmpty()))
	{
		Given = 0.0f;                                        // no fork, or he has planted it beside him and swings the rope
		return;
	}
	double Want = 0.0;
	const bool bUp = Fighter.phase != Phase::Dead && Fighter.phase != Phase::Down && Fighter.phase != Phase::Broken && Fighter.phase != Phase::Stagger;
	if (const AActor* Foe = bUp ? Opponent() : nullptr)
	{
		const FTransform Usual = MainHeld->At * Body->GetSocketTransform(MainHeld->Bone);
		const FVector Along = Usual.GetUnitAxis(EAxis::X), Level = Along.GetSafeNormal2D(), To = Foe->GetActorLocation() - Usual.GetLocation();
		const double Flat = Along.Size2D(), Aside = FMath::Abs(FVector::CrossProduct(Level, To).Z);
		const bool bBefore = ((Foe->GetActorLocation() - GetComponentLocation()) | Level) > 0.0;
		if (Flat > 0.7 && bBefore && (bHolds || Aside < ForkLane))
		{
			const FHataAnimClip* Clip = Choice.Clip;
			const bool bThrusts = bHolds || (Clip && Clip->Active > 0 && Choice.Frame >= Clip->Startup - ForkThrust && Choice.Frame <= Clip->Startup + Clip->Active);
			const double Meets = (To | Level) / Flat - ForkBelt - (bThrusts ? ForkMouth : ForkPoints + ForkShy);
			Want = FMath::Clamp(Meets, ForkBack, bHolds ? ForkAhead : 0.0);
		}
	}
	Given = static_cast<float>(bFresh ? Want : Want < Given ? FMath::Max(Want, Given - ForkYields * Ticks) : FMath::Min(Want, Given + ForkFollows * Ticks));
	FTransform At = MainHeld->At;
	At.AddToTranslation(At.GetRotation().RotateVector(FVector(Given, 0.0, 0.0)));
	Main->SetRelativeTransform(At);
}
