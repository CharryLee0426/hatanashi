// Whose side a man is on, as far as one sees it. Higaki's men wear a red hat; whoever comes over to the player strikes it off and has a white cord round his
// head, and that is all by which the two can be told apart from behind (ART.md, chapter 4). It changes in the middle of the answer that he gives when he turns
// round, ARCHITECTURE 13.1, and what he does before that is here as well: he sits, he lets himself down, he gets up. And whom each of them has before him.
#include "HataFighterVisual.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "HataFighter.h"
#include "HataUnits.h"
#include "Hata/Combat.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const TCHAR* const RedHat = TEXT("SM_RedHat_A");
	const TCHAR* const WhiteCord = TEXT("SM_WhiteCord_A");
	const TCHAR* const ManSits = TEXT("man_sits");           // CombatWorld::Seated
	const TCHAR* const ManRises = TEXT("man_rises");
	const TCHAR* const ManTurns = TEXT("man_turns");
	constexpr float HatLeaves = 10.0f;                       // the frame of soldier_answer in which it does, HAT_OFF in SourceArt/scripts/anim_moves_field.py
	constexpr float HatGoesOn = 17.0f, HatBackwards = 0.75f; // and to put it on again: that clip backwards from this frame, so many frames in a tick
	constexpr float SinksIn = 1.1f;                          // frames of soldier_rise in a tick, backwards: he sits down
	constexpr double HatRim = 5.0;                           // centimetres from the origin of its mesh, the bone of the head, up to its rim
	constexpr double HatAside = 78.0, HatAhead = 22.0;       // where it lands: to his left, where the hand has sent it
	constexpr float HatHop = 8.0f;                           // ticks of the small bounce at the end
	constexpr float RivalEvery = 12.0f;                        // ticks between two looks at who is nearest
	constexpr double RivalFar = 2500.0;                        // centimetres
	constexpr double RivalHero = 150.0;                        // the player counts as nearer by this much

	bool DressFoeOf(const AHataFighter& One)
	{
		return !One.bNoFoe && (One.DefId.StartsWith(TEXT("enemy_")) || One.DefId.StartsWith(TEXT("boss_")));
	}
}

// Asked before he is posed, and after the state of this tick has been read.
void UHataFighterVisual::Dress(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks)
{
	const bool bRising = Fighter.rising > 0, bNews = bFresh || MechanicState != LastState;
	bFriend = !bPlayer && !bCivilian && (bRising ? Fighter.risesFor : Fighter.team) == hata::Team::Player;
	bAside = Fighter.out;
	LookForRival(Ticks);
	if (bNews)
	{
		bSinks = !bFresh && MechanicState == ManSits && LastState != ManRises;
		bStoodUp = !bFresh && MechanicState == ManRises && LastState == ManTurns;       // he has not sat down again when he is called back in the middle of it
	}
	if (!Kit || !Row.Wear.Contains(RedHat))
	{
		return;
	}
	const bool bWas = bBare, bAnswers = MechanicState == ManTurns && Named;
	bBare = bFresh ? Fighter.team == hata::Team::Player : bBare;
	bSwaps = bNews ? bAnswers && bBare != bFriend : bSwaps;
	// He already gets up in the step in which his state still says that he sits: not yet, or the hat would be gone without having flown.
	const bool bWaits = MechanicState == ManRises || (MechanicState == ManSits && bRising) || (bAnswers && StateAge < (bFriend ? HatLeaves : (HatGoesOn - HatLeaves) / HatBackwards));
	bBare = bWaits ? bBare : bFriend;
	if (LostHat && !bFresh && bBare != bWas)
	{
		const UStaticMeshComponent* Hat = Kit->Seen(RedHat);
		if (bBare && Hat && bAnswers)
		{
			HatFrom = Hat->GetComponentTransform();
			HatAge = 0.0f;
		}
		LostHat->SetVisibility(bBare && Hat && bAnswers);
	}
	Kit->Keeps(RedHat, !bBare);
	Kit->Keeps(WhiteCord, bBare);
	if (LostHat && LostHat->IsVisible() && HatAge < 120.0f)
	{
		DropHat(Ticks);
	}
}

// The ground where something comes to lie, which on the mound of the flag field is not as high as his feet are. Nobody's body counts.
double UHataFighterVisual::FloorUnder(const FVector& Place, double Feet) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataHatFloor), true, GetOwner());
	for (TActorIterator<AHataFighter> It(GetWorld()); It; ++It)
	{
		Query.AddIgnoredActor(*It);
	}
	FHitResult Hit;
	const FVector From(Place.X, Place.Y, Feet + 90.0), To(Place.X, Place.Y, Feet - 160.0);
	return GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Pawn, Query) ? Hit.ImpactPoint.Z : Feet;
}

bool UHataFighterVisual::HatLies() const { return LostHat && LostHat->IsVisible() && HatAge >= 60.0f; }

// It leaves his hand to the left, turns once about itself and comes to rest on its rim.
void UHataFighterVisual::DropHat(float Ticks)
{
	constexpr float Gravity = 981.0f, Upwards = 70.0f;       // cm and seconds
	HatAge += Ticks;
	const FVector Ahead = FRotator(0.0, Yaw, 0.0).Vector(), Aside(Ahead.Y, -Ahead.X, 0.0);
	if (HatAge <= Ticks)
	{
		HatTo = HatFrom.GetLocation() + Aside * HatAside + Ahead * HatAhead;       // where he stands now: he turns while it falls
		HatTo.Z = FloorUnder(HatTo, GetComponentLocation().Z) - HatRim;
	}
	const float Drop = FMath::Max(static_cast<float>(HatFrom.GetLocation().Z - HatTo.Z), 1.0f);
	const float Fall = (Upwards + FMath::Sqrt(Upwards * Upwards + 2.0f * Gravity * Drop)) / Gravity, Since = FMath::Min(HatAge / 60.0f, Fall);
	const float Share = Since / Fall, After = FMath::Clamp((HatAge - Fall * 60.0f) / HatHop, 0.0f, 1.0f);
	FVector At = FMath::Lerp(HatFrom.GetLocation(), HatTo, Share * 0.9f + After * 0.1f);
	At.Z = HatFrom.GetLocation().Z + Upwards * Since - 0.5f * Gravity * Since * Since + 2.5f * 4.0f * After * (1.0f - After);
	// Its own axes are those of the body as it was modelled: upright when nothing tips it. It has tipped once over by the time it is down.
	const FQuat Lies = FRotator(0.0, HatFrom.Rotator().Yaw + 130.0 * Share, 0.0).Quaternion();
	const FQuat Tips(Ahead, FMath::DegreesToRadians(-38.0f * FMath::Sin(Share * UE_PI) + 9.0f * (1.0f - After) * Share));
	LostHat->SetWorldTransform(FTransform(Tips * FQuat::Slerp(HatFrom.GetRotation(), Lies, Share), At, HatFrom.GetScale3D()));
}

// He sits down, he strikes his hat off or puts it on again. What needs nothing but its clip and the time is not here: Says() plays that.
bool UHataFighterVisual::ChangesSides(FChoice& Choice, const FString& MechanicState) const
{
	const FHataAnimClip* Rises = StateClip(ManRises);
	if (!Named || !Rises || bWalking)
	{
		return false;
	}
	const auto Loops = [this](const FHataAnimClip& Clip) { return FMath::Fmod(Clock * Clip.Fps / 60.0f, static_cast<float>(Clip.Frames)); };
	if (MechanicState == ManSits)
	{
		const float Left = Rises->Frames - StateAge * SinksIn;
		const bool bDown = !bSinks || Left <= 0.0f;
		Choice.Clip = bDown ? Named : Rises;
		Choice.Frame = !bDown ? Left : Named->bLoop ? Loops(*Named) : HataAnim::FrameAt(*Named, NamedAge);       // no two of them look round at the same time
		Choice.Serial = bDown ? 0 : 1;
		Choice.Blend = bDown ? 16.0f : 8.0f;
		return true;
	}
	if (MechanicState == ManRises && bStoodUp)
	{
		Choice.Clip = Rises;
		Choice.Frame = Rises->Frames;
		Choice.Serial = 1;
		Choice.Blend = 8.0f;
		return true;
	}
	if (MechanicState != ManTurns)
	{
		return false;
	}
	const float Frame = bFriend ? StateAge : HatGoesOn - StateAge * HatBackwards;
	const bool bOver = !bSwaps || (bFriend ? StateAge >= Named->Frames : Frame <= 0.0f);
	const FHataAnimClip* Ready = bOver ? Own(TEXT("ready")) : nullptr;
	Choice.Clip = Ready ? Ready : Named;
	Choice.Frame = Ready ? Loops(*Ready) : FMath::Clamp(Frame, 0.0f, static_cast<float>(Named->Frames));
	Choice.Serial = Ready || bFriend ? 0 : 1;
	Choice.Blend = Ready ? 14.0f : 6.0f;
	return true;
}

// Whoever fights for the player has Higaki's people before him, and those of them who have one of his friends at their throat look at that one. While there is
// nobody but the player and his enemies this finds nothing, and all is as it was before.
void UHataFighterVisual::LookForRival(float Ticks)
{
	RivalAge += Ticks;
	if (bPlayer || bCivilian || StageFoe.IsValid() || (!bFresh && RivalAge < RivalEvery && bFriend == bRivalOfFriend))
	{
		return;
	}
	RivalAge = 0.0f;
	bRivalOfFriend = bFriend;
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World->GetFirstPlayerController();
	const AActor* Hero = Controller ? Controller->GetPawn() : nullptr;
	double Best = Hero && !bFriend ? FMath::Max(FVector::Dist2D(Hero->GetActorLocation(), GetComponentLocation()) - RivalHero, 0.0) : RivalFar;
	Rival = nullptr;
	for (TActorIterator<AHataFighter> It(World); It; ++It)
	{
		const UHataFighterVisual* One = *It != GetOwner() && !It->IsHidden() ? It->Visual.Get() : nullptr;
		const bool bStands = One && !One->bPlayer && !One->bCivilian && !One->bAside && !One->bFresh && One->LastPhase != hata::Phase::Dead && One->LastPhase != hata::Phase::Down;
		if (!bStands)
		{
			continue;                                         // the player may be further away than RivalFar: no distance stands for "nobody"
		}
		const double Distance = FVector::Dist2D(It->GetActorLocation(), GetComponentLocation());
		if (Distance < FMath::Min(Best, RivalFar) && (bFriend ? !One->bFriend && DressFoeOf(**It) : One->bFriend))
		{
			Best = Distance;
			Rival = *It;
		}
	}
}
