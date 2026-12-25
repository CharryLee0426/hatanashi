#include "HataFlowOpening.h"
#include "HataFeedback.h"
#include "HataFxDirector.h"
#include "HataFxSound.h"
#include "HataUnits.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace HataOpening
{
const char* const FirstLine = "line_ch1_intro_first_01";
const char* const Glow = "line_ch1_intro_first_03";
const char* const DoorGives = "line_ch1_intro_first_04";
const char* const DraggedAway = "line_ch1_intro_first_06";
const char* const Outside = "line_ch1_intro_first_07";

// The door is beaten in, men in armour come over the threshold, and she is dragged away until she cannot be heard any more.
TConstArrayView<FNoise> Noises()
{
	static const FNoise All[] = {
		{"line_ch1_intro_first_04", 0.0f, TEXT("HornCall"), -16.0f}, {"line_ch1_intro_first_04", 0.9f, TEXT("HitWood"), -6.0f}, {"line_ch1_intro_first_04", 1.5f, TEXT("HitWood"), -2.0f},
		{"line_ch1_intro_first_04", 2.1f, TEXT("GuardBreak"), -2.0f}, {"line_ch1_intro_first_04", 2.35f, TEXT("BodyFall"), 0.0f},
		{"line_ch1_intro_first_05", 0.0f, TEXT("FootWood"), 2.0f}, {"line_ch1_intro_first_05", 0.42f, TEXT("FootWood"), 3.0f}, {"line_ch1_intro_first_05", 0.86f, TEXT("FootWood"), 4.0f},
		{"line_ch1_intro_first_05", 1.3f, TEXT("FootWood"), 4.0f}, {"line_ch1_intro_first_05", 2.0f, TEXT("HitCloth"), -3.0f},
		{"line_ch1_intro_first_06", 0.0f, TEXT("BodyFall"), -2.0f}, {"line_ch1_intro_first_06", 0.5f, TEXT("FootWood"), 1.0f}, {"line_ch1_intro_first_06", 0.95f, TEXT("FootWood"), -1.0f},
		{"line_ch1_intro_first_06", 1.4f, TEXT("FootMud"), -3.0f}, {"line_ch1_intro_first_06", 1.9f, TEXT("FootMud"), -6.0f}, {"line_ch1_intro_first_06", 2.4f, TEXT("FootMud"), -10.0f},
		{"line_ch1_intro_first_06", 2.9f, TEXT("FootMud"), -15.0f}};
	return All;
}

static UHataFxSound* SoundOf(UWorld& World)
{
	const TActorIterator<AHataFxDirector> Director(&World);
	return Director ? Director->Sound() : nullptr;
}

void Play(UWorld& World, const FNoise& Noise)
{
	if (UHataFxSound* Sound = SoundOf(World))
	{
		Sound->PlayFlat(Noise.Cue, Noise.GainDb);
	}
}

void Hush(UWorld& World, const std::string& SceneBegins, const FVector* Fire)
{
	if (UHataFxSound* Sound = SoundOf(World))
	{
		const FString Own = Sound->Entry("ambience", HataUnits::ToText(SceneBegins));
		Sound->Ambience(Own.IsEmpty() ? TEXT("AmbWind") : *Own, Fire ? MakeArrayView(Fire, 1) : TConstArrayView<FVector>());
	}
}

void Unhush(UWorld& World, AHataArena* Arena, const FString& Room)
{
	if (UHataFeedback* Feedback = World.GetSubsystem<UHataFeedback>())
	{
		Feedback->Attach(Arena, Room);
	}
}
}
