#pragma once
// Enemy and boss decisions. Owner: ai branch, from chapter 2 on package W1b.
// Each tick call every brain once, after SetTransform and before Step, and Submit the Command it returns.
// A brain changes its own BrainMemory, its attack token and the Rng. It reads the world and never moves, hurts or stops another
// fighter. What no Command can do it may do itself, and only this: end its own swing (a caught spear; EndSwing in AiShared.h), harm or break
// its own body with CombatWorld::Inflict and Break (a gun that goes off in his hands), set up a prop or a hazard, call somebody up
// again who lies Down, and carry, plant and give away the banner of the field (CombatWorld::GiveField and what stands beside it), if it is his. Whose
// charge the men of that banner stop may strike one of those who stopped him down with Inflict (MenAhead in AiShared.h). The bodies of one boss count
// as one fighter here: ThinkBoss itself keeps their bars equal.
#include "Hata/Combat.h"
#include <string_view>
#include <utility>

namespace hata {

// Each archetype must demand a different answer from the player; a stat change is not a new enemy.
// The last three help somebody else: the retainers of Genkei, and the men who follow an order of the player.
enum class Archetype : std::uint8_t { Swarmer, SpearWall, Charger, Archer, ShieldBearer, Duelist, Bomber, Drummer, Ambusher, Grappler, Musketeer, Monk, Attendant, AllyHold, AllyShield };

// Numbers that belong to one brain and to no fighter in general, by name, from the member "tuning" in the data. The loaders refuse
// a name that the brain does not list, so a typing mistake cannot stay behind unnoticed.
using Tuning = std::vector<std::pair<std::string, float>>;
inline float Tuned(const Tuning& tuning, std::string_view name, float otherwise) { for (const auto& [key, value] : tuning) if (key == name) return value; return otherwise; }

struct EnemyDef {
    FighterDef fighter;
    Archetype archetype = Archetype::Swarmer;
    float preferredRange = 2.0f, aggression = 0.5f;   // aggression scales attack-token requests, 0..1
    Tick thinkInterval = 12;
    std::string displayName, counterHint;             // Simplified Chinese
    int threatCost = 1;                               // spent from a room's budget
    std::string ground;                               // what a room must offer him, as in RoomDef::ground: "lane" for a charge, "cover" from a gun, "hide"; empty = nothing
    Tuning tuning;
    std::string counterState;                         // for whoever has a CounterDef: the mechanicState with which the stance begins, and so its sound. See ThinkEnemy
};

// What a boss uses a move for. Every move in a boss file names its role.
enum class BossRole : std::uint8_t {
    Strike,                               // picked from those that reach the player
    FollowUp,                             // only straight after the move that names it as `next`
    Charge,                               // a run in the open
    FeintedCharge,                        // the run that follows a feint
    Feint,                                // begins like a charge and stops short; harmless
    Stuck,                                // held by a caught spear; its recovery is how long the opening lasts
    Call,                                 // calls BossDef::summon, unless he is staggered first
    Special                               // only the brain of a phase uses it, by its id; any telegraph, harmful or not
};
struct SummonDef { std::string enemyId; int count = 0; std::string state = "call_ashigaru"; };       // state: see BossDef::summon

// tempo: the common brain divides the pauses between two moves by it. The moves themselves keep their length; Command::slow stretches one.
struct BossPhaseDef { float healthBelow = 1.0f; std::vector<std::string> moves; std::string mechanic; float tempo = 1.0f; };
// One of several bodies that share one bar of health and one of posture, both in BossDef::fighter. In the data he has whatever the boss
// has, the moves as well; he only names what is different, and moves of his own.
struct BossMember {
    FighterDef fighter;                   // complete: what he shares with the boss is copied into it
    std::string displayName;
    std::vector<BossRole> roles;          // one for each of fighter.moves
    Vec2 beside;                          // where he starts, in metres from the marker: x ahead, the way it faces, y to its left
    std::string counterState;             // as in EnemyDef
    int leavesIn = 0;                     // the phase, counted from 1, on whose first tick he leaves the fight for good; the others go on with what is left. 0 = he stays to the end
    std::string leaveState;               // his mechanicState from that tick on: how he goes
};

// One of those who sit round the banner of the field before the fight begins: an enemy, and the name that is read out when he falls on the player's side.
struct BossMan { std::string enemyId, name; };

struct BossDef {
    FighterDef fighter;
    std::string displayName, title, counterHint;      // counterHint: on the death screen, as with an enemy
    std::vector<BossPhaseDef> phases;
    std::vector<BossRole> roles;          // one for each of fighter.moves
    SummonDef summon;                     // whom the engine adds each time mechanicState changes to summon.state
    std::vector<BossMember> members;      // empty: `fighter` is the only body. Otherwise `fighter` holds the bars and what all have in common, and nobody adds it: see AddBoss
    Tuning tuning;
    std::string counterState;             // as in EnemyDef
    std::vector<BossMan> men;             // the engine puts one of them on every point "man", in this order, and calls SeatField
};

// A blow that is on its way: what kind it is, and the first and the last tick on which it can fall. Whoever submits an attack when Now() is n
// strikes on tick n + 1 + startup.
struct Blow { Telegraph telegraph = Telegraph::Normal; Tick from = 0, to = 0; };
// As what he asks for a turn. Grappler: only one of them may be at it. Ambusher: he takes none of the places of the others, for he comes while they
// are at it, and again there is only one. All together never exceed AttackTokens::kMostAttackers. The brains need not know: TakeTurn and HoldTurn do.
enum class TurnKind : std::uint8_t { Common, Grappler, Ambusher };

// Limits simultaneous attackers so that every threat can be read on screen, and keeps apart what cannot be answered together.
class HATACORE_API AttackTokens {
public:
    static constexpr int kMostAttackers = 4;
    static constexpr Tick kApart = 30;    // ticks between an unparryable and an undodgeable blow: one wants a dodge, the other forbids it
    explicit AttackTokens(int capacity = 2) : capacity_(capacity) {}
    bool TryAcquire(FighterId id, Tick now, Tick holdTicks);
    void Release(FighterId id);           // also gives up the blows he has booked and not yet struck
    void Expire(Tick now);
    int InUse() const { return static_cast<int>(held_.size()); }         // the ambusher as well, who does not count against the capacity
    bool Holds(FighterId id) const;
    void SetCapacity(int capacity) { capacity_ = capacity; }            // may change on every tick, see AttackersAllowed; nobody loses a token he holds
    // The brain of a drummer: a beat of his has fallen, here. Until that tick one more may attack, and for his mates within so many metres the time from one
    // attack to the next runs twice as fast; they get over a cut in half the time, and hits do not cut short what they have begun. The attacks themselves are
    // no faster, and a parry stops them as ever (Attend and WantsTurn in AiShared.h). Every drummer has one beat, the next one takes its place, and 0 silences him; Attend does that for whoever has fallen. Without `within` it is the place alone.
    void Drum(Tick until, FighterId who = kNoFighter, Vec2 at = {}, float within = 0.0f);
    bool Hears(FighterId id, Vec2 at, Tick now) const;                   // somebody else's drum
    // His three strokes: this man lands his next blow on that very tick and strikes none before it. 0 = he may do as he likes again. CallInTurn in AiShared.h
    // gives everybody his tick, and what a brain is built from keeps to it: WantsTurn and TakeTurn.
    void Call(FighterId id, Tick lands);
    Tick CalledFor(FighterId id, Tick now) const;                        // 0 = nobody has called him, or it is over
    bool InTurn(Tick now) const;                                         // somebody's tick is still to come: whoever is not called keeps out of it
    static constexpr Tick kStillOnTime = 3;                               // so much later still counts as on his tick
    void Overhear(const AttackTokens& others);                           // takes over the drums and the calls of the others, for whoever has places of his own

    // As above, for a move that lands `lands` ticks from now: refused when an unparryable and an undodgeable blow would fall less than
    // kApart ticks apart. A move that holds or slows makes him a grappler, and only one grappler may hold a token.
    bool TryAcquire(FighterId id, Tick now, Tick holdTicks, const MoveDef& move, Tick lands);
    // The same for a whole string, which takes one token and books every blow at once. Brains use TakeTurn and HoldTurn in AiShared.h, which know
    // who is a grappler and who an ambusher.
    bool TryAcquire(FighterId id, Tick now, Tick holdTicks, const std::vector<Blow>& blows, TurnKind kind);
    bool TryAcquire(FighterId id, Tick now, Tick holdTicks, const std::vector<Blow>& blows, bool grappler) { return TryAcquire(id, now, holdTicks, blows, grappler ? TurnKind::Grappler : TurnKind::Common); }
    // He is swinging and cannot be stopped any more: keeps the token if there is one for him, and corrects when his blows fall.
    void Keep(FighterId id, Tick now, Tick holdTicks, const std::vector<Blow>& blows, TurnKind kind = TurnKind::Common);
private:
    struct Held { FighterId id; Tick until; TurnKind kind = TurnKind::Common; };
    struct Booked { FighterId id; Blow blow; };
    struct Beat { FighterId who; Tick until; Vec2 at; float within; };
    struct Called { FighterId id; Tick lands; };
    bool HasRoom(Tick now, TurnKind kind) const;
    bool Hold(FighterId id, Tick now, Tick holdTicks, TurnKind kind);
    void Book(FighterId id, const std::vector<Blow>& blows);
    int capacity_;
    std::vector<Held> held_;
    std::vector<Booked> booked_;
    std::vector<Beat> beats_;
    std::vector<Called> called_;
};

// How many may attack at once: 2, or where a banner of the field stands 1 while it is the player's and 3 while it is theirs; one more while a banner of
// the player stands that he has not given up, and `extra` for a risk on the door, or below 0 when a scene takes one away; at least 1, never more than 4. The engine asks on every tick and tells AttackTokens. A drum is not in it: the world does
// not know who drums, so the drummer tells the tokens himself, and they too stop at 4.
HATACORE_API int AttackersAllowed(const CombatWorld& world, int extra);

// A beat that several brains keep together: the drum, the rows of gunners, the twins. Whole ticks, so it never drifts.
struct BeatClock {
    Tick from = 0, every = 0;             // every 0 = no beat
    int Count(Tick now) const { return every > 0 && now >= from ? (now - from) / every : -1; }              // which beat is under way
    Tick Next(Tick now) const { return every > 0 ? (now < from ? from : from + (Count(now) + 1) * every) : 0; }     // the tick of the next one after now
    // Whether a beat falls on this very tick. A move that is to land on the beat is submitted when On(now + 1 + startup). Ask it anew for
    // every blow: whoever was frozen by a hit is back on the beat with the next one, and nothing adds up.
    bool On(Tick tick) const { return every > 0 && tick >= from && (tick - from) % every == 0; }
};

// One round of a row of gunners: the lanes are lit, they fire, the smoke hangs, and they load to three counts. Gensai reads the four lengths
// from his tuning ("ignite_ticks" and so on), the room in which the player first learns to count from its encounter ("round").
struct VolleyRound {
    Tick ignite = 0, volley = 0, smoke = 0, count = 0;       // count: one of the three
    Tick Length() const { return ignite + volley + smoke + 3 * count; }
    // Both ask about a tick of the round, from 0 to Length() - 1.
    bool Fires(Tick tick) const { return tick == ignite; }
    int Counts(Tick tick) const { const Tick since = tick - ignite - volley - smoke; return count > 0 && since >= 0 && since % count == 0 && since < 3 * count ? since / count : -1; }     // 0, 1 or 2 on the tick on which that count is called, otherwise -1
};
// Which of the five lanes a row fires down, from 0: three or two of them. Beside each of these lanes one stays safe. BossGensai.cpp
// has it; the encounter "stand_guard" asks it as well, so that the player sees there what he will meet again.
HATACORE_API std::vector<int> VolleyLanes(int lanes, Rng& rng);
// How one row of the gunners of Gensai stands, for the three lights under his bar, for whoever counts by ear and for the test players.
struct GunRow {
    bool silent = false;                  // its rack is broken: nobody lights its lanes until another rack is broken and this one is mended
    Tick lights = 0, fires = 0;           // when it lights its next lanes and when it fires them. While lanes of it are lit: when those were lit, and when they fire
    int calls = 0;                        // so many of the three counts have been called since it last fired
};

struct BrainMemory {
    Tick nextThink = 0; int step = 0; Tick timer = 0; int bossPhase = 0;
    std::string mechanicState;            // what the engine should show; every file with a brain lists its values at the top, ARCHITECTURE.md 11.4 those of chapter 2, 12.1 those of chapter 3
    Vec2 lastPosition;                    // of a charging boss, one tick ago
    bool chargeLanded = false;            // the present charge has struck the player or his guard
    // For the brains of chapter 2 and later; each file says at its top what it keeps here.
    BeatClock beat;
    int count = 0;
    std::int32_t thing = 0;               // a prop or hazard it has set up
    FighterId other = kNoFighter;         // whom it covers, follows or takes turns with
    Tick rest = 0, heard = 0;             // only Attend and WantsTurn: which `timer` he is waiting for, and for how many ticks of that a drum has been in his ears
    Tick phaseSince = -1;                 // ThinkBoss: the tick on which the part of the fight that he is in has begun
    // Only ThinkBoss uses these two: the bars that the bodies of a boss share, as they were one tick ago.
    float sharedHealth = -1.0f, sharedPosture = 0.0f;
};

// Whom this fighter should go for: enemies go for the player, or for the ally who keeps them busy (Fighter::holding); whoever fights for the player goes for the nearest enemy in the fight
// that is not in `taken`. `keep`: whom he went for last. He stays with him until somebody else is nearer by more than a step, so that he does
// not turn to and fro between two men.
HATACORE_API FighterId ChooseTarget(const CombatWorld& world, FighterId self, FighterId player, const std::vector<FighterId>& taken, FighterId keep = kNoFighter);

// Both begin a counter stance with its sound: on the tick on which the brain raises it, mechanicState becomes counterState, and when the stance is
// over that state is cleared. A stance that cannot begin on this tick is not returned: it must not wait in the buffer and begin unheard.
// Two things are the same for every ordinary enemy, so that no brain need know them. One who stands near a banner that has been given up (Prop::given)
// goes for it, if he has anything to strike it with, and forgets what he was at. And whoever fights for the player asks nobody for a turn, nor does the
// enemy whom an ally keeps busy: their blows are not meant for the player, and the places in `tokens` are for those whose are.
HATACORE_API Command ThinkEnemy(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng);
// For every body of a boss, each with a memory of its own, in the order in which AddBoss returned them, also for one that has fallen.
// It moves on to the next phase by itself, before the brain of that phase is asked: bossPhase goes up and step back to 0. Nothing else in the
// memory changes with the phase, and nothing at all when he is staggered.
HATACORE_API Command ThinkBoss(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng);

// What is left of him for somebody who has already come through so many of his parts: each of those has only the share `worn_share` of its health (a number of his tuning; without it
// nothing changes). AddBoss, ThinkBoss and the bar on the screen all get this one. Which parts that are: BossFor in Run.h.
HATACORE_API BossDef Worn(const BossDef& def, int passed);
// Puts a boss into the world: his one body, or all his members, each `beside` the marker. The ids are in the order of BossDef::members.
HATACORE_API std::vector<FighterId> AddBoss(CombatWorld& world, const BossDef& def, Vec2 at, Vec2 facing);
// After AddBoss, for a boss who has `men`, each of whom the engine has added as an enemy on his point: the banner of the field stands on the point
// "banner" and is nobody's, `lord` is the one whom it protects while it is his, and the men have their names and sit. Without that point nothing happens.
HATACORE_API void SeatField(CombatWorld& world, const BossDef& def, FighterId lord, const std::vector<FighterId>& men);
// The first of his bodies that is still in the fight, and nullptr once he has fallen. Its health and posture are those of all of them:
// this is what a bar shows, and what tells a boss that has lost one body from one that has lost the fight.
HATACORE_API const Fighter* BossBody(const BossDef& def, const CombatWorld& world);
// What stands over his bar now: his displayName. Where that is the name of one of the members, it goes with him when he leaves the fight, and
// nothing stands there any more. Empty as well once the boss has fallen.
HATACORE_API std::string_view BossName(const BossDef& def, const CombatWorld& world);

// What a phase of a boss can name as its "mechanic". LoadBoss accepts registered names only and checks the data against this;
// ThinkBoss calls the brain of the phase the boss is in. The mechanics of the shipped bosses are there from the start.
using BossBrain = Command (*)(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng);
struct MechanicDef {
    std::string name;
    BossBrain think = nullptr;            // nullptr: the common brain in Boss.cpp, which strikes, charges, feints and calls
    std::vector<BossRole> phaseNeeds;     // roles that the moves of the phase must have
    std::vector<BossRole> bossNeeds;      // roles that some move of the boss must have
    std::vector<std::string> moves;       // ids of the Special moves it uses; the phase must list them
    std::vector<std::string> tuning;      // names it reads with Tuned()
};
HATACORE_API bool RegisterMechanic(MechanicDef mechanic);          // before the data is loaded; false when the name is taken
HATACORE_API const MechanicDef* FindMechanic(std::string_view name);

// The rows of gunners in the phase that he is in, the first one first; none when the guns are silent, and for any other boss. BossGensai.cpp has it.
HATACORE_API std::vector<GunRow> GunRows(const BossDef& def, const BrainMemory& memory, const CombatWorld& world);

HATACORE_API Result LoadEnemy(const JsonValue& json, EnemyDef& out);
// What an enemy has learned from a later chapter on, while he stays the same one: an entry of the list "later" in the file of that chapter, {"id", "fromChapterId", "moves", "tuning"}.
// `known` is the enemy with that id as he was before, `out` what he is from then on: his moves and those, his tuning and that. LaterFor in Run.h says when.
struct LaterEnemy { std::string fromChapterId; EnemyDef def; };
HATACORE_API Result LoadLaterEnemy(const JsonValue& json, const EnemyDef& known, LaterEnemy& out);
HATACORE_API Result LoadBoss(const JsonValue& json, BossDef& out);

}  // namespace hata
