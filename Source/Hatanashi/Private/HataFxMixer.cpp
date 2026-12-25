#include "HataFxMixer.h"

int32 FHataMixer::Take(int32 Bus, double Now, double Seconds)
{
	int32 Free = INDEX_NONE, OldestHere = INDEX_NONE, Weakest = INDEX_NONE, Here = 0;
	for (int32 i = 0; i < Voices.Num(); ++i)
	{
		if (!Busy(i, Now))
		{
			Free = Free == INDEX_NONE ? i : Free;
			continue;
		}
		const FVoice& Voice = Voices[i];
		if (Voice.Bus == Bus)
		{
			++Here;
			OldestHere = OldestHere == INDEX_NONE || Voice.Start < Voices[OldestHere].Start ? i : OldestHere;
		}
		if (!IsWarning(Voice.Bus) && Buses[Voice.Bus].Priority >= Buses[Bus].Priority)
		{
			const bool bWeaker = Weakest == INDEX_NONE || Buses[Voice.Bus].Priority > Buses[Voices[Weakest].Bus].Priority
				|| (Buses[Voice.Bus].Priority == Buses[Voices[Weakest].Bus].Priority && Voice.Start < Voices[Weakest].Start);
			Weakest = bWeaker ? i : Weakest;
		}
	}
	int32 Slot = Free != INDEX_NONE ? Free : Weakest;
	if (Here >= Buses[Bus].Voices && !IsWarning(Bus))
	{
		Slot = OldestHere;
	}
	if (Slot != INDEX_NONE)
	{
		Voices[Slot] = {Bus, Now, Now + Seconds};
	}
	return Slot;
}

void FHataMixer::Tick(float DeltaSeconds, double Now)
{
	const int32 Call = BusNamed(TEXT("Call"));
	bool bWarning = false, bCall = false;
	for (int32 i = 0; i < Voices.Num(); ++i)
	{
		bWarning |= Busy(i, Now) && IsWarning(Voices[i].Bus);
		bCall |= Busy(i, Now) && Voices[i].Bus == Call;
	}
	Duck = FMath::Clamp(Duck + DeltaSeconds / (bWarning ? DuckIn : -DuckOut), 0.0f, 1.0f);
	Hush = FMath::Clamp(Hush + DeltaSeconds / (bCall ? DuckIn : -DuckOut), 0.0f, 1.0f);
}

int32 FHataMixer::Vary(FName Cue, int32 Count, FRandomStream& Random)
{
	const int32* Before = Last.Find(Cue);
	int32 Pick = Before && Count > 1 ? Random.RandHelper(Count - 1) : Random.RandHelper(FMath::Max(Count, 1));
	if (Before && Count > 1 && Pick >= *Before)
	{
		++Pick;
	}
	Last.Add(Cue, Pick);
	return Pick;
}
