#include "HataArenaGround.h"
#include "HataFighter.h"
#include "Algo/Reverse.h"
#include "CollisionShape.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"

namespace
{
	constexpr double HighestStep = 45.0;                // from one level place straight to another
	constexpr double HighestBank = 60.0;                // over a steep side, for example of a fallen trunk
	constexpr double FlatNormal = 0.719;                // the cosine of 44 degrees
	constexpr double GroundDeepestDrop = 120.0;         // how far below the feet ground is looked for
	constexpr double Headroom = 168.0;                  // a little less than the tallest body, so that nobody hangs in a door
	constexpr double WallSkin = 0.5, MostPush = 10.0;
	constexpr double OpenGround = 600.0;                // how far one has to get from the foot of a drop
	constexpr double GridSize = 45.0, GridRadius = 37.0;
	constexpr int32 MostPlaces = 15000;
	const FIntPoint GridSteps[8] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};

	FVector Level2D(const FVector& V) { return FVector(V.X, V.Y, 0.0); }

	bool GroundBelow(const UWorld& World, const FVector& Feet, FHitResult& Ground, const FCollisionQueryParams& Ignoring)
	{
		// From the height of the hips, so that a body which has come to stand inside a stone finds its top.
		return World.LineTraceSingleByChannel(Ground, Feet + FVector(0.0, 0.0, 90.0), Feet - FVector(0.0, 0.0, GroundDeepestDrop), ECC_Pawn, Ignoring);
	}

	FVector Slide(const UWorld& World, const FVector& Feet, const FVector& Delta, double Radius, const FCollisionQueryParams& Ignoring)
	{
		// What is lower than a step is walked over instead of into.
		const double Half = FMath::Max((Headroom - HighestStep) * 0.5, Radius);
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(static_cast<float>(Radius - 1.0), static_cast<float>(Half));
		FVector At = Feet + FVector(0.0, 0.0, HighestStep + Half), Left = Delta;
		for (int32 i = 0; i < 3 && Left.SizeSquared() > 1.0e-4; ++i)
		{
			FHitResult Hit;
			if (!World.SweepSingleByChannel(Hit, At, At + Left, FQuat::Identity, ECC_Pawn, Shape, Ignoring))
			{
				At += Left;
				break;
			}
			const FVector Wall = Level2D(Hit.Normal).GetSafeNormal();
			if (Wall.IsNearlyZero())
			{
				break;                                   // a ceiling or a floor: neither can be walked around
			}
			const double Length = Left.Size();
			const double Free = Hit.bStartPenetrating ? 0.0 : FMath::Clamp(Hit.Distance - WallSkin, 0.0, Length);
			At += Hit.bStartPenetrating ? Wall * FMath::Min(Hit.PenetrationDepth + WallSkin, MostPush) : Left / Length * Free;
			Left *= (Length - Free) / Length;
			Left -= Wall * FMath::Min(0.0, Left | Wall);
		}
		return FVector(At.X, At.Y, Feet.Z);
	}
}

FHataGround::FFooting FHataGround::Walk(const UWorld& World, const FFooting& From, const FVector& Delta, double Radius, const FCollisionQueryParams& Ignoring, bool bMayDrop)
{
	const FVector Wanted = Level2D(Delta);
	if (Wanted.SizeSquared() < 1.0e-4)
	{
		return From;
	}
	// Straight on first. A bank that is too steep and the edge of a drop are followed like a wall, to whichever side works.
	for (const double Turn : {0.0, 30.0, -30.0, 60.0, -60.0, 80.0, -80.0})
	{
		const FVector Way = Wanted.RotateAngleAxis(Turn, FVector::UpVector) * FMath::Cos(FMath::DegreesToRadians(Turn));
		FFooting To = From;
		To.Feet = Slide(World, From.Feet, Way, Radius, Ignoring);
		FHitResult Ground;
		if (!GroundBelow(World, To.Feet, Ground, Ignoring))
		{
			FHitResult Here;
			if (!GroundBelow(World, From.Feet, Here, Ignoring))
			{
				return To;                               // a map without any ground does not hold anybody back
			}
			continue;
		}
		// A steep bank counts as one step, from where it began. The limits are the same up and down: whoever gets into a place has to
		// be able to leave it again, because there is no jump.
		const bool bFlat = Ground.ImpactNormal.Z >= FlatNormal, bOverBank = !bFlat || From.bOnBank;
		const double Height = Ground.ImpactPoint.Z, Step = Height - From.Level;
		if (Ground.bStartPenetrating || FMath::Abs(Step) > (bOverBank ? HighestBank : HighestStep))
		{
			const FFooting Below{FVector(To.Feet.X, To.Feet.Y, Height), Height, false};
			if (bMayDrop && Turn == 0.0 && Step < 0.0 && bFlat && !Ground.bStartPenetrating && !IsCaught(World, Below, Radius, Ignoring, OpenGround))
			{
				return Below;
			}
			continue;
		}
		To.Feet.Z = Height;
		To.Level = bFlat ? Height : From.Level;
		To.bOnBank = !bFlat;
		return To;
	}
	// Rock above a steep side can push a body further down it than it may climb. Rather than hang there it slides on down.
	if (From.bOnBank)
	{
		for (const double Turn : {0.0, 45.0, -45.0, 90.0, -90.0, 135.0, -135.0, 180.0})
		{
			const FVector To = Slide(World, From.Feet, Wanted.RotateAngleAxis(Turn, FVector::UpVector), Radius, Ignoring);
			FHitResult Ground;
			if (GroundBelow(World, To, Ground, Ignoring) && !Ground.bStartPenetrating && Ground.ImpactPoint.Z < From.Feet.Z - 0.5)
			{
				const double Height = Ground.ImpactPoint.Z;
				const bool bFlat = Ground.ImpactNormal.Z >= FlatNormal;
				return {FVector(To.X, To.Y, Height), bFlat ? Height : FMath::Min(From.Level, Height + HighestBank), !bFlat};
			}
		}
	}
	return From;
}

bool FHataGround::IsCaught(const UWorld& World, const FFooting& From, double Radius, const FCollisionQueryParams& Ignoring, double Far)
{
	constexpr double CellSize = 15.0, Step = 6.0;
	constexpr int32 MostLookedAt = 90;
	const auto CellAt = [](const FFooting& F) { return FIntVector(FMath::RoundToInt32(F.Feet.X / CellSize), FMath::RoundToInt32(F.Feet.Y / CellSize), FMath::RoundToInt32(F.Feet.Z / CellSize)); };
	TArray<FFooting> Open = {From};
	TSet<FIntVector> Known = {CellAt(From)};
	for (int32 i = 0; i < MostLookedAt && !Open.IsEmpty(); ++i)
	{
		// The farthest place first: on open ground that is a straight line.
		int32 Best = 0;
		for (int32 k = 1; k < Open.Num(); ++k)
		{
			if (FVector::DistSquared2D(Open[k].Feet, From.Feet) > FVector::DistSquared2D(Open[Best].Feet, From.Feet)) { Best = k; }
		}
		const FFooting Here = Open[Best];
		Open.RemoveAtSwap(Best);
		for (int32 Way = 0; Way < 8; ++Way)
		{
			FFooting To = Here;
			for (int32 k = 0; k < 3; ++k)
			{
				To = Walk(World, To, FRotator(0.0, 45.0 * Way, 0.0).Vector() * Step, Radius, Ignoring, false);
			}
			if (FVector::Dist2D(To.Feet, From.Feet) >= Far)
			{
				return false;
			}
			bool bOld = false;
			Known.Add(CellAt(To), &bOld);
			if (!bOld)
			{
				Open.Add(To);
			}
		}
	}
	return true;
}

// ---- Finding a way ----------------------------------------------------------------------------------------------------------

FIntPoint FHataGround::CellOf(const FVector& Feet) const
{
	return FIntPoint(FMath::RoundToInt32(Feet.X / GridSize), FMath::RoundToInt32(Feet.Y / GridSize));
}

void FHataGround::Begin(const UWorld& World, const FVector& Start, const FCollisionQueryParams& Ignoring)
{
	Map = &World;
	Ignored = Ignoring;
	Places.Reset();
	Found.Reset();
	Grown = 0;
	FPlace& First = Places.AddDefaulted_GetRef();
	First.Footing = {Start, Start.Z};
	First.Cell = CellOf(Start);
	Found.Add(First.Cell, 0);
}

void FHataGround::Grow(int32 Count)
{
	for (; Count > 0 && Grown < Places.Num(); --Count, ++Grown)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			Places[Grown].Next[i] = INDEX_NONE;
			const FFooting Here = Places[Grown].Footing;
			const FIntPoint Cell = Places[Grown].Cell + GridSteps[i];
			const FVector Goal(Cell.X * GridSize, Cell.Y * GridSize, Here.Feet.Z);
			FFooting There = Here;
			for (int32 Part = 0; Part < 2; ++Part)       // short enough that nothing thin is stepped across
			{
				There = Walk(*Map, There, Level2D(Goal - There.Feet) * (Part ? 1.0 : 0.5), GridRadius, Ignored);
			}
			if (FVector::Dist2D(There.Feet, Goal) > GridSize * 0.3)
			{
				continue;
			}
			if (const int32* Known = Found.Find(Cell))
			{
				// The same spot on another storey, for example under a bridge, is left out of the map.
				Places[Grown].Next[i] = FMath::Abs(Places[*Known].Footing.Feet.Z - There.Feet.Z) < HighestStep ? *Known : INDEX_NONE;
			}
			else if (Places.Num() < MostPlaces)
			{
				FPlace New;
				New.Footing = There;
				New.Cell = Cell;
				const int32 Index = Places.Add(New);
				Found.Add(Cell, Index);
				Places[Grown].Next[i] = Index;
			}
		}
	}
}

int32 FHataGround::PlaceNear(const FVector& Feet) const
{
	const FIntPoint Middle = CellOf(Feet);
	int32 Best = INDEX_NONE;
	double Nearest = TNumericLimits<double>::Max();
	for (int32 Ring = 0; Ring <= 3 && Best == INDEX_NONE; ++Ring)
	{
		for (int32 X = -Ring; X <= Ring; ++X)
		{
			for (int32 Y = -Ring; Y <= Ring; ++Y)
			{
				const int32* Index = FMath::Max(FMath::Abs(X), FMath::Abs(Y)) == Ring ? Found.Find(Middle + FIntPoint(X, Y)) : nullptr;
				const double Distance = Index ? FVector::Dist(Places[*Index].Footing.Feet, Feet) : 0.0;
				if (Index && Distance < Nearest)
				{
					Nearest = Distance;
					Best = *Index;
				}
			}
		}
	}
	return Best;
}

TArray<FVector> FHataGround::FindWay(const FVector& From, const FVector& To, double& OutMissedBy)
{
	OutMissedBy = FVector::Dist2D(From, To);
	Grow(MostPlaces);
	TArray<FVector> Way;
	const int32 Start = PlaceNear(From);
	if (!Map || Start == INDEX_NONE)
	{
		return Way;
	}
	struct FOpen { double Guess; int32 At; bool operator<(const FOpen& Other) const { return Guess < Other.Guess; } };
	TArray<FOpen> Open;
	TArray<double> Costs;
	TArray<int32> Before;
	TBitArray<> Done(false, Places.Num());
	Costs.Init(TNumericLimits<double>::Max(), Places.Num());
	Before.Init(INDEX_NONE, Places.Num());
	const auto Left = [&](int32 At) { return FVector::Dist2D(Places[At].Footing.Feet, To); };
	Costs[Start] = 0.0;
	Open.HeapPush({Left(Start), Start});
	int32 Best = Start;
	while (!Open.IsEmpty())
	{
		FOpen Next;
		Open.HeapPop(Next);
		if (Done[Next.At])
		{
			continue;
		}
		Done[Next.At] = true;
		if (Left(Next.At) < Left(Best))
		{
			Best = Next.At;
			if (Left(Best) < GridSize)
			{
				break;
			}
		}
		for (const int32 At : Places[Next.At].Next)
		{
			if (At == INDEX_NONE || Done[At])
			{
				continue;
			}
			const double Cost = Costs[Next.At] + FVector::Dist2D(Places[Next.At].Footing.Feet, Places[At].Footing.Feet);
			if (Cost < Costs[At])
			{
				Costs[At] = Cost;
				Before[At] = Next.At;
				Open.HeapPush({Cost + Left(At), At});
			}
		}
	}
	OutMissedBy = Left(Best);
	for (int32 At = Best; At != INDEX_NONE; At = Before[At])
	{
		Way.Add(Places[At].Footing.Feet);
	}
	Algo::Reverse(Way);
	if (OutMissedBy < GridSize * 1.5)
	{
		Way.Add(To);
	}
	return Way;
}

// ---- Checking a room ----------------------------------------------------------------------------------------------------------

TArray<FHataGround::FReached> FHataGround::Explore(const UWorld& World, const FVector& Start, double Radius, const FCollisionQueryParams& Ignoring)
{
	// Bodies are not moved to the middle of a cell: they stay wherever their steps have taken them, as in a fight.
	constexpr double CellSize = 15.0, RunStep = 6.0, DodgeStep = 18.0;
	constexpr int32 MostChecked = 200000;
	const auto CellAt = [](const FFooting& F) { return FIntVector(FMath::RoundToInt32(F.Feet.X / CellSize), FMath::RoundToInt32(F.Feet.Y / CellSize), FMath::RoundToInt32(F.Level / CellSize)); };
	TArray<FFooting> Been = {{Start, Start.Z}};
	TArray<TArray<int32>> CameFrom;
	CameFrom.AddDefaulted();
	TMap<FIntVector, int32> Known = {{CellAt(Been[0]), 0}};
	for (int32 At = 0; At < Been.Num() && Been.Num() < MostChecked; ++At)
	{
		for (int32 i = 0; i < 16; ++i)
		{
			const FVector Way = FRotator(0.0, 45.0 * (i / 2), 0.0).Vector();
			FFooting To = Been[At];
			for (int32 Step = 0; Step < (i % 2 ? 1 : 3); ++Step)
			{
				To = Walk(World, To, Way * (i % 2 ? DodgeStep : RunStep), Radius, Ignoring);
			}
			const FIntVector Cell = CellAt(To);
			const int32* Old = Known.Find(Cell);
			const int32 Index = Old ? *Old : Been.Add(To);
			if (!Old)
			{
				Known.Add(Cell, Index);
				CameFrom.AddDefaulted();
			}
			if (Index != At)
			{
				CameFrom[Index].Add(At);
			}
		}
	}
	TArray<FReached> Result;
	for (const FFooting& Place : Been)
	{
		Result.Add({Place.Feet, false});
	}
	TArray<int32> Open = {0};
	Result[0].bCanReturn = true;
	while (!Open.IsEmpty())
	{
		for (const int32 Before : CameFrom[Open.Pop()])
		{
			if (!Result[Before].bCanReturn)
			{
				Result[Before].bCanReturn = true;
				Open.Add(Before);
			}
		}
	}
	// Every cell remembers only the first footing that came by, and another one may well find the way out. So whoever seems to be
	// lost walks on from exactly where he stands until he meets a place that leads back.
	const auto WalksBack = [&](const FFooting& From)
	{
		TArray<FFooting> Way = {From};
		TSet<FIntVector> Seen;
		for (int32 At = 0; At < Way.Num() && At < 1500; ++At)
		{
			for (int32 i = 0; i < 8; ++i)
			{
				FFooting To = Way[At];
				for (int32 Step = 0; Step < 3; ++Step)
				{
					To = Walk(World, To, FRotator(0.0, 45.0 * i, 0.0).Vector() * RunStep, Radius, Ignoring);
				}
				const FIntVector Fine(FMath::RoundToInt32(To.Feet.X / 5.0), FMath::RoundToInt32(To.Feet.Y / 5.0), FMath::RoundToInt32(To.Level / 5.0));
				const int32* Old = Known.Find(CellAt(To));
				if (Old && Result[*Old].bCanReturn)
				{
					return true;
				}
				bool bOld = false;
				Seen.Add(Fine, &bOld);
				if (!bOld)
				{
					Way.Add(To);
				}
			}
		}
		return false;
	};
	TArray<int32> Lost;
	for (int32 i = 0; i < Been.Num(); ++i)
	{
		if (!Result[i].bCanReturn && !IsCaught(World, Been[i], Radius, Ignoring, RescueRange) && !WalksBack(Been[i]))
		{
			Lost.Add(i);
		}
	}
	for (FReached& Place : Result)
	{
		Place.bCanReturn = true;
	}
	for (const int32 i : Lost)
	{
		Result[i].bCanReturn = false;
	}
	return Result;
}
