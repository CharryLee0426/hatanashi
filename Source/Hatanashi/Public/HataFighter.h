#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Hata/Combat.h"
#include "HataFighter.generated.h"

class UHataFighterVisual;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;
struct FHataBody;
struct FHataCarried;

// A capsule that follows one core fighter. Owner: feat/game. The player's pawn is AHataCharacter, which derives from this.
// AHataArena decides where it is; the engine's own character movement is switched off.
UCLASS()
class HATANASHI_API AHataFighter : public ACharacter
{
	GENERATED_BODY()

public:
	AHataFighter();
	virtual void BeginPlay() override;

	hata::FighterId CoreId = hata::kNoFighter;
	FString DefId;
	FText DisplayName;
	bool bNoFoe = false;                                         // it is over between the two: nobody keeps his sword up before this one any more

	UPROPERTY(VisibleAnywhere, Category = "Hatanashi")
	TObjectPtr<UHataFighterVisual> Visual;

	static constexpr double HalfHeight = 90.0;                   // centimetres
	// Gives the capsule its size and the visual its body. Until a visual has a mesh of its own, a plain figure stands in.
	void Appear(const FString& InDefId, const FText& InName, float RadiusMetres, hata::Rank Rank);
	void Place(const FVector& Feet, double Yaw, const FVector& Velocity);
	void Show(const hata::Fighter& Fighter, const FString& MechanicState, float Alpha);
	void BreakMask();                                            // Gonzo's comes off in two halves and shows his face; nothing for anybody else
	void Speak(bool bNow);                                       // his mouth moves while his line is being written
	FString GiveAway(const std::string& Line, AHataFighter& To); // what he hands over with this line: its mesh, empty when there is nothing or it has been given already
	bool Sheathe(bool bOn);                                      // his swords are in their sheaths, not in his hands. False for somebody whose body has none
	void PutDown(bool bOn = true, bool bAcross = false);         // his hands are empty: what he held in them is not seen, nor what he carries, or it lies across his knees
	void BareHead();                                             // he has taken off his hat, before somebody who is dying
	void StandInTheWay(bool bOn = true);                         // for people outside a fight: others walk around them
	FVector Feet() const { return GetActorLocation() - FVector(0.0, 0.0, HalfHeight); }

private:
	void TakeAlong(const FHataBody& Row);                        // what he carries, and his swords once more where their sheaths are
	UStaticMeshComponent* AddCarried(UStaticMesh* Mesh, USceneComponent* On, FName Bone, const FTransform& At);
	void Carry(const FHataCarried& One);
	UStaticMeshComponent* AddStandIn(const FVector& Where, const FVector& Scale, UStaticMesh* Mesh);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> StandIn;            // body, face and weapon
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Sheathed;           // not seen as long as he has them in his hands
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Carried;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Across;                     // his weapon once more, over his knees
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StandInColour;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;
};
