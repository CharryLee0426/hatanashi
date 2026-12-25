#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "HataScreens.h"
#include "HataUiInput.h"
#include "HataUiPaint.h"
#include "Hata/Writing.h"

class APlayerController;
class UHataSession;

namespace HataUi
{
class FHataHud;
class FHataLessons;
class FHataUi;
class SHataRoot;

// One blocking screen. It draws itself every frame and reacts to keys and to the mouse zones it has drawn.
class FHataScreen
{
public:
	virtual ~FHataScreen() = default;
	virtual void Paint(FHataPaint& Paint) = 0;
	virtual void Press(EHataKey Key, bool bRepeat) = 0;
	virtual void Release(EHataKey) {}
	virtual void Tick(float) {}
	virtual void Hover(int32) {}                                 // the mouse moved onto a zone
	virtual void Click(int32) {}                                 // INDEX_NONE: beside every zone
	virtual void Drag(int32, float) {}                           // pressed zone, 0..1 along its width
	virtual void Wheel(float) {}
	virtual bool Grabs() const { return false; }                 // the mouse is a hand here: no pointer, no zones, only Grip and Move
	virtual void Grip(bool) {}                                   // its left button went down or up
	virtual void Moved(const FVector2f&) {}                      // so far, in units, while the button is held
	virtual int32 FirstChoice() const { return 0; }              // what an unattended run answers
	virtual int32 Neutral() const { return FirstChoice(); }      // what Done gets when another screen takes its place
	virtual bool HidesWorld() const { return false; }
	virtual bool Writing() const { return false; }               // somebody is speaking: his line is still being written
	virtual bool PushWanted(FVector2D&) const { return false; }  // of the page he writes on: the way his hand has to go now
	virtual float Progress() const { return 0.0f; }              // of the same page: strokes that stand there, and so much of the next

	float Age = 0.0f;                                            // seconds on screen
	FHataUi* Ui = nullptr;

protected:
	// Keys meant for the fight must not answer a screen that has only just opened.
	bool Settled(float Seconds = 0.30f) const { return Age >= Seconds; }
};

// A boon as the HUD and the pause screen list it.
struct FHataBoonLine { FString Id, Name, School, Body; int32 Rarity = 0; };

// What the interface takes from the profile. Gathered a few times a second.
struct FHataFacts
{
	hata::Rank Rank = hata::Rank::Peasant;
	FString RankName, RoomId, RoomName, ChapterName, Goal;
	FString RoomSign;                                            // what stands on the door of a room that gives itself away only inside: its name comes later
	hata::RoomKind RoomKind = hata::RoomKind::Combat;
	bool bRoomAsks = false;                                      // it has something of its own to ask for, so nothing is said of where the chapter leads
	int32 Coins = 0, Depth = 0, DepthMax = 0;
	bool bRunActive = false;
	TArray<FHataBoonLine> Boons;
};

// Owns what is on screen: the HUD, the blocking screen, the prompt and the fade. One per game instance.
class FHataUi : public TSharedFromThis<FHataUi>
{
public:
	explicit FHataUi(UHataScreens& InOwner);
	~FHataUi();

	void Show(TSharedRef<FHataScreen> Screen, TFunction<void(int32)> Done);
	void Answer(int32 Choice);                                   // closes the current screen
	void ShowHud(AHataArena* Arena);
	void ShowPrompt(const FString& Text, bool bHold);
	void ShowGoal(const hata::EncounterDef* Goal, const hata::EncounterState& State);
	void ShowGuns(const std::vector<hata::GunRow>& Rows);
	void ShowSaid(const FString& Speaker, const FString& Text, float Seconds, const AActor* Over);
	void Fade(bool bToBlack, float Seconds, TFunction<void()> Done);
	void Cue(FName Name);                                        // a sound: "confirm", "deny" or "reward"

	bool Writing() const { return Current.IsValid() && Current->Writing(); }
	bool Speaks() const { return SaidAge < SaidFor; }            // a line is said while the game goes on
	bool Blocking() const { return Current.IsValid() || Answers.ContainsByPredicate([](const FAnswer& A) { return A.bOfScreen; }); }
	FHataScreen* Screen() const { return Current.Get(); }
	EHataDevice Device() const { return Watch->Device(); }
	FHataUiWatch& Watcher() { return *Watch; }
	FKey KeyFor(EHataUiAct Act) const;
	APlayerController* Player() const;
	UWorld* World() const;
	const AHataArena* Arena() const { return Shown.Get(); }     // the one behind the HUD
	const UHataSession* Session() const { return TourSession.IsValid() ? TourSession.Get() : GameSession(); }
	const FHataFacts& Facts() const { return Known; }
	const FHataArt& Art() const { return *Pictures; }
	FHataLessons& Lessons() const { return *Teacher; }
	const FHataHud& Fight() const { return *Hud; }
	const FString& RoomTitle() const;                            // of the room he is in, as far as he can know it
	void Beat(int32 Ticks, hata::FighterId From);                // for the picture tour, see FHataHud::MissedTheBeat
	void Falls(const FString& Id);                               // and these: see FHataHud::SomebodyFell and GoesOn
	void GoesOn(hata::FighterId Who);
	// How far down a mark over the fight may reach, in units: to the top of the highest line in the lower half of the picture. It moves
	// there within a moment, so that a mark does not jump when a line comes up.
	float Lowest() const { return Free; }
	const FBox2f& SaidOverHim() const { return SaidBox; }        // the room that words over a man take up; none when there are none
	bool Prompting() const { return !Prompt.IsEmpty(); }          // there is something here that he can use

	TArray<FHataLine> History;                                   // every line that was shown in this session

	// For the picture tour. While it runs, only calls made by the tour itself are shown.
	bool bTouring = false, bTourCall = false;
	TWeakObjectPtr<const UHataSession> TourSession;
	hata::FighterId TourLock = hata::kNoFighter;
	std::vector<hata::PointDef> TourPoints;                      // in place of AHataArena::GoalPoints and PointOf, for a room that is only staged
	TMap<hata::FighterId, int32> TourPointOf;
	TSharedPtr<FSlateBrush> Backdrop;                            // a picture in place of the world
	void Refresh() { GatherFacts(); }
	bool ZoneOnScreen(int32 Id, FVector2D& OutPlace) const;      // the middle of a mouse target, where the mouse would have to be
	bool HasFocus() const;
	float Darkness() const { return Black; }
	double PaintSeconds = 0.0;                                   // spent in Paint, summed up
	int32 PaintCount = 0;
	struct { TArray<FBox2f> Kept, Marks, Discs; FBox2f Him = FBox2f(ForceInit); TArray<FHataWords> Words; float Scale = 1.0f; FBox2f Thread = FBox2f(FVector2f(-9000.0f), FVector2f(-9000.0f)); } Seen;      // the last frame of the fight; Words only while touring. Thread: from words to the man below them

	// For the widget.
	int32 Paint(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer);
	bool Key(const FKey& Which, bool bDown, bool bRepeat);
	void MouseMoved(const FVector2f& Pixels, const FVector2f& Delta);
	bool Grabs() const { return Current.IsValid() && Current->Grabs(); }
	void MousePressed(const FVector2f& Pixels, bool bDown);
	void MouseWheel(float Delta);
	// Somebody else has the keys now, and nobody will say when they are let go: whatever is held counts as released.
	void LetGo();

private:
	struct FAnswer { TFunction<void(int32)> Done; int32 Choice = 0; uint64 Frame = 0; bool bOfScreen = false; };

	bool Tick(float Seconds);
	void Attach();
	void TakeInput(bool bForScreen);
	void GatherFacts();
	const UHataSession* GameSession() const;
	void Deliver();
	void Replace();
	int32 ZoneAt(const FVector2f& Units) const;

	UHataScreens& Owner;
	FTSTicker::FDelegateHandle Ticker;
	FDelegateHandle Front;                                       // the window comes to the front, or goes behind another
	TSharedPtr<FHataUiWatch> Watch;
	TUniquePtr<FHataArt> Pictures;
	TSharedPtr<SHataRoot> Root;
	TWeakObjectPtr<class UGameViewportClient> Viewport;
	TUniquePtr<FHataHud> Hud;
	TUniquePtr<FHataLessons> Teacher;

	TSharedPtr<FHataScreen> Current, Leaving;
	TFunction<void(int32)> CurrentDone;
	float LeavingFor = 0.0f;
	TArray<FAnswer> Answers;                                     // Done calls that wait for the next frame

	FString Prompt, PromptShown;
	bool bPromptHold = false;
	float PromptStrength = 0.0f, HudStrength = 0.0f;
	float Free = 2000.0f, FreeWanted = 2000.0f;                  // see Lowest

	// See HataUiSaid.cpp.
	void TickSaid(float Seconds);
	void PaintSaid(FHataPaint& Paint);
	FString Saying, SaidBy;
	TWeakObjectPtr<const AActor> SaidOver;                       // whose words they are, if they stand above him
	float SaidFor = 0.0f, SaidAge = 0.0f, SaidStrength = 0.0f;
	FBox2f SaidBox = FBox2f(FVector2f(-9000.0f), FVector2f(-9000.0f)), SaidThread = SaidBox;      // of the words above him in the last picture, and of the line from them to him
	float SaidLow = 1.0f;                                        // 0: above him, 1: low in the picture, for he cannot be seen
	float SaidRise = 0.0f;                                       // low in the picture it goes up with the prompt, at a text scale of 1
	float SaidLift = 0.0f, SaidLiftWanted = 0.0f;                // higher above him, because somebody stands in the way; below 0: not known yet
	bool SaidAbove(float Wide, float High, FVector2f& Out) const;      // where the point stands from which they rise

	float Black = 0.0f, BlackFrom = 0.0f, BlackTo = 0.0f, FadeTime = 0.0f, FadeLength = 0.0f;
	TFunction<void()> FadeDone;

	TWeakObjectPtr<APlayerController> InputPlayer;
	bool bInputForScreen = false;
	float FocusWait = 0.0f;

	FHataFacts Known;
	float FactsWait = 0.0f;
	TWeakObjectPtr<AHataArena> Shown;
	TWeakObjectPtr<UWorld> Heard;                                // the map in which the volume was last set

	TArray<FHataZone> Zones;
	TMap<FHataTextKey, TArray<FString>> Wraps;
	int32 PressedZone = INDEX_NONE, HoverZone = INDEX_NONE;
	bool bMouseDown = false;
	float PaintScale = 1.0f;
	FVector2f Canvas{1920.0f, 1080.0f};                          // width and height of the picture in units
};

// Shared by several screens.
namespace HataUiParts
{
	struct FHint { EHataUiAct Act; FString Text; };
	// "[key] text" pairs in a row; returns the width. Align counts from X.
	float Hints(FHataPaint& Paint, const FHataUi& Ui, TConstArrayView<FHint> List, float X, float MiddleY, float Size, EHataAlign Align, bool bDark, float Strength = 1.0f);
	// One line on a dark stroke in the middle of the screen, with a key between its two parts. Act: Count = no key. Returns its width.
	float KeyLine(FHataPaint& Paint, const FHataUi& Ui, const FString& Before, EHataUiAct Act, const FString& After, float MiddleY, float Size, const FLinearColor& Colour, float Least = 0.0f);      // Least: it begins no farther to the left
	void Dim(FHataPaint& Paint, float Strength);                 // ink over the world behind a screen
	void Panel(FHataPaint& Paint, float X, float Y, float Width, float Height);      // lacquer with a thin edge
	FName SchoolPicture(const FString& School);
	FLinearColor RarityColour(int32 Rarity, bool bOnPaper);
	const TCHAR* RarityName(int32 Rarity);
	FName RoomPicture(hata::RoomKind Kind);
	const TCHAR* RoomWord(hata::RoomKind Kind);
	// What flies. A ball is no arrow, for no blade turns it away (MoveDef::blockOnly), and neither is a rope that slows him down: each has a
	// picture and a word of its own.
	enum class EShot : uint8 { Arrow, Ball, Rope };
	EShot ShotOf(const hata::MoveDef& Move);
	FName WarnPicture(hata::Telegraph Kind, EShot Shot = EShot::Arrow);
	const TCHAR* WarnWord(hata::Telegraph Kind, EShot Shot = EShot::Arrow);
	FName ThingPicture(int32 Order);                             // of the men of the mound and their stakes, by PointDef::order: a bowl, a sickle, a sandal, a comb, a coin, a flute
	FLinearColor WarnColour(hata::Telegraph Kind);
	FString Duration(int32 Ticks);
	// The place nearest to At, within Room, where a thing that takes up Itself around its middle lies on none of the boxes. Upwards counts for less than
	// sideways: there it still hangs over what it belongs to. Not set when there is no such place.
	TOptional<FVector2f> FreePlace(const FVector2f& At, const FBox2f& Itself, TConstArrayView<FBox2f> Boxes, const FBox2f& Room);
	const TCHAR* Numeral(int32 Number, bool bInOrder = false);   // up to ten, for counting things: 一, 两, 三. bInOrder: 一, 二, 三, as in 第二轮
	FString CountWord(int32 Number);                             // 一 to 九百九十九, as one counts steps and as a register writes it down
	// The largest size up to Size at which the text stays within the height.
	float FitSize(FHataPaint& Paint, const FString& Words, float Size, EHataFont Face, float MaxWidth, float MaxHeight, float LineHeight);
	// A row of a menu: the chosen one lies on a brush stroke.
	void MenuRow(FHataPaint& Paint, int32 Zone, const FString& Words, float X, float MiddleY, float Wide, float Size, bool bChosen, bool bOnPaper, float Strength = 1.0f);
}

// "Are you sure?" on top of another screen. It opens on the harmless answer.
struct FHataAsk
{
	FString Title, Text, Yes, No;
	bool bOpen = false, bYes = false;
	float Age = 0.0f;
	void Open(const FString& InTitle, const FString& InText, const FString& InYes, const FString& InNo);
	void Paint(FHataPaint& Paint, const FHataUi& Ui);
	// 0: still open, 1: yes, -1: no
	int32 Press(EHataKey Key);
	int32 Click(int32 Zone);
	void Hover(int32 Zone);
	static constexpr int32 FirstZone = 9000;
};

// The options, used by the title and by the pause screen.
class FHataOptions
{
public:
	enum ERow { Volume, Music, LookSpeed, Invert, TextSize, Hints, Lessons, ParryWords, Help, Shake, Rumble, Flashes, Blood, Quality, Resolution, Window, FrameLimit, VSync, Reset, Back, RowCount };
	void Open();
	void Close();                                                // applies what still waits
	void Tick(float Seconds);
	void Paint(FHataPaint& Paint, const FHataUi& Ui);
	bool Press(EHataKey Key, FHataUi& Ui);                       // false: the player is done here
	bool Click(int32 Zone, FHataUi& Ui);
	void Hover(int32 Zone);
	void Drag(int32 Zone, float Part);
	bool bOpen = false;

private:
	static constexpr int32 FirstZone = 8000;
	void Change(int32 Row, int32 Step);
	FString Value(int32 Row, float& OutPart) const;              // OutPart 0..1 for a slider, below 0 for a choice
	bool Usable(int32 Row) const;
	void ListSizes();                                            // the resolutions that belong to the way the window is shown
	static float* Strength(int32 Row);                           // of an effect; null for a row that is something else
	void Graphics() { ApplyIn = 0.7f; }

	TArray<FIntPoint> Sizes;
	int32 Focus = 0;
	float ApplyIn = -1.0f, Age = 0.0f;
	bool bSaved = true;
};

// Whose work is in the game, and under which licences. Opened from the title. See HataUiCredits.cpp.
class FHataCredits
{
public:
	void Open();
	void Tick(float Seconds);
	void Paint(FHataPaint& Paint, const FHataUi& Ui);
	void Press(EHataKey Key, FHataUi& Ui);
	void Click(int32 Zone, FHataUi& Ui);
	void Wheel(float Delta) { Scroll = FMath::Clamp(Scroll - Delta * 90.0f, 0.0f, Longest); }
	bool bOpen = false;

private:
	struct FPiece { enum class EKind : uint8 { Head, Name, Text, Law } Kind = EKind::Text; FString Words; };
	void Gather();
	static constexpr int32 LeaveZone = 9100;
	TArray<FPiece> Pieces;
	float Scroll = 0.0f, Shown = 0.0f, Longest = 0.0f, Age = 0.0f;
};

// The screens behind the Show calls.
TSharedRef<FHataScreen> MakeTitleScreen(bool bHasSave, const FString& Problem, const FString& Record = FString());
TSharedRef<FHataScreen> MakeEndCreditsScreen();
TSharedRef<FHataScreen> MakeDialogueScreen(const TArray<FHataLine>& Lines, TFunction<void(int32)> Began);
TSharedRef<FHataScreen> MakeCardScreen(const TArray<FHataCard>& Cards, int32 Coins, bool bMayLeave);
TSharedRef<FHataScreen> MakeStartScreen(const TArray<FHataCard>& Cards, bool bMayLeave);
TSharedRef<FHataScreen> MakeDoorScreen(const TArray<FHataDoor>& Doors);
TSharedRef<FHataScreen> MakeChapterScreen(const TArray<FHataDoor>& Chapters);
TSharedRef<FHataScreen> MakeDeathScreen(const hata::RunSummary& Summary, const FString& KillerName);
TSharedRef<FHataScreen> MakePromotionScreen(const FString& OldRank, const FString& NewRank, const FString& NewDecision);
TSharedRef<FHataScreen> MakePauseScreen();
TSharedRef<FHataScreen> MakeWritingScreen(const hata::StrokeBook& Book, const hata::WritingDef& What);      // HataUiWriting.cpp. Answers 1 when he has left the rest to itself

// -HataUiTour: shows every screen with real data and saves a picture of each. See HataUiTour.cpp.
namespace HataUiTour
{
	bool Wanted();
	void Start(UHataScreens& Screens, TSharedRef<FHataUi> Ui);
	void Stop();
}
}
