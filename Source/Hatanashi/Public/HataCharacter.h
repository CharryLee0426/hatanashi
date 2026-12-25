#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "HataFighter.h"
#include "HataCharacter.generated.h"

class AHataArena;
class UCameraComponent;
class UHataSession;
class UInputAction;
class UInputMappingContext;
class UMaterialParameterCollection;
struct FInputActionInstance;
struct FInputActionValue;

// What a key or button does. The names are also the keys of KeyLabel.
UENUM()
enum class EHataAct : uint8 { Move, Look, Light, Thrust, Heavy, Dodge, Guard, Brace, LockOn, Interact, Plant, OrderVolley, OrderCharge, OrderShield, Pause };

// A boom that comes in at once when something solid is behind the camera, and goes out again slowly. The engine's own jumps both ways.
UCLASS()
class HATANASHI_API UHataCameraBoom : public USpringArmComponent
{
	GENERATED_BODY()

protected:
	virtual FVector BlendLocations(const FVector& Desired, const FVector& Met, bool bMet, float DeltaTime) override;

private:
	// How much of the arm is free. A post or a beam does not count: the camera stays behind it instead of jumping into his back.
	double OpenShare(const FVector& Origin, const FVector& Desired) const;

	double Share = 1.0, ClearFor = 1.0;                          // of the arm that is out; seconds since something last held it
};

// The player's pawn: input, aim and camera. AHataArena moves it. The camera numbers are in Config/DefaultGame.ini.
UCLASS(Config = Game)
class HATANASHI_API AHataCharacter : public AHataFighter
{
	GENERATED_BODY()

public:
	AHataCharacter();
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaSeconds) override;

	FSimpleMulticastDelegate OnInteract, OnPause;
	// He has pressed the key of an order; the second is what stands in the way of it, seen on the step on which it is handed to the rules. Not for whoever has no baton.
	TMulticastDelegate<void(hata::OrderKind, hata::OrderBar)> OnOrder;

	void EnterArena(AHataArena& InArena, const UHataSession& Session);
	void SetPeaceful(bool bOn) { bPeaceful = bOn; }              // in the hub nobody swings a weapon
	void Feed(hata::CombatWorld& World, hata::FighterId Id);     // hands the input since the last step to the core
	void TurnToTarget(hata::Fighter& Me) const;                  // after a step: locked on, he walks with his eyes on the target
	AHataFighter* LockTarget() const { return Locked.Get(); }
	void LockOn(AHataFighter* Target) { Locked = Target; }
	bool bGetsUp = false;                                        // set by UHataFlow while he gets up from his knees
	bool InteractHeld() const { return bInteractHeld; }          // for doors at which he has to knock for a while
	bool IsOnScreen(const AHataFighter& Fighter) const;
	FVector2D MoveInput() const { return Stick; }
	double StickYaw() const { return GetControlRotation().Yaw + LockShift; }     // where the stick pushes when it is pushed forward: locked on, at the target
	static FString KeyLabel(EHataAct Act, bool bGamepad);        // Simplified Chinese where the key has no name of its own

private:
	friend class UHataViewCheck;                                 // it writes down what he does, and does it once more
	friend class UHataFlowCheck;                                 // puts the camera beside him before it passes the lock on

	void CreateInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionInstance& Instance);
	void ToggleLock();
	void AimCamera(float DeltaSeconds);
	void Sidles(double Wanted, double Part, FRotator& View);     // changes LockShift and turns the view against it: StickYaw stays what it was
	void TellMaterials(float DeltaSeconds);                      // whom nothing between him and the camera may hide
	AHataFighter* BestTarget(bool bAnywhere) const;
	AHataFighter* Beside(double Side) const;                     // who stands next to the one he is locked on to: 1 to the right of him, -1 to the left
	AHataFighter* AfterTheLast() const;                          // whom he looks at when the one he was locked on to is no longer there to be fought
	hata::Vec2 PushDirection() const;                            // the stick as a direction on the ground
	hata::Vec2 AttackDirection(const hata::CombatWorld& World, const hata::Fighter& Me) const;
	hata::Vec2 OrderDirection(const hata::CombatWorld& World, const hata::Fighter& Me) const;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	// Centimetres and degrees.
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraDistance = 460.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraDistanceLocked = 560.0f;                         // when the target is far away, so that both fit
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraHeight = 72.0f;                                  // above the middle of the body
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraShoulder = 55.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraFieldOfView = 76.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float CameraPitch = -12.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockTurnSpeed = 5.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockSideAngle = 24.0f;                                 // how far to the side of the target the camera looks close up
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockRange = 14.0f;                                     // metres
	// Close up, and once more over somebody who is broken: nothing of it from LockNearFrom on, all of it at LockNearAt. It does not look further down than that
	// makes it: with 9 degrees more he was seen no better, and everybody else was gone from the picture just while he bent over one of them.
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockNearFrom = 3.0f;                                   // metres
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockNearAt = 1.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockNearSide = 15.0f;                                  // so much further to the side
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockNearHeight = 30.0f;                                // so much higher
	UPROPERTY(Config, EditAnywhere, Category = "Camera")
	float LockNearArm = 40.0f;                                   // and so much longer
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	float MouseDegreesPerUnit = 2.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	float StickDegreesPerSecond = 170.0f;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> InputMapping;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> Actions;                    // by EHataAct
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> StickLookAction;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> ViewSpots;          // null as long as the project has none

	TWeakObjectPtr<AHataArena> Arena;
	TWeakObjectPtr<AHataFighter> Locked;
	TWeakObjectPtr<const AActor> SpotOn;                         // the second of the places that TellMaterials names is on its way to him
	FVector SpotAt = FVector::ZeroVector, SpotSlips = FVector::ZeroVector;      // where he was, and how far the place still is from him
	hata::KitDef Kit;
	FVector2D Stick = FVector2D::ZeroVector;
	FVector2D LensTurn = FVector2D::ZeroVector;                  // degrees by which the lens turns away from the boom
	double LockShift = 0.0;                                      // degrees by which the camera now looks to the side of the target; what is left of it when there is none any more
	double LockClose = 0.0, LockOver = 0.0;                      // how much of LockNear... there is now: because he is near, and because he is broken as well
	FVector2D LockOffset = FVector2D::ZeroVector;                // how far the player looks past the target
	TArray<hata::CommandKind, TInlineAllocator<4>> Presses;
	TArray<std::string, TInlineAllocator<4>> PressedMoves;       // the move of each press; empty for a dodge
	bool bGuardHeld = false, bBraceHeld = false, bRaised = false, bPeaceful = false, bInteractHeld = false;
	TArray<hata::OrderKind, TInlineAllocator<2>> OrdersPressed;  // since the last step of the arena
	bool bPlantHeld = false, bPlantPressed = false;              // the banner. Pressed: since the last step of the arena, also when he has let go of it again
	hata::Tick RaiseFrom = 0;                                    // a stance comes back by itself after the action that interrupted it
	double Squeezed = 0.0;                                       // how much a wall behind the camera shortens the arm, 0 to 1
	double FlickReady = 0.0, LookFrom = 0.5, TurnedAt = -1.0;    // TurnedAt: when he turned the view himself while he was locked on to nobody
	int32 LookFrames = 0;
};
