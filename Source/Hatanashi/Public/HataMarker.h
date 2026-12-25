#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HataMarker.generated.h"

UENUM(BlueprintType)
enum class EHataMarker : uint8
{
	PlayerStart,     // where the player enters
	EnemySpawn,      // Order gives the filling order; the arena uses as many as it needs
	Door,            // Order 0..2, left to right; Label shows above it
	Clue,            // Id is the clue id
	Npc,             // Id is the speaker name used in the narrative data
	Reward,          // where the boon choice appears after a fight
	Post,            // solid post or wall that catches Gonzo's spear and stops arrows
	Listen,          // centre of the room's ambience
	Look,            // a thing that is talked about; Id is the id of the talk's first line, or None for every talk of this room
	// From chapter 2 on. New kinds are added at the end, because the maps store the number.
	Cover,           // a thing to stand behind: Order is how many hits it takes, 0 for one that cannot be broken. Shots stop at Radius around it; its mesh does not count for them
	Point            // a place with a purpose. Id says which: lane (Order 2n and 2n+1 are the two ends of lane n), rack, stake, keg, bell, door, banner, stand, boat or stack
};

// Placed by the level scripts and read by the game. Contract file: only the integrator changes it.
UCLASS()
class HATANASHI_API AHataMarker : public AActor
{
	GENERATED_BODY()

public:
	AHataMarker();
	virtual void PostInitializeComponents() override;
	FString IdText() const;    // as the room's source has it, in small letters. Empty for None

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	EHataMarker Kind = EHataMarker::PlayerStart;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FName Id;                  // never compare its text: a packaged game keeps one spelling for each name, the first it meets anywhere, and that may be "Boat". IdText() is for that
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	int32 Order = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Radius = 100.0f;     // centimetres: interaction or post radius
};
