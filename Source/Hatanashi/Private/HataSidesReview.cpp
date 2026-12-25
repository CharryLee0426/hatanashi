// The men of the field: they sit, get up for whoever has the banner, turn round and strike their hats off, and put them on again when they are called back. That he
// always has either the red hat or the white cord and never both, that it changes in the middle of his answer and not before, that the hat lies on the ground
// afterwards, that he looks at his new enemy when he is in the fight, and that nothing of it jumps. And those who are led on board, who have to walk.
// In the mode "measure" of the workshop; in "fights" sheets of it, -HataAnimOnly=sides.
#include "HataAnimStage.h"
#include "HataAnimClips.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const TCHAR* const SidesHat = TEXT("SM_RedHat_A");
	const TCHAR* const SidesCord = TEXT("SM_WhiteCord_A");
	constexpr double SidesHeadMost = 16.0;                   // centimetres in a tick, as he sees it himself
	constexpr int32 SidesAnswer = 24;                        // CombatWorld::kTurnTicks
}

void AHataAnimReview::Sides(bool bPictures)
{
	struct FMan { const TCHAR* Body; const TCHAR* Like; bool bStands; };
	const FMan Men[] = {{TEXT("enemy_red_swarmer"), TEXT("enemy_ashigaru_swarmer"), false}, {TEXT("enemy_red_wall"), TEXT("enemy_spear_wall"), false}, {TEXT("enemy_red_ladle"), TEXT("enemy_ashigaru_swarmer"), true}};
	if (bPictures)
	{
		BeginSheet(10, FIntPoint(240, 260));
	}
	for (const FMan& Man : Men)
	{
		hata::FighterDef Def = SparringPartner(*DefOf(Man.Like));
		Def.id = HataUnits::ToStd(Man.Body);
		FStage Stage(*this);
		const hata::FighterId Me = Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(SparringPartner(*DefOf(TEXT("enemy_spear_wall"))), hata::Rank::Peasant, hata::Team::Enemy, {-3.0f, 3.0f}, {1.0f, 0.0f});       // his foe, once he has changed sides
		const hata::FighterId Hero = Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {4.0f, -1.0f}, {-1.0f, 0.0f});
		GetWorld()->GetFirstPlayerController()->Possess(Stage.Actors[Hero]);         // whoever is no friend looks at the player
		const auto Told = [&Stage, Me]() { return HataUnits::ToText(std::string(Stage.World.Seated(Me))); };
		// He stands, is told to sit, changes over, is called back, and changes over once more without having sat down.
		constexpr int32 SitsAt = 20, RisesAt = 130, BackAt = 250, AgainAt = 370, Ends = 470;
		FString Wrong, Jumped;
		double Jump = 0.0;
		FVector Before = FVector::ZeroVector;
		int32 Both = 0, None = 0, OffAt = -1, Answered = 0;
		for (int32 T = 0; T < Ends; ++T)
		{
			if (T == SitsAt && !Man.bStands)
			{
				Stage.World.SitDown(Me);
			}
			if (T == RisesAt || T == BackAt || T == AgainAt)
			{
				Stage.World.Rise(Me, T == BackAt ? hata::Team::Enemy : hata::Team::Player);
			}
			Stage.States.Add(Me, Told());
			Stage.Advance();
			const UHataFighterVisual& Visual = Stage.Visual(0);
			const bool bHat = Visual.Thing(SidesHat) != nullptr, bCord = Visual.Thing(SidesCord) != nullptr, bMine = Stage.Get(Me).team == hata::Team::Player;
			Both += bHat && bCord ? 1 : 0;
			None += bHat || bCord ? 0 : 1;
			const FString State = Stage.States.FindRef(Me);
			const FVector Head = FRotator(0.0, Visual.Yaw, 0.0).UnrotateVector(Visual.Body->GetSocketLocation(TEXT("head")) - Stage.Actors[0]->GetActorLocation());
			if (const double Way = T > 0 ? FVector::Dist(Head, Before) : 0.0; Way > Jump)
			{
				Jump = Way;
				Jumped = FString::Printf(TEXT("tick %d, %s"), T, *State);
			}
			Before = Head;
			if (State == TEXT("man_turns") && T < BackAt)
			{
				OffAt = OffAt < 0 && bCord ? Answered : OffAt;
				++Answered;
			}
			const FString Clip = Visual.Shown.Clip ? Visual.Shown.Clip->Name : TEXT("walking");
			const auto Expect = [&Wrong, T](bool bRight, const FString& What) { Wrong = !bRight && Wrong.IsEmpty() ? FString::Printf(TEXT("  tick %d: %s"), T, *What) : Wrong; };
			Expect(State != TEXT("man_rises") || T < 0 || Clip.StartsWith(TEXT("soldier_rise")), Clip + TEXT(" while he gets up"));
			Expect(State != TEXT("man_sits") || T < SitsAt + 60 || Clip.StartsWith(TEXT("soldier_sit")), Clip + TEXT(" while he sits"));
			Expect(!State.IsEmpty() || bCord == bMine, TEXT("he fights for one side and is dressed for the other"));
			if (State.IsEmpty() && (T == RisesAt + 90 || T == BackAt + 90))
			{
				const FVector Foe = HataUnits::ToWorld(Stage.Get(bMine ? 1 : Hero).position) - Visual.GetComponentLocation();
				const double Off = FMath::Abs(FMath::FindDeltaAngleDegrees(Visual.Yaw, Foe.Rotation().Yaw));
				Expect(Off < 12.0, FString::Printf(TEXT("he looks %.0f degrees past his enemy"), Off));
				const double Lies = Visual.LostHat->GetComponentLocation().Z;
				Expect(Visual.LostHat->IsVisible() == bMine && (!bMine || FMath::Abs(Lies + 5.0) < 1.0), FString::Printf(TEXT("the hat that he has struck off is %s, %.0f cm up"), Visual.LostHat->IsVisible() ? TEXT("seen") : TEXT("not seen"), Lies));
			}
			const int32 Marks[] = {SitsAt + 8, SitsAt + 24, RisesAt - 10, RisesAt + 12, RisesAt + 24, RisesAt + 40, RisesAt + 47, RisesAt + 54, RisesAt + 80, BackAt + 44};
			const int32 Standing[] = {RisesAt - 10, RisesAt + 4, RisesAt + 8, RisesAt + 11, RisesAt + 16, RisesAt + 24, RisesAt + 50, BackAt + 6, BackAt + 12, BackAt + 40};
			if (bPictures && Algo::Find(Man.bStands ? Standing : Marks, T))
			{
				const FVector At = Stage.Actors[0]->GetActorLocation() - FVector(0.0, 0.0, 10.0);
				Shoot({At + FVector(330.0, -170.0, 70.0), At, 40.0f}, FString::Printf(TEXT("%s %d"), State.IsEmpty() ? TEXT("fights") : *State, T));
			}
		}
		GetWorld()->GetFirstPlayerController()->UnPossess();
		const int32 Due = 10;
		const bool bWhen = FMath::Abs(OffAt - Due) <= 1, bJumps = Jump > SidesHeadMost;
		Problems += (Both || None ? 1 : 0) + (bWhen ? 0 : 1) + (bJumps ? 1 : 0) + (Wrong.IsEmpty() ? 0 : 1);
		Say(FString::Printf(TEXT("sides %-18s hat and cord on %d ticks, neither on %d; the hat goes in tick %d of %d of the answer%s; his head moves %.1f cm in a tick at most (%s)%s%s%s"), Man.Body, Both, None, OffAt, SidesAnswer,
			bWhen ? TEXT("") : TEXT(" TOO FAR from 10"), Jump, *Jumped, bJumps ? TEXT(" JUMPS") : TEXT(""), Wrong.IsEmpty() ? TEXT("") : TEXT("  WRONG"), *Wrong));
	}
	// Whom does an enemy look at, who has the player and one of his friends before him? The player may be at the other end of the field, or not yet in the room, and
	// then there is nobody nearer than he, not even one who does not stand any more or he himself.
	if (!bPictures)
	{
		struct FCase { const TCHAR* Name; float Away; hata::Phase Friend; bool bLooks; };
		const FCase Cases[] = {{TEXT("the player far away, the friend beside him"), 40.0f, hata::Phase::Idle, true}, {TEXT("the player far away, the friend dead"), 40.0f, hata::Phase::Dead, false},
			{TEXT("the player far away, the friend on the ground"), 40.0f, hata::Phase::Down, false}, {TEXT("the player beside him, the friend behind"), 3.0f, hata::Phase::Idle, false}};
		int32 Bad = 0;
		for (const FCase& Case : Cases)
		{
			FStage Stage(*this);
			Stage.Add(SparringPartner(*DefOf(TEXT("enemy_spear_wall"))), hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
			const hata::FighterId Friend = Stage.Add(SparringPartner(*DefOf(TEXT("enemy_ashigaru_swarmer"))), hata::Rank::Peasant, hata::Team::Player, {0.0f, 5.0f}, {0.0f, -1.0f});
			const hata::FighterId Hero = Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {Case.Away, 0.0f}, {-1.0f, 0.0f});
			GetWorld()->GetFirstPlayerController()->Possess(Stage.Actors[Hero]);
			for (int32 T = 0; T < 40; ++T)
			{
				Stage.World.FindMutable(Friend)->phase = Case.Friend;
				Stage.Advance();
			}
			const double Metres = FVector::Dist2D(Stage.Actors[0]->GetActorLocation(), Stage.Actors[Hero]->GetActorLocation()) / 100.0;
			const AActor* Seen = Stage.Visual(0).Rival.Get();
			const bool bRight = Seen == (Case.bLooks ? Stage.Actors[Friend] : nullptr) && FMath::Abs(Metres - Case.Away) < 1.5;
			Bad += bRight ? 0 : 1;
			if (!bRight)
			{
				Say(FString::Printf(TEXT("sides rival, %s: he looks at %s, the player is %.1f m away  WRONG"), Case.Name, Seen == Stage.Actors[Friend] ? TEXT("the friend") : Seen ? TEXT("somebody else") : TEXT("the player"), Metres));
			}
			GetWorld()->GetFirstPlayerController()->UnPossess();
		}
		Problems += Bad;
		Say(FString::Printf(TEXT("sides rivals: %d cases, %d wrong"), static_cast<int32>(UE_ARRAY_COUNT(Cases)), Bad));
	}
	if (bPictures)
	{
		EndSheet(TEXT("sides_men"));
		BeginSheet(8, FIntPoint(300, 300));
	}

	// Somebody who does not fight is moved by the flow, at the pace of people who are in a hurry and have something in their arms.
	constexpr double Pace = 120.0 / 60.0;                    // centimetres in a tick
	AHataFighter* Folk = Spawn(TEXT("npc_ferry_folk"), hata::Rank::Peasant, FVector::ZeroVector, 0.0);
	const hata::Fighter Nobody;
	double Skate = 0.0;
	FVector Stood[2];
	bool bStood[2] = {false, false};
	FString Clip;
	for (int32 T = 0; T < 150; ++T)
	{
		Folk->SetActorLocation(FVector(T * Pace, 0.0, 90.0));
		Folk->Visual->Present(Nobody, T < 100 ? TEXT("") : TEXT("board"), 0.0f);
		for (int32 Side = 0; Side < 2 && T > 20; ++Side)
		{
			const FVector Ball = Folk->Visual->Body->GetSocketLocation(Side == 0 ? TEXT("ball_l") : TEXT("ball_r"));
			const bool bNow = Ball.Z < 2.6;
			Stood[Side] = bNow && !bStood[Side] ? Ball : Stood[Side];
			Skate = bNow ? FMath::Max(Skate, FVector::Dist2D(Ball, Stood[Side])) : Skate;
			bStood[Side] = bNow;
		}
		Clip = T == 60 ? (Folk->Visual->Shown.Clip ? Folk->Visual->Shown.Clip->Name : TEXT("nothing")) : *Clip;
		if (bPictures && T >= 40 && T < 104 && T % 8 == 0)
		{
			const FVector At = Folk->GetActorLocation() - FVector(0.0, 0.0, 10.0);
			Shoot({At + FVector(170.0, -330.0, 60.0), At, 36.0f}, FString::Printf(TEXT("to the ferry %d"), T));
		}
	}
	Folk->Destroy();
	if (bPictures)
	{
		EndSheet(TEXT("sides_ferry"));
	}
	const bool bWalks = Clip == TEXT("board_boat") && Skate < 14.0;
	Problems += bWalks ? 0 : 1;
	Say(FString::Printf(TEXT("sides to the ferry: shows %s, a foot on the ground travels %.1f cm at most%s"), *Clip, Skate, bWalks ? TEXT("") : TEXT("  WRONG")));
}
