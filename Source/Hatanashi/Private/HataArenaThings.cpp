#include "HataArenaThings.h"
#include "HataData.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"

const FName FHataArenaThings::CoverTag(TEXT("HataCover"));

namespace
{
	constexpr double OnTheMarker = 40.0;                    // how far the middle of a map's own mesh may lie beside its marker, in cm
	constexpr double SamePlace = 5.0;                       // a marker and the thing that the core has for it

	bool StandsInTheRoom(const hata::Prop& Prop)
	{
		return Prop.def.carrier == hata::kNoFighter && (Prop.def.kind == hata::PropKind::Cover || Prop.def.kind == hata::PropKind::Rack || Prop.def.kind == hata::PropKind::Stake || Prop.def.kind == hata::PropKind::Keg);
	}
}

void FHataArenaThings::ReadLooks()
{
	hata::JsonValue Json;
	const hata::Result Read = HataData::Read(TEXT("combat/things.json"), Json);
	const hata::JsonValue* Rows = Read.ok ? Json.Find("things") : nullptr;
	if (!Rows)
	{
		UE_LOG(LogHata, Error, TEXT("The looks of the things are missing: %s"), *HataUnits::ToText(Read.error));
		return;
	}
	const auto Text = [](const hata::JsonValue& Row, const char* Key) { const hata::JsonValue* Found = Row.Find(Key); return Found ? HataUnits::ToText(Found->string) : FString(); };
	for (const hata::JsonValue& Row : Rows->array)
	{
		const hata::JsonValue* Turn = Row.Find("turn");
		FLook& Look = Looks.Add(*Text(Row, "tag"), {Text(Row, "mesh"), Text(Row, "broken"), Turn ? Turn->number : 0.0, {}});
		const hata::JsonValue* Hangs = Row.Find("hangs");
		for (const hata::JsonValue& One : Hangs ? Hangs->array : std::vector<hata::JsonValue>()) { Look.Hangs.Add(HataUnits::ToText(One.string)); }
	}
}

UStaticMesh* FHataArenaThings::Find(const FString& Name)
{
	if (Name.IsEmpty())
	{
		return nullptr;
	}
	if (const TStrongObjectPtr<UStaticMesh>* Known = Meshes.Find(Name))
	{
		return Known->Get();
	}
	UStaticMesh* Mesh = nullptr;
	for (const TCHAR* Folder : {TEXT("/Game/Hata/Maps/Kit/Meshes"), TEXT("/Game/Hata/Props"), TEXT("/Game/Hata/Environment")})
	{
		const FString Package = FString(Folder) / Name;
		if (!Mesh && FPackageName::DoesPackageExist(Package))
		{
			Mesh = LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + Name));
		}
	}
	Meshes.Add(Name, TStrongObjectPtr<UStaticMesh>(Mesh));
	return Mesh;
}

void FHataArenaThings::Begin(AActor& InOwner, TArray<FPlace> InPlaces)
{
	Owner = &InOwner;
	Places = MoveTemp(InPlaces);
	if (Places.IsEmpty())
	{
		return;
	}
	ReadLooks();
	for (const FPlace& Place : Places)
	{
		if (const FLook* Look = Looks.Find(Place.Tag))
		{
			Find(Look->Mesh);
			Find(Look->Broken);
			for (const FString& One : Look->Hangs) { Find(One); }
		}
	}
	for (TActorIterator<AActor> It(InOwner.GetWorld()); It; ++It)
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part->ComponentHasTag(CoverTag)) { Shapes.Add(Part); }
		}
	}
}

UStaticMesh* FHataArenaThings::Hangs(FName Tag, int32 Order)
{
	const FLook* Look = Looks.Find(Tag);
	return Look && Look->Hangs.IsValidIndex(Order) ? Find(Look->Hangs[Order]) : nullptr;
}

void FHataArenaThings::LeaveOut(FCollisionQueryParams& Params) const
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Shape : Shapes)
	{
		if (Shape.IsValid()) { Params.AddIgnoredComponent(Shape.Get()); }
	}
}

bool FHataArenaThings::FindInMap(FStanding& Thing, double Within) const
{
	const FVector At = Thing.Where.GetLocation();
	double Nearest = Within;
	for (const TWeakObjectPtr<UPrimitiveComponent>& Shape : Shapes)
	{
		UPrimitiveComponent* Part = Shape.Get();
		if (!Part || Part->GetOwner() == Owner)
		{
			continue;
		}
		const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
		for (int32 i = 0; i < (Many ? Many->GetInstanceCount() : 1); ++i)
		{
			FTransform Where = Part->GetComponentTransform();
			if (Many) { Many->GetInstanceTransform(i, Where, true); }
			const double Distance = FVector::Dist2D(Where.GetLocation(), At);
			if (Distance < Nearest)
			{
				Nearest = Distance;
				Thing.Shape = Part;
				Thing.Instance = Many ? i : INDEX_NONE;
				Thing.Where = Where;
			}
		}
	}
	return Thing.Shape.IsValid();
}

UStaticMeshComponent* FHataArenaThings::PutUp(UStaticMesh* Mesh, const FTransform& Where, bool bSolid)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner.Get());
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(Mesh);
	Part->SetWorldTransform(Where);
	if (bSolid)
	{
		Part->SetCollisionProfileName(TEXT("BlockAll"));
		Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Part->ComponentTags.Add(CoverTag);
	}
	else
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Part->RegisterComponent();
	return Part;
}

void FHataArenaThings::TakeDown(FStanding& Thing)
{
	UPrimitiveComponent* Part = Thing.Shape.Get();
	if (UInstancedStaticMeshComponent* Many = Thing.Instance == INDEX_NONE ? nullptr : Cast<UInstancedStaticMeshComponent>(Part))
	{
		// The other copies keep their numbers, so this one is not removed but sunk.
		Many->UpdateInstanceTransform(Thing.Instance, FTransform(FQuat::Identity, Thing.Where.GetLocation() - FVector(0.0, 0.0, 20000.0), FVector(0.01)), true, true, true);
	}
	else if (Part && Thing.bOwn)
	{
		Shapes.Remove(Part);
		Part->DestroyComponent();
	}
	else if (Part)
	{
		Part->SetVisibility(false, true);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	const FLook* Look = Looks.Find(Thing.Tag);
	if (UStaticMesh* Pieces = Look ? Find(Look->Broken) : nullptr)
	{
		PutUp(Pieces, Thing.Where, false);
	}
}

void FHataArenaThings::Stand(FStanding& Thing, FVector At, double Radius)
{
	double Yaw = 0.0;
	for (const FPlace& Place : Places)
	{
		if (Place.Tag == Thing.Tag && FVector::Dist2D(Place.At, At) < SamePlace) { At = Place.At; Yaw = Place.Yaw; }
	}
	const FLook* Look = Looks.Find(Thing.Tag);
	Thing.Where = FTransform(FRotator(0.0, Yaw + (Look ? Look->Turn : 0.0), 0.0), At);
	if (FindInMap(Thing, FMath::Max(OnTheMarker, Radius * 50.0)))
	{
		return;
	}
	UStaticMesh* Mesh = Look ? Find(Look->Mesh) : nullptr;
	FTransform Where = Thing.Where;
	if (!Mesh)
	{
		// Nothing is drawn for it yet: a plain drum of the size that counts.
		Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		const double High = Radius < 0.5 ? 0.7 : 1.7;
		Where = FTransform(FRotator(0.0, Yaw, 0.0), At + FVector(0.0, 0.0, High * 50.0), FVector(Radius * 2.0, Radius * 2.0, High));
	}
	Thing.Shape = PutUp(Mesh, Where, true);
	Thing.bOwn = true;
	Shapes.Add(Thing.Shape);
}

void FHataArenaThings::Expect(FName Tag)
{
	for (const FPlace& Place : Places)
	{
		if (Place.Tag == Tag)
		{
			FStanding& Thing = Expected.AddDefaulted_GetRef();
			Thing.Tag = Tag;
			Stand(Thing, Place.At, Place.Radius / HataUnits::CmPerMetre);
		}
	}
}

bool FHataArenaThings::Follow(const hata::CombatWorld& World, double FloorZ)
{
	if (!Owner.IsValid())
	{
		return false;
	}
	bool bChanged = false;
	for (auto It = Standing.CreateIterator(); It; ++It)
	{
		if (!World.FindProp(It.Key()))
		{
			TakeDown(It.Value());
			It.RemoveCurrent();
			bChanged = true;
		}
	}
	for (const hata::Prop& Prop : World.Props())
	{
		if (!StandsInTheRoom(Prop) || Standing.Contains(Prop.id))
		{
			continue;
		}
		const FName Tag = *HataUnits::ToText(Prop.def.tag);
		const FVector At = HataUnits::ToWorld(Prop.position, FloorZ);
		const int32 Known = Expected.IndexOfByPredicate([&](const FStanding& One) { return One.Tag == Tag && FVector::Dist2D(One.Where.GetLocation(), At) < OnTheMarker; });
		if (Known != INDEX_NONE)
		{
			Standing.Add(Prop.id, Expected[Known]);
			Expected.RemoveAt(Known);
			continue;                                       // it has stood in everybody's way from the beginning
		}
		FStanding& Thing = Standing.Add(Prop.id);
		Thing.Tag = Tag;
		Stand(Thing, At, Prop.def.radius);
		bChanged = true;
	}
	for (FStanding& Thing : Expected)
	{
		if (World.Now() > 0 && Thing.bOwn && Thing.Shape.IsValid())
		{
			Shapes.Remove(Thing.Shape);
			Thing.Shape->DestroyComponent();
			bChanged = true;
		}
	}
	if (World.Now() > 0) { Expected.Reset(); }
	return bChanged;
}
