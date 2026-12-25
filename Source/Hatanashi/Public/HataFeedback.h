#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Hata/Encounter.h"
#include "HataFeedback.generated.h"

class AHataArena;
class AHataFxDirector;
class UHataFxLibrary;

// Sound, effects, camera shake and warning marks. Owner: feat/feedback. It listens to the arena and never changes the fight.
UCLASS()
class HATANASHI_API UHataFeedback : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UHataFeedback();
	void Attach(AHataArena* Arena, const FString& RoomId);     // called once per map, before the first step
	// For a room with a goal: every event that EncounterDirector::Step returns, right after the step. Lanes that are lit or fired down there
	// are drawn and heard like real ones and hurt nobody; the counts, a door that opens and a stack that catches fire are heard and seen.
	// Real lanes, circles, pots, kegs and racks need no call: they are read from the world of the arena.
	void Encounter(const hata::EncounterEvent& Event, const std::vector<hata::PointDef>& Points, const hata::VolleyRound& Round);
	void Ui(FName Cue);                                        // a key of "ui" in audio_events.json
	void Cue(const FString& Name);                             // one of "cues" there, by its own name: what a line of the story brings with it, LineDef::sound
	float ClothYaw(int32 Prop, float Otherwise) const;         // which way the cloth of a banner that stands in the ground hangs at this moment: the wind turns it, so the rules do not know

	virtual void OnWorldBeginPlay(UWorld& World) override;     // starts the tour of all effects with -HataFxTour

private:
	AHataFxDirector* Spawned();

	UPROPERTY()
	TObjectPtr<UHataFxLibrary> Library;                        // set by the constructor, which makes the cooker pack it
	UPROPERTY(Transient)
	TObjectPtr<AHataFxDirector> Director;
};
