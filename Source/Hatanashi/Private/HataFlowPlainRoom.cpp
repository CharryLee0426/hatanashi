#include "HataFlowPlainRoom.h"
#include "HataMarker.h"
#include "HataUnits.h"
#include "Hata/Ai.h"
#include "Hata/Run.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

namespace
{
	constexpr double PlainRoomEdge = 1150.0;

	void Solid(UWorld& World, const TCHAR* Mesh, const FVector& Where, const FVector& Scale, double Yaw = 0.0)
	{
		AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Where, FRotator(0.0, Yaw, 0.0));
		Actor->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
		Actor->SetActorScale3D(Scale);
	}

	struct FThing { const TCHAR* Id; double X, Y; int32 Order; float Radius; };
	void Mark(UWorld& World, EHataMarker Kind, const FVector& Where, int32 Order = 0, const FString& Id = FString(), float Radius = 150.0f, double Yaw = 0.0)
	{
		AHataMarker* Marker = World.SpawnActor<AHataMarker>(Where, FRotator(0.0, Yaw, 0.0));
		Marker->Kind = Kind;
		Marker->Order = Order;
		Marker->Id = *Id;
		Marker->Radius = Radius;
		Marker->SetActorLocationAndRotation(Where, FRotator(0.0, Yaw, 0.0));
	}

	void Things(UWorld& World, EHataMarker Kind, TConstArrayView<FThing> List)
	{
		for (const FThing& One : List) { Mark(World, Kind, FVector(One.X, One.Y, 0.0), One.Order, One.Id, One.Radius); }
	}

	// The field of the banner, with the horse and the carts that stop a charge. The numbers are those of DESIGN.md 4.3.
	void Field(UWorld& World)
	{
		Mark(World, EHataMarker::PlayerStart, FVector(-900.0, 0.0, 0.0));
		Mark(World, EHataMarker::Listen, FVector::ZeroVector);
		Mark(World, EHataMarker::EnemySpawn, FVector(450.0, 150.0, 0.0), 0, FString(), 150.0f, 180.0);
		Mark(World, EHataMarker::Point, FVector::ZeroVector, 0, TEXT("banner"), 30.0f, 180.0);
		const FVector Men[] = {FVector(-180.0, -240.0, 0.0), FVector(180.0, -240.0, 0.0), FVector(-240.0, 200.0, 0.0), FVector(260.0, 180.0, 0.0)};
		for (int32 i = 0; i < UE_ARRAY_COUNT(Men); ++i) { Mark(World, EHataMarker::Point, Men[i], i, TEXT("man"), 50.0f, (-Men[i]).Rotation().Yaw); }
		Things(World, EHataMarker::Point, {{TEXT("plant"), -600.0, 400.0, 0, 40.0f}, {TEXT("plant"), 650.0, 250.0, 1, 40.0f}, {TEXT("plant"), 50.0, -680.0, 2, 40.0f}});
		Mark(World, EHataMarker::Point, FVector(-1500.0, 0.0, 0.0), 0, TEXT("run"), 100.0f);
		Mark(World, EHataMarker::Point, FVector(1500.0, 0.0, 0.0), 1, TEXT("run"), 100.0f, 180.0);
		Things(World, EHataMarker::Cover, {{TEXT("horse"), 50.0, 600.0, 0, 115.0f}, {TEXT("cart"), -650.0, -810.0, 1, 115.0f}, {TEXT("cart"), 750.0, -730.0, 1, 115.0f}});
	}

	// The room under the keep, with the marks that ARCHITECTURE.md 14.1 asks for, where the test players of Tests/Core/BotsGenkei.h have them.
	void Keep(UWorld& World)
	{
		Mark(World, EHataMarker::PlayerStart, FVector(-850.0, 0.0, 0.0));
		Mark(World, EHataMarker::Listen, FVector::ZeroVector);
		Mark(World, EHataMarker::EnemySpawn, FVector(250.0, 0.0, 0.0), 0, FString(), 150.0f, 180.0);
		for (const FVector& Pillar : {FVector(424.0, 424.0, 0.0), FVector(-424.0, 424.0, 0.0), FVector(-424.0, -424.0, 0.0), FVector(424.0, -424.0, 0.0)})
		{
			Solid(World, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), Pillar + FVector(0.0, 0.0, 225.0), FVector(1.0, 1.0, 4.5));
			Mark(World, EHataMarker::Cover, Pillar, 0, TEXT("pillar"), 50.0f);
		}
		const auto Point = [&World](const TCHAR* Id, int32 Order, double X, double Y, double Yaw, float Radius) { Mark(World, EHataMarker::Point, FVector(X, Y, 0.0), Order, Id, Radius, Yaw); };
		Point(TEXT("window"), 0, -460.0, 990.0, -65.0, 50.0f);
		Point(TEXT("window"), 1, 0.0, 1090.0, -90.0, 50.0f);
		Point(TEXT("window"), 2, 460.0, 990.0, -115.0, 50.0f);
		Point(TEXT("plant"), 0, 0.0, 420.0, -90.0, 40.0f);
		Point(TEXT("plant"), 1, -364.0, -210.0, 0.0, 40.0f);
		Point(TEXT("plant"), 2, 364.0, -210.0, 180.0, 40.0f);
		Point(TEXT("attendant"), 0, 1000.0, -250.0, 180.0, 50.0f);
		Point(TEXT("attendant"), 1, -1000.0, -250.0, 0.0, 50.0f);
		Point(TEXT("desk"), 0, 300.0, 700.0, 90.0, 60.0f);
		Mark(World, EHataMarker::Npc, FVector(300.0, 830.0, 0.0), 0, TEXT("阿铃"), 170.0f, -90.0);
	}

	// Five lanes across the place, as DESIGN.md 4.1 has them.
	void Lanes(UWorld& World)
	{
		for (int32 i = 0; i < 5; ++i)
		{
			const double Y[] = {900.0, 400.0, 0.0, -400.0, -900.0};
			const float Half = i == 0 || i == 4 ? 300.0f : 200.0f;
			Mark(World, EHataMarker::Point, FVector(1300.0, Y[i], 0.0), 2 * i, TEXT("lane"), Half, 180.0);
			Mark(World, EHataMarker::Point, FVector(-1300.0, Y[i], 0.0), 2 * i + 1, TEXT("lane"), Half);
		}
	}
}

void HataPlainRoom::BuildHome(UWorld& World)
{
	for (int32 i = 0; i < 24; ++i) { Solid(World, TEXT("/Engine/BasicShapes/Cube.Cube"), FRotator(0.0, 15.0 * i, 0.0).Vector() * (PlainRoomEdge + 25.0) + FVector(0.0, 0.0, 140.0), FVector(0.4, 3.3, 2.8), 15.0 * i); }
	Mark(World, EHataMarker::PlayerStart, FVector(-850.0, 0.0, 0.0));
	Mark(World, EHataMarker::Listen, FVector::ZeroVector);
	Mark(World, EHataMarker::Npc, FVector(-200.0, 120.0, 0.0), 0, TEXT("阿铃"), 170.0f, 180.0);
	Solid(World, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(500.0, 0.0, 12.5), FVector(0.54, 0.84, 0.25));        // a bare table: the low one of the village has two bowls of its own, and here they are counted
	Mark(World, EHataMarker::Point, FVector(500.0, 0.0, 25.0), 0, TEXT("bowl"), 40.0f, 90.0);
	Mark(World, EHataMarker::Door, FVector(1000.0, 0.0, 0.0), 0, FString(), 200.0f, 180.0);
}

void HataPlainRoom::Build(UWorld& World, const hata::RoomDef* Room, const TArray<FString>& People, const hata::BossDef* Boss, bool bMen)
{
	const TCHAR* Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	constexpr int32 Sides = 24;
	const bool bBoss = Room && Room->kind == hata::RoomKind::Boss;
	const bool bField = bBoss && Boss && !Boss->men.empty(), bKeep = bBoss && Boss && Boss->summon.state == "genkei_men";
	const double Edge = bField ? 1700.0 : bKeep ? 1100.0 : bBoss ? 1225.0 : PlainRoomEdge;
	for (int32 i = 0; i < Sides; ++i)
	{
		const double Angle = 360.0 * i / Sides;
		Solid(World, Cube, FRotator(0.0, Angle, 0.0).Vector() * (Edge + 25.0) + FVector(0.0, 0.0, 140.0), FVector(0.4, FMath::Max(3.3, Edge * 0.0027), 2.8), Angle);
	}
	if (bField)
	{
		Field(World);
		return;
	}
	if (bKeep)
	{
		Keep(World);
		return;
	}
	if (bBoss)
	{
		// The gun platform, so that a boss who counts on lanes, racks and cover finds them. The numbers are those of DESIGN.md 4.1.
		Mark(World, EHataMarker::PlayerStart, FVector(-950.0, 0.0, 0.0));
		Mark(World, EHataMarker::Listen, FVector::ZeroVector);
		Lanes(World);
		Things(World, EHataMarker::Point, {{TEXT("rack"), 1050.0, 400.0, 0, 90.0f}, {TEXT("rack"), 1050.0, 0.0, 1, 90.0f}, {TEXT("rack"), 1050.0, -400.0, 2, 90.0f}});
		Things(World, EHataMarker::Cover, {{TEXT("bamboo"), 350.0, 430.0, 6, 90.0f}, {TEXT("bamboo"), 350.0, -430.0, 6, 90.0f}, {TEXT("bamboo"), 400.0, -850.0, 6, 90.0f}, {TEXT("bamboo"), -600.0, -400.0, 6, 90.0f},
			{TEXT("stone"), -500.0, 0.0, 0, 110.0f}, {TEXT("stone"), -650.0, 420.0, 0, 110.0f}, {TEXT("stone"), -300.0, -850.0, 0, 110.0f}, {TEXT("stone"), -250.0, 880.0, 0, 180.0f}});
		const FVector Ways[] = {FVector(300.0, 0.0, 0.0), FVector(850.0, -700.0, 0.0), FVector(850.0, 700.0, 0.0), FVector(0.0, -1100.0, 0.0), FVector(0.0, 1100.0, 0.0), FVector(-800.0, -750.0, 0.0), FVector(-800.0, 750.0, 0.0)};
		for (int32 i = 0; i < UE_ARRAY_COUNT(Ways); ++i)
		{
			Mark(World, EHataMarker::EnemySpawn, Ways[i], i);
		}
		return;
	}
	if (Room && Room->encounter.kind == hata::EncounterKind::StandGuard)
	{
		Lanes(World);
		Mark(World, EHataMarker::Point, FVector(-250.0, 0.0, 0.0), 0, TEXT("stand"), Room->encounter.radius * 100.0f);
	}
	if (Room && Room->encounter.kind == hata::EncounterKind::Warn)
	{
		for (int32 i = 0; i < Room->encounter.of; ++i)
		{
			const FVector House = FRotator(0.0, 65.0 + 290.0 * i / FMath::Max(1, Room->encounter.of - 1), 0.0).Vector() * 1020.0;
			Mark(World, EHataMarker::Point, House, i, TEXT("door"), 160.0f, (-House).Rotation().Yaw);
		}
		Things(World, EHataMarker::Point, {{TEXT("stack"), 0.0, 700.0, 0, 90.0f}, {TEXT("stack"), 0.0, -700.0, 1, 90.0f}, {TEXT("stack"), 600.0, 300.0, 2, 90.0f}});
	}
	if (Room && Room->encounter.kind == hata::EncounterKind::Seize)
	{
		Mark(World, EHataMarker::Point, FVector(300.0, 0.0, 0.0), 0, TEXT("banner"), 30.0f, 180.0);
	}
	if (Room && Room->encounter.kind == hata::EncounterKind::Rearguard)
	{
		Mark(World, EHataMarker::Point, FVector(-800.0, 0.0, 0.0), 0, TEXT("boat"), 100.0f, 180.0);
		Things(World, EHataMarker::Point, {{TEXT("post"), -320.0, -160.0, 0, 100.0f}, {TEXT("post"), -320.0, 160.0, 1, 100.0f}});
		for (int32 i = 0; i < Room->encounter.need; ++i) { Mark(World, EHataMarker::Point, FVector(-950.0, 250.0 - 100.0 * i, 0.0), i, TEXT("queue"), 50.0f, 180.0); }
	}
	if (Room && Room->encounter.kind == hata::EncounterKind::Bell)
	{
		Mark(World, EHataMarker::Point, FVector(300.0, 950.0, 0.0), 0, TEXT("bell"), 100.0f, -90.0);
	}
	if (Room && Room->encounter.kind == hata::EncounterKind::Settle)
	{
		// Without the way down to it, a `pace`: that is longer than this place.
		Mark(World, EHataMarker::Point, FVector(-850.0, 0.0, 0.0), 0, TEXT("stand"), 150.0f);
		for (int32 i = 0; i < 7; ++i)
		{
			const FVector Stake = i == 6 ? FVector(1020.0, 0.0, 0.0) : FRotator(0.0, 60.0 * i + 30.0, 0.0).Vector() * 560.0, Out = Stake.GetSafeNormal();
			Mark(World, EHataMarker::Point, Stake, i, TEXT("stake"), 15.0f, (-Out).Rotation().Yaw);
			// The point lies in front of its post, as in the map.
			Solid(World, Cylinder, Stake + Out * 60.0 + FVector(0.0, 0.0, 65.0), FVector(0.12, 0.12, 1.3));
			Mark(World, EHataMarker::Post, Stake + Out * 60.0, 0, FString(), 8.0f);
		}
	}
	const auto Offers = [Room](const char* Ground) { return Room && std::find(Room->ground.begin(), Room->ground.end(), Ground) != Room->ground.end(); };
	if (Offers("hide"))
	{
		Things(World, EHataMarker::Point, {{TEXT("hide"), 700.0, 640.0, 0, 90.0f}, {TEXT("hide"), 700.0, -640.0, 1, 90.0f}, {TEXT("hide"), -300.0, 860.0, 2, 90.0f}});
	}
	if (Offers("hide") && Offers("cover"))
	{
		// A shelf as in the corridor of books, and the place behind it, which is one only as long as it stands.
		Things(World, EHataMarker::Cover, {{TEXT("shelf"), -330.0, -790.0, 3, 95.0f}});
		Things(World, EHataMarker::Point, {{TEXT("hide_shelf"), -330.0, -870.0, 0, 90.0f}});
	}
	if (Offers("cover"))
	{
		Things(World, EHataMarker::Cover, {{TEXT("bamboo"), -80.0, 230.0, 4, 90.0f}, {TEXT("bamboo"), 320.0, -260.0, 4, 90.0f}, {TEXT("stone"), -520.0, -80.0, 0, 110.0f}});
		Mark(World, EHataMarker::Point, FVector(420.0, 480.0, 0.0), 0, TEXT("keg"), 35.0f);
	}
	for (int32 i = 0; bMen && i < 9; ++i) { Mark(World, EHataMarker::Point, FVector(-960.0 + 110.0 * (i % 3), 420.0 - 420.0 * (i / 3) + (i / 3 == 1 ? 150.0 : 0.0), 0.0), i, TEXT("roster"), 40.0f); }
	Mark(World, EHataMarker::PlayerStart, FVector(-850.0, 0.0, 0.0));
	Mark(World, EHataMarker::Listen, FVector::ZeroVector);
	for (const FVector& Post : {FVector(150.0, 420.0, 0.0), FVector(150.0, -420.0, 0.0), FVector(-420.0, 330.0, 0.0), FVector(-420.0, -330.0, 0.0), FVector(620.0, 0.0, 0.0)})
	{
		Solid(World, Cylinder, Post + FVector(0.0, 0.0, 150.0), FVector(0.36, 0.36, 3.0));
		Mark(World, EHataMarker::Post, Post, 0, FString(), 18.0f);
	}
	if (!Room)
	{
		const TCHAR* Ferry[] = {TEXT("寂舟"), TEXT("与市"), TEXT("嘉平"), TEXT("孩子"), TEXT("豁牙")};
		for (int32 i = 0; i < UE_ARRAY_COUNT(Ferry); ++i)
		{
			Mark(World, EHataMarker::Npc, FVector(-300.0 + 260.0 * i, i % 2 ? 620.0 : -620.0, 0.0), i, Ferry[i], 170.0f, i % 2 ? -90.0 : 90.0);
		}
		Mark(World, EHataMarker::Door, FVector(1000.0, 0.0, 0.0), 0, FString(), 200.0f, 180.0);
		return;
	}
	for (int32 i = 0; i < People.Num(); ++i)
	{
		Mark(World, EHataMarker::Npc, FVector(-820.0, 260.0 + 150.0 * i, 0.0), i, People[i], 170.0f);
	}
	const FVector Spawns[] = {FVector(500.0, 180.0, 0.0), FVector(500.0, -180.0, 0.0), FVector(300.0, 640.0, 0.0), FVector(300.0, -640.0, 0.0), FVector(850.0, 260.0, 0.0), FVector(850.0, -260.0, 0.0), FVector(-100.0, 850.0, 0.0), FVector(-100.0, -850.0, 0.0)};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Spawns); ++i)
	{
		Mark(World, EHataMarker::EnemySpawn, Spawns[i], i);
	}
	Mark(World, EHataMarker::Reward, FVector(0.0, 0.0, 0.0), 0, FString(), 180.0f);
	for (size_t i = 0; Room->kind != hata::RoomKind::Hidden && i < Room->clueFlags.size(); ++i)
	{
		Mark(World, EHataMarker::Clue, FVector(-150.0, 800.0 - 300.0 * static_cast<double>(i), 0.0), static_cast<int32>(i), HataUnits::ToText(Room->clueFlags[i]), 160.0f);
	}
	for (int32 i = 0; i < 3; ++i)
	{
		Mark(World, EHataMarker::Door, FVector(1020.0, -330.0 + 330.0 * i, 0.0), i, FString(), 170.0f, 180.0);
	}
}
