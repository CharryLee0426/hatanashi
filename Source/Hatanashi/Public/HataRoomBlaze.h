#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HataRoomBlaze.generated.h"

class AHataArena;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

// Straw in a room that somebody sets on fire while there is fighting ("burns" in SourceArt/rooms/*.json). It lies there like any other thing until
// the encounter says that the stack at its point is lit. Then the fire begins at one end with a small flame and dark smoke and creeps on; the straw
// turns black behind a red edge, and what stands around it is lit. For the rules it is nothing: nobody is hurt by it.
UCLASS()
class HATANASHI_API AHataRoomBlaze : public AActor
{
	GENERATED_BODY()

public:
	AHataRoomBlaze();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Whether the room itself shows the fire at this place, so that nobody else has to draw one there. Height does not matter.
	static bool Tends(const UWorld* World, const FVector& Place);

	void Catch(float AlreadyBurning = 0.0f);        // seconds

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> Straw;
	// Three tongues, each a little later than the one before. The straw's front is +Y, as with every mesh of the rooms.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> FirstFlames;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> NextFlames;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> LastFlames;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> Smoke;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> Embers;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FVector Point = FVector::ZeroVector;            // the "stack" of the room whose news lights it
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Lumens = 1100.0f;                         // when it burns well
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Size = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SmokeAmount = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Seed = 0.0f;

private:
	void FindArena();
	void Show();

	TWeakObjectPtr<AHataArena> Arena;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Charring;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Smoking;
	float Age = -1.0f;                              // seconds since it caught fire
};
