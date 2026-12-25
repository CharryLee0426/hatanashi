#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hata/Combat.h"
#include "HataFlowNight.generated.h"

class ACameraActor;
class AHataFighter;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

// The night of the raid, seen inside the house: his sister beside the lamp, the glow in the window, the door, the men who come in.
// It borrows the map of the house in the village, makes it night there and puts back what the raid tears out later.
UCLASS()
class AHataNight : public AActor
{
	GENERATED_BODY()

public:
	static const TCHAR* const Map;
	static bool Possible();                          // the map is there

	AHataNight();
	void Begin();                                    // before the first picture
	void Follow(const std::string& Line);            // cuts to what this line is about
	virtual void Tick(float DeltaSeconds) override;
	bool DoorOpen() const { return Time >= DoorAt; }

private:
	struct FShot { const char* Line; FVector Eye, Look; float FieldOfView; };
	void Darken();
	void Cut(const FShot& Shot);
	USkeletalMeshComponent* Sit(const TCHAR* Body);
	void Put(USkeletalMeshComponent* Who, double X, double Y, double Yaw) const;
	UStaticMeshComponent* Mesh(const TCHAR* Name, const FTransform& Where, USceneComponent* On = nullptr);
	UPointLightComponent* Light(const FVector& Where, float Reach, float Kelvin, bool bShadows = true);

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Girl;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Brother;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AHataFighter>> Men;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Flames;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Door;                // turns on its lower edge
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Window;         // the fire as it comes in through the window, and through the door
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Doorway;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	hata::Fighter Standing;
	double Floor = 0.0;
	float Time = 0.0f, GlowAt = 1.0e6f, DoorAt = 1.0e6f;
};
