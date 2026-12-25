#pragma once
#include "CoreMinimal.h"
#include "Hata/Combat.h"

// Something that has happened to the things in the room or to the dangerous ground.
struct FHataFxNews
{
	enum class EKind : uint8
	{
		LaneLit, LaneFinal, LaneFires,           // it shows; now it is final and drawn thick; the row fires
		CircleLit, CircleStrikes,                // the same of a circle. bBlast: it belongs to a pot or a keg
		Thrown, Landed, Kicked, KegLit,
		Hit, Broken, Fell,                       // Fell: whoever carried it can no longer do so
		Planted, Pulled, GivenUp, Back,          // the banner of a bearer. Back: its time as a decoy is over. That it has been cut down is Broken; that of the field: FHataFxField
	};
	EKind Kind = EKind::Hit;
	int32 Id = 0;                                // of the hazard or the prop
	hata::Vec2 At;
	hata::Tick Late = 0;                         // so many ticks ago
	hata::HazardDef Ground;
	hata::PropDef Prop;
	bool bBlast = false;
};

// Finds the news by comparing the lists of a CombatWorld with those of the last look. The world tells of its events for one step only,
// and a slow frame holds several steps; the lists lose nothing, whatever the frame rate. Without an engine object, so that it can be tested.
class FHataFxWatch
{
public:
	struct FGroundSeen { hata::Hazard Last; hata::Tick At = 0; bool bFinal = false, bStruck = false, bBlast = false; };
	struct FThingSeen { hata::Prop Last; hata::Tick At = 0; hata::Vec2 From; bool bKicked = false; };

	// `bInFight`: whether this fighter can still carry something. Extra: ground that only the picture knows, with ids below 0.
	TArray<FHataFxNews> Look(hata::Tick Now, const std::vector<hata::Prop>& Props, const std::vector<hata::Hazard>& Hazards,
		const std::vector<hata::WorldEvent>& Events, TFunctionRef<bool(hata::FighterId)> bInFight);
	void Forget();
	const FThingSeen* Thing(int32 Id) const { return Things.Find(Id); }
	const FGroundSeen* Ground(int32 Id) const { return Grounds.Find(Id); }

private:
	TMap<int32, FGroundSeen> Grounds;
	TMap<int32, FThingSeen> Things;
	hata::Tick Heard = -1;                       // the tick of the latest world event that was read
};

// The banner of a field: what has become of it since the last look, if anything. One thing at a time: whoever puts it into the ground has it as well, and
// one that has been cut down is nobody's, and neither of that has to be told a second time.
class FHataFxField
{
public:
	enum class ENews : uint8 { None, Lifted, Planted, Fallen, Taken };      // Taken: somebody has won it by standing there
	ENews Look(const hata::FieldState* Field);   // null: this room has none
	void Forget() { bKnown = false; }

private:
	bool bKnown = false, bCarried = false;
	int32 Prop = 0;
	hata::FieldOwner Owner = hata::FieldOwner::Nobody;
};

// When the three counts of a row are called. Ticks are those of the world, so a slow frame cannot shift them against the fight.
class FHataFxCalls
{
public:
	struct FCall { int32 Row = 0, Count = 0; hata::Tick Due = 0; hata::Vec2 At; };     // Row: 1 to 3, 0 = there is only one. Count: 0 to 2
	void Fired(int32 Row, hata::Tick Tick, hata::Vec2 At, hata::Tick First, hata::Tick Every);
	void Silence(int32 Row);                     // its matches are out
	void Forget() { Waiting.Reset(); }
	TArray<FCall> Due(hata::Tick Now);
	static int32 RowOf(const std::string& Cause);            // from the digit at its end

private:
	TArray<FCall> Waiting;
};

// Keeps a piece of music on the beat of a fight. All in ticks of the fight; the music itself runs on the clock of the sound card.
struct FHataFxBeat
{
	hata::Tick Round = 330, Row = 110;           // of one row, and between two rows that take turns
	hata::Tick Began = -1, Every = 0;            // when the latest row lit its matches; how long after the one before

	void Ignite(hata::Tick Now) { Every = Began >= 0 ? Now - Began : 0; Began = Now; }
	// So many ticks the music is ahead of the fight; negative: behind. Played: ticks since the start of the piece, which begins with a round.
	hata::Tick Ahead(hata::Tick Now, double Played) const;
	hata::Tick Place(hata::Tick Now) const { return Began < 0 ? 0 : (Now - Began) % Round; }      // where in its round the piece should be
};

// Which piece goes with a phase of a boss whose blades fall by a score, and where in it the fight is. The piece is `Length` ticks long, holds whole
// strings of the score and begins with the first blade.
struct FHataFxScore
{
	FString Piece;
	hata::Tick From = -1, Length = 0;            // From: the tick of the first blade of the phase; -1 = none has been announced yet
	bool Sounds(hata::Tick Now) const { return !Piece.IsEmpty() && From >= 0 && Length > 0 && Now >= From; }
	hata::Tick Place(hata::Tick Now) const { return Sounds(Now) ? (Now - From) % Length : 0; }
	hata::Tick Ahead(hata::Tick Now, double Played) const;       // as in FHataFxBeat, but no repetition is as good as another: the hands take turns over more than one string
};

// The guard of the player as it was when it went up. The rules take back what a boon has added to the window as soon as the parry is done, and a
// stillness ends with the guard that comes out of it; but by both of them a parry is seen and heard, and that is after the parry.
struct FHataFxGuard
{
	hata::Tick Since = -1, Window = 0;           // when it went up, and how long it could parry then
	bool bStill = false, bCalm = false;          // BoonEffects::Still() in the last frame; and whether this guard came out of such a stillness

	void See(const hata::Fighter& F);            // on every change of his phase, and before a parry is shown: that may come before the news of the guard
	bool Wide(hata::Tick Own) const { return Window > Own; }     // a boon holds it open for longer than he can himself
	float Gone(hata::Tick At) const;             // the share of the window that was over when the blade came
};

namespace HataFx
{
	// A pole that has been struck or driven in trembles: degrees by which it leans `Seconds` after a blow of that many degrees.
	float Quiver(float Seconds, float Degrees);
	// And one that is cut down: degrees from upright, when it reaches the ground after `Lands` seconds. It hangs for a moment and then comes fast.
	float Topples(float Seconds, float Lands);
	// Whether this man has the beat of somebody else's drum in his ears, as AttackTokens::Hears has it: on the same side, able to fight, and so near to where it fell.
	bool HearsDrum(const hata::Fighter& F, const hata::Fighter& Drummer, hata::Vec2 Fell, float Metres);
	// For how long after a beat of this drummer it stays in their ears, if no other one follows: until the next is due, and the three strokes that come after
	// `After` beats are due later than a beat. Beats: how many have fallen since the last three strokes, with this one; 0 when these have just fallen. As ThinkDrummer in EnemyCh4.cpp has it.
	hata::Tick DrumLasts(const hata::FighterDef& Drummer, int32 Beats, hata::Tick Every, int32 After);
	inline bool SaysNext(const FString& State) { return State == TEXT("twin_lead") || State == TEXT("duelist_lead"); }      // the next blade that falls is his

	// How far a sign has come, from 0 to 1 when the blade falls. Shown: ticks since the sign appeared; Whole: how long it is if nobody has begun the
	// blow yet; Left: ticks until the blow of the wind-up under way, or -1.
	float Sign(hata::Tick Shown, hata::Tick Whole, hata::Tick Left);
	// A rope between two points: `Slack` centimetres deep in its middle, and never below the floor.
	FVector Rope(const FVector& Hand, const FVector& Knot, float Share, float Slack, float Floor);
	// The strips of a lane in which a Cover shelters whoever stands there: metres along, metres to the right, half its width, 1. The same
	// answer as hata::Endangers for the middle of a body, in the form that the shader of the ground draws. At most four, the nearest first.
	TArray<FVector4f> Shelters(const hata::HazardDef& Lane, const std::vector<hata::Prop>& Props);
	// How far a shot from here flies until a Cover stops it, at most `Reach`.
	float Free(hata::Vec2 From, hata::Vec2 Way, float Reach, const std::vector<hata::Prop>& Props);
	// Height above the straight line between hand and ground, for a share of the way from 0 to 1.
	float Arc(float Share, float Metres);
	// How wide a thing `Away` has to be, in the same unit, to take this share of the height of a picture of 16 to 9.
	float Wide(float Away, float FovDegrees, float Share);
	// The ground under a shape, from points on it: height at the origin, slope along X, slope along Y, and how far above that plane colour is still
	// laid. That is a hand's breadth or two, for the stones and the straw that lie about, and as much more as the ground itself bulges, so that
	// no bank cuts a piece out of a warning. "Bed" in GROUND_COLOUR of import_fx.py.
	FVector4f Bed(const FVector& Middle, TConstArrayView<FVector> Ground);
	// The lit end of the fuse of SM_FirePot_A, in its own space. The guns have a socket for theirs, "Pan".
	inline const FVector FuseEnd(2.9, -0.5, 12.3);
}
