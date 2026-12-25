#include "HataUi.h"
#include "HataArena.h"
#include "HataFeedback.h"
#include "HataFlowCheck.h"
#include "HataPointer.h"
#include "HataSession.h"
#include "HataUiHud.h"
#include "HataUiLessons.h"
#include "HataUiSettings.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Misc/App.h"
#include "Widgets/SLeafWidget.h"

namespace HataUi
{
// The one widget: it covers the viewport and hands everything to FHataUi.
class SHataRoot : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SHataRoot) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const TSharedRef<FHataUi>& InUi)
	{
		Ui = InUi;
		SetCanTick(false);
		ForceVolatile(true);
		SetVisibility(EVisibility::HitTestInvisible);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.0, 1.0); }
	virtual bool SupportsKeyboardFocus() const override { return true; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const TSharedPtr<FHataUi> Pinned = Ui.Pin();
		return Pinned ? Pinned->Paint(Geometry, Out, Layer) : Layer;
	}

	virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override
	{
		const TSharedPtr<FHataUi> Pinned = Ui.Pin();
		return Pinned && Pinned->Key(Event.GetKey(), true, Event.IsRepeat()) ? FReply::Handled() : FReply::Unhandled();
	}
	virtual FReply OnKeyUp(const FGeometry&, const FKeyEvent& Event) override
	{
		const TSharedPtr<FHataUi> Pinned = Ui.Pin();
		return Pinned && Pinned->Key(Event.GetKey(), false, false) ? FReply::Handled() : FReply::Unhandled();
	}
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override { return Mouse(Geometry, Event, true); }
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override { return Mouse(Geometry, Event, true); }
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override { return Mouse(Geometry, Event, false); }
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (const TSharedPtr<FHataUi> Pinned = Ui.Pin())
		{
			Pinned->MouseMoved(Pixels(Geometry, Event), FVector2f(Event.GetCursorDelta()));
		}
		return FReply::Handled();
	}
	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& Event) override
	{
		if (const TSharedPtr<FHataUi> Pinned = Ui.Pin())
		{
			Pinned->MouseWheel(Event.GetWheelDelta());
		}
		return FReply::Handled();
	}
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override
	{
		const TSharedPtr<FHataUi> Pinned = Ui.Pin();
		return FCursorReply::Cursor(Pinned && Pinned->Device() == EHataDevice::Keyboard && !Pinned->Grabs() ? EMouseCursor::Default : EMouseCursor::None);
	}

private:
	static FVector2f Pixels(const FGeometry& Geometry, const FPointerEvent& Event) { return FVector2f(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) * Geometry.Scale; }
	FReply Mouse(const FGeometry& Geometry, const FPointerEvent& Event, bool bDown)
	{
		const TSharedPtr<FHataUi> Pinned = Ui.Pin();
		if (Pinned && Event.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			Pinned->MousePressed(Pixels(Geometry, Event), bDown);
			// A hand that writes must not come to the edge of the screen: then only the movement counts, not the place.
			return !bDown ? FReply::Handled().ReleaseMouseCapture() : Pinned->Grabs() ? FReply::Handled().CaptureMouse(SharedThis(this)).UseHighPrecisionMouseMovement(SharedThis(this)) : FReply::Handled().CaptureMouse(SharedThis(this));
		}
		return FReply::Handled();
	}

	TWeakPtr<FHataUi> Ui;
};

namespace
{
	constexpr float LeaveSeconds = 0.16f;
}

FHataUi::FHataUi(UHataScreens& InOwner)
	: Owner(InOwner), Watch(MakeShared<FHataUiWatch>()), Pictures(MakeUnique<FHataArt>(InOwner.Art)), Hud(MakeUnique<FHataHud>(*this)), Teacher(MakeUnique<FHataLessons>(*this))
{
	Ticker = FTSTicker::GetCoreTicker().AddTicker(TEXT("HataUi"), 0.0f, [this](float Seconds) { return Tick(Seconds); });
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().RegisterInputPreProcessor(Watch);
		Front = FSlateApplication::Get().OnApplicationActivationStateChanged().AddLambda([this](bool bActive) { if (!bActive && UHataFlowCheck::FrontCounts()) { LetGo(); } });
	}
	if (!Pictures->Complete())
	{
		UE_LOG(LogHata, Warning, TEXT("%d interface assets are missing, the first is %s. Run Tools/Editor/import_ui.py."), Pictures->MissingNames().Num(), *Pictures->MissingNames()[0].ToString());
	}
}

FHataUi::~FHataUi()
{
	FTSTicker::RemoveTicker(Ticker);
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Watch);
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(Front);
	}
	if (Viewport.IsValid() && Root)
	{
		Viewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	}
}

// ---- What the game asks for ------------------------------------------------------------------------------------------------

void FHataUi::Show(TSharedRef<FHataScreen> Screen, TFunction<void(int32)> Done)
{
	if (bTouring && !bTourCall)
	{
		return;                                  // the tour owns the screen; the game behind it stands still
	}
	Replace();
	Screen->Ui = this;
	Current = Screen;
	CurrentDone = MoveTemp(Done);
	Owner.bBlocking = true;
	HoverZone = PressedZone = INDEX_NONE;
	TakeInput(true);
}

void FHataUi::Replace()
{
	if (Current)
	{
		Answers.Add({MoveTemp(CurrentDone), Current->Neutral(), GFrameCounter, true});
		Leaving = Current;
		LeavingFor = 0.0f;
		Current.Reset();
	}
}

void FHataUi::Answer(int32 Choice)
{
	if (Current)
	{
		Answers.Add({MoveTemp(CurrentDone), Choice, GFrameCounter, true});
		if (Current->HidesWorld() && !bTouring)
		{
			Black = BlackFrom = BlackTo = 1.0f;  // it leaves for another place, so what it has hidden must not flash up behind it
		}
		Leaving = Current;
		LeavingFor = 0.0f;
		Current.Reset();
	}
}

void FHataUi::Deliver()
{
	// Blocking() stays true until the answer is out, so the arena cannot slip a step in between two screens.
	TArray<FAnswer> Due;
	for (int32 I = 0; I < Answers.Num();)
	{
		if (Answers[I].Frame < GFrameCounter)
		{
			Due.Add(MoveTemp(Answers[I]));
			Answers.RemoveAt(I);
		}
		else
		{
			++I;
		}
	}
	if (Due.IsEmpty())
	{
		return;
	}
	Owner.bBlocking = Current.IsValid();
	for (FAnswer& Answer : Due)
	{
		if (Answer.Done)
		{
			Answer.Done(Answer.Choice);
		}
	}
	Owner.bBlocking = Blocking();
}

void FHataUi::ShowHud(AHataArena* Arena)
{
	if (!bTouring || bTourCall)
	{
		Shown = Arena;
		Hud->Attach(Arena);
		Teacher->Attach(Arena);
		if (!Arena)
		{
			GatherFacts();                       // a finished run was still on show, see there
		}
	}
}

void FHataUi::ShowPrompt(const FString& Text, bool bHold)
{
	if (!bTouring || bTourCall)
	{
		Prompt = Text;
		bPromptHold = Text.IsEmpty() ? bPromptHold : bHold;     // it fades out as what it was
	}
}

void FHataUi::ShowGoal(const hata::EncounterDef* Goal, const hata::EncounterState& State)
{
	if (!bTouring || bTourCall)
	{
		Hud->SetGoal(Goal, State);
	}
}

void FHataUi::ShowGuns(const std::vector<hata::GunRow>& Rows)
{
	if (!bTouring || bTourCall)
	{
		Hud->SetGuns(Rows);
	}
}

void FHataUi::Fade(bool bToBlack, float Seconds, TFunction<void()> Done)
{
	if (bTouring && !bTourCall)
	{
		return;
	}
	Attach();                                    // the first map must not be seen before it is black
	if (FadeDone)
	{
		Answers.Add({[Call = MoveTemp(FadeDone)](int32) { Call(); }, 0, GFrameCounter, false});
	}
	BlackFrom = Black;
	BlackTo = bToBlack ? 1.0f : 0.0f;
	FadeTime = 0.0f;
	FadeLength = FMath::Max(Seconds, 0.0f);
	Black = FadeLength > 0.0f ? Black : BlackTo;                 // at once means before the next picture
	FadeDone = Done ? MoveTemp(Done) : TFunction<void()>([] {});
}

void FHataUi::Cue(FName Name)
{
	const UWorld* Here = World();
	if (UHataFeedback* Feedback = Here ? Here->GetSubsystem<UHataFeedback>() : nullptr)
	{
		Feedback->Ui(Name);
	}
}

// ---- Every frame -----------------------------------------------------------------------------------------------------------

bool FHataUi::Tick(float Seconds)
{
	const TSharedRef<FHataUi> KeepAlive = AsShared();
	Seconds = FMath::Min(Seconds, 0.1f);         // after a long load nothing should jump
	Attach();
	if (Heard.Get() != World())
	{
		Heard = World();
		FHataUiSettings::Set(FHataUiSettings::Get(), false);      // loading a map sets the volume of the engine back to 100 %
	}
	if ((FactsWait -= Seconds) <= 0.0f)
	{
		FactsWait = 0.2f;
		GatherFacts();
	}
	if (Leaving && (LeavingFor += Seconds) > LeaveSeconds)
	{
		Leaving.Reset();
	}
	if (Current)
	{
		Current->Age += Seconds;
		Current->Tick(Seconds);
		if (Current && !Root && Current->Age > 2.0f)
		{
			Answer(Current->FirstChoice());      // a game without a viewport has nobody who could press a key
		}
	}
	if (FadeDone)
	{
		FadeTime += Seconds;
		const float Part = FadeLength > 0.0f ? FMath::Min(FadeTime / FadeLength, 1.0f) : 1.0f;
		Black = FMath::Lerp(BlackFrom, BlackTo, Part);
		if (Part >= 1.0f)
		{
			// This frame draws the finished fade; the next one reports it.
			Answers.Add({[Call = MoveTemp(FadeDone)](int32) { Call(); }, 0, GFrameCounter, false});
			FadeDone = nullptr;
		}
	}
	const float Wanted = Current || Owner.bBlocking ? 0.0f : 1.0f;
	HudStrength = FMath::FInterpConstantTo(HudStrength, Wanted, Seconds, Wanted > HudStrength ? 4.0f : 8.0f);
	const bool bPrompt = !Prompt.IsEmpty() && Wanted > 0.0f;
	if (bPrompt)
	{
		PromptShown = Prompt;
	}
	PromptStrength = FMath::FInterpConstantTo(PromptStrength, bPrompt ? 1.0f : 0.0f, Seconds, 7.0f);
	Free = FMath::FInterpConstantTo(Free, FreeWanted, Seconds, 1200.0f);
	Hud->Tick(Seconds);
	Teacher->Tick(Seconds);
	TickSaid(Seconds);

	Deliver();
	if (!Owner.bBlocking && bInputForScreen)
	{
		TakeInput(false);
	}
	if (Viewport.IsValid()) { HataPointer::Tick(Viewport->GetWindow(), !Current && !bInputForScreen, Seconds); }
	// A new level brings a new controller, and other widgets can take the focus: take it back while a screen is open.
	if (Current && Root && (FocusWait -= Seconds) <= 0.0f)
	{
		FocusWait = 0.25f;
		if (InputPlayer.Get() != Player() || !Root->HasAnyUserFocus())
		{
			TakeInput(true);
		}
	}
	return true;
}

void FHataUi::Attach()
{
	UGameViewportClient* Client = Owner.GetGameInstance() ? Owner.GetGameInstance()->GetGameViewportClient() : nullptr;
	if (!Client || !FSlateApplication::IsInitialized() || !Client->GetGameViewportWidget())
	{
		return;
	}
	if (!Root)
	{
		SAssignNew(Root, SHataRoot, AsShared());
	}
	if (Viewport.Get() != Client || !Root->GetParentWidget())
	{
		Viewport = Client;
		Client->AddViewportWidgetContent(Root.ToSharedRef(), 40);
		FHataUiSettings::Set(FHataUiSettings::Get(), false);      // applies the stored volume
	}
}

void FHataUi::TakeInput(bool bForScreen)
{
	Attach();
	APlayerController* Now = Player();
	if (!Root || !Now || !Now->IsLocalController())
	{
		return;
	}
	if (!bForScreen && !bInputForScreen)
	{
		return;                                  // the game never lost its input
	}
	bInputForScreen = bForScreen;
	InputPlayer = Now;
	Now->FlushPressedKeys();                     // a key held while the screen opens would otherwise stay down for ever
	Now->bShowMouseCursor = bForScreen;
	Root->SetVisibility(bForScreen ? EVisibility::Visible : EVisibility::HitTestInvisible);
	if (bForScreen)
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Root);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Now->SetInputMode(Mode);
		FSlateApplication::Get().SetAllUserFocus(Root, EFocusCause::SetDirectly);
	}
	else
	{
		Now->SetInputMode(FInputModeGameOnly());
		FSlateApplication::Get().SetAllUserFocusToGameViewport(EFocusCause::SetDirectly);
	}
}

APlayerController* FHataUi::Player() const { return Owner.GetGameInstance() ? Owner.GetGameInstance()->GetFirstLocalPlayerController() : nullptr; }
UWorld* FHataUi::World() const { return Owner.GetGameInstance() ? Owner.GetGameInstance()->GetWorld() : nullptr; }
const UHataSession* FHataUi::GameSession() const { return Owner.GetGameInstance() ? Owner.GetGameInstance()->GetSubsystem<UHataSession>() : nullptr; }
FKey FHataUi::KeyFor(EHataUiAct Act) const { return HataUiInput::KeyFor(Act, Device(), Player()); }

void FHataUi::GatherFacts()
{
	const UHataSession* From = Session();
	if (!From)
	{
		return;
	}
	const hata::Profile& Profile = From->Profile();
	// The save counts a victory, a death or giving up at once: the run is empty and the new rank is set while the last blow can
	// still be seen. The HUD keeps showing the run that has just ended, until it is taken away.
	if (Shown.IsValid() && Known.bRunActive && !Profile.run.active)
	{
		return;
	}
	const hata::RunContent& Content = From->Content();
	const std::vector<std::string>& Names = Content.doorText.rankNames;
	FHataFacts Next;
	Next.Rank = Profile.rank;
	Next.RankName = static_cast<size_t>(Profile.rank) < Names.size() ? HataUnits::ToText(Names[static_cast<size_t>(Profile.rank)]) : FString();
	Next.bRunActive = Profile.run.active;
	Next.Coins = Profile.run.coins;
	Next.Depth = Profile.run.depth;
	Next.RoomId = HataUnits::ToText(Profile.run.roomId);
	if (const hata::ChapterStory* Story = From->StoryOf(Profile.run.chapterId)) { Next.Goal = HataUnits::ToText(hata::GoalNow(*Story, Profile)); }
	for (const hata::ChapterDef& Chapter : Content.chapters)
	{
		if (Chapter.id == Profile.run.chapterId)
		{
			Next.ChapterName = HataUnits::ToText(Chapter.name);
			Next.DepthMax = Chapter.roomsBeforeBoss + 1;
			for (const hata::RoomDef& Room : Chapter.rooms)
			{
				if (Room.id == Profile.run.roomId)
				{
					Next.RoomName = HataUnits::ToText(Room.name);
					Next.RoomKind = Room.kind;
					Next.bRoomAsks = FHataHud::Shows(Room.encounter.kind);
					Next.RoomSign = Room.encounter.kind == hata::EncounterKind::Settle ? HataUnits::ToText(Room.sign) : FString();
				}
			}
		}
	}
	for (const std::string& Id : Profile.run.boons)
	{
		for (const hata::BoonDef& Boon : Content.boons)
		{
			if (Boon.id == Id)
			{
				Next.Boons.Add({HataUnits::ToText(Boon.id), HataUnits::ToText(Boon.name), HataUnits::ToText(Boon.school), HataUnits::ToText(hata::BoonText(Content, Profile, Boon)), Boon.rarity});
			}
		}
	}
	Known = MoveTemp(Next);
}

// ---- The widget's side ------------------------------------------------------------------------------------------------------

int32 FHataUi::Paint(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer)
{
	const double Started = FPlatformTime::Seconds();
	Zones.Reset();
	FHataPaint Paint(Out, Geometry, Layer, *Pictures, Zones, Wraps);
	PaintScale = Paint.Scale;
	Canvas = FVector2f(Paint.W, Paint.H);
	Paint.TextScale = FHataUiSettings::Get().TextScale;
	Paint.Now = FApp::GetCurrentTime() - GStartTime;
	Seen.Words.Reset();
	Paint.Heard = bTouring ? &Seen.Words : nullptr;
	Free = FMath::Min(Free, Paint.H);

	if (Backdrop)
	{
		FSlateDrawElement::MakeBox(Out, ++Paint.Layer, Geometry.ToPaintGeometry(), Backdrop.Get(), ESlateDrawEffect::None, Backdrop->TintColor.GetSpecifiedColor());
	}
	if (HudStrength > 0.01f)
	{
		Paint.Alpha = HudStrength;
		Hud->Paint(Paint);
		Teacher->Paint(Paint);
	}
	if (PromptStrength > 0.01f)
	{
		Paint.Alpha = PromptStrength;
		Hud->PaintPrompt(Paint, PromptShown, bPromptHold);
	}
	PaintSaid(Paint);
	// Black lies over the world and under the screens: the opening is spoken on black.
	if (Black > 0.002f)
	{
		Paint.Alpha = 1.0f;
		Paint.Fill(-2.0f, -2.0f, Paint.W + 4.0f, Paint.H + 4.0f, FLinearColor(0.0f, 0.0f, 0.0f, Black));
	}
	// Everything over the fight has been drawn. What the marks of the next frame have to leave free.
	FreeWanted = Paint.H;
	for (const FBox2f& Line : Paint.Kept)
	{
		FreeWanted = Line.Min.Y > Paint.H * 0.5f ? FMath::Min(FreeWanted, Line.Min.Y) : FreeWanted;
	}
	Seen.Kept = MoveTemp(Paint.Kept);
	Seen.Marks = MoveTemp(Paint.Marks);
	Seen.Discs = MoveTemp(Paint.Discs);
	Seen.Him = Paint.Him;
	Seen.Scale = Paint.Scale;
	Seen.Thread = SaidThread;
	if (Leaving)
	{
		Paint.bZones = false;
		Paint.Alpha = FMath::Clamp(1.0f - LeavingFor / LeaveSeconds, 0.0f, 1.0f);
		Leaving->Paint(Paint);
		Paint.bZones = true;
	}
	if (Current)
	{
		Paint.Alpha = Current->HidesWorld() && Leaving && Leaving->HidesWorld() ? 1.0f : HataEase::In(Current->Age, 0.0f, 0.18f);
		Paint.Shift = FVector2f::ZeroVector;
		Current->Paint(Paint);
	}
	PaintSeconds += FPlatformTime::Seconds() - Started;
	++PaintCount;
	return Paint.Layer;
}

bool FHataUi::Key(const FKey& Which, bool bDown, bool bRepeat)
{
	const EHataKey Meaning = HataUiInput::Meaning(Which);
	if (!Current || Meaning == EHataKey::None)
	{
		return false;                            // the console key and the like go on to the engine
	}
	if (bDown)
	{
		const bool bMayRepeat = Meaning != EHataKey::Confirm && Meaning != EHataKey::Cancel && Meaning != EHataKey::Log;
		if (!bRepeat || bMayRepeat)
		{
			Current->Press(Meaning, bRepeat);
		}
	}
	else
	{
		Current->Release(Meaning);
	}
	return true;
}

int32 FHataUi::ZoneAt(const FVector2f& Units) const
{
	for (int32 I = Zones.Num() - 1; I >= 0; --I)      // what was drawn last lies on top
	{
		if (Zones[I].Box.IsInside(Units))
		{
			return Zones[I].Id;
		}
	}
	return INDEX_NONE;
}

bool FHataUi::ZoneOnScreen(int32 Id, FVector2D& OutPlace) const
{
	const FHataZone* Zone = Root ? Zones.FindByPredicate([Id](const FHataZone& Z) { return Z.Id == Id; }) : nullptr;
	if (Zone)
	{
		const FGeometry& Place = Root->GetTickSpaceGeometry();
		OutPlace = FVector2D(Place.LocalToAbsolute(Zone->Box.GetCenter() * PaintScale / Place.Scale));
	}
	return Zone != nullptr;
}

void FHataUi::Beat(int32 Ticks, hata::FighterId From) { Hud->MissedTheBeat(Ticks, From); }
void FHataUi::Falls(const FString& Id) { Hud->SomebodyFell(Id); }
void FHataUi::GoesOn(hata::FighterId Who) { Hud->GoesOn(Who); }
const FString& FHataUi::RoomTitle() const { return Hud->Title(); }
bool FHataUi::HasFocus() const { return Root && Root->HasAnyUserFocus().IsSet(); }

void FHataUi::MouseMoved(const FVector2f& Pixels, const FVector2f& Delta)
{
	if (!Current || Delta.IsZero())
	{
		return;                                  // a still mouse must not fight with the keys over the selection
	}
	if (Current->Grabs())
	{
		if (bMouseDown) { Current->Moved(Delta / PaintScale); }
		return;
	}
	const FVector2f Units = Pixels / PaintScale;
	if (bMouseDown && PressedZone != INDEX_NONE)
	{
		if (const FHataZone* Zone = Zones.FindByPredicate([this](const FHataZone& Z) { return Z.Id == PressedZone; }))
		{
			Current->Drag(PressedZone, FMath::Clamp((Units.X - Zone->Box.Min.X) / FMath::Max(1.0f, Zone->Box.GetSize().X), 0.0f, 1.0f));
		}
		return;
	}
	const int32 Zone = ZoneAt(Units);
	if (Zone != HoverZone)
	{
		HoverZone = Zone;
		if (Zone != INDEX_NONE)
		{
			Current->Hover(Zone);
		}
	}
}

void FHataUi::MousePressed(const FVector2f& Pixels, bool bDown)
{
	bMouseDown = bDown;
	if (Current && Current->Grabs())
	{
		PressedZone = INDEX_NONE;
		Current->Grip(bDown);
		return;
	}
	if (!Current || !bDown)
	{
		PressedZone = INDEX_NONE;
		return;
	}
	const FVector2f Units = Pixels / PaintScale;
	PressedZone = ZoneAt(Units);
	const TSharedPtr<FHataScreen> Asked = Current;
	if (const FHataZone* Zone = Zones.FindByPredicate([this](const FHataZone& Z) { return Z.Id == PressedZone; }))
	{
		Asked->Drag(PressedZone, FMath::Clamp((Units.X - Zone->Box.Min.X) / FMath::Max(1.0f, Zone->Box.GetSize().X), 0.0f, 1.0f));
	}
	Asked->Click(PressedZone);
}

void FHataUi::LetGo()
{
	Watch->LetGo();
	bMouseDown = false;
	PressedZone = INDEX_NONE;
	if (const TSharedPtr<FHataScreen> Held = Current)
	{
		for (const EHataKey Key : {EHataKey::Up, EHataKey::Down, EHataKey::Left, EHataKey::Right, EHataKey::Confirm, EHataKey::Cancel, EHataKey::Log, EHataKey::PageUp, EHataKey::PageDown}) { Held->Release(Key); }
		if (Held->Grabs()) { Held->Grip(false); }
	}
}

void FHataUi::MouseWheel(float Delta)
{
	if (Current)
	{
		Current->Wheel(Delta);
	}
}
}
