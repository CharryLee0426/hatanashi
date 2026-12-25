#pragma once
#include "CoreMinimal.h"
#include "Hata/Narrative.h"

class AHataArena;

// The night of the raid. AHataNight shows it. When that has no map, or when the game was closed in the middle of it, its lines are
// spoken over black and what happens around them is only heard. In either case he is seen when he stands outside.
namespace HataOpening
{
	extern const char* const FirstLine;
	extern const char* const Glow;                   // his sister sees a light outside
	extern const char* const DoorGives;
	extern const char* const DraggedAway;            // his sister, calling
	extern const char* const Outside;                // the line that is spoken in front of the house

	struct FNoise { const char* Line; float After; const TCHAR* Cue; float GainDb; };
	TConstArrayView<FNoise> Noises();
	void Play(UWorld& World, const FNoise& Noise);
	// What is heard under a scene over black in place of the sounds of the room: the row of its first line in the table "ambience" of the
	// event map, or a quiet night without one. A fire may burn somewhere outside.
	void Hush(UWorld& World, const std::string& SceneBegins, const FVector* Fire);
	void Unhush(UWorld& World, AHataArena* Arena, const FString& Room);
}
