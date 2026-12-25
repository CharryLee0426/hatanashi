#include "HataRoomBlaze.h"
#include "HataArena.h"
#include "HataUnits.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr double RoomBlazeReach = 60.0;             // cm between a point of the room and what the news says about it
	constexpr float RoomBlazeSearch = 0.5f, RoomBlazeStep = 1.0f / 30.0f;

	// How much of its full size a flame has that many seconds after it was lit: at once enough to be seen, full after a dozen seconds, and lower when the straw is gone.
	float RoomFlameGrown(float Seconds)
	{
		return Seconds <= 0.0f ? 0.0f : FMath::Min(1.0f, Seconds * 2.5f) * (1.0f - 0.62f * FMath::Exp(-Seconds / 4.5f)) * FMath::GetMappedRangeValueClamped(FVector2f(40.0f, 90.0f), FVector2f(1.0f, 0.55f), Seconds);
	}
}

AHataRoomBlaze::AHataRoomBlaze()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = RoomBlazeSearch;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Part = [this](const TCHAR* Name, const FVector& At)
	{
		UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Made->SetupAttachment(RootComponent);
		Made->SetRelativeLocation(At);
		Made->SetUsingAbsoluteRotation(true);            // the cards of a flame turn to the camera by themselves, but only from there: at a right angle they are as thin as paper
		Made->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Made->SetCastShadow(false);
		Made->bAffectDynamicIndirectLighting = false;
		Made->bAffectDistanceFieldLighting = false;
		Made->SetVisibility(false);
		return Made;
	};
	Straw = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Straw"));
	Straw->SetupAttachment(RootComponent);
	Straw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);         // it leans against something that stops everybody
	FirstFlames = Part(TEXT("FirstFlames"), FVector(20.0, 8.0, 16.0));
	NextFlames = Part(TEXT("NextFlames"), FVector(-16.0, 4.0, 20.0));
	LastFlames = Part(TEXT("LastFlames"), FVector(50.0, 0.0, 14.0));
	Smoke = Part(TEXT("Smoke"), FVector(10.0, 0.0, 95.0));
	Embers = Part(TEXT("Embers"), FVector(10.0, 0.0, 60.0));
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(10.0, 62.0, 128.0));         // above its own straw, which would hide the wall from it, and not so near the wood that this burns out
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->bUseTemperature = true;
	Light->Temperature = 1900.0f;
	Light->SetAttenuationRadius(950.0f);
	Light->SetSourceRadius(24.0f);
	Light->SetVisibility(false);
	SetCanBeDamaged(false);
}

void AHataRoomBlaze::BeginPlay()
{
	Super::BeginPlay();
	FindArena();
}

bool AHataRoomBlaze::Tends(const UWorld* World, const FVector& Place)
{
	for (TActorIterator<AHataRoomBlaze> It(World); It; ++It)
	{
		if (FVector::Dist2D(It->Point, Place) < RoomBlazeReach)
		{
			return true;
		}
	}
	return false;
}

void AHataRoomBlaze::FindArena()
{
	if (TActorIterator<AHataArena> It(GetWorld()); It)
	{
		Arena = *It;
		It->OnGoal.AddWeakLambda(this, [this](const hata::EncounterEvent& Event)
		{
			if (Event.kind != hata::EncounterEvent::Kind::Lit || !Arena.IsValid() || Event.point < 0 || Event.point >= static_cast<int32>(Arena->GoalPoints().size()))
			{
				return;
			}
			if (FVector::Dist2D(Point, HataUnits::ToWorld(Arena->GoalPoints()[Event.point].at, Point.Z)) < RoomBlazeReach)
			{
				Catch();
			}
		});
	}
}

void AHataRoomBlaze::Catch(float AlreadyBurning)
{
	if (!Charring && Straw->GetStaticMesh())
	{
		Charring = Straw->CreateDynamicMaterialInstance(0);           // build_rooms.py sees to it that the straw is the first
		Smoking = Smoke->CreateDynamicMaterialInstance(0);
	}
	Age = FMath::Max(0.0f, AlreadyBurning);
	PrimaryActorTick.TickInterval = RoomBlazeStep;
	Light->SetVisibility(true);
	Smoke->SetVisibility(true);
	Show();
}

void AHataRoomBlaze::Show()
{
	const float Time = Age + Seed * 17.0f;
	const float Wave = 0.6f * FMath::PerlinNoise1D(Time * 2.3f) + 0.4f * FMath::PerlinNoise1D(Time * 7.1f + 31.0f);
	const TTuple<UStaticMeshComponent*, float, float> Tongues[] = {{FirstFlames, 0.0f, 0.82f}, {NextFlames, 2.5f, 0.70f}, {LastFlames, 6.0f, 0.56f}};
	for (const auto& [Flames, Later, Tall] : Tongues)
	{
		const float Grown = RoomFlameGrown(Age - Later) * Tall * Size;
		Flames->SetVisibility(Grown > 0.02f);
		Flames->SetRelativeScale3D(FVector(FMath::Max(Grown * 1.15f, 0.01f), FMath::Max(Grown, 0.01f), FMath::Max(Grown * (1.0f + 0.12f * Wave), 0.01f)));
	}
	Embers->SetVisibility(Age > 1.2f);
	Light->SetIntensity(Lumens * (0.70f * RoomFlameGrown(Age) + 0.30f * RoomFlameGrown(Age - 6.0f)) * (1.0f + 0.30f * Wave));
	if (Charring && Smoking)
	{
		Charring->SetScalarParameterValue(TEXT("Burnt"), 1.0f - FMath::Exp(-Age / 14.0f));
		Smoking->SetScalarParameterValue(TEXT("Amount"), SmokeAmount * FMath::SmoothStep(0.0f, 3.0f, Age));
	}
}

void AHataRoomBlaze::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Arena.IsValid())
	{
		FindArena();
	}
	if (Age >= 0.0f)
	{
		Age += DeltaSeconds;
		Show();
	}
}

// For looking at it without a fight: hata.RoomBlaze 12 shows every stack of the open map as it is twelve seconds after it was lit.
static FAutoConsoleCommandWithWorldAndArgs RoomBlazeCommand(TEXT("hata.RoomBlaze"), TEXT("Sets the straw of the open map on fire, that many seconds ago"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arguments, UWorld* World)
	{
		for (TActorIterator<AHataRoomBlaze> It(World); It; ++It)
		{
			It->Catch(Arguments.IsEmpty() ? 0.0f : FCString::Atof(*Arguments[0]));
		}
	}));
