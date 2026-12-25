#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "HataFxCamera.generated.h"

// One blow as the camera feels it.
struct FHataKick
{
	FVector Push = FVector::ZeroVector;     // centimetres in world space; the camera swings back and forth along it
	float Turn = 0.0f;                      // degrees of pitch and roll
	float Zoom = 0.0f;                      // degrees added to the field of view, negative pulls in
	float Seconds = 0.2f;
};

// Adds short shakes and field-of-view kicks on top of whatever camera the game uses. It never changes the control rotation.
UCLASS()
class UHataFxCamera : public UCameraModifier
{
	GENERATED_BODY()

public:
	void Kick(const FHataKick& Kick);
	void Hurt(float Strength);              // 0 to 1: the edges of the picture turn dark red for a moment
	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;
	// The sum of all kicks at this moment, before the player's setting is applied.
	FHataKick Now() const;

private:
	struct FActive { FHataKick Kick; float Age = 0.0f, Sign = 1.0f; };
	TArray<FActive> Active;
	float Pain = 0.0f;
	bool bOdd = false, bMoved = false;
};
