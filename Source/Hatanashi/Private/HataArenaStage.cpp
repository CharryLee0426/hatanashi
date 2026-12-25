// Who stands where without having walked there in a fight: those who wait at the edge for their turn, the one who hangs on a fork, the men who sit
// down before their stakes, and those who are put beside each other for the talk after a boss.
#include "HataArena.h"
#include "HataArenaThings.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Algo/AnyOf.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Controller.h"

namespace
{
	constexpr double StageStep = 10.0;                      // centimetres in which a way is tried
	// Whoever waits is in the first picture of the room. That is seen from where the camera of AHataCharacter stands as he comes in: behind him, to his
	// right and above him; and he stands within 31 degrees of its middle, with nothing before him, not even bars.
	const FVector FirstView(-450.0, 55.0, 257.0);
	constexpr double WaitsInView = 0.857, WaitsApart = 900.0, FarEnoughOut = 600.0;
	constexpr double ShaftLength = 220.0;                   // between a man with a fork and whoever hangs on it
	constexpr double ShaftPull = 5.0;                       // per step: he is brought to its end, not thrown there
	const TCHAR* const HoldsOnFork = TEXT("grappler_hold");
	const TCHAR* const AtEase = TEXT("calm");               // a state that a body with sheaths has a clip for: Content/Data/bodies

	// The clip in which a man of the mound sits down, in ticks (ART.md, mound_settle): his feet stand still, his hand has taken the thing, it hangs.
	constexpr float StandsStill = 60.0f, TakesIt = 94.0f, HangsIt = 148.0f;
	constexpr double StakeBehindPoint = 60.0;               // a point "stake" lies in front of its post and looks away from it, see ARCHITECTURE.md 12.3
	constexpr double StakeAhead = 50.0;                     // so far from him the post is while he hangs the thing up
	constexpr double StakeThick = 8.0;
	constexpr double SideOfStake = 50.0;                    // degrees: the nail is on the front of it
	// How far from its middle the men of the mound let themselves be driven, and how near they come again before they fight on. The farthest stake is
	// twelve metres away from it.
	constexpr double FarFromMound = 1600.0, BackAtMound = 1200.0;

	FVector LevelOf(const FVector& V) { return FVector(V.X, V.Y, 0.0); }

	USkeletalMeshComponent* SkinOf(const AHataFighter& Actor)
	{
		TArray<USceneComponent*> Parts;
		Actor.Visual->GetChildrenComponents(true, Parts);
		for (USceneComponent* Part : Parts)
		{
			USkeletalMeshComponent* Skin = Cast<USkeletalMeshComponent>(Part);
			if (Skin && Skin->GetSkeletalMeshAsset()) { return Skin; }
		}
		return nullptr;
	}

	// Of a bone as the body was built, in the space of the mesh.
	FTransform BuiltAt(const USkeletalMeshComponent& Skin, FName Bone)
	{
		const FReferenceSkeleton& Bones = Skin.GetSkeletalMeshAsset()->GetRefSkeleton();
		FTransform At = FTransform::Identity;
		for (int32 One = Bones.FindBoneIndex(Bone); One != INDEX_NONE; One = Bones.GetParentIndex(One)) { At *= Bones.GetRefBonePose()[One]; }
		return At;
	}
}

// ---- Places -------------------------------------------------------------------------------------------------------------------------

void AHataArena::SetDown(int32 Id, const FHataGround::FFooting& At, double Yaw)
{
	FBody& Body = States[Id];
	Body.Footing = Body.Free = Body.Anchor = At;
	Body.FeetBefore = At.Feet;
	Body.Lift = Body.LiftBefore = 0.0;
	Body.Yaw = Body.YawBefore = Yaw;
	Body.Tried = 0;
	Body.Detour.Reset();
	Combat->SetTransform(Id, HataUnits::ToCore(At.Feet), HataUnits::ToFacing(FRotator(0.0, Yaw, 0.0)));
}

// Whether somebody could walk from there straight to that place. Then he can also be put there.
bool AHataArena::CanStand(const FHataGround::FFooting& From, const FVector& To, double Radius, FHataGround::FFooting& Out) const
{
	Out = From;
	for (int32 Left = FMath::CeilToInt32(FVector::Dist2D(From.Feet, To) / StageStep) + 2; Left > 0; --Left)
	{
		const FVector Way = LevelOf(To - Out.Feet);
		if (Way.Size() < 1.0) { break; }
		Out = FHataGround::Walk(*GetWorld(), Out, Way.GetClampedToMaxSize(StageStep), Radius, Ignoring, false);
	}
	return FVector::Dist2D(Out.Feet, To) < 8.0;
}

void AHataArena::PutPlayer(const FVector& Where, double Yaw)
{
	if (!Combat || !States.IsValidIndex(PlayerId))
	{
		return;
	}
	const FVector Feet = OnGround(Where);
	SetDown(PlayerId, {Feet, Feet.Z}, Yaw);
	if (AHataCharacter* Hero = Player.Get())
	{
		Hero->LockOn(nullptr);
		Hero->Place(Feet, Yaw, FVector::ZeroVector);
		if (AController* Hand = Hero->GetController()) { Hand->SetControlRotation(FRotator(Hand->GetControlRotation().Pitch, Yaw, 0.0)); }
	}
	LookAtGround();                                          // the map of the ground began where he stood
}

bool AHataArena::Calm(bool bOn, bool bBossToo)
{
	TArray<hata::FighterId> Who;
	if (States.IsValidIndex(PlayerId)) { Who.Add(PlayerId); }
	if (bBossToo || !bOn) { Who.Append(BossIds); }
	for (const hata::FighterId Id : Who)
	{
		if ((!States[Id].Actor.IsValid() || !States[Id].Actor->Sheathe(bOn)) && bOn)
		{
			for (const hata::FighterId Before : Who) { if (AHataFighter* Actor = Before == Id ? nullptr : States[Before].Actor.Get()) { Actor->Sheathe(bCalm); } }
			return false;                                    // one of them would stand there with his blade in his hand
		}
	}
	for (const hata::FighterId Id : Who)
	{
		// The player stands at ease by himself while his sword is away.
		if (Id == PlayerId || !States[Id].Actor.IsValid() || (!bOn && States[Id].Mechanic != AtEase)) { continue; }
		States[Id].Mechanic = bOn ? AtEase : TEXT("");
		States[Id].Actor->bNoFoe = bOn;
	}
	bCalm = bOn;
	return true;
}

bool AHataArena::Gather(hata::FighterId Speaks, double Centimetres)
{
	const hata::FighterId* Left = Combat ? BossIds.FindByPredicate([&](hata::FighterId Id) { return Id != Speaks && Combat->Find(Id)->out; }) : nullptr;
	if (!Left || !States.IsValidIndex(Speaks) || !States[*Left].Actor.IsValid())
	{
		return false;
	}
	// The one who lies there takes up more than the place she fell from: her trunk is a good metre away from it, and she is as long as she was tall.
	const FHataGround::FFooting& Fell = States[*Left].Footing;
	const FVector Trunk = FVector(States[*Left].Actor->Visual->Trunk().X, States[*Left].Actor->Visual->Trunk().Y, Fell.Feet.Z);
	const FVector Along = FVector::Dist2D(Trunk, Fell.Feet) > 25.0 ? LevelOf(Trunk - Fell.Feet).GetSafeNormal() : FRotator(0.0, States[*Left].Yaw, 0.0).Vector();
	const FVector Feet = Trunk - Along * 95.0, Head = Trunk + Along * 70.0;
	const auto FromHer = [&](const FVector& Place) { return FMath::PointDistToSegment(LevelOf(Place), LevelOf(Feet), LevelOf(Head)); };
	const double Radius = Combat->Find(Speaks)->def.radius * HataUnits::CmPerMetre, Mine = Combat->Find(PlayerId)->def.radius * HataUnits::CmPerMetre;
	const FVector Aside = FVector::CrossProduct(FVector::UpVector, Along);
	const double Nearer = ((States[Speaks].Footing.Feet - Trunk) | Aside) >= 0.0 ? 1.0 : -1.0;
	for (const double Side : {Nearer, -Nearer})
	{
		for (const double Shift : {0.0, 30.0, -40.0})
		{
			FHataGround::FFooting Hers;
			const FVector Beside = Trunk + Aside * Side * 72.0 + Along * Shift;
			if (!CanStand(Fell, Beside, Radius, Hers)) { continue; }
			for (const double Turn : {0.0, 30.0, -30.0, 60.0, -60.0, 85.0, -85.0})
			{
				FHataGround::FFooting His;
				const FVector Before = Hers.Feet + (Aside * Side).RotateAngleAxis(Turn, FVector::UpVector) * Centimetres;
				if (FromHer(Before) > 65.0 && CanStand(Hers, Before, Mine, His))
				{
					const double Yaw = (His.Feet - Hers.Feet).Rotation().Yaw;
					SetDown(Speaks, Hers, Yaw);
					SetDown(PlayerId, His, Yaw + 180.0);
					if (AHataFighter* Actor = States[Speaks].Actor.Get()) { Actor->bNoFoe = true; }       // and he lets his sword sink
					return true;
				}
			}
		}
	}
	return false;
}

// ---- While the field stands still -------------------------------------------------------------------------------------------------------

void AHataArena::StandApart(const TArray<hata::FighterId>& Speak, double Centimetres)
{
	if (!Combat || Speak.IsEmpty() || !States.IsValidIndex(PlayerId))
	{
		return;
	}
	StandAsBefore();
	const FBody& Me = States[PlayerId];
	const double Mine = Combat->Find(PlayerId)->def.radius * HataUnits::CmPerMetre;
	const auto FromThem = [&](const FVector& Place)
	{
		double Least = TNumericLimits<double>::Max();
		for (const hata::FighterId Id : Speak) { Least = FMath::Min(Least, FVector::Dist2D(Place, States[Id].Footing.Feet)); }
		return Least;
	};
	const auto IsFree = [&](const FVector& Place)
	{
		for (int32 Id = 0; Id < States.Num(); ++Id)
		{
			if (Id != PlayerId && States[Id].Actor.IsValid() && !States[Id].Actor->IsHidden() && FVector::Dist2D(Place, States[Id].Footing.Feet) < 95.0) { return false; }
		}
		return !Algo::AnyOf(Combat->Props(), [&](const hata::Prop& Prop) { return FVector::Dist2D(Place, HataUnits::ToWorld(Prop.position, Place.Z)) < 60.0; });
	};
	const auto NearerTo = [&](hata::FighterId A, hata::FighterId B) { return FVector::Dist2D(States[A].Footing.Feet, Me.Footing.Feet) < FVector::Dist2D(States[B].Footing.Feet, Me.Footing.Feet); };
	hata::FighterId Next = Speak[0];
	for (const hata::FighterId Id : Speak) { Next = NearerTo(Id, Next) ? Id : Next; }
	// Straight back from him first: then the camera of the fight, which goes on looking for the two, does not turn meanwhile.
	FVector Mark = Me.Footing.Feet;
	const FVector His = States[Next].Footing.Feet, Back = LevelOf(Mark - His).GetSafeNormal(1.0e-4, -FRotator(0.0, Me.Yaw, 0.0).Vector());
	if (FromThem(Mark) < Centimetres - 5.0)
	{
		double Farthest = FromThem(Mark);
		for (const double Part : {1.0, 0.8, 0.62})
		{
			bool bFound = false;
			for (const double Turn : {0.0, 18.0, -18.0, 40.0, -40.0, 70.0, -70.0, 105.0, -105.0, 140.0, -140.0, 180.0})
			{
				const FVector Place = His + Back.RotateAngleAxis(Turn, FVector::UpVector) * Centimetres * Part;
				FHataGround::FFooting There;
				if (FromThem(Place) > FMath::Max(Farthest, Centimetres * Part - 5.0) && IsFree(Place) && CanStand(Me.Footing, Place, Mine, There))
				{
					Mark = There.Feet;
					Farthest = FromThem(Mark);
					bFound = true;
					break;
				}
			}
			if (bFound) { break; }
		}
	}
	const auto Put = [this](hata::FighterId Id, const FVector& Feet, double Yaw)
	{
		FBody& Body = States[Id];
		Body.bStaged = true;
		Body.Acts.Reset();
		Body.Placed = FTransform(FRotator(0.0, Yaw, 0.0), Feet);
		Apart.Add(Id);
	};
	Put(PlayerId, Mark, LevelOf(His - Mark).Rotation().Yaw);
	for (int32 Id = 0; Id < States.Num(); ++Id)
	{
		const hata::Fighter& F = *Combat->Find(Id);
		const FBody& Body = States[Id];
		// Whoever leaves the fight with this phase says it while he still stands. He falls when the field goes on.
		const bool bLeaves = F.out && F.phase == hata::Phase::Dead && F.phaseTick < 10 && Speak.Contains(Id);
		if (Id == PlayerId || Body.bStaged || !Body.Actor.IsValid() || (!hata::InFight(F) && !bLeaves) || F.phase == hata::Phase::Broken) { continue; }
		if (Speak.Contains(Id)) { Put(Id, Body.Footing.Feet, LevelOf(Mark - Body.Footing.Feet).Rotation().Yaw); }
		else if (F.phase != hata::Phase::Idle && F.phase != hata::Phase::Guard) { Put(Id, Body.Footing.Feet, Body.Yaw); }
	}
	for (const hata::FighterId Id : Apart) { DrawStaged(Id); }
}

void AHataArena::StandAsBefore()
{
	for (const hata::FighterId Id : Apart)
	{
		FBody& Body = States[Id];
		Body.bStaged = false;
		Body.Acts.Reset();
		Body.Placed.Reset();
		if (AHataFighter* Actor = Body.Actor.Get()) { Actor->Place(Body.Footing.Feet + FVector(0.0, 0.0, Body.Lift), Body.Yaw, FVector::ZeroVector); }
	}
	Apart.Reset();
}

void AHataArena::Shows(hata::FighterId Id, const FString& State, TOptional<double> Yaw)
{
	if (IsStaged(Id))
	{
		States[Id].Acts = State;
		if (Yaw.IsSet() && States[Id].Placed.IsSet()) { States[Id].Placed = FTransform(FRotator(0.0, Yaw.GetValue(), 0.0), States[Id].Placed->GetLocation()); }
	}
}

// ---- Those who wait for their turn ------------------------------------------------------------------------------------------------------

TArray<AHataFighter*> AHataArena::Onlookers() const
{
	TArray<AHataFighter*> Out;
	for (const FOnlooker& One : Waiters) { if (One.Body.IsValid()) { Out.Add(One.Body.Get()); } }
	return Out;
}

FVector AHataArena::EyeBehindHim() const
{
	const FBody& Me = States[PlayerId];
	const FVector Head = Me.Footing.Feet + FVector(0.0, 0.0, 165.0), Eye = Me.Footing.Feet + FRotator(0.0, Me.Yaw, 0.0).RotateVector(FirstView);
	FHitResult Hit;
	return GetWorld()->SweepSingleByChannel(Hit, Head, Eye, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.0f), Ignoring) ? Hit.Location : Eye;       // with a wall at his back it comes closer
}

// At the edge: from a spawn marker straight away from the middle, as far as one can walk, but not beside him or one another. He is to know from the
// first moment how many there are: where he cannot see them when he comes in they stand only if there is no other place.
void AHataArena::Await(std::string_view Id)
{
	const hata::EnemyDef* Enemy = Session->FindEnemy(Id);
	if (!Enemy || SpawnPoints.IsEmpty())
	{
		Prepare(Id, 1);
		return;
	}
	const double Radius = Enemy->fighter.radius * HataUnits::CmPerMetre;
	FVector Middle = FVector::ZeroVector;
	for (const FVector& Point : SpawnPoints) { Middle += Point / SpawnPoints.Num(); }
	const FBody& Me = States[PlayerId];
	const FRotator Looks(0.0, Me.Yaw, 0.0);
	const FVector Eye = EyeBehindHim();
	const auto InView = [&](const FVector& Feet)
	{
		const FVector To = LevelOf(Feet - Eye).GetSafeNormal(), Side = FVector::CrossProduct(FVector::UpVector, To) * 22.0;
		const FVector Parts[] = {Feet + FVector(0.0, 0.0, 160.0), Feet + FVector(0.0, 0.0, 120.0) + Side, Feet + FVector(0.0, 0.0, 120.0) - Side, Feet + FVector(0.0, 0.0, 50.0)};
		return (To | Looks.Vector()) > WaitsInView && !Algo::AnyOf(Parts, [&](const FVector& Part) { return GetWorld()->LineTraceTestByChannel(Eye, Part, ECC_Visibility, Ignoring); });
	};
	const auto Worth = [&](const FVector& Feet)
	{
		double Room = FVector::Dist2D(Feet, Me.Footing.Feet);
		for (const FBody& Other : States) { Room = FMath::Min(Room, FVector::Dist2D(Feet, Other.Footing.Feet)); }
		for (const FOnlooker& Other : Waiters) { Room = FMath::Min(Room, FVector::Dist2D(Feet, Other.Feet)); }
		return FMath::Min(Room, WaitsApart) + 0.3 * FMath::Min(FVector::Dist2D(Feet, Middle), FarEnoughOut) + (InView(Feet) ? 1000.0 : 0.0);
	};
	FVector Best = SpawnPoints.Last();
	double Most = -1.0;
	for (const FVector& Point : SpawnPoints)
	{
		FHataGround::FFooting Edge = {Point, Point.Z};
		const FVector Out = LevelOf(Point - Middle).GetSafeNormal(1.0e-4, FVector::ForwardVector);
		for (int32 i = 0; i <= 30; ++i)
		{
			if (const double Here = Worth(Edge.Feet); Here > Most)
			{
				Most = Here;
				Best = Edge.Feet;
			}
			const FHataGround::FFooting Next = FHataGround::Walk(*GetWorld(), Edge, Out * StageStep, Radius, Ignoring, false);
			if ((LevelOf(Next.Feet - Edge.Feet) | Out) < StageStep * 0.7) { break; }       // it slides along something, and that is the edge
			Edge = Next;
		}
	}
	FOnlooker& One = Waiters.AddDefaulted_GetRef();
	One.Kind = HataUnits::ToText(Enemy->fighter.id);
	One.Feet = Best;
	One.Yaw = LevelOf(Middle - Best).Rotation().Yaw;
	UE_LOG(LogHata, Display, TEXT("%s waits at %.0f, %.0f%s"), *One.Kind, Best.X, Best.Y, InView(Best) ? TEXT("") : TEXT(", where he is not seen from the door"));
	One.Looks.def = Enemy->fighter;
	One.Looks.health = Enemy->fighter.maxHealth;
	One.Looks.position = HataUnits::ToCore(Best);
	One.Looks.facing = HataUnits::ToFacing(FRotator(0.0, One.Yaw, 0.0));
	const FCollisionQueryParams Fighters = Ignoring, Flying = Overhead;
	AHataFighter* Actor = MakeBody(One.Kind, FText::FromString(HataUnits::ToText(Enemy->displayName)), Enemy->fighter.radius, Best + FVector(0.0, 0.0, AHataFighter::HalfHeight), One.Yaw);
	Ignoring = Fighters;                                     // he is no part of the fight: one walks around him, and nothing flies through him
	Overhead = Flying;
	Actor->StandInTheWay();
	One.Body = Actor;
}

bool AHataArena::StepsForward(const std::string& Id)
{
	const int32 Next = Waiters.IndexOfByPredicate([Kind = HataUnits::ToText(Id)](const FOnlooker& One) { return One.Kind == Kind && One.Body.IsValid(); });
	if (Next == INDEX_NONE)
	{
		return false;
	}
	const FOnlooker One = Waiters[Next];
	Waiters.RemoveAt(Next);
	One.Body->StandInTheWay(false);
	Ignoring.AddIgnoredActor(One.Body.Get());
	Overhead.AddIgnoredActor(One.Body.Get());
	Reserve.Insert({One.Kind, One.Body}, 0);                 // AddEnemy takes the first of his kind
	AddEnemy(Id, One.Feet);
	FBody& Body = States.Last();
	Body.Yaw = Body.YawBefore = One.Yaw;                     // he turns to him as anybody else does
	Combat->FindMutable(States.Num() - 1)->facing = One.Looks.facing;
	LookAtGround();
	return true;
}

// ---- On the fork --------------------------------------------------------------------------------------------------------------------------

void AHataArena::HoldAway()
{
	const hata::Fighter& Me = *Combat->Find(PlayerId);
	if (Me.phase != hata::Phase::Held || !States.IsValidIndex(Me.heldBy) || States[Me.heldBy].Mechanic != HoldsOnFork)
	{
		return;
	}
	const double Mine = Me.def.radius * HataUnits::CmPerMetre, His = Combat->Find(Me.heldBy)->def.radius * HataUnits::CmPerMetre;
	const auto TooFar = [&] { return FVector::Dist2D(States[PlayerId].Footing.Feet, States[Me.heldBy].Footing.Feet) - ShaftLength; };
	const FVector Away = LevelOf(States[PlayerId].Footing.Feet - States[Me.heldBy].Footing.Feet).GetSafeNormal(1.0e-4, HataUnits::ToWorld(Combat->Find(Me.heldBy)->facing).GetSafeNormal());
	const double Before = TooFar(), Step = FMath::Clamp(-Before, -ShaftPull, ShaftPull);
	if (FMath::Abs(Before) < 1.0)
	{
		return;
	}
	Shift(States[PlayerId], Away * Step, Mine);
	const double Rest = FMath::Clamp(TooFar(), -ShaftPull, ShaftPull);
	if (Before < 0.0 && TooFar() < Before + ShaftPull * 0.5)  // he has a wall behind him: then the other one gives way
	{
		Shift(States[Me.heldBy], Away * Rest, His);
	}
}

// ---- The mound ------------------------------------------------------------------------------------------------------------------------------

void AHataArena::Carries(hata::FighterId Id, int32 Point)
{
	if (!bGoal || GoalDef.kind != hata::EncounterKind::Settle || Point < 0 || Point >= static_cast<int32>(Points.size()) || !States[Id].Actor.IsValid())
	{
		return;
	}
	const hata::PointDef& Stake = Points[static_cast<size_t>(Point)];
	UStaticMesh* Mesh = Things->Hangs(*HataUnits::ToText(Stake.id), Stake.order);
	USkeletalMeshComponent* Skin = Mesh ? SkinOf(*States[Id].Actor) : nullptr;
	if (!Skin)
	{
		return;
	}
	// On the front of his belt, left of the middle. A body looks along +Y in its own space, as these things do.
	const FTransform Loins = BuiltAt(*Skin, TEXT("pelvis"));
	UStaticMeshComponent* Thing = NewObject<UStaticMeshComponent>(States[Id].Actor.Get(), NAME_None, RF_Transient);
	Thing->SetStaticMesh(Mesh);
	Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Thing->SetMobility(EComponentMobility::Movable);
	Thing->SetupAttachment(Skin, TEXT("pelvis"));
	Thing->SetRelativeTransform(FTransform(FQuat::Identity, Loins.GetLocation() + FVector(10.0, 14.0, 6.0)).GetRelativeTransform(Loins));
	Thing->RegisterComponent();
	Belongings.Add(Id, Thing);
}

const hata::PointDef* AHataArena::MiddleOfTheMound() const
{
	const auto Found = std::find_if(Points.begin(), Points.end(), [](const hata::PointDef& Point) { return Point.id == "stand"; });
	return bGoal && GoalDef.kind == hata::EncounterKind::Settle && Found != Points.end() ? &*Found : nullptr;
}

// His brain is asked as always, so that it keeps count of the blows it may strike: one that he begins he strikes. But where it would have him walk,
// wait or jump away he goes back.
hata::Command AHataArena::KeepsToTheMound(hata::FighterId Id, const hata::Command& Wish)
{
	const hata::PointDef* Middle = Director.PointOf(Id) >= 0 ? MiddleOfTheMound() : nullptr;
	if (!Middle)
	{
		return Wish;
	}
	FBody& Body = States[Id];
	const FVector Home = HataUnits::ToWorld(Middle->at, Body.Footing.Feet.Z), Way = LevelOf(Home - Body.Footing.Feet);
	const bool bBefore = Body.bGoesBack;
	Body.bGoesBack = Way.Size() > (bBefore ? BackAtMound : FarFromMound);
	if (Body.bGoesBack && !bBefore)
	{
		double MissedBy = 0.0;
		Body.Detour = Floor.FindWay(Body.Footing.Feet, Home, MissedBy);
		Body.DetourAt = 0;
		UE_LOG(LogHata, Display, TEXT("Arena: %s goes back to the mound, %.0f m from its middle, by %d places to %.1f m from it"), *HataUnits::ToText(Combat->Find(Id)->def.id), Way.Size() / HataUnits::CmPerMetre, Body.Detour.Num(), MissedBy / HataUnits::CmPerMetre);
	}
	if (!Body.bGoesBack || Wish.kind == hata::CommandKind::Attack)
	{
		return Wish;
	}
	const hata::Phase Now = Combat->Find(Id)->phase;
	if (Now == hata::Phase::Guard || Now == hata::Phase::Brace)
	{
		return {hata::CommandKind::ReleaseGuard, {}, {}};
	}
	const hata::Vec2 Straight = HataUnits::ToFacing(Way.Rotation());
	return {hata::CommandKind::Move, Straight, {}};
}

void AHataArena::SettleDown(hata::FighterId Id, int32 Point)
{
	if (Point < 0 || Point >= static_cast<int32>(Points.size()))
	{
		return;
	}
	const hata::PointDef& Stake = Points[static_cast<size_t>(Point)];
	const FVector Feet = States[Id].Footing.Feet, Front = HataUnits::ToWorld(Stake.facing).GetSafeNormal();
	FSitting& One = Sitting.AddDefaulted_GetRef();
	One.Id = Id;
	One.Stake = HataUnits::ToWorld(Stake.at, Feet.Z) - Front * StakeBehindPoint;
	// From the side on which he stands, but not from behind it: nothing could be hung up there.
	const double Side = FMath::FindDeltaAngleDegrees(Front.Rotation().Yaw, LevelOf(Feet - One.Stake).Rotation().Yaw);
	One.Place = One.Stake + Front.RotateAngleAxis(FMath::Clamp(Side, -SideOfStake, SideOfStake), FVector::UpVector) * StakeAhead;
}

// By the clock of the picture and not by the steps of the fight: the last of them sits down while somebody talks already. He is out of the fight, so
// nothing hangs on where he is.
void AHataArena::TickSitting(float Seconds)
{
	const float Passed = FMath::Min(Seconds * hata::kTicksPerSecond, 8.0f);
	for (FSitting& One : Sitting)
	{
		FBody& Body = States[One.Id];
		AHataFighter* Actor = Body.Actor.Get();
		if (!Actor || One.bHung)
		{
			continue;
		}
		const float Before = One.Ticks;
		One.Ticks += Passed;
		if (Before < StandsStill)
		{
			const FVector Way = LevelOf(One.Place - Body.Footing.Feet) * FMath::Min(1.0f, Passed / (StandsStill - Before));
			Body.Footing = FHataGround::Walk(*GetWorld(), Body.Footing, Way, Combat->Find(One.Id)->def.radius * HataUnits::CmPerMetre, Ignoring, false);
			Body.FeetBefore = Body.Footing.Feet;
			const double Turn = FMath::FindDeltaAngleDegrees(Body.Yaw, LevelOf(One.Stake - Body.Footing.Feet).Rotation().Yaw);
			Body.Yaw = Body.YawBefore = Body.Yaw + Turn * FMath::Min(1.0f, Passed / (StandsStill - Before));
			Combat->SetTransform(One.Id, HataUnits::ToCore(Body.Footing.Feet), HataUnits::ToFacing(FRotator(0.0, Body.Yaw, 0.0)));
		}
		UStaticMeshComponent* Thing = Belongings.FindRef(One.Id).Get();
		USkeletalMeshComponent* Skin = Thing ? SkinOf(*Actor) : nullptr;
		One.bHung = One.Ticks >= HangsIt;
		if (!Skin)
		{
			continue;                                         // he has come with nothing
		}
		const auto Hand = [&](const FVector& To) { return FVector::Dist(Skin->GetSocketLocation(TEXT("hand_l")), To) < FVector::Dist(Skin->GetSocketLocation(TEXT("hand_r")), To) ? FName(TEXT("hand_l")) : FName(TEXT("hand_r")); };
		if (Before < TakesIt && One.Ticks >= TakesIt)
		{
			Thing->AttachToComponent(Skin, FAttachmentTransformRules::KeepWorldTransform, Hand(Thing->GetComponentLocation()));
		}
		if (One.bHung)
		{
			const FVector Reached = Skin->GetSocketLocation(Thing->GetAttachSocketName()), From = LevelOf(Body.Footing.Feet - One.Stake).GetSafeNormal();
			Thing->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			const double High = FMath::Clamp(Reached.Z - Body.Footing.Feet.Z, 80.0, 145.0);
			Thing->SetWorldLocationAndRotation(FVector(One.Stake.X, One.Stake.Y, Body.Footing.Feet.Z + High) + From * StakeThick, FRotator(0.0, From.Rotation().Yaw - 90.0, 0.0));
			Thing->SetWorldScale3D(FVector::OneVector);
		}
	}
}
