#include "HataFxSheets.h"
#include "HataFxLibrary.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	struct FHataSheetKind { const TCHAR* Material; int32 Count; int32 SortPriority; };
	constexpr FHataSheetKind FxSheetKinds[] = {
		{TEXT("M_FxSpark"), 512, 3}, {TEXT("M_FxPuff"), 256, 0}, {TEXT("M_FxDebris"), 320, 0}, {TEXT("M_FxTrail"), 384, 2},
		{TEXT("M_FxFlash"), 48, 4}, {TEXT("M_FxFlame"), 112, 1}, {TEXT("M_FxMark"), 16, 20},
		{TEXT("M_FxSmoke"), FHataSheets::SmokePlaces, -1}, {TEXT("M_FxFlash"), 48, 5}};       // smoke lies behind the marks; the lines on the ground lie under it
	static_assert(UE_ARRAY_COUNT(FxSheetKinds) == static_cast<int32>(EHataSheet::Count));
}

void FHataSheets::Create(AActor* Owner, const UHataFxLibrary& Library)
{
	const TObjectPtr<UStaticMesh>* Quad = Library.Meshes.Find(TEXT("SM_FxQuad"));
	for (int32 i = 0; i < UE_ARRAY_COUNT(FxSheetKinds); ++i)
	{
		const TObjectPtr<UMaterialInterface>* Material = Library.Materials.Find(FxSheetKinds[i].Material);
		if (!Quad || !Material)
		{
			continue;
		}
		UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(Owner, FName(FxSheetKinds[i].Material + 2, i + 1));       // two sheets share a material
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(*Quad);
		Mesh->SetMaterial(0, *Material);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->bAffectDynamicIndirectLighting = false;
		Mesh->bAffectDistanceFieldLighting = false;
		Mesh->bVisibleInRayTracing = false;
		Mesh->bReceivesDecals = false;
		Mesh->TranslucencySortPriority = FxSheetKinds[i].SortPriority;
		Mesh->SetNumCustomDataFloats(Numbers);
		Mesh->SetupAttachment(Owner->GetRootComponent());
		Mesh->RegisterComponent();
		TArray<FTransform> Places;
		Places.Init(FTransform::Identity, FxSheetKinds[i].Count);
		Mesh->AddInstances(Places, false, false, false);          // all numbers are 0: a life of 0 seconds draws nothing
		Meshes[i] = Mesh;
	}
}

int32 FHataSheets::Capacity(EHataSheet Sheet) const { return FxSheetKinds[static_cast<int32>(Sheet)].Count; }

void FHataSheets::Show(bool bVisible)
{
	for (UInstancedStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh)
		{
			Mesh->SetVisibility(bVisible);
		}
	}
}

void FHataSheets::Put(EHataSheet Sheet, int32 Slot, const FNumbers& Values)
{
	if (UInstancedStaticMeshComponent* Mesh = Meshes[static_cast<int32>(Sheet)])
	{
		Mesh->SetCustomData(Slot, MakeArrayView(Values.GetData(), Numbers), false);
		++Writes;
	}
}

void FHataSheets::Write(EHataSheet Sheet, const FNumbers& Values)
{
	int32& Slot = Next[static_cast<int32>(Sheet)];
	Put(Sheet, Slot, Values);
	Slot = (Slot + 1) % Capacity(Sheet);
}

void FHataSheets::Add(EHataSheet Sheet, const FHataParticle& P, float Now, FRandomStream& Random)
{
	const float Values[Numbers] = {
		float(P.At.X), float(P.At.Y), float(P.At.Z), Now + P.Delay, float(P.Velocity.X), float(P.Velocity.Y), float(P.Velocity.Z), P.Life,
		P.Size0, P.Size1, P.Gravity, P.Drag, P.Colour.R, P.Colour.G, P.Colour.B, P.Strength, Random.GetFraction(), P.Shape, P.Spin, P.Floor};
	FNumbers Packed;
	FMemory::Memcpy(Packed.GetData(), Values, sizeof(Values));
	TArray<float>& Ends = Until[static_cast<int32>(Sheet)];
	Ends.SetNumZeroed(Capacity(Sheet));
	float& End = Ends[Next[static_cast<int32>(Sheet)]];
	Cut[static_cast<int32>(Sheet)] += End > Now;
	End = Now + P.Delay + 0.8f * P.Life;
	Write(Sheet, Packed);
}

void FHataSheets::Strip(const FVector& Foot0, const FVector& Tip0, float Time0, const FVector& Foot1, const FVector& Tip1, float Time1, float Life, float Strength, FLinearColor Colour, bool bThin)
{
	const float Values[Numbers] = {
		float(Foot0.X), float(Foot0.Y), float(Foot0.Z), float(Tip0.X), float(Tip0.Y), float(Tip0.Z), float(Foot1.X), float(Foot1.Y), float(Foot1.Z),
		float(Tip1.X), float(Tip1.Y), float(Tip1.Z), Time0, Time1, Life, Strength, Colour.R, Colour.G, Colour.B, bThin ? 1.0f : 0.0f};
	FNumbers Packed;
	FMemory::Memcpy(Packed.GetData(), Values, sizeof(Values));
	Write(EHataSheet::Trail, Packed);
}
