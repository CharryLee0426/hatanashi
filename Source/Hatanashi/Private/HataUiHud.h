#pragma once
#include "CoreMinimal.h"
#include "Hata/Encounter.h"
#include "HataUi.h"

class AHataArena;
class AHataCharacter;
struct FHataHit;

namespace HataUi
{
class FHataPaint;
class FHataUi;

// Everything that is on screen during a fight. It reads the arena every frame and keeps only what it needs to animate.
class FHataHud
{
public:
	explicit FHataHud(FHataUi& InUi) : Ui(InUi) {}
	~FHataHud() { Listen(false); HearKeys(false); }
	void Attach(AHataArena* InArena);
	void Tick(float Seconds);
	void Paint(FHataPaint& Paint);
	void PaintPrompt(FHataPaint& Paint, const FString& Text, bool bHold);
	float PromptRise() const;                                    // how far the prompt has gone up for a line below it, at a text scale of 1
	bool AtTheBoat() const;                                      // he can go on board now, and the line below the prompt says what that costs
	// What the arena does not know; see UHataScreens.
	void SetGoal(const hata::EncounterDef* Goal, const hata::EncounterState& State);
	static bool Shows(hata::EncounterKind Kind) { return Kind != hata::EncounterKind::None; }
	// On very wide screens the corners move inwards, so that they stay in sight.
	static float Corner(const FHataPaint& Paint) { return FMath::Max(46.0f, Paint.W * 0.5f - Paint.H * 1.02f); }
	static float HealthWide(const hata::Fighter& Me) { return 400.0f * FMath::Clamp(Me.def.maxHealth / 100.0f, 0.8f, 1.4f); }      // the longest of his bars
	const FString& Title() const;                                // the name of the room; on the slope to the mound only what stood on the door
	void SetGuns(const std::vector<hata::GunRow>& Rows) { Guns = Rows; }
	float InkGone() const { return BossBehind; }                 // 1: the ground under the count has given way, because the gunner stands behind it
	const FBox2f& OrdersAt() const { return OrdersBox; }          // where the orders stand in this picture; not valid: nowhere
	int32 BarsAside() const { return BarsHidden; }               // bars over heads that have just made way for the name of the room
	float RoomNameRead() const { return RoomRead; }              // seconds for which it could be read in this room
	struct FMarkShown { FVector2f At; float Head; bool bPast; };      // Head: where he himself is, from left to right
	const TMap<hata::FighterId, FMarkShown>& MarksOf() const { return MarkOf; }
	// The mark of a coming attack: its own shape, colour and word, and a ring that closes onto it when the blow falls.
	static void Warning(FHataPaint& Paint, hata::Telegraph Kind, HataUiParts::EShot Shot, float X, float Y, float Size, float Progress, float SecondsLeft, bool bWord);
	// He wanted to turn a blade away and raised his guard so many ticks beside the beat; below 0: too early.
	void MissedTheBeat(int32 Ticks, hata::FighterId From);
	void SomebodyFell(const FString& Id);                        // on his side: the id of WorldEventKind::AllyFell
	void GoesOn(hata::FighterId Who);                            // a cut has met him and he strikes all the same, because he hears the drum
	bool HearsDrum(const hata::Fighter& F) const;
	float Lift(const FHataPaint& Paint, const FBox2f& Box) const;      // how much higher something has to stand that must not lie over anybody who fights
	float Free(float X, float Top, float Bottom) const;          // how far down a line at X may go before it comes to a warning or to a bar over a head

private:
	// A bar that shows for a moment how much was lost.
	struct FBar
	{
		float Shown = -1.0f, Trail = 0.0f, Wait = 0.0f, Struck = 0.0f;
		void Follow(float Value, float Seconds);
	};
	struct FFoe { FBar Health; float Posture = 0.0f, Strength = 0.0f; bool bSeen = false; };
	struct FGunRow { int32 Lit = 3; float Since = 9.0f; };           // the marks of a row of guns: how many are lit, and for how long that has been so

	void DrawBar(FHataPaint& Paint, float X, float Y, float Width, float Height, const FBar& Bar, const FLinearColor& Colour, float Thickness = 2.0f) const;
	void DrawPosture(FHataPaint& Paint, float CentreX, float Y, float HalfWidth, float Height, float Part, bool bBroken) const;
	void PaintPlayer(FHataPaint& Paint, const hata::Fighter& Me, float Left, float Right, float Bottom);
	void PaintBoons(FHataPaint& Paint, float Left, float Top);
	void PaintPurse(FHataPaint& Paint, float Right, float Top);
	float PaintKit(FHataPaint& Paint, const hata::Fighter& Me, float Right, float Bottom);      // returns where the list begins
	void PaintFoes(FHataPaint& Paint);
	void PaintBoss(FHataPaint& Paint, const hata::Fighter& Boss);
	void PaintGuns(FHataPaint& Paint, float Left, float Wide, float MiddleY, float Ground);
	int32 RowOf(const hata::Prop& Rack) const;                   // which row of guns has its matches there, from 0; INDEX_NONE: none
	void PaintGoal(FHataPaint& Paint);
	void PaintThings(FHataPaint& Paint, const hata::Fighter& Me);
	// A fork holds him, or a rope is round his feet: which key, and how long it goes on without one.
	static bool Hindered(const hata::Fighter& Me) { return hata::InFight(Me) && (Me.phase == hata::Phase::Held || Me.slowTicks > 0); }
	void PaintHindrance(FHataPaint& Paint, const hata::Fighter& Me);
	void PaintNotches(FHataPaint& Paint, float CentreX, float Y, int32 Left, int32 Whole, float Wide) const;
	int32 LitOf(const hata::GunRow& Row, hata::Tick Now) const;
	void PaintWarnings(FHataPaint& Paint, const hata::Fighter& Me);
	void PaintRoomName(FHataPaint& Paint);
	// How much of the name of the room and of the line below it is there now, and the place that the two take.
	float RoomNameShown() const;

	// ---- The bell and the mound, and the word after a parry that came too early or too late: HataUiGoals.cpp ----
	void Listen(bool bOn);
	void HeardGoal(const hata::EncounterEvent& Event);
	void HeardHit(const FHataHit& Hit);
	void TickGoals(float Seconds);
	const std::vector<hata::PointDef>& Points() const;
	const hata::PointDef* PointOf(hata::FighterId Id, const char* Kind) const;      // the one that is his, if it is of this kind
	const hata::PointDef* FirstPoint(const char* Kind) const;
	int32 StakeNumber(const hata::PointDef& Stake) const;        // counted from 0 by order, as the men are
	bool OnTheSlope() const;                                     // of the mound: he still counts his steps, and nobody is there yet
	FVector Over(const hata::PointDef& Point, double Centimetres) const;      // above the floor on which he stands
	bool HidesSomebody(const FHataPaint& Paint, const FVector2f& At) const;
	// A small picture on a dark disc. It is placed first and drawn after, because some have more to them than the disc.
	struct FToken
	{
		FVector2f At = FVector2f::ZeroVector;
		FBox2f Takes = FBox2f(ForceInit);                        // all of it, in the picture
		float Radians = 0.0f, Away = 0.0f;                       // of a place out of view: the way to it, and how many metres
		bool bThere = false, bShown = false;                     // bThere: over the place itself. Not shown: out of view and without a wedge, or warnings take up all the room
	};
	// bPoints: a place out of view gets a wedge that shows the way to it. Hangs: what there is around the middle besides the disc.
	// bThereAnyway: its place is above the picture, but what it belongs to is in it, and Down brings it back.
	FToken PlaceToken(FHataPaint& Paint, const FVector& Where, float Size, bool bPoints, TConstArrayView<FBox2f> Avoid = {}, const FBox2f& Hangs = FBox2f(ForceInit), float Down = 0.0f, bool bThereAnyway = false) const;
	void DrawToken(FHataPaint& Paint, const FToken& Token, FName Picture, float Size, const FLinearColor& Colour, float Strength, bool bRing) const;
	TArray<FBox2f, TInlineAllocator<24>> Warned(const FHataPaint& Paint) const;      // where nothing of ours may lie: the warnings, their rings and words
	FBox2f HisBody(const FHataPaint& Paint) const;               // where he stands in the picture; not valid when he is out of it
	void PaintRunner(FHataPaint& Paint) const;
	void PaintStakes(FHataPaint& Paint) const;
	void PaintSteps(FHataPaint& Paint, const hata::Fighter& Me) const;
	void PaintMissedBeat(FHataPaint& Paint, const hata::Fighter& Me) const;
	void PaintBellRoad(FHataPaint& Paint, float Left, float Wide, float MiddleY) const;
	void PaintThoseWhoSit(FHataPaint& Paint, float Left, float Wide, float MiddleY) const;
	FBox2f RoomNameBox(FHataPaint& Paint) const;

	// ---- The banners, the drum and the ferry of chapter 4: HataUiBanner.cpp ----
	enum class EPole : uint8 { None, Carried, Stands, Given, Down };              // None: he has no banner yet
	enum class EWin : uint8 { Away, Struck, Wins, ByBanner };                     // of a banner that is not his. Struck: he stands there, and a blow has stopped the count
	void TickBanner(float Seconds);
	bool PlantHelps(const hata::Fighter& Me) const;              // a banner that he plants where he stands does something
	void HeardCut(const FHataHit& Hit);
	EWin Winning(const hata::Vec2& At, float Radius, hata::Tick Quiet) const;
	bool HasBoon(const TCHAR* Id) const;
	float BesideName(FHataPaint& Paint, const FVector2f& At) const;      // how much of a mark there is while the name of the room is written
	bool PoleInView(const FHataPaint& Paint, const hata::Vec2& Foot, FVector& Top, FVector2f& At) const;
	void PaintBanner(FHataPaint& Paint, const hata::Fighter& Me, float Left, float Bottom);
	void PaintPoints(FHataPaint& Paint, float Left, float Y, const hata::Prop& Pole) const;
	void PaintPoles(FHataPaint& Paint, const hata::Fighter& Me);
	void PaintOwner(FHataPaint& Paint, hata::FieldOwner Owner, float X, float Y, float Size) const;
	void PaintFieldRow(FHataPaint& Paint, float Left, float Wide, float MiddleY);
	const TCHAR* BannerGoal(FString& Words, FLinearColor& Colour, bool& bAlarm) const;      // returns what the block above is called
	void PaintBannerGoal(FHataPaint& Paint, float Left, float Wide, float MiddleY) const;
	bool BoatHeld() const;
	void PaintFerry(FHataPaint& Paint, float Left, float Wide, float MiddleY) const;
	void PaintBoat(FHataPaint& Paint) const;
	FString WhatLeavingCosts() const;
	void TickPrice(float Seconds);
	void PaintFallen(FHataPaint& Paint, float Left, float Right, float Top);
	void PaintDrum(FHataPaint& Paint, float X, float Y, float Size) const;
	void PaintStubborn(FHataPaint& Paint) const;

	// ---- The orders of chapter 5, and the questions of its last lord: HataUiOrders.cpp ----
	enum class EAsked : uint8 { Open, Now, Right, Wrong };
	struct FQuestion { hata::Telegraph Kind = hata::Telegraph::None; EAsked Is = EAsked::Open; };
	struct FSentMan { FString Id, Name; bool bFell = false; };
	void HearKeys(bool bOn);                                     // the keys of whoever is played, for an order that he cannot give
	void Refused(hata::OrderKind Kind, hata::OrderBar Bar);
	void TickOrders(float Seconds);
	void PaintOrders(FHataPaint& Paint, const hata::Fighter& Me, float Right, float Bottom);
	void TickQuestions();
	void PaintQuestions(FHataPaint& Paint, float Left, float Wide, float MiddleY) const;
	static float WordSize(const FHataPaint& Paint) { return Paint.Legible(21.0f * Paint.TextScale); }      // of the word below a mark
	bool Project(const FHataPaint& Paint, const FVector& Where, FVector2f& Out) const;
	// Where on the rim of the screen a place out of view is marked, and the angle pointing at it.
	void Rim(const FHataPaint& Paint, const FVector& Where, FVector2f& Out, float& Radians) const;
	FVector Above(const hata::Fighter& Fighter, double Centimetres) const;
	bool IsBoss(const hata::Fighter& Fighter) const;             // one of his bodies; several share one bar
	const hata::Fighter* BossShown() const;                      // the one whose bar is drawn: the first that still stands, or any once he has fallen
	void TickRoomName(float Seconds);
	void LeaveRoomName();                                        // writes down for how long it could be read
	void Remember();                                             // the signs that are on screen, for the page in the pause menu
	hata::FighterId LockedOn() const;

	FHataUi& Ui;
	TWeakObjectPtr<AHataArena> Arena;
	FBar Health, Stamina;
	TMap<hata::FighterId, FFoe> Foes;
	float PostureStrength = 0.0f;
	int32 Purse = -1, PurseChange = 0;
	float PurseShown = 0.0f, PurseTime = 9.0f;
	FString RoomShown;
	float RoomTime = 99.0f, RoomHush = 0.0f;                     // of the name of the room: since it could come, below PlateComes while it still waits; and how much of it has made way
	float RoomStay = 3.6f;                                       // when it has gone again
	float RoomRead = 0.0f;                                       // for how many seconds it could be read in this room
	bool bRoomEarly = false;                                     // that is the next room, and he is still in the arena of the last one
	bool bRoomLate = false;                                      // it had to make way, or somebody has talked to him before the fight: it comes when nobody is left to fight
	float NearestFoe = 1000.0f;                                  // metres
	bool bGoal = false;
	hata::EncounterDef Goal;
	hata::EncounterState GoalState;
	float GoalStrength = 0.0f, GoalLost = 0.0f;                  // GoalLost: for how long he has been away from his post
	int32 Ended = 0;                                             // the goal is over and is still shown for a moment. 1: it went well, 2: it did not
	float EndedFor = 0.0f;
	TArray<int32> Seated;                                        // numbers of the stakes at which somebody sits
	int32 Step = 0;                                              // the last one that he has counted on the slope
	float StepAge = 99.0f, SlopeStrength = 0.0f;
	bool bSetOut = false, bStrayed = false;                      // he counts from the stone; he has left the way
	float LostFor = 0.0f, Astray = 0.0f;                         // away from the stone without counting; strength of the line that says so
	mutable TMap<int32, float> StakeShown, StakeDown;            // of each stake: how strong its picture is just now, and how far down its post it has slid
	TMap<hata::FighterId, FMarkShown> MarkOf;                    // whose they are, for -HataUiTour
	TArray<FBox2f> MarkBoxes;                                    // where the warnings stand in this picture, with the words below them
	TArray<FBox2f> BarBoxes;                                     // and the bars over heads
	TArray<FBox2f> ListBoxes;                                    // and the lists of his boons and of his keys, as they were in the last one: no warning goes there
	TArray<FBox2f> PoleBoxes;                                    // and the discs that belong to the poles
	TWeakObjectPtr<AHataArena> OpenedAt;                         // the arena whose ground has given way under him: from then on he knows where he is. Whoever comes again walks down again
	int32 Missed = 0;                                            // ticks beside the beat, see MissedTheBeat
	float MissedAge = 99.0f;
	hata::FighterId MissedFrom = hata::kNoFighter, StruckBy = hata::kNoFighter;
	hata::Tick StruckAt = -1000;                                 // the last blow that he could have parried and has not
	bool RowUnder() const { return !Guns.empty() || bFieldRow || Questions.bShown; }      // under the bar of the boss: the count of his guns, whose the banner is, or what he asks
	float TopOfMarks() const { return RowUnder() ? 256.0f : 190.0f; }      // below the bar, and below that row
	struct
	{
		EPole Is = EPole::None;
		bool bInside = false, bHelps = false;                    // he stands in its circle; and there are enough enemies for it to give him something
		int32 Wait = 0, Whole = 0;                               // ticks until he may plant it again, and how many they were
		int32 Points = 0;                                        // what the pole still withstands
		float Chipped = 9.0f;                                    // since it has lost one of them
		float Useful = 0.0f;                                     // above 0: one that he plants here does something, or did a moment ago
		int32 Foes = 0;                                          // who are still there to be fought
	} Banner;
	bool bFieldRow = false;                                      // the boss fights over a banner, and it can still change hands
	int32 CarriedWhole = 0;                                      // the ticks in which the whole circle goes with him, by 背旗
	struct FFellow { FString Name; float Shown = 0.0f; };
	TArray<FFellow> Fell;                                        // the first of them are on screen
	int32 FellAt = 0;                                            // which of the places beside the fight they have
	float FellStrength = 0.0f;
	hata::FighterId Stubborn = hata::kNoFighter;                 // see GoesOn
	float StubbornAge = 99.0f;
	float PriceFor = 0.0f, PriceStrength = 0.0f, Unasked = 99.0f, Struggle = 99.0f;      // of the line below the prompt at the boat: for how long he has had it before him, and how much of it is there; since when he has not been at the boat, and since when no blow has been coming
	struct
	{
		int32 Left = INDEX_NONE;
		float Changed = 9.0f;                                    // since that number has changed; more: he has got some
		bool bMore = false;
		hata::OrderKind Kind = hata::OrderKind::None;            // of the one that has called these men
		hata::Tick Since = -1;
		TArray<FSentMan> Men;
		float MenFor = 0.0f;                                     // for so long their names still stand there
		hata::OrderKind Barred = hata::OrderKind::None;          // the key that he has pressed in vain, and why
		hata::OrderBar Why = hata::OrderBar::None;
		float BarredAge = 9.0f;
	} Orders;
	TWeakObjectPtr<AHataCharacter> KeysOf;
	FBox2f OrdersBox = FBox2f(ForceInit);
	struct
	{
		FQuestion Four[4];
		int32 Asked = 0;
		FString Does;                                            // the state in which he was last
		bool bShown = false, bRow = false, bAll = false;         // he has come so far; he is at it just now; all four have been answered
	} Questions;
	std::vector<hata::GunRow> Guns;
	FGunRow GunMarks[3];
	int32 SlowWhole = 0;                                         // the length of the rope that is round his feet, in ticks
	int32 BarsHidden = 0;
	uint32 SignsKnown = 0;                                       // those of this fight that the profile has already heard of
	int32 BossPhase = 0;
	float BossPhaseTime = 9.0f, BossStrength = 0.0f, BossBehind = 0.0f;
	float NameStrength = 1.0f;                                   // of the name over the bar: it can leave before the boss does, see hata::BossName
	hata::FighterId BossLast = hata::kNoFighter;                 // the body whose health the bar has shown last
	bool bBossBehind = false;                                    // his head or his chest is behind the block with his name
	bool bBossBroken = false;                                    // the word for it stands below the count
	float InkUnder() const { return 1.0f - 0.67f * BossBehind; }     // how much of the ground is there
};
}
