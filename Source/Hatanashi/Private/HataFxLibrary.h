#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HataFxLibrary.generated.h"

class UMaterialInterface;
class USoundWave;
class UStaticMesh;

// Everything the feedback plays and draws, by asset name. Tools/Editor/import_fx.py fills /Game/Hata/Fx/DA_HataFx; because the
// constructor of UHataFeedback refers to that asset, the cooker packs it and all it lists.
UCLASS(BlueprintType)
class UHataFxLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Hatanashi")
	TMap<FName, TObjectPtr<USoundWave>> Sounds;
	UPROPERTY(EditAnywhere, Category = "Hatanashi")
	TMap<FName, TObjectPtr<UMaterialInterface>> Materials;
	UPROPERTY(EditAnywhere, Category = "Hatanashi")
	TMap<FName, TObjectPtr<UStaticMesh>> Meshes;
};
