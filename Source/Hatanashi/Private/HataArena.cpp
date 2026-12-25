#include "HataArena.h"
#include "HataArenaThings.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataMarker.h"
#include "HataScreens.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "CollisionQueryParams.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	constexpr double StepSeconds = 1.0 / hata::kTicksPerSecond;
	constexpr int32 MaxStepsPerFrame = 4;
	constexpr int32 PlacesPerFrame = 40;            // of the map of the ground
	constexpr double LiftLastsFor = 0.07;           // seconds in which a body is drawn up or down to its feet
	constexpr double ShotHeight = 130.0, SpearHeight = 110.0, ChestHeight = 115.0;
	constexpr double PushPerStep = 10.0;            // two bodies that overlap part at this speed
	constexpr int32 MostBodies = 7, MostWithBoss = 6;   // that can still move, his own among them
	constexpr int32 StateOfGoal = 60;               // steps in which somebody shows what the goal has him do, as long as he does nothing else
	constexpr double PoleAtKnee = 45.0, PoleAtChest = 110.0, PoleRadius = 9.0;       // where a wall is looked for between him and the banner he plants
	constexpr double KickReach = 150.0;             // how near a pot lies that he kicks instead of striking at nothing

	const hata::MoveDef* CurrentMove(const hata::Fighter& F) { return F.moveIndex >= 0 ? &F.def.moves[static_cast<size_t>(F.moveIndex)] : nullptr; }
	bool IsAlive(const hata::Fighter& F) { return hata::InFight(F) && F.health > 0.0f; }
	FVector Flat(const FVector& V) { return FVector(V.X, V.Y, 0.0); }

	// Distance along a unit direction at which a point first comes within Radius of a circle's centre; negative when it does not.
	double EnterCircle(const FVector& From, const FVector& Direction, const FVector& Centre, double Radius)
	{
		const FVector Offset = Flat(Centre - From);
		const double Along = Offset | Direction, Aside = Offset.SizeSquared() - Along * Along, Inside = Radius * Radius - Aside;
		return Inside < 0.0 || Along < 0.0 ? -1.0 : FMath::Max(0.0, Along - FMath::Sqrt(Inside));
	}
}

AHataArena::AHataArena()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	SetCanBeDamaged(false);
}

void AHataArena::EndPlay(const EEndPlayReason::Type Reason)
{
	Retire();
	Super::EndPlay(Reason);
}

// ---- Setting up a room ----------------------------------------------------------------------------------------------------

void AHataArena::Begin(UHataSession& InSession, AHataCharacter& InPlayer, const FHataFight& Fight)
{
	Session = &InSession;
	Player = &InPlayer;
	hata::RunState& Run = InSession.Edit().run;
	const uint64 Seed = Run.seed * 31 + static_cast<uint64>(Run.depth) * 7919 + (Fight.bReturning ? 1 : 0);
	Random = hata::Rng(Seed);
	Plan = Fight.Plan;
	Tokens.Emplace(hata::AttackersAllowed(hata::CombatWorld(), Plan.extraAttackers));
	Combat = MakeUnique<hata::CombatWorld>();
	Ignoring = FCollisionQueryParams(SCENE_QUERY_STAT(HataArena), false, &InPlayer);

	TArray<const AHataMarker*> Spawns;
	FVector Start = InPlayer.Feet();
	double StartYaw = InPlayer.GetActorRotation().Yaw;
	for (TActorIterator<AHataMarker> It(GetWorld()); It; ++It)
	{
		if (It->Kind == EHataMarker::EnemySpawn) { Spawns.Add(*It); }
		if (It->Kind == EHataMarker::Post) { Posts.Add({It->GetActorLocation(), static_cast<double>(It->Radius)}); }
		if (It->Kind == EHataMarker::PlayerStart) { Start = It->GetActorLocation(); StartYaw = It->GetActorRotation().Yaw; }
	}
	Spawns.Sort([](const AHataMarker& A, const AHataMarker& B) { return A.Order < B.Order; });
	for (const AHataMarker* Marker : Spawns)
	{
		SpawnPoints.Add(OnGround(Marker->GetActorLocation()));
	}
	Start = OnGround(Start);

	const hata::FighterDef Def = InSession.BuildPlayer();
	PlayerId = Combat->Add(Def, hata::Team::Player, HataUnits::ToCore(Start), HataUnits::ToFacing(FRotator(0.0, StartYaw, 0.0)));
	InSession.Director().HandBaton(*Combat, PlayerId);
	bMayPlant = Def.canPlant;
	FBody& Mine = States.AddDefaulted_GetRef();
	Mine.Actor = &InPlayer;
	Mine.Footing = Mine.Free = Mine.Anchor = {Start, Start.Z};
	Mine.FeetBefore = Start;
	Mine.Yaw = Mine.YawBefore = StartYaw;
	Bodies.Add(PlayerId, &InPlayer);
	InPlayer.CoreId = PlayerId;
	InPlayer.Appear(TEXT("player"), FText::FromString(TEXT("左吉")), Def.radius, InSession.Profile().rank);
	InPlayer.EnterArena(*this, InSession);

	PutUpThings();
	if (Fight.Goal.kind != hata::EncounterKind::None)
	{
		GoalDef = Fight.Goal;
		Director.Start(GoalDef, Points, Fight.Group, InSession.Content().threatCosts, Seed);
		bGoal = Director.State().running;                    // false: the map lacks what it needs. Then it is a fight like any other, but that must not go unnoticed
		if (!bGoal) { Missing.Add(FString::Printf(TEXT("a place that goal %d needs"), static_cast<int32>(GoalDef.kind))); }
	}
	if (bGoal && hata::ReplacesPlan(GoalDef.kind))
	{
		Plan.enemies.clear();                                // nobody stands there: they come when the goal calls them
		Plan.waves.clear();
		Plan.veteran = -1;
	}
	for (size_t i = 0; i < Plan.enemies.size(); ++i)
	{
		FVector Where = Start + FRotator(0.0, StartYaw, 0.0).Vector() * 700.0;
		if (!SpawnPoints.IsEmpty())
		{
			Where = SpawnPoints[static_cast<int32>(i) % SpawnPoints.Num()];
		}
		if (static_cast<int32>(i) >= SpawnPoints.Num())
		{
			Where += FRotator(0.0, 137.5 * static_cast<double>(i), 0.0).Vector() * 130.0;
		}
		const bool bKnowsHim = static_cast<int32>(i) == Plan.veteran;
		VeteranId = bKnowsHim ? static_cast<hata::FighterId>(States.Num()) : VeteranId;
		AddEnemy(Plan.enemies[i], OnGround(Where), bKnowsHim ? Plan.veteranHealth : 1.0f, bKnowsHim ? Plan.veteranPosture : 1.0f);
	}
	SeatTheMen();
	// Whoever comes later is made now, while the picture is black: reading a body in the middle of a fight would hold it up. After those who
	// are there from the beginning, for these would take the bodies.
	if (bGoal && hata::ReplacesPlan(GoalDef.kind))
	{
		for (const std::string& Id : GoalDef.men) { Prepare(Id, 1); }
		for (const std::string& Id : Fight.Group) { Prepare(Id, 1); }
		if (GoalDef.kind == hata::EncounterKind::Rearguard) { PrepareWaves(Fight.Group); }
	}
	else if (bGoal)
	{
		if (!GoalDef.runner.empty()) { Prepare(GoalDef.runner, 1); }        // one man more is on his way
		for (const std::string& Id : Director.Called()) { Prepare(Id, 1); }  // and if he gets there, these
	}
	for (const hata::WaveDef& Wave : Plan.waves)
	{
		for (const std::string& Id : Wave.enemies) { if (Fight.bInSight) { Await(Id); } else { Prepare(Id, 1); } }
	}
	if (BossDef.IsSet())
	{
		Prepare(BossDef->summon.enemyId, BossDef->summon.count * 2);          // he can call twice
		Things->Expect(TEXT("rack"));                                          // he puts them up with his first thought, but he speaks before that
		PassThings();
	}
	PrepareOrdered();
	Effects = MakeUnique<hata::BoonEffects>(Fight.bReturning ? InSession.ContentForReturn() : InSession.Content(), Run);
	Effects->EnterRoom(*Combat, PlayerId);
	AddTickPrerequisiteActor(InPlayer.GetController());
	LookAtGround();
}

// The markers of things and places. The core learns them once, before the first step.
void AHataArena::PutUpThings()
{
	TArray<const AHataMarker*> Covers, Named;
	for (TActorIterator<AHataMarker> It(GetWorld()); It; ++It)
	{
		if (It->Kind == EHataMarker::Cover) { Covers.Add(*It); }
		if (It->Kind == EHataMarker::Point) { Named.Add(*It); }
	}
	// The order in which a map gives its actors means nothing, and must not decide anything.
	Covers.Sort([](const AHataMarker& A, const AHataMarker& B)
	{
		const FVector One = A.GetActorLocation(), Two = B.GetActorLocation();
		return One.X != Two.X ? One.X < Two.X : One.Y < Two.Y;
	});
	Named.Sort([](const AHataMarker& A, const AHataMarker& B) { return A.Id != B.Id ? A.Id.LexicalLess(B.Id) : A.Order < B.Order; });

	TArray<FHataArenaThings::FPlace> Places;
	const auto Place = [&Places](const AHataMarker* Marker) { Places.Add({Marker->Id, Marker->GetActorLocation(), Marker->GetActorRotation().Yaw, Marker->Radius}); };
	for (const AHataMarker* Marker : Covers)
	{
		hata::PropDef Cover;
		Cover.at = HataUnits::ToCore(Marker->GetActorLocation());
		Cover.radius = Marker->Radius / static_cast<float>(HataUnits::CmPerMetre);
		Cover.hits = Marker->Order;
		Cover.tag = HataUnits::ToStd(Marker->IdText());
		for (const hata::PropDef& Known : Session->Things())                    // what blades can do to it as well; how many shots it withstands is written on the marker
		{
			if (Known.kind == hata::PropKind::Cover && Known.tag == Cover.tag && Cover.hits > 0) { Cover.posture = Known.posture; }
		}
		Combat->AddProp(Cover);
		Place(Marker);
	}
	for (const AHataMarker* Marker : Named)
	{
		const std::string Id = HataUnits::ToStd(Marker->IdText());
		Points.push_back({Id, Marker->Order, HataUnits::ToCore(Marker->GetActorLocation()), HataUnits::ToFacing(Marker->GetActorRotation()), Marker->Radius / static_cast<float>(HataUnits::CmPerMetre)});
		Place(Marker);
		// Racks belong to a boss, who puts them up himself. What combat/props.json has numbers for stands there from the start.
		for (const hata::PropDef& Known : Session->Things())
		{
			if (Known.tag == Id)
			{
				hata::PropDef Thing = Known;
				Thing.at = Points.back().at;
				Combat->AddProp(Thing);
			}
		}
	}
	Combat->SetPoints(Points);
	Things = MakeShared<FHataArenaThings>();
	Things->Begin(*this, MoveTemp(Places));
	Things->Follow(*Combat, States[PlayerId].Footing.Feet.Z);
	PassThings();
}

void AHataArena::PassThings()
{
	Overhead = Ignoring;
	Things->LeaveOut(Overhead);
}

AHataFighter* AHataArena::BodyFor(const std::string& DefId, const FText& Name, float RadiusMetres, const FVector& Feet, double Yaw)
{
	const FString Id = HataUnits::ToText(DefId);
	const FVector Middle = Feet + FVector(0.0, 0.0, AHataFighter::HalfHeight);
	const int32 Ready = Reserve.IndexOfByPredicate([&Id](const TPair<FString, TWeakObjectPtr<AHataFighter>>& One) { return One.Key == Id && One.Value.IsValid(); });
	if (Ready != INDEX_NONE)
	{
		AHataFighter* Actor = Reserve[Ready].Value.Get();
		Reserve.RemoveAt(Ready);
		Actor->SetActorLocationAndRotation(Middle, FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		Actor->SetActorHiddenInGame(false);
		return Actor;
	}
	const double Before = FPlatformTime::Seconds();
	AHataFighter* Actor = MakeBody(Id, Name, RadiusMetres, Middle, Yaw);
	if (Steps > 0)                                                  // nobody knew that so many would come
	{
		UE_LOG(LogHata, Display, TEXT("A body for %s is made in the middle of the fight, in %.1f ms"), *Id, (FPlatformTime::Seconds() - Before) * 1000.0);
	}
	return Actor;
}

AHataFighter* AHataArena::MakeBody(const FString& Id, const FText& Name, float RadiusMetres, const FVector& Middle, double Yaw)
{
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHataFighter* Actor = GetWorld()->SpawnActor<AHataFighter>(Middle, FRotator(0.0, Yaw, 0.0), Always);
	Ignoring.AddIgnoredActor(Actor);                          // others walk around those who fight by themselves, see MoveAll
	Overhead.AddIgnoredActor(Actor);
	const FString Room = HataUnits::ToText(Session->Profile().run.roomId), Look = HataBodies::LookIn(Id, Room);
	const FHataBody* Row = HataBodies::Find(Look);
	const FString First = Worn.Contains(Look) ? FString() : HataBodies::FirstIn(Look, Room, Session->Profile());
	Worn.Add(Look);
	const bool bOtherName = Row && !Row->InsteadOf.IsEmpty() && !Row->Names.IsEmpty();         // the same soldier, but on the other side of the border
	Actor->Appear(First.IsEmpty() ? Look : First, bOtherName ? FText::FromString(Row->Names[0]) : Name, RadiusMetres, hata::Rank::Peasant);
	return Actor;
}

void AHataArena::Prepare(std::string_view Id, int32 Count)
{
	const hata::EnemyDef* Enemy = Session->FindEnemy(Id);
	for (int32 i = 0; Enemy && i < Count; ++i)
	{
		const FString Kind = HataUnits::ToText(Enemy->fighter.id);
		const FVector Aside = States[PlayerId].Footing.Feet - FVector(0.0, 0.0, 2000.0);       // unseen, and far below the ground
		AHataFighter* Actor = MakeBody(Kind, FText::FromString(HataUnits::ToText(Enemy->displayName)), Enemy->fighter.radius, Aside, 0.0);
		Actor->SetActorHiddenInGame(true);
		Reserve.Emplace(Kind, Actor);
	}
}

// At the ferry more of them come than the group has men, drawn from it one by one: one more of every kind, and two of the cheapest.
void AHataArena::PrepareWaves(const std::vector<std::string>& Group)
{
	const auto CostOf = [this](const std::string& Id) { for (const auto& [Name, Cost] : Session->Content().threatCosts) { if (Name == Id) { return Cost; } } return 0; };
	const std::string* Cheapest = nullptr;
	for (auto It = Group.begin(); It != Group.end(); ++It)
	{
		if (std::find(Group.begin(), It, *It) != It) { continue; }
		Prepare(*It, 1);
		Cheapest = !Cheapest || CostOf(*It) < CostOf(*Cheapest) ? &*It : Cheapest;
	}
	if (Cheapest) { Prepare(*Cheapest, 1); }
}

void AHataArena::AddEnemy(std::string_view Id, const FVector& Feet, float Health, float Posture, int32 ForPoint, hata::Team Side)
{
	const hata::EnemyDef* Enemy = Session->FindEnemy(Id);
	const hata::BossDef* Leader = Enemy ? nullptr : Session->FindBoss(Id);
	if (!Enemy && !Leader)
	{
		UE_LOG(LogHata, Error, TEXT("Unknown enemy %s"), *HataUnits::ToText(std::string(Id)));
		return;
	}
	const FVector Toward = Flat(States[PlayerId].Footing.Feet - Feet);
	const double Yaw = Side == hata::Team::Player && ForPoint >= 0 && ForPoint < static_cast<int32>(Points.size()) ? HataUnits::ToRotation(Points[static_cast<size_t>(ForPoint)].facing).Yaw
		: Toward.IsNearlyZero() ? 0.0 : Toward.Rotation().Yaw;
	const hata::Vec2 Facing = HataUnits::ToFacing(FRotator(0.0, Yaw, 0.0));
	std::vector<hata::FighterId> Added;
	if (Leader)
	{
		// Whichever parts of him have been won against before are shorter: the same one for the world, for his brain and for his bar.
		BossDef = hata::BossFor(Session->Profile(), *Leader, Session->Profile().run.chapterId);
		Added = hata::AddBoss(*Combat, *BossDef, HataUnits::ToCore(Feet), Facing);
	}
	else
	{
		hata::FighterDef Def = Enemy->fighter;
		Def.maxHealth *= Health;
		Def.maxPosture *= Posture;
		if (Side == hata::Team::Enemy && (ForPoint != INDEX_NONE || (bGoal && GoalDef.kind == hata::EncounterKind::HoldBanner))) { Director.Shape(Def); }
		Added.push_back(Combat->Add(Def, Side, HataUnits::ToCore(Feet), Facing));
	}
	for (size_t i = 0; i < Added.size(); ++i)
	{
		const hata::Fighter& F = *Combat->Find(Added[i]);
		const std::string& Name = Enemy ? Enemy->displayName : i < Leader->members.size() ? Leader->members[i].displayName : Leader->displayName;
		const FVector Place = i == 0 && (Enemy || Leader->members.empty()) ? Feet : OnGround(HataUnits::ToWorld(F.position, Feet.Z));
		FBody& Body = States.AddDefaulted_GetRef();
		check(States.Num() == Added[i] + 1);
		Body.Actor = BodyFor(F.def.id, FText::FromString(HataUnits::ToText(Name)), F.def.radius, Place, Yaw);
		Body.Enemy = Enemy;
		Body.bBoss = Leader != nullptr;
		Body.Footing = Body.Free = Body.Anchor = {Place, Place.Z};
		Body.FeetBefore = Body.Post = Place;
		Body.Yaw = Body.YawBefore = Yaw;
		if (Leader)
		{
			BossIds.Add(Added[i]);
		}
		Bodies.Add(Added[i], Body.Actor);
		Body.Actor->CoreId = Added[i];
	}
	if (ForPoint != INDEX_NONE)
	{
		Director.Joined(*Combat, Added[0], ForPoint);
		Rises(Added[0]);
		Carries(Added[0], ForPoint);
	}
}

// Each on his point, looking the way it looks. The core has the banner stand and makes them sit down.
void AHataArena::SeatTheMen()
{
	if (!BossDef.IsSet() || BossDef->men.empty() || BossIds.IsEmpty())
	{
		return;
	}
	std::vector<hata::FighterId> Men;
	for (size_t i = 0; i < BossDef->men.size(); ++i)
	{
		const auto Place = std::find_if(Points.begin(), Points.end(), [i](const hata::PointDef& Point) { return Point.id == "man" && Point.order == static_cast<int>(i); });
		if (Place == Points.end())
		{
			Missing.Add(FString::Printf(TEXT("a place for man %d of %s"), static_cast<int32>(i), *HataUnits::ToText(BossDef->fighter.id)));
			continue;
		}
		AddEnemy(BossDef->men[i].enemyId, OnGround(HataUnits::ToWorld(Place->at, States[PlayerId].Footing.Feet.Z)));
		const hata::FighterId Id = States.Num() - 1;
		States[Id].Yaw = States[Id].YawBefore = HataUnits::ToRotation(Place->facing).Yaw;
		Combat->FindMutable(Id)->facing = Place->facing;
		if (AHataFighter* Actor = States[Id].Actor.Get()) { Actor->DisplayName = FText::FromString(HataUnits::ToText(BossDef->men[i].name)); }
		Men.push_back(Id);
		FieldMen.Add(Id);
	}
	hata::SeatField(*Combat, *BossDef, BossIds[0], Men);
	for (const hata::FighterId Id : FieldMen) { States[Id].Mechanic = HataUnits::ToText(std::string(Combat->Seated(Id))); }        // so in the first picture as well
}

// The men of the mound come out of the ground, and get up from it again and again.
void AHataArena::Rises(hata::FighterId Id)
{
	if (bGoal && GoalDef.kind == hata::EncounterKind::Settle && States.IsValidIndex(Id) && Director.PointOf(Id) >= 0)
	{
		States[Id].Shows = TEXT("mound_rise");
		States[Id].ShowsFor = StateOfGoal;
	}
}

FVector AHataArena::Seeks(int32 Id) const
{
	if (const hata::PointDef* Middle = States[Id].bGoesBack ? MiddleOfTheMound() : nullptr)
	{
		return HataUnits::ToWorld(Middle->at, States[Id].Footing.Feet.Z);
	}
	const int32 Point = bGoal && Director.Leads(Id) ? Director.PointOf(Id) : INDEX_NONE;
	if (Point >= 0 && Point < static_cast<int32>(Points.size()))
	{
		return HataUnits::ToWorld(Points[static_cast<size_t>(Point)].at, States[Id].Footing.Feet.Z);
	}
	const hata::OrderMan* Task = Combat->OrderOf(Id);
	if (Task && Combat->Orders()->kind == hata::OrderKind::Shield)
	{
		return States[PlayerId].Footing.Feet;                    // his place is before his leader
	}
	const bool bHis = Id != PlayerId && Combat->Find(Id)->team == hata::Team::Player;
	const hata::Fighter* Foe = Combat->Find(States[Id].Target);
	return Foe && IsAlive(*Foe) ? States[Foe->id].Footing.Feet : bHis ? States[Id].Post : States[PlayerId].Footing.Feet;
}

FVector AHataArena::WayIn(bool bFarthest, const hata::PointDef* His) const
{
	const FVector Hero = His ? HataUnits::ToWorld(His->at, States[PlayerId].Footing.Feet.Z) : States[PlayerId].Footing.Feet;
	const FVector* Best = nullptr;
	double BestScore = -1.0;
	for (const FVector& Point : SpawnPoints)
	{
		double Nearest = 1.0e9;
		for (int32 Id = 0; Id < States.Num(); ++Id)
		{
			if (IsAlive(*Combat->Find(Id)))
			{
				Nearest = FMath::Min(Nearest, FVector::Dist2D(States[Id].Footing.Feet, Point));
			}
		}
		const double Score = (Nearest > 150.0 ? 1.0e6 : 0.0) + FMath::Min(FVector::Dist2D(Hero, Point), bFarthest ? 1.0e5 : 900.0) + FMath::Min(Nearest, 300.0) * 0.1;
		if (Score > BestScore)
		{
			Best = &Point;
			BestScore = Score;
		}
	}
	return Best ? *Best : OnGround(Hero + FVector(800.0, 200.0 * (States.Num() % 3), 0.0));
}

// Whom a boss calls comes from the edge of the place: a spawn marker that nobody stands on, and not beside the player. Where the map names
// lanes and racks, guns cover the ground, and only the point that is farthest away gives him the time to see who is coming.
// Where the map has doors for his attendants, each of them comes through one of his own.
void AHataArena::Summon()
{
	for (int32 i = 0; i < BossDef->summon.count && Standing() < MostWithBoss; ++i)
	{
		const auto Door = std::find_if(Points.begin(), Points.end(), [i](const hata::PointDef& Point) { return Point.id == "attendant" && Point.order == i; });
		AddEnemy(BossDef->summon.enemyId, Door != Points.end() ? OnGround(HataUnits::ToWorld(Door->at, States[PlayerId].Footing.Feet.Z)) : WayIn(!Points.empty()));
	}
}

// The next wave of the plan is called when few enough are left, and is there some steps later.
void AHataArena::NextWave()
{
	if (NextOfPlan >= Plan.waves.size())
	{
		return;
	}
	const hata::WaveDef& Wave = Plan.waves[NextOfPlan];
	if (HornFor < 0)
	{
		// Whoever lies there and can still be called up is not gone: nobody comes in his place yet.
		const std::vector<hata::Fighter>& All = Combat->Fighters();
		const auto Left = std::count_if(All.begin(), All.end(), [](const hata::Fighter& F) { return F.team == hata::Team::Enemy && hata::StillCounts(F); });
		if (!Waiting.empty() || Left > Wave.whenLeft)
		{
			return;
		}
		HornFor = Wave.after;
		OnWave.Broadcast(Wave.after > 0);
	}
	if (HornFor-- > 0)
	{
		return;
	}
	Waiting.insert(Waiting.end(), Wave.enemies.begin(), Wave.enemies.end());
	HornFor = -1;
	++NextOfPlan;
}

void AHataArena::LetIn()
{
	// Whoever stays at the ferry has stood there all the time: he waits for nobody's place.
	while (!Coming.IsEmpty() && (Coming[0].Side == hata::Team::Player || Standing() < MostBodies))
	{
		const auto [Point, Id, Side] = Coming[0];
		Coming.RemoveAt(0);
		const bool bKnown = Point >= 0 && Point < static_cast<int32>(Points.size());
		if (Side == hata::Team::Player && bKnown)
		{
			AddEnemy(Id, OnGround(HataUnits::ToWorld(Points[static_cast<size_t>(Point)].at, States[PlayerId].Footing.Feet.Z)), 1.0f, 1.0f, Point, Side);
			continue;
		}
		AddEnemy(Id, WayIn(bKnown, bKnown ? &Points[static_cast<size_t>(Point)] : nullptr), 1.0f, 1.0f, Point, Side);
	}
	while (!Waiting.empty() && Standing() < (BossDef.IsSet() ? MostWithBoss : MostBodies))
	{
		const std::string Id = Waiting.front();
		Waiting.erase(Waiting.begin());
		if (!StepsForward(Id)) { AddEnemy(Id, WayIn(false)); }
	}
}

void AHataArena::AskGoal()
{
	if (!bGoal || !Director.State().running)
	{
		return;
	}
	bool bGoes = false;
	for (const hata::EncounterEvent& Event : Director.Step(*Combat, PlayerId, StillToCome()))
	{
		if (Event.kind == hata::EncounterEvent::Kind::Wave)
		{
			Waiting.insert(Waiting.end(), Event.enemies.begin(), Event.enemies.end());
		}
		if (Event.kind == hata::EncounterEvent::Kind::Comes && !Event.enemies.empty())
		{
			Coming.Add({Event.point, Event.enemies.front(), Event.side});
		}
		if (Event.kind == hata::EncounterEvent::Kind::Seized && States.IsValidIndex(Event.who))
		{
			Combat->SitDown(Event.who);                      // the one next to the banner that has been taken: ThinkAll shows it
		}
		bGoes |= Event.kind == hata::EncounterEvent::Kind::Left && GoalDef.kind == hata::EncounterKind::Rearguard;
		if (Event.kind == hata::EncounterEvent::Kind::Settled && States.IsValidIndex(Event.who) && Combat->SitDown(Event.who))
		{
			FBody& Body = States[Event.who];
			Body.bSat = true;
			Body.Mechanic = TEXT("mound_settle");
			OnMechanic.Broadcast(Body.Actor.Get(), Body.Mechanic);
			SettleDown(Event.who, Event.point);
		}
		if (Event.kind == hata::EncounterEvent::Kind::Bell && States.IsValidIndex(Event.who))
		{
			States[Event.who].Shows = TEXT("bell_ring");
			States[Event.who].ShowsFor = StateOfGoal;
		}
		bGoalWell |= Event.kind == hata::EncounterEvent::Kind::Done && Event.well;
		OnGoal.Broadcast(Event);
	}
	if (bGoes)
	{
		// He has gone on board himself. Whoever still stands on the bank does not count any more, and nobody comes after them.
		Waiting.clear();
		Coming.Reset();
		bQuiet = true;
		OnQuiet.Broadcast();
	}
}

int32 AHataArena::StillToCome() const
{
	size_t Count = Waiting.size();
	for (const FComing& One : Coming) { Count += One.Side == hata::Team::Enemy; }
	for (size_t i = NextOfPlan; i < Plan.waves.size(); ++i)
	{
		Count += Plan.waves[i].enemies.size();
	}
	return static_cast<int32>(Count);
}

int32 AHataArena::Standing() const
{
	const std::vector<hata::Fighter>& All = Combat->Fighters();
	return static_cast<int32>(std::count_if(All.begin(), All.end(), [](const hata::Fighter& F) { return IsAlive(F) || (F.phase == hata::Phase::Down && !F.out); }));
}

// Nobody is left, nobody is on his way, and what the room asked for is over. Whoever lies on the ground may stand up again.
bool AHataArena::Decided() const
{
	const std::vector<hata::Fighter>& All = Combat->Fighters();
	return StillToCome() == 0 && !Director.State().running && std::none_of(All.begin(), All.end(), [](const hata::Fighter& F)
	{
		return F.team == hata::Team::Enemy && (IsAlive(F) || (F.phase == hata::Phase::Down && !F.out));
	});
}

hata::FighterId AHataArena::BossAtTheEnd() const
{
	const hata::FighterId* Stayed = Combat ? BossIds.FindByPredicate([this](hata::FighterId Id) { return !Combat->Find(Id)->out; }) : nullptr;
	return Stayed ? *Stayed : BossIds.IsEmpty() ? hata::kNoFighter : BossIds[0];
}

const hata::BrainMemory* AHataArena::BossMemory() const
{
	const hata::Fighter* Leader = BossStands();
	return Leader && States.IsValidIndex(Leader->id) ? &States[Leader->id].Memory : nullptr;
}

const std::vector<hata::WorldEvent>& AHataArena::FrameEvents() const
{
	return Combat && Steps == 0 ? Combat->WorldEvents() : Told;          // the stages of the tours never come to StepOnce, they move their world themselves
}

void AHataArena::Heal(float Health)
{
	hata::Fighter* Me = Combat && Health > 0.0f ? Combat->FindMutable(PlayerId) : nullptr;
	if (Me && IsAlive(*Me))
	{
		Me->health = FMath::Min(Me->health + Health, Me->def.maxHealth);
		Session->Edit().run.health = Me->health;             // the boons copy it there only with the next step
	}
}

void AHataArena::RefreshPlayer()
{
	hata::Fighter* Me = Combat ? Combat->FindMutable(PlayerId) : nullptr;
	if (!Me || !Session.IsValid())
	{
		return;
	}
	const hata::RunState& Run = Session->Profile().run;
	Me->def = Session->BuildPlayer();
	Me->health = Run.active ? FMath::Clamp(Run.health, 1.0f, Me->def.maxHealth) : Me->def.maxHealth;         // at the ferry he is rested
	Me->stamina = FMath::Min(Me->stamina, Me->def.maxStamina);
}

void AHataArena::LastWords(hata::FighterId Id, bool bOn)
{
	if (States.IsValidIndex(Id) && Combat)
	{
		States[Id].bLastWords = bOn && !Combat->Find(Id)->out;       // whoever has left before the end stays as he lies
	}
}

void AHataArena::StepBack(hata::FighterId From, double Centimetres)
{
	if (!States.IsValidIndex(From) || !States.IsValidIndex(PlayerId))
	{
		return;
	}
	FBody& Me = States[PlayerId];
	for (int32 i = 0; i < 60; ++i)
	{
		const FVector Gap = Flat(Me.Footing.Feet - States[From].Footing.Feet);
		if (Gap.Size() >= Centimetres)
		{
			break;
		}
		Me.Footing = FHataGround::Walk(*GetWorld(), Me.Footing, Gap.GetSafeNormal(1.0e-4, FVector::BackwardVector) * 6.0, Combat->Find(PlayerId)->def.radius * HataUnits::CmPerMetre, Ignoring, false);
	}
	Me.FeetBefore = Me.Footing.Feet;
	Combat->SetTransform(PlayerId, HataUnits::ToCore(Me.Footing.Feet), Combat->Find(PlayerId)->facing);
}

AHataFighter* AHataArena::Ready(const std::string& Id) const
{
	const FString Kind = HataUnits::ToText(Id);
	const TPair<FString, TWeakObjectPtr<AHataFighter>>* Found = Reserve.FindByPredicate([&Kind](const TPair<FString, TWeakObjectPtr<AHataFighter>>& One) { return One.Key == Kind && One.Value.IsValid(); });
	return Found ? Found->Value.Get() : nullptr;
}

// Those who have fallen stay where they lie, except for his own: where they are found is a matter of the story.
void AHataArena::ClearField()
{
	for (int32 Id = 0; bQuiet && Id < States.Num(); ++Id)
	{
		hata::Fighter* F = Combat->FindMutable(Id);
		if (Id != PlayerId && (F->team == hata::Team::Player || IsAlive(*F) || (F->phase == hata::Phase::Down && !F->out)))
		{
			F->out = true;
			if (AHataFighter* Actor = States[Id].Actor.Get()) { Actor->SetActorHiddenInGame(true); Actor->SetActorEnableCollision(false); }
		}
	}
}

void AHataArena::Stage(hata::FighterId Id, const FString& State, const TOptional<FTransform>& There, bool bArmed, bool bAcross)
{
	if (!States.IsValidIndex(Id) || Id == PlayerId) { return; }
	FBody& Body = States[Id];
	Body.bStaged = true;
	Body.Acts = State;
	if (There.IsSet()) { Body.Placed = There; }
	if (AHataFighter* Actor = Body.Actor.Get())
	{
		Actor->PutDown(!bArmed, bAcross);
		Actor->SetActorHiddenInGame(false);
		Actor->StandInTheWay(false);                          // he can stand where the fight has left somebody else
	}
}

void AHataArena::Unstage(hata::FighterId Id)
{
	if (!IsStaged(Id)) { return; }
	States[Id].bStaged = false;
	States[Id].Placed.Reset();
	if (AHataFighter* Actor = States[Id].Actor.Get())
	{
		Actor->PutDown(false);
		Actor->StandInTheWay(true);
	}
}

void AHataArena::Acts(const FString& State)
{
	if (States.IsValidIndex(PlayerId)) { States[PlayerId].Acts = State; }
}

FVector AHataArena::RaiseTheirBanner()
{
	const hata::FieldState* Field = Combat ? Combat->Field() : nullptr;
	if (!Field) { return FVector::ZeroVector; }
	if (Field->prop == 0) { Combat->PlantField(Field->at, 0); }
	return HataUnits::ToWorld(Combat->Field()->at, States[PlayerId].Footing.Feet.Z);
}

void AHataArena::HasHisBanner(bool bOn)
{
	hata::Fighter* Me = Combat ? Combat->FindMutable(PlayerId) : nullptr;
	if (!Me) { return; }
	if (const hata::Prop* Pole = Combat->BannerOf(PlayerId)) { Combat->RemoveProp(Pole->id); }
	Me->def.canPlant = bOn && bMayPlant;
}

void AHataArena::TakeTheirBanner()
{
	if (Combat) { Combat->LiftField(); }
}

void AHataArena::Retire()
{
	if (Combat)
	{
		Combat->SetHooks(nullptr);
	}
}

void AHataArena::FacePlayer(const FVector& Direction)
{
	if (Combat && !Direction.IsNearlyZero() && States.IsValidIndex(PlayerId))
	{
		States[PlayerId].Yaw = States[PlayerId].YawBefore = Direction.Rotation().Yaw;
		Combat->FindMutable(PlayerId)->facing = HataUnits::ToFacing(FRotator(0.0, States[PlayerId].Yaw, 0.0));
	}
}

void AHataArena::SlowDown(float Rate, float Seconds)
{
	SlowRate = Rate;
	SlowLeft = Seconds;
}

int32 AHataArena::LivingEnemies() const
{
	int32 Count = 0;
	if (Combat)
	{
		for (const hata::Fighter& F : Combat->Fighters())
		{
			Count += F.team == hata::Team::Enemy && IsAlive(F);
		}
	}
	return Count;
}

FVector AHataArena::FeetOf(hata::FighterId Id) const { return States.IsValidIndex(Id) ? States[Id].Footing.Feet : FVector::ZeroVector; }
FString AHataArena::MechanicOf(hata::FighterId Id) const { return States.IsValidIndex(Id) ? States[Id].Mechanic : FString(); }

// ---- Time -----------------------------------------------------------------------------------------------------------------

void AHataArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Combat)
	{
		return;
	}
	Floor.Grow(PlacesPerFrame);
	const UHataScreens* Screens = GetGameInstance()->GetSubsystem<UHataScreens>();
	const auto Stopped = [&] { return bHeld || (Screens && Screens->Blocking()); };
	Told.clear();
	if (!Stopped())
	{
		Pending += static_cast<double>(DeltaSeconds) * (SlowLeft > 0.0 ? SlowRate : 1.0f);
		SlowLeft = FMath::Max(0.0, SlowLeft - DeltaSeconds);
		// A listener may open a screen in the middle of a frame. What is left of the frame then waits for the screen to close.
		for (int32 Done = 0; Done < MaxStepsPerFrame && Pending > StepSeconds * 0.999 && !Stopped(); ++Done)
		{
			StepOnce();
			Pending = FMath::Max(0.0, Pending - StepSeconds);
		}
		if (!Stopped())
		{
			Pending = FMath::Fmod(Pending, StepSeconds);     // a frame longer than four steps slows the fight down instead of jumping
		}
	}
	if (AHataCharacter* Hero = Player.Get())
	{
		// Asked when the blow begins, so it has to be known before.
		const hata::Fighter& Me = *Combat->Find(PlayerId);
		Hero->Visual->Kicks(std::any_of(Combat->Props().begin(), Combat->Props().end(), [&](const hata::Prop& Pot)
		{
			const hata::Vec2 Way = Pot.position - Me.position;
			return Pot.def.kind == hata::PropKind::Pot && Pot.def.blast.kick > 0.0f && Pot.lands <= Combat->Now() && hata::Length(Way) * HataUnits::CmPerMetre < KickReach
				&& (Way.x * Me.facing.x + Way.y * Me.facing.y) > hata::Length(Way) * 0.5f;
		}));
	}
	TickSitting(DeltaSeconds);
	for (const FOnlooker& One : Waiters)
	{
		if (AHataFighter* Actor = One.Body.Get()) { Actor->Show(One.Looks, FString(), 0.0f); }
	}
	const double Alpha = FMath::Clamp(Pending / StepSeconds, 0.0, 1.0);
	for (int32 Id = 0; Id < States.Num(); ++Id)
	{
		const FBody& Body = States[Id];
		if (AHataFighter* Actor = Body.Actor.Get())
		{
			if (Body.bStaged)
			{
				DrawStaged(Id);
				continue;
			}
			const double Turn = FMath::FindDeltaAngleDegrees(Body.YawBefore, Body.Yaw);
			const FVector Lift(0.0, 0.0, FMath::Lerp(Body.LiftBefore, Body.Lift, Alpha));
			Actor->Place(FMath::Lerp(Body.FeetBefore, Body.Footing.Feet, Alpha) + Lift, Body.YawBefore + Turn * Alpha, (Body.Footing.Feet - Body.FeetBefore) / StepSeconds);
			hata::Fighter Shown = *Combat->Find(Id);
			if (Body.bLastWords && Shown.phase == hata::Phase::Dead)
			{
				Shown.phase = hata::Phase::Broken;
			}
			Actor->Show(Shown, Shown.phase == hata::Phase::Broken && Body.bLastWords ? FString(TEXT("last_words")) : Id == PlayerId && !Body.Acts.IsEmpty() ? Body.Acts : Body.Mechanic, static_cast<float>(Alpha));
		}
	}
}

void AHataArena::DrawStaged(hata::FighterId Id)
{
	const FBody& Body = States[Id];
	if (AHataFighter* Actor = Body.Actor.Get())
	{
		hata::Fighter Seen = *Combat->Find(Id);
		Seen.phase = hata::Phase::Idle;
		Seen.phaseTick = Seen.hitstop = 0;
		Seen.moveIndex = -1;
		Seen.out = false;
		const FTransform Where = Body.Placed.Get(FTransform(FRotator(0.0, Body.Yaw, 0.0), Body.Footing.Feet));
		Actor->Place(Where.GetLocation(), Where.Rotator().Yaw, FVector::ZeroVector);
		Actor->Show(Seen, Body.Acts, 0.0f);
	}
}

void AHataArena::StepOnce()
{
	++Steps;
	for (int32 Id = 0; Id < States.Num(); ++Id)
	{
		Combat->SetTransform(Id, HataUnits::ToCore(States[Id].Footing.Feet), Combat->Find(Id)->facing);
	}
	if (AHataCharacter* Hero = Player.Get())
	{
		Hero->Feed(*Combat, PlayerId);
	}
	ThinkAll();
	SweepShots();
	SweepPots();
	if (bQuiet)
	{
		Spare();
	}
	const std::vector<hata::Projectile> Before = Combat->Projectiles();
	Combat->Step(false);
	Session->Director().KeepOrders(*Combat);                 // an order is spent and a man has fallen for good, also when the game is closed on the next frame
	for (const hata::WorldEvent& Event : Combat->WorldEvents())
	{
		Told.push_back(Event);
		if (Event.kind == hata::WorldEventKind::Raised) { Rises(Event.who); }
		if (Event.kind == hata::WorldEventKind::ManComes) { BringOrdered(Event); }
		if (Event.kind == hata::WorldEventKind::BannerPlanted) { StandBeforeWalls(Told.back()); }
	}
	if (Things && Things->Follow(*Combat, States[PlayerId].Footing.Feet.Z))
	{
		PassThings();                                        // what was broken no longer stands in the way, and what the boss has put up does
		LookAtGround();
	}
	if (AHataCharacter* Hero = Player.Get())
	{
		Hero->TurnToTarget(*Combat->FindMutable(PlayerId));
	}
	MoveAll();
	KeepApart();
	HoldAway();
	SeeOrderedOff();
	Report(Before);
	ReportPhases();

	if (bPlayerDead || PlayerDied() || bQuiet)
	{
		return;
	}
	AskGoal();
	if (bQuiet)
	{
		return;
	}
	NextWave();
	LetIn();
	if (BossDef.IsSet() && !BossStands())
	{
		Waiting.clear();
		Plan.waves.clear();
		Combat->FallTogether(hata::Team::Enemy);             // whom he called does not fight on without him
	}
	if (Decided())
	{
		bQuiet = true;
		OnQuiet.Broadcast();
	}
}

bool AHataArena::PlayerDied()
{
	if (IsAlive(*Combat->Find(PlayerId)))
	{
		return false;
	}
	bPlayerDead = true;
	std::string Killer;                                      // stays empty when nobody else was to blame: he stood beside his own pot
	for (const hata::CombatEvent& Event : Combat->Events())
	{
		const hata::Fighter* Attacker = Event.target == PlayerId && Event.outcome == hata::HitOutcome::Killed ? Combat->Find(Event.attacker) : nullptr;
		if (Attacker && Attacker->id != PlayerId) { Killer = Attacker->def.id; }
	}
	OnPlayerDied.Broadcast(Killer);
	return true;
}

// ---- One step -------------------------------------------------------------------------------------------------------------

// Two who fight for him do not go for the same man, as long as there is another one. A man of the field goes for the boss then: he has nowhere to go back to.
hata::FighterId AHataArena::GoesFor(hata::FighterId Id)
{
	const bool bHis = Combat->Find(Id)->team == hata::Team::Player;
	std::vector<hata::FighterId> Taken;
	for (hata::FighterId Other = 0; bHis && Other < States.Num(); ++Other)
	{
		const hata::Fighter& Friend = *Combat->Find(Other);
		if (Other != Id && Other != PlayerId && Friend.team == hata::Team::Player && hata::InFight(Friend)) { Taken.push_back(States[Other].Target); }
	}
	FBody& Body = States[Id];
	if (Combat->Find(Id)->ordered)
	{
		const hata::OrderMan* Task = Combat->OrderOf(Id);     // the order says whom
		return Body.Target = Task ? Task->whom : hata::kNoFighter;
	}
	Body.Target = hata::ChooseTarget(*Combat, Id, PlayerId, Taken, Body.Target);
	if (const hata::Fighter* Leader = bHis && Body.Target == hata::kNoFighter ? BossStands() : nullptr) { Body.Target = Leader->id; }
	return Body.Target;
}

// Every brain on every step, also of the dead and of those who are winding up: brains keep tokens and guide the blow. The bodies of a boss
// come in the order of AddBoss, because they have joined the world in that order.
void AHataArena::ThinkAll()
{
	bool bCalled = false;
	Tokens->SetCapacity(hata::AttackersAllowed(*Combat, Plan.extraAttackers - (bGoal && Director.Calms() ? 1 : 0)));
	int32 Phase = PhaseTold;
	for (int32 Id = 0; Id < States.Num(); ++Id)
	{
		FBody& Body = States[Id];
		if (Id == PlayerId || Body.bSat || HasGone(Id))
		{
			continue;
		}
		if (bGoal && Director.Leads(Id))
		{
			Combat->Submit(Id, Director.Lead(*Combat, Id));  // he has something else to do than to fight
			if (Body.Mechanic != TEXT("bell_run"))
			{
				Body.Mechanic = TEXT("bell_run");
				OnMechanic.Broadcast(Body.Actor.Get(), Body.Mechanic);
			}
			continue;
		}
		const hata::Fighter& Me = *Combat->Find(Id);
		const std::string_view Sits = Combat->Seated(Id);
		const bool bWalksOff = Me.ordered && Me.out && Me.phase != hata::Phase::Dead;        // he still has to be told the way
		if (!Sits.empty() || (Me.team == hata::Team::Player && !IsAlive(Me) && !bWalksOff))
		{
			// Nobody asks somebody who sits, or stands up for the other side: he begins again with an empty head. A friend who falls shows that he was one.
			Body.Memory = {};
			Body.Target = hata::kNoFighter;
			const FString Shown = Sits.empty() ? FString(TEXT("ally_falls")) : HataUnits::ToText(std::string(Sits));
			if (Shown != Body.Mechanic)
			{
				Body.Mechanic = Shown;
				OnMechanic.Broadcast(Body.Actor.Get(), Body.Mechanic);
			}
			continue;
		}
		const hata::FighterId Target = GoesFor(Id);
		const hata::Command Wish = Body.bBoss ? hata::ThinkBoss(*BossDef, Body.Memory, *Combat, Id, Target, Random)
			: hata::ThinkEnemy(*Body.Enemy, Body.Memory, *Combat, Id, Target, *Tokens, Random);
		Combat->Submit(Id, KeepsToTheMound(Id, Wish));
		Phase = Body.bBoss ? FMath::Max(Phase, Body.Memory.bossPhase) : Phase;
		Body.ShowsFor = Body.ShowsFor > 0 && Combat->Find(Id)->phase == hata::Phase::Idle ? Body.ShowsFor - 1 : 0;
		// Somebody can still call him up from there: by a list, or because he belongs to a boss who does.
		const hata::Fighter& After = *Combat->Find(Id);
		const bool bCanBeCalled = After.phase == hata::Phase::Down && (After.lies > 0 || (Body.Enemy && Body.Enemy->archetype == hata::Archetype::Attendant));
		const std::string Lies = bCanBeCalled ? std::string(Combat->Lies(Id)) : std::string();
		const FString Now = !Lies.empty() ? HataUnits::ToText(Lies) : Body.ShowsFor > 0 ? Body.Shows : HataUnits::ToText(Body.Memory.mechanicState);
		if (Now != Body.Mechanic)
		{
			Body.Mechanic = Now;
			bCalled |= Body.bBoss && BossDef->summon.count > 0 && Body.Memory.mechanicState == BossDef->summon.state;
			OnMechanic.Broadcast(Body.Actor.Get(), Now);
		}
	}
	if (bCalled)
	{
		Summon();
	}
	while (PhaseTold < Phase)
	{
		OnBossPhase.Broadcast(PhaseTold++);
	}
}

double AHataArena::DistanceToCover(const FVector& From, const FVector& Direction, double Length, double Radius, const FCollisionQueryParams& Passing) const
{
	double Nearest = -1.0;
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, From, From + Direction * Length, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(static_cast<float>(Radius)), Passing))
	{
		Nearest = Hit.bStartPenetrating ? 0.0 : static_cast<double>(Hit.Distance);
	}
	for (const FPost& Post : Posts)
	{
		const double At = EnterCircle(From, Direction, Post.Centre, Post.Radius);
		if (At >= 0.0 && At <= Length && (Nearest < 0.0 || At < Nearest))
		{
			Nearest = At;
		}
	}
	return Nearest;
}

void AHataArena::SweepShots()
{
	Stopping.Reset();
	TArray<TPair<hata::ProjectileId, float>, TInlineAllocator<8>> Found;
	for (const hata::Projectile& Shot : Combat->Projectiles())
	{
		const double Level = States[States.IsValidIndex(Shot.owner) ? Shot.owner : PlayerId].Footing.Feet.Z;
		const FVector From = HataUnits::ToWorld(Shot.position, Level + ShotHeight), Path = HataUnits::ToWorld(Shot.velocity * hata::kFixedDt);
		const double Distance = DistanceToCover(From, Path.GetSafeNormal(), Path.Size(), 4.0, Overhead);
		if (Distance >= 0.0)
		{
			Found.Emplace(Shot.id, static_cast<float>(FMath::Max(Distance / HataUnits::CmPerMetre, 0.001)));
		}
	}
	for (const auto& [Id, Metres] : Found)
	{
		Combat->RemoveProjectile(Id, Metres);
		Stopping.Add(Id);
	}
}

// A pot in the air drops at the first wall. Whatever has a Cover marker it flies over, as the core has it.
void AHataArena::SweepPots()
{
	TArray<TPair<hata::PropId, hata::Vec2>, TInlineAllocator<4>> Landed;
	for (const hata::Prop& Pot : Combat->Props())
	{
		if (Pot.def.kind != hata::PropKind::Pot || Pot.lands <= Combat->Now())
		{
			continue;
		}
		const double Level = States[States.IsValidIndex(Pot.by) ? Pot.by : PlayerId].Footing.Feet.Z;
		const FVector From = HataUnits::ToWorld(Pot.position, Level + ShotHeight), Path = HataUnits::ToWorld(Pot.velocity * hata::kFixedDt);
		const double Distance = Path.IsNearlyZero() ? -1.0 : DistanceToCover(From, Path.GetSafeNormal(), Path.Size(), 12.0, Overhead);
		if (Distance >= 0.0)
		{
			Landed.Emplace(Pot.id, HataUnits::ToCore(From + Path.GetSafeNormal() * Distance));
		}
	}
	for (const auto& [Id, At] : Landed)
	{
		Combat->LandProp(Id, At);
	}
}

// The core knows what has a Cover marker, and no wall. Felt at the knee and at the chest: a low wall is in the way as much as a beam.
void AHataArena::StandBeforeWalls(hata::WorldEvent& Planted)
{
	const hata::Prop* Pole = Combat->FindProp(Planted.thing);
	if (!Pole || !States.IsValidIndex(Planted.who))
	{
		return;
	}
	const FVector& Feet = States[Planted.who].Footing.Feet;
	const FVector Way = Flat(HataUnits::ToWorld(Pole->position, Feet.Z) - Feet);
	double Free = Way.Size();
	for (const double Height : {PoleAtKnee, PoleAtChest})
	{
		const double Met = Way.IsNearlyZero() ? -1.0 : DistanceToCover(Feet + FVector(0.0, 0.0, Height), Way.GetSafeNormal(), Way.Size(), PoleRadius, Ignoring);
		Free = Met >= 0.0 ? FMath::Min(Free, Met) : Free;
	}
	if (Free < Way.Size())
	{
		Planted.at = HataUnits::ToCore(Feet + Way.GetSafeNormal() * Free);
		Combat->LandProp(Planted.thing, Planted.at);
	}
}

// He has won. A fuse that still burns goes off and a ball that still flies reaches him, but neither can take that away again.
void AHataArena::Spare()
{
	for (const hata::Hazard& Ground : Combat->Hazards())
	{
		Combat->FindHazardMutable(Ground.id)->def.harms = hata::Harms::Enemies;
	}
	const hata::Fighter& Me = *Combat->Find(PlayerId);
	TArray<hata::ProjectileId, TInlineAllocator<8>> There;
	for (const hata::Projectile& Shot : Combat->Projectiles())
	{
		const hata::Vec2 Way = Shot.velocity * hata::kFixedDt, Offset = Me.position - Shot.position;
		const float Along = FMath::Clamp((Offset.x * Way.x + Offset.y * Way.y) / FMath::Max(Way.x * Way.x + Way.y * Way.y, 1.0e-6f), 0.0f, 1.0f);
		if (Shot.owner != PlayerId && hata::Length(Offset - Way * Along) < Me.def.radius + 0.25f)       // a little more than what the core counts as a hit
		{
			There.Add(Shot.id);
		}
	}
	for (const hata::ProjectileId Id : There)
	{
		Combat->RemoveProjectile(Id);
	}
}

FVector AHataArena::OnGround(const FVector& Where) const
{
	FHitResult Hit;
	const bool bFound = GetWorld()->LineTraceSingleByChannel(Hit, Where + FVector(0.0, 0.0, 150.0), Where - FVector(0.0, 0.0, 500.0), ECC_Pawn, Ignoring);
	return bFound && !Hit.bStartPenetrating ? FVector(Where.X, Where.Y, Hit.ImpactPoint.Z) : Where;
}

void AHataArena::LookAtGround()
{
	Floor.Begin(*GetWorld(), States[PlayerId].Footing.Feet, Ignoring);
}

void AHataArena::Shift(FBody& Body, const FVector& Delta, double Radius) const
{
	const FVector Before = Body.Footing.Feet;
	Body.Footing = FHataGround::Walk(*GetWorld(), Body.Footing, Delta, Radius, Ignoring);
	// A slope is followed exactly. Only what goes beyond the steepest one, a step, is drawn out.
	const double Rise = Body.Footing.Feet.Z - Before.Z, Slope = FVector::Dist2D(Before, Body.Footing.Feet) * 1.1;
	Body.Lift -= Rise - FMath::Clamp(Rise, -Slope, Slope);
}

// Nobody can jump, so a gap between stones must not hold anybody for good, however he got into it.
void AHataArena::FreeWhoIsCaught(FBody& Body, double Radius) const
{
	if (FVector::Dist2D(Body.Footing.Feet, Body.Anchor.Feet) > FHataGround::RescueRange)
	{
		Body.Free = Body.Anchor;
		Body.Anchor = Body.Footing;
		Body.Tried = 0;
	}
	else if (++Body.Tried >= 60)
	{
		Body.Tried = 0;
		if (FHataGround::IsCaught(*GetWorld(), Body.Footing, Radius, Ignoring, FHataGround::RescueRange))
		{
			UE_LOG(LogHata, Display, TEXT("Arena: took a body out of a gap at (%.0f, %.0f, %.0f)"), Body.Footing.Feet.X, Body.Footing.Feet.Y, Body.Footing.Feet.Z);
			Body.Footing = Body.Anchor = Body.Free;
			Body.FeetBefore = Body.Free.Feet;
			Body.Lift = Body.LiftBefore = 0.0;
		}
	}
}

// Brains know nothing of walls: they walk straight at the player. Whoever is held up by one follows a way around it instead.
FVector AHataArena::AroundCorners(int32 Id, const FVector& Wanted)
{
	FBody& Body = States[Id];
	const FVector& Feet = Body.Footing.Feet;
	while (Body.DetourAt < Body.Detour.Num() && FVector::Dist2D(Feet, Body.Detour[Body.DetourAt]) < 50.0)
	{
		++Body.DetourAt;
	}
	const FVector Aim = Seeks(Id);
	const bool bThither = (Wanted | Flat(Aim - Feet)) > 0.0;
	if (Body.DetourAt >= Body.Detour.Num() || !bThither || FVector::Dist2D(Body.Detour.Last(), Aim) > 350.0)
	{
		Body.Detour.Reset();
		return Wanted;
	}
	return Flat(Body.Detour[Body.DetourAt] - Feet).GetSafeNormal() * Wanted.Size();
}

void AHataArena::WasHeldUp(int32 Id, const FVector& From, const FVector& Wanted)
{
	FBody& Body = States[Id];
	const FVector Aim = Seeks(Id), Toward = Flat(Aim - Body.Footing.Feet);
	const bool bStopped = (Flat(Body.Footing.Feet - From) | Wanted.GetSafeNormal()) < Wanted.Size() * 0.3;
	Body.HeldUp = bStopped ? Body.HeldUp + 1 : FMath::Max(0, Body.HeldUp - 2);
	if (Body.HeldUp < 20 || (Wanted.GetSafeNormal() | Toward.GetSafeNormal()) < 0.3 || Toward.Size() < 180.0)
	{
		return;
	}
	Body.HeldUp = -40;                                       // not at once again, whatever comes of it
	double MissedBy = 0.0;
	Body.Detour = Floor.FindWay(Body.Footing.Feet, Aim, MissedBy);
	Body.DetourAt = 0;
}

void AHataArena::MoveAll()
{
	for (int32 Id = 0; Id < States.Num(); ++Id)
	{
		FBody& Body = States[Id];
		if (HasGone(Id)) { continue; }
		const hata::Fighter& F = *Combat->Find(Id);
		const bool bInNobodysWay = F.ordered && F.out;        // he walks off, through everybody
		Body.FeetBefore = Body.Footing.Feet;
		Body.LiftBefore = Body.Lift;
		Body.Lift *= 1.0 - StepSeconds / LiftLastsFor;
		Body.YawBefore = Body.Yaw;
		Body.Yaw = HataUnits::ToRotation(F.facing).Yaw;
		FVector Delta = HataUnits::ToWorld(F.desiredVelocity * hata::kFixedDt);
		if (Delta.IsNearlyZero())
		{
			continue;
		}
		if (Id != PlayerId && F.phase == hata::Phase::Idle)
		{
			Delta = AroundCorners(Id, Delta);
		}
		const double Radius = F.def.radius * HataUnits::CmPerMetre;
		FVector Direction = Delta.GetSafeNormal();
		double Length = Delta.Size();

		const bool bCharging = Body.bBoss && F.phase == hata::Phase::Active && Body.Mechanic == TEXT("charge");
		if (bCharging)
		{
			// The spear reaches ahead of him by the range of the move. What its tip meets stops the man.
			const double Spear = CurrentMove(F)->range * HataUnits::CmPerMetre;
			const double Cover = DistanceToCover(Body.Footing.Feet + FVector(0.0, 0.0, SpearHeight), Direction, Spear + Length, 6.0, Ignoring);
			if (Cover >= 0.0)
			{
				Length = FMath::Clamp(Cover - Spear, 0.0, Length);
			}
		}
		// Bodies are solid too, except for a player who dodges.
		FVector Slide = FVector::ZeroVector;
		for (int32 Other = 0; Other < States.Num() && !bInNobodysWay; ++Other)
		{
			const hata::Fighter& T = *Combat->Find(Other);
			// Whoever sits is out of the fight, but nobody walks through him.
			const bool bSits = !States[Other].bSat && !Combat->Seated(Other).empty() && F.phase == hata::Phase::Idle;
			if (Other == Id || !(IsAlive(T) || bSits) || (Id == PlayerId && F.phase == hata::Phase::Dodge) || (Other == PlayerId && T.phase == hata::Phase::Dodge))
			{
				continue;
			}
			const double Touch = Radius + T.def.radius * HataUnits::CmPerMetre;
			const FVector Offset = Flat(States[Other].Footing.Feet - Body.Footing.Feet);
			if (Offset.Size() < Touch)
			{
				if ((Offset | Direction) > 0.0) { Length *= 0.15; }       // they overlap already: KeepApart settles it
				continue;
			}
			const double At = EnterCircle(Body.Footing.Feet, Direction, States[Other].Footing.Feet, Touch);
			if (At >= 0.0 && At < Length)
			{
				if (!bCharging)
				{
					const FVector Away = -Offset.GetSafeNormal(), Rest = Direction * (Length - At);
					Slide = Rest - Away * FMath::Min(0.0, Rest | Away);
				}
				Length = At;
			}
		}
		const FVector From = Body.Footing.Feet;
		Shift(Body, Direction * Length + Slide, Radius);
		FreeWhoIsCaught(Body, Radius);
		if (Id != PlayerId && F.phase == hata::Phase::Idle)
		{
			WasHeldUp(Id, From, Delta);
		}
	}
}

void AHataArena::KeepApart()
{
	for (int32 A = 0; A < States.Num(); ++A)
	{
		for (int32 B = A + 1; B < States.Num(); ++B)
		{
			const hata::Fighter& One = *Combat->Find(A);
			const hata::Fighter& Two = *Combat->Find(B);
			if (!IsAlive(One) || !IsAlive(Two) || (A == PlayerId && One.phase == hata::Phase::Dodge))
			{
				continue;
			}
			const double RadiusA = One.def.radius * HataUnits::CmPerMetre, RadiusB = Two.def.radius * HataUnits::CmPerMetre;
			const FVector Gap = Flat(States[B].Footing.Feet - States[A].Footing.Feet);
			const double Overlap = RadiusA + RadiusB - Gap.Size();
			if (Overlap <= 0.1)
			{
				continue;
			}
			const FVector Push = Gap.IsNearlyZero() ? FVector::ForwardVector : Gap.GetSafeNormal();
			const double Amount = FMath::Min(Overlap, PushPerStep), ShareB = States[B].bBoss ? 0.1 : States[A].bBoss ? 0.9 : 0.5;
			Shift(States[A], -Push * Amount * (1.0 - ShareB), RadiusA);
			Shift(States[B], Push * Amount * ShareB, RadiusB);
		}
	}
}

// ---- Telling the others ----------------------------------------------------------------------------------------------------

void AHataArena::Report(const std::vector<hata::Projectile>& Before)
{
	const std::vector<hata::CombatEvent> Events = Combat->Events();        // copies: a listener may ask for more
	const std::vector<hata::Projectile> Now = Combat->Projectiles();
	for (const hata::CombatEvent& Event : Events)
	{
		FHataHit Hit;
		Hit.Event = Event;
		Hit.Attacker = BodyOf(Event.attacker);
		Hit.Target = BodyOf(Event.target);
		Hit.bPlayerHit = Event.target == PlayerId;
		Hit.bPlayerAttacks = Event.attacker == PlayerId;
		if (const hata::Fighter* Attacker = Combat->Find(Event.attacker))
		{
			for (const hata::MoveDef& Move : Attacker->def.moves)
			{
				if (Move.id == Event.moveId) { Hit.Telegraph = Move.telegraph; }
			}
		}
		const FVector To = FeetOf(Event.target);
		FVector From = FeetOf(Event.attacker);
		// A blast or a volley comes from where it is, not from whoever is to blame for it, if anybody is.
		const hata::WorldEvent* Ground = nullptr;
		double Nearest = TNumericLimits<double>::Max();
		for (const hata::WorldEvent& One : Combat->WorldEvents())
		{
			const double Away = FVector::DistSquared2D(HataUnits::ToWorld(One.at), To);
			if (One.kind == hata::WorldEventKind::HazardStruck && One.harms && One.id == Event.moveId && Away < Nearest)
			{
				Ground = &One;
				Nearest = Away;
			}
		}
		if (Ground)
		{
			From = HataUnits::ToWorld(Ground->at, To.Z);
		}
		else if (!States.IsValidIndex(Event.attacker))
		{
			From = To + (States.IsValidIndex(Event.target) ? FRotator(0.0, States[Event.target].Yaw, 0.0).Vector() : FVector::ForwardVector) * 100.0;
		}
		const double Radius = Combat->Find(Event.target) ? Combat->Find(Event.target)->def.radius * HataUnits::CmPerMetre : 35.0;
		Hit.Direction = Flat(To - From).GetSafeNormal(1.0e-4, FVector::ForwardVector);
		Hit.Where = To - Hit.Direction * FMath::Min(Radius, FVector::Dist2D(From, To) * 0.5) + FVector(0.0, 0.0, ChestHeight);
		if (Hit.Target.IsValid() && (Hit.Attacker.IsValid() || Ground))
		{
			Hit.Target->Visual->StruckBy(From);        // before the body is shown again, so that it gives way to the right side
		}
		OnHit.Broadcast(Hit);
		if (Hit.bPlayerHit && Event.outcome == hata::HitOutcome::PerfectDodge && SlowLeft <= 0.0)
		{
			SlowDown(0.4f, 0.28f);               // long enough to see it, and to choose the answer
		}
	}
	for (const hata::Projectile& Shot : Now)
	{
		if (std::none_of(Before.begin(), Before.end(), [&](const hata::Projectile& Old) { return Old.id == Shot.id; }))
		{
			OnShot.Broadcast(Shot, false);
		}
	}
	for (hata::Projectile Shot : Before)
	{
		const bool bGone = std::none_of(Now.begin(), Now.end(), [&](const hata::Projectile& New) { return New.id == Shot.id; });
		const bool bStruck = std::any_of(Events.begin(), Events.end(), [&](const hata::CombatEvent& Event)
		{
			return Event.attacker == Shot.owner && Event.outcome != hata::HitOutcome::Dodged && Event.outcome != hata::HitOutcome::PerfectDodge;
		});
		if (bGone && !bStruck && Stopping.Contains(Shot.id))
		{
			Shot.from = Shot.position;
			Shot.position = Shot.position + hata::Normalized(Shot.velocity) * FMath::Max(Shot.stopAfter, 0.0f);
			OnShot.Broadcast(Shot, true);
		}
	}
}

void AHataArena::ReportPhases()
{
	for (int32 Id = 0; Id < States.Num(); ++Id)
	{
		FBody& Body = States[Id];
		if (HasGone(Id)) { continue; }
		const hata::Fighter& F = *Combat->Find(Id);
		const bool bNewSwing = F.phase == hata::Phase::Startup && F.action.swing != Body.Swing;
		if (F.phase != Body.Phase || F.moveIndex != Body.Move || bNewSwing)
		{
			Body.Phase = F.phase;
			Body.Move = F.moveIndex;
			Body.Swing = F.action.swing;
			OnPhase.Broadcast(Body.Actor.Get(), F);
		}
	}
}
