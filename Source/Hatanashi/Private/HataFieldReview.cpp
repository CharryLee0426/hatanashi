// Higaki's runs and the banner of the field, with a script in the place of his brain: that the third run in a row is the tired one and that he has to get his
// breath back behind it, that there is one banner on every tick and never two, on his back, in his hand or in the ground, and that it never jumps.
// In the mode "measure" of the workshop; in "fights" two sheets of it, -HataAnimOnly=field.
#include "HataAnimStage.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"

namespace
{
	const TCHAR* const RedField = TEXT("SM_RoomRedBanner_A");
	constexpr double RedFieldMost = 62.0;                    // centimetres in a tick: the top of the pole swings while he throws it over his shoulder
}

void AHataAnimReview::Field(bool bPictures)
{
	using hata::Phase;
	const hata::FighterDef* Def = DefOf(TEXT("boss_higaki"));
	if (Def == &Player)
	{
		return;                                          // his chapter has no data
	}
	const hata::FighterId Me = 0;
	const auto Place = [this](FStage& Stage)
	{
		Stage.Add(SparringPartner(*DefOf(TEXT("boss_higaki"))), hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {16.0f, 6.0f}, {-1.0f, 0.0f});
		Stage.Visual(0).StageWorld = &Stage.World;
		Stage.Advance(20);
	};
	const auto Look = [](const FStage& Stage, double Away)
	{
		const FVector At = Stage.Actors[0]->GetActorLocation() + FVector(0.0, 0.0, 70.0);
		return FView{At + FVector(0.62, 0.78, 0.22) * Away, At, 34.0f};
	};

	// Three runs, each of which is over long before its clip, as in the game: then the clip goes on from its end.
	{
		FStage Stage(*this);
		Place(Stage);
		if (bPictures)
		{
			BeginSheet(8, FIntPoint(300, 300));
		}
		FString Wrong, At;
		double Jump = 0.0;
		FVector Before = FVector::ZeroVector;
		for (int32 Run = 0; Run < 3; ++Run)
		{
			Stage.World.Submit(Me, AttackOrder("move_higaki_charge", {Run % 2 ? -1.0f : 1.0f, 0.0f}));
			Stage.States.Add(Me, TEXT("higaki_charge"));
			for (int32 T = 0; T < 66 + 50 + 40 + 40 + (Run == 2 ? 56 : 0); ++T)
			{
				if (T == 66 + 50)
				{
					hata::Fighter& Self = *Stage.World.FindMutable(Me);
					Self.phase = Phase::Recovery;
					Self.phaseTick = 0;
				}
				Stage.States.Add(Me, T < 66 + 50 + 40 ? TEXT("higaki_charge") : TEXT("higaki_turns"));
				Stage.Advance();
				const UHataFighterVisual& Visual = Stage.Visual(0);
				const FString Clip = Visual.Shown.Clip ? Visual.Shown.Clip->Name : TEXT("walking");
				const FString Right = T < 66 + 50 + 38 ? (Run == 2 ? TEXT("higaki_charge_tired") : TEXT("higaki_charge")) : T > 66 + 50 + 44 ? (Run == 2 ? TEXT("higaki_tired") : TEXT("higaki_ready")) : *Clip;
				if (Clip != Right && Wrong.IsEmpty())
				{
					Wrong = FString::Printf(TEXT("  run %d, tick %d: %s and not %s"), Run + 1, T, *Clip, *Right);
				}
				// As he sees it himself: the script turns him about from one tick to the next, his brain does not.
				const FVector Head = FRotator(0.0, Visual.Yaw, 0.0).UnrotateVector(Visual.Body->GetSocketLocation(TEXT("head")) - Stage.Actors[0]->GetActorLocation());
				if (const double Way = T > 0 ? FVector::Dist(Head, Before) : 0.0; Way > Jump)
				{
					Jump = Way;
					At = FString::Printf(TEXT("run %d, tick %d"), Run + 1, T);
				}
				Before = Head;
				const int32 Marks[] = {30, 58, 70, 90, 118, 132, 154, Run == 2 ? 200 : 180};
				if (bPictures && Algo::Find(Marks, T))
				{
					Shoot(Look(Stage, 620.0), FString::Printf(TEXT("run %d, %d"), Run + 1, T));
				}
			}
		}
		if (bPictures)
		{
			EndSheet(TEXT("field_runs"));
		}
		const bool bJumps = Jump > 16.0;
		Problems += (Wrong.IsEmpty() ? 0 : 1) + (bJumps ? 1 : 0);
		Say(FString::Printf(TEXT("field three runs: his head moves %.1f cm in a tick at most (%s)%s%s%s"), Jump, *At, bJumps ? TEXT(" TOO FAR") : TEXT(""), Wrong.IsEmpty() ? TEXT("") : TEXT("  WRONG"), *Wrong));
	}

	// Every state that the rules of chapter 4 set, ARCHITECTURE 13.1, together with the blow in which they set it. What has no picture of its own must leave alone
	// whatever is to be seen instead, and so must a word that nobody has heard of.
	if (!bPictures)
	{
		struct FSaid { const TCHAR* Body; const TCHAR* State; const char* Move; const TCHAR* Shows; };
		const FSaid Said[] = {
			{TEXT("enemy_monk"), TEXT("monk_wide"), "move_monk_sweep_1", TEXT("monk_sweep_1")}, {TEXT("enemy_monk"), TEXT("monk_back"), "move_monk_sweep_2", TEXT("monk_sweep_2")},
			{TEXT("enemy_monk"), TEXT("monk_high"), "move_monk_drop", TEXT("monk_drop")}, {TEXT("enemy_monk"), TEXT(""), "move_monk_butt", TEXT("monk_butt")},
			{TEXT("enemy_monk"), TEXT("monk_stands"), nullptr, TEXT("monk_stands")}, {TEXT("enemy_monk"), TEXT("monk_stands"), "move_monk_sweep_1", TEXT("monk_sweep_1")},
			{TEXT("enemy_drummer"), TEXT("drum_beat"), "move_drummer_beat", TEXT("drum_beat")}, {TEXT("enemy_drummer"), TEXT("drum_signal"), "move_drummer_signal", TEXT("drum_signal")},
			{TEXT("enemy_drummer"), TEXT("drum_on"), nullptr, TEXT("drum_ready")}, {TEXT("enemy_drummer"), TEXT("drum_on"), "move_drummer_stick", TEXT("drum_stick")},
			{TEXT("enemy_drummer"), TEXT("drum_away"), nullptr, TEXT("drum_ready")}, {TEXT("enemy_drummer"), TEXT("drum_dead"), nullptr, TEXT("drum_dead")},
			{TEXT("boss_higaki"), TEXT("higaki_charge"), "move_higaki_charge", TEXT("higaki_charge")}, {TEXT("boss_higaki"), TEXT("higaki_turns"), nullptr, TEXT("higaki_ready")},
			{TEXT("boss_higaki"), TEXT("higaki_halted"), nullptr, TEXT("higaki_halted")}, {TEXT("boss_higaki"), TEXT("higaki_pole"), nullptr, TEXT("higaki_halted")},
			{TEXT("boss_higaki"), TEXT("higaki_calls"), nullptr, TEXT("higaki_ready")}, {TEXT("boss_higaki"), TEXT("higaki_planted"), nullptr, TEXT("higaki_ready")},
			{TEXT("boss_higaki"), TEXT("higaki_planted"), "move_higaki_cut_1", TEXT("higaki_cut_1")}, {TEXT("boss_higaki"), TEXT("higaki_planted"), "move_higaki_cut_2", TEXT("higaki_cut_2")},
			{TEXT("boss_higaki"), TEXT("higaki_planted"), "move_higaki_sweep", TEXT("higaki_sweep")}, {TEXT("boss_higaki"), TEXT("higaki_planted"), "move_higaki_fall", TEXT("higaki_fall")},
			{TEXT("boss_higaki"), TEXT("higaki_planted"), "move_higaki_shoulder", TEXT("higaki_shoulder")}, {TEXT("boss_higaki"), TEXT("higaki_carry"), "move_higaki_plant", TEXT("higaki_plant")},
			{TEXT("ally_toothless"), TEXT(""), "move_ally_thrust", TEXT("ally_thrust")}, {TEXT("ally_yahei"), TEXT(""), "move_ally_thrust", TEXT("ally_thrust")},
			{TEXT("ally_saburota"), TEXT("ally_shield"), "move_ally_shield", TEXT("bundle_jab")},
			{TEXT("enemy_monk"), TEXT("nobody_knows_this"), nullptr, TEXT("naginata_ready")}, {TEXT("boss_higaki"), TEXT("nobody_knows_this"), "move_higaki_cut_1", TEXT("higaki_cut_1")}};
		int32 Bad = 0;
		for (const FSaid& One : Said)
		{
			FStage Stage(*this);
			Stage.Add(SparringPartner(*DefOf(One.Body)), hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
			Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {8.0f, 0.0f}, {-1.0f, 0.0f});
			Stage.Advance(20);
			if (One.Move)
			{
				Stage.World.Submit(Me, AttackOrder(One.Move));
			}
			// Long enough for the blend, and before the first tick that hits: there one has to see what is coming.
			int32 Ticks = 0;
			do
			{
				Stage.States.Add(Me, One.State);
				Stage.Advance();
			}
			while (++Ticks < 14);
			const hata::Fighter& Now = Stage.Get(Me);
			const UHataFighterVisual& Visual = Stage.Visual(0);
			const FString Clip = Visual.Shown.Clip ? Visual.Shown.Clip->Name : TEXT("nothing");
			const bool bStrikes = !One.Move || Now.phase == Phase::Startup, bRight = Clip == One.Shows && bStrikes && (!One.Move || FMath::Abs(Visual.Shown.Frame - Now.phaseTick) < 3.0f);
			Bad += bRight ? 0 : 1;
			if (!bRight)
			{
				Say(FString::Printf(TEXT("field state %s of %s with %s: shows %s at %.0f in tick %d of the %s and not %s  WRONG"), One.State, One.Body, One.Move ? UTF8_TO_TCHAR(One.Move) : TEXT("no blow"), *Clip, Visual.Shown.Frame,
					Now.phaseTick, ReviewPhase(Now.phase), One.Shows));
			}
		}
		Problems += Bad;
		Say(FString::Printf(TEXT("field states of chapter 4: %d said, %d shown wrongly"), static_cast<int32>(UE_ARRAY_COUNT(Said)), Bad));
	}

	// He gives his whisk away: it is in his belt, then in the hand that he holds out when he has begun his second sentence, and after that nowhere on him. Whoever
	// hurries through the talk gets it out of the belt.
	for (const bool bHurries : {false, true})
	{
		if (bPictures)
		{
			break;
		}
		const FString Whisk = TEXT("SM_Saihai_A");
		constexpr int32 GivesAt = 200;
		FStage Stage(*this);
		Stage.Add(SparringPartner(*DefOf(TEXT("boss_higaki"))), hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.World.FindMutable(Me)->phase = Phase::Broken;
		int32 Missing = 0, Still = 0;
		FString Where = TEXT("nowhere");
		const auto Seen = [&Stage, &Whisk]() { return Stage.Visual(0).Thing(*Whisk); };
		for (int32 T = 0; T < GivesAt + 200; ++T)
		{
			Stage.Visual(0).Speak(!bHurries && ((T > 20 && T < 60) || T > 125));
			Stage.States.Add(Me, TEXT("last_words"));
			Stage.Show();
			Missing += T > 2 && T <= GivesAt && !Seen() ? 1 : 0;
			Still += T > GivesAt && Seen() ? 1 : 0;
			if (T == GivesAt)
			{
				Where = Seen() ? Seen()->GetAttachSocketName().ToString() : Where;
				Missing += Stage.Visual(0).LetGo(Whisk) && !Stage.Visual(0).LetGo(TEXT("SM_Katana_A")) ? 0 : 1;
			}
		}
		const bool bRight = !Missing && !Still && Where == (bHurries ? TEXT("pelvis") : TEXT("hand_l"));
		Problems += bRight ? 0 : 1;
		Say(FString::Printf(TEXT("field whisk: goes from %s, missing on %d ticks before that, still with him on %d of 199 afterwards%s"), *Where, Missing, Still, bRight ? TEXT("") : TEXT("  WRONG")));
	}

	// The same from the other end of the field, thirty metres away, through the lens of the game: does one see that he is coming?
	if (bPictures)
	{
		FStage Stage(*this);
		Stage.Add(SparringPartner(*DefOf(TEXT("boss_higaki"))), hata::Rank::Peasant, hata::Team::Enemy, {-15.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {11.5f, 0.6f}, {-1.0f, 0.0f});
		Stage.Advance(20);
		BeginSheet(4, FIntPoint(640, 360));
		Stage.World.Submit(Me, AttackOrder("move_higaki_charge", {1.0f, 0.0f}));
		for (int32 T = 0; T <= 130; ++T)
		{
			Stage.States.Add(Me, TEXT("higaki_charge"));
			Stage.Advance();
			const int32 Marks[] = {2, 16, 32, 50, 64, 80, 100, 130};
			if (Algo::Find(Marks, T))
			{
				Shoot({FVector(1500.0, 90.0, 215.0), FVector(0.0, 0.0, 120.0), 76.0f}, FString::Printf(TEXT("from the far end %d, %.0f m"), T, (1500.0 - Stage.Actors[0]->GetActorLocation().X) / 100.0));
			}
		}
		EndSheet(TEXT("field_far"));
	}

	// He takes the banner out of the ground, carries it, plants it, and in the last phase he does so once more and sends his men to sit down.
	FStage Stage(*this);
	Stage.World.RaiseField(hata::FieldDef(), {1.0f, 0.0f});
	Place(Stage);
	AStaticMeshActor* Pole = GetWorld()->SpawnActor<AStaticMeshActor>();
	Pole->SetMobility(EComponentMobility::Movable);
	Pole->GetStaticMeshComponent()->SetStaticMesh(FHataAnimKit::Mesh(RedField));
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(300, 420));
	}
	double Snap = 0.0;
	FString Where, Wrong;
	FTransform Was = FTransform::Identity;
	int32 None = 0, Twice = 0, Sits = 0;
	bool bStood = false;
	for (int32 T = 0; T < 420; ++T)
	{
		const hata::Fighter& Now = Stage.Get(Me);
		const bool bLate = T >= 230;
		if (T == 20 || T == 230)
		{
			Stage.World.LiftField();
			Stage.States.Add(Me, bLate ? TEXT("higaki_alone") : TEXT("higaki_carry"));
		}
		if ((T >= 60 && T < 100) || (T >= 250 && T < 262))
		{
			Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Move, {0.0f, 1.0f}));
		}
		if (T == 110 || T == 270)
		{
			Stage.World.Submit(Me, AttackOrder("move_higaki_plant"));
		}
		if (Now.phase == Phase::Active && Stage.World.Field()->carried)             // his brain sees it one tick later than the clip has it
		{
			Stage.World.PlantField(Now.position + Now.facing * 0.6f, 3);
			Stage.States.Add(Me, bLate ? TEXT("higaki_alone") : TEXT("higaki_planted"));
		}
		Stage.Advance();
		const bool bStands = Stage.World.Field()->prop != 0;
		if (bStands && !bStood)
		{
			Pole->SetActorLocationAndRotation(HataUnits::ToWorld(Stage.World.Field()->at), FRotator(0.0, HataUnits::ToRotation(Stage.Get(Me).facing).Yaw - 90.0, 0.0));
		}
		bStood = bStands;
		Pole->SetActorHiddenInGame(!bStands);
		const UHataFighterVisual& Visual = Stage.Visual(0);
		const UStaticMeshComponent* Carried = Visual.Thing(RedField);
		None += !bStands && !Carried ? 1 : 0;
		Twice += bStands && Carried ? 1 : 0;
		const FTransform At = Carried ? Carried->GetComponentTransform() : Pole->GetActorTransform();
		for (const double Up : {0.0, 180.0})
		{
			const double Way = T > 0 ? FVector::Dist(At.TransformPosition(FVector(0.0, 0.0, Up)), Was.TransformPosition(FVector(0.0, 0.0, Up))) : 0.0;
			if (Way > Snap)
			{
				Snap = Way;
				Where = FString::Printf(TEXT("tick %d, %s"), T, Carried ? *Carried->GetAttachSocketName().ToString() : TEXT("in the ground"));
			}
		}
		Was = At;
		Sits += Visual.Shown.Clip && FCString::Strcmp(Visual.Shown.Clip->Name, TEXT("higaki_seat_men")) == 0 ? 1 : 0;
		if (bPictures && ((T >= 16 && T < 48 && T % 4 == 0) || (T >= 70 && T < 110 && T % 10 == 0) || (T >= 112 && T < 160 && T % 4 == 0) || (T >= 330 && T < 420 && T % 10 == 0)))
		{
			Shoot(Look(Stage, 900.0), FString::Printf(TEXT("%d"), T));
		}
	}
	Pole->Destroy();
	if (bPictures)
	{
		EndSheet(TEXT("field_banner"));
	}
	const bool bSnaps = Snap > RedFieldMost, bOnce = Sits > 70 && Sits < 92;
	Problems += (bSnaps ? 1 : 0) + (None > 0 ? 1 : 0) + (Twice > 0 ? 1 : 0) + (bOnce ? 0 : 1);
	Say(FString::Printf(TEXT("field banner: goes %.1f cm in a tick at most (%s)%s, seen nowhere on %d ticks, twice on %d; sends his men to sit for %d ticks%s"), Snap, *Where, bSnaps ? TEXT(" TOO FAR") : TEXT(""), None, Twice, Sits,
		bOnce && None == 0 && Twice == 0 ? TEXT("") : TEXT("  WRONG")));
}
