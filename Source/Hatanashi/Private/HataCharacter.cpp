#include "HataCharacter.h"
#include "HataArena.h"
#include "HataFighterVisual.h"
#include "HataScreens.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "HataViewCheck.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/PackageName.h"
#if __has_include("HataUiSettings.h")      // comes with feat/ui
#include "HataUiSettings.h"
#define HATA_LOOK(Turn) FHataUiSettings::Get().Look(Turn)
#else
#define HATA_LOOK(Turn) (Turn)
#endif

namespace
{
	constexpr float AimReach = 4.5f;                  // metres in which an attack turns to an enemy by itself
	constexpr float AimCos = 0.17f;                   // 80 degrees to either side of where the player points
	constexpr float PointedCos = 0.64f;               // 50 degrees, when the stick points somewhere
	constexpr double PitchLowest = -65.0, PitchHighest = 16.0, FallenPitch = -30.0;
	constexpr double BoomWaits = 0.12, BoomSpeed = 11.0;       // seconds it stays in, and per second on its way out: about 0.25 s
	constexpr double BoomPost = 82.0, BoomBeside = 56.0, BoomRoof = 35.0;       // centimetres: what is thinner and has free air this far to both sides is no wall
	// Whom he can lock on to, and whom a blow turns to by itself. Somebody who hides has to be found with the eyes, and whoever has come over to his
	// side is no foe any more.
	bool CanBeSought(const hata::Fighter& F) { return F.team == hata::Team::Enemy && hata::InFight(F) && !F.unseen; }
	constexpr double FreeTurn = 30.0;                         // degrees per second at most by which the view turns without his hand, once he is locked on to nobody
	constexpr double LeastAside = 28.0;                       // degrees that remain between the camera and the line to the man he is locked on to, breast to breast
	const TCHAR* const ViewSpotsPath = TEXT("/Game/Hata/Materials/MPC_HataView");

	struct FKeys { EHataAct Act; FKey Keyboard, Other, Gamepad; const TCHAR* KeyboardLabel; const TCHAR* GamepadLabel; };
	const TArray<FKeys>& KeyTable()
	{
		static const TArray<FKeys> List = {
			{EHataAct::Light, EKeys::LeftMouseButton, EKeys::J, EKeys::Gamepad_FaceButton_Left, TEXT("左键"), TEXT("X")},
			{EHataAct::Thrust, EKeys::Q, EKeys::ThumbMouseButton, EKeys::Gamepad_RightShoulder, TEXT("Q"), TEXT("RB")},
			{EHataAct::Heavy, EKeys::RightMouseButton, EKeys::K, EKeys::Gamepad_FaceButton_Top, TEXT("右键"), TEXT("Y")},
			{EHataAct::Dodge, EKeys::SpaceBar, EKeys::Invalid, EKeys::Gamepad_FaceButton_Bottom, TEXT("空格"), TEXT("A")},
			{EHataAct::Guard, EKeys::LeftShift, EKeys::L, EKeys::Gamepad_LeftShoulder, TEXT("左 Shift"), TEXT("LB")},
			{EHataAct::Brace, EKeys::F, EKeys::ThumbMouseButton2, EKeys::Gamepad_LeftTrigger, TEXT("F"), TEXT("LT")},
			{EHataAct::LockOn, EKeys::Tab, EKeys::MiddleMouseButton, EKeys::Gamepad_RightThumbstick, TEXT("Tab"), TEXT("右摇杆")},
			{EHataAct::Interact, EKeys::E, EKeys::Invalid, EKeys::Gamepad_FaceButton_Right, TEXT("E"), TEXT("B")},
			{EHataAct::Plant, EKeys::R, EKeys::Invalid, EKeys::Gamepad_RightTrigger, TEXT("R"), TEXT("RT")},
			{EHataAct::OrderVolley, EKeys::One, EKeys::NumPadOne, EKeys::Gamepad_DPad_Left, TEXT("1"), TEXT("十字键左")},
			{EHataAct::OrderCharge, EKeys::Two, EKeys::NumPadTwo, EKeys::Gamepad_DPad_Up, TEXT("2"), TEXT("十字键上")},
			{EHataAct::OrderShield, EKeys::Three, EKeys::NumPadThree, EKeys::Gamepad_DPad_Right, TEXT("3"), TEXT("十字键右")},
			{EHataAct::Pause, EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right, TEXT("Esc"), TEXT("菜单键")},
		};
		return List;
	}
}

double UHataCameraBoom::OpenShare(const FVector& Origin, const FVector& Desired) const
{
	const double Full = FVector::Dist(Origin, Desired);
	if (Full < 1.0)
	{
		return 1.0;
	}
	const FVector Way = (Desired - Origin) / Full, Aside = FVector::CrossProduct(FVector::UpVector, Way).GetSafeNormal(), Over = FVector::CrossProduct(Way, Aside);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(HataBoom), false, GetOwner());
	const auto Sweep = [&](FHitResult& Hit, double From, double To, const FVector& Beside, double Radius)
	{
		return GetWorld()->SweepSingleByChannel(Hit, Origin + Way * From + Beside, Origin + Way * To + Beside, FQuat::Identity, ProbeChannel, FCollisionShape::MakeSphere(Radius), Query);
	};
	double From = 0.0;
	for (int32 Posts = 0; Posts < 4; ++Posts)
	{
		FHitResult Front, Back, Other;
		if (!Sweep(Front, From, Full, FVector::ZeroVector, ProbeSize))
		{
			return 1.0;
		}
		const double At = From + Front.Distance, Behind = FMath::Min(At + 2.0 * ProbeSize + BoomPost, Full);
		const auto Clear = [&](const FVector& Side) { return !Sweep(Other, FMath::Max(At - 20.0, 0.0), Behind, Side, 8.0) && !Sweep(Other, FMath::Max(At - 20.0, 0.0), Behind, -Side, 8.0); };
		// A board roof has free air above and below too, but it goes on along the way of the look and would hide him. A beam ends there.
		const FVector Across = Origin + Way * At, Level = FVector(Way.X, Way.Y, 0.0).GetSafeNormal(), Rise(0.0, 0.0, BoomRoof);
		const auto Ends = [&](double Along)
		{
			const FVector Spot = Across + Level * Along;
			return !GetWorld()->SweepSingleByChannel(Other, Spot + Rise, Spot - Rise, FQuat::Identity, ProbeChannel, FCollisionShape::MakeSphere(8.0f), Query);
		};
		const bool bNarrow = Clear(Aside * BoomBeside) || (Clear(Over * BoomBeside) && Ends(-BoomBeside) && Ends(BoomBeside + ProbeSize));
		// Its far side, felt from behind. If the probe already sticks in something there, it is thick, or the camera would sit in it.
		if (!bNarrow || !Sweep(Back, Behind, At, FVector::ZeroVector, ProbeSize) || Back.bStartPenetrating)
		{
			return At / Full;
		}
		From = Behind - Back.Distance + 1.0;
	}
	return From / Full;
}

FVector UHataCameraBoom::BlendLocations(const FVector& Desired, const FVector& Met, bool bMet, float DeltaTime)
{
	const FVector Origin = PreviousArmOrigin;
	const double Open = bMet ? FMath::Clamp(OpenShare(Origin, Desired), 0.0, 1.0) : 1.0;
	ClearFor = Open < Share + 0.02 && Open < 1.0 ? 0.0 : ClearFor + DeltaTime;
	if (Open <= Share)
	{
		Share = Open;
	}
	else if (ClearFor > BoomWaits)                             // passing a row of posts it stays in, rather than jump in and out
	{
		Share = FMath::Min(Open, FMath::FInterpTo(Share, Open, static_cast<double>(DeltaTime), BoomSpeed));
	}
	return FMath::Lerp(Origin, Desired, Share);
}

AHataCharacter::AHataCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;

	CameraBoom = CreateDefaultSubobject<UHataCameraBoom>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = 14.0f;
	CameraBoom->ProbeChannel = ECC_Camera;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.0f;
	CameraBoom->CameraLagMaxDistance = 90.0f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
}

void AHataCharacter::EnterArena(AHataArena& InArena, const UHataSession& Session)
{
	Arena = &InArena;
	if (!ViewSpots && FPackageName::DoesPackageExist(ViewSpotsPath))           // asked first: a failed load would write to the log
	{
		ViewSpots = LoadObject<UMaterialParameterCollection>(nullptr, *(FString(ViewSpotsPath) + TEXT(".MPC_HataView")));
	}
	if (const hata::KitDef* Found = hata::KitFor(Session.Kits(), Session.Profile().rank))
	{
		Kit = *Found;
	}
	Locked = nullptr;
	LockShift = 0.0;
	LookFrom = GetWorld()->GetRealTimeSeconds() + 0.5;
	LookFrames = 0;
	Presses.Reset();
	PressedMoves.Reset();
	OrdersPressed.Reset();
	bPlantPressed = false;
	RaiseFrom = 0;
	AddTickPrerequisiteActor(&InArena);              // the camera follows where the arena has just put the body
	CameraBoom->TargetArmLength = CameraDistance;
	Camera->SetFieldOfView(CameraFieldOfView);
	if (AController* Owning = GetController())
	{
		Owning->SetControlRotation(FRotator(CameraPitch, GetActorRotation().Yaw, 0.0));
	}
}

// ---- Input ------------------------------------------------------------------------------------------------------------------

FString AHataCharacter::KeyLabel(EHataAct Act, bool bGamepad)
{
	if (Act == EHataAct::Move) { return bGamepad ? TEXT("左摇杆") : TEXT("WASD"); }
	if (Act == EHataAct::Look) { return bGamepad ? TEXT("右摇杆") : TEXT("鼠标"); }
	const FKeys* Found = KeyTable().FindByPredicate([Act](const FKeys& Keys) { return Keys.Act == Act; });
	return Found ? (bGamepad ? Found->GamepadLabel : Found->KeyboardLabel) : TEXT("");
}

void AHataCharacter::CreateInput()
{
	InputMapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));
	const auto Create = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	Actions.SetNum(static_cast<int32>(EHataAct::Pause) + 1);
	UInputAction* MoveAction = Actions[static_cast<int32>(EHataAct::Move)] = Create(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	UInputAction* LookAction = Actions[static_cast<int32>(EHataAct::Look)] = Create(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	StickLookAction = Create(TEXT("IA_StickLook"), EInputActionValueType::Axis2D);

	// A key drives the X axis. Forward and back must be swizzled onto Y, and left and back negated.
	const auto MapMoveKey = [&](FKey Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& Mapping = InputMapping->MapKey(MoveAction, Key);
		if (bForwardAxis)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputMapping));
		}
		if (bNegative)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(InputMapping));
		}
	};
	for (const FKey& Key : {EKeys::W, EKeys::Up}) { MapMoveKey(Key, true, false); }
	for (const FKey& Key : {EKeys::S, EKeys::Down}) { MapMoveKey(Key, true, true); }
	for (const FKey& Key : {EKeys::A, EKeys::Left}) { MapMoveKey(Key, false, true); }
	for (const FKey& Key : {EKeys::D, EKeys::Right}) { MapMoveKey(Key, false, false); }
	const auto DeadZone = [this]
	{
		UInputModifierDeadZone* Zone = NewObject<UInputModifierDeadZone>(InputMapping);
		Zone->LowerThreshold = 0.18f;
		Zone->UpperThreshold = 0.95f;
		return Zone;
	};
	InputMapping->MapKey(MoveAction, EKeys::Gamepad_Left2D).Modifiers.Add(DeadZone());
	InputMapping->MapKey(LookAction, EKeys::Mouse2D);
	InputMapping->MapKey(StickLookAction, EKeys::Gamepad_Right2D).Modifiers.Add(DeadZone());

	for (const FKeys& Keys : KeyTable())
	{
		UInputAction* Action = Create(*(TEXT("IA_") + UEnum::GetDisplayValueAsText(Keys.Act).ToString()), EInputActionValueType::Boolean);
		Actions[static_cast<int32>(Keys.Act)] = Action;
		for (const FKey& Key : {Keys.Keyboard, Keys.Other, Keys.Gamepad})
		{
			if (Key.IsValid())
			{
				InputMapping->MapKey(Action, Key);
			}
		}
	}
}

void AHataCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!InputMapping)
	{
		CreateInput();
	}
	if (const APlayerController* Owning = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Owning->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(InputMapping, 0);
		}
	}
	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	const auto ActionOf = [this](EHataAct Act) { return Actions[static_cast<int32>(Act)].Get(); };
	Input->BindAction(ActionOf(EHataAct::Move), ETriggerEvent::Triggered, this, &AHataCharacter::Move);
	Input->BindAction(ActionOf(EHataAct::Move), ETriggerEvent::Completed, this, &AHataCharacter::Move);
	Input->BindAction(ActionOf(EHataAct::Look), ETriggerEvent::Triggered, this, &AHataCharacter::Look);
	Input->BindAction(StickLookAction, ETriggerEvent::Triggered, this, &AHataCharacter::Look);

	// Presses wait here until the next step of the arena, so none is lost on frames without a step.
	const auto Press = [this, Input, ActionOf](EHataAct Act, hata::CommandKind Kind, std::string hata::KitDef::*MoveId)
	{
		Input->BindActionValueLambda(ActionOf(Act), ETriggerEvent::Started, [this, Kind, MoveId](const FInputActionValue&)
		{
			Presses.Add(Kind);
			PressedMoves.Add(MoveId ? Kit.*MoveId : std::string());
		});
	};
	Press(EHataAct::Light, hata::CommandKind::Attack, &hata::KitDef::light);
	Press(EHataAct::Thrust, hata::CommandKind::Attack, &hata::KitDef::thrust);
	Press(EHataAct::Heavy, hata::CommandKind::Attack, &hata::KitDef::heavy);
	Press(EHataAct::Dodge, hata::CommandKind::Dodge, nullptr);
	const auto Stance = [this, Input, ActionOf](EHataAct Act, bool AHataCharacter::*Held, hata::CommandKind Kind)
	{
		Input->BindActionValueLambda(ActionOf(Act), ETriggerEvent::Started, [this, Held, Kind](const FInputActionValue&)
		{
			this->*Held = true;
			Presses.Add(Kind);
			PressedMoves.Add(std::string());
		});
		for (const ETriggerEvent End : {ETriggerEvent::Completed, ETriggerEvent::Canceled})
		{
			Input->BindActionValueLambda(ActionOf(Act), End, [this, Held](const FInputActionValue&) { this->*Held = false; });
		}
	};
	Stance(EHataAct::Guard, &AHataCharacter::bGuardHeld, hata::CommandKind::Guard);
	Stance(EHataAct::Brace, &AHataCharacter::bBraceHeld, hata::CommandKind::Brace);
	// The rules look at whether it is down on each step: a tap plants the banner or takes it back, a long press from afar gives it up.
	Input->BindActionValueLambda(ActionOf(EHataAct::Plant), ETriggerEvent::Started, [this](const FInputActionValue&) { bPlantHeld = bPlantPressed = true; });
	for (const ETriggerEvent End : {ETriggerEvent::Completed, ETriggerEvent::Canceled})
	{
		Input->BindActionValueLambda(ActionOf(EHataAct::Plant), End, [this](const FInputActionValue&) { bPlantHeld = false; });
	}
	// An order is given once for every press, however long the key is held.
	for (const auto& [Act, Kind] : {std::pair{EHataAct::OrderVolley, hata::OrderKind::Volley}, std::pair{EHataAct::OrderCharge, hata::OrderKind::Charge}, std::pair{EHataAct::OrderShield, hata::OrderKind::Shield}})
	{
		Input->BindActionValueLambda(ActionOf(Act), ETriggerEvent::Started, [this, Given = Kind](const FInputActionValue&) { OrdersPressed.Add(Given); });
	}
	Input->BindAction(ActionOf(EHataAct::LockOn), ETriggerEvent::Started, this, &AHataCharacter::ToggleLock);
	Input->BindActionValueLambda(ActionOf(EHataAct::Interact), ETriggerEvent::Started, [this](const FInputActionValue&) { bInteractHeld = true; OnInteract.Broadcast(); });
	Input->BindActionValueLambda(ActionOf(EHataAct::Interact), ETriggerEvent::Completed, [this](const FInputActionValue&) { bInteractHeld = false; });
	Input->BindActionValueLambda(ActionOf(EHataAct::Interact), ETriggerEvent::Canceled, [this](const FInputActionValue&) { bInteractHeld = false; });
	Input->BindActionValueLambda(ActionOf(EHataAct::Pause), ETriggerEvent::Started, [this](const FInputActionValue&) { OnPause.Broadcast(); });
}

void AHataCharacter::Move(const FInputActionValue& Value)
{
	Stick = Value.Get<FVector2D>().GetClampedToMaxSize(1.0);
}

void AHataCharacter::Look(const FInputActionInstance& Instance)
{
	const bool bStick = Instance.GetSourceAction() == StickLookAction;
	// Each time the window grabs the mouse, the engine reports the jump of the cursor as one huge movement.
	if (!bStick && (GetWorld()->GetRealTimeSeconds() < LookFrom || LookFrames < 8))
	{
		return;
	}
	FVector2D Turn = Instance.GetValue().Get<FVector2D>();
	// DefaultInput.ini turns the legacy input scales off, so positive pitch looks up. The engine reports a stick pushed up as negative.
	Turn *= bStick ? StickDegreesPerSecond * GetWorld()->GetDeltaSeconds() : MouseDegreesPerUnit;
	Turn.Y *= bStick ? -0.7 : 1.0;
	Turn = HATA_LOOK(Turn);
	if (!Locked.IsValid())
	{
		AddControllerYawInput(static_cast<float>(Turn.X));
		AddControllerPitchInput(static_cast<float>(Turn.Y));
		// What is left of the side angle goes as far as he turns the view himself: turned towards where he walks, his way stays what it is.
		LockShift = FMath::FInterpConstantTo(LockShift, 0.0, FMath::Abs(Turn.X), 1.0);
		TurnedAt = GetWorld()->GetTimeSeconds();
		return;
	}
	// Locked on, a small movement looks past the target and a sharp one passes the lock to the next enemy on that side.
	LockOffset += Turn;
	LockOffset.X = FMath::Clamp(LockOffset.X, -28.0, 28.0);
	LockOffset.Y = FMath::Clamp(LockOffset.Y, -18.0, 18.0);
	if (FMath::Abs(LockOffset.X) > 20.0 && GetWorld()->GetTimeSeconds() > FlickReady && Arena.IsValid())
	{
		if (AHataFighter* Next = Beside(FMath::Sign(LockOffset.X)))
		{
			Locked = Next;
			LockOffset = FVector2D::ZeroVector;
		}
		FlickReady = GetWorld()->GetTimeSeconds() + 0.35;
	}
}

// Left and right of the man he is locked on to, and not of where the camera looks: close up that is far to one side of him, and whoever stood a little to his
// left would count as somebody on the right.
AHataFighter* AHataCharacter::Beside(double Side) const
{
	AHataFighter* Next = nullptr;
	double Nearest = 75.0;
	const auto Bearing = [this](const AHataFighter& Who) { return (Who.GetActorLocation() - GetActorLocation()).Rotation().Yaw; };
	for (const auto& [Id, Body] : Arena->AllBodies())
	{
		const hata::Fighter* F = Arena->World()->Find(Id);
		if (!Body.IsValid() || Body == Locked || !F || !CanBeSought(*F))
		{
			continue;
		}
		const double Angle = FMath::FindDeltaAngleDegrees(Bearing(*Locked), Bearing(*Body)) * Side;
		if (Angle > 3.0 && Angle < Nearest)
		{
			Nearest = Angle;
			Next = Body.Get();
		}
	}
	return Next;
}

// ---- Fighting ---------------------------------------------------------------------------------------------------------------

hata::Vec2 AHataCharacter::PushDirection() const
{
	const FRotationMatrix Heading(FRotator(0.0, StickYaw(), 0.0));
	const FVector World = Heading.GetUnitAxis(EAxis::X) * Stick.Y + Heading.GetUnitAxis(EAxis::Y) * Stick.X;
	return HataUnits::ToCore(World * HataUnits::CmPerMetre);
}

// Locked on: at the target. Otherwise at whoever stands closest to where the player points, if anybody is near enough.
hata::Vec2 AHataCharacter::AttackDirection(const hata::CombatWorld& World, const hata::Fighter& Me) const
{
	const hata::Fighter* Target = Locked.IsValid() ? World.Find(Locked->CoreId) : nullptr;
	if (Target && Target->team != Me.team && hata::InFight(*Target))
	{
		return Target->position - Me.position;
	}
	// A pushed stick is an order: whoever stands in that direction, or nobody. Without one the nearest enemy counts most.
	const hata::Vec2 Push = PushDirection();
	const bool bPointed = hata::Length(Push) > 0.3f;
	const hata::Vec2 Wanted = bPointed ? hata::Normalized(Push) : Me.facing;
	float Best = 0.0f;
	hata::Vec2 Direction = Wanted;
	for (const hata::Fighter& Other : World.Fighters())
	{
		const hata::Vec2 Offset = Other.position - Me.position;
		const float Distance = hata::Length(Offset);
		if (!CanBeSought(Other) || Distance > AimReach || Distance < 0.01f)
		{
			continue;
		}
		const float Cos = hata::Dot(Offset, Wanted) / Distance;
		const float Score = bPointed ? (Cos < PointedCos ? 0.0f : (Cos - PointedCos + 0.05f) / (2.0f + Distance))
			: (Cos < AimCos && Distance > 1.4f ? 0.0f : (Cos + 1.2f) / (0.6f + Distance));
		if (Score > Best)
		{
			Best = Score;
			Direction = Offset;
		}
	}
	return Direction;
}

// Locked on: at the target. Otherwise where the player looks, and not where he runs: those whom he sees are the ones he means, and he may be on his way back from them.
hata::Vec2 AHataCharacter::OrderDirection(const hata::CombatWorld& World, const hata::Fighter& Me) const
{
	const hata::Fighter* Target = Locked.IsValid() ? World.Find(Locked->CoreId) : nullptr;
	return Target && Target->team != Me.team && hata::InFight(*Target) ? Target->position - Me.position : HataUnits::ToFacing(FRotator(0.0, StickYaw(), 0.0));
}

void AHataCharacter::Feed(hata::CombatWorld& World, hata::FighterId Id)
{
	const hata::Fighter* Me = World.Find(Id);
	if (!Me)
	{
		return;
	}
	hata::Vec2 Push = PushDirection(), Aim = AttackDirection(World, *Me);
	if (UHataViewCheck* Check = UHataViewCheck::Of(*this)) { Check->Pass(*this, World, Push, Aim); }       // a fight that is kept, or played once more
	World.Submit(Id, {hata::CommandKind::Move, Push, {}});      // on every step, also to stand still: the core remembers the last one for a while
	// With the boon 旗下枪列 his spear meets every blow and not only charges, so it has to turn to them as well.
	const hata::BoonEffects* Boons = Arena.IsValid() ? Arena->Boons() : nullptr;
	const bool bHedges = Boons && Boons->Hedges();
	for (int32 i = 0; i < Presses.Num(); ++i)
	{
		const hata::CommandKind Kind = Presses[i];
		if (bPeaceful && Kind != hata::CommandKind::Dodge)
		{
			continue;
		}
		const bool bStance = Kind == hata::CommandKind::Guard || Kind == hata::CommandKind::Brace;
		World.Submit(Id, {Kind, Kind == hata::CommandKind::Dodge ? Push : bStance ? hata::DefenceAim(World, Id, Aim, Kind == hata::CommandKind::Brace && !bHedges) : Aim, PressedMoves[i]});
		RaiseFrom = World.Now() + hata::CombatWorld::kInputBufferTicks + 1;
		bRaised |= Kind == hata::CommandKind::Guard || Kind == hata::CommandKind::Brace;
	}
	Presses.Reset();
	PressedMoves.Reset();
	const bool bPlant = bPlantHeld || bPlantPressed;
	bPlantPressed = false;
	const TArray<hata::OrderKind, TInlineAllocator<2>> Given = MoveTemp(OrdersPressed);
	OrdersPressed.Reset();
	if (bPeaceful)
	{
		return;
	}
	for (const hata::OrderKind Kind : Given)
	{
		if (!Me->def.canOrder) { continue; }
		const hata::OrderBar Bar = World.WhyNot(Id, Kind);
		hata::Command Order;
		Order.kind = hata::CommandKind::Order;
		Order.direction = OrderDirection(World, *Me);
		Order.order = Kind;
		World.Submit(Id, Order);                                  // like the banner it takes no other command's place
		OnOrder.Broadcast(Kind, Bar);
	}
	if (bPlant && Me->def.canPlant)
	{
		World.Submit(Id, {hata::CommandKind::Plant, {}, {}});       // it takes no other command's place
	}
	if (bGuardHeld || bBraceHeld)
	{
		const hata::CommandKind Kind = bBraceHeld ? hata::CommandKind::Brace : hata::CommandKind::Guard;
		const hata::Phase Stance = bBraceHeld ? hata::Phase::Brace : hata::Phase::Guard;
		// Held, the stance follows the aim, and it comes back after a stagger or an attack made from it.
		if (Me->phase == Stance || (Me->phase == hata::Phase::Idle && World.Now() >= RaiseFrom))
		{
			// It turns to the blow that comes first, also from behind the one he is locked on to.
			World.Submit(Id, {Kind, hata::DefenceAim(World, Id, Aim, bBraceHeld && !bHedges), {}});
			bRaised = true;
		}
	}
	else if (bRaised)
	{
		World.Submit(Id, {hata::CommandKind::ReleaseGuard, {}, {}});
		bRaised = false;
	}
}

void AHataCharacter::TurnToTarget(hata::Fighter& Me) const
{
	if (Locked.IsValid() && Arena.IsValid() && Me.phase == hata::Phase::Idle && Me.hitstop == 0)
	{
		const hata::Fighter* Target = Arena->World()->Find(Locked->CoreId);
		if (Target && hata::Length(Target->position - Me.position) > 0.01f)
		{
			Me.facing = hata::Normalized(Target->position - Me.position);
		}
	}
}

// ---- Camera -----------------------------------------------------------------------------------------------------------------

bool AHataCharacter::IsOnScreen(const AHataFighter& Fighter) const
{
	const APlayerController* Owning = Cast<APlayerController>(GetController());
	FVector2D Where;
	int32 Width = 0, Height = 0;
	if (!Owning || !Owning->ProjectWorldLocationToScreen(Fighter.GetActorLocation(), Where, true))
	{
		return false;
	}
	Owning->GetViewportSize(Width, Height);
	return Where.X >= 0.0 && Where.Y >= 0.0 && Where.X <= Width && Where.Y <= Height;
}

AHataFighter* AHataCharacter::BestTarget(bool bAnywhere) const
{
	AHataFighter* Best = nullptr;
	double BestScore = TNumericLimits<double>::Max();
	if (Arena.IsValid() && Arena->World())
	{
		const double Yaw = GetControlRotation().Yaw;
		for (const auto& [Id, Body] : Arena->AllBodies())
		{
			const hata::Fighter* F = Arena->World()->Find(Id);
			if (!Body.IsValid() || !F || !CanBeSought(*F))
			{
				continue;
			}
			const FVector Offset = Body->GetActorLocation() - GetActorLocation();
			const double Metres = Offset.Size2D() / HataUnits::CmPerMetre, Angle = FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Offset.Rotation().Yaw));
			if (Metres > LockRange || (!bAnywhere && Angle > 65.0))
			{
				continue;
			}
			const double Score = Metres + Angle * (bAnywhere ? 0.02 : 0.15);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = Body.Get();
			}
		}
	}
	return Best;
}

// Of a boss with two bodies one can leave the fight while the other goes on: then it is him, also when somebody whom they called stands nearer.
AHataFighter* AHataCharacter::AfterTheLast() const
{
	if (Arena.IsValid() && Locked.IsValid() && Arena->BossBodies().Contains(Locked->CoreId))
	{
		const hata::Fighter* Other = Arena->BossStands();
		AHataFighter* Body = Other && CanBeSought(*Other) ? Arena->BodyOf(Other->id) : nullptr;
		if (Body && FVector::Dist2D(Body->GetActorLocation(), GetActorLocation()) < (LockRange + 4.0) * HataUnits::CmPerMetre)
		{
			return Body;
		}
	}
	return BestTarget(true);
}

void AHataCharacter::ToggleLock()
{
	LockOffset = FVector2D::ZeroVector;
	if (Locked.IsValid())
	{
		Locked = nullptr;
		return;
	}
	Locked = BestTarget(false);
	if (!Locked.IsValid())
	{
		Locked = BestTarget(true);
	}
}

void AHataCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UHataScreens* Screens = GetGameInstance() ? GetGameInstance()->GetSubsystem<UHataScreens>() : nullptr;
	if ((Screens && Screens->Blocking()) || GetWorld()->GetRealTimeSeconds() < 0.3)
	{
		LookFrom = GetWorld()->GetRealTimeSeconds() + 0.25;
		LookFrames = 0;                                  // the first frames of a map are too long for the time alone to do
	}
	++LookFrames;
	AimCamera(DeltaSeconds);
	TellMaterials(DeltaSeconds);
}

void AHataCharacter::TellMaterials(float DeltaSeconds)
{
	UMaterialParameterCollectionInstance* Spots = ViewSpots ? GetWorld()->GetParameterCollectionInstance(ViewSpots) : nullptr;
	if (!Spots)
	{
		return;
	}
	const auto Chest = [](const AActor& Who) { return Who.GetActorLocation() + FVector(0.0, 0.0, 25.0); };
	const APlayerController* Eyes = Cast<APlayerController>(GetController());
	const bool bMine = Eyes && Eyes->GetViewTarget() == this;                 // not while a talk or a review has its own camera
	const auto Tell = [&](const TCHAR* Name, const FVector& At) { Spots->SetVectorParameterValue(Name, bMine ? FLinearColor(At.X, At.Y, At.Z, 1.0f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f)); };
	Tell(TEXT("PlayerSpot"), Chest(*this));
	// The second place lies on himself as long as he looks at nobody, and goes from one to the other: what stands in the way opens and closes, and does not jump.
	const AActor* Goes = Locked.IsValid() ? static_cast<const AActor*>(Locked.Get()) : this;
	const FVector At = Chest(*Goes);
	SpotSlips = SpotOn == Goes ? FMath::VInterpTo(SpotSlips, FVector::ZeroVector, DeltaSeconds, 9.0f) : SpotOn.IsExplicitlyNull() ? FVector::ZeroVector : SpotSlips + SpotAt - At;
	SpotOn = Goes;
	SpotAt = At;
	Tell(TEXT("LockedSpot"), At + SpotSlips);
	if (Visual)
	{
		const FVector His = Locked.IsValid() ? Locked->GetActorLocation() + FVector(0.0, 0.0, 25.0) : FVector::ZeroVector;
		Visual->LetThrough(Camera->GetComponentLocation(), bMine && Locked.IsValid() ? &His : nullptr);
	}
}

void AHataCharacter::Sidles(double Wanted, double Part, FRotator& View)
{
	const double Was = LockShift;
	LockShift = FMath::Lerp(LockShift, Wanted, FMath::Clamp(Part, 0.0, 1.0));
	View.Yaw -= LockShift - Was;
}

void AHataCharacter::AimCamera(float DeltaSeconds)
{
	AController* Owning = GetController();
	if (!Owning)
	{
		return;
	}
	if (Locked.IsValid() && Arena.IsValid())
	{
		const hata::Fighter* Target = Arena->World() ? Arena->World()->Find(Locked->CoreId) : nullptr;
		if (!Target || !CanBeSought(*Target))
		{
			Locked = AfterTheLast();                 // on to the next one, or free again
			LockOffset = FVector2D::ZeroVector;
		}
		else if (FVector::Dist2D(Locked->GetActorLocation(), GetActorLocation()) > (LockRange + 4.0) * HataUnits::CmPerMetre)
		{
			Locked = nullptr;
		}
	}
	FRotator View = Owning->GetControlRotation();
	double Arm = CameraDistance, Shoulder = CameraShoulder, Height = CameraHeight;
	const hata::Fighter* Self = Arena.IsValid() && Arena->World() ? Arena->World()->Find(CoreId) : nullptr;
	const bool bFallen = Self && Self->phase == hata::Phase::Dead && Visual;
	if (bFallen)
	{
		// Struck from the front he falls towards the camera. It rises, moves back and looks at him, not at those who killed him.
		Locked = nullptr;
		View.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(View.Pitch), FallenPitch, static_cast<double>(DeltaSeconds), 2.2);
		Arm = CameraDistance + 110.0;
		Height = CameraHeight + 40.0;
		Shoulder = CameraShoulder * 0.4;
	}
	if (Locked.IsValid())
	{
		const FVector Offset = Locked->GetActorLocation() - GetActorLocation();
		const double Metres = Offset.Size2D() / HataUnits::CmPerMetre;
		// Close up the camera looks down on both; far away it flattens and moves back.
		const double Far = FMath::Clamp((Metres - 2.0) / 7.0, 0.0, 1.0);
		// Breast to breast he would still cover him whenever the two turn round each other faster than the camera does. There it goes further to the side, up and
		// back, and furthest over somebody who has gone to his knees. It comes and goes with time and not with the distance: they step in and out all the while.
		const double Near = FMath::SmoothStep(0.0, 1.0, (LockNearFrom - Metres) / FMath::Max(LockNearFrom - LockNearAt, 0.1f));
		LockClose = FMath::FInterpTo(LockClose, Near, static_cast<double>(DeltaSeconds), 2.5);
		const hata::Fighter* Him = Arena.IsValid() && Arena->World() ? Arena->World()->Find(Locked->CoreId) : nullptr;
		LockOver = FMath::FInterpTo(LockOver, Him && Him->phase == hata::Phase::Broken ? Near : 0.0, static_cast<double>(DeltaSeconds), 4.0);
		// Looking past the player from one side: straight behind him he would cover whom he fights. The stick must not feel any of it, so what the side
		// angle takes the camera gives at once: see StickYaw.
		Sidles(FMath::Lerp(static_cast<double>(LockSideAngle), LockSideAngle * 0.25, Far) + LockNearSide * (LockClose + 0.4 * LockOver), 3.0 * DeltaSeconds, View);
		// Whoever pulls the view at the man himself would have it behind his own back again: close up it does not follow him so far.
		const double Pulled = LockOffset.X, Past = Pulled - LockClose * FMath::Max(Pulled - (LockShift - LeastAside), 0.0);
		const FRotator Wanted(FMath::Lerp(static_cast<double>(CameraPitch) - 9.0, static_cast<double>(CameraPitch) + 3.0, Far) + LockOffset.Y, Offset.Rotation().Yaw + Past - LockShift, 0.0);
		View = FMath::RInterpTo(View, Wanted, DeltaSeconds, LockTurnSpeed);
		LockOffset = FMath::Vector2DInterpTo(LockOffset, FVector2D::ZeroVector, DeltaSeconds, 1.6f);
		Arm = FMath::Lerp(static_cast<double>(CameraDistance) + 20.0, static_cast<double>(CameraDistanceLocked), Far) + LockNearArm * LockClose;
		Shoulder = CameraShoulder * FMath::Lerp(1.7, 1.2, Far);
		Height = CameraHeight + 26.0 + LockNearHeight * (LockClose + LockOver);
	}
	else
	{
		// Free again, and nobody has asked the view to move: it stays. While he pushes no direction he does not notice that the stick now means where it looks.
		// If he walks on, his way stays what it is, and the view comes round to it slowly, unless he turns it himself: see Look.
		LockClose = LockOver = 0.0;
		if (bFallen || Stick.IsNearlyZero())
		{
			LockShift = 0.0;
		}
		else if (GetWorld()->GetTimeSeconds() > TurnedAt + 0.4)
		{
			const double Was = LockShift;
			LockShift = FMath::FInterpConstantTo(LockShift, 0.0, static_cast<double>(DeltaSeconds), FMath::Clamp(FMath::Abs(LockShift) * 1.5, 4.0, FreeTurn));
			View.Yaw -= LockShift - Was;
		}
	}
	View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch), PitchLowest, PitchHighest);
	View.Roll = 0.0;
	Owning->SetControlRotation(View);

	// With a wall at his back the camera comes close. It then rises and looks down, so that he does not cover whom he fights.
	const double Free = FVector::Dist(Camera->GetComponentLocation(), CameraBoom->GetComponentLocation()), Full = FVector2D(CameraBoom->TargetArmLength, CameraHeight).Size();
	Squeezed = FMath::FInterpTo(Squeezed, FMath::Clamp(1.15 - Free / Full * 1.15, 0.0, 1.0), static_cast<double>(DeltaSeconds), 6.0);
	Height += Squeezed * 85.0;
	// Locked on, the lens turns until the two stand around the middle of the picture. The boom keeps its direction, so that steering
	// and aim do not change with it.
	FVector2D Middle = FVector2D::ZeroVector;
	if (Locked.IsValid())
	{
		const FTransform Eye(View, Camera->GetComponentLocation());
		const FRotator Him = Eye.InverseTransformPosition(Locked->GetActorLocation()).Rotation(), Me = Eye.InverseTransformPosition(GetActorLocation()).Rotation();
		Middle.X = FMath::Clamp((Him.Yaw * 0.55 + Me.Yaw * 0.45), -14.0, 14.0);
		Middle.Y = FMath::Clamp((Him.Pitch + Me.Pitch) * 0.5 + 3.5, -9.0, 4.0);
	}
	else if (bFallen)
	{
		const FRotator Him = FTransform(View, Camera->GetComponentLocation()).InverseTransformPosition(Visual->Trunk()).Rotation();
		Middle.X = FMath::Clamp(Him.Yaw * 0.7, -14.0, 14.0);
		Middle.Y = FMath::Clamp(Him.Pitch + 7.0, -24.0, 4.0);
	}
	LensTurn = FMath::Vector2DInterpTo(LensTurn, Middle, DeltaSeconds, 4.0f);
	Camera->SetRelativeRotation(FRotator(LensTurn.Y - Squeezed * 17.0, LensTurn.X, 0.0));

	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, static_cast<float>(Arm), DeltaSeconds, 4.0f);
	CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, FVector(0.0, Shoulder, Height), DeltaSeconds, 5.0f);
	// Pressed against a wall, the camera would look through the inside of the body.
	const bool bTooClose = FVector::Dist(Camera->GetComponentLocation(), GetActorLocation() + FVector(0.0, 0.0, 40.0)) < 75.0;
	if (Visual && Visual->bHiddenInGame != bTooClose)
	{
		Visual->SetHiddenInGame(bTooClose, true);
	}
}
