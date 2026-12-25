#pragma once
// What a room asks for besides a fight: stand guard, warn a village, hold a bell, lead the dead to their stakes, keep a banner up, win one, hold a
// ferry. Owner: package W2. ARCHITECTURE.md 12.3 says who calls what for the two of chapter 3, 13.3 for the three of chapter 4.
// Nothing here can stop a run: whoever does it badly goes on as well, only without the reward or the word at the end.
//
// The engine makes one director for a room whose RoomDef has an encounter, tells it the points of the map, calls Step once after
// every CombatWorld::Step, and acts on the events it returns. DESIGN.md 5.7 has the rules of each kind.
//
// Right after Start, look at State().running. While it is true, and ReplacesPlan(kind) as well, nobody stands in the room at the beginning: the
// enemies of the plan come with the Wave and Comes events, and the room is quiet once Done has been reported. A bell is guarded beside an
// ordinary fight: the plan stands there at once, and the room is quiet once Done has been reported and nobody is left. It is false from the start when the map lacks the points that
// this kind needs: then the room is an ordinary fight and its enemies stand there at once.
#include "Hata/Ai.h"

namespace hata {

enum class EncounterKind : std::uint8_t { None, StandGuard, Warn, Bell, Seize, Rearguard, Settle, HoldBanner };
// The member "encounter" of a room. What each kind reads; all of it must be there but what is in brackets, and nothing else but wellFlag:
//   stand_guard  stay within `radius` of the point "stand" for `ticks`; whoever leaves it, or does not come for 20 seconds, is fetched by
//                the room's group. Until then gunners fire down the "lane" points by the rhythm `round`. That is smoke and sound: it
//                hurts nobody. The rounds begin when he steps into the circle. Well: he stood there to the end, and nobody came
//   warn         keep the key pressed for half a second at `need` of `of` "door" points. The torches arrive after `ticks`: the room's group,
//                never more than 4 at once, who light a "stack" every `every`. It is over when they have all fallen and `need` doors are
//                open. Well: `of` doors, before the last of them fell; the map may have more
//   bell         one man more, [`runner`], runs to the point "bell", strikes nobody and is there after `ticks`; if he gets there, or that time is over
//                while he still stands, enemies worth `budget` come. Well: he fell before that, or never came into the room
//   seize        beside an ordinary fight. `ticks` in total within `radius` of the point "banner" without being struck, or with his own banner beside
//                it: CombatWorld::Wins. The enemy nearest to it sits down then. Well: he had it before the last of them fell
//   rearguard    somebody has to stay behind. The first two of the group come at once, and he is asked who stays: Order. Then the `men` step out, one at
//                each "post", and one of `need` people boards at the point "boat" every `every` ticks while no enemy is within `radius` of it; two
//                more enemies come every `waveEvery`, first the rest of the group and then such as `budget` pays for, never more than 4 at once. It is
//                over when everybody has boarded, and nobody else comes. Well: that; and not when he goes on board before: Leave
//   hold_banner  beside an ordinary fight, whose men are `pace` as quick as others. His own banner has stood for `ticks` in total while he was in its
//                circle; if it falls he may plant another one and goes on. Well: it had before the last of them fell
//   settle       DESIGN.md, section 6. The n-th of the group belongs to the "stake" of order n. [`atOnce`] of them are there at a time, [`pace`] as
//                quick as others; whoever falls lies for [`ticks`] and stands up again. Who is staggered, broken or struck down within [`radius`] of
//                his stake sits down there and stays. Over when [`need`] sit. From [`calm`] on only one may strike at a time. Before all this he walks
//                [`steps`] steps from the point "pace" along its facing, and comes to himself at the point "stand". Defaults are below
struct EncounterDef {
    EncounterKind kind = EncounterKind::None;
    Tick ticks = 0, every = 0, waveEvery = 0;
    float radius = 0.0f;
    int need = 0, of = 0, budget = 0;
    std::string runner;                   // bell: the enemy who runs; empty = the cheapest one there is
    std::vector<std::string> men;         // rearguard: the ids of those who stay behind with him, one to four; without them it is an ordinary fight, and a room may not leave them out
    int atOnce = 0, steps = 0, calm = 0;  // settle; LoadEncounter gives them, and need, ticks, radius and pace, their numbers where the data has none
    float pace = 0.0f;
    VolleyRound round;
    std::string wellFlag;                 // the flag for doing it as well as possible; RunDirector::EncounterDone sets it, to which the engine passes Done. It stays, but for
                                          // that of a bell: RunDirector::Enter takes it back, so it says whether the bell was silent the last time he was there
};

// Whether the enemies of the plan wait for the encounter to send them. Of a bell and of a banner they do not: they stand there from the beginning.
HATACORE_API bool ReplacesPlan(EncounterKind kind);

struct EncounterEvent {
    enum class Kind : std::uint8_t {
        Wave,                             // enemies come in: `enemies`. Add them to the world within ten seconds, or they are not waited for
        Knocked, Bell, Seized, Boarded, Settled,      // point: which one. Knocked: a door has opened, and two people leave the house
        Left,                             // he has walked out of the circle he should stand in
        Lit,                              // point: the stack that burns from now on
        Ignite, Volley,                   // point: the first end of a lane that is being lit, or fired down; one event for each lane of the round
        Count,                            // count: which of the three is called
        Comes,                            // point, enemies: one man who belongs to that point comes in. Pass his FighterDef through Shape, add him to the world, and tell Joined his id
        Paced,                            // count: how many steps he has made from the stone; 0 = he begins anew, because he has strayed or gone back to the stone. Nothing counts until he stands there
        Opened,                           // the ground gives way under him. point: where he comes to himself
        Done,                             // it is over; well: as well as possible
        // Those of chapter 4 stand behind it: the numbers of the older ones are in the hashes of compare_replays.py.
        Asks,                             // point: the boat. Somebody has to stay behind, and he is to say who: until he does, or ten seconds have gone by, nobody boards
        Ordered                           // he has said it. A Comes event for each of the men follows, with side = Team::Player
    };
    Kind kind = Kind::Done;
    int point = -1;                       // index into the points given to Start
    int count = -1;                       // see Count and Paced. Boarded: the how manieth it is, from 1; `point` is the place in the queue that is empty now, -1 = the map has none
    bool well = false;
    std::vector<std::string> enemies = {};
    FighterId who = kNoFighter;           // Settled: who sits down, and the engine calls CombatWorld::SitDown. Bell: who has reached it and strikes it; nobody if time alone has rung it. Seized: who stood nearest and
                                          // sits down, the engine calls CombatWorld::SitDown; nobody if none stands
    Team side = Team::Enemy;              // Comes: on whose side he is put into the world
};

// For the screen: how far it has come. progress: 0..1 of what is being done now, the guard, the door he is knocking at, the banner or the next one on
// board; reached: doors, people; left: ticks until the guard is over, or until the torches are there; of a banner how long it still has to stand.
// asks: nobody has said yet who stays behind. mayLeave: he may go on board himself now, which is when the key says so.
struct EncounterState { bool running = false; float progress = 0.0f; int reached = 0; Tick left = 0; bool asks = false, mayLeave = false; };

class HATACORE_API EncounterDirector {
public:
    // Costs: RunContent::threatCosts, for waves that are drawn from a budget out of `group`, the enemies of this room.
    void Start(const EncounterDef& def, const std::vector<PointDef>& points, const std::vector<std::string>& group, const std::vector<std::pair<std::string, int>>& costs, std::uint64_t seed);
    // The player keeps the interact key pressed at this point, or lets go of it. The engine decides whether he is near enough. Whatever he
    // does besides standing or walking there, a blow that makes him stagger, a dodge, a guard, starts the half second again.
    void Press(int point, bool down);
    bool Open(int point) const;           // a door at which there is still something to knock for
    // Rearguard: he says who stays, near the point "boat" with the interact key. A second and a half after that the same key there means that he boards
    // himself: Leave. The room is over with it, whoever is still on the bank. Each means nothing at any other time: State().asks and mayLeave.
    void Order();
    void Leave();
    // stillToCome: enemies of the plan who are not in the world yet. A banner is not lost before the last of them has fallen.
    std::vector<EncounterEvent> Step(const CombatWorld& world, FighterId player, int stillToCome = 0);
    const EncounterState& State() const { return state_; }

    // For whoever has come with a Comes event.
    void Shape(FighterDef& def) const;    // what the room makes of him, before he is added. A settle: slower in all he does, and lying longer before he stands up.
                                          // While a banner is to be held: slower as well, and that is for everybody of the plan, not only for whoever has a point
    void Joined(CombatWorld& world, FighterId id, int point);            // he is in the world now, and that point is his. A settle makes him undying
    int PointOf(FighterId id) const;      // the point that is his, an index into the points given to Start; -1 = he has none. For the small picture over him and over his stake
    // Whether the encounter moves him now and no brain is to be asked: the man who runs to the bell. The engine submits Lead instead, and
    // still sees to it that he goes round what stands in his way to his point.
    bool Leads(FighterId id) const;
    Command Lead(const CombatWorld& world, FighterId id) const;
    // One blow at a time from now on: the engine takes 1 from the `extra` of AttackersAllowed.
    bool Calms() const;
    // Whom the bell calls if it rings: known from Start on, so that their bodies can be made before the fight. Empty for any other kind.
    const std::vector<std::string>& Called() const { return called_; }
private:
    void StepGuard(const Fighter& player, std::vector<EncounterEvent>& events);
    void StepWarn(const Fighter& player, std::vector<EncounterEvent>& events);
    void DrawBell();
    void StepBell(const CombatWorld& world, std::vector<EncounterEvent>& events);
    void StepSettle(const CombatWorld& world, const Fighter& player, std::vector<EncounterEvent>& events);
    void StepBanner(const CombatWorld& world, const Fighter& player, bool over, std::vector<EncounterEvent>& events);
    void StepSeize(const CombatWorld& world, const Fighter& player, bool over, std::vector<EncounterEvent>& events);
    void StepRearguard(const CombatWorld& world, std::vector<EncounterEvent>& events);
    void DrawWave();
    int CostOf(const std::string& id) const;
    bool OnTheSlope(const Fighter& player, std::vector<EncounterEvent>& events);                      // still counting his steps, or on his way down
    void Send(int point, const std::string& enemy, std::vector<EncounterEvent>& events);
    void SendWave(int most, std::vector<EncounterEvent>& events);
    void CountFoes(const CombatWorld& world);
    void Finish(bool well, std::vector<EncounterEvent>& events);
    std::vector<int> PointsOf(std::string_view id) const;                // indices into points_, by order
    EncounterDef def_;
    std::vector<PointDef> points_;
    std::vector<std::string> group_;
    std::vector<std::pair<std::string, int>> costs_;
    Rng rng_;
    EncounterState state_;
    int pressed_ = -1, knocking_ = -1;
    Tick clock_ = 0, held_ = 0, sinceWave_ = 0;
    bool begun_ = false, gone_ = false;   // he has been in the circle; he has left it
    std::vector<int> lanes_;              // the lanes of this round
    std::vector<int> open_;               // doors that have been opened
    std::size_t sent_ = 0;                // of group_
    int foes_ = 0;                        // enemies who are sent and have not fallen, whether they are in the world yet or not
    std::vector<FighterId> arrived_;
    std::vector<std::pair<FighterId, int>> theirs_;                      // who has come with a Comes event, and his point
    // Everybody whom a Comes event has called, in that order: the runner, or the men of the mound.
    struct Sent { int point; Tick at; FighterId who = kNoFighter; bool sits = false, lost = false; };      // at: when he was called, and once he is there, when he came in
    std::vector<Sent> men_;
    std::vector<std::string> called_;
    float way_ = 0.0f;                    // bell: how far the runner had to go when he came in
    int steps_ = 0;                       // settle: made so far
    bool counting_ = false, opened_ = false, below_ = false;             // he has set out from the stone; the ground has given way; he has come to himself in the mound
    std::size_t drawnFrom_ = 0;           // rearguard: so many of group_ were given to Start; whoever stands behind them has been drawn from these
    bool said_ = false, leaves_ = false;  // rearguard: Order and Leave
    Tick stood_ = 0;                      // hold_banner, seize: ticks that count; rearguard: since the last one has boarded
    Tick since_ = 0;                      // rearguard: since the order
};

HATACORE_API Result LoadEncounter(const JsonValue& json, EncounterDef& out);

}  // namespace hata
