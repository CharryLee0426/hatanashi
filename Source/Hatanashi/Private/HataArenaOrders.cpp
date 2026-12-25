// Whom an order has called: where he comes in, what stands in for the hands of the rules while he is there, and where his body goes when he has walked off.
// The rules of the orders are in HataCore/Private/Orders.cpp; ARCHITECTURE.md 14.3 says who calls whom.
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Engine/World.h"

namespace
{
	constexpr double FarthestBehind = 800.0;                // from their leader, and on the same ground as he: ARCHITECTURE.md 14.3
	constexpr double FreeEnough = 300.0;                    // a way that leads so far from him is good, and nobody looks for a longer one
	constexpr double AtHisBack = 100.0;                     // where no way leads anywhere: right behind him
	constexpr int32 WalksOffFor = 120, WalksOffAtLeast = 20;            // steps until his body is taken away; sooner when nobody sees him
	const char* const NewMan = "ally_newcomer";           // CombatWorld::Reinforce, in the fight with the last boss

	FVector LevelWay(const FVector& V) { return FVector(V.X, V.Y, 0.0); }
	bool WalksOff(const hata::Fighter& F) { return F.ordered && F.out && F.phase != hata::Phase::Dead; }
}

// While the picture is black: any of them can be called at any moment. Whoever has walked off and is called again gets the same body once more.
void AHataArena::PrepareOrdered()
{
	const hata::Baton* Baton = Combat->Orders();
	if (!Baton)
	{
		return;
	}
	const double Before = FPlatformTime::Seconds();
	for (const std::string& Id : Baton->men) { Prepare(Id, 1); }
	if (BossDef.IsSet()) { Prepare(NewMan, 2); }
	UE_LOG(LogHata, Display, TEXT("Arena: %d bodies for those who can be called, in %.0f ms"), static_cast<int32>(Baton->men.size()) + (BossDef.IsSet() ? 2 : 0), (FPlatformTime::Seconds() - Before) * 1000.0);
}

// The rules want him five metres behind his leader. He comes in as far along that line as somebody could walk from the leader's feet, so he is on the same ground and
// finds his way; when something is right behind them, along the freest of the lines beside it.
FHataGround::FFooting AHataArena::ComesFrom(const FVector& Wanted, double Radius) const
{
	const FHataGround::FFooting& Leader = States[PlayerId].Footing;
	const FVector Line = LevelWay(Wanted - Leader.Feet).GetClampedToMaxSize(FarthestBehind);
	FHataGround::FFooting Best = Leader;
	double Farthest = -1.0;
	for (const double Turn : {0.0, 35.0, -35.0, 70.0, -70.0, 110.0, -110.0})
	{
		FHataGround::FFooting There;
		CanStand(Leader, Leader.Feet + Line.RotateAngleAxis(Turn, FVector::UpVector), Radius, There);
		const double Away = FVector::Dist2D(There.Feet, Leader.Feet);
		if (Away > Farthest + 50.0)
		{
			Best = There;
			Farthest = Away;
		}
		if (Farthest >= FreeEnough)
		{
			return Best;
		}
	}
	if (Farthest < AtHisBack)
	{
		CanStand(Leader, Leader.Feet - FRotator(0.0, States[PlayerId].Yaw, 0.0).Vector() * AtHisBack, Radius, Best);
	}
	return Best;
}

void AHataArena::BringOrdered(const hata::WorldEvent& Event)
{
	const hata::EnemyDef* Man = Session->FindEnemy(Event.id);
	const hata::OrdersDef& Orders = Combat->Find(PlayerId)->def.orders;
	if (!Man)
	{
		UE_LOG(LogHata, Error, TEXT("Unknown friend %s"), *HataUnits::ToText(Event.id));       // the rules wait three seconds for him, and then no longer
		return;
	}
	const FHataGround::FFooting There = ComesFrom(HataUnits::ToWorld(Event.at, States[PlayerId].Footing.Feet.Z), Orders.man.radius * HataUnits::CmPerMetre);
	const hata::FighterId Id = Combat->AddOrdered(Man->fighter, Event.thing, HataUnits::ToCore(There.Feet));
	if (Id == hata::kNoFighter)
	{
		return;                                             // the order is over by now
	}
	const hata::Fighter& F = *Combat->Find(Id);
	const double Yaw = HataUnits::ToRotation(F.facing).Yaw;
	FBody& Body = States.AddDefaulted_GetRef();
	check(States.Num() == Id + 1);
	Body.Actor = BodyFor(F.def.id, FText::FromString(HataUnits::ToText(Man->displayName)), F.def.radius, There.Feet, Yaw);
	Body.Enemy = Man;
	Body.Footing = Body.Free = Body.Anchor = There;
	Body.FeetBefore = Body.Post = There.Feet;
	Body.Yaw = Body.YawBefore = Yaw;
	Bodies.Add(Id, Body.Actor);
	Body.Actor->CoreId = Id;
}

// He is in nobody's way any more and nobody can lock on to him. When nobody sees him, or after two seconds, his body waits for the next time he is called.
void AHataArena::SeeOrderedOff()
{
	const AHataCharacter* Hero = Player.Get();
	for (int32 Id = 0; Id < States.Num(); ++Id)
	{
		FBody& Body = States[Id];
		AHataFighter* Actor = Body.Actor.Get();
		if (!WalksOff(*Combat->Find(Id)) || !Actor)
		{
			continue;
		}
		++Body.WalkedOff;
		if (Body.WalkedOff < WalksOffFor && (Body.WalkedOff < WalksOffAtLeast || (Hero && Hero->IsOnScreen(*Actor))))
		{
			continue;
		}
		Actor->SetActorHiddenInGame(true);
		Actor->SetActorLocation(States[PlayerId].Footing.Feet - FVector(0.0, 0.0, 2000.0), false, nullptr, ETeleportType::TeleportPhysics);
		Actor->CoreId = hata::kNoFighter;
		Reserve.Emplace(HataUnits::ToText(Body.Enemy->fighter.id), Actor);
		Bodies.Remove(Id);
		Body.Actor = nullptr;                               // his place in the world stays, and nobody asks him anything any more
	}
}

bool AHataArena::HasGone(hata::FighterId Id) const { return States[Id].WalkedOff > 0 && !States[Id].Actor.IsValid(); }

int32 AHataArena::OrdersLeft() const
{
	const hata::Baton* Baton = Combat ? Combat->Orders() : nullptr;
	const bool bHas = Baton && !Baton->away && Session.IsValid();
	return !bHas ? INDEX_NONE : bQuiet ? Session->Profile().run.orders : Baton->left;
}
