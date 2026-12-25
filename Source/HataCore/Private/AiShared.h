#pragma once
// Shared by the brains of ordinary enemies and bosses. Include it first: CombatShared.h switches off everything that could
// make a fight differ between compilers, and its users must not call Dot, Length or Normalized from Types.h.
#include "CombatShared.h"
#include "Hata/Ai.h"

namespace hata::ai_detail {

using namespace combat_detail;

constexpr float kReachMargin = 0.25f;           // start a swing slightly inside its range, not at its very tip
constexpr Tick kHoldSlack = 6;                  // tokens are renewed every tick, so this only bridges a skipped call

inline bool Alive(const Fighter& f) { return InFight(f) && f.health > 0.0f; }
// Whether the player has to answer it. A hook that only holds him, a rope, a shove and a circle do harm as well, whatever their damage.
inline bool Harmful(const MoveDef& move) { return move.damage > 0.0f || move.postureDamage > 0.0f || move.hold > 0 || move.slow > 0 || move.push > 0.0f || move.blast.radius > 0.0f; }
inline const MoveDef* CurrentMove(const Fighter& f) { return MoveAt(f.def, f.moveIndex); }
inline Tick Total(const MoveDef& move) { return move.startup + move.active + move.recovery; }
// The core advances the clock before it turns anybody, so this asks about the tick that the next command will meet.
inline bool StillTracking(const Fighter& f) { return f.phase == Phase::Startup && f.phaseTick + 1 < f.action.tracking; }

const Fighter* LivingFoe(const CombatWorld& world, const Fighter& me, FighterId target);
Tick ToTicks(float ticks);                                          // safe for any value, also for infinity and NaN
Tick FlightTicks(const MoveDef& move, float distance);              // how long a shot needs for this distance
Tick RunTicks(const MoveDef& move, float distance);                 // how long a lunge needs for this distance
Tick SwingTicksLeft(const Fighter& f);                              // to the end of the active ticks
float ReachOf(const MoveDef& move, float targetRadius);
Vec2 Lead(const Fighter& me, const Fighter& foe, Tick ticks);
Vec2 Separation(const CombatWorld& world, const Fighter& me);
Command Walk(Vec2 wish);
Command Face(Vec2 direction);
Command Stand(const Fighter& me);

// A spot `distance` metres from the foe, so many degrees off the line on which he looks at `front`, on the side that is nearer to `me`:
// where he stands already, when that is between the two angles. `front` is a place: that of the partner whom the foe is to have before him while
// this one comes from the side (grapplers, the twins), or one that lies ahead of the foe, for whoever wants his back (ambushers).
Vec2 SideSpot(const Fighter& me, const Fighter& foe, Vec2 front, float leastDegrees, float mostDegrees, float distance);

// Which of the men of the field who stand on the other side he would run into within `metres` straight ahead, the nearest one first: for a charge that a row
// of them stops. The player and whoever else fights for him is not among them. `aside`: how far to either side of his line their middles may lie.
std::vector<FighterId> MenAhead(const CombatWorld& world, const Fighter& me, float metres, float aside = 1.0f);

// Where somebody can hide now: every point "hide", and every point "hide_shelf" that has a shelf standing within a metre of it, which is a Cover
// with the tag "shelf". Once that is broken there is nothing to crouch behind. In the order of CombatWorld::Points(); whether anybody is there
// already is for the brain to see. Empty: he only jumps back and does not vanish.
std::vector<PointDef> HidingPlaces(const CombatWorld& world);

// `from` turned towards `to` by so many degrees at most, both unit vectors: for whoever aims at a pace of his own while he stands still.
Vec2 TurnTowards(Vec2 from, Vec2 to, float degrees);
// Ends the swing he is in, at once and without a recovery; he is Idle and may be sent anywhere on the same tick. Only for a brain's own body.
void EndSwing(CombatWorld& world, FighterId self);

// ---- Strings, and blows that must not fall together -----------------------------------------------------------------------------------

// The next move of the string he is in, on the one tick on which it has to be submitted to follow without a gap; otherwise nullptr. That
// tick lies in the recovery, when nothing else can be decided. Whoever has stood still in a move that is `unbroken` is told on every tick from
// then on, because his recovery may have jumped past that one.
const MoveDef* NextInString(const Fighter& me);
// Whether one wants a dodge and the other forbids it, and they fall less than AttackTokens::kApart ticks apart.
bool TooClose(const Blow& a, const Blow& b);
// The blows of the string that `first` opens and that want a dodge or forbid it, when the first one can fall on tick `lands`. `slow`: the
// Command::slow with which the moves after it are submitted.
std::vector<Blow> BlowsOf(const FighterDef& fighter, const MoveDef& first, Tick lands, float slow = 1.0f);
// Whether one of them would fall less than AttackTokens::kApart ticks from one of the opposite kind that the world shows already: from
// anybody on his side who is swinging or between two blows of a string, a boss as well, and from a circle that is about to go off, whoever lit
// it. What has only been submitted on this very tick is not to be seen; among ordinary enemies the tokens know of that too.
bool Clashes(const CombatWorld& world, const Fighter& me, const std::vector<Blow>& blows);
// For a boss, who has no tokens to ask: whether he should rather do something else than begin this move, or the string that it opens, now.
// `slow`: the Command::slow that he will give to every move of it.
bool Clashes(const CombatWorld& world, const Fighter& me, const MoveDef& first, float slow = 1.0f);

// ---- What the brain of an ordinary enemy is built from. ARCHITECTURE.md 11.3 shows how -------------------------------------------------------

// What there is to decide on this tick.
enum class Moment : std::uint8_t {
    Gone,                                       // dead, down or walked off
    Swinging,                                   // in the startup or the active ticks of a move, also while a hit has frozen him
    Alone,                                      // there is nobody to fight; `foe` is nullptr
    Struck,                                     // frozen, recovering, dodging, staggered, broken or held: he cannot begin anything
    Free
};
struct Mind {
    const EnemyDef& def;
    BrainMemory& memory;
    CombatWorld& world;
    AttackTokens& tokens;
    Rng& rng;
    const Fighter* me = nullptr;                // nullptr only when Gone
    const Fighter* foe = nullptr;
    Tick now = 0;
    Vec2 toward;                                // unit vector to the foe
    float distance = 0.0f;
    Moment moment = Moment::Gone;
};
// The first thing a brain does on every tick. It looks round, and it does what is the same for every enemy with the memory and the token:
//   Gone, Alone: gives the token back, forgets step and mechanicState.
//   Swinging: keeps the token for the whole string, or for as long as what he has loosed is in the air or on the ground.
//   Struck: gives the token back, except in the middle of a string and while something he has loosed is under way. A stagger and a break also clear
//   step and mechanicState and let him decide at once afterwards.
//   While a drum is in his ears he gets over a cut in half the time, and no hit cuts a blow short that he has begun. A parry, a brace and a broken posture stop him as ever.
//   Free: gives the token back when step is 0. On the first call it sets timer and nextThink, so that nobody attacks on arrival or in time with others.
Mind Attend(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng);

// True on the ticks where he may take a new decision and wants to attack: every thinkInterval ticks, once timer is over, with the chance `aggression`.
// A drum in his ears makes every tick of the time since his last attack count twice, and he thinks twice as often. Whoever has been called wants nothing
// before it is time to step up, and then he wants it on every tick; until the last of them has struck nobody else begins anything, except against one of the player's men who keeps him busy.
bool WantsTurn(Mind& m, float eagerness = 0.0f);
// Whether this move would not land on the tick for which a drum has called him: too soon, or too late by now, and then the next one goes first. Always false
// for whoever has not been called. TakeTurn asks it; whoever begins a blow without TakeTurn has to ask it himself, on every tick, and wait where he is.
bool OutOfTurn(const Mind& m, const MoveDef& move);
// The three strokes of a drummer, on the tick on which they are over: everybody on his side within so many metres, whom nobody keeps busy, lands one blow, the
// nearest to the foe first and whoever is at it already last: on tick `first`, `gap` ticks later, and so on. Give the first one a
// whole beat, 120 ticks, so that everybody has come to the end of what he is at. A blow that is thrown, shot or run lands when it gets there. Returns how many there are.
int CallInTurn(const Mind& m, float within, Tick first, Tick gap);
// How long the token must last for a swing that has so many ticks to its last blow.
Tick TokenTicks(const MoveDef& move, Tick swing, float distance);
// Asks for the token for this move and the string it opens, and books its blows. When it says no he does not attack now, and asks again on a later
// tick: too many are at it already, another grappler is, or a blow of the opposite kind would fall too near.
bool TakeTurn(Mind& m, const MoveDef& move);
// For whoever is a threat before he strikes, while he steps in or aims: takes a turn, or keeps the one he has, until the next tick. Ask on every
// tick, with a step that is not 0; false: somebody else has it, give up. It knows of the one grapple at a time and of the place that the ambusher
// has for himself (TurnKind), which TryAcquire alone does not.
bool HoldTurn(Mind& m);
// Sideways round the foe: away from the nearest ally, or in a direction that changes every three seconds.
Vec2 Around(const Mind& m);
// Holds a ring at preferredRange round the foe: comes closer when far, gives ground when near, otherwise drifts sideways.
Command Prowl(const Mind& m, float slack, float drift);

// ---- Lists of brains ------------------------------------------------------------------------------------------------------------

// The brain of an archetype that has a file of its own. LoadEnemy checks the data against it, ThinkEnemy calls it on every tick, also
// for a fighter who is dead or struck, and it must keep and return its attack token itself: Attend does.
using EnemyBrain = Command (*)(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng);
struct EnemyBrainDef {
    Archetype archetype = Archetype::Swarmer;
    EnemyBrain think = nullptr;                 // nullptr: not written yet, he stands still
    std::vector<std::string> moves;             // ids of the moves it uses; the data must have them all
    std::vector<std::string> tuning;            // names it reads with Tuned()
};
const EnemyBrainDef* BrainOf(Archetype archetype);      // nullptr for the four of chapter 1, and for those that nobody has begun

// ---- Bosses ---------------------------------------------------------------------------------------------------------------------

// Ends the charge or the thrust at once: a spear in a post must not go on hurting people. He begins the recovery of his move with the role "stuck" and shows
// `state` meanwhile; memory.timer is the tick on which he has it back. He does this to his own body only. False when he has no such move.
bool GetStuck(const BossDef& def, BrainMemory& memory, Fighter& me, Tick now, const char* state);
// Which of the members this is; -1 for a boss with one body, and for anybody else.
int MemberOf(const BossDef& def, const Fighter& me);
// What the moves of this body are for: those of the member, or of the boss.
const std::vector<BossRole>& RolesOf(const BossDef& def, const Fighter& me);
// One of several bodies leaves the fight for good and lies there, while the others go on with everything that is left in the bars. ThinkBoss does
// it for a member with leavesIn; otherwise the brain of that body calls it.
void LeaveFight(CombatWorld& world, FighterId self);
// A counter stance is heard from the tick on which it begins, whatever the brain shows, and every one anew: when it ends, its state goes. Returns
// what is to be submitted: his command, or nothing when he wants to brace and cannot begin on this very tick.
Command AnnounceCounter(const std::string& counterState, const Fighter* me, const Command& command, BrainMemory& memory);

std::vector<EnemyBrainDef> EnemyBrainsOfChapter2();     // EnemyCh2.cpp
std::vector<EnemyBrainDef> EnemyBrainsOfChapter3();     // EnemyCh3.cpp
std::vector<EnemyBrainDef> EnemyBrainsOfChapter4();     // EnemyCh4.cpp
std::vector<EnemyBrainDef> EnemyBrainsOfChapter5();     // EnemyCh5.cpp
std::vector<EnemyBrainDef> BrainsOfAllies();            // EnemyAllies.cpp
std::vector<MechanicDef> MechanicsOfGensai();           // BossGensai.cpp
std::vector<MechanicDef> MechanicsOfTwins();            // BossTwins.cpp
std::vector<MechanicDef> MechanicsOfHigaki();           // BossHigaki.cpp
std::vector<MechanicDef> MechanicsOfGenkei();           // BossGenkei.cpp

}  // namespace hata::ai_detail
