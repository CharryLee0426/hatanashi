#include "HataFighter.h"
#include "HataBodies.h"
#include "HataFighterVisual.h"
#include "Hatanashi.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* const SwordMesh = TEXT("SM_Katana_A");
	USkeletalMeshComponent* SkinOf(const UHataFighterVisual& Visual)
	{
		TArray<USceneComponent*> Parts;
		Visual.GetChildrenComponents(false, Parts);
		USceneComponent** Skin = Parts.FindByPredicate([](const USceneComponent* Part) { return Part->IsA<USkeletalMeshComponent>(); });
		return Skin ? Cast<USkeletalMeshComponent>(*Skin) : nullptr;
	}

	const FVector AcrossHisKnees(34.0, 0.0, 47.0);               // of somebody who sits: from the ground between his feet

	UStaticMesh* CarriedMesh(const FString& Name)
	{
		for (const TCHAR* Folder : {TEXT("Props"), TEXT("Environment"), TEXT("Maps/Kit/Meshes")})
		{
			const FString Package = FString::Printf(TEXT("/Game/Hata/%s/%s"), Folder, *Name);
			if (FPackageName::DoesPackageExist(Package)) { return LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + Name)); }
		}
		return nullptr;
	}
}

AHataFighter::AHataFighter()
{
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;      // the arena puts everybody where he belongs
	GetCapsuleComponent()->InitCapsuleSize(40.0f, static_cast<float>(HalfHeight));
	Visual = CreateDefaultSubobject<UHataFighterVisual>(TEXT("Visual"));
	Visual->SetupAttachment(RootComponent);
	Visual->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));     // the visual's origin is on the ground

	bUseControllerRotationPitch = bUseControllerRotationYaw = bUseControllerRotationRoll = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bAutoActivate = false;
	Movement->PrimaryComponentTick.bStartWithTickEnabled = false;
	Movement->GravityScale = 0.0f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cylinder = CylinderMesh.Object;
	Cube = CubeMesh.Object;
}

void AHataFighter::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->SetComponentTickEnabled(false);
	// The arena sweeps the world itself. The capsule only stays in place for overlap queries of others.
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Capsule->SetGenerateOverlapEvents(false);
}

void AHataFighter::BreakMask()
{
	Visual->BreakMask();
}

void AHataFighter::Speak(bool bNow)
{
	Visual->Speak(bNow);
}

void AHataFighter::StandInTheWay(bool bOn)
{
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bOn ? ECR_Block : ECR_Overlap);
}

UStaticMeshComponent* AHataFighter::AddStandIn(const FVector& Where, const FVector& Scale, UStaticMesh* Mesh)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(Mesh);
	Part->SetupAttachment(Visual);
	Part->SetRelativeLocation(Where);
	Part->SetRelativeScale3D(Scale);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->RegisterComponent();
	StandIn.Add(Part);
	return Part;
}

void AHataFighter::Appear(const FString& InDefId, const FText& InName, float RadiusMetres, hata::Rank Rank)
{
	DefId = InDefId;
	DisplayName = InName;
	GetCapsuleComponent()->SetCapsuleSize(RadiusMetres * 100.0f, static_cast<float>(HalfHeight));
	for (UStaticMeshComponent* Part : Sheathed) { Part->DestroyComponent(); }
	for (USceneComponent* Part : Carried) { Part->DestroyComponent(); }
	Sheathed.Reset();
	Carried.Reset();
	Visual->Setup(DefId, Rank);
	if (const FHataBody* Row = DefId.StartsWith(TEXT("player")) ? &HataBodies::Hero(Rank) : HataBodies::Find(DefId))
	{
		TakeAlong(*Row);
	}

	TArray<USceneComponent*> Parts;
	Visual->GetChildrenComponents(true, Parts);
	bool bHasBody = false;
	for (USceneComponent* Part : Parts)
	{
		if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Part))
		{
			bHasBody |= !StandIn.Contains(Primitive);
		}
	}
	for (UStaticMeshComponent* Part : StandIn)
	{
		Part->DestroyComponent();
	}
	StandIn.Reset();
	StandInColour = nullptr;
	if (!bHasBody && Cylinder && Cube)
	{
		const double Width = RadiusMetres * 1.7;
		AddStandIn(FVector(0.0, 0.0, 85.0), FVector(Width, Width, 1.7), Cylinder);
		AddStandIn(FVector(RadiusMetres * 90.0, 0.0, 150.0), FVector(0.25, 0.35, 0.12), Cube);
		AddStandIn(FVector(90.0, 28.0, 110.0), FVector(1.6, 0.05, 0.05), Cube);
		StandInColour = UMaterialInstanceDynamic::Create(StandIn[0]->GetMaterial(0), this);
		StandIn[0]->SetMaterial(0, StandInColour);
	}
}

UStaticMeshComponent* AHataFighter::AddCarried(UStaticMesh* Mesh, USceneComponent* On, FName Bone, const FTransform& At)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(On, Bone);
	Part->SetRelativeTransform(At);
	Part->RegisterComponent();
	return Part;
}

void AHataFighter::Carry(const FHataCarried& One)
{
	UStaticMesh* Mesh = CarriedMesh(One.Mesh);
	UE_CLOG(!Mesh, LogHata, Warning, TEXT("%s: the mesh %s is missing"), *DefId, *One.Mesh);
	if (!Mesh)
	{
		return;
	}
	USceneComponent* On = Visual;
	FTransform At = One.At;
	const FName Bone = One.Bone.IsEmpty() ? NAME_None : FName(*One.Bone);
	if (USkeletalMeshComponent* Skin = Bone.IsNone() ? nullptr : SkinOf(*Visual); Skin && Skin->GetSkeletalMeshAsset() && Skin->GetBoneIndex(Bone) != INDEX_NONE)
	{
		const FReferenceSkeleton& Bones = Skin->GetSkeletalMeshAsset()->GetRefSkeleton();
		FTransform Upright = FTransform::Identity;
		for (int32 i = Skin->GetBoneIndex(Bone); i != INDEX_NONE; i = Bones.GetParentIndex(i)) { Upright *= Bones.GetRefBonePose()[i]; }
		At = At.GetRelativeTransform(Skin->GetRelativeTransform()).GetRelativeTransform(Upright);
		On = Skin;
	}
	UStaticMeshComponent* Part = AddCarried(Mesh, On, On == Visual ? NAME_None : Bone, At);
	Carried.Add(Part);
	UMaterialInterface* Cloth = One.Cloth.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *One.Cloth);
	UE_CLOG(!Cloth && !One.Cloth.IsEmpty(), LogHata, Warning, TEXT("%s: the cloth %s is missing"), *DefId, *One.Cloth);
	for (int32 Slot = 0; Cloth && Slot < Part->GetNumMaterials(); ++Slot)
	{
		const UMaterialInterface* Has = Part->GetMaterial(Slot);
		if (Has && Has->GetName().Contains(TEXT("Cloth"))) { Part->SetMaterial(Slot, Cloth); }
	}
	if (One.Lumens > 0.0f)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
		Light->SetupAttachment(Part);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeLocation(One.LightAt);
		Light->IntensityUnits = ELightUnits::Lumens;
		Light->Intensity = One.Lumens;
		Light->bUseTemperature = true;
		Light->Temperature = 1950.0f;
		Light->AttenuationRadius = 500.0f;
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		Carried.Add(Light);
	}
}

void AHataFighter::TakeAlong(const FHataBody& Row)
{
	USkeletalMeshComponent* Skin = SkinOf(*Visual);
	UStaticMesh* Sword = Skin && !Row.Sheaths.IsEmpty() ? CarriedMesh(SwordMesh) : nullptr;
	for (int32 i = 0; Sword && i < Row.Sheaths.Num(); ++i)
	{
		Sheathed.Add(AddCarried(Sword, Skin, TEXT("pelvis"), Row.Sheaths[i]));
		Sheathed.Last()->SetHiddenInGame(true);
	}
	for (const FHataCarried& One : Row.Carries) { Carry(One); }
}

FString AHataFighter::GiveAway(const std::string& Line, AHataFighter& To)
{
	const FHataBody* Row = HataBodies::Find(DefId);
	const FHataCarried* Gift = Row ? Row->Carries.FindByPredicate([&Line](const FHataCarried& One) { return !One.GivenOn.empty() && One.GivenOn == Line; }) : nullptr;
	const int32 Mine = Gift ? Carried.IndexOfByPredicate([Gift](const USceneComponent* Part)
	{
		const UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Part);
		return Piece && Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetName() == Gift->Mesh;
	}) : INDEX_NONE;
	if (Mine == INDEX_NONE)
	{
		return FString();
	}
	Carried[Mine]->DestroyComponent();
	Carried.RemoveAt(Mine);
	if (!To.Visual->Holds(Gift->Mesh)) { To.Carry(*Gift); }
	return Gift->Mesh;
}

// The ones in his hands are hidden in the game and not made invisible: whoever puts them there on every frame decides that.
bool AHataFighter::Sheathe(bool bOn)
{
	if (Sheathed.IsEmpty())
	{
		return Visual->Rests(bOn, bOn);                      // the player does it himself, HataFighterRest.cpp; whoever has no sheath either has none
	}
	TArray<USceneComponent*> Parts;
	Visual->GetChildrenComponents(true, Parts);
	for (USceneComponent* Part : Parts)
	{
		UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Part);
		if (Piece && Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetName() == SwordMesh) { Piece->SetHiddenInGame(Sheathed.Contains(Piece) != bOn); }
	}
	return true;
}

void AHataFighter::BareHead()
{
	TArray<USceneComponent*> Parts;
	Visual->GetChildrenComponents(true, Parts);
	for (USceneComponent* Part : Parts)
	{
		const UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Part);
		if (Piece && Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetName().Contains(TEXT("Hat_"))) { Part->SetHiddenInGame(true); }
	}
}

void AHataFighter::PutDown(bool bOn, bool bAcross)
{
	if (Across) { Across->DestroyComponent(); }
	Across = nullptr;
	TArray<USceneComponent*> Parts;
	Visual->GetChildrenComponents(true, Parts);
	UStaticMeshComponent* Longest = nullptr;
	const auto LongIs = [](const UStaticMeshComponent* Piece) { return Piece->GetStaticMesh()->GetBounds().BoxExtent.GetMax(); };
	for (USceneComponent* Part : Parts)
	{
		UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Part);
		if (!Piece || !Piece->GetStaticMesh() || Sheathed.Contains(Piece)) { continue; }
		const bool bHeld = Piece->GetAttachSocketName().ToString().StartsWith(TEXT("hand_"));
		if (bHeld) { Piece->SetHiddenInGame(bOn); }
		if (bHeld && Piece->IsVisible() && (!Longest || LongIs(Piece) > LongIs(Longest))) { Longest = Piece; }
	}
	for (USceneComponent* Part : Carried) { Part->SetHiddenInGame(bOn); }
	if (bOn && bAcross && Longest)
	{
		const FBox Box = Longest->GetStaticMesh()->GetBoundingBox();
		const FVector Size = Box.GetSize();
		const FRotator Lies = Size.X >= Size.Y && Size.X >= Size.Z ? FRotator(0.0, 90.0, 0.0) : Size.Y >= Size.Z ? FRotator::ZeroRotator : FRotator(0.0, 0.0, 90.0);
		Across = AddCarried(Longest->GetStaticMesh(), Visual, NAME_None, FTransform(Lies, FVector(AcrossHisKnees.X, 0.0, AcrossHisKnees.Z) - Lies.RotateVector(Box.GetCenter())));
	}
}

void AHataFighter::Place(const FVector& InFeet, double Yaw, const FVector& Velocity)
{
	SetActorLocationAndRotation(InFeet + FVector(0.0, 0.0, HalfHeight), FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->Velocity = Velocity;                 // read by GetVelocity(), nothing moves by it
}

void AHataFighter::Show(const hata::Fighter& Fighter, const FString& MechanicState, float Alpha)
{
	Visual->Present(Fighter, MechanicState, Alpha);
	if (StandIn.IsEmpty())
	{
		return;
	}
	const hata::MoveDef* Move = Fighter.moveIndex >= 0 ? &Fighter.def.moves[static_cast<size_t>(Fighter.moveIndex)] : nullptr;
	FLinearColor Colour = Fighter.team == hata::Team::Player ? FLinearColor(0.12f, 0.16f, 0.35f) : FLinearColor(0.35f, 0.3f, 0.25f);
	double Reach = 110.0, Tilt = 0.0;
	switch (Fighter.phase)
	{
		case hata::Phase::Startup:
			Colour = !Move ? Colour : Move->telegraph == hata::Telegraph::Unparryable ? FLinearColor(0.9f, 0.1f, 0.05f) : Move->telegraph == hata::Telegraph::Undodgeable ? FLinearColor(0.5f, 0.1f, 0.9f)
				: Move->telegraph == hata::Telegraph::Charge ? FLinearColor(1.0f, 0.45f, 0.05f) : FLinearColor(0.9f, 0.75f, 0.2f);
			Reach = 40.0;
			break;
		case hata::Phase::Active: Reach = Move ? FMath::Min(Move->range, 4.0f) * 60.0 : Reach; Colour = FLinearColor(1.0f, 1.0f, 1.0f); break;
		case hata::Phase::Dodge: Tilt = 35.0; break;
		case hata::Phase::Guard: Colour = FLinearColor(0.2f, 0.5f, 0.6f); break;
		case hata::Phase::Stagger: Tilt = -20.0; break;
		case hata::Phase::Broken: Tilt = -35.0; Colour = FLinearColor(0.1f, 0.8f, 0.8f); break;
		case hata::Phase::Held: Tilt = -10.0; break;
		case hata::Phase::Down: case hata::Phase::Dead: Tilt = -88.0; break;
		case hata::Phase::Idle: case hata::Phase::Recovery: case hata::Phase::Brace: break;
	}
	Visual->SetRelativeRotation(FRotator(-Tilt, 0.0, 0.0));
	StandIn[2]->SetRelativeLocation(FVector(Reach, 28.0, 110.0));
	if (StandInColour)
	{
		StandInColour->SetVectorParameterValue(TEXT("Color"), Colour);
	}
}
