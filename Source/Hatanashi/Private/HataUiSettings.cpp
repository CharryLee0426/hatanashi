#include "HataUiSettings.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Misc/ConfigCacheIni.h"

// Named, because in a unity build an anonymous namespace is shared with other files.
namespace HataUiSettingsFile
{
	const TCHAR* const Section = TEXT("Hatanashi.Ui");
	bool bLoaded = false;
	FHataUiSettings Current;

	void Apply()
	{
		if (FAudioDevice* Audio = GEngine ? GEngine->GetMainAudioDeviceRaw() : nullptr)
		{
			Audio->SetTransientPrimaryVolume(Current.Volume);
		}
	}

	void Tidy(FHataUiSettings& S)
	{
		S.Volume = FMath::Clamp(S.Volume, 0.0f, 1.0f);
		S.LookSpeed = FMath::Clamp(S.LookSpeed, 0.2f, 3.0f);
		S.TextScale = FMath::Clamp(S.TextScale, 0.9f, 1.3f);
	}
}

const FHataUiSettings& FHataUiSettings::Get()
{
	using namespace HataUiSettingsFile;
	if (!bLoaded && GConfig)
	{
		bLoaded = true;
		GConfig->GetFloat(Section, TEXT("Volume"), Current.Volume, GGameUserSettingsIni);
		GConfig->GetFloat(Section, TEXT("LookSpeed"), Current.LookSpeed, GGameUserSettingsIni);
		GConfig->GetBool(Section, TEXT("InvertLook"), Current.bInvertLook, GGameUserSettingsIni);
		GConfig->GetFloat(Section, TEXT("TextScale"), Current.TextScale, GGameUserSettingsIni);
		GConfig->GetBool(Section, TEXT("KeyHints"), Current.bKeyHints, GGameUserSettingsIni);
		GConfig->GetBool(Section, TEXT("Lessons"), Current.bLessons, GGameUserSettingsIni);
		GConfig->GetBool(Section, TEXT("ParryWords"), Current.bParryWords, GGameUserSettingsIni);
		GConfig->GetBool(Section, TEXT("HelpingHand"), Current.bHelpingHand, GGameUserSettingsIni);
		Tidy(Current);
	}
	return Current;
}

void FHataUiSettings::Set(const FHataUiSettings& Wanted, bool bSave)
{
	using namespace HataUiSettingsFile;
	Get();
	Current = Wanted;
	Tidy(Current);
	Apply();
	if (bSave && GConfig)
	{
		GConfig->SetFloat(Section, TEXT("Volume"), Current.Volume, GGameUserSettingsIni);
		GConfig->SetFloat(Section, TEXT("LookSpeed"), Current.LookSpeed, GGameUserSettingsIni);
		GConfig->SetBool(Section, TEXT("InvertLook"), Current.bInvertLook, GGameUserSettingsIni);
		GConfig->SetFloat(Section, TEXT("TextScale"), Current.TextScale, GGameUserSettingsIni);
		GConfig->SetBool(Section, TEXT("KeyHints"), Current.bKeyHints, GGameUserSettingsIni);
		GConfig->SetBool(Section, TEXT("Lessons"), Current.bLessons, GGameUserSettingsIni);
		GConfig->SetBool(Section, TEXT("ParryWords"), Current.bParryWords, GGameUserSettingsIni);
		GConfig->SetBool(Section, TEXT("HelpingHand"), Current.bHelpingHand, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}
