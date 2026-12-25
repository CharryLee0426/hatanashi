#include "HataFlowNight.h"
#include "HataFighter.h"
#include "HataFlow.h"
#include "HataFlowOpening.h"
#include "HataUnits.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

const TCHAR* const AHataNight::Map = TEXT("/Game/Hata/Maps/Ch1/L_ch1_sister_house");

namespace
{
	const TCHAR* const NightKit = TEXT("/Game/Hata/Maps/Kit/Meshes/");
	const TCHAR* const NightFlame = TEXT("/Game/Hata/Maps/Kit/Rooms/ch1_gonzo_camp/MI_Flame_ch1_gonzo_camp");      // made for the light of a night
	constexpr float NightExposure = 1.0f;
	constexpr double WallX = 187.0, BayWidth = 182.0;                // the front wall of the house: SourceArt/rooms/room_ch1_sister_house.json
	constexpr float DoorFalls = 0.42f, DoorBursts = 2.1f;            // the last blow on the door in HataOpening::Noises
}

bool AHataNight::Possible() { return FPackageName::DoesPackageExist(Map); }

AHataNight::AHataNight()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AHataNight::Mesh(const TCHAR* Name, const FTransform& Where, USceneComponent* On)
{
	UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, *(FString(NightKit) + Name));
	if (!Asset)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetStaticMesh(Asset);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetupAttachment(On ? On : RootComponent.Get());
	Piece->SetRelativeTransform(Where);
	Piece->RegisterComponent();
	return Piece;
}

UPointLightComponent* AHataNight::Light(const FVector& Where, float Reach, float Kelvin, bool bShadows)
{
	UPointLightComponent* New = NewObject<UPointLightComponent>(this);
	New->SetupAttachment(RootComponent);
	New->SetRelativeLocation(Where);
	New->SetIntensityUnits(ELightUnits::Lumens);
	New->SetIntensity(0.0f);
	New->SetAttenuationRadius(Reach);
	New->SetUseTemperature(true);
	New->SetTemperature(Kelvin);
	New->SetSourceRadius(9.0f);
	New->SetCastShadows(bShadows);
	New->RegisterComponent();
	return New;
}

// Nobody in the house fights, so a mesh and a clip are enough.
USkeletalMeshComponent* AHataNight::Sit(const TCHAR* Body)
{
	USkeletalMeshComponent* New = NewObject<USkeletalMeshComponent>(this);
	New->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, *(FString(TEXT("/Game/Hata/Characters/")) + Body)));
	New->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	New->SetupAttachment(RootComponent);
	New->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	New->RegisterComponent();
	return New;
}

void AHataNight::Put(USkeletalMeshComponent* Who, double X, double Y, double Yaw) const
{
	Who->SetRelativeLocationAndRotation(FVector(X, Y, Floor), FRotator(0.0, Yaw - 90.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);      // the meshes look along +Y
}

static void PlayInNight(USkeletalMeshComponent* Who, const TCHAR* Clip)
{
	if (UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *(FString(TEXT("/Game/Hata/Anim/A_")) + Clip)))
	{
		Who->PlayAnimation(Sequence, true);
	}
}

// The map shows the morning after. Everything that shines in it goes out, and the eye opens for the light of one lamp.
void AHataNight::Darken()
{
	UWorld* Here = GetWorld();
	for (TActorIterator<ADirectionalLight> It(Here); It; ++It)
	{
		It->SetActorRotation(FRotator(-38.0, 145.0, 0.0));
		It->GetLightComponent()->SetIntensity(1.2f);
		It->GetLightComponent()->SetTemperature(8000.0f);
	}
	for (TActorIterator<ASkyLight> It(Here); It; ++It) { It->GetLightComponent()->SetIntensity(0.0f); }
	for (TActorIterator<AExponentialHeightFog> It(Here); It; ++It)
	{
		It->GetComponent()->SetFogInscatteringColor(FLinearColor(0.02f, 0.012f, 0.008f));
		It->GetComponent()->SetDirectionalInscatteringColor(FLinearColor::Black);
	}
	for (TActorIterator<APostProcessVolume> It(Here); It; ++It)
	{
		It->Settings.AutoExposureMinBrightness = It->Settings.AutoExposureMaxBrightness = NightExposure;
		It->Settings.WhiteTemp = 4000.0f;
	}
	for (TActorIterator<AStaticMeshActor> It(Here); It; ++It)
	{
		const UStaticMesh* Asset = It->GetStaticMeshComponent()->GetStaticMesh();
		if (Asset && (Asset->GetName().StartsWith(TEXT("SM_RoomFx_")) || Asset->GetName() == TEXT("Sphere")))
		{
			It->SetActorHiddenInGame(true);                          // smoke and sky, painted for the day
		}
	}
}

void AHataNight::Begin()
{
	Darken();
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByChannel(Ground, FVector(560.0, -40.0, 120.0), FVector(560.0, -40.0, -200.0), ECC_Pawn))
	{
		Floor = Ground.ImpactPoint.Z;
	}
	const auto At = [this](double X, double Y, double Z) { return FVector(X, Y, Floor + Z); };

	// The bays that the raid tears out.
	Mesh(TEXT("SM_MinkaWallBoard_A"), FTransform(FRotator(0.0, 90.0, 0.0), At(WallX, BayWidth * 0.5, 0.0)));
	Door = NewObject<USceneComponent>(this);
	Door->SetupAttachment(RootComponent);
	Door->SetRelativeLocation(At(WallX, -BayWidth * 0.5, 0.0));
	Door->RegisterComponent();
	Mesh(TEXT("SM_MinkaDoor_B"), FTransform(FRotator(0.0, 90.0, 0.0)), Door);

	// As tall as this, 76 cm, its paper stands above the panel of the talk in the first two pictures, and still below the people in the others.
	UStaticMeshComponent* Paper = Mesh(TEXT("SM_RoomLamp_A"), FTransform(FRotator(0.0, 20.0, 0.0), At(568.0, 48.0, 0.0), FVector(1.05)));
	if (Paper)
	{
		Paper->SetCastShadow(false);                               // its light stands inside it
		// A lamp a hand's breadth away burns the paper out to white, and so does the glow that is right for the hub by day. So the
		// lamp leaves it out, and it shines by itself in the amber of paper before a flame.
		Paper->SetLightingChannels(false, true, false);
		const int32 Slot = Paper->GetMaterialIndex(TEXT("MI_RoomLampPaper"));
		if (UMaterialInstanceDynamic* Shade = Slot == INDEX_NONE ? nullptr : Paper->CreateDynamicMaterialInstance(Slot))
		{
			Shade->SetScalarParameterValue(TEXT("EmissionPower"), 2.4f);
			Shade->SetVectorParameterValue(TEXT("EmissionColour"), FLinearColor(1.0f, 0.33f, 0.06f));      // the picture is balanced for 4000 K, which takes much of the yellow away
		}
	}
	Lamp = Light(At(568.0, 48.0, 54.0), 1100.0f, 2300.0f);
	Window = Light(At(215.0, 470.0, 190.0), 1600.0f, 1900.0f);
	Doorway = Light(At(-60.0, 60.0, 190.0), 1800.0f, 1950.0f);
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, NightFlame);
	UMaterialInstanceDynamic* Burning = Look ? UMaterialInstanceDynamic::Create(Look, this) : nullptr;
	if (Burning) { Burning->SetScalarParameterValue(TEXT("Nits"), 9.0f); }
	for (const FVector& Where : {FVector(-640.0, -260.0, 40.0), FVector(-900.0, 140.0, 60.0), FVector(-760.0, 420.0, 20.0)})
	{
		UStaticMeshComponent* Fire = Burning ? Mesh(TEXT("SM_RoomFx_Flame"), FTransform(FRotator::ZeroRotator, At(Where.X, Where.Y, Where.Z), FVector(2.6))) : nullptr;
		if (Fire)
		{
			Fire->SetMaterial(0, Burning);
			Fire->SetCastShadow(false);
			Fire->SetVisibility(false);
			Flames.Add(Fire);
		}
	}

	Girl = Sit(TEXT("SK_alin"));
	Put(Girl, 520.0, 150.0, -85.0);
	Brother = Sit(TEXT("SK_Sakichi_A"));
	Put(Brother, 545.0, -55.0, 95.0);
	PlayInNight(Girl, TEXT("hub_squat"));
	PlayInNight(Brother, TEXT("hub_slouch"));
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const auto Come = [&](const TCHAR* Who, double X, double Y, double Yaw)
	{
		AHataFighter* Man = GetWorld()->SpawnActor<AHataFighter>(At(X, Y, AHataFighter::HalfHeight), FRotator(0.0, Yaw, 0.0), Always);
		Man->Appear(Who, FText::GetEmpty(), 0.3f, hata::Rank::Peasant);
		Men.Add(Man);
	};
	Come(TEXT("enemy_charger"), 205.0, 8.0, 5.0);
	Come(TEXT("enemy_spear_wall"), 60.0, 70.0, -8.0);
	for (AHataFighter* Man : Men) { Man->SetActorHiddenInGame(true); }
}

void AHataNight::Cut(const FShot& Shot)
{
	APlayerController* Owning = GetWorld()->GetFirstPlayerController();
	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>();
	}
	if (!Owning || !Camera)
	{
		return;
	}
	const FVector Eye = Shot.Eye + FVector(0.0, 0.0, Floor), Look = Shot.Look + FVector(0.0, 0.0, Floor);
	Camera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
	UCameraComponent* Lens = Camera->GetCameraComponent();
	Lens->SetConstraintAspectRatio(false);
	Lens->SetFieldOfView(Shot.FieldOfView);
	FPostProcessSettings& Settings = Lens->PostProcessSettings;
	Settings.bOverride_DepthOfFieldFocalDistance = Settings.bOverride_DepthOfFieldFstop = Settings.bOverride_DepthOfFieldSensorWidth = true;
	Settings.DepthOfFieldFocalDistance = static_cast<float>(FVector::Dist(Eye, Look));
	Settings.DepthOfFieldFstop = 4.0f;
	Settings.DepthOfFieldSensorWidth = 36.0f;
	Owning->SetViewTarget(Camera);
	if (Owning->PlayerCameraManager) { Owning->PlayerCameraManager->SetGameCameraCutThisFrame(); }
}

void AHataNight::Follow(const std::string& Line)
{
	// Metres are of no help here: these are places in one small house, in centimetres above its floor.
	static const FShot Shots[] = {
		{HataOpening::FirstLine, {440.0, -70.0, 100.0}, {548.0, 133.0, 64.0}, 46.0f},                // his sister
		{"line_ch1_intro_first_02", {455.0, 150.0, 100.0}, {565.0, -40.0, 69.0}, 44.0f},             // him
		{HataOpening::Glow, {630.0, -30.0, 105.0}, {433.0, 196.0, 74.0}, 50.0f},                     // her and the window
		{HataOpening::DoorGives, {695.0, 10.0, 95.0}, {187.0, 5.0, 78.0}, 58.0f},                  // the door over the two of them
		{"line_ch1_intro_first_05", {470.0, -60.0, 62.0}, {200.0, 10.0, 118.0}, 52.0f}};             // the man on the threshold, from the floor
	GlowAt = Line == HataOpening::Glow ? Time : GlowAt;
	if (Line == HataOpening::DoorGives)
	{
		GlowAt = FMath::Min(GlowAt, Time);
		DoorAt = Time + DoorBursts;
	}
	else if (Line > HataOpening::DoorGives)
	{
		DoorAt = FMath::Min(DoorAt, Time - DoorFalls);               // read faster than the men are
	}
	// Nobody is seen to move: the two have turned to the light, and then to the door, when the picture comes back to them.
	if (Line == "line_ch1_intro_first_02")
	{
		PlayInNight(Girl, TEXT("hub_squat_still"));
		PlayInNight(Brother, TEXT("hub_slouch_talk"));
	}
	else if (Line == HataOpening::Glow)
	{
		Put(Girl, 520.0, 150.0, 153.0);
	}
	else if (Line == HataOpening::DoorGives)
	{
		Put(Girl, 500.0, 80.0, 190.0);
		Put(Brother, 500.0, -75.0, 172.0);
		PlayInNight(Brother, TEXT("hub_slouch"));
	}
	for (const FShot& Shot : Shots)
	{
		if (Line == Shot.Line) { Cut(Shot); }
	}
}

void AHataNight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (!Girl)
	{
		return;
	}
	const auto Flicker = [this](float Share, float Phase) { return 1.0f - Share * (0.5f + 0.3f * FMath::Sin(Time * 7.1f + Phase) + 0.2f * FMath::Sin(Time * 17.3f + Phase * 2.0f)); };
	const float Glow = FMath::SmoothStep(0.0f, 3.5f, Time - GlowAt), Fallen = FMath::Clamp((Time - DoorAt) / DoorFalls, 0.0f, 1.0f);
	Lamp->SetIntensity(230.0f * Flicker(0.12f, 0.0f));
	Window->SetIntensity(9000.0f * Glow * Flicker(0.35f, 1.0f));
	Doorway->SetIntensity((2500.0f * Glow + 16000.0f * Fallen) * Flicker(0.3f, 2.4f));
	Door->SetRelativeRotation(FRotator(-88.0 * Fallen * Fallen, 0.0, 0.0));
	for (UStaticMeshComponent* Fire : Flames) { Fire->SetVisibility(Glow > 0.0f); }
	for (AHataFighter* Man : Men) { Man->SetActorHiddenInGame(Fallen < 0.8f); }
	for (AHataFighter* Man : Men) { Man->Show(Standing, FString(), 0.0f); }
}
