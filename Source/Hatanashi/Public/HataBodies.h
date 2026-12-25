#pragma once
#include "CoreMinimal.h"
#include "Hata/Types.h"

namespace hata { struct Profile; }

// Who wears which body, stands in which stance and carries what: Content/Data/bodies. The rules never look at it.
// Somebody whose own mesh SK_<id> does not exist yet borrows another one, a stance without clips takes those of its base, and a move
// without a clip takes the one that is named here. So a new enemy can be fought before he has been drawn.
// Something that he has with him all the time and that no clip knows of: a lantern, a rolled flag.
struct FHataCarried
{
	FString Mesh;
	FTransform At;                               // from the ground between his feet, X ahead
	float Lumens = 0.0f;                         // it shines ...
	FVector LightAt = FVector::ZeroVector;       // ... from here, in the space of the mesh
	FString Bone;                                // it goes with this bone, and At counts for the pose he was modelled in. Without one it stays where it is, for people who do not move about
	std::string GivenOn;                         // the line with which he gives it away: from then on the player holds it, in the same way
	FString Cloth;                               // the material of its cloth, when it is not the one that the mesh has
};

// Something that stands in a map without people from the moment on when the story has set a flag.
struct FHataThing
{
	std::string Flag;
	FString Place, Mesh, Material;               // "hub" or the id of a room
	FTransform At;                               // its height counts from the ground there
};

struct FHataBody
{
	FString Id;                                  // written without "enemy_", "boss_" or "npc_"
	TArray<FString> Names;                       // speaker names of the script that mean the same person
	FString Style;                               // a stance, or "hub" for people who do not fight
	FString Mesh;                                // the body he borrows; empty = that of the hero
	float Scale = 1.0f;                          // of the borrowed body
	FString Pose;                                // resting pose of people who do not fight
	TMap<FString, FString> Rooms;                // room id -> the pose he rests in there instead
	TArray<FString> Wear;                        // loose armour for the borrowed body
	TMap<FString, FString> WearAt;               // a piece of Wear -> "back" for the rows "wear.back" of anim_build.py, when he does not wear it where others do
	FString Mask, BrokenMask;                    // a piece of Wear that comes off in the last talk, and what then lies on the ground
	TMap<FString, FString> Clips;                // move id -> the clip that is played for it
	TMap<FString, FString> States;               // mechanicState -> the clip that shows it. A move whose own clip is among them follows the state, too
	bool bMirror = false;                        // he stands the other way round, and of every clip he takes the one that is turned round, if there is one: "<clip>_m"
	TArray<FTransform> Sheaths;                  // on the pelvis: SM_Katana_A put there is a sword in the sheath that belongs to his body. Then he can stand there without a blade in his hand
	TArray<FHataCarried> Carries;
	FString InsteadOf;                           // this row is no fighter of its own: in the rooms of InRooms the fighter with that id looks like this one. The rules know nothing of it
	TArray<FString> InRooms;
	TMap<FString, FString> First;                // room id -> the body of the first of them there: somebody of whom people speak
	TMap<FString, FString> Becomes;              // mechanicState -> the id of the row that he is from then on, in the middle of a fight: another weapon, another stance, or another body with less on it. He never goes back
	FString Banner, BannerDown;                  // the banner that he plants in the field, and what lies there when it has been cut down: for whoever draws it (HataFx)
	std::string Unless;                          // the flag from which on he is not among them any more; may be empty
};

namespace HataBodies
{
	const FHataBody* Find(const FString& IdOrName);          // with or without the prefix; nullptr for a stranger
	const FHataBody& Hero(hata::Rank Rank);
	FString LookIn(const FString& Id, const FString& Room);  // the id under which this fighter is to be drawn there: his own, or that of the row that stands in for him
	FString FirstIn(const FString& Look, const FString& Room, const hata::Profile& Profile);       // and the first one of that look there, when that is somebody of whom people speak; else empty
	FString BaseOf(const FString& Style);                    // whose clips and weapons a stance takes when it has none; may be empty
	FString StrikeOf(const FString& Style);                  // the attack that stands in for one without a clip
	const TArray<FHataThing>& Things();
	FString PropFor(const FString& Mesh);                    // a mesh that exists already, for one that does not; empty when none is named
}
