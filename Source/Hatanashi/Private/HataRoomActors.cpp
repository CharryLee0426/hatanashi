#include "HataRoomActors.h"
#include "HataRoomPerson.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/RectLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

AHataRoomScatter::AHataRoomScatter()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	SetCanBeDamaged(false);
}

UInstancedStaticMeshComponent* AHataRoomScatter::AddGroup(FName GroupName, UStaticMesh* Mesh, const TArray<FTransform>& Where,
	const TArray<UMaterialInterface*>& Materials, FName CollisionProfile, float CullMetres, bool bShadow, bool bVisible)
{
	if (!Mesh || Where.IsEmpty())
	{
		return nullptr;
	}
	UInstancedStaticMeshComponent* Group = NewObject<UInstancedStaticMeshComponent>(this, GroupName, RF_Transactional);
	Group->SetMobility(EComponentMobility::Static);
	Group->SetupAttachment(RootComponent);
	Group->SetStaticMesh(Mesh);
	for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
	{
		if (Materials[Slot])
		{
			Group->SetMaterial(Slot, Materials[Slot]);
		}
	}
	Group->SetCollisionProfileName(CollisionProfile);
	const bool bSolid = CollisionProfile != UCollisionProfile::NoCollision_ProfileName;
	Group->SetCanEverAffectNavigation(bSolid);
	Group->SetCastShadow(bShadow);
	// Leaves move in the wind through their material; redrawing their shadows for it every frame costs more than it shows.
	Group->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;
	// Nanite draws moving meshes with a slower rasteriser, and nobody sees a leaf stir at this distance.
	Group->SetWorldPositionOffsetDisableDistance(2800);
	Group->SetVisibility(bVisible);
	Group->SetHiddenInGame(!bVisible);
	Group->bUseGpuLodSelection = true;
	if (!bVisible)
	{
		Group->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Group->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	}
	if (CullMetres > 0.0f)
	{
		Group->SetCullDistances(FMath::RoundToInt32(CullMetres * 85.0f), FMath::RoundToInt32(CullMetres * 100.0f));
	}
	Group->RegisterComponent();
	Group->AddInstances(Where, false, true);
	AddInstanceComponent(Group);
	return Group;
}

void AHataRoomScatter::BeginPlay()
{
	Super::BeginPlay();
	ShowIn(1);
	ShowWith({});
}

void AHataRoomScatter::Show(bool bThere)
{
	SetActorHiddenInGame(!bThere);
	SetActorEnableCollision(bThere);
}

void AHataRoomScatter::ShowIn(int32 Chapter)
{
	Now = Chapter;
	Decide();
}

void AHataRoomScatter::ShowWith(const TArray<FString>& Pretended)
{
	AsIf = Pretended;
	Decide();
}

// Both have to agree, whichever of them was asked last.
void AHataRoomScatter::Decide()
{
	if (FromChapter > 0 || UntilChapter > 0 || !Needs.IsEmpty() || !Blocks.IsEmpty())
	{
		Show(Now >= FromChapter && (UntilChapter == 0 || Now <= UntilChapter) && AHataRoomPerson::StoryAllows(this, Needs, Blocks, AsIf));
	}
}

void AHataRoomScatter::ShowChapter(const UObject* WorldContext, int32 Chapter)
{
	if (UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr)
	{
		for (TActorIterator<AHataRoomScatter> It(World); It; ++It)
		{
			It->ShowIn(Chapter);
		}
	}
}

// For looking at the ferry in another chapter: hata.RoomChapter 2
static FAutoConsoleCommandWithWorldAndArgs RoomChapterCommand(TEXT("hata.RoomChapter"), TEXT("Shows what stands in the open map in this chapter"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arguments, UWorld* World)
	{
		AHataRoomScatter::ShowChapter(World, Arguments.IsEmpty() ? 1 : FCString::Atoi(*Arguments[0]));
	}));

AHataRoomFire::AHataRoomFire()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f / 30.0f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->bUseTemperature = true;
	Light->Temperature = 1900.0f;
	Flames = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flames"));
	Flames->SetupAttachment(RootComponent);
	Flames->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Flames->SetCastShadow(false);
	Flames->bAffectDynamicIndirectLighting = false;
	Flames->bAffectDistanceFieldLighting = false;
	SetCanBeDamaged(false);
}

void AHataRoomFire::BeginPlay()
{
	Super::BeginPlay();
	FullIntensity = Light->Intensity;
	SetActorTickEnabled(Flicker > 0.0f && Light->IsVisible());
	Dim(Share);                                              // the dawn may have spoken before this one began
}

void AHataRoomFire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Time = GetWorld()->GetTimeSeconds() + Seed * 17.0f;
	const float Wave = 0.6f * FMath::PerlinNoise1D(Time * 2.3f) + 0.4f * FMath::PerlinNoise1D(Time * 7.1f + 31.0f);
	Light->SetIntensity(FullIntensity * Share * FMath::Max(0.1f, 1.0f + Flicker * Wave));
}

void AHataRoomFire::Dim(float InShare)
{
	Share = InShare;
	if (HasActorBegunPlay() && !IsActorTickEnabled())
	{
		Light->SetIntensity(FullIntensity * Share);
	}
}

AHataRoomMarch::AHataRoomMarch()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
	SetCanBeDamaged(false);
}

void AHataRoomMarch::AddFile(const TArray<UStaticMesh*>& InPoses, const TArray<float>& Starts, float Phase, bool bShadow)
{
	if (InPoses.IsEmpty() || Starts.IsEmpty() || Way.Num() < 2 || (Files.Num() > 0 && InPoses.Num() * Files.Num() != Poses.Num()))
	{
		return;
	}
	UInstancedStaticMeshComponent* File = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("File_%d"), Files.Num()), RF_Transactional);
	File->SetMobility(EComponentMobility::Movable);
	File->SetupAttachment(RootComponent);
	File->SetStaticMesh(InPoses[0]);
	File->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	File->SetCanEverAffectNavigation(false);
	File->SetCastShadow(bShadow);
	File->bAffectDynamicIndirectLighting = false;
	File->bAffectDistanceFieldLighting = false;
	File->RegisterComponent();
	Files.Add(File);
	Poses.Append(InPoses);
	Phases.Add(Phase);
	Length = 0.0f;
	TArray<FTransform> Where;
	for (int32 Man = 0; Man < Starts.Num(); ++Man)
	{
		Begins.Add(Starts[Man]);
		Where.Add(At(Starts[Man], Begins.Num() - 1));
	}
	File->AddInstances(Where, false, false);
	AddInstanceComponent(File);
}

void AHataRoomMarch::BeginPlay()
{
	Super::BeginPlay();
	Runs.Reset();
	Length = 0.0f;
	for (int32 Point = 0; Point < Way.Num(); ++Point)
	{
		Length += Point > 0 ? FVector::Dist(Way[Point - 1], Way[Point]) : 0.0f;
		Runs.Add(Length);
	}
	ShowWith({});
	// Tells the renderer how each man moved. Otherwise the picture of the last frame stays where he was, and a pole against the sky falls to pieces.
	for (UInstancedStaticMeshComponent* File : Files)
	{
		File->SetHasPerInstancePrevTransforms(true);
	}
}

void AHataRoomMarch::ShowWith(const TArray<FString>& Pretended)
{
	const bool bThere = AHataRoomPerson::StoryAllows(this, Needs, Blocks, Pretended);
	if (bThere && IsHidden())
	{
		Time = 0.0f;                    // whoever leaves sets out when one first sees him
	}
	SetActorHiddenInGame(!bThere);
	SetActorTickEnabled(bThere && Length > 1.0f && Files.Num() > 0);
}

FTransform AHataRoomMarch::At(float Along, int32 Man) const
{
	// While the map is made the length of the way is not known yet, and the points are walked one by one.
	float Left = Along;
	int32 Leg = 0;
	if (Runs.Num() == Way.Num())
	{
		while (Leg < Way.Num() - 2 && Runs[Leg + 1] < Along)
		{
			++Leg;
		}
		Left = Along - Runs[Leg];
	}
	else
	{
		while (Leg < Way.Num() - 2 && Left > FVector::Dist(Way[Leg], Way[Leg + 1]))
		{
			Left -= FVector::Dist(Way[Leg], Way[Leg + 1]);
			++Leg;
		}
	}
	const FVector Step = Way[Leg + 1] - Way[Leg];
	const FVector Side(-Step.GetSafeNormal2D().Y, Step.GetSafeNormal2D().X, 0.0);
	const float Own = FMath::Frac(Man * 0.61803f);            // nobody walks quite in the line of the man before him, or is quite as tall
	const float Share = Left / FMath::Max(1.0f, static_cast<float>(Step.Size()));
	// Their faces are towards -Y of the mesh, which is +Y here.
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Step.Y, Step.X)) - 90.0f;
	return FTransform(FRotator(0.0f, Yaw + (Own - 0.5f) * 6.0f, 0.0f), Way[Leg] + Step * Share + Side * (Own - 0.5f) * 34.0f, FVector(0.95f + 0.09f * FMath::Frac(Own * 7.0f)));
}

void AHataRoomMarch::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Before = Time;
	Time += DeltaSeconds;
	const int32 Count = Poses.Num() / Files.Num();
	int32 Man = 0;
	for (int32 File = 0; File < Files.Num(); ++File)
	{
		const float Stride = FMath::Frac(Time / StrideSeconds + Phases[File]);
		UStaticMesh* Pose = Poses[File * Count + FMath::Min(Count - 1, static_cast<int32>(Stride * Count))];
		if (Files[File]->GetStaticMesh() != Pose)
		{
			Files[File]->SetStaticMesh(Pose);
		}
		const int32 Men = Files[File]->GetInstanceCount();
		TArray<FTransform> Where, Was;
		Where.Reserve(Men);
		Was.Reserve(Men);
		for (int32 Index = 0; Index < Men; ++Index, ++Man)
		{
			if (bLeaves && Begins[Man] + Time * Speed > Length)
			{
				Where.Add(FTransform(FQuat::Identity, Way.Last(), FVector::ZeroVector));                // gone, and nobody comes after him
				Was.Add(Where.Last());
				continue;
			}
			const float Along = FMath::Fmod(Begins[Man] + Time * Speed, Length), Last = FMath::Fmod(Begins[Man] + Before * Speed, Length);
			Where.Add(At(Along, Man));
			Was.Add(Last > Along ? Where.Last() : At(Last, Man));        // from the end of the way back to its beginning is a jump, not a walk
		}
		Files[File]->BatchUpdateInstancesTransforms(0, Where, Was, false, false, false);
	}
}

static void SetSkyCapture(const TCHAR* Name, int32 Value)
{
	if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*(FString(TEXT("r.SkyLight.RealTimeReflectionCapture.")) + Name)))
	{
		Variable->Set(Value, ECVF_SetByGameSetting);         // a low rank: a command line can still try another value
	}
}

AHataRoomSky::AHataRoomSky()
{
	GetLightComponent()->bRealTimeCapture = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;          // after everything that may turn the light down
}

void AHataRoomSky::BeginPlay()
{
	Super::BeginPlay();
	// Without this the renderer draws the dome over whatever the texture held before. If the dome is not drawn yet, that lights the room:
	// violet, green, or the day of the last room in a night.
	SetSkyCapture(TEXT("AlwaysClearColorBuffer"), 1);
	SetSkyCapture(TEXT("TimeSlice"), 0);
	Opening = 3.0f;
}

void AHataRoomSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Opening > 0.0f && (Opening -= DeltaSeconds) <= 0.0f)
	{
		SetSkyCapture(TEXT("TimeSlice"), 1);
	}
	// The night of the raid hides the dome and turns this light down to nothing. A light that still looked for a sky would make the engine
	// write a warning across the picture.
	GetLightComponent()->SetVisibility(GetLightComponent()->Intensity > 0.0f);
}

FHataRoomLight FHataRoomLight::Between(const FHataRoomLight& From, const FHataRoomLight& To, float Share)
{
	const auto Ratio = [Share](float A, float B)
	{
		constexpr float Least = 1.0e-3f;                     // from nothing one grows as from almost nothing
		return Share <= 0.0f ? A : Share >= 1.0f ? B : FMath::Max(0.0f, FMath::Pow(FMath::Max(A, 0.0f) + Least, 1.0f - Share) * FMath::Pow(FMath::Max(B, 0.0f) + Least, Share) - Least);
	};
	const auto Colour = [&Ratio](const FLinearColor& A, const FLinearColor& B) { return FLinearColor(Ratio(A.R, B.R), Ratio(A.G, B.G), Ratio(A.B, B.B), 1.0f); };
	FHataRoomLight Out;
	Out.SkyNits = Ratio(From.SkyNits, To.SkyNits);
	Out.SkyCap = Ratio(From.SkyCap, To.SkyCap);
	Out.SkyHorizon = Colour(From.SkyHorizon, To.SkyHorizon);
	Out.SkyZenith = Colour(From.SkyZenith, To.SkyZenith);
	Out.SkyGlow = Colour(From.SkyGlow, To.SkyGlow);
	Out.SkyScale = Ratio(From.SkyScale, To.SkyScale);
	Out.SunTemperature = Ratio(From.SunTemperature, To.SunTemperature);
	Out.FogDensity = Ratio(From.FogDensity, To.FogDensity);
	Out.FogLuminance = Colour(From.FogLuminance, To.FogLuminance);
	Out.FogGlow = Colour(From.FogGlow, To.FogGlow);
	Out.Exposure = FMath::Lerp(From.Exposure, To.Exposure, Share);
	Out.Warmth = Ratio(From.Warmth, To.Warmth);
	Out.Lamps = FMath::Lerp(From.Lamps, To.Lamps, Share);
	// Shadows that sweep through the room would look like a film that runs too fast. A sun that comes from elsewhere goes out first and comes back there.
	const FVector Old = FRotator(From.SunPitch, From.SunYaw, 0.0).Vector(), New = FRotator(To.SunPitch, To.SunYaw, 0.0).Vector();
	const bool bElsewhere = (Old | New) < FMath::Cos(FMath::DegreesToRadians(1.0));
	const FHataRoomLight& Way = bElsewhere ? (Share < 0.5f ? From : To) : To;
	Out.SunPitch = Way.SunPitch;
	Out.SunYaw = Way.SunYaw;
	Out.SunLux = bElsewhere ? (Share < 0.5f ? From.SunLux * (1.0f - 2.0f * Share) : To.SunLux * (2.0f * Share - 1.0f)) : Ratio(From.SunLux, To.SunLux);
	return Out;
}

AHataRoomDawn::AHataRoomDawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;          // only while the light changes
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetCanBeDamaged(false);
}

void AHataRoomDawn::BeginPlay()
{
	Super::BeginPlay();
	if (Steps.IsEmpty())
	{
		return;
	}
	if (AStaticMeshActor* Painted = Cast<AStaticMeshActor>(Dome))
	{
		Sky = Painted->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0);
	}
	if (const APostProcessVolume* Eye = Cast<APostProcessVolume>(Look))
	{
		HalfRange = 0.5f * (Eye->Settings.AutoExposureMaxBrightness - Eye->Settings.AutoExposureMinBrightness);
	}
	for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
	{
		Lamps.Emplace(It->PointLightComponent, It->PointLightComponent->Intensity);
	}
	for (TActorIterator<ARectLight> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("Lamp"))) { Lamps.Emplace(It->RectLightComponent, It->RectLightComponent->Intensity); }
		else { Panes.Emplace(It->RectLightComponent, It->RectLightComponent->Intensity / FMath::Max(Steps[0].SkyNits, KINDA_SMALL_NUMBER)); }
	}
	Before = There = Steps[0];
	Apply(There);
}

void AHataRoomDawn::Show(const UObject* WorldContext, int32 Step, float Seconds)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	for (TActorIterator<AHataRoomDawn> It(World); It; ++It)
	{
		It->Glide(Step, Seconds);
	}
}

void AHataRoomDawn::Glide(int32 InStep, float InSeconds)
{
	const int32 Wanted = FMath::Clamp(InStep, 1, FMath::Max(Steps.Num(), 1));
	if (Steps.IsEmpty() || Wanted == Step)
	{
		return;
	}
	Step = Wanted;
	Before = There;                                          // from wherever the light is now, also in the middle of the way to another step
	Passed = 0.0f;
	Seconds = FMath::Max(InSeconds, 0.0f);
	SetActorTickEnabled(Seconds > 0.0f);
	if (Seconds <= 0.0f)
	{
		Apply(Steps[Step - 1]);
	}
}

void AHataRoomDawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Passed += DeltaSeconds;
	const float Share = FMath::Clamp(Passed / FMath::Max(Seconds, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
	Apply(FHataRoomLight::Between(Before, Steps[Step - 1], FMath::SmoothStep(0.0f, 1.0f, Share)));
	SetActorTickEnabled(Share < 1.0f);
}

void AHataRoomDawn::Apply(const FHataRoomLight& Light)
{
	There = Light;
	const FRotator Way(Light.SunPitch, Light.SunYaw, 0.0);
	if (Sky)
	{
		Sky->SetScalarParameterValue(TEXT("Nits"), Light.SkyNits);
		Sky->SetScalarParameterValue(TEXT("Cap"), Light.SkyCap);
		Sky->SetVectorParameterValue(TEXT("Horizon"), Light.SkyHorizon);
		Sky->SetVectorParameterValue(TEXT("Zenith"), Light.SkyZenith);
		Sky->SetVectorParameterValue(TEXT("Glow"), Light.SkyGlow);
		Sky->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(Way.Vector()));
	}
	if (const ASkyLight* Above = Cast<ASkyLight>(SkyLight))
	{
		Above->GetLightComponent()->SetIntensity(Light.SkyScale);
	}
	if (ADirectionalLight* Lamp = Cast<ADirectionalLight>(Sun))
	{
		Lamp->GetLightComponent()->SetIntensity(Light.SunLux);
		Lamp->GetLightComponent()->SetTemperature(Light.SunTemperature);
		if (!Lamp->GetActorRotation().Equals(Way, 0.01))
		{
			Lamp->SetActorRotation(Way);
		}
	}
	if (const AExponentialHeightFog* Air = Cast<AExponentialHeightFog>(Fog))
	{
		Air->GetComponent()->SetFogDensity(Light.FogDensity);
		Air->GetComponent()->SetFogInscatteringColor(Light.FogLuminance);
		Air->GetComponent()->SetDirectionalInscatteringColor(Light.FogGlow);
	}
	if (APostProcessVolume* Eye = Cast<APostProcessVolume>(Look))
	{
		Eye->Settings.AutoExposureMinBrightness = Light.Exposure - HalfRange;
		Eye->Settings.AutoExposureMaxBrightness = Light.Exposure + HalfRange;
		Eye->Settings.WhiteTemp = Light.Warmth;
	}
	for (const TPair<TWeakObjectPtr<ULightComponent>, float>& Lamp : Lamps)
	{
		if (Lamp.Key.IsValid()) { Lamp.Key->SetIntensity(Lamp.Value * Light.Lamps); }
	}
	for (const TPair<TWeakObjectPtr<URectLightComponent>, float>& Pane : Panes)
	{
		if (!Pane.Key.IsValid()) { continue; }
		Pane.Key->SetIntensity(Pane.Value * Light.SkyNits);
		Pane.Key->SetLightColor(Light.SkyHorizon * (1.0f / FMath::Max(Light.SkyHorizon.GetMax(), KINDA_SMALL_NUMBER)) * FLinearColor(1.0f, 0.94f, 0.82f));
	}
	for (TActorIterator<AHataRoomFire> It(GetWorld()); It; ++It)
	{
		It->Dim(Light.Lamps);
	}
}

// For looking at a room at another hour: hata.RoomDawn 3, or at once: hata.RoomDawn 3 0
static FAutoConsoleCommandWithWorldAndArgs RoomDawnCommand(TEXT("hata.RoomDawn"), TEXT("Glides to this step of the dawn of the open room; a second number says in how many seconds"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arguments, UWorld* World)
	{
		AHataRoomDawn::Show(World, Arguments.IsEmpty() ? 1 : FCString::Atoi(*Arguments[0]), Arguments.Num() > 1 ? FCString::Atof(*Arguments[1]) : 2.5f);
	}));
