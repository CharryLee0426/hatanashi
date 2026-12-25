#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HataRoomPerson.generated.h"

class AHataArena;
class UMaterialInterface;
class FHataAnimKit;
class UAnimSequence;
class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FHataAnimClip;

// Somebody who only belongs to the picture of a room: a gunner on the platform, a prisoner before the targets ("people" in SourceArt/rooms/*.json).
// He has a body of the cast and breathes, and for the rules he is nobody: he has no health, takes no place and is never aimed at. The gunner of a
// lane does what is heard there: when it is lit he takes aim, when it is fired down his gun goes off, and he loads it to the three counts.
UCLASS()
class HATANASHI_API AHataRoomPerson : public AActor
{
	GENERATED_BODY()

public:
	AHataRoomPerson();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	// How high the gunner of a lane stands, in centimetres: Muzzle is the first end of the lane. Without a gunner there it is Floor.
	static double Stand(const UWorld* World, const FVector& Muzzle, double Floor);
	// Everybody and everything in the world that depends on the story comes or goes as if these flags were set as well: for pictures, hata.RoomFlags
	static void ShowWith(const UWorld* World, const TArray<FString>& Pretended);
	// Whether the player has all flags of Needs and none of Blocks, or pretends to
	static bool StoryAllows(const AActor* Asks, const TArray<FString>& Needs, const TArray<FString>& Blocks, const TArray<FString>& Pretended);
	TArray<UMaterialInterface*> Looks() const;  // the materials of all that is seen of him and of what he holds

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UCapsuleComponent> Trunk;        // nobody walks through a man. Where nobody gets it is switched off
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<UAnimSequence> Loop;             // what he does all the time, from SourceArt/rooms/scripts/room_clips.py ...
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FString Does;                               // ... or without one a clip of the fighters. "gunner": what his lane asks for
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FString Alarm;                              // a clip of the fighters: what he does instead while there is fighting in the room
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FString> Needs;                      // flags of the story without which he is not there ...
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FString> Blocks;                     // ... and those with which he is there no longer
	// A moment of the story from which on he is There instead (UHataRoomCues), and does ThereLoop. He goes while neither place is in the picture, and not where somebody stands or lies.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FString Moment;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	bool bNotBefore = false;                    // until then nobody sees him
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FTransform There;                           // the middle of his trunk, like the place of the actor
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<UAnimSequence> ThereLoop;        // or the same as before
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float ThereTrunk = 0.0f;                    // cm: nobody walks through him there. 0: nobody gets there
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	bool bPushes = false;                       // against the leaf of a gate (AHataRoomLeaf): when it opens he goes with it, and does Steps
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<UAnimSequence> Steps;
	// In a place of rest: he is the first or the second of the men who have come back to the list there, with that man's body, and not there when nobody has.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	int32 Returns = 0;
	bool IsThere() const { return bCame; }      // at his second place
	void GoesAlong(const FTransform& At, float Speed);       // cm a second; 0: he stands still again
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<UStaticMesh> Holds;              // upright between his two hands as they are in the first frame of his loop, or on the palm of the right one if he has something in the left; then it goes with the right one
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<UStaticMesh> Left;               // in his left hand, held like the bow of an archer: +Z of the mesh on the side of the thumb, +X along the knuckles
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Seed = 0.0f;                          // nobody breathes in step with the next man
	// He would hide a fighter as well as a wall does. So whoever stands near the walk area wears copies of his materials that let the camera see through: which one instead of which.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInterface>> GivesWay;

private:
	struct FPart { const FHataAnimClip* Clip = nullptr; const UAnimSequence* Sequence = nullptr; };
	enum EAct { Aims, Fires, LoadsPowder, LoadsBall, Primes, Rests, Acts };       // a gunner; whoever is none always aims, so to speak

	FPart Find(const TCHAR* Name);
	FPart Take(UAnimSequence* Sequence, TSharedPtr<FHataAnimClip>& Clip);
	bool MayBeSeen(const TArray<FString>& Pretended) const;
	void Come(float DeltaSeconds);
	bool Taken() const;                         // somebody stands or lies where he would go
	void Turn(EAct Next, float From = 0.0f, float Blend = 10.0f);
	void FindArena();
	void Listen();
	void HearVolley(const FVector& Muzzle);
	void HearFight();
	bool IsMine(const FVector& Muzzle) const;
	void Pose(float Ticks);
	void TakeUp();
	UStaticMeshComponent* Attach(UStaticMesh* Mesh, FName Bone, FName Name);

	UPROPERTY(Transient)
	TArray<TObjectPtr<const UAnimSequence>> Kept;          // what Parts points to; without this the engine throws it away after a minute
	TSharedPtr<FHataAnimClip> LoopClip, ThereClip, StepsClip;
	TSharedPtr<FHataAnimKit> Kit;
	TWeakObjectPtr<AHataArena> Arena;
	FPart Parts[Acts];
	EAct Act = Aims;
	float Age = 0.0f, NextBlend = 0.0f, Unposed = 0.0f, StartleAge = 1000.0f, Startle = 0.0f, Search = 0.0f;        // in ticks of a sixtieth of a second
	int32 Lane = INDEX_NONE;                    // the dangerous ground that is lit before his gun, and the tick on which it fires
	int64 LaneFires = 0;
	float Pace = 1.0f;                          // of what he does, for his steps
	float Unseen = 0.0f;                        // seconds since his two places were in the picture for the last time
	bool bCame = false, bSteps = false;
	bool bPosed = false, bSwitch = false;
};
