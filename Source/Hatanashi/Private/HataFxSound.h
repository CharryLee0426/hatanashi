#pragma once
#include "CoreMinimal.h"
#include "Hata/Json.h"
#include "HataFxMixer.h"
#include "HataFxSound.generated.h"

class UAudioComponent;
class UHataFxLibrary;
class USubmixEffectDynamicsProcessorPreset;

// Plays the cues of Content/Data/audio/events.json through a fixed set of audio components.
UCLASS()
class UHataFxSound : public UObject
{
	GENERATED_BODY()

public:
	// Returns what is wrong with the event map, or nothing.
	FString Setup(AActor* InOwner, UHataFxLibrary* InLibrary);
	void Tick(float DeltaSeconds);

	// A key of a table in the event map, or empty: Entry("mechanicState", "aim", "play") is "BowDraw".
	FString Entry(const char* Table, const FString& Key, const char* Field = "play") const;
	bool Says(const char* Table, const FString& Key, const char* Field) const;            // whether a row has this field and it is true
	TArray<FString> Several(const char* Table, const FString& Key, const char* Field) const;     // a list of names in a row; an empty key: in the table itself
	bool StopsWithState(const FString& State) const { return Says("mechanicState", State, "stopsWithState"); }
	float SyncMs(const FString& Cue) const;
	FString SwingFor(const FString& Telegraph, float ArcDegrees) const;
	int32 ChargePlantTicks() const;                          // before the blow: when the foot of ChargeWindup has to land

	// All return a number that Stop and Follow understand, or 0. SkipMs leaves out the start of the sound.
	int32 PlayAt(const FString& Cue, const FVector& Where, float SkipMs = 0.0f, float GainDb = 0.0f, USceneComponent* Follow = nullptr);
	int32 PlayFlat(const FString& Cue, float GainDb = 0.0f);
	void Stop(int32 Ticket, float FadeMs = 40.0f);
	void Ambience(const FString& Cue, TConstArrayView<FVector> Fires);
	// A number of a table in the event map, or of one of its rows.
	float Number(const char* Table, const char* Field, float Otherwise, const char* Key = nullptr) const;
	FString CallOf(int32 Row, int32 Count) const;            // Row 1 to 3, 0 = the only one; Count 0 to 2

	// One piece of music at a time. Another one, or the same from another place, takes its turn within `FadeSeconds`; an empty name ends it.
	void Music(const FString& Cue, float FromSeconds, float FadeSeconds, float GainDb = 0.0f);
	const FString& MusicNow() const { return Tune; }
	float Seconds(const FString& Cue) const;                 // the length of its first file; 0 = there is none
	double MusicSeconds() const;                             // since the start of the piece, its repetitions included

private:
	int32 Play(const FString& Cue, const FVector* Where, float SkipMs, float GainDb, USceneComponent* Follow);
	UAudioComponent* NewVoice(const TCHAR* Name);
	float BusVolume(FName Bus) const;

	struct FTune { double Began = 0.0; float Gain = 0.0f, PerSecond = 0.0f, Level = 1.0f; };       // Began: when its first note would have sounded, on the clock that stops with the game
	struct FHeld { int32 Ticket = 0; float Gain = 1.0f, Shown = -1.0f; TWeakObjectPtr<USceneComponent> Follow; FString Cue; };

	UPROPERTY(Transient) TObjectPtr<AActor> Owner;
	UPROPERTY(Transient) TObjectPtr<UHataFxLibrary> Library;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Voices;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Loops;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> TuneVoices;      // the last one is the piece that plays, those before it fade out
	UPROPERTY(Transient) TObjectPtr<USubmixEffectDynamicsProcessorPreset> Limiter;

	hata::JsonValue Events;
	FHataMixer Mixer;
	TArray<FHeld> Held;                     // one for each voice
	TArray<float> LoopGains;
	TArray<FTune> Tunes;                    // one for each of TuneVoices
	FString Tune;
	FRandomStream Random;
	int32 Tickets = 0;
	float LoopFade = 0.0f;
};
