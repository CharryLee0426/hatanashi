// Sakichi's banner as far as it belongs to his body: rolled up across his back, in his left hand while he plants it or pulls it out, and nowhere while it
// stands in the field or lies there. The planted one is drawn by the arena; it takes over from the hand on the tick on which the rules have it, and gives
// back on the same tick, so there are never two and never none.
#include "HataFighterVisual.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "HataFeedback.h"
#include "HataUnits.h"
#include "Hata/Combat.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace
{
	const TCHAR* const BannerRolled = TEXT("SM_BannerRolled_A");
	const TCHAR* const BannerOpen = TEXT("SM_SakichiBanner_A");
	constexpr float BannerToHand = 4.0f;                     // ticks: he may stand a step away from the pole when he pulls it out
	constexpr float BannerToBack = 12.0f;                    // ticks: something has kept him from planting it
	constexpr double BannerFoot = 25.0, BannerPivot = 45.0;  // centimetres: the foot of the open pole under its pivot, and the pivot of the rolled one above its foot
	constexpr double BannerLonger = 295.0 / 130.0;           // the open pole against the rolled one
	constexpr double BannerTop = 85.0;                       // centimetres from the pivot of the rolled one
	constexpr double BannerHides = 34.0, BannerClears = 48.0;        // centimetres from it to the line on which the camera sees the man he fights
	constexpr double BannerCloth = 90.0;                     // degrees: the cloth looks to the right of him who has planted it

	// The banner of the field: a pole for three men, and Higaki carries it in his belt.
	const TCHAR* const FieldBanner = TEXT("SM_RoomRedBanner_A");
	const TCHAR* const FieldPlants = TEXT("higaki_plant");
	constexpr float FieldTakes = 26.0f;                      // ticks from the ground to his back: the planting backwards
	constexpr float FieldInHand = 39.0f, FieldInBelt = 11.0f;        // frames of it: the last one with the pole in his hand, and one in which it is in his belt
	constexpr float FieldToHand = 7.0f;                      // ticks: he may stand a step away from it
	constexpr double FieldCloth = -90.0;                     // degrees: the names on it look the way he does
	constexpr float FromHisKnee = 1.7f;                      // frames of the clip in a tick

	// The arena turns the cloth of a banner that stands so that it hides nobody. The hand that pulls it out takes it as it hangs.
	double BannerHangs(const UWorld* World, int32 Prop, double Otherwise)
	{
		const UHataFeedback* Feedback = World ? World->GetSubsystem<UHataFeedback>() : nullptr;
		return Feedback ? Feedback->ClothYaw(Prop, float(Otherwise)) : Otherwise;
	}
}

// The banner of the field is a piece of a room and not of anybody's clothes: whoever fights as Higaki does has it when the rules give it to him.
bool UHataFighterVisual::Wears(const TCHAR* Mesh) const
{
	return Row.Wear.Contains(Mesh) || (Style == TEXT("higaki") && FCString::Strcmp(Mesh, FieldBanner) == 0);
}

void UHataFighterVisual::Carry(const hata::Fighter& Fighter, float Ticks)
{
	using hata::Phase;
	DropAge += Ticks;
	if (!bPlayer || !Kit)
	{
		return;
	}
	const hata::CombatWorld* World = Fighter.def.canPlant ? FightWorld() : nullptr;
	const hata::Prop* Pole = World ? World->BannerOf(Fighter.id) : nullptr;
	if (bPoleStands && !Pole && !bFresh)
	{
		const bool bEnds = (Fighter.phase == Phase::Active || Fighter.phase == Phase::Recovery) && Fighter.moveIndex >= 0 && Fighter.moveIndex < static_cast<int32>(Fighter.def.moves.size());
		if (bEnds && Fighter.plant.landed == Fighter.action.swing && Fighter.def.moves[Fighter.moveIndex].id == Fighter.def.banner.pullMove)
		{
			Kit->From(BannerOpen, PoleAt, BannerToHand);
		}
		else if (!bPoleGiven || World == nullptr || World->Now() < Fighter.plant.back)       // else it was a decoy, and is with him again
		{
			bPoleLies = true;                                 // DESIGN.md, boon_carried_banner: it is on his back again when he can plant it again
			DropAge = !bPoleGiven && Fighter.phase == Phase::Idle ? 0.0f : DropAge;
		}
	}
	bPoleLies &= Fighter.plant.wait > 0;
	bPoleGone = bPutAway && (bPoleGone || (bPoleStands && !Pole));       // it is not on his back from one tick to the next
	if (Pole)
	{
		PoleAt = FTransform(FRotator(0.0, BannerHangs(GetWorld(), Fighter.plant.banner, bPoleStands ? PoleAt.Rotator().Yaw : Yaw + BannerCloth), 0.0), HataUnits::ToWorld(Pole->position, GetComponentLocation().Z));
	}
	bPoleStands = Pole != nullptr;
	bPoleGiven = Pole && Pole->given;
	Kit->Keeps(BannerRolled, (Fighter.def.canPlant || (bPutAway && !bPoleGone)) && !Pole && !bPoleLies);
}

// The rolled one lies behind him, so it can come between the camera and the man he fights. Then it wears copies of its materials that the camera sees through
// (Tools/Editor/banner_sieve.py), and otherwise not: they also have holes where a line of sight only passes near.
void UHataFighterVisual::LetThrough(const FVector& Eye, const FVector* Past)
{
	UStaticMeshComponent* Rolled = Kit ? Kit->Seen(BannerRolled) : nullptr;
	if (!Rolled || !Rolled->GetStaticMesh())
	{
		return;
	}
	const bool bLet = !PoleSieve.IsEmpty() && PoleSieve[0] && Rolled->GetMaterial(0) == PoleSieve[0];
	bool bLets = false;
	if (Past)
	{
		const FTransform& At = Rolled->GetComponentTransform();
		FVector OnLine, OnPole;
		FMath::SegmentDistToSegmentSafe(Eye, *Past, At.TransformPosition(FVector(-BannerPivot, 0.0, 0.0)), At.TransformPosition(FVector(BannerTop, 0.0, 0.0)), OnLine, OnPole);
		bLets = FVector::Dist(OnLine, OnPole) < (bLet ? BannerClears : BannerHides);
	}
	if (PoleSieve.IsEmpty())
	{
		for (const FStaticMaterial& One : Rolled->GetStaticMesh()->GetStaticMaterials())
		{
			const FString Name = TEXT("MI_Room_") + GetNameSafe(One.MaterialInterface).RightChop(3) + TEXT("_Fade"), Package = TEXT("/Game/Hata/Maps/Kit/Materials/") + Name;
			PoleSieve.Add(FPackageName::DoesPackageExist(Package) ? LoadObject<UMaterialInterface>(nullptr, *(Package + TEXT(".") + Name)) : nullptr);
		}
	}
	if (bLets != bLet)
	{
		for (int32 I = 0; I < PoleSieve.Num(); ++I) { Rolled->SetMaterial(I, bLets ? PoleSieve[I].Get() : nullptr); }
	}
}

// A blow meets him while the cloth is already open over his head: the banner that is on his back the next moment comes from there.
void UHataFighterVisual::PutBack(const FHataAnimClip* Next)
{
	const UStaticMeshComponent* Pole = bPlayer && Kit && Next != Shown.Clip ? Kit->Seen(BannerOpen) : nullptr;
	if (Pole && !bPoleStands)
	{
		// The rolled one begins as long as the open one is at the moment, foot on foot, and is drawn in on its way.
		const FTransform At = Pole->GetComponentTransform();
		const double Long = At.GetScale3D().Z * BannerLonger;
		const FVector Up = At.GetUnitAxis(EAxis::Z), Pivot = At.TransformPosition(FVector(0.0, 0.0, -BannerFoot)) + Up * (BannerPivot * Long);
		Kit->From(BannerRolled, FTransform(FRotationMatrix::MakeFromXZ(Up, At.GetUnitAxis(EAxis::X)).ToQuat(), Pivot, FVector(Long, 1.0, 1.0)), BannerToBack);
	}
}

// Nobody draws the banner of the field while it is carried, ARCHITECTURE 13.2: it is a part of him then. He takes it where it stands and has it in his belt
// at the end of FieldTakes ticks; the clip of the planting gives it back to the arena on the tick on which the rules have it.
void UHataFighterVisual::CarryField(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks)
{
	using hata::Phase;
	TakesAge += Ticks;
	SitsAge += Ticks;
	if (!Kit || !Wears(FieldBanner))
	{
		return;
	}
	const hata::CombatWorld* World = FightWorld();
	const hata::FieldState* Field = World ? World->Field() : nullptr;
	const bool bHad = bHasField, bFree = (Fighter.phase == Phase::Idle || Fighter.phase == Phase::Guard) && !Reaction;
	bHasField = Field ? Field->carried && Fighter.health > 0.0f : MechanicState == TEXT("higaki_carry");
	if (bHasField && !bHad && !bFresh)
	{
		TakesAge = 0.0f;
		if (Field)
		{
			Kit->From(FieldBanner, FieldAt, FieldToHand);
		}
	}
	if (Field && !bHasField)
	{
		FieldAt = FTransform(FRotator(0.0, BannerHangs(GetWorld(), Field->prop, Yaw + FieldCloth), 0.0), HataUnits::ToWorld(Field->at, GetComponentLocation().Z));
	}
	Kit->Keeps(FieldBanner, bHasField);
	// "The rest of you, sit down": once, as soon as it stands again and nothing else is to be done.
	if (MechanicState == TEXT("higaki_alone") && !bMenSit && !bHasField && bFree && (!Field || Field->prop != 0))
	{
		bMenSit = true;
		SitsAge = 0.0f;
	}
	const float Never = 1000.0f;                             // a blow ends whatever he was at
	TakesAge = bFree ? TakesAge : Never;
	SitsAge = bFree ? SitsAge : Never;
	RisesAge = bFree ? RisesAge : Never;
}

// He takes the banner out of the ground, he makes his men sit down, he gets up from the knee on which something has put him.
bool UHataFighterVisual::OfHisOwn(FChoice& Choice) const
{
	const auto Shows = [this, &Choice](const TCHAR* Name, float Frame, float Blend)
	{
		const FHataAnimClip* Clip = HataAnim::Find(Name);
		(bWalking ? Choice.Above : Choice.Clip) = Clip;
		(bWalking ? Choice.AboveFrame : Choice.Frame) = Clip ? FMath::Clamp(Frame, 0.0f, static_cast<float>(Clip->Frames)) : 0.0f;
		Choice.Serial = bWalking ? (LastPhase == hata::Phase::Guard ? 2 : 1) : 0;
		Choice.Blend = Blend;
		return Clip != nullptr;
	};
	if (TakesAge < FieldTakes)
	{
		return Shows(FieldPlants, FMath::Lerp(FieldInHand, FieldInBelt, TakesAge / FieldTakes), 6.0f);
	}
	const FHataAnimClip* Sit = SitsAge < 1000.0f ? HataAnim::Find(TEXT("higaki_seat_men")) : nullptr;
	if (Sit && SitsAge < Sit->Frames)
	{
		return Shows(Sit->Name, SitsAge, 9.0f);
	}
	const FHataAnimClip* Knee = RisesAge < 1000.0f && !bWalking && Named == nullptr ? HataAnim::Find(TEXT("higaki_halted")) : nullptr;
	if (Knee && Knee->LoopTo + RisesAge * FromHisKnee < Knee->Frames)
	{
		return Shows(Knee->Name, Knee->LoopTo + RisesAge * FromHisKnee, 6.0f);
	}
	return false;
}
