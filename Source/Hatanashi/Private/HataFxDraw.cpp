// The building blocks of AHataFxDirector: particles, lights, shapes on the ground, camera, rumble, and where things are.
#include "HataFxDirector.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFxCamera.h"
#include "HataFxLibrary.h"
#include "HataFxPalette.h"
#include "HataFxSettings.h"
#include "HataFxSound.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneView.h"
#include "SceneViewExtension.h"

namespace
{
	constexpr int32 FxMostFires = 12, FxFlamesEach = 4, FxMostBursts = 3;
	constexpr float FxFireCandela = 80.0f;
}

// The engine tells the exposure of the picture only to extensions of its renderer.
class FHataExposure : public FWorldSceneViewExtension
{
public:
	FHataExposure(const FAutoRegister& Register, UWorld* World) : FWorldSceneViewExtension(Register, World) {}
	virtual void SetupView(FSceneViewFamily& Family, FSceneView& View) override { Last = View.GetLastEyeAdaptationExposure(); }
	float Last = 0.0f;          // luminance times this is what the picture shows; 1 is white
};

float AHataFxDirector::Exposure() const
{
	return Film.IsValid() ? Film->Last : 0.0f;
}

AHataFxDirector::AHataFxDirector()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;            // after the bodies have their pose for this frame, so trails start at the blade
	PrimaryActorTick.bTickEvenWhenPaused = true;               // for the sounds of the menu
	SetCanBeDamaged(false);
}

void AHataFxDirector::Setup(UHataFxLibrary* InLibrary)
{
	Library = InLibrary;
	Random.Initialize(FPlatformTime::Cycles());
	Audio = NewObject<UHataFxSound>(this);
	if (const FString Problem = Audio->Setup(this, Library); !Problem.IsEmpty())
	{
		UE_LOG(LogHata, Warning, TEXT("Feedback: %s"), *Problem);
	}
	if (!Library)
	{
		UE_LOG(LogHata, Warning, TEXT("Feedback: /Game/Hata/Fx/DA_HataFx is missing; run Tools/Editor/import_fx.py. The game runs without sound and effects."));
		return;
	}
	Film = FSceneViewExtensions::NewExtension<FHataExposure>(GetWorld());
	Sheets.Create(this, *Library);
	Shape(hata::kNoFighter, 0, FVector(0.0, 0.0, -100.0), 0.0f, 10.0f, 10.0f, 1.0f, 0.0f, 0.0f, FLinearColor::Black, 0.0f);      // compiles its shader before the first charge
	for (int32 i = 0; i < FxMostBursts; ++i)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->SetCastShadows(false);
		Light->SetAttenuationRadius(700.0f);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Bursts.Add({Light});
	}
}

void AHataFxDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	TellCloth();
	if (AHataArena* Old = Arena.Get())
	{
		Old->OnHit.RemoveAll(this);
		Old->OnPhase.RemoveAll(this);
		Old->OnMechanic.RemoveAll(this);
		Old->OnShot.RemoveAll(this);
	}
	Super::EndPlay(Reason);
}

void AHataFxDirector::SetShown(bool bNew, bool bLights)
{
	bShown = bNew;
	Sheets.Show(bNew);
	for (FFire& Fire : Fires)
	{
		if (Fire.bOwnLight && Fire.Light.IsValid())
		{
			Fire.Light->SetVisibility(bNew && bLights);
		}
	}
	for (FGround& Ground : Grounds)
	{
		Ground.Decal->SetVisibility(bNew && Ground.Strength > 0.0f);
	}
}

// ---- Where things are ----

APlayerController* AHataFxDirector::Controller() const { return GetWorld()->GetFirstPlayerController(); }

float AHataFxDirector::Height(const hata::Fighter& F) const
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(F.id) : nullptr;
	return Body ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.0f : 175.0f;
}

FVector AHataFxDirector::Feet(const hata::Fighter& F) const
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(F.id) : nullptr;
	return Body ? Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : HataUnits::ToWorld(F.position);
}

FVector AHataFxDirector::Chest(const hata::Fighter& F) const { return Feet(F) + FVector(0.0, 0.0, Height(F) * 0.68); }

FVector AHataFxDirector::InSight(const FVector& At, const hata::Fighter& Body) const
{
	const APlayerController* Eyes = Controller();
	if (!Eyes || !Eyes->PlayerCameraManager)
	{
		return At;
	}
	const FVector ToEye = (Eyes->PlayerCameraManager->GetCameraLocation() - At).GetSafeNormal(), Middle = Feet(Body);
	const double Out = (At - Middle) | ToEye.GetSafeNormal2D(), Want = Body.def.radius * 100.0 + 8.0;
	return At + ToEye * FMath::Clamp(Want - Out, 0.0, 90.0);
}

bool AHataFxDirector::BehindPlayer(const FVector& Eye, const FVector& At) const
{
	const hata::Fighter* Me = Player();
	if (!Me)
	{
		return false;
	}
	FVector OnLine, OnBody;
	const FVector Ground = Feet(*Me);
	FMath::SegmentDistToSegmentSafe(Eye, At, Ground + FVector(0.0, 0.0, 15.0), Ground + FVector(0.0, 0.0, Height(*Me) - 12.0), OnLine, OnBody);
	return FVector::Dist(OnLine, OnBody) < 34.0 && FVector::Dist(OnLine, At) > 25.0;
}

bool AHataFxDirector::WeaponOf(const hata::Fighter& F, FVector& Grip, FVector& Tip) const
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(F.id) : nullptr;
	if (Body && Body->Visual && Body->Visual->WeaponLine(Grip, Tip))
	{
		return true;
	}
	// No animated weapon: follow the reach that the rules use, so that a swing can still be seen.
	const hata::MoveDef* Move = F.moveIndex >= 0 && F.moveIndex < int32(F.def.moves.size()) ? &F.def.moves[F.moveIndex] : nullptr;
	if (!Move)
	{
		return false;
	}
	const float Lead = 4.0f, Ticks = float(F.phaseTick) + (Arena->World() ? 0.0f : 0.0f);
	const float Along = F.phase == hata::Phase::Startup ? Ticks - F.action.startup + Lead : F.phase == hata::Phase::Active ? Ticks + Lead : F.phase == hata::Phase::Recovery ? Ticks + Lead + Move->active : 0.0f;
	const float Share = FMath::Clamp(Along / (Lead + Move->active + 4.0f), 0.0f, 1.0f), Reach = FMath::Min(Move->range, 4.0f) * 100.0f;
	const FVector Ahead = HataUnits::ToWorld(F.facing).GetSafeNormal(), Middle = Feet(F) + FVector(0.0, 0.0, Height(F) * 0.62);
	if (Move->arcDegrees <= 45.0f)
	{
		Grip = Middle + Ahead * FMath::Lerp(-20.0f, Reach * 0.35f, Share);
		Tip = Grip + Ahead * Reach * 0.62f;
	}
	else
	{
		const float Turn = FMath::Lerp(Move->arcDegrees * 0.5f, -Move->arcDegrees * 0.5f, Share);
		const FVector Way = FQuat(FVector::UpVector, FMath::DegreesToRadians(Turn)).RotateVector(Ahead) + FVector(0.0, 0.0, 0.35 - 0.6 * Share);
		Grip = Middle + Way.GetSafeNormal() * 30.0;
		Tip = Middle + Way.GetSafeNormal() * Reach;
	}
	return true;
}

FString AHataFxDirector::SurfaceAt(const FVector& Place) const
{
	if (bPapers)                                              // whatever is under the leaves
	{
		return Audio->Entry("paper", FString(), "floor");
	}
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxSurface), true);
	for (const auto& [Id, Body] : Arena.IsValid() ? Arena->AllBodies() : TMap<hata::FighterId, TWeakObjectPtr<AHataFighter>>())
	{
		Query.AddIgnoredActor(Body.Get());
	}
	if (GetWorld()->LineTraceSingleByChannel(Hit, Place + FVector(0.0, 0.0, 40.0), Place - FVector(0.0, 0.0, 60.0), ECC_Visibility, Query) && Hit.GetComponent())
	{
		int32 Section = 0;
		const UMaterialInterface* Material = Hit.FaceIndex != INDEX_NONE ? Hit.GetComponent()->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section) : nullptr;
		const FString Name = GetNameSafe(Material ? Material : Hit.GetComponent()->GetMaterial(0));
		if (Name.Contains(TEXT("Tatami")) || Name.Contains(TEXT("KeepRush")))
		{
			return TEXT("mat");
		}
		if (Name.Contains(TEXT("Wood")) || Name.Contains(TEXT("Plank")) || Name.Contains(TEXT("Bamboo")) || Name.Contains(TEXT("LimeSplit")) || Name.Contains(TEXT("KeepFloor")) || Name.Contains(TEXT("KeepBoard")) || Name.Contains(TEXT("KeepOak")))
		{
			return TEXT("wood");
		}
		if (Name.Contains(TEXT("Lime")))
		{
			return TEXT("lime");
		}
		if (Name.Contains(TEXT("Grass")) || Name.Contains(TEXT("Straw")) || Name.Contains(TEXT("Thatch")) || Name.Contains(TEXT("Leaf")))
		{
			return TEXT("grass");
		}
		if (Name.Contains(TEXT("KeepSand")))
		{
			return TEXT("sand");
		}
		if (Name.Contains(TEXT("Stone")) || Name.Contains(TEXT("Granite")) || Name.Contains(TEXT("Cobble")) || Name.Contains(TEXT("KeepRock")))
		{
			return TEXT("stone");
		}
	}
	return Bare;                                              // the earth of the map itself: only a room knows what lies there
}

// ---- Particles and lights ----

void AHataFxDirector::Sparks(const FVector& At, const FVector& Way, int32 Count, float Speed, float Strength, FLinearColor Colour, float Stay)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FHataParticle P;
		P.At = At + Random.GetUnitVector() * 3.0;
		P.Velocity = (Way.GetSafeNormal() + Random.GetUnitVector() * 0.85 + FVector(0.0, 0.0, 0.25)).GetSafeNormal() * Speed * FMath::Pow(Random.FRandRange(0.3f, 1.0f), 1.4f);
		P.Life = Random.FRandRange(0.16f, 0.52f) * Stay;
		P.Size0 = Random.FRandRange(0.7f, 1.5f); P.Size1 = 0.4f;
		P.Gravity = 720.0f; P.Drag = 2.2f; P.Shape = 0.028f;
		P.Colour = Colour; P.Strength = Strength * Random.FRandRange(0.6f, 1.4f);
		Sheets.Add(EHataSheet::Spark, P, Now, Random);
	}
}

void AHataFxDirector::Dust(const FVector& At, const FVector& Way, int32 Count, float Size, float Opacity, FLinearColor Colour, float Floor, float Delay, float Stay)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FHataParticle P;
		const FVector Out = Random.GetUnitVector() * FVector(1.0, 1.0, 0.25);
		P.At = At + Out * (Size * 0.28);
		P.Velocity = (Way * 0.8 + Out) * Size * Random.FRandRange(0.7f, 1.7f) + FVector(0.0, 0.0, Size * 0.35);
		P.Life = Random.FRandRange(0.55f, 1.25f) * FMath::GetMappedRangeValueClamped(FVector2f(25.0f, 110.0f), FVector2f(0.7f, 1.35f), Size) * Stay;
		P.Size0 = Size * 0.55f; P.Size1 = Size * Random.FRandRange(1.5f, 2.3f);
		P.Drag = 2.6f; P.Gravity = 12.0f; P.Spin = Random.FRandRange(-0.8f, 0.8f); P.Floor = Floor; P.Delay = Delay;
		P.Colour = Colour * Random.FRandRange(0.85f, 1.15f); P.Strength = FMath::Min(1.0f, Opacity * 1.5f);
		Sheets.Add(EHataSheet::Puff, P, Now, Random);
	}
}

void AHataFxDirector::Scraps(const FVector& At, const FVector& Way, int32 Count, int32 Shape, float Size, FLinearColor Colour, float Floor, float Speed)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FHataParticle P;
		P.At = At + Random.GetUnitVector() * 5.0;
		P.Velocity = (Way.GetSafeNormal() * 0.7 + Random.GetUnitVector() * 0.8 + FVector(0.0, 0.0, 0.65)) * Speed * Random.FRandRange(0.35f, 1.0f);
		P.Size0 = P.Size1 = Size * Random.FRandRange(0.6f, 1.35f);
		const bool bLight = Shape <= 1;                        // cloth and straw float, wood and earth drop
		P.Life = Random.FRandRange(1.2f, 2.6f); P.Gravity = bLight ? 420.0f : 980.0f; P.Drag = bLight ? 3.4f : 0.7f;
		P.Shape = float(Shape); P.Spin = Random.FRandRange(4.0f, 15.0f) * (Random.GetFraction() < 0.5f ? -1.0f : 1.0f); P.Floor = Floor;
		P.Colour = Colour * Random.FRandRange(0.75f, 1.25f);
		Sheets.Add(EHataSheet::Debris, P, Now, Random);
	}
}

void AHataFxDirector::Blood(const FVector& At, const FVector& Way, float Damage, float Floor)
{
	// Kept low on purpose: a few dark drops that show where the blow went, never a fountain.
	const float Share = FMath::Clamp(UHataFxSettings::Get().Blood, 0.0f, 1.0f);
	const int32 Count = FMath::RoundToInt32(FMath::Clamp(2.0f + Damage * 0.28f, 2.0f, 10.0f) * Share);
	for (int32 i = 0; i < Count; ++i)
	{
		FHataParticle P;
		P.At = At + Random.GetUnitVector() * 4.0;
		P.Velocity = (Way * 1.0 + Random.GetUnitVector() * 0.55 + FVector(0.0, 0.0, 0.45)) * Random.FRandRange(90.0f, 330.0f);
		P.Life = Random.FRandRange(2.5f, 5.0f); P.Size0 = Random.FRandRange(0.9f, 2.6f); P.Size1 = P.Size0;
		P.Gravity = 980.0f; P.Drag = 0.8f; P.Shape = 4.0f; P.Floor = Floor; P.Colour = HataPalette::Blood;
		Sheets.Add(EHataSheet::Debris, P, Now, Random);
	}
	if (Count > 0)
	{
		Dust(At, Way * 1.2, 2, 9.0f + 0.25f * Damage, 0.22f, HataPalette::Blood, Floor);
	}
}

void AHataFxDirector::Flash(const FVector& At, int32 Shape, float From, float To, float Life, float Strength, FLinearColor Colour)
{
	FHataParticle P;
	P.At = At; P.Life = Life; P.Size0 = From; P.Size1 = To; P.Shape = float(Shape); P.Colour = Colour;
	P.Strength = Strength * FMath::Clamp(UHataFxSettings::Get().Flashes, 0.0f, 1.0f);
	P.Spin = Shape == 0 ? Random.FRandRange(-0.5f, 0.5f) : Random.FRandRange(0.0f, 6.28f);
	P.Floor = 26.0f;                                           // this material reads it as "so far towards the eye"
	Sheets.Add(EHataSheet::Flash, P, Now, Random);
}

void AHataFxDirector::Burst(const FVector& At, float Glare, float Seconds, FLinearColor Colour)
{
	// Rooms differ in brightness by a factor of 600, so a flash is given as what the picture shows of it, one metre away on
	// earth: 1 is white. The exposure of the last frame turns that into candela.
	const float Shown = Exposure(), Candela = Shown > 0.0f ? FMath::Min(Glare * 16.0f / Shown, 60000.0f) : 0.0f;
	FBurst* Free = Algo::MinElementBy(Bursts, &FBurst::Until);
	if (Free)
	{
		*Free = {Free->Light, Now, Now + Seconds, Candela * FMath::Clamp(UHataFxSettings::Get().Flashes, 0.0f, 1.0f)};
		Free->Light->SetWorldLocation(At);
		Free->Light->SetLightColor(Colour);
		Free->Light->SetIntensity(Free->Candela);
		Free->Light->SetVisibility(Free->Candela > 0.0f);
	}
}

UStaticMeshComponent* AHataFxDirector::NewArrow()
{
	const TObjectPtr<UStaticMesh>* Mesh = Library ? Library->Meshes.Find(TEXT("SM_FxArrow")) : nullptr;
	if (!Mesh || Arrows.Num() >= 16)
	{
		return nullptr;
	}
	UStaticMeshComponent* Arrow = NewObject<UStaticMeshComponent>(this);
	Arrow->SetupAttachment(RootComponent);
	Arrow->SetMobility(EComponentMobility::Movable);
	Arrow->SetStaticMesh(*Mesh);
	Arrow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arrow->SetCanEverAffectNavigation(false);
	Arrow->RegisterComponent();
	return Arrow;
}

// ---- Shapes on the ground ----

UMaterialInstanceDynamic* AHataFxDirector::Shape(hata::FighterId Owner, int32 Kind, const FVector& Middle, float Yaw, float HalfLength, float HalfWidth, float Aspect, float Progress, float Locked, FLinearColor Colour, float Strength, float Passed)
{
	const TObjectPtr<UMaterialInterface>* Material = Library ? Library->Materials.Find(TEXT("M_FxGround")) : nullptr;
	if (!Material)
	{
		return nullptr;
	}
	int32 Slot = Grounds.IndexOfByPredicate([&](const FGround& One) { return One.Owner == Owner && !One.bKept; });
	if (Slot == INDEX_NONE)
	{
		Slot = Grounds.IndexOfByPredicate([](const FGround& One) { return One.Owner == hata::kNoFighter; });
	}
	if (Slot == INDEX_NONE)
	{
		// A decal rather than a flat mesh, because fields and paths are not level.
		FGround New;
		New.Decal = NewObject<UDecalComponent>(this);
		New.Decal->SetupAttachment(RootComponent);
		New.Look = UMaterialInstanceDynamic::Create(*Material, this);
		New.Decal->SetDecalMaterial(New.Look);
		New.Decal->SortOrder = 5;
		New.Decal->SetFadeScreenSize(0.0f);
		New.Decal->RegisterComponent();
		Kept.Add(New.Look);
		Slot = Grounds.Add(New);
	}
	FGround& Ground = Grounds[Slot];
	Ground.Owner = Owner;
	Ground.bKept = true;
	Ground.Strength = Strength;
	Ground.Decal->DecalSize = FVector(70.0, HalfWidth, HalfLength);
	Ground.Decal->SetWorldLocationAndRotation(Middle, FRotator(-90.0, Yaw, 0.0));
	Ground.Decal->SetVisibility(true);
	Ground.Decal->MarkRenderStateDirty();
	// The shape belongs on the ground and not on the legs above it: "Bed" says where that is. One that swings with its gun or runs after somebody is measured again on its
	// way, and not for every hand's breadth: the ground goes on beside it.
	if (const FVector4f Lies(FVector3f(Middle), Yaw * 4.0f + HalfLength * 0.01f); !Lies.Equals(Ground.Lies, Kind == 4 || Kind == 5 || Kind == 6 ? 1.0f : 40.0f))
	{
		Ground.Lies = Lies;
		Ground.Look->SetVectorParameterValue(TEXT("Bed"), BedOf(Middle, Yaw, HalfLength, HalfWidth));
	}
	for (const TPair<const TCHAR*, float>& Value : {TPair<const TCHAR*, float>(TEXT("Kind"), float(Kind)), {TEXT("Progress"), Progress}, {TEXT("Aspect"), Aspect}, {TEXT("Locked"), Locked}, {TEXT("Passed"), Passed}, {TEXT("Strength"), Strength}, {TEXT("Width"), HalfWidth / 100.0f}})
	{
		Ground.Look->SetScalarParameterValue(Value.Key, Value.Value);
	}
	// By day the sun lights the powder of a line, at night nothing does, so there it has to shine by itself.
	Ground.Look->SetScalarParameterValue(TEXT("Night"), FMath::GetMappedRangeValueClamped(FVector2f(-9.5f, -4.0f), FVector2f(0.0f, 1.0f), FMath::Log2(FMath::Max(Exposure(), 0.0001f))));
	Ground.Look->SetVectorParameterValue(TEXT("Colour"), Colour);
	return Ground.Look;
}

// ---- The afterimage ----

void AHataFxDirector::GhostOf(const AActor& Body, const FVector& At)
{
	const TObjectPtr<UMaterialInterface>* Material = Library ? Library->Materials.Find(TEXT("M_FxGhost")) : nullptr;
	for (UMeshComponent* Part : Ghost)
	{
		Part->DestroyComponent();
	}
	Ghost.Reset();
	GhostLooks.Reset();
	if (!Material)
	{
		return;
	}
	const auto* Pawn = Cast<AHataFighter>(&Body);
	const FVector Shift = At - (Body.GetActorLocation() - FVector(0.0, 0.0, Pawn ? Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f));
	UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(*Material, this);
	Look->SetVectorParameterValue(TEXT("Colour"), HataPalette::Air);
	Look->SetScalarParameterValue(TEXT("Strength"), 1.0f);
	GhostLooks.Add(Look);
	TInlineComponentArray<UMeshComponent*> Parts(&Body);
	for (UMeshComponent* Part : Parts)
	{
		UMeshComponent* Copy = nullptr;
		if (!Part->IsVisible())
		{
			continue;
		}
		if (USkeletalMeshComponent* Skin = Cast<USkeletalMeshComponent>(Part); Skin && Skin->GetSkeletalMeshAsset())
		{
			UPoseableMeshComponent* Pose = NewObject<UPoseableMeshComponent>(this);
			Pose->SetSkinnedAssetAndUpdate(Skin->GetSkeletalMeshAsset());
			Pose->SetupAttachment(RootComponent);
			Pose->RegisterComponent();
			Pose->CopyPoseFromSkeletalComponent(Skin);
			Copy = Pose;
		}
		else if (const UStaticMeshComponent* Solid = Cast<UStaticMeshComponent>(Part); Solid && Solid->GetStaticMesh())
		{
			UStaticMeshComponent* Same = NewObject<UStaticMeshComponent>(this);
			Same->SetStaticMesh(Solid->GetStaticMesh());
			Same->SetupAttachment(RootComponent);
			Same->RegisterComponent();
			Copy = Same;
		}
		if (!Copy)
		{
			continue;
		}
		Copy->SetWorldTransform(Part->GetComponentTransform());
		Copy->AddWorldOffset(Shift);
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCastShadow(false);
		for (int32 i = 0; i < Copy->GetNumMaterials(); ++i)
		{
			const UMaterialInterface* Under = Part->GetMaterial(i);
			if (USkinnedMeshComponent* Skin = Cast<USkinnedMeshComponent>(Copy); Skin && Under && Under->GetBlendMode() != BLEND_Opaque)
			{
				// Cards of hair would become solid sheets. A lower level can have fewer sections than there are materials.
				const USkinnedAsset* Mesh = Skin->GetSkinnedAsset();
				for (int32 Lod = 0; Mesh && Lod < Mesh->GetLODNum(); ++Lod)
				{
					const TArray<int32>& Slots = Mesh->GetLODInfo(Lod)->LODMaterialMap;
					const int32 Section = Slots.IsEmpty() ? i : Slots.Find(i);
					if (Section != INDEX_NONE) { Skin->ShowMaterialSection(i, Section, false, Lod); }
				}
			}
			Copy->SetMaterial(i, Look);
		}
		Ghost.Add(Copy);
	}
}

// ---- Fires ----

void AHataFxDirector::FindFires()
{
	for (FFire& Fire : Fires)
	{
		if (Fire.bOwnLight && Fire.Light.IsValid())
		{
			Fire.Light->DestroyComponent();
		}
	}
	Fires.Reset();
	TArray<ULocalLightComponent*> Lamps;
	const auto Add = [this](const FVector& At, float Scale)
	{
		const bool bKnown = Fires.ContainsByPredicate([&](const FFire& Other) { return FVector::DistSquared(Other.At, At) < FMath::Square(80.0); });
		if (Fires.Num() < FxMostFires && !bKnown)
		{
			FFire& Fire = Fires.AddDefaulted_GetRef();
			Fire.At = At;
			Fire.Scale = Scale;
			Fire.Seed = Random.GetFraction();
		}
	};
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
		for (const UStaticMeshComponent* Part : Parts)
		{
			if (Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().StartsWith(TEXT("SM_FireBasket")))
			{
				const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
				for (int32 i = 0; i < (Many ? Many->GetInstanceCount() : 1); ++i)
				{
					FTransform Place = Part->GetComponentTransform();
					if (Many)
					{
						Many->GetInstanceTransform(i, Place, true);
					}
					Add(Place.TransformPosition(FVector(0.0, 0.0, 116.0)), float(Place.GetScale3D().X));     // the top of its coals
				}
			}
		}
		TInlineComponentArray<ULocalLightComponent*> Found(*It);
		if (*It != this)
		{
			Lamps.Append(Found);
		}
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)          // after the baskets, so that a tag beside one changes nothing
	{
		if (It->ActorHasTag(TEXT("HataFire")) || It->GetClass()->GetName() == TEXT("HataRoomFire"))
		{
			Add(It->GetActorLocation(), float(It->GetActorScale3D().X));
		}
	}
	for (int32 i = 0; i < Fires.Num(); ++i)
	{
		// Where a level has built a fire itself, only embers, smoke and sound are added to it. A lamp alone gets flames.
		FFire& Fire = Fires[i];
		ULocalLightComponent** Near = Lamps.FindByPredicate([&](const ULocalLightComponent* Lamp) { return FVector::DistSquared(Lamp->GetComponentLocation(), Fire.At) < FMath::Square(150.0); });
		Fire.bOwnLight = !Near;
		const bool bHasFlames = Near && (*Near)->GetOwner() && (*Near)->GetOwner()->FindComponentByClass<UStaticMeshComponent>();
		for (int32 k = 0; k < FxFlamesEach; ++k)
		{
			FHataSheets::FNumbers N(InPlace, 0.0f);
			const float Turn = 6.283f * (k + Fire.Seed) / FxFlamesEach, Out = k == 0 ? 0.0f : 9.0f * Fire.Scale, Tall = k == 0 ? 1.0f : 0.72f;
			N[0] = float(Fire.At.X) + Out * FMath::Cos(Turn); N[1] = float(Fire.At.Y) + Out * FMath::Sin(Turn); N[2] = float(Fire.At.Z) - 8.0f * Fire.Scale;
			N[8] = 44.0f * Fire.Scale * (k == 0 ? 1.15f : 0.9f); N[9] = 86.0f * Fire.Scale * Tall; N[15] = bHasFlames ? 0.0f : 1.0f; N[16] = FMath::Frac(Fire.Seed + 0.27f * k);
			Sheets.Put(EHataSheet::Flame, i * FxFlamesEach + k, N);
		}
		if (!Near && Library)
		{
			UPointLightComponent* Own = NewObject<UPointLightComponent>(this);
			Own->SetupAttachment(RootComponent);
			Own->SetMobility(EComponentMobility::Movable);
			Own->IntensityUnits = ELightUnits::Candelas;
			Own->SetLightColor(FLinearColor(1.0f, 0.50f, 0.20f));
			Own->SetAttenuationRadius(1100.0f * Fire.Scale);
			Own->SetSourceRadius(14.0f * Fire.Scale);
			Own->SetCastShadows(false);                        // one shadowed fire among seven bodies cost 10 ms: it draws each of them up to six more times
			Own->SetWorldLocation(Fire.At + FVector(0.0, 0.0, 34.0 * Fire.Scale));
			Own->RegisterComponent();
			Fire.Light = Own;
			Fire.Base = FxFireCandela * FMath::Square(Fire.Scale);
			Own->SetIntensity(Fire.Base);
		}
	}
	for (int32 Slot = Fires.Num() * FxFlamesEach; Slot < Sheets.Capacity(EHataSheet::Flame); ++Slot)
	{
		Sheets.Put(EHataSheet::Flame, Slot, FHataSheets::FNumbers(InPlace, 0.0f));
	}
}

// ---- What the player's hands and eyes feel ----

UHataFxCamera* AHataFxDirector::Camera()
{
	APlayerController* Eyes = Controller();
	APlayerCameraManager* Manager = Eyes ? Eyes->PlayerCameraManager.Get() : nullptr;
	if (Manager && (!CameraFx || Manager->FindCameraModifierByClass(UHataFxCamera::StaticClass()) != CameraFx))
	{
		CameraFx = Cast<UHataFxCamera>(Manager->AddNewCameraModifier(UHataFxCamera::StaticClass()));
	}
	return CameraFx;
}

void AHataFxDirector::Shake(const FVector& Way, float Cm, float Degrees, float Zoom, float Seconds)
{
	if (UHataFxCamera* Fx = Camera())
	{
		Fx->Kick({Way.GetSafeNormal() * Cm, Degrees, Zoom, Seconds});
	}
}

void AHataFxDirector::Hurt(float Strength)
{
	if (UHataFxCamera* Fx = Camera())
	{
		Fx->Hurt(Strength);
	}
}

void AHataFxDirector::Rumble(float Heavy, float Light, float Seconds)
{
	const float Share = FMath::Clamp(UHataFxSettings::Get().Rumble, 0.0f, 1.0f);
	APlayerController* Hands = Controller();
	if (Hands && Share > 0.0f && Seconds > 0.0f)
	{
		if (Heavy > 0.0f)
		{
			Hands->PlayDynamicForceFeedback(FMath::Min(Heavy, 1.0f) * Share, Seconds, true, false, true, false);
		}
		if (Light > 0.0f)
		{
			Hands->PlayDynamicForceFeedback(FMath::Min(Light, 1.0f) * Share, Seconds, false, true, false, true);
		}
	}
}
