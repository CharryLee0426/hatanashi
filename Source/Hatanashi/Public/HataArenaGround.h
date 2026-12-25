#pragma once
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"

// Walking without a movement component or a navigation mesh. The limits are those of the room checks in Tools/QA: steps of
// 45 cm and slopes of 44 degrees. Steep banks are crossed up to 60 cm.
class FHataGround
{
public:
	// Where a body is and the height of the last level ground under it, from which a step up is measured.
	struct FFooting { FVector Feet = FVector::ZeroVector; double Level = 0.0; bool bOnBank = false; };

	// Moves over the ground by at most Delta: slides along walls and steep banks, and stays where there is no ground.
	// bMayDrop: also off an edge that is too high to climb, if one can walk on from below it.
	static FFooting Walk(const UWorld& World, const FFooting& From, const FVector& Delta, double Radius, const FCollisionQueryParams& Ignoring, bool bMayDrop = true);

	static constexpr double RescueRange = 250.0;             // the arena takes a body out of any place that is smaller than this
	// Whether a body cannot get as far as Far from here, in centimetres and without a drop. Cheap where the ground is open.
	static bool IsCaught(const UWorld& World, const FFooting& From, double Radius, const FCollisionQueryParams& Ignoring, double Far);

	// The map of places that can be reached from Start. It grows by itself with Grow, and at once when a way is asked for.
	void Begin(const UWorld& World, const FVector& Start, const FCollisionQueryParams& Ignoring);
	void Grow(int32 Places);
	// Points on the way. When To cannot be reached they end at the nearest place that can, and OutMissedBy says how far off that is.
	TArray<FVector> FindWay(const FVector& From, const FVector& To, double& OutMissedBy);

	// For the room checks: every place a body of this size gets to from Start, running and dodging, and whether it gets back. Places
	// so small that the arena takes a body out of them again (IsCaught) count as such.
	struct FReached { FVector Feet; bool bCanReturn = false; };
	static TArray<FReached> Explore(const UWorld& World, const FVector& Start, double Radius, const FCollisionQueryParams& Ignoring);

private:
	struct FPlace { FFooting Footing; FIntPoint Cell; int32 Next[8]; };

	FIntPoint CellOf(const FVector& Feet) const;
	int32 PlaceNear(const FVector& Feet) const;

	const UWorld* Map = nullptr;
	FCollisionQueryParams Ignored;
	TArray<FPlace> Places;
	TMap<FIntPoint, int32> Found;
	int32 Grown = 0;                                          // places whose neighbours are known
};
