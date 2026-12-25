#pragma once
#include "CoreMinimal.h"

// Somebody who has to be seen past a cloth, and how much it matters.
struct FHataSeen
{
	FVector Feet = FVector::ZeroVector;
	float Tall = 170.0f, Matters = 1.0f, Wide = 25.0f;           // centimetres; Wide: to each side of his middle
};

// A chest round which the cloth opens. For himself it opens as far as he stands, for it can hang against him.
struct FHataSpot
{
	FVector Chest = FVector::ZeroVector;
	bool bHimself = false;
};

// The cloth of a banner that stands in the ground, taken for a board: whom it hides from the camera, how much of him is seen through it, and how it has to hang
// so that it hides nobody. Centimetres and degrees. Without an engine object, so that it can be tested.
struct FHataCloth
{
	FVector Foot = FVector::ZeroVector;                          // of the pole
	float Yaw = 0.0f;                                            // the way along the cloth
	float From = 0.0f, To = 0.0f;                                // along it, from the pole
	float Low = 0.0f, High = 0.0f;                               // above the foot
	float Before = 0.0f;                                         // it hangs so far beside the pole, to the right of that way
	float Bows = 0.0f;                                           // and its free edge stands off so far to the right when the wind is in it
	bool bWall = false;                                          // it opens as the walls of a room do, wide, and not only for the shape of a man

	static FHataCloth OnPole(const FVector& Foot, float Yaw, float Width, float Top, float Height);      // one of M_HataFlag, as its material says
	static FHataCloth Own(const FVector& Foot, float Yaw);       // SM_SakichiBanner_A
	static FHataCloth Field(const FVector& Foot, float Yaw);     // SM_RoomRedBanner_A

	// The share of him behind which the cloth lies, 0 to 1. With Spots only what cannot be seen through the sieve counts: these are the chests round which it opens.
	float Hides(const FVector& Eye, const FHataSeen& Who, TConstArrayView<FHataSpot> Spots = {}) const;
	// The share of all of them, each as much as he matters.
	float Hides(const FVector& Eye, TConstArrayView<FHataSeen> Whom) const;
	// The same cloth with a hand's breadth or two round it, and they as much wider: everybody moves, and the wind bellies it out.
	float Nears(const FVector& Eye, TConstArrayView<FHataSeen> Whom) const;
	// Centimetres between the cloth and the middle line of somebody who stands there.
	float Beside(const FVector& Feet) const;
	// How many degrees it has to turn, and which way round, until it hides as little of them as it can. The first of them is he himself: the cloth shall not hang in
	// him, and on its way it goes round him and not through him, or before his face, if the other way is free. Of places that are as good in that it takes the nearest.
	// Fresh: it has just been planted and may go as far as it likes. Likes: how much it is worth that one sees its broad side.
	float Clears(const FVector& Eye, TConstArrayView<FHataSeen> Whom, bool bFresh = false, float Likes = 0.05f) const;
	// How plainly its shape is seen from there: 1 its broad side, 0 its edge.
	float Broad(const FVector& Eye) const;
};

// How a cloth turns on its pole: it takes its time to begin and to end, and nothing makes it jump.
struct FHataTurn
{
	float Left = 0.0f, Speed = 0.0f;                             // degrees that it still has to go, with their sign, and degrees a second
	float Step(float Most, float Keen, float Eases, float Seconds);      // the degrees of this picture
};

// Whether the wind is in a cloth: it fills a little too far and settles, and it falls slack in the same way.
struct FHataSail
{
	float Full = 0.55f, Goes = 0.0f;                             // Full: 0 slack, 1 full, as in M_HataFlag
	void Follow(float Wanted, float Seconds);
};

// Whether the ground has said yet what the cloth says. A change that comes while the dust of the last one still flies is told afterwards, if it is still true.
struct FHataTold
{
	bool bHelps = false;
	float Due = 0.0f;
	bool Tells(bool bNow, float Now, float Again);               // now it has to be told
};

namespace HataFx
{
	// How far the sieve is open at this place of a cloth, 0 to 1, for a camera at Eye. Walls: SIEVE in Tools/Editor/people_assets.py, which is sieve() in build_rooms.py. A cloth: that and SIEVE_MORE.
	float Opens(const FVector& Eye, const FVector& Here, TConstArrayView<FHataSpot> Spots, bool bWall = false);
	constexpr float WallLets = 0.82f, ClothLets = 0.95f;         // so much of the light goes through where it is open
	constexpr float SailAlone = 0.55f, SailHelps = 1.0f, SailIdle = 0.0f;      // a cloth that says nothing (FULL in people_assets.py), one that helps, and one that could and does not. Nothing else is ever full
}
