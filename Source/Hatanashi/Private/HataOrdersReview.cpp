// The three orders of the player: that the whisk hangs behind his loins, is in his left hand while he gives one and is back there afterwards, that it jumps
// neither when it changes hands nor when a blow or his own next move comes in between, and that his feet go on as if nothing were. In the mode "measure" of the
// workshop; in "fights" two sheets of it, -HataAnimOnly=orders.
#include "HataAnimStage.h"
#include "HataAnimBody.h"
#include "HataAnimKit.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	const TCHAR* const OrdersWhisk = TEXT("SM_Saihai_A");
	constexpr double OrdersSwing = 48.0;             // centimetres in a tick for either end of the whisk: it falls through a quarter of a circle, and an arm with it, in five
	const char* const OrdersMoves[] = {"move_player_order_volley", "move_player_order_charge", "move_player_order_shield"};
	const hata::OrderKind OrdersKinds[] = {hata::OrderKind::Volley, hata::OrderKind::Charge, hata::OrderKind::Shield};
	const TCHAR* const OrdersNames[] = {TEXT("volley"), TEXT("charge"), TEXT("shield")};
}

void AHataAnimReview::Commands(bool bPictures)
{
	const hata::FighterId Me = 0, Him = 1;
	const hata::KitDef& Kit = *hata::KitFor(Kits, hata::Rank::Taisho);
	const hata::FighterDef Self = SparringPartner(hata::ApplyKit(Player, Kit, true, hata::Rank::Taisho, true, true)), Foe = SparringPartner(Player);
	enum class EThen : uint8 { Nothing, Walks, Strikes, Dodges, Guards, Struck, Num };
	static const TCHAR* const Then[] = {TEXT("stands"), TEXT("walks"), TEXT("strikes at once"), TEXT("leaps at once"), TEXT("guards at once"), TEXT("is struck")};
	const auto Play = [&](int32 Kind, EThen What, int32 Blow, int32 Ticks, TFunctionRef<void(FStage&, int32)> Each)
	{
		FStage Stage(*this);
		Stage.Add(Self, hata::Rank::Taisho, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Enemy, {12.0f, 0.0f}, {-1.0f, 0.0f});
		Stage.Visual(0).StageWorld = &Stage.World;
		Stage.World.TakeBaton(Me, 3, {"npc_a", "npc_b", "npc_c"});
		for (int32 T = -30; T < Ticks; ++T)
		{
			if (T == 0)
			{
				hata::Command Order = PlainOrder(hata::CommandKind::Order);
				Order.order = OrdersKinds[Kind];
				Stage.World.Submit(Me, Order);
			}
			else if (What == EThen::Walks)
			{
				Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Move, {1.0f, 0.0f}));
			}
			if (T == 25 && What == EThen::Strikes) { Stage.World.Submit(Me, AttackOrder(Self.moves[0].id)); }
			if (T == 25 && What == EThen::Dodges) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Dodge, {0.0f, 1.0f})); }
			if (T >= 25 && What == EThen::Guards) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Guard)); }
			if (What == EThen::Struck && T == Blow) { Stage.World.Inflict(Him, Me, 1.0f, 1.0f, "test", 14); }
			Stage.Advance();
			Each(Stage, T);
		}
	};
	if (bPictures)
	{
		// As he sees himself, as his men see him, and from the other end of the hall at the size it has on the screen.
		BeginSheet(8, FIntPoint(300, 400));
		for (int32 Kind = 0; Kind < 3; ++Kind)
		{
			for (int32 View = 0; View < 3; ++View)
			{
				Play(Kind, View == 1 ? EThen::Walks : EThen::Nothing, 0, 60, [&](FStage& Stage, int32 T)
				{
					static const int32 At[] = {3, 7, 11, 15, 20, 26, 34, 44};
					if (!TArrayView<const int32>(At).Contains(T))
					{
						return;
					}
					const FVector Spot = Stage.Actors[0]->GetActorLocation() + FVector(0.0, 0.0, 15.0);
					const FVector Offsets[] = {FVector(-400.0, 90.0, 110.0), FVector(-120.0, -420.0, 60.0), FVector(1200.0, 160.0, 130.0)};
					const float Fovs[] = {38.0f, 36.0f, 14.0f};
					Shoot({Spot + Offsets[View], Spot, Fovs[View]}, FString::Printf(TEXT("%s%s %d"), OrdersNames[Kind], View == 1 ? TEXT(", walking") : TEXT(""), T));
				});
			}
		}
		EndSheet(TEXT("orders"));
		return;
	}
	for (int32 Kind = 0; Kind < 3; ++Kind)
	{
		for (int32 What = 0; What < static_cast<int32>(EThen::Num); ++What)
		{
			const bool bStruck = static_cast<EThen>(What) == EThen::Struck;
			double Most = 0.0, Drift = 0.0, Thrown = 0.0;
			int32 When = 0, Wrong = 0, Unseen = 0;
			for (int32 Blow = 1; Blow <= (bStruck ? 26 : 1); ++Blow)
			{
				TPair<FVector, FVector> Before;
				FVector Lock[2];
				bool bLocked[2] = {false, false}, bFrozen = false;
				Play(Kind, static_cast<EThen>(What), Blow, 70, [&](FStage& Stage, int32 T)
				{
					UHataFighterVisual& Visual = Stage.Visual(0);
					const UStaticMeshComponent* Whisk = Visual.Thing(OrdersWhisk);
					const bool bHeld = Stage.Get(Me).hitstop > 0;
					Unseen += Whisk ? 0 : 1;
					if (!Whisk)
					{
						return;
					}
					const FTransform At = Whisk->GetComponentTransform();
					const TPair<FVector, FVector> Now(At.TransformPosition(FVector(-12.0, 0.0, 0.0)), At.TransformPosition(FVector(30.0, 0.0, 0.0)));
					const bool bHand = Whisk->GetAttachSocketName() == TEXT("hand_l");
					const bool bShould = T >= 6 && T < 25 && !bStruck, bNot = T < 0 || T > 52;
					Wrong += (bShould && !bHand) || (bNot && bHand) ? 1 : 0;
					if (T > -20 && !bHeld)
					{
						const FVector Carried = Stage.Actors[0]->GetActorLocation();
						const double Jump = FMath::Max(FVector::Dist(Now.Key - Carried, Before.Key), FVector::Dist(Now.Value - Carried, Before.Value));
						if (bStruck && (T == Blow || bFrozen))
						{
							Thrown = FMath::Max(Thrown, Jump);
						}
						else if (Jump > Most)
						{
							Most = Jump;
							When = T;
						}
					}
					bFrozen = bHeld;
					Before = {Now.Key - Stage.Actors[0]->GetActorLocation(), Now.Value - Stage.Actors[0]->GetActorLocation()};
					for (int32 Side = 0; Side < 2; ++Side)
					{
						const FVector Ball = Visual.Body->GetSocketLocation(Side == 0 ? TEXT("ball_l") : TEXT("ball_r"));
						const bool bLock = Visual.Solver->Planted(Side);
						Lock[Side] = bLock && !bLocked[Side] ? Ball : Lock[Side];
						Drift = bLock ? FMath::Max(Drift, FVector::Dist2D(Ball, Lock[Side])) : Drift;
						bLocked[Side] = bLock;
					}
				});
			}
			const bool bJumps = Most > OrdersSwing, bBad = Wrong > 0 || Unseen > 0 || Drift > 3.0;
			Problems += (bJumps ? 1 : 0) + (bBad ? 1 : 0);
			Say(FString::Printf(TEXT("order %s, %-16s the whisk goes %.0f cm in a tick at most (tick %d)%s, on the tick of a blow %.0f; in the wrong place on %d ticks, unseen on %d; a planted foot drifts %.1f cm%s"), OrdersNames[Kind], Then[What], Most, When,
				bJumps ? TEXT(" TOO FAR") : TEXT(""), Thrown, Wrong, Unseen, Drift, bBad ? TEXT("  WRONG") : TEXT("")));
		}
	}
	// Without orders he has no whisk.
	FStage Stage(*this);
	Stage.Add(SparringPartner(hata::ApplyKit(Player, Kit, true, hata::Rank::Taisho, true)), hata::Rank::Taisho, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
	Stage.Advance(5);
	const bool bHas = Stage.Visual(0).Thing(OrdersWhisk) != nullptr;
	Problems += bHas ? 1 : 0;
	Say(FString::Printf(TEXT("a general who can give no orders %s"), bHas ? TEXT("wears the whisk  WRONG") : TEXT("has no whisk")));
}
