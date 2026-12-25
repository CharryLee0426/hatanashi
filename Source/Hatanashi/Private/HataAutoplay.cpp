#include "HataAutoplay.h"
#include "HataArena.h"
#include "HataAutoplayBrain.h"
#include "HataCharacter.h"
#include "HataSession.h"
#include "HataSmoke.h"
#include "HataFighter.h"
#include "HataUnits.h"
#include "HataViewCheck.h"
#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "RHIGlobals.h"
#include "RenderTimer.h"
#include "Scalability.h"
#include "DynamicRHI.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

using EAsk = UHataFlow::EAsk;
using EStage = UHataFlow::EStage;

namespace
{
	constexpr int32 FramesPerSecond = 60;
	constexpr int64 PatienceFrames = 240 * FramesPerSecond;      // of play without anything happening
	constexpr int32 MostRuns = 12;
	constexpr int32 MostTalks = 6;
	constexpr double NearAFoe = 750.0;                          // whoever is so near gets fought before anybody knocks at a door

	// A banner that has been won stays where it is, so he goes for it only from so far away from the one who wants to keep it from him.
	constexpr float LordFarOff = 4.0f;

	struct FButton { const TCHAR* Act; FKey Keyboard, Pad; };
	const FButton BotButtons[] = {
		{TEXT("Light"), EKeys::J, EKeys::Gamepad_FaceButton_Left}, {TEXT("Thrust"), EKeys::Q, EKeys::Gamepad_RightShoulder}, {TEXT("Heavy"), EKeys::K, EKeys::Gamepad_FaceButton_Top},
		{TEXT("Dodge"), EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom}, {TEXT("Guard"), EKeys::LeftShift, EKeys::Gamepad_LeftShoulder}, {TEXT("Brace"), EKeys::F, EKeys::Gamepad_LeftTrigger},
		{TEXT("LockOn"), EKeys::Tab, EKeys::Gamepad_RightThumbstick}, {TEXT("Interact"), EKeys::E, EKeys::Gamepad_FaceButton_Right}, {TEXT("Plant"), EKeys::R, EKeys::Gamepad_RightTrigger}, {TEXT("Pause"), EKeys::Escape, EKeys::Gamepad_Special_Right},
		{TEXT("Confirm"), EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom}, {TEXT("NextChoice"), EKeys::Right, EKeys::Gamepad_DPad_Right}, {TEXT("PreviousChoice"), EKeys::Left, EKeys::Gamepad_DPad_Left},
		{TEXT("UpperChoice"), EKeys::Up, EKeys::Gamepad_DPad_Up}, {TEXT("LowerChoice"), EKeys::Down, EKeys::Gamepad_DPad_Down},
		{TEXT("OrderVolley"), EKeys::One, EKeys::Gamepad_DPad_Left}, {TEXT("OrderCharge"), EKeys::Two, EKeys::Gamepad_DPad_Up}, {TEXT("OrderShield"), EKeys::Three, EKeys::Gamepad_DPad_Right},
		{TEXT("Forward"), EKeys::W, FKey()}, {TEXT("Back"), EKeys::S, FKey()}, {TEXT("Left"), EKeys::A, FKey()}, {TEXT("Right"), EKeys::D, FKey()},
	};
	bool IsChapter(const FString& Name) { return Name.Len() == 3 && Name.StartsWith(TEXT("ch")) && Name[2] >= TEXT('2') && Name[2] <= TEXT('5'); }
	const TCHAR* NameOf(EAsk Ask)
	{
		switch (Ask)
		{
			case EAsk::None: return TEXT("none");
			case EAsk::Title: return TEXT("title");
			case EAsk::Dialogue: return TEXT("dialogue");
			case EAsk::Cards: return TEXT("cards");
			case EAsk::Doors: return TEXT("doors");
			case EAsk::Death: return TEXT("death");
			case EAsk::Promotion: return TEXT("promotion");
			case EAsk::Pause: return TEXT("pause");
			case EAsk::Chapters: return TEXT("chapters");
			case EAsk::Start: return TEXT("start");
			case EAsk::Writing: return TEXT("writing");
		}
		return TEXT("");
	}
}

struct FHataBannerHand { hata::autoplay::Bannerman Man; bool bDown = false; hata::autoplay::Orderly Orders; };
struct FHataEyes { hata::autoplay::View View; };

// ---- Life -------------------------------------------------------------------------------------------------------------------

bool UHataAutoplay::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Wanted;
	return Super::ShouldCreateSubsystem(Outer) && FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplay="), Wanted);
}

UHataFlow* UHataAutoplay::Flow() const { return GetGameInstance()->GetSubsystem<UHataFlow>(); }
UHataSession* UHataAutoplay::Session() const { return GetGameInstance()->GetSubsystem<UHataSession>(); }

void UHataAutoplay::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UHataSession>();
	Collection.InitializeDependency<UHataFlow>();
	FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplay="), Script);
	FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplayPart="), Part);
	bFast = FParse::Param(FCommandLine::Get(), TEXT("HataAutoplayFast"));
	bDraws = FApp::CanEverRender();
	bFilmed = bDraws && FParse::Param(FCommandLine::Get(), TEXT("HataMovie"));      // HataMovie.h; every frame has to be drawn then
	bProfile = bDraws && FParse::Param(FCommandLine::Get(), TEXT("HataAutoplayProfile"));
	Line(TEXT("START"), FString::Printf(TEXT("%s part %d, %s, %s"), *Script, Part, bFast ? TEXT("fixed 60 Hz steps, as fast as the machine can") : TEXT("in real time"), bDraws ? TEXT("with a screen") : TEXT("without a screen")));
	if (!Session()->ContentError().IsEmpty())
	{
		Finish(false, TEXT("the data of the game cannot be read: ") + Session()->ContentError());
		return;
	}
	FString Which;                                                // the chapter that a script names, alone or behind what it does there
	if (IsChapter(Script)) { Kind = TEXT("chapter"); Which = Script; } else if (!Script.Split(TEXT("_"), &Kind, &Which)) { Kind = Script; }
	const TCHAR* const Kinds[] = {TEXT("slice"), TEXT("boss"), TEXT("death"), TEXT("save"), TEXT("chapter"), TEXT("ferry"), TEXT("damage"), TEXT("ending"), TEXT("game")};
	bLater = !Which.IsEmpty();
	const bool bNames = Kind == TEXT("chapter") || Kind == TEXT("ferry") || (Kind == TEXT("save") && bLater);
	if (!MakeArrayView(Kinds).Contains(Kind) || bNames != bLater || (bLater && !IsChapter(Which)))
	{
		Finish(false, TEXT("there is no such script"));
		return;
	}
	const hata::RunContent& Content = Session()->Content();
	const hata::ChapterDef* Wanted = bLater ? Session()->FindChapter(HataUnits::ToStd(Which)) : Content.chapters.empty() ? nullptr : &Content.chapters.front();
	if (!Wanted)
	{
		Finish(false, bLater ? FString::Printf(TEXT("there is no content for chapter %c yet: no chapter with the id %s in Content/Data/run"), Which[2], *Which) : TEXT("the data has no chapter"));
		return;
	}
	const bool bToTheEnd = Kind == TEXT("ending") || Kind == TEXT("game");
	if (bToTheEnd && !hata::IsLast(Content.chapters.back()))
	{
		Finish(false, TEXT("the chapter with the ending is not in this game"));
		return;
	}
	Take(Kind == TEXT("ending") ? Content.chapters.back() : *Wanted);
	if (Kind != TEXT("save") || Part == 1)
	{
		// This slot belongs to the unattended player alone.
		for (const TCHAR* Suffix : {TEXT(""), TEXT(".bak"), TEXT(".tmp"), TEXT(".expect")})
		{
			IFileManager::Get().Delete(*(Session()->SaveFile() + Suffix));
		}
		IFileManager::Get().Delete(*Session()->RecordFile());
	}
	if (bFast)
	{
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FApp::SetBenchmarking(true);             // the engine then neither waits for the screen nor smooths frame times
	}
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetHandleDeviceInputWhenApplicationNotActive(true);
	}
	if (bLater && Part == 1)
	{
		PretendCleared();
	}
	if (Kind == TEXT("ending") && !PretendFallen())
	{
		return;
	}
	if (Kind == TEXT("damage") && !DamageTheSave())
	{
		return;
	}
	Flow()->OnMilestone.AddUObject(this, &UHataAutoplay::HandleMilestone);
	FCoreDelegates::OnBeginFrame.AddUObject(this, &UHataAutoplay::BeginFrame);
	UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &UHataAutoplay::KeepPicture);
}

void UHataAutoplay::Deinitialize()
{
	FCoreDelegates::OnBeginFrame.RemoveAll(this);
	UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
	if (!bOver)
	{
		Line(TEXT("FAIL"), Script + TEXT(": the game was closed before the script had ended"));
	}
	Super::Deinitialize();
}

// A later chapter begins at the ferry, with the save of somebody who has cleared the ones before it.
void UHataAutoplay::PretendCleared()
{
	hata::Profile& Profile = Session()->Edit();
	Profile = hata::Profile{};
	Profile.rank = Chapter.startRank;
	Profile.runs = 1;
	for (const hata::ChapterDef& Before : Session()->Content().chapters)
	{
		if (Before.id == Chapter.id) { break; }
		Profile.SetFlag("flag_" + Before.id + "_cleared");
		Profile.unlockedChapters.push_back(Before.id);
		hata::Profile::ChapterTime& Time = Profile.times.emplace_back();
		Time.id = Before.id;
		Time.cleared = true;
		Profile.lastRun.chapterId = Before.id;
		Profile.lastRun.victory = true;
	}
	Profile.unlockedChapters.push_back(Chapter.id);
	Session()->WriteSave();
	Session()->ReloadSave();
	Line(TEXT("CHEAT"), TEXT("begins with a save in which every chapter before this one has been cleared"));
}

// The ending alone: the save of somebody who has just seen the last boss fall, as UHataFlow::BossFell leaves it. Every second seed has met nobody at the ferry and answered nobody.
bool UHataAutoplay::PretendFallen()
{
	PretendCleared();
	int32 Seed = 0;
	FParse::Value(FCommandLine::Get(), TEXT("-HataSeed="), Seed);
	const bool bKnowsThem = Seed % 2 == 0;
	hata::Profile& Profile = Session()->Edit();
	for (const char* Flag : {"flag_met_yoichi", "flag_met_kahei", "flag_ch1_child_named"}) { if (bKnowsThem) { Profile.SetFlag(Flag); } }
	Profile.run.active = true;
	Profile.run.chapterId = Chapter.id;
	Profile.run.roomId = HataUnits::ToStd(BossRoom);
	Profile.run.depth = Chapter.roomsBeforeBoss;
	Session()->Director().DefeatBoss(false);
	if (!hata::EndingOpen(Session()->Profile()))
	{
		Finish(false, BossName() + TEXT(" fell, and no ending began"));
		return false;
	}
	Session()->SetNote(UHataSession::ENote::VictoryDue, true);
	Session()->WriteSave();
	Session()->ReloadSave();
	Line(TEXT("CHEAT"), FString::Printf(TEXT("begins with a save in which %s has just fallen, and he %s those at the ferry"), *BossName(), bKnowsThem ? TEXT("knows all of") : TEXT("has never spoken to")));
	return true;
}

void UHataAutoplay::Take(const hata::ChapterDef& One)
{
	Chapter = One;
	BossRoom.Reset();
	Well.Reset();
	for (const hata::RoomDef& Room : Chapter.rooms)
	{
		if (Room.kind == hata::RoomKind::Boss) { BossRoom = HataUnits::ToText(Room.id); }
		if (Room.kind == hata::RoomKind::Hidden) { Well = HataUnits::ToText(Room.id); }
	}
}

// Every second between the title and here belongs to one chapter and to one only.
bool UHataAutoplay::TimesAddUp()
{
	double Sum = 0.0;
	FString Each;
	for (const hata::Profile::ChapterTime& Time : Session()->Profile().times)
	{
		const double Whole = Time.activeSeconds + Time.idleSeconds + Time.hiddenSeconds + Time.pendingActive + Time.pendingHidden;
		Sum += Whole;
		Each += FString::Printf(TEXT("%s %.1f s, "), *HataUnits::ToText(Time.id), Whole);
	}
	Line(TEXT("TIMES"), FString::Printf(TEXT("%stogether %.1f s; played since the title: %.1f s"), *Each, Sum, Played));
	if (FMath::Abs(Sum - Played) > 1.0)
	{
		Finish(false, TEXT("the times of the chapters do not add up to the time that was played"));
		return false;
	}
	return true;
}

// Each step once, in the order in which they are told.
void UHataAutoplay::EndingStep(const FString& Step)
{
	static const TArray<FString> Order = {TEXT("defeat"), TEXT("names"), TEXT("stroke"), TEXT("river"), TEXT("home"), TEXT("ship"), TEXT("told")};
	StepsSeen.Add(Step);
	if (StepsSeen.Num() > Order.Num() || Order[StepsSeen.Num() - 1] != Step)
	{
		Finish(false, FString::Printf(TEXT("the ending is told in another order: %s"), *FString::Join(StepsSeen, TEXT(", "))));
		return;
	}
	Picture(TEXT("ending_") + Step, Step == TEXT("told") ? 300 : 120);       // the last line of the title comes late
	if (Kind == TEXT("chapter"))
	{
		const bool bKept = Session()->Cleared(Chapter.id) && Session()->Profile().rank == Chapter.promotesTo && hata::EndingOpen(Session()->Profile());
		Finish(bKept, FString::Printf(TEXT("%s from the ferry to the fall of %s, in %d runs; his last words come next"), *Script, *BossName(), Runs));
	}
}

// Whoever has crossed the river is not at the ferry, those who live there now are, and what it took stands beside the save.
void UHataAutoplay::AfterTheEnding()
{
	Session()->ReloadSave();                                      // only what the game itself has written counts
	const hata::Profile& Profile = Session()->Profile();
	TArray<FString> Here, Wrong;
	for (TActorIterator<AHataFighter> It(Flow()->Arena()->GetWorld()); It; ++It)
	{
		const FString Who = It->DisplayName.ToString();
		if (It->IsHidden() || *It == Flow()->Hero()) { continue; }
		Here.Add(Who);
		if (hata::IsGone(Session()->Stories(), Profile, HataUnits::ToStd(Who))) { Wrong.Add(Who); }
	}
	Line(TEXT("NOTE"), TEXT("at the ferry now: ") + (Here.IsEmpty() ? FString(TEXT("nobody")) : FString::Join(Here, TEXT(", "))));
	FString Record;
	FFileHelper::LoadFileToString(Record, *Session()->RecordFile());
	Record.TrimEndInline();
	Line(TEXT("RECORD"), Record);
	int32 Untold = 0;
	for (const hata::ChapterDef& One : Session()->Content().chapters) { Untold += !Session()->Cleared(One.id); }
	const FString Why = !Wrong.IsEmpty() ? TEXT("somebody who has crossed the river is still at the ferry: ") + FString::Join(Wrong, TEXT(", "))
		: Profile.ending != hata::EndingStep::Told || !Profile.HasFlag("flag_game_ended") ? FString(TEXT("the save does not say that the ending has been told"))
		: Untold > 0 ? FString::Printf(TEXT("%d chapters have not been cleared"), Untold)
		: !Record.Contains(TEXT("\"complete\":true")) || !Record.Contains(TEXT("\"byProgram\":true")) ? FString(TEXT("the record beside the save is not complete, or does not say that a program played"))
		: StepsSeen.Num() != 7 ? FString::Printf(TEXT("only %d steps of the ending have been told"), StepsSeen.Num())
		: Kind == TEXT("game") && Profile.deaths != Deaths ? FString(TEXT("the save counts other deaths than there were"))
		: FString();
	if (!Why.IsEmpty())
	{
		Finish(false, Why);
	}
	else if (Kind == TEXT("game"))
	{
		Finish(true, FString::Printf(TEXT("the whole game in one sitting: %d chapters from a new save to the end, %d runs, %d deaths, and back to the ferry"), static_cast<int32>(Session()->Content().chapters.size()), Runs, Deaths));
	}
	else if (Kind == TEXT("ending"))
	{
		Finish(true, FString::Printf(TEXT("from the fall of %s to the title, all five steps, and back to the ferry"), *BossName()));
	}
}

void UHataAutoplay::Line(const TCHAR* What, const FString& Text) const
{
	HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_AUTOPLAY %s %s"), What, *Text)));
}

void UHataAutoplay::Finish(bool bPassed, const FString& Reason)
{
	if (bOver)
	{
		return;
	}
	bOver = true;
	if (!FrameMs.IsEmpty())
	{
		FrameMs.Sort();
		double Sum = 0.0;
		for (const float Ms : FrameMs) { Sum += Ms; }
		const int32 Slow = FMath::Max(1, FrameMs.Num() / 100);
		double SlowSum = 0.0;
		for (int32 i = FrameMs.Num() - Slow; i < FrameMs.Num(); ++i) { SlowSum += FrameMs[i]; }
		Line(TEXT("FRAMES"), FString::Printf(TEXT("average %.2f ms (%.0f fps), slowest 1%% %.2f ms (%.0f fps), worst %.2f ms, %d frames; the first second of every map is left out"),
			Sum / FrameMs.Num(), 1000.0 * FrameMs.Num() / Sum, SlowSum / Slow, 1000.0 * Slow / SlowSum, FrameMs.Last(), FrameMs.Num()));
		const FIntPoint Size = GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
		Line(TEXT("FRAMES"), FString::Printf(TEXT("of that on average: game %.2f ms, render thread %.2f ms, graphics chip %.2f ms, at %d x %d, quality %d of 3, no frame limit but the screen's own"),
			Work.X / FrameMs.Num(), Work.Y / FrameMs.Num(), Work.Z / FrameMs.Num(), Size.X, Size.Y, Quality));
		PlaceMs.ValueSort([](const FVector& A, const FVector& B) { return A.X / A.Y > B.X / B.Y; });
		FString Places;
		for (const auto& [Place, Ms] : PlaceMs) { Places += FString::Printf(TEXT(" %s %.1f (%.1f)"), *Place, Ms.X / Ms.Y, Ms.Z / Ms.Y); }
		Line(TEXT("FRAMES"), TEXT("average ms by place, and in brackets from one frame to the next, which is what one feels:") + Places);
	}
	if (!PlainPlaces.IsEmpty())
	{
		Line(TEXT("NOTE"), TEXT("has no map for: ") + FString::Join(PlainPlaces, TEXT(", ")));
	}
	if (!MetGoals.IsEmpty())
	{
		Line(TEXT("NOTE"), TEXT("met more than a plain fight in: ") + FString::Join(MetGoals, TEXT(", ")));
	}
	Line(TEXT("SUMMARY"), FString::Printf(TEXT("%.0f s of play, %d runs, %d rooms, %d deaths, %d fights with %s, hidden room %s, at most %d bodies at once and %d with a boss"), Clock, Runs, Rooms, Deaths, BossTries, Kind == TEXT("game") ? TEXT("the last ones of the chapters") : *BossName(),
		Well.IsEmpty() ? TEXT("not in this chapter") : bWell ? TEXT("visited") : TEXT("not visited"), MostBodies, MostWithBoss));
	const bool bCrowded = MostBodies > 7 || MostWithBoss > 6;
	bPassed &= !bCrowded;
	Line(bPassed ? TEXT("PASS") : TEXT("FAIL"), Script + TEXT(": ") + (bCrowded ? TEXT("too many bodies at once; else: ") : TEXT("")) + Reason);
	if (GLog)
	{
		GLog->Flush();
	}
	FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
}

// ---- Story --------------------------------------------------------------------------------------------------------------------

void UHataAutoplay::HandleMilestone(const TCHAR* What, const FString& Detail)
{
	if (bOver)
	{
		return;
	}
	Line(TEXT("STEP"), FString::Printf(TEXT("%.1f s: %s %s"), Clock, What, *Detail));
	LastMilestone = Frame;
	const FString Event = What;
	if (!Session()->Profile().HasFlag("flag_played_by_program"))
	{
		Session()->Edit().SetFlag("flag_played_by_program");      // also after a new game, which begins with nothing: the record of a player is another one
	}
	if (Detail.EndsWith(UHataFlow::NoMap))
	{
		PlainPlaces.AddUnique(Event == TEXT("hub") ? FString(TEXT("hub")) : Event == TEXT("ending") ? TEXT("the ending, ") + Detail.LeftChop(FCString::Strlen(UHataFlow::NoMap)) : Detail.Left(Detail.Find(TEXT(" "))));
	}
	if (Event == TEXT("lacks"))
	{
		Finish(false, TEXT("the map has not got what the rules ask for, ") + Detail);
		return;
	}
	if (Event == TEXT("fight") && !Detail.StartsWith(TEXT("goal 0"))) { MetGoals.Add(HataUnits::ToText(Session()->Profile().run.roomId) + TEXT(" ") + Detail.Left(6)); }
	if (Event == TEXT("room") && Flow()->Arena() && !Flow()->Arena()->MenOfTheField().IsEmpty()) { MetGoals.Add(FString::Printf(TEXT("%s with %d men of his"), *Detail.Left(Detail.Find(TEXT(" "))), Flow()->Arena()->MenOfTheField().Num())); }
	if ((Event == TEXT("boon") || Event == TEXT("door")) && !WantedId.IsEmpty() && !Detail.StartsWith(WantedId))
	{
		Line(TEXT("NOTE"), TEXT("wanted ") + WantedId + TEXT(" but the screen gave something else"));
	}
	if (Event == TEXT("boon") || Event == TEXT("door"))
	{
		LastAsk = EAsk::None;                    // the next screen may be of the same kind, and it is there before Think looks again
	}
	if (Event == TEXT("run"))
	{
		++Runs;
		// The first run is played with the keyboard, the others with a gamepad.
		LetGo();
		Device = Runs == 1 && Kind != TEXT("boss") ? EKeysOrPad::Keyboard : EKeysOrPad::Pad;
		Line(TEXT("NOTE"), Device == EKeysOrPad::Pad ? TEXT("plays with a gamepad") : TEXT("plays with the keyboard"));
		if (Kind == TEXT("game"))
		{
			const hata::ChapterDef* Goes = Session()->FindChapter(Session()->Profile().run.chapterId);
			if (!Goes || Session()->Cleared(Goes->id))
			{
				Finish(false, TEXT("he sets out for a chapter that he has already cleared: ") + HataUnits::ToText(Session()->Profile().run.chapterId));
				return;
			}
			bBossDown = false;
			Take(*Goes);
		}
		if (Runs - RunsBefore > MostRuns)
		{
			Finish(false, TEXT("too many runs without reaching the end"));
		}
		if (Kind == TEXT("ferry") && !Chosen.empty() && Session()->Profile().run.chapterId != Chosen)
		{
			Finish(false, TEXT("another chapter begins than the one he chose at the ferry"));
			return;
		}
		if (Kind == TEXT("save") && Part == 1)
		{
			// These two act when a room is entered, so they are the ones that coming back into a room could get wrong.
			Session()->Edit().run.boons = {"boon_blood_rush", "boon_jizo_bib"};
			Line(TEXT("CHEAT"), TEXT("starts the run with two boons: boon_blood_rush takes health and boon_jizo_bib gives a ward in every room that is entered"));
		}
	}
	else if (Event == TEXT("room"))
	{
		++Rooms;
		bWell |= !Well.IsEmpty() && Detail.StartsWith(Well);
		BossTries += Detail.StartsWith(BossRoom);
		bRunAfterDeath |= Deaths > 0;
		// Whoever plays for the first time dies sooner or later. The scripts need that to happen, and early.
		bGivesUp = Deaths == 0 && (Kind == TEXT("death") || ((Kind == TEXT("slice") || Kind == TEXT("game")) && Session()->Profile().run.depth >= 2) || (Kind == TEXT("save") && Part == 3 && Rooms > 1));
		if (bGivesUp)
		{
			Line(TEXT("NOTE"), TEXT("lets the enemies win in this room on purpose, to see a death and the hub after it"));
		}
		if (Kind == TEXT("save") && Part > 1 && Rooms == 1)
		{
			if (Part == 4)
			{
				Finish(bHubSeen, bHubSeen ? TEXT("stopped at the ferry, found it as he had left it and set out from there") : TEXT("did not come back to the ferry where he had stopped"));
				return;
			}
			CheckSaved();
		}
		if (Kind == TEXT("ferry") && !Chosen.empty())
		{
			Finish(PagesSeen > 0, FString::Printf(TEXT("after %s back at the ferry, chose %s out of %d chapters there and stands in the first room of it"), *HataUnits::ToText(Chapter.id), *HataUnits::ToText(Chosen), PagesSeen));
			return;
		}
		if (Kind == TEXT("damage"))
		{
			AfterTheDamage(false);
			return;
		}
		if (Kind == TEXT("death") && bRunAfterDeath)
		{
			Picture(TEXT("second_run"), 40);
		}
		Picture(FString::Printf(TEXT("room_%s"), *Detail.Left(Detail.Find(TEXT(" ")))), 90);
	}
	else if (Event == TEXT("scene"))
	{
		TArray<FString> Words;
		Detail.ParseIntoArrayWS(Words);
		Picture(TEXT("talk_") + Words[1], 60);
	}
	else if (Event == TEXT("goal"))
	{
		bFell |= Detail.StartsWith(TEXT("the ground gives way"));
		Picture(TEXT("goal_") + Detail.Left(6).Replace(TEXT(" "), TEXT("_")), 80);
	}
	else if (Event == TEXT("aside") || Event == TEXT("wave"))
	{
		Picture(Event + TEXT("_") + Detail.Left(FMath::Max(0, Detail.Find(TEXT(" ")))), 40);
	}
	else if (Event == TEXT("ending"))
	{
		FString Step = Detail;
		Step.RemoveFromEnd(UHataFlow::NoMap);
		EndingStep(Step);
	}
	else if (Event == TEXT("step done"))
	{
		if (Detail == TEXT("ending_ship") && Kind == TEXT("game") && !TimesAddUp()) { return; }      // here the time of the last chapter ends
		bBossDown |= Kind == TEXT("ending");
	}
	else if (Event == TEXT("blink") || Event == TEXT("at the table") || Event == TEXT("two bowls") || Event == TEXT("covers him") || Event == TEXT("roster") || Event == TEXT("at the desk") || Event == TEXT("goes back"))
	{
		Picture(Event.Replace(TEXT(" "), TEXT("_")) + (Event == TEXT("covers him") && !Detail.IsEmpty() ? TEXT("_red") : TEXT("")), Event == TEXT("blink") ? 150 : 50);
	}
	else if (Event == TEXT("the boat leaves"))
	{
		Picture(TEXT("the_boat_leaves"), 200);
	}
	else if (Event == TEXT("death"))
	{
		++Deaths;
		bGivesUp = false;
	}
	else if (Event == TEXT("hub"))
	{
		Talks = 0;
		bHubSeen = true;
		if (!StepsSeen.IsEmpty())
		{
			bAfterAll = true;                                     // whoever is there is put there after this, see Think
			LastStep = -1;
		}
		if (Kind == TEXT("save") && Part == 4 && Rooms == 0)
		{
			CheckSaved();
		}
		if (Kind == TEXT("damage"))
		{
			AfterTheDamage(true);
		}
		bHubAfterDeath |= Deaths > 0;
		bHubAfterBoss |= bBossDown;
		if (bBossDown && Kind == TEXT("boss"))
		{
			Finish(bPromoted, BossName() + (bPromoted ? TEXT(" fell and the promotion was shown") : TEXT(" fell but nobody was promoted")));
		}
		if (bBossDown && Kind == TEXT("chapter"))
		{
			const bool bKept = Session()->Cleared(Chapter.id) && Session()->Profile().rank == Chapter.promotesTo;
			Finish(bKept, FString::Printf(TEXT("%s from the ferry to the fall of %s, in %d runs"), *Script, *BossName(), Runs));
		}
	}
	else if (Event == TEXT("boss down"))
	{
		bBossDown = true;
		RunsBefore = Runs;
		TimesAddUp();
	}
	else if (Event == TEXT("promotion"))
	{
		bPromoted = true;
	}
	else if (Event == TEXT("chapter"))
	{
		if (bBossDown) { Chosen = HataUnits::ToStd(Detail); }     // before that he only sets out for the chapter that he is to finish
	}
	else if (Event == TEXT("title") && Kind == TEXT("damage") && Detail.IsEmpty())
	{
		Finish(false, TEXT("the title says nothing about the damaged save"));
	}
}

// What has to be the same when the game is started again.
FString UHataAutoplay::Standing() const
{
	const hata::Profile& Profile = Session()->Profile();
	const hata::RunState& Run = Profile.run;
	const AHataArena* Arena = Flow()->Arena();
	if (!Run.active || !Arena)
	{
		return FString::Printf(TEXT("no run, %d runs, %d deaths, rank %d, %d flags, %d lines heard, %d chapters"), Profile.runs, Profile.deaths, static_cast<int32>(Profile.rank), static_cast<int32>(Profile.flags.size()), static_cast<int32>(Profile.seenLines.size()), static_cast<int32>(Profile.unlockedChapters.size()));
	}
	FString Boons;
	for (const std::string& Id : Run.boons) { Boons += HataUnits::ToText(Id) + TEXT(","); }
	// A fight starts again with everybody in it, but with the health the player had left. Whoever had come because he called is not there again: that order is spent.
	int32 Others = 0;
	for (const auto& [Id, Body] : Arena->AllBodies())
	{
		const hata::Fighter* One = Arena->World()->Find(Id);
		Others += Id != Arena->PlayerState()->id && !(One && One->ordered);
	}
	return FString::Printf(TEXT("%s depth %d health %.0f coins %d boons %s ward %d reward %d enemies %d"), *HataUnits::ToText(Run.roomId), Run.depth, Run.health, Run.coins, *Boons,
		Arena->Boons()->Warded() ? 1 : 0, Run.rewardTaken ? 1 : 0, (Run.rewardTaken ? Arena->LivingEnemies() : Others) + Arena->StillToCome());
}

void UHataAutoplay::QuitHere(const FString& Where)
{
	const FString Expected = Standing();
	FFileHelper::SaveStringToFile(Expected, *(Session()->SaveFile() + TEXT(".expect")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Finish(true, Where + TEXT(": ") + Expected);
}

// The later parts of "save": the game has just gone back to where the part before ended.
void UHataAutoplay::CheckSaved()
{
	FString Expected;
	if (!FFileHelper::LoadFileToString(Expected, *(Session()->SaveFile() + TEXT(".expect"))))
	{
		Finish(false, TEXT("the part before left no note about what to expect"));
		return;
	}
	const FString Found = Standing();
	if (Found != Expected)
	{
		Finish(false, FString::Printf(TEXT("the game came back differently. Expected [%s], found [%s]"), *Expected, *Found));
		return;
	}
	Line(TEXT("NOTE"), FString::Printf(TEXT("came back as it was left: %s"), *Found));
	if (Part == 3 && !bLater)
	{
		Finish(true, TEXT("stopped in a fight and after a reward, and went on both times where the game was left"));
	}
}

// What somebody has chosen in the options on this machine is left alone in the file, but it would make the numbers hard to compare.
void UHataAutoplay::UseKnownQuality()
{
	if (!bDraws || bKnownQuality)
	{
		return;
	}
	bKnownQuality = true;
	FParse::Value(FCommandLine::Get(), TEXT("-HataQuality="), Quality);
	Quality = FMath::Clamp(Quality, 0, 3);
	Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
	const float Resolution = Levels.ResolutionQuality;
	Levels.SetFromSingleQualityLevel(Quality);
	Levels.ResolutionQuality = Resolution;
	Levels.TextureQuality = 3;
	Scalability::SetQualityLevels(Levels, true);
	GEngine->SetMaxFPS(0.0f);
}

void UHataAutoplay::Think()
{
	UseKnownQuality();
	UHataFlow* F = Flow();
	const EAsk Ask = F->Asking();
	if (Ask != LastAsk)
	{
		LastAsk = Ask;
		AskSince = Frame;
		Pushes = 0;
		if (Ask != EAsk::None && Ask != EAsk::Dialogue)
		{
			Picture(FString::Printf(TEXT("screen_%s"), NameOf(Ask)), 30);
		}
	}
	if (Frame - LastMilestone > PatienceFrames)
	{
		FString Who;
		const AHataArena* Arena = F->Arena();
		for (const hata::Fighter& One : Arena && Arena->World() ? Arena->World()->Fighters() : std::vector<hata::Fighter>())
		{
			const FVector At = Arena->FeetOf(One.id) / 100.0;
			Who += One.phase == hata::Phase::Dead || One.out ? FString() : FString::Printf(TEXT("; %s at (%.1f, %.1f), health %.0f, phase %d%s"), *HataUnits::ToText(One.def.id), At.X, At.Y, One.health, static_cast<int32>(One.phase), One.unseen ? TEXT(", hidden") : TEXT(""));
		}
		Finish(false, FString::Printf(TEXT("nothing has happened for %d s: stage %d, screen %s%s"), static_cast<int32>(PatienceFrames / FramesPerSecond), static_cast<int32>(F->Stage()), NameOf(Ask), *Who));
		return;
	}
	if (bToTitle && F->Stage() == EStage::Hub)
	{
		bToTitle = false;
		F->Travel(UHataFlow::EPlace::Title);
	}
	if (F->Stage() == EStage::Travelling)
	{
		LetGo();
		StageSince = Frame;
		LastStep = -1;
		return;
	}
	if (Ask == EAsk::Writing && Pictures.IsEmpty())
	{
		Write();
		return;
	}
	if (Ask != EAsk::None)
	{
		LetGo();
		if (Pictures.IsEmpty())                  // nobody reads the pictures of a screen that has gone
		{
			AnswerScreen();
		}
		return;
	}
	const AHataArena* Arena = F->Arena();
	const AHataCharacter* Hero = F->Hero();
	if (!Arena || !Hero || !Arena->World() || Arena->Holding() || Arena->StepsDone() == LastStep)
	{
		return;                                  // one decision per step of the fight, or a press would count twice
	}
	if (LastStep < 0)
	{
		LookAround();
		WayGoal = FVector(TNumericLimits<float>::Max());
		Way.Reset();
	}
	// A slow machine takes several steps of the fight in one frame. Whoever plays on it has to act that much earlier.
	StepsPerLook = FMath::Clamp(FMath::Max(static_cast<double>(Arena->StepsDone() - LastStep), StepsPerLook - 0.05), 1.0, 4.0);
	LastStep = Arena->StepsDone();
	if (bAfterAll && F->Stage() == EStage::Hub && !F->Spots().IsEmpty())
	{
		Picture(TEXT("hub_after_the_ending"), 60);
		if (!Pictures.IsEmpty() || !Taking.IsEmpty()) { return; }
		bAfterAll = false;
		AfterTheEnding();
		if (bOver) { return; }
	}
	if (Kind == TEXT("slice") && bHubAfterBoss && F->Stage() == EStage::Hub && !F->Spots().IsEmpty())
	{
		Picture(TEXT("hub_after_the_boss"), 60);
		if (!bWell || !bHubAfterDeath || !bPromoted)
		{
			if (bWell)
			{
				Finish(false, FString::Printf(TEXT("the chapter ended without %s"), bPromoted ? TEXT("a death") : TEXT("a promotion")));
				return;
			}
		}
		else if (Pictures.IsEmpty() && Taking.IsEmpty())
		{
			// What counts is what a later start would find.
			Session()->WriteSave();
			Session()->ReloadSave();
			const hata::Profile& Profile = Session()->Profile();
			const bool bKept = Session()->SaveProblem().IsEmpty() && Profile.rank == Chapter.promotesTo && Session()->Cleared(Chapter.id) && Profile.deaths == Deaths;
			Finish(bKept, bKept ? TEXT("chapter 1 from a new game to the promotion, with a death and the hidden well") : TEXT("the save does not hold the promotion"));
			return;
		}
	}
	if (Kind == TEXT("death") && bHubAfterDeath && bRunAfterDeath && Arena->StepsDone() > 2 * FramesPerSecond && Pictures.IsEmpty() && Taking.IsEmpty())
	{
		Finish(F->Stage() == EStage::Room, TEXT("died once, went through the hub and stands in the first room of the next run"));
		return;
	}
	if (Kind == TEXT("save") && Part == 3 && bLater && bHubAfterDeath && F->Stage() == EStage::Hub && Arena->StepsDone() > 2 * FramesPerSecond && Pictures.IsEmpty() && Taking.IsEmpty())
	{
		QuitHere(TEXT("quits at the ferry"));
		return;
	}
	PlayRoom();
}

void UHataAutoplay::PlayRoom()
{
	const AHataArena* Arena = Flow()->Arena();
	if (Flow()->Stage() == EStage::Ending)
	{
		// The way home: to the table, where two bowls will stand.
		const AHataMarker* Table = Flow()->PointCalled(TEXT("bowl"), 0);
		if (Table) { Go(Table->GetActorLocation()); } else { Stick(Flow()->Hero()->GetActorForwardVector()); }
		return;
	}
	if (Flow()->Stage() == EStage::Room && Arena->Goal() && Arena->GoalState().running && DoWhatTheRoomAsks())
	{
		return;
	}
	if (Flow()->Stage() == EStage::Room && Arena->LivingEnemies() > 0)
	{
		++FightFrames;
		int32& Most = Arena->Boss() ? MostWithBoss : MostBodies;
		Most = FMath::Max(Most, Arena->BodiesNow());
		if (FightFrames == 150)
		{
			Picture(Arena->Boss() ? TEXT("fight_boss") : FString::Printf(TEXT("fight_%d"), Rooms), 0);
		}
		if (Arena->Boss() && Arena->MechanicOf(Arena->BossAtTheEnd()) == TEXT("charge_windup"))
		{
			Picture(TEXT("boss_charge"), 0);
		}
		if (Kind == TEXT("ferry") && Arena->Boss())
		{
			// He has skipped the rooms that would have made him strong enough, and what comes after the boss is what this script is for.
			hata::Fighter* Me = const_cast<hata::Fighter*>(Arena->PlayerState());
			if (Me && hata::InFight(*Me) && Me->health < Me->def.maxHealth)
			{
				if (!bHelped) { Line(TEXT("CHEAT"), FString::Printf(TEXT("gets his health back after every blow, until %s has fallen"), *BossName())); }
				bHelped = true;
				Me->health = Me->def.maxHealth;
			}
		}
		if (Kind == TEXT("save") && Part == 1 && Session()->Profile().run.depth >= 2 && !Arena->Goal() && FightFrames >= 3 * FramesPerSecond)
		{
			QuitHere(TEXT("quits in the middle of a fight"));
			return;
		}
		if (bGivesUp)
		{
			Stick(FVector::ZeroVector);
			return;
		}
		FightOn();
		return;
	}
	if (FightFrames)
	{
		FightFrames = 0;
		LetGo();
	}
	if (Kind == TEXT("save") && Part == 2 && Session()->Profile().run.rewardTaken && Flow()->Stage() == EStage::Room)
	{
		QuitHere(TEXT("stops after the reward was taken"));
		return;
	}
	Wander();
}

// Stands where he should stand, and knocks at the doors as long as nobody is near enough to stop him. False: there is something to fight.
bool UHataAutoplay::DoWhatTheRoomAsks()
{
	const AHataArena* Arena = Flow()->Arena();
	const FVector Feet = Flow()->Hero()->Feet();
	double Foe = TNumericLimits<double>::Max();
	for (const auto& [Id, Body] : Arena->AllBodies())
	{
		const hata::Fighter* Other = Arena->World()->Find(Id);
		if (Other && Other->team == hata::Team::Enemy && hata::InFight(*Other)) { Foe = FMath::Min(Foe, FVector::Dist2D(Arena->FeetOf(Id), Feet)); }
	}
	if (bGivesUp && Foe < TNumericLimits<double>::Max())
	{
		return false;
	}
	const hata::EncounterDef& Goal = *Arena->Goal();
	if (Goal.kind == hata::EncounterKind::StandGuard)
	{
		const std::vector<hata::PointDef>& Points = Arena->GoalPoints();
		const auto Post = std::find_if(Points.begin(), Points.end(), [](const hata::PointDef& Point) { return Point.id == "stand"; });
		if (Post == Points.end() || Foe < TNumericLimits<double>::Max())
		{
			return false;
		}
		const FVector Where = HataUnits::ToWorld(Post->at, Feet.Z);
		if (FVector::Dist2D(Where, Feet) < 60.0) { Stick(FVector::ZeroVector); } else { Go(Where); }
		Picture(TEXT("goal_stand"), 240);
		return true;
	}
	if (Goal.kind == hata::EncounterKind::Settle || Goal.kind == hata::EncounterKind::Bell)
	{
		if (Arena->LivingEnemies() > 0)          // and whoever lies on the mound, for he stands up again
		{
			return false;
		}
		// Nobody is there yet. On the mound the steps are counted from the stone, straight ahead; where there is no slope they come by themselves.
		const std::vector<hata::PointDef>& Points = Arena->GoalPoints();
		const auto Stone = std::find_if(Points.begin(), Points.end(), [](const hata::PointDef& Point) { return Point.id == "pace"; });
		if (Goal.kind == hata::EncounterKind::Bell || Stone == Points.end() || bFell)
		{
			Stick(FVector::ZeroVector);
			return true;
		}
		bPacing |= FVector::Dist2D(HataUnits::ToWorld(Stone->at, Feet.Z), Feet) < 40.0;
		if (bPacing) { Stick(HataUnits::ToWorld(Stone->facing).GetSafeNormal2D()); } else { Go(HataUnits::ToWorld(Stone->at, Feet.Z)); }
		return true;
	}
	if (Goal.kind == hata::EncounterKind::HoldBanner || Goal.kind == hata::EncounterKind::Seize)
	{
		return false;                            // it is done while he fights, see Banner
	}
	if (Goal.kind == hata::EncounterKind::Rearguard)
	{
		// First he says who stays, and that at the boat. Then he holds the bank, or goes on board as soon as they let him.
		const UHataFlow::FSpot* Boat = Flow()->Spots().FindByPredicate([](const UHataFlow::FSpot& Spot) { return Spot.Kind == EHataMarker::Point && Spot.Point == INDEX_NONE; });
		if (Boat && (Arena->GoalState().asks || !StaysToTheEnd()) && (Foe > 300.0 || Flow()->SpotInReach() == Boat))
		{
			if (Flow()->SpotInReach() != Boat) { Go(Boat->Where); return true; }
			Stick(FVector::ZeroVector);
			if (Frame - LastPress > 20)
			{
				LastPress = Frame;
				Picture(Arena->GoalState().asks ? TEXT("goal_who_stays") : TEXT("goal_leaves"), 0);
				Tap(TEXT("Interact"));
			}
			return true;
		}
		if (Foe < TNumericLimits<double>::Max()) { return false; }
		Stick(FVector::ZeroVector);
		return true;
	}
	const UHataFlow::FSpot* Door = nullptr;
	for (const UHataFlow::FSpot& Spot : Flow()->Spots())
	{
		if (Spot.Point != INDEX_NONE && (!Door || FVector::Dist2D(Spot.Where, Feet) < FVector::Dist2D(Door->Where, Feet))) { Door = &Spot; }
	}
	if (!Door || Foe < NearAFoe)
	{
		Hold(TEXT("Interact"), false);
		if (Foe < TNumericLimits<double>::Max())
		{
			return false;
		}
		Stick(FVector::ZeroVector);
		return true;
	}
	const UHataFlow::FSpot* Reached = Flow()->SpotInReach();
	const bool bThere = Reached && Reached->Point != INDEX_NONE;
	if (bThere) { Stick(FVector::ZeroVector); Picture(TEXT("goal_knock"), 0); } else { Go(Door->Where); }
	Hold(TEXT("Interact"), bThere);
	return true;
}

// Both ends of such a room are to be played, so it stops him in one and lets him run in the next.
bool UHataAutoplay::StopsTheRunner() const
{
	FString Asked;
	if (FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplayBell="), Asked))
	{
		return Asked != TEXT("let");
	}
	int32 Seed = 0;
	FParse::Value(FCommandLine::Get(), TEXT("-HataSeed="), Seed);
	return (Seed + Bells) % 2 == 0;
}

bool UHataAutoplay::StaysToTheEnd() const
{
	FString Asked;
	if (FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplayFerry="), Asked))
	{
		return Asked != TEXT("leave");
	}
	int32 Seed = 0;
	FParse::Value(FCommandLine::Get(), TEXT("-HataSeed="), Seed);
	return (Seed + Ferries) % 2 == 0;
}

// Two rooms ask for a banner: his own, which has to stand, and one that he has to win. A boss can have one as well, and his men go with it.
bool UHataAutoplay::Banner(FHataEyes& Eyes)
{
	const AHataArena* Arena = Flow()->Arena();
	const hata::CombatWorld& World = *Arena->World();
	const hata::EncounterDef* Goal = Arena->Goal() && Arena->GoalState().running ? Arena->Goal() : nullptr;
	const bool bHolds = Goal && Goal->kind == hata::EncounterKind::HoldBanner, bWins = Goal && Goal->kind == hata::EncounterKind::Seize;
	hata::autoplay::Errand Beside;
	for (const hata::PointDef& Point : bWins ? Arena->GoalPoints() : std::vector<hata::PointDef>()) { if (Point.id == "banner") { Beside = {Point.at, Goal->radius}; } }
	const bool bKey = hata::autoplay::Plants(Eyes.View, Mind->Man, Beside, bHolds || bWins, Eyes.View.stay);
	const hata::FieldState* Field = World.Field();
	const hata::Fighter* Lord = Field ? World.Find(Field->lord) : nullptr;
	const hata::Fighter* Me = World.Find(Eyes.View.me);
	if (!bKey && Field && Field->prop && Field->open && Field->owner != hata::FieldOwner::Player && Me
		&& (!Lord || !hata::InFight(*Lord) || hata::Length(Lord->position - Field->at) > LordFarOff || hata::Length(Me->position - Field->at) < Field->def.radius))
	{
		Eyes.View.stay = {Field->at, Field->def.radius * 0.7f};
	}
	return bKey;
}

// ---- Screens --------------------------------------------------------------------------------------------------------------------

void UHataAutoplay::AnswerScreen()
{
	const int64 Waited = Frame - AskSince;
	if (Waited < 24 || Frame - LastPress < 10)
	{
		return;
	}
	UHataFlow* F = Flow();
	if (Pushes == 0)
	{
		WantedChoice = 0;
		const hata::Profile& Profile = Session()->Profile();
		if (LastAsk == EAsk::Cards)
		{
			std::vector<hata::BoonDef> Offers = Session()->Director().Offers();
			std::vector<int> Prices;
			for (const hata::BoonDef& Boon : Offers) { Prices.push_back(Session()->Director().Price(Boon)); }
			WantedChoice = hata::autoplay::PickBoon(Offers, Prices, Profile.run.coins);
			WantedId = F->CardsShown().IsValidIndex(WantedChoice) ? F->CardsShown()[WantedChoice].Id : FString();
			// The screen opens on the first card he can pay for.
			const int32 First = F->CardsShown().IndexOfByPredicate([](const FHataCard& Card) { return Card.bAffordable; });
			WantedChoice = WantedChoice < 0 ? -1 : (WantedChoice - FMath::Max(First, 0) + F->CardsShown().Num()) % F->CardsShown().Num();
		}
		else if (LastAsk == EAsk::Start)
		{
			std::vector<hata::BoonDef> Offers;
			for (const FHataCard& Card : F->CardsShown()) { Offers.emplace_back().id = HataUnits::ToStd(Card.Id); }
			WantedChoice = FMath::Max(0, hata::autoplay::PickBoon(Offers, {}, 0));
			WantedId = F->CardsShown().IsValidIndex(WantedChoice) ? F->CardsShown()[WantedChoice].Id : FString();
		}
		else if (LastAsk == EAsk::Doors)
		{
			std::vector<hata::RoomChoice> Doors;
			for (const FHataDoor& Door : F->DoorsShown()) { Doors.push_back({HataUnits::ToStd(Door.RoomId), Door.Kind, HataUnits::ToStd(Door.Reward)}); }
			const hata::Fighter* Me = F->Arena() ? F->Arena()->PlayerState() : nullptr;
			WantedChoice = hata::autoplay::PickDoor(Session()->Content(), Profile, Doors, Me ? Me->def.maxHealth : 100.0f, HataUnits::ToStd(ToTheBoss() ? BossRoom : Well));
			FString Wants;
			FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplayWants="), Wants);
			for (int32 i = 0; !Wants.IsEmpty() && i < F->DoorsShown().Num(); ++i)
			{
				const FHataDoor& Door = F->DoorsShown()[i];
				if (Wants == TEXT("risk") ? !Door.Risk.IsEmpty() : Door.RoomId.Contains(Wants)) { WantedChoice = i; }
			}
			WantedId = F->DoorsShown().IsValidIndex(WantedChoice) ? F->DoorsShown()[WantedChoice].RoomId : FString();
		}
		else if (LastAsk == EAsk::Chapters && Kind == TEXT("ferry") && bBossDown)
		{
			// The one that is still to be told lies first. When all of them have been, he takes one that he has to go to.
			PagesSeen = F->DoorsShown().Num();
			const int32 Told = 1 + static_cast<int32>(std::count_if(Session()->Content().chapters.begin(), Session()->Content().chapters.end(), [this](const hata::ChapterDef& One) { return One.id != Chapter.id && Session()->Cleared(One.id); }));
			const bool bMore = !hata::ChapterInProgress(Session()->Content(), Profile).empty();
			WantedChoice = bMore ? 0 : FMath::Min(1, PagesSeen - 1);
			if (PagesSeen != Told + (bMore ? 1 : 0))
			{
				Finish(false, FString::Printf(TEXT("%d chapters are offered at the ferry, but %d have been told and there %s"), PagesSeen, Told, bMore ? TEXT("is another one") : TEXT("is no other")));
				return;
			}
		}
	}
	LastPress = Frame;
	if (LastAsk == EAsk::Cards && WantedChoice < 0)
	{
		Tap(TEXT("Pause"));                      // nothing it can pay for: this key also leaves a screen
		Used.Add(TEXT("reward"));
		++Pushes;
		return;
	}
	if (Pushes < WantedChoice)
	{
		++Pushes;
		Tap(TEXT("NextChoice"));
		return;
	}
	++Pushes;
	Tap(TEXT("Confirm"));
}

// He writes one page and leaves the next to itself, so that both ways are gone.
void UHataAutoplay::Write()
{
	FVector2D Push = FVector2D::ZeroVector;
	const bool bWants = Flow()->GetGameInstance()->GetSubsystem<UHataScreens>()->WritingWants(Push);
	if (Pushes == 0)
	{
		Pushes = 1;
		LetGo();
		bWrites = !bWrites;
	}
	Hold(TEXT("Pause"), bWants && !bWrites && Frame - AskSince > 60);
	Hold(TEXT("NextChoice"), bWrites && Push.X > 0.38);
	Hold(TEXT("PreviousChoice"), bWrites && Push.X < -0.38);
	Hold(TEXT("LowerChoice"), bWrites && Push.Y > 0.38);
	Hold(TEXT("UpperChoice"), bWrites && Push.Y < -0.38);
}

// ---- On foot -----------------------------------------------------------------------------------------------------------------------

// How far the place goes in this direction. It does not end at a post: one walks around that, so the ray begins again behind it.
double UHataAutoplay::RayTo(const UWorld& World, const FVector& From, const FVector& Direction, const FCollisionQueryParams& Ignoring) const
{
	constexpr double Most = 1500.0, Thick = 35.0;
	double Begin = 0.0;
	for (int32 Tries = 0; Tries < 8; ++Tries)
	{
		FHitResult Hit;
		if (!World.SweepSingleByChannel(Hit, From + Direction * Begin, From + Direction * Most, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(static_cast<float>(Thick)), Ignoring))
		{
			return Most;
		}
		const double Reached = Begin + Hit.Distance;
		double Behind = 0.0;
		for (const auto& [At, Radius] : Posts)
		{
			const FVector To = (HataUnits::ToWorld(At, From.Z) - From) * FVector(1.0, 1.0, 0.0);
			const double Along = To | Direction, Wide = Radius * HataUnits::CmPerMetre + Thick + 8.0, Aside = (To - Direction * Along).Size2D();
			// It is this post that the ray has met, and not a wall behind which one stands.
			if (Aside < Wide && FMath::Abs(Reached - (Along - FMath::Sqrt(FMath::Square(Wide) - FMath::Square(Aside)))) < 25.0) { Behind = FMath::Max(Behind, Along + Wide); }
		}
		if (Behind <= Reached || Behind >= Most)
		{
			return Reached;                                     // with a wall close behind a post that is the back of the post: near enough
		}
		Begin = Behind;
	}
	return Begin;
}

void UHataAutoplay::LookAround()
{
	const AHataArena* Arena = Flow()->Arena();
	const UWorld* World = Arena->GetWorld();
	Used.Reset();
	Way.Reset();
	FightFrames = IdleFight = StuckFor = 0;
	Posts.clear();
	bPacing = bFell = false;
	Mind = MakeShared<FHataBannerHand>();
	if (Arena->Goal() && Arena->Goal()->kind == hata::EncounterKind::Rearguard)
	{
		++Ferries;
		Line(TEXT("NOTE"), StaysToTheEnd() ? TEXT("holds the ferry until all are on board") : TEXT("goes on board before the others"));
	}
	if (Arena->Goal() && Arena->Goal()->kind == hata::EncounterKind::Bell)
	{
		++Bells;
		Line(TEXT("NOTE"), StopsTheRunner() ? TEXT("goes for the man who runs to the bell") : TEXT("lets him run to the bell"));
	}
	FVector Middle = FVector::ZeroVector;
	int32 Spawns = 0;
	for (TActorIterator<AHataMarker> It(World); It; ++It)
	{
		if (It->Kind == EHataMarker::Post)
		{
			Posts.emplace_back(HataUnits::ToCore(It->GetActorLocation()), static_cast<float>(It->Radius / HataUnits::CmPerMetre));
		}
		if (It->Kind == EHataMarker::EnemySpawn)
		{
			Middle += It->GetActorLocation();
			++Spawns;
		}
	}
	Middle = Spawns ? Middle / Spawns : Flow()->Hero()->Feet();
	Centre = HataUnits::ToCore(Middle);
	FCollisionQueryParams Ignoring;
	for (const auto& [Id, Body] : Arena->AllBodies()) { Ignoring.AddIgnoredActor(Body.Get()); }
	constexpr int32 Rays = 24;
	Reach.assign(Rays, 0.0f);
	for (int32 i = 0; i < Rays; ++i)
	{
		const float Angle = 6.2831853f * static_cast<float>(i) / Rays;
		const FVector Direction = HataUnits::ToWorld(hata::Vec2{std::cos(Angle), std::sin(Angle)}).GetSafeNormal2D();
		const FVector From = Middle + FVector(0.0, 0.0, 90.0);
		Reach[static_cast<size_t>(i)] = FMath::Max(2.5f, static_cast<float>(RayTo(*World, From, Direction, Ignoring) / HataUnits::CmPerMetre) + 0.3f);
	}
}

void UHataAutoplay::Go(const FVector& Where)
{
	const AHataCharacter* Hero = Flow()->Hero();
	const FVector Feet = Hero->Feet();
	const bool bMoved = FVector::Dist2D(Feet, LastSpot) > 1.5;
	StuckFor = bMoved ? 0 : StuckFor + 1;
	LastSpot = Feet;
	// Somebody wedged between two things can tremble and still get nowhere. After a pause, or on the way, the count starts afresh.
	if (FVector::Dist2D(Feet, Anchor) > 60.0 || Frame - WalkedAt > 5)
	{
		Anchor = Feet;
		AnchoredAt = Frame;
	}
	WalkedAt = Frame;
	if (Frame - AnchoredAt > 3 * FramesPerSecond)
	{
		StuckFor = 41;
		AnchoredAt = Frame;
	}
	if (Frame < ShakeUntil)
	{
		Stick(FRotator(0.0, 137.0 * WayTries, 0.0).Vector());
		return;
	}
	if (Way.IsEmpty() || WayAt >= Way.Num() || FVector::Dist2D(WayGoal, Where) > 80.0 || StuckFor > 40)
	{
		const bool bNewGoal = FVector::Dist2D(WayGoal, Where) > 80.0;
		WayTries = bNewGoal ? 0 : WayTries + 1;
		double MissedBy = 0.0;
		Way = Flow()->Arena()->Ground().FindWay(Feet, Where, MissedBy);
		if (MissedBy > 100.0 && bNewGoal)
		{
			Line(TEXT("NOTE"), FString::Printf(TEXT("finds no way from (%.0f, %.0f) to (%.0f, %.0f): %.1f m short"), Feet.X, Feet.Y, Where.X, Where.Y, MissedBy / HataUnits::CmPerMetre));
		}
		else if (WayTries == 8)
		{
			FCollisionQueryParams Ignoring;
			for (const auto& [Id, Body] : Flow()->Arena()->AllBodies()) { Ignoring.AddIgnoredActor(Body.Get()); }
			FHitResult Hit;
			const FVector Ahead = (Way.IsEmpty() ? Where - Feet : Way[0] - Feet).GetSafeNormal2D() * 100.0, Chest(0.0, 0.0, AHataFighter::HalfHeight + 20.0);
			Hero->GetWorld()->SweepSingleByChannel(Hit, Feet + Chest, Feet + Chest + Ahead, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.0f, 70.0f), Ignoring);
			Line(TEXT("NOTE"), FString::Printf(TEXT("is held up at (%.0f, %.0f, %.0f) on the way to (%.0f, %.0f), %d points left, by %s"), Feet.X, Feet.Y, Feet.Z, Where.X, Where.Y, Way.Num(), Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("nothing")));
		}
		ShakeUntil = StuckFor > 40 ? Frame + 20 : 0;      // step aside first: the same way would end in the same place
		if (ShakeUntil)
		{
			Way.Reset();
		}
		WayGoal = Where;
		WayAt = 0;
		StuckFor = 0;
	}
	while (WayAt < Way.Num() && FVector::Dist2D(Feet, Way[WayAt]) < 55.0)
	{
		++WayAt;
	}
	const FVector To = (WayAt < Way.Num() ? Way[WayAt] : Where) - Feet;
	Stick(To.GetSafeNormal2D());
	Turn(To.Rotation().Yaw);
}

void UHataAutoplay::Wander()
{
	UHataFlow* F = Flow();
	const UHataFlow::FSpot* Goal = nullptr;
	const auto Rank = [this](const UHataFlow::FSpot& Spot)
	{
		switch (Spot.Kind)
		{
			case EHataMarker::Reward: return Used.Contains(TEXT("reward")) ? 100 : 0;
			case EHataMarker::Clue: return 1;
			case EHataMarker::Npc: return Spot.bFresh && Talks < MostTalks ? 2 : 100;
			default: return 3;
		}
	};
	for (const UHataFlow::FSpot& Spot : F->Spots())
	{
		if (Rank(Spot) < 100 && (!Goal || Rank(Spot) < Rank(*Goal) || (Rank(Spot) == Rank(*Goal) && FVector::Dist2D(Spot.Where, F->Hero()->Feet()) < FVector::Dist2D(Goal->Where, F->Hero()->Feet()))))
		{
			Goal = &Spot;
		}
	}
	if (!Goal)
	{
		Stick(FVector::ZeroVector);
		return;
	}
	const UHataFlow::FSpot* Reached = F->SpotInReach();
	if (Reached && Reached->Kind == Goal->Kind && (Reached->Id == Goal->Id || Goal->Kind == EHataMarker::Door))
	{
		Stick(FVector::ZeroVector);
		if (Frame - LastPress > 20)
		{
			LastPress = Frame;
			Talks += Goal->Kind == EHataMarker::Npc;
			Picture(FString::Printf(TEXT("prompt_%d"), static_cast<int32>(Goal->Kind)), 0);
			Tap(TEXT("Interact"));
		}
		return;
	}
	Go(Goal->Where);
}

// ---- Fighting -------------------------------------------------------------------------------------------------------------------------

void UHataAutoplay::FightOn()
{
	const AHataArena* Arena = Flow()->Arena();
	const hata::Fighter* Me = Arena->PlayerState();
	FHataEyes Eyes;
	hata::autoplay::View& View = Eyes.View;
	View.world = Arena->World();
	View.me = Me->id;
	View.kit = hata::KitFor(Session()->Kits(), Session()->Profile().rank);
	View.centre = Centre;
	View.reach = Reach;
	View.batch = FMath::CeilToInt32(StepsPerLook - 0.25);
	for (const auto& [At, Radius] : Posts) { View.posts.push_back({At, Radius}); }
	const hata::EncounterDef* Goal = Arena->Goal() && Arena->GoalState().running ? Arena->Goal() : nullptr;
	float EnemyHealth = 0.0f;
	const hata::Fighter* Nearest = nullptr;
	for (const hata::Fighter& Other : Arena->World()->Fighters())
	{
		if (Other.team == Me->team || !hata::InFight(Other))
		{
			continue;
		}
		if (Goal && Goal->kind == hata::EncounterKind::Bell && Arena->MechanicOf(Other.id) == TEXT("bell_run"))
		{
			(StopsTheRunner() ? View.first : View.spared) = Other.id;
		}
		EnemyHealth += Other.health;
		if (Other.id == View.spared)
		{
			continue;
		}
		Nearest = !Nearest || hata::Length(Other.position - Me->position) < hata::Length(Nearest->position - Me->position) ? &Other : Nearest;
		if (Arena->BossBodies().Contains(Other.id) && View.bossState.empty())
		{
			View.bossState = HataUnits::ToStd(Arena->MechanicOf(Other.id));
		}
	}
	if (const hata::Fighter* Runner = Arena->World()->Find(View.first))
	{
		Nearest = Runner;          // when something is in the way, it is the way to him that counts
	}
	if (Goal && Goal->kind == hata::EncounterKind::Settle)
	{
		// Those who lie there too: they stand up again.
		for (const hata::Fighter& Other : Arena->World()->Fighters())
		{
			const int32 Point = Other.team == Me->team ? INDEX_NONE : Arena->PointOf(Other.id);
			if (Point >= 0 && Point < static_cast<int32>(Arena->GoalPoints().size()))
			{
				View.led.push_back({Other.id, Arena->GoalPoints()[static_cast<size_t>(Point)].at, Goal->radius});
			}
		}
	}
	Mind->Man.struck = EnemyHealth < LastEnemyHealth ? Arena->World()->Now() : Mind->Man.struck;
	const bool bPlants = Banner(Eyes);
	Hold(TEXT("Plant"), bPlants);
	if (bPlants)
	{
		Hold(TEXT("Guard"), false);
		Hold(TEXT("Brace"), false);
		Stick(FVector::ZeroVector);
		LastEnemyHealth = EnemyHealth;
		return;
	}
	const hata::autoplay::Hands Hands = hata::autoplay::Fight(View);
	const auto Direction = [](hata::Vec2 Way) { return HataUnits::ToWorld(Way) / HataUnits::CmPerMetre; };

	IdleFight = EnemyHealth < LastEnemyHealth ? 0 : IdleFight + 1;
	LastEnemyHealth = EnemyHealth;
	// Behind a post the edge of the place seems nearer than it is, and he stays away from it. Whoever stands there and does not come out has to be fetched.
	const float NearEnough = IdleFight > 20 * FramesPerSecond ? 1.6f : 3.0f;
	// Whoever is led to his stake is not struck on the way, and that takes longer.
	const bool bNothingHappens = IdleFight > (View.led.empty() ? 8 : 25) * FramesPerSecond && Hands.press == hata::autoplay::Button::None && !Hands.guard;
	if (Hands.leads)
	{
		// He goes where that one follows him to, and not to him: from there he would only drive him farther away, or stand before a raised spear for ever.
		const FVector Place = HataUnits::ToWorld(Hands.post, Arena->FeetOf(Me->id).Z);
		if (bNothingHappens && FVector::Dist2D(Place, Arena->FeetOf(Me->id)) > 100.0)
		{
			Go(Place);
			return;
		}
	}
	else if (bNothingHappens && Nearest && hata::Length(Nearest->position - Me->position) > NearEnough)
	{
		Go(Arena->FeetOf(Nearest->id));          // something is in the way: walk around it
		return;
	}
	Hold(TEXT("Guard"), Hands.guard);
	Hold(TEXT("Brace"), Hands.brace);
	if (GivesOrder(Eyes))
	{
		Stick(Direction(Hands.guard ? hata::Normalized(Hands.aim) : Hands.stick));
		return;
	}
	const TCHAR* Press = nullptr;
	switch (Hands.press)
	{
		case hata::autoplay::Button::None: break;
		case hata::autoplay::Button::Light: Press = TEXT("Light"); break;
		case hata::autoplay::Button::Thrust: Press = TEXT("Thrust"); break;
		case hata::autoplay::Button::Heavy: Press = TEXT("Heavy"); break;
		case hata::autoplay::Button::Dodge: Press = TEXT("Dodge"); break;
	}
	const AHataFighter* Lock = Flow()->Hero()->LockTarget();
	const hata::Fighter* Locked = Lock ? Arena->World()->Find(Lock->CoreId) : nullptr;
	const bool bAttacks = Press && Hands.press != hata::autoplay::Button::Dodge;
	if (Locked && bAttacks && hata::Dot(hata::Normalized(Hands.aim), hata::Normalized(Locked->position - Me->position)) < 0.9f)
	{
		Tap(TEXT("LockOn"));                     // the blow is meant for somebody else
		return;
	}
	static const bool bLocks = FParse::Param(FCommandLine::Get(), TEXT("HataAutoplayLocks"));      // in every fight, as most people do
	if (!Lock && (bLocks || (Arena->Boss() && Arena->LivingEnemies() == 1)) && FightFrames % 60 == 0)
	{
		Tap(TEXT("LockOn"));
	}
	const bool bAims = Hands.guard || (Press && Hands.press != hata::autoplay::Button::Dodge);
	Stick(Direction(bAims ? hata::Normalized(Hands.aim) : Hands.stick));
	if (Press)
	{
		Tap(Press);
	}
	if (const hata::Fighter* Watch = Arena->World()->Find(Hands.watch))
	{
		// Locked on, the camera keeps the man in the picture by itself, past the hero's shoulder. A hand that goes on turning it towards him holds it behind the hero's back.
		// With -HataAutoplayLooks he does it all the same, for the worst that somebody can do to the camera (HataViewCheck.h).
		static const bool bAlways = FParse::Param(FCommandLine::Get(), TEXT("HataAutoplayLooks"));
		const bool bLetsGo = Watch == Locked && !bAlways;
		Turn(bLetsGo ? Flow()->Hero()->GetControlRotation().Yaw : Direction(Watch->position - Me->position).Rotation().Yaw, bLetsGo);
	}
}

// An order goes where he looks, or to the one he has locked on. So he turns there first, and presses the key when he looks at them. True: he is about it.
bool UHataAutoplay::GivesOrder(FHataEyes& Eyes)
{
	constexpr double SeesThem = 9.0;                             // degrees
	hata::Vec2 Aim;
	const hata::OrderKind Order = hata::autoplay::Calls(Eyes.View, Mind->Orders, Chapter.roomsBeforeBoss - Session()->Profile().run.depth, Aim);
	if (Order == hata::OrderKind::None)
	{
		return false;
	}
	const hata::Fighter* Me = Eyes.View.world->Find(Eyes.View.me);
	const AHataFighter* Lock = Flow()->Hero()->LockTarget();
	const hata::Fighter* Locked = Lock ? Eyes.View.world->Find(Lock->CoreId) : nullptr;
	const double Yaw = HataUnits::ToWorld(Aim).Rotation().Yaw;
	if (Locked && Me && hata::Dot(Aim, hata::Normalized(Locked->position - Me->position)) < 0.95f)
	{
		if (Frame - LastPress > 10) { LastPress = Frame; Tap(TEXT("LockOn")); }
		return false;
	}
	if (!Locked && FMath::Abs(FMath::FindDeltaAngleDegrees(Flow()->Hero()->GetControlRotation().Yaw, Yaw)) > SeesThem)
	{
		Turn(Yaw);
		return true;
	}
	Mind->Orders.again = Eyes.View.world->Now() + FramesPerSecond;
	Mind->Orders.answered = Eyes.View.bossState.rfind("genkei_order_", 0) == 0 ? Eyes.View.bossState.substr(13) : std::string();
	Tap(Order == hata::OrderKind::Volley ? TEXT("OrderVolley") : Order == hata::OrderKind::Charge ? TEXT("OrderCharge") : TEXT("OrderShield"));
	Picture(FString::Printf(TEXT("order_%s"), UTF8_TO_TCHAR(hata::NameOf(Order))), 45);
	return true;
}

// ---- Hands ------------------------------------------------------------------------------------------------------------------------------

void UHataAutoplay::Send(FName Act, bool bDown)
{
	const FButton* Button = nullptr;
	for (const FButton& Candidate : BotButtons) { if (Act == Candidate.Act) { Button = &Candidate; } }
	check(Button);
	FSlateApplication& Slate = FSlateApplication::Get();
	const FKey Key = Device == EKeysOrPad::Pad ? Button->Pad : Button->Keyboard;
	const FPlatformUserId User = FPlatformUserId::CreateFromInternalId(0);
	const FInputDeviceId Pad = FInputDeviceId::CreateFromInternalId(0);
	// Without a screen the viewport has no size and refuses every key, so what it would pass on goes to its client directly.
	UGameViewportClient* Client = GetGameInstance()->GetGameViewportClient();
	const TSharedPtr<SViewport> Widget = Client ? Client->GetGameViewportWidget() : nullptr;
	const bool bPassOn = !bDraws && Widget && Widget->HasUserFocus(0).IsSet();
	if (Device == EKeysOrPad::Pad)
	{
		if (bDown) { Slate.OnControllerButtonPressed(Key.GetFName(), User, Pad, false); } else { Slate.OnControllerButtonReleased(Key.GetFName(), User, Pad, false); }
	}
	else
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		if (bDown) { Slate.ProcessKeyDownEvent(Event); } else { Slate.ProcessKeyUpEvent(Event); }
	}
	if (bPassOn)
	{
		Client->InputKey(FInputKeyEventArgs(Client->Viewport, Pad, Key, bDown ? IE_Pressed : IE_Released, 0));
	}
}

void UHataAutoplay::Hold(FName Act, bool bDown)
{
	if (Down.Contains(Act) != bDown)
	{
		if (bDown) { Down.Add(Act); } else { Down.Remove(Act); }
		Send(Act, bDown);
	}
}

void UHataAutoplay::Tap(FName Act)
{
	Hold(Act, false);
	Hold(Act, true);
	Release.Add(Act, static_cast<int32>(Frame + 2));
}

void UHataAutoplay::Stick(const FVector& WorldDirection)
{
	const AHataCharacter* Hero = Flow()->Hero();
	const FRotationMatrix Heading(FRotator(0.0, Hero && Hero->GetController() ? Hero->StickYaw() : 0.0, 0.0));
	const FVector2D Wanted(FVector::DotProduct(WorldDirection, Heading.GetUnitAxis(EAxis::Y)), FVector::DotProduct(WorldDirection, Heading.GetUnitAxis(EAxis::X)));
	if (Device == EKeysOrPad::Pad)
	{
		LeftStick = Wanted;
		FSlateApplication& Slate = FSlateApplication::Get();
		const FPlatformUserId User = FPlatformUserId::CreateFromInternalId(0);
		const FInputDeviceId Pad = FInputDeviceId::CreateFromInternalId(0);
		Slate.OnControllerAnalog(EKeys::Gamepad_LeftX.GetFName(), User, Pad, static_cast<float>(Wanted.X));
		Slate.OnControllerAnalog(EKeys::Gamepad_LeftY.GetFName(), User, Pad, static_cast<float>(Wanted.Y));
		return;
	}
	const double Slack = Wanted.Size() * 0.38;                    // eight directions
	const bool bPushed = Wanted.Size() > 0.2;
	Hold(TEXT("Forward"), bPushed && Wanted.Y > Slack);
	Hold(TEXT("Back"), bPushed && Wanted.Y < -Slack);
	Hold(TEXT("Right"), bPushed && Wanted.X > Slack);
	Hold(TEXT("Left"), bPushed && Wanted.X < -Slack);
}

void UHataAutoplay::Turn(double Yaw, bool bLetsGo)
{
	const double Off = FMath::FindDeltaAngleDegrees(Flow()->Hero()->GetControlRotation().Yaw, Yaw);
	if (Device == EKeysOrPad::Pad)
	{
		const float Push = FMath::Abs(Off) < 4.0 ? 0.0f : static_cast<float>(FMath::Clamp(Off / 35.0, -1.0, 1.0));
		FSlateApplication::Get().OnControllerAnalog(EKeys::Gamepad_RightX.GetFName(), FPlatformUserId::CreateFromInternalId(0), FInputDeviceId::CreateFromInternalId(0), FMath::Abs(Push) > 0.0f ? FMath::Sign(Push) * FMath::Max(FMath::Abs(Push), 0.3f) : 0.0f);
		const double Tilt = bLetsGo ? 0.0 : FRotator::NormalizeAxis(Flow()->Hero()->GetControlRotation().Pitch) + 11.0;
		FSlateApplication::Get().OnControllerAnalog(EKeys::Gamepad_RightY.GetFName(), FPlatformUserId::CreateFromInternalId(0), FInputDeviceId::CreateFromInternalId(0), FMath::Abs(Tilt) < 3.0 ? 0.0f : static_cast<float>(-FMath::Clamp(Tilt / 20.0, -1.0, 1.0)));
		return;
	}
	if (FMath::Abs(Off) > 3.0)
	{
		FSlateApplication::Get().OnRawMouseMove(FMath::RoundToInt32(FMath::Clamp(Off * 4.0, -60.0, 60.0)), 0);
	}
}

void UHataAutoplay::LetGo()
{
	for (const FName Act : TArray<FName>(Down.Array()))
	{
		if (!Release.Contains(Act))
		{
			Hold(Act, false);
		}
	}
	if (Device == EKeysOrPad::Pad && !LeftStick.IsZero())
	{
		Stick(FVector::ZeroVector);
		FSlateApplication::Get().OnControllerAnalog(EKeys::Gamepad_RightX.GetFName(), FPlatformUserId::CreateFromInternalId(0), FInputDeviceId::CreateFromInternalId(0), 0.0f);
	}
}

// ---- Frames and pictures --------------------------------------------------------------------------------------------------------------------

void UHataAutoplay::BeginFrame()
{
	if (bOver)
	{
		return;
	}
	++Frame;
	Clock += FApp::GetDeltaTime();
	Played += Flow() && Flow()->Stage() != EStage::Title && (!bBossDown || Kind == TEXT("game")) ? FApp::GetDeltaTime() : 0.0;
	CountFrame();
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	for (auto It = Release.CreateIterator(); It; ++It)
	{
		if (Frame >= It.Value())
		{
			const FName Act = It.Key();
			It.RemoveCurrent();
			Hold(Act, false);
		}
	}
	if (Viewport && bFast && !bFilmed)
	{
		Viewport->bDisableWorldRendering = Pictures.IsEmpty() && Taking.IsEmpty() && !UHataViewCheck::Draws(*GetGameInstance());
	}
	if (Taking.IsEmpty() && !Pictures.IsEmpty() && Frame >= Pictures[0].Due)
	{
		Taking = Pictures[0].Name;
		FScreenshotRequest::RequestScreenshot(true);
	}
	if (!Viewport || !Viewport->GetWorld() || !Flow())
	{
		return;
	}
	if (ToTheBoss() && Session()->Profile().runs > 0 && Session()->Profile().run.active && Session()->Profile().run.depth < Chapter.roomsBeforeBoss && Flow()->Stage() == EStage::Room && Rooms > 0)
	{
		Line(TEXT("CHEAT"), TEXT("skips the rooms before ") + BossName());
		Flow()->SkipToBoss();
		return;
	}
	Think();
}

void UHataAutoplay::CountFrame()
{
	if (PackedFrames > 0)      // packing a picture into the log takes 0.1 s: the measuring's own time, not the game's
	{
		--PackedFrames;
		return;
	}
	const UHataFlow* F = Flow();
	const bool bCounts = !bFast && F && F->Arena() && (F->Stage() == EStage::Room || F->Stage() == EStage::Hub) && Taking.IsEmpty();
	LoadFrames = bCounts ? LoadFrames + 1 : 0;
	if (LoadFrames > FramesPerSecond)
	{
		const double Ms = FApp::GetDeltaTime() * 1000.0;
		const double Change = LoadFrames > FramesPerSecond + 1 ? FMath::Abs(Ms - FrameMs.Last()) : 0.0;
		FrameMs.Add(static_cast<float>(Ms));
		Work += FVector(FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		FVector& Place = PlaceMs.FindOrAdd(F->Stage() == EStage::Hub ? TEXT("hub") : Session()->Profile().run.roomId.empty() ? TEXT("after_the_run") : HataUnits::ToText(Session()->Profile().run.roomId));
		Place += FVector(Ms, 1.0, Change);
	}
}

// Settle: frames to wait, so that a screen has faded in or the light has come to rest. Every name is taken once.
void UHataAutoplay::Picture(const FString& Name, int32 Settle)
{
	if (bDraws && !Taken.Contains(Name))
	{
		Taken.Add(Name);
		Pictures.Add({Name, Frame + (bFast ? FMath::Max(Settle, 12) : Settle)});
		if (bProfile && Name.StartsWith(TEXT("fight_")))
		{
			GEngine->Exec(GetGameInstance()->GetWorld(), TEXT("ProfileGPU"));      // writes what the graphics chip spends its time on to the log
		}
	}
}

void UHataAutoplay::KeepPicture(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (Taking.IsEmpty())
	{
		return;
	}
	TArray64<uint8> Jpeg;
	const FImageView View(const_cast<FColor*>(Pixels.GetData()), Width, Height);
	if (static_cast<int64>(Pixels.Num()) == static_cast<int64>(Width) * Height && FImageUtils::CompressImage(Jpeg, TEXT("jpg"), View, 88))
	{
		// The packaged game may not write where the packaging script can read, so pictures go the same way as every other line.
		const FString Text = FBase64::Encode(Jpeg.GetData(), static_cast<uint32>(Jpeg.Num()));
		constexpr int32 Most = 4000;
		const int32 Lines = FMath::DivideAndRoundUp(Text.Len(), Most);
		for (int32 i = 0; i < Lines; ++i)
		{
			Line(TEXT("PICTURE"), FString::Printf(TEXT("%s %d/%d %s"), *Taking, i + 1, Lines, *Text.Mid(i * Most, Most)));
		}
	}
	else
	{
		Line(TEXT("NOTE"), TEXT("could not keep the picture ") + Taking);
	}
	Taking.Reset();
	PackedFrames = 2;
	Pictures.RemoveAt(0);
}
