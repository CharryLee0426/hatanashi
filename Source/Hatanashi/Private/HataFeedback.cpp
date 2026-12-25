#include "HataFeedback.h"
#include "HataFxDirector.h"
#include "HataFxLibrary.h"
#include "HataFxSound.h"
#include "HataFxTour.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "UObject/ConstructorHelpers.h"

UHataFeedback::UHataFeedback()
{
	// The check keeps the first run of import_fx.py, which makes this asset, free of an engine error.
	if (HasAnyFlags(RF_ClassDefaultObject) && FPackageName::DoesPackageExist(TEXT("/Game/Hata/Fx/DA_HataFx")))
	{
		static ConstructorHelpers::FObjectFinder<UHataFxLibrary> Found(TEXT("/Game/Hata/Fx/DA_HataFx.DA_HataFx"));
		Library = Found.Object;
	}
}

AHataFxDirector* UHataFeedback::Spawned()
{
	UWorld* World = GetWorld();
	if (!Director && World && World->IsGameWorld())
	{
		FActorSpawnParameters Parameters;
		Parameters.ObjectFlags |= RF_Transient;
		Director = World->SpawnActor<AHataFxDirector>(FVector::ZeroVector, FRotator::ZeroRotator, Parameters);     // the shaders count on this place
		if (Director)
		{
			Director->Setup(GetDefault<UHataFeedback>()->Library);
		}
	}
	return Director;
}

void UHataFeedback::Attach(AHataArena* Arena, const FString& RoomId)
{
	if (AHataFxDirector* Fx = Spawned())
	{
		Fx->Attach(Arena, RoomId);
	}
}

void UHataFeedback::Encounter(const hata::EncounterEvent& Event, const std::vector<hata::PointDef>& Points, const hata::VolleyRound& Round)
{
	if (AHataFxDirector* Fx = Spawned())
	{
		Fx->OnEncounter(Event, Points, Round);
	}
}

void UHataFeedback::Ui(FName Cue)
{
	if (AHataFxDirector* Fx = Spawned())
	{
		Fx->Sound()->PlayFlat(Fx->Sound()->Entry("ui", Cue.ToString()));
	}
}

void UHataFeedback::Cue(const FString& Name)
{
	if (AHataFxDirector* Fx = Spawned())
	{
		Fx->SayLine(Name);
	}
}

float UHataFeedback::ClothYaw(int32 Prop, float Otherwise) const
{
	float Yaw = Otherwise;
	if (Director) { Director->ClothHangs(Prop, Yaw); }
	return Yaw;
}

void UHataFeedback::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
#if !UE_BUILD_SHIPPING
	FString Wanted;                                            // Param does not find a switch that has a value
	if (World.IsGameWorld() && (FParse::Param(FCommandLine::Get(), TEXT("HataFxTour")) || FParse::Value(FCommandLine::Get(), TEXT("HataFxTour="), Wanted)))
	{
		World.SpawnActor<AHataFxTour>();
	}
#endif
}
