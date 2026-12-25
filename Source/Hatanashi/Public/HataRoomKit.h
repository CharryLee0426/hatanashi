#pragma once
// What the level scripts need from C++: finishing meshes in the editor, and walking a room with a capsule in the running game.
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HataRoomKit.generated.h"

class UMaterialInterface;
class UStaticMesh;

// What a capsule can reach from one point. Cells lie on a square grid; every array uses the same order.
USTRUCT(BlueprintType)
struct FHataRoomWalk
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hatanashi")
	TArray<FVector> Cells;                 // floor points, in centimetres
	UPROPERTY(BlueprintReadOnly, Category = "Hatanashi")
	TArray<bool> CanReturn;                // false: the capsule gets in but not back to the start
	UPROPERTY(BlueprintReadOnly, Category = "Hatanashi")
	bool bRanOut = false;                  // the search hit MaxCells, so the room is open somewhere
	UPROPERTY(BlueprintReadOnly, Category = "Hatanashi")
	bool bNoFloor = false;                 // a step led to a place without a floor
	UPROPERTY(BlueprintReadOnly, Category = "Hatanashi")
	FVector NoFloorAt = FVector::ZeroVector;
};

UCLASS()
class HATANASHI_API UHataRoomKit : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

	// Before an import: turns off what takes long to build. FinishMesh and SetNanite turn it on again and build once.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi")
	static void CheapenMesh(UStaticMesh* Mesh);

public:
	// Sets what an imported terrain or effect mesh needs and cannot be set from Python: materials by slot, Nanite with a full fallback, exact
	// collision for walkable meshes, distance field detail and extra bounds for meshes that the material moves.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi")
	static bool FinishMesh(UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials, bool bNanite, bool bWalkable, float DistanceFieldScale, float BoundsExtraCm);

	// The largest vertex colour per channel as the material reads it: proves that the painted layers survived the import.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi")
	static FLinearColor LargestColour(UStaticMesh* Mesh);

	// Gives an imported mesh its materials, turns Nanite on or off and keeps every triangle of the fallback, which collision and Lumen use.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi")
	static bool SetNanite(UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials, bool bNanite, bool bPreserveArea, float FallbackShare);

	// Floods the floor with a capsule that steps up StepCm and stands on slopes up to SlopeDegrees.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi", meta = (WorldContext = "WorldContext"))
	static FHataRoomWalk Walk(const UObject* WorldContext, FVector Start, float CellCm, float RadiusCm, float HalfHeightCm, float StepCm, float SlopeDegrees, int32 MaxCells);

	// The highest blocking surface under a point, or a negative distance when there is none within DepthCm.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi", meta = (WorldContext = "WorldContext"))
	static float FloorBelow(const UObject* WorldContext, FVector From, float DepthCm);

	// Whether anything solid that can be seen, or the trunk of a man, touches a sphere: used to prove that a post is really there.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi", meta = (WorldContext = "WorldContext"))
	static bool SolidAt(const UObject* WorldContext, FVector Centre, float RadiusCm, FName Tag = NAME_None);
};
