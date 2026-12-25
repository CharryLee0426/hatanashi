// Where his banner is while he plants it, takes it back, loses it or gives it up: that there is one and never two, that it is nowhere only while it lies on
// the ground, and that it never jumps, neither where he holds it nor at its ends, whenever a blow meets him. In the mode "measure" of the workshop; in "fights" a sheet of it, -HataAnimOnly=banner.
#include "HataAnimStage.h"
#include "HataAnimKit.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"

namespace
{
	const TCHAR* const FlagRolled = TEXT("SM_BannerRolled_A");
	const TCHAR* const FlagOpen = TEXT("SM_SakichiBanner_A");

	enum class EFlag : uint8 { Nowhere, Back, Hand, Field };
	constexpr double FlagSwings = 56.0, FlagEnds = 40.0;     // centimetres in a tick for either end of the pole: while he turns it over his head, and once a blow has thrown him out of that

	// The two ends of the pole, whichever of the three shows it.
	TPair<FVector, FVector> FlagPole(const FTransform& At, bool bOpen)
	{
		return bOpen ? TPair<FVector, FVector>(At.TransformPosition(FVector(0.0, 0.0, -25.0)), At.TransformPosition(FVector(0.0, 0.0, 270.0))) : TPair<FVector, FVector>(At.TransformPosition(FVector(-45.0, 0.0, 0.0)), At.TransformPosition(FVector(85.0, 0.0, 0.0)));
	}

	const TCHAR* const FlagPlaces[] = {TEXT("nowhere"), TEXT("on his back"), TEXT("in his hand"), TEXT("in the field")};
}

void AHataAnimReview::Banner(bool bPictures)
{
	struct FStep { int32 At; TFunction<void(FStage&, UHataFighterVisual&)> Does; };
	struct FScene { const TCHAR* Name; TArray<FStep> Steps; int32 Ticks; TArray<TPair<int32, EFlag>> Wants; bool bQuick = false; double Most = 36.0; };       // Wants: where it is on these ticks; Most: centimetres in a tick, the fastest that his hand swings it, and a little
	const hata::FighterId Me = 0, Him = 1;
	const auto Press = [=](FStage& Stage, UHataFighterVisual&) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Plant)); };
	const auto Nudge = [=](FStage& Stage, UHataFighterVisual&) { Stage.World.Inflict(Him, Me, 1.0f, 1.0f, "test", 14); };
	const auto Cut = [=](FStage& Stage, UHataFighterVisual&) { Stage.World.Submit(Him, AttackOrder("move_player_sickle_1", {-1.0f, 0.0f})); };
	const auto Away = [=](FStage& Stage, UHataFighterVisual&) { Stage.World.SetTransform(Me, {-3.0f, 0.0f}, {1.0f, 0.0f}); };
	const auto Aside = [=](FStage& Stage, UHataFighterVisual&) { Stage.World.SetTransform(Me, {-0.8f, 0.3f}, {1.0f, 0.0f}); };
	const auto Soon = [=](FStage& Stage, UHataFighterVisual&) { Stage.World.FindMutable(Me)->plant.wait = 60; };
	const auto Rests = [](bool bOn) { return [bOn](FStage&, UHataFighterVisual& Visual) { Visual.Rests(bOn); }; };
	const auto Kneels = [](bool bOn) { return [bOn](FStage&, UHataFighterVisual& Visual) { Visual.Kneels(bOn); }; };
	const TArray<FScene> Scenes = {
		{TEXT("plants and pulls"), {{10, Press}, {60, Press}}, 110, {{5, EFlag::Back}, {27, EFlag::Hand}, {31, EFlag::Field}, {60, EFlag::Field}, {74, EFlag::Hand}, {90, EFlag::Back}}},
		{TEXT("quick, with the boon"), {{10, Press}, {60, Press}}, 100, {{5, EFlag::Back}, {21, EFlag::Field}, {68, EFlag::Hand}, {80, EFlag::Back}}, true, 74.0},
		{TEXT("pulls from beside it"), {{10, Press}, {50, Aside}, {60, Press}}, 110, {{60, EFlag::Field}, {90, EFlag::Back}}, false, 50.0},
		{TEXT("struck with it on high"), {{10, Press}, {26, Nudge}}, 80, {{25, EFlag::Hand}, {60, EFlag::Back}}},
		{TEXT("struck before"), {{10, Press}, {16, Nudge}}, 60, {{50, EFlag::Back}}},
		{TEXT("struck down"), {{10, Press}, {60, Cut}, {80, Soon}}, 170, {{58, EFlag::Field}, {100, EFlag::Nowhere}, {160, EFlag::Back}}},
		{TEXT("kneels with it"), {{10, Rests(true)}, {60, Kneels(true)}, {200, Kneels(false)}, {330, Rests(false)}}, 370, {{50, EFlag::Back}, {190, EFlag::Back}, {360, EFlag::Back}}}};
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(300, 380));
	}
	for (const FScene& Scene : Scenes)
	{
		FStage Stage(*this);
		hata::FighterDef Self = SparringPartner(hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Hatamoto), true, hata::Rank::Hatamoto, true)), Foe = SparringPartner(Player);
		for (hata::MoveDef& Move : Self.moves)
		{
			if (Scene.bQuick && (Move.id == Self.banner.plantMove || Move.id == Self.banner.pullMove))
			{
				Move.startup /= 2;                               // boon_deep_stake
				Move.recovery = 2;
			}
		}
		hata::MoveDef& Blow = Foe.moves[0];
		Blow.range = 1.4f;
		Blow.telegraph = hata::Telegraph::Heavy;
		Foe.moves.resize(1);
		Foe.moves[0].next.clear();
		Stage.Add(Self, hata::Rank::Hatamoto, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Enemy, {1.9f, 0.0f}, {-1.0f, 0.0f});
		UHataFighterVisual& Visual = Stage.Visual(0);
		Visual.StageWorld = &Stage.World;
		Stage.Advance(20);
		// What the arena does: it stands where the rules have it, and the cloth looks to the right of him who has planted it.
		AStaticMeshActor* Pole = GetWorld()->SpawnActor<AStaticMeshActor>();
		Pole->SetMobility(EComponentMobility::Movable);
		Pole->GetStaticMeshComponent()->SetStaticMesh(FHataAnimKit::Mesh(FlagOpen));
		Pole->SetActorHiddenInGame(true);
		EFlag Was = EFlag::Back;
		FTransform Before = FTransform::Identity;
		double Snap = 0.0, Lean = 0.0;
		FString Wrong, Where;
		int32 Next = 0, Want = 0, Twice = 0;
		for (int32 T = 0; T < Scene.Ticks; ++T)
		{
			while (Scene.Steps.IsValidIndex(Next) && Scene.Steps[Next].At == T)
			{
				Scene.Steps[Next++].Does(Stage, Visual);
			}
			Stage.Advance();
			const hata::Prop* Stands = Stage.World.BannerOf(Me);
			if (Stands && Pole->IsHidden())
			{
				Pole->SetActorLocationAndRotation(HataUnits::ToWorld(Stands->position), FRotator(0.0, HataUnits::ToRotation(Stage.Get(Me).facing).Yaw + 90.0, 0.0));
			}
			Pole->SetActorHiddenInGame(Stands == nullptr);
			const UStaticMeshComponent *Rolled = Visual.Thing(FlagRolled), *Open = Visual.Thing(FlagOpen);
			const int32 Seen = (Rolled ? 1 : 0) + (Open ? 1 : 0) + (Stands ? 1 : 0);
			Twice += Seen > 1 ? 1 : 0;
			const EFlag Now = Stands ? EFlag::Field : Open || (Rolled && Rolled->GetAttachSocketName() == TEXT("hand_l")) ? EFlag::Hand : Rolled ? EFlag::Back : EFlag::Nowhere;
			// Its pole as a line from the place where he holds the rolled one: that one lies along X, the open one stands along Z.
			FTransform At = Stands ? Pole->GetActorTransform() : Open ? Open->GetComponentTransform() : Rolled ? Rolled->GetComponentTransform() : Before;
			if (Stands || Open)
			{
				At = FTransform(FRotationMatrix::MakeFromXZ(At.GetUnitAxis(EAxis::Z), At.GetUnitAxis(EAxis::X)).ToQuat(), At.GetLocation() + At.GetUnitAxis(EAxis::Z) * 20.0);
			}
			if (T > 0 && Now != EFlag::Nowhere && Was != EFlag::Nowhere && Stage.Get(Me).hitstop == 0 && !(Next > 0 && Scene.Steps[Next - 1].At == T))
			{
				if (const double Jump = FVector::Dist(At.GetLocation(), Before.GetLocation()); Jump > Snap)
				{
					Snap = Jump;
					Where = FString::Printf(TEXT("tick %d, %s"), T, FlagPlaces[static_cast<int32>(Now)]);
				}
				Lean = Now != Was ? FMath::Max(Lean, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(At.GetUnitAxis(EAxis::X) | Before.GetUnitAxis(EAxis::X), -1.0, 1.0)))) : Lean;
			}
			Before = At;
			Was = Now;
			if (Scene.Wants.IsValidIndex(Want) && Scene.Wants[Want].Key == T)
			{
				if (const EFlag Wanted = Scene.Wants[Want++].Value; Wanted != Now)
				{
					Wrong += FString::Printf(TEXT("  tick %d: %s and not %s"), T, FlagPlaces[static_cast<int32>(Now)], FlagPlaces[static_cast<int32>(Wanted)]);
				}
			}
			const bool bKneels = Scene.Ticks > 300;
			if (bPictures && T >= 8 && (bKneels ? T % 24 == 8 : Scene.bQuick ? (T % 2 == 0 && T < 24) || (T % 2 == 0 && T >= 60 && T < 80) : T % 4 == 0))
			{
				const FVector Spot(0.0, 0.0, 110.0);
				Shoot({Spot + FVector(-330.0, 260.0, 110.0), Spot + FVector(20.0, 0.0, 20.0), 46.0f}, FString::Printf(TEXT("%s %d"), T < 12 ? Scene.Name : TEXT(""), T));
			}
		}
		Pole->Destroy();
		const bool bSnaps = Snap > Scene.Most;
		Problems += (Wrong.IsEmpty() ? 0 : 1) + (bSnaps ? 1 : 0) + (Twice > 0 ? 1 : 0);
		Say(FString::Printf(TEXT("banner %-24s goes %.1f cm in a tick at most (%s)%s, leans %.0f degrees over when it changes hands, seen twice on %d ticks%s%s"), Scene.Name, Snap, *Where, bSnaps ? TEXT(" TOO FAR") : TEXT(""), Lean, Twice,
			Wrong.IsEmpty() ? TEXT("") : TEXT("  WRONG"), *Wrong));
	}
	if (bPictures)
	{
		EndSheet(TEXT("banner"));
		return;
	}
	// A blow, or a dodge, on every tick on which he can have it in his hand: planting and pulling, as fast as usual and with the boon.
	for (const bool bQuick : {false, true})
	{
		for (const bool bPulls : {false, true})
		{
			double Calm = 0.0, Most = 0.0, Thrown = 0.0;
			int32 Struck = 0, Later = 0, When = 0;
			for (int32 Blow = 0; Blow < (bQuick ? 16 : 27); ++Blow)          // 0: nobody disturbs him
			{
				FStage Stage(*this);
				hata::FighterDef Self = SparringPartner(hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Hatamoto), true, hata::Rank::Hatamoto, true));
				for (hata::MoveDef& Move : Self.moves)
				{
					if (bQuick && (Move.id == Self.banner.plantMove || Move.id == Self.banner.pullMove))
					{
						Move.startup /= 2;
						Move.recovery = 2;
					}
				}
				Stage.Add(Self, hata::Rank::Hatamoto, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
				Stage.Add(SparringPartner(Player), hata::Rank::Peasant, hata::Team::Enemy, {1.9f, 0.0f}, {-1.0f, 0.0f});
				UHataFighterVisual& Visual = Stage.Visual(0);
				Visual.StageWorld = &Stage.World;
				Stage.Advance(20);
				Press(Stage, Visual);
				Stage.Advance(bPulls ? 50 : 0);
				if (bPulls)
				{
					Press(Stage, Visual);
				}
				TPair<FVector, FVector> Before;
				bool bHad = false, bFrozen = false;
				for (int32 T = 1; T < 50; ++T)
				{
					if (Blow > 0 && T == Blow)
					{
						Nudge(Stage, Visual);
					}
					Stage.Advance();
					const UStaticMeshComponent *Rolled = Visual.Thing(FlagRolled), *Open = Visual.Thing(FlagOpen);
					const bool bHas = Rolled || Open;
					const TPair<FVector, FVector> Now = bHas ? FlagPole((Open ? Open : Rolled)->GetComponentTransform(), Open != nullptr) : Before;
					if (bHas && bHad && Stage.Get(Me).hitstop == 0)
					{
						const double Jump = FMath::Max(FVector::Dist(Now.Key, Before.Key), FVector::Dist(Now.Value, Before.Value));
						if (Blow == 0 && Jump > Calm)
						{
							Calm = Jump;
							When = T;
						}
						if (Blow > 0 && T >= Blow && (T == Blow || bFrozen))     // the tick of the blow itself throws all of him about, whatever he carries
						{
							Thrown = FMath::Max(Thrown, Jump);
						}
						else if (Blow > 0 && T > Blow && Jump > Most)
						{
							Most = Jump;
							Struck = Blow;
							Later = T - Blow;
						}
					}
					bHad = bHas;
					bFrozen = Stage.Get(Me).hitstop > 0;
					Before = Now;
				}
			}
			const bool bJumps = Calm > FlagSwings * (bQuick ? 1.7 : 1.0) || Most > FlagEnds * (bQuick ? 1.3 : 1.0);
			Problems += bJumps ? 1 : 0;
			Say(FString::Printf(TEXT("banner %s%s: an end of the pole goes %.0f cm in a tick at most (tick %d), %.0f on the tick of a blow and %.0f after it (on tick %d, %d ticks later)%s"), bPulls ? TEXT("pulled") : TEXT("planted"), bQuick ? TEXT(" with the boon") : TEXT(""), Calm, When, Thrown, Most, Struck, Later,
				bJumps ? TEXT("  TOO FAR") : TEXT("")));
		}
	}
}
