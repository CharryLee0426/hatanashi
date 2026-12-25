#include "HataRoomKit.h"
#include "Hatanashi.h"
#include "Components/PrimitiveComponent.h"
#include "Components/ShapeComponent.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshResources.h"

DEFINE_LOG_CATEGORY_STATIC(LogHataRoom, Log, All);

namespace
{
	UWorld* WorldOf(const UObject* Context)
	{
		return GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	}

	FCollisionQueryParams Query()
	{
		return FCollisionQueryParams(SCENE_QUERY_STAT(HataRoom), false);
	}

	// Blocked by what blocks a character, except by other characters.
	FCollisionResponseParams Room()
	{
		FCollisionResponseParams Response(ECR_Block);
		Response.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
		return Response;
	}

	bool Sweep(const UWorld* World, FHitResult& Hit, const FVector& From, const FVector& To, const FCollisionShape& Shape)
	{
		return World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, Shape, Query(), Room());
	}

	bool Trace(const UWorld* World, FHitResult& Hit, const FVector& From, const FVector& To)
	{
		return World->LineTraceSingleByChannel(Hit, From, To, ECC_Pawn, Query(), Room());
	}
}

void UHataRoomKit::CheapenMesh(UStaticMesh* Mesh)
{
#if WITH_EDITOR
	if (Mesh && Mesh->GetNumSourceModels() > 0)
	{
		FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings();
		Nanite.bEnabled = false;
		Mesh->SetNaniteSettings(Nanite);
		Mesh->GetSourceModel(0).BuildSettings.DistanceFieldResolutionScale = 0.0f;
	}
#endif
}

bool UHataRoomKit::FinishMesh(UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials, bool bNanite, bool bWalkable, float DistanceFieldScale, float BoundsExtraCm)
{
#if WITH_EDITOR
	if (!Mesh || Mesh->GetStaticMaterials().Num() != Materials.Num())
	{
		UE_LOG(LogHataRoom, Error, TEXT("%s does not have %d material slots"), *GetNameSafe(Mesh), Materials.Num());
		return false;
	}
	Mesh->PreEditChange(nullptr);
	for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
	{
		Mesh->GetStaticMaterials()[Slot].MaterialInterface = Materials[Slot];
	}
	FMeshBuildSettings& Build = Mesh->GetSourceModel(0).BuildSettings;
	Build.bRecomputeNormals = false;
	Build.bGenerateLightmapUVs = false;
	Build.bUseFullPrecisionUVs = true;
	Build.DistanceFieldResolutionScale = DistanceFieldScale;
	Mesh->SetPositiveBoundsExtension(FVector(BoundsExtraCm));
	Mesh->SetNegativeBoundsExtension(FVector(BoundsExtraCm));
	FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings();
	Nanite.bEnabled = bNanite;
	Nanite.FallbackTarget = ENaniteFallbackTarget::PercentTriangles;
	Nanite.FallbackPercentTriangles = 1.0f;
	Mesh->SetNaniteSettings(Nanite);
	if (!Mesh->GetBodySetup())
	{
		Mesh->CreateBodySetup();
	}
	Mesh->GetBodySetup()->CollisionTraceFlag = bWalkable ? CTF_UseComplexAsSimple : CTF_UseSimpleAsComplex;
	Mesh->GetBodySetup()->InvalidatePhysicsData();
	Mesh->PostEditChange();
	Mesh->GetBodySetup()->CreatePhysicsMeshes();
	Mesh->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

FLinearColor UHataRoomKit::LargestColour(UStaticMesh* Mesh)
{
	FLinearColor Largest(0.0f, 0.0f, 0.0f, 0.0f);
	if (Mesh && Mesh->GetRenderData() && !Mesh->GetRenderData()->LODResources.IsEmpty())
	{
		const FColorVertexBuffer& Colours = Mesh->GetRenderData()->LODResources[0].VertexBuffers.ColorVertexBuffer;
		for (uint32 Index = 0; Index < Colours.GetNumVertices(); ++Index)
		{
			const FColor Colour = Colours.VertexColor(Index);
			Largest.R = FMath::Max(Largest.R, Colour.R / 255.0f);
			Largest.G = FMath::Max(Largest.G, Colour.G / 255.0f);
			Largest.B = FMath::Max(Largest.B, Colour.B / 255.0f);
			Largest.A = FMath::Max(Largest.A, Colour.A / 255.0f);
		}
	}
	return Largest;
}

bool UHataRoomKit::SetNanite(UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials, bool bNanite, bool bPreserveArea, float FallbackShare)
{
#if WITH_EDITOR
	if (!Mesh || Mesh->GetStaticMaterials().Num() != Materials.Num())
	{
		UE_LOG(LogHataRoom, Error, TEXT("%s does not have %d material slots"), *GetNameSafe(Mesh), Materials.Num());
		return false;
	}
	FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings();
	Nanite.bEnabled = bNanite;
	Nanite.ShapePreservation = bPreserveArea ? ENaniteShapePreservation::PreserveArea : ENaniteShapePreservation::None;
	Nanite.FallbackTarget = ENaniteFallbackTarget::PercentTriangles;
	Nanite.FallbackPercentTriangles = FallbackShare;
	// All in one edit: every PostEditChange builds the mesh and its distance field again.
	Mesh->PreEditChange(nullptr);
	for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
	{
		Mesh->GetStaticMaterials()[Slot].MaterialInterface = Materials[Slot];
	}
	Mesh->SetNaniteSettings(Nanite);
	Mesh->GetSourceModel(0).BuildSettings.DistanceFieldResolutionScale = 1.0f;
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

FHataRoomWalk UHataRoomKit::Walk(const UObject* WorldContext, FVector Start, float CellCm, float RadiusCm, float HalfHeightCm, float StepCm, float SlopeDegrees, int32 MaxCells)
{
	FHataRoomWalk Result;
	UWorld* World = WorldOf(WorldContext);
	if (!World)
	{
		return Result;
	}
	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(RadiusCm, HalfHeightCm);
	const FCollisionShape Skinny = FCollisionShape::MakeCapsule(RadiusCm * 0.95f, HalfHeightCm - 2.0f);
	const double FlatEnough = FMath::Cos(FMath::DegreesToRadians(SlopeDegrees));
	constexpr double Skin = 2.0, DeepestDrop = 600.0;
	// Follows the character movement: lift, move, set down. Returns whether the capsule can stand at the end.
	const auto Land = [&](const FVector& From, double Drop, FVector& Floor)
	{
		FHitResult Hit;
		if (!Sweep(World, Hit, From, From - FVector(0, 0, Drop), Skinny))
		{
			return false;
		}
		Floor = Hit.Location - FVector(0, 0, HalfHeightCm - 2.0);
		if (Hit.bStartPenetrating)
		{
			return false;
		}
		if (Hit.ImpactNormal.Z >= FlatEnough)
		{
			return true;
		}
		// A capsule resting on an edge reports a slanted normal. The surface right under its centre decides then.
		FHitResult Line;
		return Trace(World, Line, Floor + FVector(0, 0, StepCm), Floor - FVector(0, 0, StepCm))
			&& Line.ImpactNormal.Z >= FlatEnough && FMath::Abs(Line.ImpactPoint.Z - Floor.Z) < StepCm;
	};
	// A capsule that touches a wall may still leave it, so a sweep that starts in contact is tried again with a little less width.
	const auto Blocked = [&](const FVector& From, const FVector& To)
	{
		FHitResult Hit;
		return Sweep(World, Hit, From, To, Capsule) && (!Hit.bStartPenetrating || Sweep(World, Hit, From, To, Skinny));
	};
	FVector First;
	if (!Land(Start + FVector(0, 0, HalfHeightCm + 60.0), 400.0, First))
	{
		return Result;
	}
	TMap<FIntPoint, int32> Index;
	TArray<FIntPoint> Where;
	TArray<TArray<int32>> CameFrom;
	const auto Visit = [&](const FIntPoint& Cell, const FVector& Floor)
	{
		Index.Add(Cell, Result.Cells.Num());
		Where.Add(Cell);
		Result.Cells.Add(Floor);
		CameFrom.AddDefaulted();
	};
	Visit(FIntPoint::ZeroValue, First);
	for (int32 At = 0; At < Result.Cells.Num(); ++At)
	{
		if (Result.Cells.Num() > MaxCells)
		{
			Result.bRanOut = true;
			break;
		}
		for (int32 X = -1; X <= 1; ++X)
		{
			for (int32 Y = -1; Y <= 1; ++Y)
			{
				if (X == 0 && Y == 0)
				{
					continue;
				}
				const FVector Here = Result.Cells[At];
				const FIntPoint Cell = Where[At] + FIntPoint(X, Y);
				const FVector Low = Here + FVector(0, 0, HalfHeightCm + Skin), High = Low + FVector(0, 0, StepCm);
				const FVector Move(X * CellCm, Y * CellCm, 0);
				FHitResult Hit;
				FVector From = Low;
				if (Blocked(Low, Low + Move))
				{
					From = High;
					if (Sweep(World, Hit, Low, High, Skinny)
						|| Blocked(High, High + Move))
					{
						continue;
					}
				}
				FVector Floor;
				if (!Land(From + Move, (From.Z - Low.Z) + DeepestDrop, Floor))
				{
					FHitResult Any;
					if (!Trace(World, Any, From + Move, From + Move - FVector(0, 0, DeepestDrop + 400.0)) && !Result.bNoFloor)
					{
						Result.bNoFloor = true;
						Result.NoFloorAt = From + Move;
					}
					continue;
				}
				if (Floor.Z - Here.Z > StepCm + Skin)
				{
					continue;
				}
				if (!Index.Contains(Cell))
				{
					Visit(Cell, Floor);
				}
				CameFrom[Index[Cell]].Add(At);
			}
		}
	}
	// Walk the edges backwards from the start: whatever is not met has no way back.
	Result.CanReturn.Init(false, Result.Cells.Num());
	TArray<int32> Open = {0};
	Result.CanReturn[0] = true;
	while (!Open.IsEmpty())
	{
		for (const int32 Before : CameFrom[Open.Pop()])
		{
			if (!Result.CanReturn[Before])
			{
				Result.CanReturn[Before] = true;
				Open.Add(Before);
			}
		}
	}
	return Result;
}

float UHataRoomKit::FloorBelow(const UObject* WorldContext, FVector From, float DepthCm)
{
	UWorld* World = WorldOf(WorldContext);
	FHitResult Hit;
	return World && Trace(World, Hit, From, From - FVector(0, 0, DepthCm)) ? static_cast<float>(From.Z - Hit.ImpactPoint.Z) : -1.0f;
}

bool UHataRoomKit::SolidAt(const UObject* WorldContext, FVector Centre, float RadiusCm, FName Tag)
{
	UWorld* World = WorldOf(WorldContext);
	TArray<FOverlapResult> Found;
	if (!World || !World->OverlapMultiByObjectType(Found, Centre, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(RadiusCm), Query()))
	{
		return false;
	}
	return Found.ContainsByPredicate([Tag](const FOverlapResult& One)
	{
		const UPrimitiveComponent* Part = One.GetComponent();           // the engine never draws a bare shape, as the trunk of a man is one
		const bool bThere = Part && (Part->IsVisible() || (Part->IsA<UShapeComponent>() && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block));
		return bThere && (Tag.IsNone() || Part->ComponentHasTag(Tag));
	});
}
