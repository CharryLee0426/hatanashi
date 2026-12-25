// The last chapter, as far as it changes a body. A man who may still be called lies there and breathes, and gets up out of the pose in which he fell; and the lord of the castle has one thing
// less with every part of the last fight: he lays the spear down and never takes it up again, and at last he has nothing but the sword. Which row of Content/Data/bodies he is then says
// "becomes" in the row that he was. Nobody else has any of this, so nothing else is changed by it.
#include "HataFighterVisual.h"
#include "HataAnimBody.h"
#include "HataAnimClips.h"
#include "HataAnimInstance.h"
#include "HataAnimKit.h"
#include "HataBodies.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Hata/Combat.h"
#include "Algo/AnyOf.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace
{
	const TCHAR* const ManLies = TEXT("man_lies");           // CombatWorld::Lies
	const TCHAR* const ManAnswers = TEXT("man_answers");
	const TCHAR* const RisesFront = TEXT("down_rise_");      // and the stance; off his face, where death_front has left him ...
	const TCHAR* const RisesBack = TEXT("down_rise_back_");  // ... and off his back
	const TCHAR* const LastPart = TEXT("last_part");         // in "becomes": he leaps in the last part of the fight. No word of the rules, only of this file
	const TCHAR* const SpearOpens = TEXT("genkei_open");
	const TCHAR* const LaidDown = TEXT("SM_GenkeiSpear_A"), * const HisSword = TEXT("SM_Katana_A");
	constexpr float InTheAir = 7.0f;                         // ticks into that leap: nobody sees a coat come off a man who flies backwards
	constexpr float OneBreath = 138.0f;                      // ticks; he who lies there breathes shallow
	constexpr float RibsRise = 1.5f;                         // centimetres
	constexpr float StirsEvery = 210.0f, StirsFor = 24.0f;   // ticks between two movements of his hand, and how long one is
	constexpr float StirsBy = 9.0f;                          // degrees

	// What keeps him where he stands for as long as the rules say, and is seen instead of a stagger that lasts for two seconds.
	bool KeepsHim(const FString& State)
	{
		return State == SpearOpens || State == TEXT("genkei_pole") || State == TEXT("genkei_beaten") || State == TEXT("genkei_answered");
	}
}

// What the brain says is not all: whoever lies there has no brain, the rules know of him (CombatWorld::Lies). The mound men of chapter 3 get up by themselves and are asked nothing.
FString UHataFighterVisual::KeepState(const hata::Fighter& Fighter, const FString& Told)
{
	if (Fighter.phase == hata::Phase::Down && !Fighter.undying && !Fighter.boss && !bPlayer)
	{
		const hata::CombatWorld* World = FightWorld();
		const std::string_view Lies = World ? World->Lies(Fighter.id) : std::string_view();
		return Lies.empty() ? Told : HataUnits::ToText(std::string(Lies));
	}
	// Open he also is behind his brace and behind the third thrust, and there he has something else to do.
	return Told == SpearOpens && Fighter.phase != hata::Phase::Stagger && Fighter.phase != hata::Phase::Broken ? FString() : Told;
}

const FHataAnimClip* UHataFighterVisual::RisesFrom() const
{
	for (FString Armed = Style; !Armed.IsEmpty(); Armed = HataBodies::BaseOf(Armed))
	{
		if (const FHataAnimClip* Clip = HataAnim::Find((bFromBehind ? RisesFront : RisesBack) + Armed))
		{
			return Side(Clip);
		}
	}
	return nullptr;
}

// He is still down as far as the rules are concerned, or he has something that keeps him.
bool UHataFighterVisual::AsHeIsKept(const hata::Fighter& Fighter, const FString& MechanicState, float Time, FChoice& Choice) const
{
	if (Fighter.phase == hata::Phase::Down && MechanicState == ManAnswers)
	{
		Choice.Clip = RisesFrom();
		Choice.Frame = Choice.Clip ? HataAnim::FrameAt(*Choice.Clip, StateAge) : 0.0f;
		Choice.Blend = 7.0f;
		Choice.Serial = 3;
		return Choice.Clip != nullptr;
	}
	if (Fighter.phase != hata::Phase::Stagger || !Named || Named->Active > 0 || !KeepsHim(MechanicState))
	{
		return false;
	}
	// In, round, and out again just when the rules let him go. The round is as long as it has to be and is gone through whole.
	const float Rate = Named->Fps / 60.0f, In = Named->LoopFrom / Rate, Out = (Named->Frames - Named->LoopTo) / Rate, Length = FMath::Max<float>(Fighter.staggerTicks, 1.0f);
	const float Round = (Named->LoopTo - Named->LoopFrom) / Rate, Middle = Length - In - Out;
	Choice.Clip = Named;
	Choice.Serial = PhaseSerial;
	Choice.Blend = 4.0f;
	Choice.HeadStart = 2.0f;
	if (Named->LoopTo <= Named->LoopFrom || Middle <= 0.0f)
	{
		Choice.Frame = Named->Frames * FMath::Clamp(Time / Length, 0.0f, 1.0f);
	}
	else if (Time < In)
	{
		Choice.Frame = Time * Rate;
	}
	else if (Time > Length - Out)
	{
		Choice.Frame = FMath::Min<float>(Named->LoopTo + (Time - Length + Out) * Rate, Named->Frames);
	}
	else if (Middle < 0.6f * Round)
	{
		Choice.Frame = Named->LoopFrom + FMath::Min(Time - In, Middle - Time + In) * Rate;       // no time for a whole round: some of it, and back
	}
	else
	{
		const float Turns = FMath::Max(FMath::RoundToFloat(Middle / Round), 1.0f);
		Choice.Frame = Named->LoopFrom + FMath::Frac(FMath::Min((Time - In) / Middle, 0.9999f) * Turns) * (Named->LoopTo - Named->LoopFrom);
	}
	return true;
}

// A question that has been answered ends in another way than one that has not: MoveDef::keepsGuard and Action::open.
const FHataAnimClip* UHataFighterVisual::Opened(const hata::Fighter& Fighter, const FHataAnimClip* Clip) const
{
	const FHataAnimClip* Open = Clip && Fighter.phase == hata::Phase::Recovery && Fighter.action.open && !bPlayer ? HataAnim::Find(FString(Clip->Name) + TEXT("_open")) : nullptr;
	return Open ? Open : Clip;
}

// The dead do not breathe. That is all by which the two can be told apart.
void UHataFighterVisual::Breathe(FHataAnimRequest& Request, const FString& MechanicState, float Ticks)
{
	const bool bBreathes = MechanicState == ManLies && Shown.Clip && Shown.Frame >= Shown.Clip->Frames - 2.0f;
	Ribs = FMath::FInterpConstantTo(Ribs, bBreathes ? 1.0f : 0.0f, Ticks, bBreathes ? 0.03f : 0.12f);
	if (Ribs > 0.0f)
	{
		const float Stirs = FMath::Fmod(Clock, StirsEvery) / StirsFor;
		Request.Breath = RibsRise * Ribs * FMath::Square(FMath::Sin(UE_PI * Clock / OneBreath));
		Request.Twitch = StirsBy * Ribs * (Stirs < 1.0f ? FMath::Sin(UE_PI * Stirs) : 0.0f);
	}
}

// Another row in the middle of a fight. The body stays, with whatever it was doing, when both have the same one.
void UHataFighterVisual::Become(const hata::Fighter& Fighter, const FString& MechanicState)
{
	if (Row.Becomes.IsEmpty() || !Body)
	{
		return;
	}
	const FString* Next = Row.Becomes.Find(MechanicState);
	if (!Next && Fighter.phase == hata::Phase::Dodge && Fighter.phaseTick >= InTheAir && LastPhaseOfBoss())
	{
		Next = Row.Becomes.Find(LastPart);
	}
	const FHataBody* Known = Next ? HataBodies::Find(*Next) : nullptr;
	if (!Known || Known->Id == Row.Id)
	{
		return;
	}
	Row = *Known;
	Id = Row.Id;
	Style = Row.Style;
	bool bBorrowed = false;
	USkeletalMesh* Mesh = MeshOf(Row, bBorrowed);
	// Without the clip in which he lays the spear down and draws, it falls, and the sword comes into his hand from where it hangs.
	const FHataAnimClip* Draws = StateClip(MechanicState);
	const bool bUp = Fighter.phase != hata::Phase::Stagger && Fighter.phase != hata::Phase::Broken && Fighter.phase != hata::Phase::Down && Fighter.phase != hata::Phase::Dead;
	const bool bDraws = bUp && Draws && Algo::AnyOf(HataAnim::HeldIn(*Draws), [](const FHataAnimHeld* One) { return FCString::Strcmp(One->Mesh, LaidDown) == 0; });
	const UStaticMeshComponent* Sheathed = !bFresh && !bDraws ? Kit->Seen(HisSword) : nullptr;
	const FTransform HungAt = Sheathed ? Sheathed->GetComponentTransform() : FTransform::Identity;
	const FHataAnimHeld* HungBy = nullptr;
	const bool bHung = Sheathed && !Kit->Grasped(HisSword, HungBy);
	const UStaticMeshComponent* Spear = !bFresh && bDraws ? Kit->Seen(LaidDown) : nullptr;
	const FTransform SpearAt = Spear ? Spear->GetComponentTransform() : FTransform::Identity;
	LetFall(!bFresh && !bDraws ? Kit->LetsFall(LaidDown) : nullptr);
	Disarm();
	if (Mesh && Mesh != Body->GetSkeletalMeshAsset())
	{
		Body->SetSkeletalMeshAsset(Mesh);
		Body->SetRelativeScale3D(FVector(bBorrowed ? Row.Scale : 1.0f));
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Inhabit(*Mesh);
	}
	Arm(Row.Id, bBorrowed);
	Kit->Leaves(LaidDown);
	if (bHung)
	{
		Kit->From(HisSword, HungAt, 9.0f);
	}
	LoadClips(Fighter);
	if (Spear)
	{
		Prepare(Draws);
		Kit->From(LaidDown, SpearAt, 7.0f);                  // one hand holds it now and not two, and it does not jump round for that
	}
	Named = nullptr;                                         // the same state may be another clip now
}

// Whatever he may become is read from disk before the fight begins, and not in the middle of it.
void UHataFighterVisual::Foresee()
{
	TArray<const FHataBody*> Rows{&Row};
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		for (const auto& [State, Next] : Rows[i]->Becomes)
		{
			const FHataBody* Known = HataBodies::Find(Next);
			if (!Known || Rows.ContainsByPredicate([Known](const FHataBody* One) { return One->Id == Known->Id; }))
			{
				continue;
			}
			Rows.Add(Known);
			bool bBorrowed = false;
			Later.AddUnique(MeshOf(*Known, bBorrowed));
			for (const FHataAnimClip& Clip : HataAnim::Clips())
			{
				if (FString(Clip.Name).StartsWith(Known->Style + TEXT("_")) || FString(Clip.Name).StartsWith(TEXT("genkei_")))
				{
					Fetch(Clip);
				}
			}
		}
	}
}
