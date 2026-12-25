#include "HataFxSound.h"
#include "HataFxLibrary.h"
#include "HataFxSettings.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "AudioDevice.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundSubmix.h"
#include "Sound/SoundWave.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"

namespace
{
	constexpr int32 FxVoiceCount = 32;                         // more than all bus limits together
	constexpr float FxLoopFadeSeconds = 1.5f;
	constexpr float FxLoudness = 1.78f;                        // +5 dB: brings the busiest fight of the tour to about -23 LUFS, measured on its recording

	// Metres from the player at full strength, and metres further until nothing is left. An archer strikes from 16 m, so
	// warnings keep their full strength up to there.
	struct FHataFxReach { const TCHAR* Bus; float Full, Fade; };
	constexpr FHataFxReach FxReaches[] = {{TEXT("Warning"), 16.0f, 14.0f}, {TEXT("Result"), 9.0f, 24.0f}, {TEXT("Impact"), 5.0f, 24.0f},
		{TEXT("Call"), 24.0f, 40.0f}, {TEXT("Shot"), 12.0f, 60.0f},        // the counts have to be heard from every place in the room, a gun from beyond it
		{TEXT("Swing"), 3.5f, 18.0f}, {TEXT("Foot"), 2.5f, 13.0f}, {TEXT("Ambience"), 1.5f, 11.0f}};

	FSoundAttenuationSettings FxFalloff(FName Bus)
	{
		FSoundAttenuationSettings Out;
		Out.bAttenuate = true;
		Out.bSpatialize = true;
		Out.AttenuationShape = EAttenuationShape::Sphere;
		Out.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Out.dBAttenuationAtMax = -40.0f;
		for (const FHataFxReach& Reach : FxReaches)
		{
			if (Bus == Reach.Bus)
			{
				Out.AttenuationShapeExtents = FVector(Reach.Full * 100.0f);
				Out.FalloffDistance = Reach.Fade * 100.0f;
			}
		}
		Out.NonSpatializedRadiusStart = 180.0f;              // right beside the player a sound must not jump from ear to ear
		Out.NonSpatializedRadiusEnd = 60.0f;
		return Out;
	}
}

FString UHataFxSound::Setup(AActor* InOwner, UHataFxLibrary* InLibrary)
{
	Owner = InOwner;
	Library = InLibrary;
	Random.Initialize(FPlatformTime::Cycles());
#if !UE_BUILD_SHIPPING
	if (FAudioDevice* Device = FParse::Param(FCommandLine::Get(), TEXT("HataMute")) ? Owner->GetWorld()->GetAudioDeviceRaw() : nullptr)
	{
		Device->GetMainSubmixObject().SetSubmixOutputVolume(Owner, 0.0f);        // everything is mixed and has its time, and nobody at this machine hears it
	}
#endif
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/audio/events.json"))))
	{
		return TEXT("Content/Data/audio/events.json is missing; run Tools/Audio/build_audio.py --map");
	}
	if (const hata::Result Read = hata::ParseJson(HataUnits::ToStd(Text), Events); !Read.ok)
	{
		return TEXT("Content/Data/audio/events.json: ") + HataUnits::ToText(Read.error);
	}
	const hata::JsonValue* Buses = Events.Find("buses");
	const hata::JsonValue* Cues = Events.Find("cues");
	if (!Buses || !Cues)
	{
		return TEXT("Content/Data/audio/events.json has no buses or no cues");
	}
	for (const auto& [Name, Bus] : Buses->object)
	{
		Mixer.Buses.Add({FName(HataUnits::ToText(Name)), int32(Bus.Num("priority", 9)), float(Bus.Num("duckDb", 0)), int32(Bus.Num("voices", 1)), float(Bus.Num("underCallDb", 0))});
	}
	FString Missing;
	for (const auto& [Name, Cue] : Cues->object)
	{
		if (Mixer.BusNamed(FName(HataUnits::ToText(Cue.Str("bus", "")))) == INDEX_NONE)
		{
			return FString::Printf(TEXT("cue %s names no known bus"), *HataUnits::ToText(Name));
		}
		for (int32 i = 1; i <= int32(Cue.Num("count", 1)); ++i)
		{
			const FName Asset(FString::Printf(TEXT("S_%s_%02d"), *HataUnits::ToText(Name), i));
			const TObjectPtr<USoundWave>* Wave = Library ? Library->Sounds.Find(Asset) : nullptr;
			if (!Wave || !*Wave)
			{
				Missing += TEXT(" ") + Asset.ToString();
			}
			else if (!Cue.Bool("loop", false) || Cue.Str("bus", "") == "Music")
			{
				UAudioMixerBlueprintLibrary::PrimeSoundForPlayback(*Wave, FOnSoundLoadComplete());     // a warning must not wait for the disk, nor a piece that keeps time
			}
		}
	}
	if (Owner->GetWorld()->GetAudioDeviceRaw())
	{
		Mixer.Voices.SetNum(FxVoiceCount);
		Held.SetNum(FxVoiceCount);
		for (int32 i = 0; i < FxVoiceCount; ++i)
		{
			Voices.Add(NewVoice(*FString::Printf(TEXT("Voice%02d"), i)));
		}
		// No single file reaches full scale, but several at once can.
		Limiter = NewObject<USubmixEffectDynamicsProcessorPreset>(this);
		FSubmixEffectDynamicsProcessorSettings Settings;
		Settings.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter;
		Settings.PeakMode = ESubmixEffectDynamicsPeakMode::Peak;
		Settings.LinkMode = ESubmixEffectDynamicsChannelLinkMode::Peak;
		Settings.ThresholdDb = -3.0f;
		Settings.KneeBandwidthDb = 3.0f;
		Settings.LookAheadMsec = 3.0f;
		Settings.AttackTimeMsec = 1.0f;
		Settings.ReleaseTimeMsec = 80.0f;
		Settings.bAnalogMode = false;
		Limiter->SetSettings(Settings);
		UAudioMixerBlueprintLibrary::ClearMasterSubmixEffects(Owner);        // the one of the room before
		UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(Owner, Limiter);
	}
	return Missing.IsEmpty() ? FString() : TEXT("no asset for") + Missing + TEXT("; run Tools/Editor/import_fx.py");
}

UAudioComponent* UHataFxSound::NewVoice(const TCHAR* Name)
{
	UAudioComponent* Voice = NewObject<UAudioComponent>(Owner, Name);
	Voice->bAutoActivate = false;
	Voice->bAutoDestroy = false;
	Voice->bStopWhenOwnerDestroyed = true;
	Voice->SetupAttachment(Owner->GetRootComponent());
	Voice->RegisterComponent();
	return Voice;
}

float UHataFxSound::BusVolume(FName Bus) const
{
	const UHataFxSettings& S = UHataFxSettings::Get();
	const float Own = Bus == TEXT("Ui") ? S.InterfaceVolume : Bus == TEXT("Ambience") ? S.AmbienceVolume : Bus == TEXT("Music") ? S.MusicVolume : S.EffectsVolume;
	return FxLoudness * FMath::Clamp(Own, 0.0f, 1.0f);
}

FString UHataFxSound::Entry(const char* Table, const FString& Key, const char* Field) const
{
	const hata::JsonValue* Rows = Events.Find(Table);
	const hata::JsonValue* Row = Rows && !Key.IsEmpty() ? Rows->Find(HataUnits::ToStd(Key)) : Rows;
	if (!Row)
	{
		return FString();
	}
	return HataUnits::ToText(Row->kind == hata::JsonValue::Kind::String ? Row->string : Row->Str(Field, ""));
}

float UHataFxSound::Number(const char* Table, const char* Field, float Otherwise, const char* Key) const
{
	const hata::JsonValue* Rows = Events.Find(Table);
	const hata::JsonValue* Row = Rows && Key ? Rows->Find(Key) : Rows;
	return Row ? float(Row->Num(Field, Otherwise)) : Otherwise;
}

FString UHataFxSound::CallOf(int32 Row, int32 Count) const
{
	const hata::JsonValue* Rows = Events.Find("calls");
	const std::vector<std::string> Cues = Rows ? Rows->StrList(Row == 1 ? "Low" : Row == 3 ? "High" : "Mid") : std::vector<std::string>();
	return Count >= 0 && Count < int32(Cues.size()) ? HataUnits::ToText(Cues[Count]) : FString();
}

bool UHataFxSound::Says(const char* Table, const FString& Key, const char* Field) const
{
	const hata::JsonValue* Rows = Events.Find(Table);
	const hata::JsonValue* Row = Rows ? Rows->Find(HataUnits::ToStd(Key)) : nullptr;
	return Row && Row->Bool(Field, false);
}

TArray<FString> UHataFxSound::Several(const char* Table, const FString& Key, const char* Field) const
{
	const hata::JsonValue* Rows = Events.Find(Table);
	const hata::JsonValue* Row = Rows && !Key.IsEmpty() ? Rows->Find(HataUnits::ToStd(Key)) : Rows;
	TArray<FString> Out;
	for (const std::string& One : Row ? Row->StrList(Field) : std::vector<std::string>())
	{
		Out.Add(HataUnits::ToText(One));
	}
	return Out;
}

float UHataFxSound::SyncMs(const FString& Cue) const
{
	const hata::JsonValue* Cues = Events.Find("cues");
	const hata::JsonValue* Row = Cues ? Cues->Find(HataUnits::ToStd(Cue)) : nullptr;
	return Row ? float(Row->Num("syncMs", 0.0)) : 0.0f;
}

FString UHataFxSound::SwingFor(const FString& Telegraph, float ArcDegrees) const
{
	const hata::JsonValue* Rule = Events.Find("swing");
	if (!Rule)
	{
		return FString();
	}
	for (const std::string& Kind : Rule->StrList("heavyTelegraphs"))
	{
		if (Telegraph == HataUnits::ToText(Kind))
		{
			return HataUnits::ToText(Rule->Str("heavy", ""));
		}
	}
	return HataUnits::ToText(Rule->Str(ArcDegrees <= Rule->Num("narrowArcMaxDegrees", 45.0) ? "narrowArc" : "otherwise", ""));
}

int32 UHataFxSound::ChargePlantTicks() const
{
	const hata::JsonValue* Rule = Events.Find("chargeWindup");
	return Rule ? int32(Rule->Num("plantTicksBeforeActive", 12)) : 12;
}

int32 UHataFxSound::PlayAt(const FString& Cue, const FVector& Where, float SkipMs, float GainDb, USceneComponent* Follow) { return Play(Cue, &Where, SkipMs, GainDb, Follow); }
int32 UHataFxSound::PlayFlat(const FString& Cue, float GainDb) { return Play(Cue, nullptr, 0.0f, GainDb, nullptr); }

int32 UHataFxSound::Play(const FString& Cue, const FVector* Where, float SkipMs, float GainDb, USceneComponent* Follow)
{
	const hata::JsonValue* Cues = Events.Find("cues");
	const hata::JsonValue* Row = Cues ? Cues->Find(HataUnits::ToStd(Cue)) : nullptr;
	if (!Row || !Library)
	{
		return 0;
	}
	const FName BusName(HataUnits::ToText(Row->Str("bus", "")));
	const int32 Bus = Mixer.BusNamed(BusName), Pick = Mixer.Vary(FName(Cue), int32(Row->Num("count", 1)), Random);
	const TObjectPtr<USoundWave>* Wave = Library->Sounds.Find(FName(FString::Printf(TEXT("S_%s_%02d"), *Cue, Pick + 1)));
	if (Bus == INDEX_NONE || !Wave || !*Wave || Voices.Num() == 0)
	{
		return 0;
	}
	const double Now = Owner->GetWorld()->GetRealTimeSeconds();
	if (!Mixer.IsWarning(Bus))
	{
		// One swing that meets three men gives three events in one tick. The same sound three times over is only louder.
		int32 Twins = 0;
		for (int32 i = 0; i < Held.Num(); ++i)
		{
			Twins += Mixer.Busy(i, Now) && Held[i].Cue == Cue && Now - Mixer.Voices[i].Start < 0.03;
		}
		if (Twins >= 2)
		{
			return 0;
		}
	}
	const double Length = FMath::Max(0.05, double((*Wave)->GetDuration()) - SkipMs / 1000.0);
	const int32 Slot = Mixer.Take(Bus, Now, Length);
	if (Slot == INDEX_NONE)
	{
		return 0;
	}
	UAudioComponent* Voice = Voices[Slot];
	Voice->Stop();
	Voice->SetSound(*Wave);
	Voice->bAllowSpatialization = Where != nullptr;
	Voice->bOverrideAttenuation = Where != nullptr;
	if (Where)
	{
		Voice->AttenuationOverrides = FxFalloff(BusName);
		Voice->SetWorldLocation(*Where);
	}
	Voice->SetUISound(BusName == TEXT("Ui"));                // the menu speaks while the game is paused
	Voice->bOverridePriority = true;
	Voice->Priority = 100.0f - 12.0f * Mixer.Buses[Bus].Priority;
	// A warning has to be recognised, and two strokes in one file have their own ticks, so only the other sounds vary beyond their files.
	const bool bVaries = !Mixer.IsWarning(Bus) && BusName != TEXT("Ui") && !Row->Bool("steady", false);
	Voice->SetPitchMultiplier(bVaries ? Random.FRandRange(0.965f, 1.035f) : 1.0f);
	FHeld& Mine = Held[Slot];
	Mine = {++Tickets, FMath::Pow(10.0f, (GainDb + (bVaries ? Random.FRandRange(-1.5f, 0.0f) : 0.0f)) / 20.0f), -1.0f, Follow, Cue};
	Mine.Shown = Mine.Gain * Mixer.DuckGain(Bus) * BusVolume(BusName);
	Voice->SetVolumeMultiplier(Mine.Shown);
	Voice->Play(SkipMs / 1000.0f);
	UE_LOG(LogHata, Verbose, TEXT("HATA_SOUND %s %s from %.0f ms at %.2f"), *BusName.ToString(), *(*Wave)->GetName(), SkipMs, Mine.Shown);     // read by Tools/Audio/check_mix.py
	return Mine.Ticket;
}

void UHataFxSound::Stop(int32 Ticket, float FadeMs)
{
	const int32 Slot = Ticket > 0 ? Held.IndexOfByPredicate([Ticket](const FHeld& One) { return One.Ticket == Ticket; }) : INDEX_NONE;
	if (Slot == INDEX_NONE || !Mixer.Busy(Slot, Owner->GetWorld()->GetRealTimeSeconds()))
	{
		return;
	}
	Voices[Slot]->FadeOut(FadeMs / 1000.0f, 0.0f);
	Mixer.Voices[Slot].End = Owner->GetWorld()->GetRealTimeSeconds() + FadeMs / 1000.0;
	Held[Slot].Ticket = 0;
}

void UHataFxSound::Ambience(const FString& Cue, TConstArrayView<FVector> Fires)
{
	UE_LOG(LogHata, Verbose, TEXT("HATA_AMBIENCE %s, %d fires"), *Cue, Fires.Num());
	for (UAudioComponent* Loop : Loops)
	{
		Loop->DestroyComponent();
	}
	Loops.Reset();
	LoopGains.Reset();
	LoopFade = 0.0f;
	if (Voices.Num() == 0)
	{
		return;
	}
	const int32 Bus = Mixer.BusNamed(TEXT("Ambience")), Most = Bus == INDEX_NONE ? 0 : Mixer.Buses[Bus].Voices;
	const auto Add = [this](const FString& Name, const FVector* Where, float Gain)
	{
		const TObjectPtr<USoundWave>* Wave = Library ? Library->Sounds.Find(FName(FString::Printf(TEXT("S_%s_01"), *Name))) : nullptr;
		if (Wave && *Wave)
		{
			UAudioComponent* Loop = NewVoice(*MakeUniqueObjectName(Owner, UAudioComponent::StaticClass(), TEXT("Loop")).ToString());
			Loop->SetSound(*Wave);
			Loop->bAllowSpatialization = Loop->bOverrideAttenuation = Where != nullptr;
			if (Where)
			{
				Loop->AttenuationOverrides = FxFalloff(TEXT("Ambience"));
				Loop->SetWorldLocation(*Where);
			}
			Loop->SetVolumeMultiplier(0.0f);
			Loop->Play(Random.FRandRange(0.0f, FMath::Max(0.0f, (*Wave)->GetDuration() - 1.0f)));     // two fires must not crackle in step
			Loops.Add(Loop);
			LoopGains.Add(Gain);
		}
	};
	Add(Cue, nullptr, 1.0f);
	const FString Fire = TEXT("AmbFire");
	for (int32 i = 0; i < Fires.Num() && Loops.Num() < Most; ++i)
	{
		Add(Fire, &Fires[i], 2.0f);                          // close to a basket the crackle stands above the room
	}
}

void UHataFxSound::Music(const FString& Cue, float FromSeconds, float FadeSeconds, float GainDb)
{
	const float Fade = 1.0f / FMath::Max(FadeSeconds, 0.02f);
	for (FTune& Old : Tunes)
	{
		Old.PerSecond = -Fade;
	}
	Tune.Reset();
	const TObjectPtr<USoundWave>* Wave = Library && !Cue.IsEmpty() ? Library->Sounds.Find(FName(FString::Printf(TEXT("S_%s_01"), *Cue))) : nullptr;
	if (!Wave || !*Wave || Voices.Num() == 0)
	{
		return;
	}
	UAudioComponent* Voice = NewVoice(*MakeUniqueObjectName(Owner, UAudioComponent::StaticClass(), TEXT("Tune")).ToString());
	Voice->SetSound(*Wave);
	Voice->bAllowSpatialization = false;
	Voice->bOverridePriority = true;
	Voice->Priority = 90.0f;                                 // it is long, so nobody would miss it more if the device dropped it
	Voice->SetVolumeMultiplier(0.0f);
	Voice->Play(FMath::Fmod(FMath::Max(FromSeconds, 0.0f), FMath::Max((*Wave)->GetDuration(), 0.1f)));
	TuneVoices.Add(Voice);
	Tunes.Add({Owner->GetWorld()->GetAudioTimeSeconds() - FromSeconds, 0.0f, Fade, FMath::Pow(10.0f, GainDb / 20.0f)});
	Tune = Cue;
	UE_LOG(LogHata, Verbose, TEXT("HATA_SOUND Music %s from %.2f s"), *Cue, FromSeconds);
}

float UHataFxSound::Seconds(const FString& Cue) const
{
	const TObjectPtr<USoundWave>* Wave = Library && !Cue.IsEmpty() ? Library->Sounds.Find(FName(FString::Printf(TEXT("S_%s_01"), *Cue))) : nullptr;
	return Wave && *Wave ? (*Wave)->GetDuration() : 0.0f;
}

double UHataFxSound::MusicSeconds() const
{
	return Tune.IsEmpty() || Tunes.IsEmpty() ? 0.0 : Owner->GetWorld()->GetAudioTimeSeconds() - Tunes.Last().Began;
}

void UHataFxSound::Tick(float DeltaSeconds)
{
	if (Voices.Num() == 0)
	{
		return;
	}
	const double Now = Owner->GetWorld()->GetRealTimeSeconds();
	Mixer.Tick(DeltaSeconds, Now);
	for (int32 i = 0; i < Voices.Num(); ++i)
	{
		if (!Mixer.Busy(i, Now) || Held[i].Ticket == 0)
		{
			continue;
		}
		const int32 Bus = Mixer.Voices[i].Bus;
		const float Wanted = Held[i].Gain * Mixer.DuckGain(Bus) * BusVolume(Mixer.Buses[Bus].Name);
		if (FMath::Abs(Wanted - Held[i].Shown) > 0.004f)
		{
			Held[i].Shown = Wanted;
			Voices[i]->SetVolumeMultiplier(Wanted);
		}
		if (const USceneComponent* Follow = Held[i].Follow.Get())
		{
			Voices[i]->SetWorldLocation(Follow->GetComponentLocation());
		}
	}
	const int32 Bus = Mixer.BusNamed(TEXT("Ambience"));
	LoopFade = FMath::Min(1.0f, LoopFade + DeltaSeconds / FxLoopFadeSeconds);
	for (int32 i = 0; i < Loops.Num(); ++i)
	{
		Loops[i]->SetVolumeMultiplier(LoopGains[i] * LoopFade * Mixer.DuckGain(Bus) * BusVolume(TEXT("Ambience")));
	}
	const int32 Score = Mixer.BusNamed(TEXT("Music"));
	for (int32 i = Tunes.Num() - 1; i >= 0 && Score != INDEX_NONE; --i)
	{
		Tunes[i].Gain = FMath::Clamp(Tunes[i].Gain + Tunes[i].PerSecond * DeltaSeconds, 0.0f, 1.0f);
		if (Tunes[i].Gain <= 0.0f && Tunes[i].PerSecond < 0.0f)
		{
			TuneVoices[i]->DestroyComponent();
			TuneVoices.RemoveAt(i);
			Tunes.RemoveAt(i);
			continue;
		}
		TuneVoices[i]->SetVolumeMultiplier(Tunes[i].Gain * Tunes[i].Level * Mixer.DuckGain(Score) * BusVolume(TEXT("Music")));
	}
}
