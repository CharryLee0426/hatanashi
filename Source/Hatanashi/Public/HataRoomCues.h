#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HataRoomCues.generated.h"

class AHataRoomPerson;
class UStaticMeshComponent;

// What a room hears of the story while it is told. Its people and its gate can wait for a moment: "then" and "swings" in SourceArt/rooms/*.json.
// A moment is "quiet" (the last enemy has fallen), "open" (what is said by itself has been said, he can take his reward and go), or the id of a line: from then on
// when somebody says it, and at the latest when the room opens, because the same words are not said on every visit.
UCLASS()
class HATANASHI_API UHataRoomCues : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	static bool Has(const UWorld* World, const FString& Moment);
	static void Pretend(UWorld* World, const FString& Moment, bool bAtOnce = false);      // hata.RoomCue: for pictures and tests
	static bool AtOnce(const UWorld* World);                                  // for pictures: they may change their places in the middle of one
	// Whether somebody who stands there would be in the picture just now, walls not counted. People change their place only where nobody sees it.
	static bool InPicture(const UWorld* World, const FVector& Feet);
	static bool Within(const FVector& Eye, const FRotator& Aim, float Fov, float Aspect, const FVector& Place);       // the same for one point and one lens
	// The men of the list who were given back to him when he came into this place of rest, the first who fell first.
	static TArray<FString> CameBack(const UWorld* World);

private:
	void Hear(const TCHAR* What, const FString& Detail);
	TWeakObjectPtr<const UWorld> Here;                    // the world of what has been heard
	TSet<FString> Heard;
	TOptional<TArray<FString>> Fallen;                    // when he chose his last door; not known when he has gone on with a saved game
	FDelegateHandle Listens;
};

// One leaf of a gate, which the men who lean on it push open once the moment has come and he looks. Its pivot is its hinge.
UCLASS()
class HATANASHI_API AHataRoomLeaf : public AActor
{
	GENERATED_BODY()

public:
	AHataRoomLeaf();
	virtual void Tick(float DeltaSeconds) override;
	static float Opened(float Share);                     // how much of its way it has made after this share of the time: a heavy one, it starts slowly
	bool IsReady() const;                                 // the moment has come, and at least half of its men are there
	bool IsSeen() const;                                  // it waits for his eye, but only for a while
	void Begin();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FString Moment;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Opens = 60.0f;                                  // degrees, with its sign
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Seconds = 8.0f;

private:
	TArray<AHataRoomPerson*> Mine() const;                // those who push this leaf and not the other one
	struct FMan { TWeakObjectPtr<AHataRoomPerson> Body; FTransform At; };         // seen from the leaf when it was still shut
	TArray<FMan> Men;
	bool bMoves = false;
	float Passed = 0.0f, Search = 0.0f, Waited = 0.0f;
	FRotator Shut = FRotator::ZeroRotator;
};
