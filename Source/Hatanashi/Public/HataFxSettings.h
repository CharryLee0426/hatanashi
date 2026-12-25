#pragma once
#include "CoreMinimal.h"
#include "HataFxSettings.generated.h"

// How strong the feedback is, every value from 0 (off) to 1 (full). The settings screen changes the values and calls Save();
// they take effect at once and are kept in the player's GameUserSettings.ini.
UCLASS(Config = GameUserSettings, ConfigDoNotCheckDefaults)
class HATANASHI_API UHataFxSettings : public UObject
{
	GENERATED_BODY()

public:
	static UHataFxSettings& Get() { return *GetMutableDefault<UHataFxSettings>(); }
	void Save() { SaveConfig(); }

	UPROPERTY(Config) float CameraShake = 1.0f;      // shake and field-of-view kicks
	UPROPERTY(Config) float Rumble = 1.0f;
	UPROPERTY(Config) float Flashes = 1.0f;          // bursts of light on a parry or a broken posture; warnings are never dimmed
	UPROPERTY(Config) float Blood = 1.0f;
	// The loudness of everything together is FHataUiSettings::Volume. Here is only what one kind of sound has against the others.
	UPROPERTY(Config) float EffectsVolume = 1.0f;    // everything in the fight, warnings included
	UPROPERTY(Config) float AmbienceVolume = 1.0f;
	UPROPERTY(Config) float MusicVolume = 1.0f;      // the calls and warnings of a fight are effects: without music nothing is lost that one needs
	UPROPERTY(Config) float InterfaceVolume = 1.0f;
};
