#pragma once
#include "CoreMinimal.h"
#include "Math/RandomStream.h"

// Who may sound, how loud, and which variation. Plain bookkeeping without an audio device, so that it can be tested.
struct FHataMixer
{
	struct FBus { FName Name; int32 Priority = 0; float DuckDb = 0.0f; int32 Voices = 1; float UnderCallDb = 0.0f; };
	struct FVoice { int32 Bus = INDEX_NONE; double Start = 0.0, End = 0.0; };   // silent once End has passed

	static constexpr float DuckIn = 0.02f, DuckOut = 0.15f;                    // seconds, from Docs/AUDIO.md section 4

	TArray<FBus> Buses;
	TArray<FVoice> Voices;

	int32 BusNamed(FName Name) const { return Buses.IndexOfByPredicate([Name](const FBus& Bus) { return Bus.Name == Name; }); }
	bool Busy(int32 Voice, double Now) const { return Voices[Voice].Bus != INDEX_NONE && Voices[Voice].End > Now; }
	bool IsWarning(int32 Bus) const { return Buses[Bus].Priority == 0; }

	// The voice for a new sound, taken from an older one if need be, or INDEX_NONE if nothing less important can give way.
	// A warning is never refused because of its bus limit and never loses its voice.
	int32 Take(int32 Bus, double Now, double Seconds);
	void Tick(float DeltaSeconds, double Now);
	// Under a warning everything draws back, under a call of the count only what would drown it. Both at once are not more than the stronger one.
	float DuckGain(int32 Bus) const { return FMath::Pow(10.0f, FMath::Min(Buses[Bus].DuckDb * Duck, Buses[Bus].UnderCallDb * Hush) / 20.0f); }
	// A variation from 0 to Count - 1 that differs from the one before.
	int32 Vary(FName Cue, int32 Count, FRandomStream& Random);

private:
	TMap<FName, int32> Last;
	float Duck = 0.0f, Hush = 0.0f;      // 0 to 1: a warning sounds, a call sounds
};
