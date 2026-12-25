// Hata.Fx: the parts of the feedback that can be checked without a picture or a loudspeaker.
#include "HataFxCamera.h"
#include "HataFxMixer.h"
#include "HataFxPalette.h"
#include "HataFxSettings.h"
#include "HataFxSound.h"
#include "HataUnits.h"
#include "Camera/CameraTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr auto FxTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	FHataMixer FxTestMixer(int32 Voices)
	{
		FHataMixer Out;
		Out.Buses = {{TEXT("Warning"), 0, 0.0f, 4}, {TEXT("Impact"), 2, -5.0f, 3}, {TEXT("Foot"), 5, -10.0f, 2}};
		Out.Voices.SetNum(Voices);
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxVoices, "Hata.Fx.Voices", FxTestFlags)
bool FHataFxVoices::RunTest(const FString&)
{
	FHataMixer M = FxTestMixer(6);
	const int32 First = M.Take(1, 0.0, 1.0);
	M.Take(1, 0.1, 1.0);
	M.Take(1, 0.2, 1.0);
	TestEqual(TEXT("a full bus gives up its oldest sound"), M.Take(1, 0.3, 1.0), First);
	M.Take(2, 0.3, 1.0);
	M.Take(2, 0.3, 1.0);
	const int32 Sixth = M.Take(0, 0.4, 1.0);
	TestTrue(TEXT("the last free voice goes to a warning"), Sixth != INDEX_NONE);
	for (int32 i = 0; i < 5; ++i)
	{
		const int32 Slot = M.Take(0, 0.5 + 0.01 * i, 1.0);
		TestTrue(TEXT("a warning takes a voice from any other sound, beyond the limit of its bus too"), Slot != INDEX_NONE && Slot != Sixth);
	}
	TestEqual(TEXT("nothing takes a voice from a warning"), M.Take(1, 0.6, 1.0), int32(INDEX_NONE));
	TestTrue(TEXT("a voice is free again when its sound has ended"), M.Take(1, 3.0, 1.0) != INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxDucking, "Hata.Fx.Ducking", FxTestFlags)
bool FHataFxDucking::RunTest(const FString&)
{
	FHataMixer M = FxTestMixer(4);
	M.Take(0, 0.0, 0.5);
	M.Tick(0.02f, 0.01);
	TestEqual(TEXT("impacts are 5 dB down after 20 ms"), M.DuckGain(1), FMath::Pow(10.0f, -0.25f), 0.001f);
	TestEqual(TEXT("the warning itself is not"), M.DuckGain(0), 1.0f, 0.001f);
	M.Tick(0.075f, 0.6);
	TestTrue(TEXT("they return slowly"), M.DuckGain(1) < 0.8f);
	M.Tick(0.075f, 0.7);
	TestEqual(TEXT("and fully after 150 ms"), M.DuckGain(1), 1.0f, 0.001f);

	// The count of the second phase falls on the volley of the next row: the guns draw back, a warning does not, and nothing is taken twice.
	const int32 Call = M.Buses.Add({TEXT("Call"), 1, -7.0f, 3}), Shot = M.Buses.Add({TEXT("Shot"), 2, -9.0f, 4, -6.0f});
	M.Take(Call, 1.0, 0.3);
	M.Tick(0.02f, 1.01);
	TestEqual(TEXT("guns are 6 dB down under a call"), M.DuckGain(Shot), FMath::Pow(10.0f, -0.3f), 0.001f);
	TestEqual(TEXT("a group that nobody told to is not"), M.DuckGain(1), 1.0f, 0.001f);
	TestEqual(TEXT("nor is the call"), M.DuckGain(Call), 1.0f, 0.001f);
	M.Take(0, 1.02, 0.5);
	M.Tick(0.02f, 1.03);
	TestEqual(TEXT("a warning on top of it takes them down to its own mark, not further"), M.DuckGain(Shot), FMath::Pow(10.0f, -0.45f), 0.001f);
	TestEqual(TEXT("and the call with them"), M.DuckGain(Call), FMath::Pow(10.0f, -0.35f), 0.001f);
	M.Tick(0.15f, 2.0);
	TestEqual(TEXT("afterwards the guns are back"), M.DuckGain(Shot), 1.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxVariation, "Hata.Fx.Variation", FxTestFlags)
bool FHataFxVariation::RunTest(const FString&)
{
	FHataMixer M = FxTestMixer(1);
	FRandomStream Random(7);
	int32 Last = -1, Repeats = 0, Heard = 0;
	for (int32 i = 0; i < 300; ++i)
	{
		const int32 Pick = M.Vary(TEXT("Cue"), 4, Random);
		Repeats += Pick == Last;
		Heard |= 1 << Pick;
		Last = Pick;
	}
	TestEqual(TEXT("no variation follows itself"), Repeats, 0);
	TestEqual(TEXT("all four are used"), Heard, 15);
	TestEqual(TEXT("a cue with one file repeats"), M.Vary(TEXT("Single"), 1, Random), M.Vary(TEXT("Single"), 1, Random));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxWarnings, "Hata.Fx.Warnings", FxTestFlags)
bool FHataFxWarnings::RunTest(const FString&)
{
	// Each kind of warning has a sound, a shape and a colour of its own.
	FString Text;
	hata::JsonValue Events;
	if (!TestTrue(TEXT("the event map is there"), FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/audio/events.json")))
		&& hata::ParseJson(HataUnits::ToStd(Text), Events).ok))
	{
		return false;
	}
	TSet<FString> Cues;
	TSet<int32> Shapes;
	TArray<FLinearColor> Colours;
	const hata::JsonValue* Rows = Events.Find("telegraph");
	for (hata::Telegraph Kind : {hata::Telegraph::Normal, hata::Telegraph::Heavy, hata::Telegraph::Unparryable, hata::Telegraph::Undodgeable, hata::Telegraph::Charge, hata::Telegraph::Projectile})
	{
		const HataPalette::FWarning Look = HataPalette::Of(Kind);
		const hata::JsonValue* Row = Rows ? Rows->Find(HataUnits::ToStd(Look.Name)) : nullptr;
		const FString Cue = !Row ? FString() : HataUnits::ToText(Row->kind == hata::JsonValue::Kind::String ? Row->string : Row->Str("play", ""));
		TestFalse(FString::Printf(TEXT("%s has a sound"), Look.Name), Cue.IsEmpty());
		Cues.Add(Cue);
		Shapes.Add(Look.Kind);
		for (const FLinearColor& Other : Colours)
		{
			TestTrue(FString::Printf(TEXT("%s has a colour of its own"), Look.Name), FLinearColor::Dist(Other, Look.Colour) > 0.25f);
		}
		Colours.Add(Look.Colour);
	}
	// The range and the platform of chapter 2 have white lines painted on their earth. Without red or without green in his sight (Machado 2009, all
	// of it gone) the line of a gun must still be blue beside them: that is, clearly less red and green than blue, where lime has as much of each.
	const FLinearColor Line = HataPalette::Of(hata::Telegraph::Projectile).Colour;
	const FVector3f Sights[][3] = {{{0.152286f, 1.052583f, -0.204868f}, {0.114503f, 0.786281f, 0.099216f}, {-0.003882f, -0.048116f, 1.051998f}},
		{{0.367322f, 0.860646f, -0.227968f}, {0.280085f, 0.672501f, 0.047413f}, {-0.011820f, 0.042940f, 0.968881f}}};
	for (const FVector3f (&Sight)[3] : Sights)
	{
		const auto Seen = [&Sight](const FLinearColor& C, int32 i) { return FVector3f::DotProduct(Sight[i], FVector3f(C.R, C.G, C.B)); };
		TestTrue(TEXT("the line of a gun is not the colour of lime for anybody"), Seen(Line, 2) > 1.7f * FMath::Max(Seen(Line, 0), Seen(Line, 1)));
		TestTrue(TEXT("and lime is not blue"), Seen(HataPalette::Lime, 2) < 1.1f * FMath::Max(Seen(HataPalette::Lime, 0), Seen(HataPalette::Lime, 1)));
	}
	TestEqual(TEXT("six sounds"), Cues.Num(), 6);
	TestEqual(TEXT("six shapes"), Shapes.Num(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxShake, "Hata.Fx.Shake", FxTestFlags)
bool FHataFxShake::RunTest(const FString&)
{
	UHataFxSettings& Settings = UHataFxSettings::Get();
	const float Before = Settings.CameraShake;
	const auto Moved = [](float Setting, int32 Kicks)
	{
		UHataFxSettings::Get().CameraShake = Setting;
		UHataFxCamera* Fx = NewObject<UHataFxCamera>();
		for (int32 i = 0; i < Kicks; ++i)
		{
			Fx->Kick({FVector(6.0, 0.0, 0.0), 1.0f, 3.0f, 0.3f});
		}
		double Most = 0.0;
		for (int32 i = 0; i < 30; ++i)
		{
			FMinimalViewInfo View;
			Fx->ModifyCamera(1.0f / 60.0f, View);
			Most = FMath::Max(Most, View.Location.Length());
		}
		return Most;
	};
	const double Full = Moved(1.0f, 1), Half = Moved(0.5f, 1);
	TestTrue(TEXT("a kick moves the camera"), Full > 3.0);
	TestEqual(TEXT("half the setting is half the way"), Half, Full * 0.5, 0.01);
	TestEqual(TEXT("off is off"), Moved(0.0f, 1), 0.0);
	TestTrue(TEXT("many kicks at once stay within 9 cm"), Moved(1.0f, 12) <= 9.01);
	Settings.CameraShake = Before;
	return true;
}

#endif
