#include "HataRoomProbe.h"
#include "Hatanashi.h"
#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ContentStreaming.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HataArenaGround.h"
#include "HataCharacter.h"
#include "HataMarker.h"
#include "HataRoomActors.h"
#include "HataRoomKit.h"
#include "HataRoomPerson.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogHataRoomProbe, Log, All);

namespace
{
	constexpr int32 SettleFrames = 150, MeasuredFrames = 240;
	constexpr double LongestWait = 900.0;

	FVector ReadVector(const TArray<TSharedPtr<FJsonValue>>& Values)
	{
		return Values.Num() >= 3 ? FVector(Values[0]->AsNumber(), Values[1]->AsNumber(), Values[2]->AsNumber()) : FVector::ZeroVector;
	}

	bool StillPreparing()
	{
#if WITH_EDITOR
		if ((GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0) || FAssetCompilingManager::Get().GetNumRemainingAssets() > 0)
		{
			return true;
		}
#endif
		return IsAsyncLoading();
	}

	// The engine fills these numbers only while its own "stat unit" display is on.
	void ShowTimes(UWorld* World, bool bOn)
	{
		UGameViewportClient* Viewport = World->GetGameViewport();
		if (Viewport && (Viewport->GetEnabledStats() ? Viewport->GetEnabledStats()->Contains(TEXT("Unit")) : false) != bOn)
		{
			GEngine->Exec(World, TEXT("stat unit"));
		}
	}

	double GpuTime(UWorld* World)
	{
		const UGameViewportClient* Viewport = World->GetGameViewport();
		const FStatUnitData* Times = Viewport ? Viewport->GetStatUnitData() : nullptr;
		return Times ? Times->RawGPUFrameTime[0] : 0.0;
	}

	// The game writes these every frame, so that props between the camera and the fighters fade. The pictures show the same.
	void WriteFadeSpots(UWorld* World, const TArray<FTransform>& Bodies)
	{
		UMaterialParameterCollection* View = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Hata/Materials/MPC_HataView.MPC_HataView"));
		if (UMaterialParameterCollectionInstance* Values = View ? World->GetParameterCollectionInstance(View) : nullptr)
		{
			const TCHAR* Names[] = {TEXT("PlayerSpot"), TEXT("LockedSpot")};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
			{
				const FVector Chest = Bodies.IsValidIndex(Index) ? Bodies[Index].GetLocation() + FVector(0.0, 0.0, 125.0) : FVector::ZeroVector;
				Values->SetVectorParameterValue(Names[Index], FLinearColor(Chest.X, Chest.Y, Chest.Z, Bodies.IsValidIndex(Index) ? 1.0f : 0.0f));
			}
		}
	}

	FCollisionQueryParams ArmQuery()
	{
		return FCollisionQueryParams(SCENE_QUERY_STAT(HataRoomCoverArm), false);
	}

	// A surface that stays between the camera and a fighter instead of turning into a sieve.
	bool Hides(const UMaterialInterface* Look)
	{
		return Look && Look->GetBlendMode() != BLEND_Additive && Look->GetBlendMode() != BLEND_Translucent && !Look->GetName().EndsWith(TEXT("_Fade")) && !Look->GetName().StartsWith(TEXT("MI_Sky"));
	}

	double Median(TArray<double> Values)
	{
		Values.Sort();
		return Values.IsEmpty() ? 0.0 : Values[Values.Num() / 2];
	}
}

bool UHataRoomProbe::ShouldCreateSubsystem(UObject* Outer) const
{
	FString File;
	return !UE_BUILD_SHIPPING && FParse::Value(FCommandLine::Get(), TEXT("HataRoomShots="), File) && Super::ShouldCreateSubsystem(Outer);
}

void UHataRoomProbe::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString File;
	FParse::Value(FCommandLine::Get(), TEXT("HataRoomShots="), File);
	OutputFolder = FPaths::GetPath(File);
	if (!ReadList(File))
	{
		UE_LOG(LogHataRoomProbe, Error, TEXT("HATA_ROOM_SHOTS FAIL cannot read %s"), *File);
		Finish(2);
		return;
	}
	for (const TCHAR* Name : {TEXT("t.MaxFPS"), TEXT("r.VSync")})
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(0, ECVF_SetByConsole);
		}
	}
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UHataRoomProbe::Tick));
}

void UHataRoomProbe::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
	Super::Deinitialize();
}

bool UHataRoomProbe::ReadList(const FString& File)
{
	FString Text;
	TArray<TSharedPtr<FJsonValue>> Items;
	if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Items))
	{
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Item : Items)
	{
		const TSharedPtr<FJsonObject>& Object = Item->AsObject();
		FShot Shot;
		Shot.Map = Object->GetStringField(TEXT("map"));
		Shot.Name = Object->GetStringField(TEXT("name"));
		if (Object->TryGetBoolField(TEXT("check"), Shot.bCheck) && Shot.bCheck)
		{
			Shots.Add(MoveTemp(Shot));
			continue;
		}
		Shot.Eye = ReadVector(Object->GetArrayField(TEXT("eye")));
		const FVector Aim = ReadVector(Object->GetArrayField(TEXT("aim")));      // pitch, yaw, field of view
		Shot.Aim = FRotator(Aim.X, Aim.Y, 0.0);
		Shot.Fov = static_cast<float>(Aim.Z);
		Shot.bMeasure = Object->GetBoolField(TEXT("measure"));
		Object->TryGetStringArrayField(TEXT("run"), Shot.Run);
		Object->TryGetStringArrayField(TEXT("hide"), Shot.Hide);
		for (const TSharedPtr<FJsonValue>& Body : Object->GetArrayField(TEXT("bodies")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Values = Body->AsArray();
			Shot.Bodies.Add(FTransform(FRotator(0.0, Values[3]->AsNumber(), 0.0), ReadVector(Values)));
			Shot.Who.Add(Values.IsValidIndex(4) ? Values[4]->AsString() : FString());
		}
		Shots.Add(MoveTemp(Shot));
	}
	return !Shots.IsEmpty();
}

void UHataRoomProbe::Finish(int32 Code)
{
	UE_LOG(LogHataRoomProbe, Display, TEXT("HATA_ROOM_SHOTS %s %d pictures"), Code == 0 ? TEXT("DONE") : TEXT("FAIL"), Current);
	FPlatformMisc::RequestExitWithStatus(false, static_cast<uint8>(Code));
}

void UHataRoomProbe::Place(const FShot& Shot)
{
	UWorld* World = GetWorld();
	for (const TWeakObjectPtr<AActor>& Old : StandIns)
	{
		if (Old.IsValid())
		{
			Old->Destroy();
		}
	}
	StandIns.Reset();
	for (const TWeakObjectPtr<USceneComponent>& Old : Hidden)
	{
		if (Old.IsValid())
		{
			Old->SetVisibility(true);
		}
	}
	Hidden.Reset();
	for (TActorIterator<AActor> It(World); It && !Shot.Hide.IsEmpty(); ++It)
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
		for (UPrimitiveComponent* Part : Parts)
		{
			const FString Name = It->GetActorNameOrLabel() + TEXT(".") + Part->GetName();
			if (Part->IsVisible() && Shot.Hide.ContainsByPredicate([&](const FString& Word) { return Name.Contains(Word); }))
			{
				Part->SetVisibility(false);
				Hidden.Add(Part);
			}
		}
	}
	for (const FString& Command : Shot.Run)
	{
		GEngine->Exec(World, *Command);
	}
	APlayerController* Player = World->GetFirstPlayerController();
	if (Player && Player->GetPawn())
	{
		Player->GetPawn()->SetActorHiddenInGame(true);
	}
	if (!Camera.IsValid())
	{
		Camera = World->SpawnActor<ACameraActor>();
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	Camera->SetActorLocationAndRotation(Shot.Eye, Shot.Aim);
	Camera->GetCameraComponent()->SetFieldOfView(Shot.Fov);
	WriteFadeSpots(World, Shot.Bodies);
	if (Player)
	{
		Player->SetViewTarget(Camera.Get());
	}
	USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Hata/Characters/SK_Sakichi_A.SK_Sakichi_A"));
	UStaticMesh* Cuirass = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Hata/Props/SM_DoOkegawa_A.SM_DoOkegawa_A"));
	UStaticMesh* Hat = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Hata/Props/SM_Jingasa_A.SM_Jingasa_A"));
	for (int32 Index = 0; Body && Index < Shot.Bodies.Num(); ++Index)
	{
		// The models face -Y in Blender, which is +Y here, so the actor's yaw is 90 degrees behind the facing.
		const FTransform Where(FRotator(0.0, Shot.Bodies[Index].Rotator().Yaw - 90.0, 0.0), Shot.Bodies[Index].GetLocation());
		ASkeletalMeshActor* Actor = World->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), Where);
		const FString& Named = Shot.Who[Index];
		USkeletalMesh* Own = Named.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Hata/Characters/%s.%s"), *Named, *Named));
		Actor->GetSkeletalMeshComponent()->SetSkeletalMeshAsset(Own ? Own : Body);
		StandIns.Add(Actor);
		for (const TPair<UStaticMesh*, double>& Piece : {TPair<UStaticMesh*, double>(Cuirass, 97.0), TPair<UStaticMesh*, double>(Hat, 160.0)})
		{
			if (Index > 0 && !Own && Piece.Key)
			{
				UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Actor);
				Part->SetStaticMesh(Piece.Key);
				Part->SetupAttachment(Actor->GetRootComponent());
				Part->SetRelativeLocation(FVector(0.0, 0.0, Piece.Value));
				Part->RegisterComponent();
			}
		}
	}
}

// Writes <map>_check.json: every marker with the floor and the solid things around it, and every place the capsule reaches. Tools/QA/validate_rooms.py judges it.
bool UHataRoomProbe::RecordWalk(const FShot& Shot) const
{
	const UWorld* World = GetWorld();
	const UEnum* Kinds = StaticEnum<EHataMarker>();
	FString Out = TEXT("{\"markers\": [");
	FVector Start = FVector::ZeroVector;
	int32 Count = 0;
	for (TActorIterator<AHataMarker> It(World); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		if (It->Kind == EHataMarker::PlayerStart)
		{
			Start = At;
		}
		const bool bCover = It->Kind == EHataMarker::Cover;
		const FName Tag = bCover ? FName(TEXT("HataCover")) : NAME_None;          // without it a shot would end at the mesh and never reach the cover (ARCHITECTURE.md 11.1)
		const bool bSolid = (bCover || It->Kind == EHataMarker::Post)
			&& (UHataRoomKit::SolidAt(World, At + FVector(0, 0, 80), It->Radius, Tag) || UHataRoomKit::SolidAt(World, At + FVector(0, 0, 32), It->Radius, Tag));
		Out += FString::Printf(TEXT("%s\n[\"%s\", \"%s\", %d, %.1f, %.1f, %.1f, %.1f, %.1f, %d]"), Count++ > 0 ? TEXT(",") : TEXT(""), *Kinds->GetNameStringByValue(static_cast<int64>(It->Kind)),
			It->Id.IsNone() ? TEXT("") : *It->Id.ToString(), It->Order, It->Radius, At.X, At.Y, At.Z, UHataRoomKit::FloorBelow(World, At + FVector(0, 0, 60), 300.0f), bSolid ? 1 : 0);
	}
	const FHataRoomWalk Walk = UHataRoomKit::Walk(World, Start, 25.0f, 40.0f, 90.0f, 45.0f, 44.0f, 60000);
	Out += TEXT("],\n\"cells\": [");
	for (int32 Index = 0; Index < Walk.Cells.Num(); ++Index)
	{
		const FVector& Cell = Walk.Cells[Index];
		Out += FString::Printf(TEXT("%s[%.0f,%.0f,%.0f,%d]"), Index > 0 ? TEXT(",") : TEXT(""), Cell.X, Cell.Y, Cell.Z, Walk.CanReturn[Index] ? 1 : 0);
	}
	Out += FString::Printf(TEXT("],\n\"ran_out\": %s, \"no_floor\": %s, \"no_floor_at\": [%.0f, %.0f, %.0f],\n"), Walk.bRanOut ? TEXT("true") : TEXT("false"), Walk.bNoFloor ? TEXT("true") : TEXT("false"),
		Walk.NoFloorAt.X, Walk.NoFloorAt.Y, Walk.NoFloorAt.Z);
	// The walk above follows the engine's own character movement. Fights use the arena's, which can get caught in other places
	// and which asks for the hulls (HataArena.cpp), not for the triangles that one sees.
	const FVector Feet(Start.X, Start.Y, Start.Z + 60.0 - UHataRoomKit::FloorBelow(World, Start + FVector(0, 0, 60), 300.0f));
	const TArray<FHataGround::FReached> Reached = FHataGround::Explore(*World, Feet, 35.0, FCollisionQueryParams(SCENE_QUERY_STAT(HataRoomProbe), false));
	Out += TEXT("\"arena\": [");
	for (int32 Index = 0; Index < Reached.Num(); ++Index)
	{
		const FVector& At = Reached[Index].Feet;
		Out += FString::Printf(TEXT("%s[%.0f,%.0f,%.0f,%d]"), Index > 0 ? TEXT(",") : TEXT(""), At.X, At.Y, At.Z, Reached[Index].bCanReturn ? 1 : 0);
	}
	// What stands in the map, so that a map that was built before its room file or the script changed is found: of each mesh how many groups and pieces.
	TMap<FString, FIntPoint> Placed;
	for (TActorIterator<AHataRoomScatter> It(World); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*It);
		for (const UInstancedStaticMeshComponent* Group : Groups)
		{
			if (Group->GetInstanceCount() > 0 && !It->ActorHasTag(TEXT("HataBoundary")))
			{
				Placed.FindOrAdd(GetNameSafe(Group->GetStaticMesh())) += FIntPoint(1, Group->GetInstanceCount());
			}
		}
	}
	// A rail stops a man and no shot: the arena leaves out everything with the tag of the covers when a shot flies (HataArena.cpp), so the same is asked here.
	// The invisible wall round the walk area is left out for both: a rail beside it has to do its work by itself.
	FCollisionQueryParams Walking(SCENE_QUERY_STAT(HataRoomRail), false);
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("HataBoundary")) || It->IsA<APawn>())      // the one who looks at the pictures stands at the origin
		{
			Walking.AddIgnoredActor(*It);
		}
	}
	FCollisionQueryParams Passed = Walking;
	TArray<const UInstancedStaticMeshComponent*> Rails;
	for (TActorIterator<AHataRoomScatter> It(World); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*It);
		for (const UInstancedStaticMeshComponent* Group : Groups)
		{
			if (Group->ComponentHasTag(TEXT("HataCover")))
			{
				Passed.AddIgnoredComponent(Group);
			}
			if (GetNameSafe(Group->GetStaticMesh()).Contains(TEXT("Rail_")))
			{
				Rails.Add(Group);
			}
		}
	}
	Out += TEXT("],\n\"rails\": [");
	Count = 0;
	for (const UInstancedStaticMeshComponent* Group : Rails)
	{
		const FBox Bounds = Group->GetStaticMesh()->GetBoundingBox();
		for (int32 Index = 0; Index < Group->GetInstanceCount(); ++Index)
		{
			FTransform Where;
			Group->GetInstanceTransform(Index, Where, true);
			const FVector Middle = Where.TransformPosition(Bounds.GetCenter()), Across = Where.GetUnitAxis(EAxis::Y) * 60.0;
			FHitResult Hit;
			const auto Stops = [&](double Up, double Radius, const FCollisionQueryParams& Passing) { return World->SweepSingleByChannel(Hit, Middle - Across + FVector(0.0, 0.0, Up), Middle + Across + FVector(0.0, 0.0, Up), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(static_cast<float>(Radius)), Passing); };
			Out += FString::Printf(TEXT("%s[%.0f,%.0f,%d,%d]"), Count++ > 0 ? TEXT(",") : TEXT(""), Middle.X, Middle.Y, Stops(20.0, 30.0, Walking) ? 1 : 0,
				Stops(-20.0, 4.0, Passed) || Stops(20.0, 4.0, Passed) ? 1 : 0);
		}
	}
	Out += TEXT("],\n\"placed\": {");
	Count = 0;
	for (const TPair<FString, FIntPoint>& One : Placed)
	{
		Out += FString::Printf(TEXT("%s\"%s\": [%d, %d]"), Count++ > 0 ? TEXT(", ") : TEXT(""), *One.Key, One.Value.X, One.Value.Y);
	}
	// The bodies of those who only belong to the picture: a map keeps the ones that the data named when it was built.
	Out += TEXT("},\n\"people\": [");
	Count = 0;
	for (TActorIterator<AHataRoomPerson> It(World); It; ++It)
	{
		Out += FString::Printf(TEXT("%s\"%s\""), Count++ > 0 ? TEXT(", ") : TEXT(""), *GetNameSafe(It->Body->GetSkeletalMeshAsset()));
	}
	Out += TEXT("]}\n");
	return FFileHelper::SaveStringToFile(Out, *(OutputFolder / FPackageName::GetShortName(Shot.Map) + TEXT("_check.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

// Writes <map>_cover.json: from places all over the walk area, in 16 directions, what stands between the camera of the fight and the hero.
// The camera is where its arm would put it (AHataCharacter), and what fades is left out. Triangles count, so a cloth without a hull is
// found; leaf cards count whole, and wind does not move them. A row is x, y, yaw, pitch, rays that a mesh stops, its name; of 18 rays.
// "entrance" is the first picture of the room, from the start marker: which meshes hang between the camera and the hero, though perhaps
// beside him, and what share of the picture each of them takes. Fading does not help there, it only opens a narrow way to his body.
// The arm is not shortened for it, because the game's first picture is taken before the arm has found out; "pushed" says what shortens it.
bool UHataRoomProbe::RecordCover(const FShot& Shot) const
{
	constexpr ECollisionChannel Seen = ECC_Vehicle, Near = ECC_Destructible;                // nothing in the game uses them
	UWorld* World = GetWorld();
	FVector Start = FVector::ZeroVector;
	double StartYaw = 0.0;
	for (TActorIterator<AHataMarker> It(World); It; ++It)
	{
		if (It->Kind == EHataMarker::PlayerStart)
		{
			Start = It->GetActorLocation();
			StartYaw = It->GetActorRotation().Yaw;
		}
	}
	const FHataRoomWalk Walk = UHataRoomKit::Walk(World, Start, 50.0f, 40.0f, 90.0f, 45.0f, 44.0f, 60000);
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
		for (UStaticMeshComponent* Part : Parts)
		{
			const UStaticMesh* Mesh = Part->GetStaticMesh();
			bool bCounts = false, bThing = false;
			for (int32 Slot = 0; Mesh && Slot < Part->GetNumMaterials(); ++Slot)
			{
				const UMaterialInterface* Look = Part->GetMaterial(Slot);
				bCounts |= Hides(Look);
				bThing |= Look && Look->GetBlendMode() != BLEND_Additive && Look->GetBlendMode() != BLEND_Translucent;
			}
			const bool bStands = Mesh && Part->IsVisible() && Mesh->GetBounds().BoxExtent.Z > 30.0;
			bCounts &= bStands;
			bThing &= bStands && !It->ActorHasTag(TEXT("HataGround")) && !It->ActorHasTag(TEXT("HataWater"));
			if ((bCounts || bThing) && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
			{
				Part->SetCollisionResponseToAllChannels(ECR_Ignore);
				Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			}
			Part->SetCollisionResponseToChannel(Seen, bCounts ? ECR_Block : ECR_Ignore);
			Part->SetCollisionResponseToChannel(Near, bThing ? ECR_Block : ECR_Ignore);
			Part->RecreatePhysicsState();                             // instances keep the answers they were made with
		}
		if (AHataRoomPerson* Person = Cast<AHataRoomPerson>(*It))     // his trunk is there where nobody walks as well, and stands for him
		{
			Person->Trunk->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Person->Trunk->SetCollisionResponseToAllChannels(ECR_Ignore);
			Person->Trunk->SetCollisionResponseToChannel(Seen, Person->Looks().ContainsByPredicate(&Hides) ? ECR_Block : ECR_Ignore);
			Person->Trunk->SetCollisionResponseToChannel(Near, ECR_Block);
		}
	}
	const auto Number = [](const TCHAR* Name)                      // the arm's own numbers
	{
		const FFloatProperty* Property = FindFProperty<FFloatProperty>(AHataCharacter::StaticClass(), Name);
		check(Property);
		return static_cast<double>(Property->GetPropertyValue_InContainer(GetDefault<AHataCharacter>()));
	};
	const double Arm = Number(TEXT("CameraDistance")), Pitch = Number(TEXT("CameraPitch"));
	const FVector Socket(0.0, Number(TEXT("CameraShoulder")), Number(TEXT("CameraHeight")));
	const auto NameOf = [](const FHitResult& Hit)
	{
		const UStaticMeshComponent* Part = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const AHataRoomPerson* Person = Cast<AHataRoomPerson>(Hit.GetActor());
		return Part ? GetNameSafe(Part->GetStaticMesh()) : Person ? GetNameSafe(Person->Body->GetSkeletalMeshAsset()) : GetNameSafe(Hit.GetActor());
	};
	const auto EyeBehind = [&](const FVector& Middle, const FRotator& View)
	{
		return Middle - View.Vector() * Arm + FRotationMatrix(View).TransformVector(Socket);
	};
	const auto IsArmStopped = [&](const FVector& Middle, const FVector& Eye, FHitResult& Wall)
	{
		return World->SweepSingleByChannel(Wall, Middle, Eye, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.0f), ArmQuery());
	};
	FCollisionQueryParams Exactly(SCENE_QUERY_STAT(HataRoomCover), true);
	Exactly.bReturnFaceIndex = true;
	FString Entrance, Pushed;
	{
		constexpr int32 Across = 48, Down = 27;
		const FRotator View(Pitch, StartYaw, 0.0);
		const FVector Middle = Start + FVector(0.0, 0.0, 90.0), Eye = EyeBehind(Middle, View);
		const double Wide = FMath::Tan(FMath::DegreesToRadians(Number(TEXT("CameraFieldOfView")) * 0.5)), Upto = FVector::DotProduct(Middle - Eye, View.Vector()) * 0.9;
		FHitResult Wall;
		Pushed = IsArmStopped(Middle, Eye, Wall) ? NameOf(Wall) : FString();
		TMap<FString, int32> Shares;
		for (int32 Ray = 0; Ray < Across * Down; ++Ray)
		{
			const double U = ((Ray % Across + 0.5) / Across * 2.0 - 1.0) * Wide, V = (1.0 - (Ray / Across + 0.5) / Down * 2.0) * Wide * 9.0 / 16.0;
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Eye, Eye + FRotationMatrix(View).TransformVector(FVector(1.0, U, V)) * Upto, Near, Exactly))
			{
				++Shares.FindOrAdd(NameOf(Hit));
			}
		}
		for (const TPair<FString, int32>& Share : Shares)
		{
			Entrance += FString::Printf(TEXT("%s[\"%s\", %.4f]"), Entrance.IsEmpty() ? TEXT("") : TEXT(", "), *Share.Key, static_cast<double>(Share.Value) / (Across * Down));
		}
	}
	FString Out;
	int32 Samples = 0;
	for (int32 Index = 0; Index < Walk.Cells.Num(); ++Index)
	{
		const FVector Feet = Walk.Cells[Index];
		if (FMath::RoundToInt32((Feet.X - Start.X) / 50.0) % 3 != 0 || FMath::RoundToInt32((Feet.Y - Start.Y) / 50.0) % 3 != 0)
		{
			continue;
		}
		for (int32 Turn = 0; Turn < 32; ++Turn)
		{
			const FRotator View(Turn % 2 == 0 ? Pitch : Pitch - 14.0, Turn / 2 * 22.5, 0.0);
			const FVector Middle = Feet + FVector(0.0, 0.0, 90.0), Aside = FRotationMatrix(View).GetScaledAxis(EAxis::Y);
			FVector Eye = EyeBehind(Middle, View);
			FHitResult Hit;
			if (IsArmStopped(Middle, Eye, Hit))
			{
				Eye = Hit.Location;
			}
			++Samples;
			TMap<FString, int32> Stops;
			for (int32 Ray = 0; Ray < 18; ++Ray)
			{
				const FVector To = Feet + FVector(0.0, 0.0, 15.0 + 30.0 * (Ray / 3)) + Aside * (20.0 * (Ray % 3 - 1));
				const FVector Way = (To - Eye).GetSafeNormal();
				FVector From = Eye;
				for (int32 Past = 0; Past < 12 && World->LineTraceSingleByChannel(Hit, From, To, Seen, Exactly); ++Past)
				{
					const UStaticMeshComponent* Part = Cast<UStaticMeshComponent>(Hit.GetComponent());
					int32 Section = 0;
					const bool bMan = Hit.GetActor() && Hit.GetActor()->IsA<AHataRoomPerson>();       // he stops this ray only when he does not fade
					if (bMan || (Part && Hides(Part->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section))))
					{
						++Stops.FindOrAdd(NameOf(Hit));
						break;
					}
					From = Hit.ImpactPoint + Way * 2.0;                  // this part of the mesh fades
				}
			}
			for (const TPair<FString, int32>& Stop : Stops)
			{
				Out += FString::Printf(TEXT("%s\n[%.0f,%.0f,%.1f,%.0f,%d,\"%s\"]"), Out.IsEmpty() ? TEXT("") : TEXT(","), Feet.X, Feet.Y, View.Yaw, View.Pitch, Stop.Value, *Stop.Key);
			}
		}
	}
	Out = FString::Printf(TEXT("{\"samples\": %d, \"pushed\": \"%s\", \"entrance\": [%s], \"stops\": ["), Samples, *Pushed, *Entrance) + Out + TEXT("]}\n");
	return FFileHelper::SaveStringToFile(Out, *(OutputFolder / FPackageName::GetShortName(Shot.Map) + TEXT("_cover.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void UHataRoomProbe::Next(const FShot& Done, double Now)
{
	++Current;
	if (!Shots.IsValidIndex(Current))
	{
		Finish(0);
		return;
	}
	const bool bSameMap = Shots[Current].Map == Done.Map;
	if (bSameMap)
	{
		Place(Shots[Current]);
	}
	else
	{
		StandIns.Reset();
	}
	Step = bSameMap ? EStep::Settle : EStep::Open;
	StepBegan = Now;
	Frames = 0;
}

bool UHataRoomProbe::Tick(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || !Shots.IsValidIndex(Current))
	{
		return true;
	}
	const FShot& Shot = Shots[Current];
	const double Now = FPlatformTime::Seconds();
	const FString Picture = OutputFolder / FString::Printf(TEXT("%s_%s.png"), *FPackageName::GetShortName(Shot.Map), *Shot.Name);
	const auto Go = [&](EStep Next)
	{
		Step = Next;
		StepBegan = Now;
		Frames = 0;
	};
	if (StepBegan > 0.0 && Now - StepBegan > LongestWait)
	{
		UE_LOG(LogHataRoomProbe, Error, TEXT("HATA_ROOM_SHOTS FAIL stuck at %s"), *Picture);
		Finish(3);
		return false;
	}
	++Frames;
	switch (Step)
	{
	case EStep::Open:
		if (World->GetOutermost()->GetName() == Shot.Map && World->HasBegunPlay())
		{
			if (!Shot.bCheck)
			{
				Place(Shot);
			}
			Go(EStep::Settle);
		}
		else if (Frames == 1 || StepBegan == 0.0)
		{
			StepBegan = Now;
			if (!FPackageName::DoesPackageExist(Shot.Map))
			{
				UE_LOG(LogHataRoomProbe, Error, TEXT("HATA_ROOM_SHOTS FAIL there is no map %s"), *Shot.Map);
				Finish(5);
				return false;
			}
			UGameplayStatics::OpenLevel(World, FName(*Shot.Map), true, TEXT("game=/Script/Engine.GameModeBase"));     // no enemies, no interface
		}
		break;
	case EStep::Settle:
		if (StillPreparing())
		{
			Frames = 0;
		}
		else if (Shot.bCheck)
		{
			if (Frames < 5)
			{
				break;
			}
			if (!(Shot.Name == TEXT("cover") ? RecordCover(Shot) : RecordWalk(Shot)))
			{
				Finish(4);
				return false;
			}
			UE_LOG(LogHataRoomProbe, Display, TEXT("HATA_ROOM_WALK %s"), *Shot.Map);
			Next(Shot, Now);
			if (!Shots.IsValidIndex(Current))
			{
				return false;
			}
		}
		else if (Frames == 1)
		{
			IStreamingManager::Get().StreamAllResources(5.0f);
		}
		else if (Frames > SettleFrames)
		{
			FrameMs.Reset();
			GpuMs.Reset();
			if (Shot.bMeasure)
			{
				for (const TWeakObjectPtr<AActor>& Body : StandIns)     // the room alone is measured
				{
					Body->SetActorHiddenInGame(true);
				}
			}
			ShowTimes(World, Shot.bMeasure);
			Go(Shot.bMeasure ? EStep::Measure : EStep::Picture);
		}
		break;
	case EStep::Measure:
		if (Frames > 20)
		{
			FrameMs.Add(FApp::GetDeltaTime() * 1000.0);
			GpuMs.Add(GpuTime(World));
		}
		if (FrameMs.Num() >= MeasuredFrames)
		{
			UE_LOG(LogHataRoomProbe, Display, TEXT("HATA_ROOM_TIME %s %s frame %.2f ms gpu %.2f ms best gpu %.2f ms"), *Shot.Map, *Shot.Name, Median(FrameMs), Median(GpuMs), FMath::Min(GpuMs));
			for (const TWeakObjectPtr<AActor>& Body : StandIns)
			{
				Body->SetActorHiddenInGame(false);
			}
			ShowTimes(World, false);
			if (FParse::Param(FCommandLine::Get(), TEXT("HataRoomProfile")))
			{
				GEngine->Exec(World, TEXT("ProfileGPU"));
			}
			Go(EStep::Picture);
		}
		break;
	case EStep::Picture:
		if (Frames == 30)
		{
			IFileManager::Get().Delete(*Picture, false, true, true);
			FScreenshotRequest::RequestScreenshot(Picture, false, false);
			Go(EStep::Wait);
		}
		break;
	case EStep::Wait:
		if (IFileManager::Get().FileExists(*Picture))
		{
			Next(Shot, Now);
			if (!Shots.IsValidIndex(Current))
			{
				return false;
			}
		}
		break;
	}
	return true;
}
