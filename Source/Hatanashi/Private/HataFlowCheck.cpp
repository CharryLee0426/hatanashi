#include "HataFlowCheck.h"
#include "HataFlowNight.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataSession.h"
#include "HataSmoke.h"
#include "HataUiSettings.h"
#include "Hatanashi.h"
#include "HataUnits.h"
#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "AudioThread.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

using EFlowAsk = UHataFlow::EAsk;
using EFlowStage = UHataFlow::EStage;
using EFlowNote = UHataSession::ENote;

namespace HataFlowKeys
{
	// Without a screen the viewport has no size and refuses every key, so what it would pass on goes to its client directly. Not the
	// repeats of a key that is held: the client would take them for a new press, which does not happen with a window.
	bool InGame()
	{
		const TSharedPtr<SViewport> Widget = !FApp::CanEverRender() && GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameViewportWidget() : nullptr;
		return Widget && Widget->HasUserFocus(0).IsSet();
	}
	void Send(const FKey& Key, EInputEvent Event)
	{
		const FKeyEvent Sent(Key, FModifierKeysState(), 0, Event == IE_Repeat, 0, 0);
		const bool bInGame = InGame();
		FSlateApplication& Slate = FSlateApplication::Get();
		if (Event == IE_Released) { Slate.ProcessKeyUpEvent(Sent); } else { Slate.ProcessKeyDownEvent(Sent); }
		if (bInGame && Event != IE_Repeat)
		{
			GEngine->GameViewport->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Event, 0));
		}
	}
	void Down(const FKey& Key, bool bRepeat) { Send(Key, bRepeat ? IE_Repeat : IE_Pressed); }
	void Up(const FKey& Key) { Send(Key, IE_Released); }
	void Pad(const FKey& Key)
	{
		const FPlatformUserId User = FPlatformUserId::CreateFromInternalId(0);
		const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
		FSlateApplication::Get().OnControllerButtonPressed(Key.GetFName(), User, Device, false);
		FSlateApplication::Get().OnControllerButtonReleased(Key.GetFName(), User, Device, false);
	}
	void SomebodyElseInFront()
	{
		for (const bool bFront : {true, false, true}) { FSlateApplication::Get().ProcessApplicationActivationEvent(bFront); }
	}
	void PadGone(bool bGone)
	{
		IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Broadcast(bGone ? EInputDeviceConnectionState::Disconnected : EInputDeviceConnectionState::Connected,
			FPlatformUserId::CreateFromInternalId(0), FInputDeviceId::CreateFromInternalId(0));
	}
	bool bOwnFocus = false;                                      // the check itself says who is in front
	void Focus(bool bHas)
	{
		TGuardValue<bool> Own(bOwnFocus, true);
		FSlateApplication::Get().ProcessApplicationActivationEvent(!bHas);        // only a change is passed on, and the window may already be behind another one
		FSlateApplication::Get().ProcessApplicationActivationEvent(bHas);
	}
}
using namespace HataFlowKeys;

// ---- Life -------------------------------------------------------------------------------------------------------------------

bool UHataFlowCheck::Wanted()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return FParse::Param(FCommandLine::Get(), TEXT("HataFlowCheck"));
#endif
}

bool UHataFlowCheck::FrontCounts() { return bOwnFocus || !Wanted(); }

bool UHataFlowCheck::ShouldCreateSubsystem(UObject* Outer) const { return Super::ShouldCreateSubsystem(Outer) && Wanted(); }

void UHataFlowCheck::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UHataSession>();
	Collection.InitializeDependency<UHataFlow>();
	if (!Session().SaveFile().Contains(TEXT("check")))
	{
		Fail(TEXT("start it with -HataSaveSlot=check, it would delete the save of a person"));
		return;
	}
	for (const TCHAR* Suffix : {TEXT(""), TEXT(".bak"), TEXT(".tmp")})
	{
		IFileManager::Get().Delete(*(Session().SaveFile() + Suffix));
	}
	IFileManager::Get().Delete(*Session().RecordFile());
	if (!Session().ContentError().IsEmpty())
	{
		Fail(TEXT("the data of the game cannot be read: ") + Session().ContentError());
		return;
	}
	FParse::Value(FCommandLine::Get(), TEXT("-HataFlowCheckFps="), Fps);
	Fps = FMath::Clamp(Fps, 16, 240);
	bPictures = FApp::CanEverRender() && FParse::Param(FCommandLine::Get(), TEXT("HataFlowCheckPictures"));
	FApp::SetFixedDeltaTime(1.0 / Fps);
	FApp::SetUseFixedTimeStep(true);
	FApp::SetBenchmarking(true);
	FSlateApplication::Get().SetHandleDeviceInputWhenApplicationNotActive(true);
	Flow().OnMilestone.AddWeakLambda(this, [this](const TCHAR* What, const FString& Detail)
	{
		if (FCString::Strcmp(What, TEXT("lacks")) == 0) { Fail(TEXT("the map has not got what the rules ask for, ") + Detail); }
		Said.Add(What, Detail);
		if (FCString::Strcmp(What, TEXT("goal")) == 0) { Said.FindOrAdd(TEXT("goals")) += TEXT("|") + Detail; }      // several of them can come in one step
		++Times.FindOrAdd(What);
		if (AtPhase && FCString::Strcmp(What, TEXT("phase")) == 0)
		{
			const TFunction<void()> Do = MoveTemp(AtPhase);
			AtPhase = nullptr;
			Do();
		}
	});
	FCoreDelegates::OnBeginFrame.AddUObject(this, &UHataFlowCheck::BeginFrame);
	Plan();
}

void UHataFlowCheck::Deinitialize()
{
	FCoreDelegates::OnBeginFrame.RemoveAll(this);
	if (!bOver)
	{
		Fail(TEXT("the game was closed before the check had ended"));
	}
	Super::Deinitialize();
}

UHataFlow& UHataFlowCheck::Flow() const { return *GetGameInstance()->GetSubsystem<UHataFlow>(); }
UHataSession& UHataFlowCheck::Session() const { return *GetGameInstance()->GetSubsystem<UHataSession>(); }
float UHataFlowCheck::Darkness() const { return GetGameInstance()->GetSubsystem<UHataScreens>()->Darkness(); }
FString UHataFlowCheck::Lesson() const { return GetGameInstance()->GetSubsystem<UHataScreens>()->Lesson(); }
bool UHataFlowCheck::Knows(const TCHAR* Lesson) const { return Session().Profile().HasFlag(HataUnits::ToStd(FString(TEXT("flag_lesson_")) + Lesson)); }
bool UHataFlowCheck::Playing() const { return Flow().Asking() == EFlowAsk::None && Flow().Arena() && !Flow().Arena()->Holding() && !GetGameInstance()->GetSubsystem<UHataScreens>()->Blocking(); }

void UHataFlowCheck::Fail(const FString& Why)
{
	if (!bOver)
	{
		bOver = true;
		HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_FLOW_CHECK FAIL %s (after %d good steps, %.1f s)"), *Why, Passed, Seconds())));
		FPlatformMisc::RequestExitWithStatus(false, 1);
	}
}

void UHataFlowCheck::Finish()
{
	bOver = true;
	HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_FLOW_CHECK PASS %d steps, %.1f s"), Passed, Seconds())));
	FPlatformMisc::RequestExitWithStatus(false, 0);
}

void UHataFlowCheck::BeginFrame()
{
	if (bOver)
	{
		return;
	}
	++Frame;
	Always();
	if (bOver)
	{
		return;
	}
	if (At >= Steps.Num())
	{
		Finish();
		return;
	}
	FStep& Step = Steps[At];
	const bool bDone = Step.Done();
	if (bOver)
	{
		return;
	}
	if (bDone)
	{
		if (!Step.What.IsEmpty())
		{
			++Passed;
			HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_FLOW_CHECK ok %.1f s: %s"), Seconds(), *Step.What)));
			if (bPictures)
			{
				Picture(FString::Printf(TEXT("%03d"), Passed));
				UE_LOG(LogHata, Display, TEXT("picture %03d: %s"), Passed, *Step.What);
			}
		}
		++At;
		Age = 0;
	}
	else if (++Age > Lasting(Step.Patience))
	{
		Fail(FString::Printf(TEXT("%s; stage %d, screen %d, black %.2f"), *Step.What, static_cast<int32>(Flow().Stage()), static_cast<int32>(Flow().Asking()), Darkness()));
	}
}

void UHataFlowCheck::Picture(const FString& Name) const { FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("FlowCheck") / (Name + TEXT(".png"))), true, false); }

// What holds in every frame.
void UHataFlowCheck::Always()
{
	const AHataArena* Arena = Flow().Arena();
	if (Flow().Stage() != EFlowStage::Title) { Session().Edit().SetFlag("flag_played_by_program"); }       // again and again: a new game begins with nothing. The record of a player is another one
	if (FAudioDevice* Audio = GEngine->GetMainAudioDeviceRaw())
	{
		FAudioThread::RunCommandOnAudioThread([Audio, Into = Heard] { *Into = Audio->GetTransientPrimaryVolume(); });      // only that thread may ask
	}
	if (Arena && Arena->PlayerState())
	{
		if (Health > 0.0f) { const_cast<hata::Fighter*>(Arena->PlayerState())->health = Health; }          // nobody fights here, so nobody may die
		Most = FMath::Max(Most, Arena->LivingEnemies());
		if (bSlays && !Arena->Holding())
		{
			for (const hata::Fighter& F : Arena->World()->Fighters())
			{
				hata::Fighter& Enemy = const_cast<hata::Fighter&>(F);
				if (Enemy.team == hata::Team::Enemy && hata::InFight(Enemy)) { Enemy.health = 0.0f; Enemy.phase = hata::Phase::Dead; }
			}
		}
	}
	if (Flow().Stage() == EFlowStage::Room && Arena && Arena->StepsDone() == 1 && Darkness() > 0.02f)
	{
		Fail(TEXT("the enemies move before the room can be seen"));
	}
	if (Arena && Arena == SeenArena && Arena->StepsDone() == SeenSteps && !Arena->FrameEvents().empty())
	{
		Fail(TEXT("the events of the last step are told again in a frame without a step"));
	}
	SeenArena = Arena;
	SeenSteps = Arena ? Arena->StepsDone() : 0;
	if (bPictures)
	{
		const std::string Line = LineNow();
		HeededFor = Line == Heeded ? HeededFor + 1 : 0;
		Heeded = Line;
		if (!Line.empty() && HeededFor == Lasting(33)) { Picture(HataUnits::ToText(Line)); }
	}
	if (Flow().Stage() == EFlowStage::Title && Darkness() < 0.99f)
	{
		Fail(TEXT("the empty map can be seen behind the title"));
	}
	if (Flow().Stage() == EFlowStage::Travelling && Flow().Asking() == EFlowAsk::Pause && !bDragsHim)
	{
		Fail(TEXT("the game goes to another map behind the pause menu"));
	}
}

// ---- Steps ------------------------------------------------------------------------------------------------------------------

void UHataFlowCheck::Act(TFunction<void()> Do) { Steps.Add({FString(), [Do = MoveTemp(Do)] { Do(); return true; }}); }
void UHataFlowCheck::Look(const FString& What, TFunction<bool()> Good)
{
	Steps.Add({What, MoveTemp(Good), 0});
}
void UHataFlowCheck::Until(const FString& What, TFunction<bool()> Good) { Steps.Add({What, MoveTemp(Good)}); }
void UHataFlowCheck::Idle(int32 Frames) { Steps.Add({FString(), [this, Frames] { return Age >= Lasting(Frames); }}); }
int32 UHataFlowCheck::Lasting(int32 Frames) const { return FMath::DivideAndRoundUp(Frames * Fps, 60); }

void UHataFlowCheck::Tap(FKey Key) { Down(Key, false); Up(Key); }
void UHataFlowCheck::HoldKey(FKey Key, bool bDown)
{
	if (bDown) { Down(Key, bKeyHeld); } else if (bKeyHeld) { Up(Key); }
	KeyFrames = bDown && bKeyHeld ? KeyFrames + 1 : 0;
	bKeyHeld = bDown;
	if (KeyFrames == 10) { SomebodyElseInFront(); }              // on a machine at work that comes at any time, and may not let go of his key
}
void UHataFlowCheck::Tap(const FString& What, FKey Key, TFunction<bool()> Good)
{
	Steps.Add({What, [this, Key, Good = MoveTemp(Good)]
	{
		if (Good()) { return true; }
		if (Age % Lasting(40) == Lasting(20)) { Down(Key, false); Up(Key); }
		return false;
	}});
}

void UHataFlowCheck::HearOut() { if (Age % Lasting(40) == Lasting(20)) { Tap(EKeys::Enter); } }

void UHataFlowCheck::Press(const FString& What, FKey Key, TFunction<bool()> Good)
{
	Steps.Add({What, [Key, this, Good = MoveTemp(Good)]
	{
		if (Age == 0) { Down(Key, false); }
		const bool bGood = Good();
		if (bGood || Age == 6) { Up(Key); }
		return bGood;
	}, 60});
}

void UHataFlowCheck::Skip(const FString& What, TFunction<bool()> Good)
{
	Steps.Add({What, [this, Good = MoveTemp(Good)]
	{
		const bool bGood = Good();
		if (bPictures)
		{
			const bool bTalk = Flow().Asking() == EFlowAsk::Dialogue;
			if (bTalk && !bGood) { HearOut(); }
			HoldKey(EKeys::Escape, !bGood && !bTalk && Age >= 20);
			return bGood;
		}
		if (bGood) { Up(EKeys::Escape); } else if (Age >= 20) { Down(EKeys::Escape, Age > 20); }
		return bGood;
	}, Hearing()});
}

void UHataFlowCheck::Learn(const TCHAR* Taught, FKey Key, int32 Held)
{
	const FString Name = Taught;
	Until(Name + TEXT(" is taught in the fight"), [this, Name] { return Lesson() == Name && !Knows(*Name); });
	Steps.Add({Name + TEXT(" is learned by doing it"), [this, Name, Key, Frames = Lasting(Held)]
	{
		const bool bKnows = Knows(*Name);
		if (Age % (Frames + 25) == 12) { Down(Key, false); }
		if (bKnows || Age % (Frames + 25) == 12 + Frames) { Up(Key); }
		return bKnows;
	}});
	Until(Name + TEXT(" is not taught any more"), [this, Name] { return Lesson() != Name; });
}

void UHataFlowCheck::Plan()
{
	const auto Asking = [this](EFlowAsk Ask) { return [this, Ask] { return Flow().Asking() == Ask; }; };
	const auto Free = [this] { return Playing(); };
	const auto Volume = [this] { return !GEngine->GetMainAudioDeviceRaw() || FMath::IsNearlyEqual(Heard->load(), FHataUiSettings::Get().Volume, 0.001f); };
	const auto Pause = [=, this](const FString& Why)
	{
		Until(Why, Asking(EFlowAsk::Pause));
		Act([] { Focus(true); PadGone(false); });
		Tap(TEXT("and escape goes on"), EKeys::Escape, Free);
	};

	// ---- A new game ----
	Until(TEXT("the title comes up"), Asking(EFlowAsk::Title));
	Look(TEXT("over black"), [this] { return Darkness() > 0.99f; });
	const bool bStage = FParse::Param(FCommandLine::Get(), TEXT("HataFlowCheckStage"));
	const bool bFifth = bStage || FParse::Param(FCommandLine::Get(), TEXT("HataFlowCheckFifth")), bFourth = bFifth || FParse::Param(FCommandLine::Get(), TEXT("HataFlowCheckFourth")), bThird = bFourth || FParse::Param(FCommandLine::Get(), TEXT("HataFlowCheckThird"));
	if (bThird || FParse::Param(FCommandLine::Get(), TEXT("HataFlowCheckLater")))
	{
		Tap(TEXT("a new game"), EKeys::Enter, [this] { return Flow().Stage() == EFlowStage::Night; });
		Settle(TEXT("up to the first fight"), [this] { return Flow().Stage() == EFlowStage::Room; });
		if (!bThird) { PlanLater(); }
		if (!bFourth) { PlanThird(); }
		if (!bFifth) { PlanFourth(); }
		if (!bStage) { PlanFifth(); }
		PlanStage();
		return;
	}
	const auto Line = [this] { return Flow().Asking() == EFlowAsk::Dialogue && !Flow().Spoken.empty() ? HataUnits::ToText(Flow().Spoken[Flow().SpokenNow]->id) : FString(); };
	const auto InHouse = [this] { return Flow().Stage() == EFlowStage::Night && Flow().Night.IsValid(); };
	Tap(TEXT("a new game begins in the house"), EKeys::Enter, [InHouse, Line] { return InHouse() && Line() == TEXT("line_ch1_intro_first_01"); });
	Look(TEXT("before the burnt field"), [this] { return Session().Profile().run.roomId == "room_ch1_burnt_paddy"; });
	Until(TEXT("his sister is seen"), [this, Line] { return Darkness() < 0.02f && Line() == TEXT("line_ch1_intro_first_01"); });
	Look(TEXT("the lines of the opening do not count as heard yet"), [this] { return !Session().Profile().HasFlag("flag_ch1_goal") && Session().Noted(EFlowNote::IntroDue); });
	Skip(TEXT("escape held down skips the house"), [this, Line] { return Flow().Stage() == EFlowStage::Room && Line() == TEXT("line_ch1_intro_first_07"); });
	Skip(TEXT("and, pressed again, what he says outside"), [this] { return Flow().Asking() != EFlowAsk::Dialogue; });
	Steps.Add({TEXT("and does nothing else while it stays down"), [this]
	{
		Down(EKeys::Escape, true);
		if (Flow().Asking() != EFlowAsk::None) { Fail(TEXT("the key that skipped the talk opened another screen")); }
		return Age > Lasting(90);
	}});
	Act([] { Up(EKeys::Escape); });
	Look(TEXT("now they do"), [this] { return Session().Profile().HasFlag("flag_ch1_goal") && !Session().Noted(EFlowNote::IntroDue); });
	Until(TEXT("the fight runs"), Free);
	Until(TEXT("the volume is what the options say, also after a map was loaded"), Volume);

	Press(TEXT("pressed once more, the same key does open the pause menu"), EKeys::Escape, Asking(EFlowAsk::Pause));
	Tap(TEXT("and closes it"), EKeys::Escape, Free);

	// ---- Nobody is there ----
	Act([] { Focus(false); });
	Pause(TEXT("losing the focus pauses the fight"));
	Act([] { Pad(EKeys::Gamepad_RightThumbstick); PadGone(true); });
	Pause(TEXT("a gamepad that is switched off pauses the fight"));
	Act([] { Down(EKeys::F9, false); Up(EKeys::F9); PadGone(true); });
	Idle(30);
	Look(TEXT("but not when somebody plays with the keyboard"), Free);
	Act([] { PadGone(false); });

	// ---- What is taught while playing ----
	const auto Foes = [this](bool bLiving)
	{
		int32 Count = 0;
		for (const hata::Fighter& F : Flow().Arena()->World()->Fighters()) { Count += F.team == hata::Team::Enemy && (!bLiving || F.phase != hata::Phase::Dead) ? 1 : 0; }
		return Count;
	};
	Look(TEXT("who begins has one man before him, and the others wait"), [Foes] { return Foes(false) == 1 && Foes(true) == 1; });
	Learn(TEXT("walk"), EKeys::W, 60);
	Learn(TEXT("strike"), EKeys::J, 4);
	Look(TEXT("nobody tells him to choose one of several while there is one"), [this] { return !Knows(TEXT("lock_on")) && Lesson() != TEXT("lock_on"); });
	Learn(TEXT("dodge"), EKeys::SpaceBar, 4);
	Learn(TEXT("guard"), EKeys::LeftShift, 120);

	// ---- The disk ----
	Act([this] { IFileManager::Get().MakeDirectory(*(Session().SaveFile() + TEXT(".tmp")), true); Since = FPlatformTime::Seconds(); Session().SaveSoon(); Since = FPlatformTime::Seconds() - Since; });
	Look(TEXT("saving does not hold up the picture"), [this] { return Since < 0.01; });
	Until(TEXT("a save that cannot be written is known"), [this] { return !Session().WriteProblem().IsEmpty(); });
	Act([this] { IFileManager::Get().DeleteDirectory(*(Session().SaveFile() + TEXT(".tmp"))); Session().WriteSave(); });
	Look(TEXT("until writing works again"), [this] { return Session().WriteProblem().IsEmpty(); });

	// ---- The end of a fight ----
	const auto Field = [this] { const TObjectPtr<AHataMarker>* Found = Flow().Markers.FindByPredicate([](const AHataMarker* One) { return One && One->Kind == EHataMarker::Look && One->Id == TEXT("line_ch1_room_paddy_01"); }); return Found ? Found->Get() : nullptr; };
	Act([this, Field]
	{
		if (Field()) { return; }                                 // the map marks the thing he will talk about, or this does
		AHataMarker* Look = Flow().GetWorld()->SpawnActor<AHataMarker>(Flow().Hero()->Feet() + FVector(700.0, 0.0, 60.0), FRotator::ZeroRotator);
		Look->Kind = EHataMarker::Look;
		Look->Id = TEXT("line_ch1_room_paddy_01");
		Flow().Markers.Add(Look);
	});
	Steps.Add({TEXT("the others come one after the other, never two at once"), [this, Foes]
	{
		if (Foes(true) > 1) { Fail(TEXT("two of them stand there")); }
		for (const hata::Fighter& F : Flow().Arena()->World()->Fighters())
		{
			hata::Fighter& Enemy = const_cast<hata::Fighter&>(F);
			if (Enemy.team == hata::Team::Enemy) { Enemy.health = 0.0f; Enemy.phase = hata::Phase::Dead; }
		}
		return Foes(false) == 3;
	}});
	Idle(20);
	Press(TEXT("pausing right after the last blow"), EKeys::Escape, Asking(EFlowAsk::Pause));
	Steps.Add({TEXT("the pause menu stays although the talk of the room is due"), [this]
	{
		if (Flow().Asking() != EFlowAsk::Pause) { Fail(TEXT("something took the place of the pause menu")); }
		return Age > Lasting(240);
	}});
	Tap(TEXT("then what he says about the field"), EKeys::Escape, [this] { return Flow().Asking() == EFlowAsk::Dialogue && Said.FindRef(TEXT("scene")).StartsWith(TEXT("room")); });
	Idle(8);
	Look(TEXT("with a picture of it"), [this, Field]
	{
		const ACameraActor* Camera = Flow().Shot.Get();
		return Camera && Flow().ShotSeen.Thing == Field()->GetActorLocation() && (Field()->GetActorLocation() - Camera->GetActorLocation()).GetSafeNormal().Dot(Camera->GetActorForwardVector()) > 0.96;
	});
	Skip(TEXT("the room opens after it"), [this] { return Times.FindRef(TEXT("open")) > 0; });

	Until(TEXT("then the way to the reward is taught"), [this] { return Lesson() == TEXT("reward"); });

	// ---- Gonzo ----
	Act([this] { Flow().SkipToBoss(); });
	Until(TEXT("Gonzo speaks"), [this] { return Flow().Stage() == EFlowStage::Room && Flow().Asking() == EFlowAsk::Dialogue && Said.FindRef(TEXT("scene")).StartsWith(TEXT("boss_intro")); });
	Act([] { Focus(false); });
	Skip(TEXT("losing the focus during a talk pauses when the fight begins"), Asking(EFlowAsk::Pause));
	Pause(TEXT("that is one pause"));
	Act([this] { Flow().Arena()->OnMechanic.Broadcast(Flow().Arena()->BodyOf(1), TEXT("spear_stuck")); });
	Act([this] { Flow().Arena()->OnQuiet.Broadcast(); });
	Until(TEXT("Gonzo falls and speaks of the spear that a post has caught"), [this] { return Flow().Asking() == EFlowAsk::Dialogue && Said.FindRef(TEXT("scene")).StartsWith(TEXT("boss_defeat line_ch1_gonzo_defeat_01")); });
	Look(TEXT("his last talk is still due"), [this] { return Session().Noted(EFlowNote::VictoryDue) && Session().Noted(EFlowNote::PromotionDue) && !Session().Profile().HasFlag("flag_ch1_promoted"); });

	// ---- The game is closed in the middle of it, and started again ----
	Act([this] { Said.Reset(); Session().WriteSave(); Flow().Travel(UHataFlow::EPlace::Title); });
	Until(TEXT("the title once more"), Asking(EFlowAsk::Title));
	Tap(TEXT("going on tells the end of the chapter again"), EKeys::Enter, [this] { return Flow().Asking() == EFlowAsk::Dialogue && Said.FindRef(TEXT("scene")).StartsWith(TEXT("boss_defeat")); });
	Look(TEXT("what he has learned was in the save"), [this] { return Knows(TEXT("walk")) && Knows(TEXT("strike")) && Knows(TEXT("dodge")) && Knows(TEXT("guard")) && !Knows(TEXT("reward")); });
	Look(TEXT("over black, before anything of the ferry"), [this] { return Darkness() > 0.99f && !Said.Contains(TEXT("hub")); });
	Skip(TEXT("then the promotion"), Asking(EFlowAsk::Promotion));
	Tap(TEXT("then the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
	Look(TEXT("nothing is due any more"), [this] { return !Session().Noted(EFlowNote::VictoryDue) && !Session().Noted(EFlowNote::PromotionDue) && Session().Profile().HasFlag("flag_ch1_promoted"); });
	Skip(TEXT("and its talk"), [this] { return Playing() && Darkness() < 0.02f; });

	// ---- Somebody crosses the river ----
	const auto ChildHere = [this] { return Flow().People.ContainsByPredicate([](const AHataFighter* One) { return One && One->DisplayName.ToString() == TEXT("孩子"); }); };
	Act([this]
	{
		Session().Edit().SetFlag("flag_met_child");
		Session().Edit().SetFlag("flag_ch1_well_tag");
		Flow().RefreshHub();
	});
	Look(TEXT("the child waits at the ferry"), ChildHere);
	Act([this]
	{
		const UHataFlow::FSpot* Nun = Flow().Usable.FindByPredicate([](const UHataFlow::FSpot& One) { return One.Id == TEXT("寂舟"); });
		if (!Nun) { Fail(TEXT("寂舟 is not there")); return; }
		const TFunction<void()> Use = Nun->Use;
		Use();
	});
	Until(TEXT("her name is read out"), [this] { return Flow().Asking() == EFlowAsk::Dialogue && Said.FindRef(TEXT("scene")).StartsWith(TEXT("hub line_hub_child_named_01")); });
	Look(TEXT("while she is still there"), ChildHere);
	Skip(TEXT("then the picture goes black"), [this, ChildHere] { return Said.FindRef(TEXT("crosses")) == TEXT("孩子") && Darkness() > 0.99f; });
	Until(TEXT("and she has gone"), [this, ChildHere]
	{
		if (Darkness() > 0.02f || !Playing()) { return false; }
		if (ChildHere()) { Fail(TEXT("the child still sits there")); }
		return true;
	});

	// ---- The doors at the ferry ----
	const auto Names = [this] { FString Out; for (const FHataDoor& Door : Flow().DoorsShown()) { Out += Door.RoomId + TEXT(" "); } return Out; };
	Act([this] { Flow().SetOut(); });
	Until(TEXT("the first doors"), Asking(EFlowAsk::Doors));
	Act([this, Names] { Noted = Names(); });
	Tap(TEXT("he stays for now"), EKeys::Escape, Free);
	Act([this] { Flow().SetOut(); });
	Until(TEXT("and asks again"), Asking(EFlowAsk::Doors));
	Look(TEXT("the same doors"), [this, Names] { return Noted == Names(); });
	Act([this] { Counted = Session().Profile().runs; });
	Tap(TEXT("he goes"), EKeys::Enter, [this] { return Flow().Stage() == EFlowStage::Room && Session().Profile().runs == Counted + 1; });
	Skip(TEXT("and is there"), Free);
	Until(TEXT("the volume still holds"), Volume);

	// ---- The opening, line by line ----
	Act([this] { Session().StartNewGame(); Flow().Seeds.clear(); Flow().SetOut(); });
	Until(TEXT("a second new game begins with his sister, before the burnt field again"), [this, InHouse, Line] { return InHouse() && Line() == TEXT("line_ch1_intro_first_01") && Session().Profile().run.roomId == "room_ch1_burnt_paddy"; });
	Tap(TEXT("the door gives before a man speaks in the house"), EKeys::Enter, [this, Line] { return Line() == TEXT("line_ch1_intro_first_05") && Flow().Night->DoorOpen() && Darkness() < 0.02f; });
	Tap(TEXT("she is only heard when she is dragged away"), EKeys::Enter, [Line] { return Line() == TEXT("line_ch1_intro_first_06"); });
	Until(TEXT("over black"), [this] { return Darkness() > 0.99f; });
	Tap(TEXT("he is in the field when he answers"), EKeys::Enter, [this, Line] { return Flow().Stage() == EFlowStage::Room && Line() == TEXT("line_ch1_intro_first_07"); });
	Until(TEXT("and is seen there"), [this, Line] { return Darkness() < 0.02f && Line() == TEXT("line_ch1_intro_first_07"); });
	Look(TEXT("nothing of the opening counts as heard yet"), [this] { return Session().Profile().seenLines.empty() && Session().Noted(EFlowNote::IntroDue); });

	// ---- A game that was closed in the middle of the opening tells it again, over black ----
	Act([this] { Session().StartNewGame(); Flow().Seeds.clear(); Flow().SetOut(); });
	Until(TEXT("a third one"), InHouse);
	Idle(20);
	Act([this] { Flow().Travel(UHataFlow::EPlace::Title); });
	Until(TEXT("is closed in the house"), Asking(EFlowAsk::Title));
	Tap(TEXT("and goes on in the field, from the first line"), EKeys::Enter, [this, Line] { return Flow().Stage() == EFlowStage::Room && Line() == TEXT("line_ch1_intro_first_01"); });
	Tap(TEXT("inside the house nothing is seen"), EKeys::Enter, [this, Line]
	{
		const bool bOutside = Line() == TEXT("line_ch1_intro_first_07");
		if (!bOutside && Darkness() < 0.99f) { Fail(TEXT("the picture comes before he stands outside")); }
		return bOutside;
	});
	Until(TEXT("and he is seen when he stands outside, while he still speaks"), [this, Line] { return Darkness() < 0.02f && Line() == TEXT("line_ch1_intro_first_07"); });
	Tap(TEXT("the fight follows"), EKeys::Enter, Free);

	PlanLater();
	PlanThird();
	PlanFourth();
	PlanFifth();
	PlanStage();
}
