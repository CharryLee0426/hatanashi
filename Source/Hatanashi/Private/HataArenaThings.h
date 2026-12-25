#pragma once
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Hata/Combat.h"

class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;

// What stands in a room and can be hit: covers, kegs, racks, stakes. The core decides what becomes of them. This puts up their meshes, takes
// them away when they are broken, and knows which solid shapes belong to them: a shot passes those, because the core stops it itself.
// What a shield bearer carries belongs to his body, a banner to whoever plants it, and a pot to the effects.
//
// A map may bring the mesh of a thing itself. Its component then carries the tag "HataCover" (ARCHITECTURE.md 11.1) and holds nothing but
// such meshes; the one whose middle lies on the marker goes when the thing breaks. Where the map has none, the row of the tag in
// Content/Data/combat/things.json says which mesh of the project stands there.
class FHataArenaThings
{
public:
	static const FName CoverTag;

	struct FPlace { FName Tag; FVector At = FVector::ZeroVector; double Yaw = 0.0; float Radius = 0.0f; };      // a Cover or Point marker, on the ground
	void Begin(AActor& InOwner, TArray<FPlace> InPlaces);
	// These places get their thing only with the first step, when whoever it belongs to thinks for the first time. It is put up now, so that the
	// room is complete when the picture comes. After that step whatever nobody has claimed goes again.
	void Expect(FName Tag);
	// After the room has been set up, and after every step. True when something solid has come or gone.
	bool Follow(const hata::CombatWorld& World, double FloorZ);
	// What belongs on the n-th thing of this name ("hangs" in things.json) and somebody carries there; nullptr when nothing does.
	UStaticMesh* Hangs(FName Tag, int32 Order);
	// Everything that a shot or a pot in the air has nothing to do with.
	void LeaveOut(FCollisionQueryParams& Params) const;

private:
	struct FLook { FString Mesh, Broken; double Turn = 0.0; TArray<FString> Hangs; };
	struct FStanding
	{
		FTransform Where;
		FName Tag;
		TWeakObjectPtr<UPrimitiveComponent> Shape;
		int32 Instance = INDEX_NONE;                        // of a component of the map that holds many
		bool bOwn = false;                                  // put up here, not by the map
	};

	void ReadLooks();
	UStaticMesh* Find(const FString& Name);
	UStaticMeshComponent* PutUp(UStaticMesh* Mesh, const FTransform& Where, bool bSolid);
	bool FindInMap(FStanding& Thing, double Within) const;
	void Stand(FStanding& Thing, FVector At, double Radius);     // finds its mesh or puts one up
	void TakeDown(FStanding& Thing);

	TWeakObjectPtr<AActor> Owner;
	TArray<FPlace> Places;
	TMap<FName, FLook> Looks;
	TMap<FString, TStrongObjectPtr<UStaticMesh>> Meshes;    // loaded while the picture is still black
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Shapes;     // tagged ones of the map, and those put up here
	TMap<hata::PropId, FStanding> Standing;
	TArray<FStanding> Expected;
};
