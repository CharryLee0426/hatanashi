// Gensai, who counts. Owner: package W4a. DESIGN.md 4.1 has the beat, the lanes, the numbers and the map that this file counts on.
//
// The heart of him: his place is bait. The guns on the platform fire down whole lanes, and the lane he stands in is always one of them. While
// the matches burn he stays there and only shoves; in the last ticks, when the line is final, he jumps into the safe lane beside it. Whoever
// staggers him before that keeps him in it, and he takes his own volley. In the last phase the guns are silent and the answer turns round:
// while the match of his big gun burns white one has to go to him and strike. Before the white the barrel lies across his breast: a blow meets iron and only
// makes the gun go off soon, and when it goes off its flash burns whoever is near him. To leave costs, and so does to beat at him blindly.
//
// On foot he hides behind his ramrod: beating at it is in vain. He is open behind his string, behind a shove, when he lands from a jump, for a
// moment when he gives the platform its sign, and for a whole second when he has counted to three for a row whose rack is broken and nothing comes.
// The string he keeps for whoever has left him for the volley or has let his ramrod alone for a while; whoever was still beside him when the line
// became final gets no opening behind the shove either: he hops away.
//
// BrainMemory.mechanicState:
//   ""               nothing special
//   "gensai_ignite"  a row has lit its lanes; "gensai_volley" they fire, and the smoke hangs; "gensai_count" nobody burns, the gunners load to three counts
//   "gensai_runner"  his summon.state: on the change to it the engine adds the charging man of the second phase
//   "gensai_load"    he fills the big gun; "gensai_white" its match burns white, now strike him; "gensai_misfire" it went off into the air and he
//                    lies open; "gensai_fire" it went off at the player
// The first three tell of the gunners, so they go on while he himself is staggered or broken.
//
// What else he keeps in BrainMemory, beside bossPhase:
//   step          0 = this phase has not begun yet; otherwise, plus one, the ticks since somebody last struck at his ramrod, up to 1000
//   nextThink     the first tick on which he may begin a blow of his own, or throw the next pot over a stone
//   beat          the first row: when it lights its lanes, and how long a round is. The other rows follow row_gap behind each other
//   count         the bits of Noted below, and above them two numbers: kPots and kMeasure
//   thing         the rack that is broken: its number, from 1; 0 = all three stand
//   chargeLanded  he has been stopped while his lane was lit, and is late for the jump. In the last phase: he has been struck at before the white, and
//                 the gun goes off without one
//   timer, lastPosition   while the guns fire: since when, and round which place the player has stayed. In the last phase: when the big gun is due, and
//                 (x) the posture he has lost while the match burned white, (y) his posture one tick ago
//
// Without "lane" points in the room there are no volleys, and without "rack" points no row can be silenced: then he only fights.
#include "AiShared.h"

namespace hata {
namespace {

using namespace ai_detail;

constexpr int kGunRows = 3;
constexpr float kLaneHalf = 2.0f;               // metres, for a "lane" point without a radius of its own
constexpr float kLaneOvershoot = 1.0f;          // so far the ends of the middle lane lie outside the ring in which the fight is
constexpr float kBaitDepth = 1.1f;              // metres from the safe lane, at least, at which he waits
constexpr Tick kPushedEnough = 8;               // of the recovery of a shove, before he can jump; the data must have it as cancelFrom
constexpr Tick kStruckMeanwhile = 12;           // whoever strikes him in the middle of his string holds it up: so much may be lost before the next lanes are lit
constexpr float kFirstTime = 1.25f;             // DESIGN.md 4: how much slower a blow is when it is shown for the first time
constexpr std::string_view kGensaiGun = "move_gensai_cannon";
constexpr float kGensaiFront = 0.5f;            // he turns first and strikes after
constexpr float kGensaiAway = 4.2f;             // metres at which the player has got away from him
constexpr float kGensaiArm = 1.7f;              // metres to the player at which he stops walking
constexpr Tick kForgets = 3;                    // so many ticks of hiding are forgotten with every tick that the player is away
constexpr float kThrustFrom = 1.3f;             // the same, when he wants to shove him: that reaches less far than the ramrod
constexpr float kSpearReaches = 4.0f;           // metres at which the spear of an ashigaru can meet him, with the step that comes with a thrust

// Bits of BrainMemory::count.
enum Noted : int {
    kSawString = 1, kSawPush = 2, kSawPistol = 4, kSawCannon = 8,       // the blows he has shown
    kShotFired = 16,                            // the pistol has been fired since the last lanes were lit
    kRacksUp = 32,                              // the racks have been put down
    kLitRow = 64,                               // times 2 to the number of the row: its lanes of this round have been lit
    kCameAway = 512,                            // the player had left him when the last lanes became final, and has not had his string for it yet
    kWary = 1024,                               // the last lanes were the first of the phase, or his ramrod had just been struck: he does not take it down to give the sign
    kStays = 2048,                              // the player was still beside him when the last lanes became final: he gets no opening behind a shove
    kPots = 4096,                               // times the pots that whoever hides has had at this one place, up to three
    kMeasure = 16384                            // times the measures of powder in the big gun; in the second phase times the charges that have been due
};
constexpr int kMostPots = 3, kLongAgo = 1000;

std::string_view RowCause(int row) { return row == 0 ? "gensai_row_1" : row == 1 ? "gensai_row_2" : "gensai_row_3"; }

// ---- The map -----------------------------------------------------------------------------------------------------------------------

struct GunLane {
    Vec2 from, to, way;                         // from the guns to the far end, and the unit vector of that
    float half = kLaneHalf;
    float Aside(Vec2 at) const { return CrossOf(way, at - from); }              // metres off its middle line; the sign tells the side
    Vec2 Towards(const GunLane& other) const { return Vec2{-way.y, way.x} * (Aside((other.from + other.to) * 0.5f) > 0.0f ? 1.0f : -1.0f); }
    float Border(const GunLane& other, Vec2 at) const { return half - DotOf(at - from, Towards(other)); }       // metres from there to the edge towards `other`
};

std::vector<const PointDef*> PointsNamed(const CombatWorld& world, std::string_view id) {
    std::vector<const PointDef*> found;
    for (const PointDef& point : world.Points()) if (point.id == id) found.push_back(&point);
    std::stable_sort(found.begin(), found.end(), [](const PointDef* a, const PointDef* b) { return a->order < b->order; });
    return found;
}
std::vector<GunLane> GunLanes(const CombatWorld& world) {
    const std::vector<const PointDef*> ends = PointsNamed(world, "lane");
    std::vector<GunLane> lanes;
    for (std::size_t i = 0; i + 1 < ends.size(); i += 2) {
        GunLane lane{ends[i]->at, ends[i + 1]->at, UnitOr(ends[i + 1]->at - ends[i]->at, {-1.0f, 0.0f}), kLaneHalf};
        if (ends[i]->radius > 0.0f) lane.half = ends[i]->radius;
        lanes.push_back(lane);
    }
    if (lanes.size() != 5) lanes.clear();       // VolleyLanes knows five
    return lanes;
}
int LaneAt(const std::vector<GunLane>& lanes, Vec2 at) {
    int best = -1;
    float least = 0.0f;
    for (std::size_t i = 0; i < lanes.size(); ++i) {
        const float off = std::fabs(lanes[i].Aside(at)) - lanes[i].half;
        if (best < 0 || off < least) { best = static_cast<int>(i); least = off; }
    }
    return best;
}

const Prop* RackAt(const CombatWorld& world, Vec2 at) {
    for (const Prop& prop : world.Props()) if (prop.def.kind == PropKind::Rack && LengthOf(prop.position - at) < 0.5f) return &prop;
    return nullptr;
}
bool IsOwnLane(const Hazard& hazard, FighterId self) { return hazard.def.lane && hazard.def.owner == self; }
void PutOutMatches(CombatWorld& world, FighterId self, std::string_view cause = {}) {        // what has not been fired yet will not be. No cause: of every row
    std::vector<HazardId> gone;
    for (const Hazard& hazard : world.Hazards()) if (IsOwnLane(hazard, self) && hazard.age < hazard.def.warn && (cause.empty() || hazard.def.cause == cause)) gone.push_back(hazard.id);
    for (const HazardId id : gone) world.RemoveHazard(id);
}

// ---- The beat ----------------------------------------------------------------------------------------------------------------------

Tick TunedTicks(const BossDef& def, std::string_view name, float otherwise) { return ToTicks(Tuned(def.tuning, name, otherwise)); }
VolleyRound RoundOf(const BossDef& def) { return {TunedTicks(def, "ignite_ticks", 78), TunedTicks(def, "volley_ticks", 20), TunedTicks(def, "smoke_ticks", 22), TunedTicks(def, "count_ticks", 70)}; }

const std::string& MechanicNow(const BossDef& def, const BrainMemory& memory) {
    static const std::string none;
    return memory.bossPhase >= 0 && memory.bossPhase < static_cast<int>(def.phases.size()) ? def.phases[static_cast<std::size_t>(memory.bossPhase)].mechanic : none;
}
// The tick of its round in which a row is; below 0 before the first one.
Tick RoundTick(const BrainMemory& memory, Tick gap, int row, Tick now) {
    const Tick since = now - memory.beat.from - gap * row;
    return since < 0 || memory.beat.every <= 0 ? -1 : since % memory.beat.every;
}

// The table of VolleyLanes, and of it only what holds the lane `mine`; below 0 = all of it.
std::vector<int> LanesHolding(int lanes, int mine, Rng& rng) {
    static const std::vector<std::vector<int>> three{{0, 2, 4}, {0, 2, 3}, {1, 2, 4}}, two{{0, 2}, {0, 3}, {0, 4}, {1, 2}, {1, 3}, {1, 4}, {2, 3}, {2, 4}};
    std::vector<const std::vector<int>*> sets;
    for (const std::vector<int>& set : lanes >= 3 ? three : two) if (mine < 0 || std::find(set.begin(), set.end(), mine) != set.end()) sets.push_back(&set);
    return *sets[rng.Below(static_cast<std::uint32_t>(sets.size()))];
}

// ---- One look at the fight ---------------------------------------------------------------------------------------------------------

struct GensaiLook {
    const BossDef& def;
    BrainMemory& memory;
    CombatWorld& world;
    Rng& rng;
    const Fighter& me;
    const Fighter& foe;
    Tick now;
    Vec2 toward;
    float distance;
    int rows;                                   // that take turns in this phase: 1 or 3
    VolleyRound round;
    Tick gap, thick;
    std::vector<GunLane> lanes;
    std::vector<const PointDef*> racks;

    Tick LeftAlone() const { return memory.step - 1; }                                           // ticks since the last blow at his ramrod
    bool Seen(int bit) const { return (memory.count & bit) != 0; }
    float Pace(int bit) const { return Seen(bit) ? 1.0f : kFirstTime; }
    // While only one row fires, the first one whose rack stands does it.
    int Which(int row) const {
        if (rows > 1) return row;
        for (int i = 0; i < static_cast<int>(racks.size()) && i < kGunRows; ++i) if (RackAt(world, racks[static_cast<std::size_t>(i)]->at)) return i;
        return 0;
    }
    bool Silent(int row) const { return rows > 1 && row < static_cast<int>(racks.size()) && !RackAt(world, racks[static_cast<std::size_t>(row)]->at); }
    // Ticks until the next lanes should be lit: he counts on every row, on a silent one as well.
    Tick Quiet() const {
        Tick least = 100000;
        if (lanes.empty()) return least;
        for (int row = 0; row < rows; ++row) {
            const BeatClock clock{memory.beat.from + gap * row, memory.beat.every};
            least = std::min(least, clock.Next(now) - now);
        }
        return least;
    }
    bool Hits(const Hazard& hazard, Vec2 at, float radius) const { return Endangers(world, hazard.def, at, radius); }
    // Somebody sits behind his cover although he has had a pot there: him he comes for, without his guard, and thrusts him out.
    bool Hunts() const { return !lanes.empty() && memory.count / kPots % (kMostPots + 1) > 0 && LengthOf(foe.position - memory.lastPosition) <= Tuned(def.tuning, "hide_metres", 3.0f); }
    // The beat of the row that somebody has silenced: he has counted to three, and nothing comes.
    bool Miscounts() const {
        for (int row = 0; row < rows && !lanes.empty(); ++row) {
            const Tick tick = RoundTick(memory, gap, row, now);
            if (Silent(row) && tick >= 0 && tick < TunedTicks(def, "empty_ticks", 60)) return true;
        }
        return false;
    }
};

const MoveDef* Listed(const GensaiLook& g, std::string_view id) {
    const std::vector<std::string>& moves = g.def.phases[static_cast<std::size_t>(g.memory.bossPhase)].moves;
    return std::find(moves.begin(), moves.end(), id) != moves.end() ? MoveAt(g.me.def, FindMove(g.me.def, id)) : nullptr;
}

// Round whatever stands in the way: the core knows nothing of walls, and he would lean against a stack for ever.
Vec2 RoundThings(const CombatWorld& world, const Fighter& me, Vec2 wish, float distance) {
    Vec2 way = UnitOr(wish, me.facing);
    for (const Prop& prop : world.Props()) {
        if ((prop.def.kind != PropKind::Cover && prop.def.kind != PropKind::Rack) || prop.def.carrier != kNoFighter) continue;
        const Vec2 offset = prop.position - me.position;
        const float along = DotOf(offset, way), aside = CrossOf(way, offset), clear = prop.def.radius + me.def.radius + 0.2f;
        if (along <= 0.0f || along > std::min(distance, 2.0f) + prop.def.radius || std::fabs(aside) >= clear) continue;
        const Vec2 off = aside > 0.0f ? Vec2{way.y, -way.x} : Vec2{-way.y, way.x};
        way = UnitOr(way * 0.3f + off, way);
    }
    return way;
}
Command WalkTo(const CombatWorld& world, const Fighter& me, Vec2 goal, float pace = 1.0f) {
    const Vec2 way = goal - me.position;
    return Walk(RoundThings(world, me, way, LengthOf(way)) * pace);
}

Command Begin(GensaiLook& g, const MoveDef& move, int bit, Tick rest) {
    const float slow = g.Pace(bit);
    g.memory.count |= bit;
    g.memory.nextThink = g.now + Total(move) + rest + static_cast<Tick>(g.rng.Below(20));
    Command command{CommandKind::Attack, move.tracking > 0 ? g.me.facing : g.toward, move.id};
    command.slow = slow;
    return command;
}
Tick Slowly(Tick ticks, float slow) { return slow > 1.0f ? static_cast<Tick>(static_cast<float>(ticks) * slow + 0.5f) : ticks; }

// What he does while he is in a blow of his own: aims it, and goes on with the string. The second blow follows whether the first has met or not:
// the string has its long recovery only behind the last one. Returns whether there is nothing else to decide.
bool GoesOn(const GensaiLook& g, Command& out) {
    const MoveDef* move = CurrentMove(g.me);
    if (const MoveDef* next = NextInString(g.me)) {
        out = {CommandKind::Attack, next->tracking > 0 ? g.me.facing : g.toward, next->id};
        out.slow = g.me.action.startup > move->startup ? kFirstTime : 1.0f;
        return true;
    }
    if (g.me.phase == Phase::Startup && move && StillTracking(g.me)) {
        const Tick left = g.me.action.startup - g.me.phaseTick;
        out = Face(move->telegraph == Telegraph::Normal ? Lead(g.me, g.foe, left) : g.foe.position - g.me.position);
        return true;
    }
    return g.me.phase == Phase::Startup || g.me.phase == Phase::Active;
}
bool Ready(const Fighter& me) { return (me.phase == Phase::Idle || me.phase == Phase::Guard) && me.hitstop == 0; }
// Between his own blows he keeps the ramrod before him while the player is near enough to strike.
Command KeepOff(const GensaiLook& g, bool comes = false) {
    if (comes && g.me.phase == Phase::Guard && g.distance > kGensaiArm && DotOf(g.me.facing, g.toward) > 0.96f) return Walk(g.toward);      // step by step, behind it
    if (g.distance <= kSpearReaches) return {CommandKind::Guard, g.toward, {}};
    if (g.me.phase == Phase::Guard) return {CommandKind::ReleaseGuard, {}, {}};
    return Face(g.toward);
}
Command Step(const GensaiLook& g, const Command& walk) { return g.me.phase == Phase::Guard ? Command{CommandKind::ReleaseGuard, {}, {}} : walk; }
bool Obstructed(const CombatWorld& world, Vec2 at, float radius) {
    for (const Prop& prop : world.Props()) if ((prop.def.kind == PropKind::Cover || prop.def.kind == PropKind::Rack) && LengthOf(prop.position - at) < prop.def.radius + radius) return true;
    return false;
}
// Whether something solid is in the way from the one place to the other.
bool WayBlocked(const GensaiLook& g, Vec2 from, Vec2 to) {
    const Vec2 way = to - from;
    const int steps = 1 + static_cast<int>(LengthOf(way) / 0.6f);
    for (int i = 1; i <= steps; ++i) if (Obstructed(g.world, from + way * (static_cast<float>(i) / static_cast<float>(steps)), g.me.def.radius)) return true;
    return false;
}
bool JumpBlocked(const GensaiLook& g, Vec2 from, Vec2 out) { return WayBlocked(g, from, from + out * g.me.def.dodgeDistance); }

// ---- The guns ----------------------------------------------------------------------------------------------------------------------

void PutUpRack(CombatWorld& world, const PointDef& point, float posture) {
    PropDef rack;
    rack.kind = PropKind::Rack;
    rack.at = point.at;
    rack.radius = point.radius > 0.0f ? point.radius : 0.9f;
    rack.posture = posture;
    rack.tag = "rack";
    world.AddProp(rack);
}

// One rack at most lies broken: with the second one the prisoners have put the first up again.
void MendRacks(GensaiLook& g) {
    const float posture = Tuned(g.def.tuning, "rack_posture", 40.0f);
    const int count = std::min(static_cast<int>(g.racks.size()), kGunRows);
    if (!g.Seen(kRacksUp)) {
        g.memory.count |= kRacksUp;
        for (int i = 0; i < count; ++i) if (!RackAt(g.world, g.racks[static_cast<std::size_t>(i)]->at)) PutUpRack(g.world, *g.racks[static_cast<std::size_t>(i)], posture);
        return;
    }
    for (int i = 0; i < count; ++i) {
        if (g.memory.thing == i + 1 || RackAt(g.world, g.racks[static_cast<std::size_t>(i)]->at)) continue;
        // This one has just been smashed. Lanes that it has lit go out with it, unless they are final already.
        bool final = false;
        for (const Hazard& hazard : g.world.Hazards()) final = final || (IsOwnLane(hazard, g.me.id) && hazard.def.cause == RowCause(i) && hazard.def.warn - hazard.age <= g.thick);
        if (!final) { PutOutMatches(g.world, g.me.id, RowCause(i)); g.memory.count &= ~(kLitRow << i); }
        if (g.memory.thing > 0) PutUpRack(g.world, *g.racks[static_cast<std::size_t>(g.memory.thing - 1)], posture);
        g.memory.thing = i + 1;
    }
}

void Light(GensaiLook& g, int row) {
    g.memory.count &= ~(kShotFired | kWary);
    if (g.LeftAlone() < TunedTicks(g.def, "wary_ticks", 90) || g.now - g.memory.beat.from < g.memory.beat.every) g.memory.count |= kWary;
    g.memory.chargeLanded = false;
    const int which = g.Which(row);
    for (int i = 0; i < kGunRows; ++i) if (g.rows == 1 || i == which) g.memory.count &= ~(kLitRow << i);
    if (g.Silent(which)) return;
    g.memory.count |= kLitRow << which;
    HazardDef lane;
    lane.lane = true;
    lane.warn = g.round.ignite;
    lane.active = g.round.volley;
    lane.thick = g.thick;
    lane.damage = Tuned(g.def.tuning, "lane_damage", 20.0f);
    lane.postureDamage = Tuned(g.def.tuning, "lane_posture", 34.0f);
    lane.blockScale = Tuned(g.def.tuning, "lane_block_scale", 3.0f);
    lane.blockOnly = true;
    lane.telegraph = Telegraph::Projectile;
    lane.owner = g.me.id;
    lane.cause = RowCause(which);
    for (const int i : LanesHolding(g.rows == 1 ? 3 : 2, LaneAt(g.lanes, g.me.position), g.rng)) {
        const GunLane& one = g.lanes[static_cast<std::size_t>(i)];
        lane.from = one.from;
        lane.to = one.to;
        lane.radius = one.half;
        g.world.AddHazard(lane);
    }
}

// The summoned man lives, or somebody else of his kind.
bool RunnerThere(const GensaiLook& g) {
    for (const Fighter& f : g.world.Fighters()) if (f.team == g.me.team && f.def.id == g.def.summon.enemyId && Alive(f)) return true;
    return false;
}

// Lights the lanes when a row is due, and says what the gunners are doing.
void KeepBeat(GensaiLook& g) {
    if (g.lanes.empty()) return;
    std::string& state = g.memory.mechanicState;
    Tick newest = g.memory.beat.every;
    for (int row = 0; row < g.rows; ++row) {
        const Tick tick = RoundTick(g.memory, g.gap, row, g.now);
        if (tick == 0) Light(g, row);
        if (tick >= 0 && g.Seen(g.rows == 1 ? kLitRow * 7 : kLitRow << row)) newest = std::min(newest, tick);
    }
    const Tick fires = g.round.ignite, clears = fires + g.round.volley, loads = clears + g.round.smoke;
    if (state == "gensai_runner" && newest >= clears && newest < g.gap) return;                // it stays for as long as the smoke hangs
    if (newest == g.memory.beat.every) { state = g.now < g.memory.beat.from ? "" : "gensai_count"; return; }
    state = newest < fires ? "gensai_ignite" : newest < loads ? "gensai_volley" : "gensai_count";
    if (g.rows == 1 || g.def.summon.count <= 0 || newest != clears) return;
    // The first one comes when all three rows have fired once, so that nobody has to learn two things at a time. One that was due while a row kept
    // silent comes with the next volley; one that was due while another was still about does not come at all.
    const BeatClock runs{g.memory.beat.from + TunedTicks(g.def, "runner_first", 330), TunedTicks(g.def, "runner_every", 900)};
    const int due = runs.Count(g.now) + 1, called = g.memory.count / kMeasure;
    if (due <= called) return;
    g.memory.count += (due - called) * kMeasure;
    if (!RunnerThere(g)) state = "gensai_runner";
}

constexpr BlastDef kGensaiPot{2.3f, 20, 45, 5.0f};          // the pot of the men with fire pots, DESIGN.md 3.1
float PotClear(const GensaiLook& g) { return kGensaiPot.radius + g.me.def.radius + 0.5f; }         // metres from him at which it does him no harm

// A fire pot, from the platform or from his own hand. He is to blame for either.
void ThrowPot(const GensaiLook& g, Vec2 at, bool himself) {
    PropDef pot;
    pot.kind = PropKind::Pot;
    pot.at = at;
    pot.radius = 0.35f;
    pot.blast = kGensaiPot;
    pot.damage = Tuned(g.def.tuning, "pot_damage", 20.0f);
    pot.postureDamage = Tuned(g.def.tuning, "pot_posture", 40.0f);
    pot.tag = "gensai_pot";
    if (himself) pot.carrier = g.me.id;
    const PropId id = g.world.AddProp(pot);
    if (const Prop* thrown = g.world.FindProp(id)) if (Hazard* circle = g.world.FindHazardMutable(thrown->circle)) circle->def.owner = g.me.id;
}

// Whoever stays in one place for long gets a fire pot from the platform, and the next ones sooner and sooner; never one that would catch Gensai as
// well. Whoever leaves the place is forgotten by and by: to roll out from under a pot and to come back does not begin it all anew.
void DriveOut(GensaiLook& g) {
    const Tick patience = TunedTicks(g.def, "hide_ticks", 600);
    if (LengthOf(g.foe.position - g.memory.lastPosition) > Tuned(g.def.tuning, "hide_metres", 3.0f)) {
        g.memory.timer = std::min(g.now, g.memory.timer + 1 + kForgets);
        if (g.memory.timer < g.now) return;
        g.memory.lastPosition = g.foe.position;
        g.memory.count &= ~(kMostPots * kPots);
    }
    // Not where he stands, nor where a jump out of his lane may take him before it goes off.
    bool jumps = g.Quiet() <= kGensaiPot.flight + kGensaiPot.fuse;
    for (const Hazard& hazard : g.world.Hazards()) jumps = jumps || (IsOwnLane(hazard, g.me.id) && hazard.age < hazard.def.warn);
    if (g.lanes.empty() || g.now - g.memory.timer < patience || g.distance < PotClear(g) + (jumps ? g.me.def.dodgeDistance : 0.0f)) return;
    ThrowPot(g, g.foe.position, false);
    const int pots = g.memory.count / kPots % (kMostPots + 1);
    g.memory.timer = g.now - patience + std::max(TunedTicks(g.def, "hide_again", 240) - pots * TunedTicks(g.def, "hide_sooner", 50), kGensaiPot.flight + kGensaiPot.fuse);
    if (pots < kMostPots) g.memory.count += kPots;
}

// Whether the last step has brought a blow of this man, and not something that goes on burning.
bool StruckBy(const CombatWorld& world, FighterId self, const Fighter& foe, HitOutcome how = HitOutcome::Hit) {
    for (const CombatEvent& event : world.Events()) if (event.target == self && event.attacker == foe.id && event.outcome == how && FindMove(foe.def, event.moveId) >= 0) return true;
    return false;
}

void Stumble(const GensaiLook& g) {
    g.world.Inflict(kNoFighter, g.me.id, 0.0f, std::max(Tuned(g.def.tuning, "late_posture", 60.0f) - Tuned(g.def.tuning, "lane_posture", 34.0f), 0.0f), "gensai_late", TunedTicks(g.def, "late_ticks", 60));
}
// He has been stopped in his own lane: the lane hurts him like anybody, and what is missing to DESIGN.md's numbers he does to himself.
void BeLate(GensaiLook& g) {
    if (g.me.phase == Phase::Stagger && g.Miscounts() && StruckBy(g.world, g.me.id, g.foe) && g.me.phaseTick == 0) Stumble(g);       // or while he looked up at the platform: it costs him as much
    const bool stopped = (g.me.phase == Phase::Stagger || g.me.phase == Phase::Broken) && g.me.phaseTick == 0;
    for (const Hazard& hazard : g.world.Hazards()) {
        if (stopped && IsOwnLane(hazard, g.me.id) && hazard.age > 0 && hazard.def.warn - hazard.age > g.thick && Covers(hazard.def, g.me.position, g.me.def.radius)) g.memory.chargeLanded = true;
    }
    if (!g.memory.chargeLanded) return;
    for (const CombatEvent& event : g.world.Events()) {
        if (event.target != g.me.id || event.outcome != HitOutcome::Hit || std::string_view(event.moveId).substr(0, 11) != "gensai_row_") continue;
        g.memory.chargeLanded = false;
        if (g.me.phase == Phase::Broken) return;                                                // worse already
        Stumble(g);
        return;
    }
}

// ---- Where he stands ------------------------------------------------------------------------------------------------------------------

// The lit lane that he is in, as he sees it now.
const Hazard* LitLane(const GensaiLook& g, Vec2 at) {
    for (const Hazard& hazard : g.world.Hazards()) if (IsOwnLane(hazard, g.me.id) && hazard.age < hazard.def.warn && Covers(hazard.def, at, 0.0f)) return &hazard;
    return nullptr;
}
bool IsLit(const GensaiLook& g, const GunLane& lane) {
    for (const Hazard& hazard : g.world.Hazards()) if (IsOwnLane(hazard, g.me.id) && hazard.age < hazard.def.warn + hazard.def.active && LengthOf(hazard.def.from - lane.from) < 0.01f) return true;
    return false;
}

// Where he waits: beside the border to a safe lane, in the open, where nothing is in the way of his jump, as near as possible to where he is. He
// would rather have the player on his other side: then the way to safety leads past him.
Vec2 BaitSpot(const GensaiLook& g) {
    bool found = false;
    Vec2 best = g.me.position;
    const int mine = LaneAt(g.lanes, g.me.position);
    const GunLane& lane = g.lanes[static_cast<std::size_t>(mine)];
    const Vec2 middle = (g.lanes[2].from + g.lanes[2].to) * 0.5f;
    const float ring = LengthOf(g.lanes[2].to - g.lanes[2].from) * 0.5f - kLaneOvershoot - g.me.def.radius - 0.1f, leap = g.me.def.dodgeDistance;
    float least = 0.0f;
    // So far he comes by the time the volley strikes, all of him.
    const float rest = 1.0f - static_cast<float>(g.thick) / static_cast<float>(std::max(g.me.def.dodgeTicks, 1));
    const float jumps = leap * (1.0f - std::max(rest, 0.0f) * std::max(rest, 0.0f)) - g.me.def.radius - 0.2f;
    // The places lie on marks along the lane and not at so many steps from him, or his goal would walk along with him. Where he stands is one more.
    constexpr float kMark = 0.75f;
    const float walked = DotOf(g.me.position - lane.from, lane.way), mark = std::floor(walked / kMark + 0.5f) * kMark - walked;
    for (const int side : {-1, 1}) {
        if (mine + side < 0 || mine + side >= static_cast<int>(g.lanes.size())) continue;
        const GunLane& safe = g.lanes[static_cast<std::size_t>(mine + side)];
        if (IsLit(g, safe)) continue;
        const Vec2 out = lane.Towards(safe);
        const float now = lane.Border(safe, g.me.position);
        for (int i = 0; i < 10 * 4; ++i) {
            // Where he is, if that is near enough; otherwise as deep as he can jump from, or nearer to the border.
            const float along = i % 10 == 0 ? 0.0f : mark + static_cast<float>(i % 10 - 5) * kMark, deepest = std::max(jumps, kBaitDepth);
            const float depth = i < 10 ? std::clamp(now, kBaitDepth, deepest) : kBaitDepth + (deepest - kBaitDepth) * static_cast<float>(i / 10 - 1) * 0.5f;
            const Vec2 spot = g.me.position + out * (now - depth) + lane.way * along, clear = spot + out * (depth + g.me.def.radius + 0.1f);     // clear: past the border with his whole body
            if (LengthOf(spot - middle) > ring || LengthOf(clear - middle) > ring || WayBlocked(g, g.me.position, spot) || WayBlocked(g, spot, clear)) continue;
            const float goes = LengthOf(spot - g.me.position);
            const float cost = goes + (Sheltered(g.world.Props(), spot, lane.way * -1.0f, 1000.0f) ? 2.0f : 0.0f) + (goes > 0.15f && g.distance <= kSpearReaches ? 1.5f : 0.0f) + (DotOf(g.foe.position - g.me.position, out) > 0.0f && g.distance < 4.0f ? 1.5f : 0.0f) + (LengthOf(spot - g.foe.position) < 1.0f ? 2.0f : 0.0f);
            if (found && cost >= least) continue;
            found = true;
            best = spot;
            least = cost;
        }
    }
    return best;
}

// Over the nearest border to a safe lane, if there is no cover in the way.
Vec2 LeapOut(const GensaiLook& g) {
    const int mine = LaneAt(g.lanes, g.me.position);
    const GunLane& lane = g.lanes[static_cast<std::size_t>(mine)];
    Vec2 best = g.toward * -1.0f;
    float least = 1000.0f;
    for (const int side : {-1, 1}) {
        if (mine + side < 0 || mine + side >= static_cast<int>(g.lanes.size())) continue;
        const GunLane& safe = g.lanes[static_cast<std::size_t>(mine + side)];
        const float border = lane.Border(safe, g.me.position);
        const float cost = border + (WayBlocked(g, g.me.position, g.me.position + lane.Towards(safe) * (border + g.me.def.radius + 0.1f)) ? 10.0f : 0.0f);
        if (IsLit(g, safe) || cost >= least) continue;
        best = lane.Towards(safe);
        least = cost;
    }
    return best;
}

// Whether somebody who has been shoved to that place, so many ticks before the volley, can still get out of the fire: a stagger, and then one dodge that
// carries him over the border to a safe lane before its i-frames are over.
bool WayOut(const GensaiLook& g, Vec2 there, Tick left) {
    const Tick stands = g.foe.def.staggerTicks + 7, walks = left - stands;                      // 7: both stand still when it lands, and he needs a tick or two himself
    if (walks < 0) return false;
    const float rest = 1.0f - static_cast<float>(g.foe.def.dodgeIFrameStart + g.foe.def.dodgeIFrames) / static_cast<float>(std::max(g.foe.def.dodgeTicks, 1));
    const float reach = g.foe.def.dodgeDistance * (1.0f - rest * rest) + g.foe.def.moveSpeed * static_cast<float>(walks) * kFixedDt;
    const Vec2 middle = (g.lanes[2].from + g.lanes[2].to) * 0.5f;
    const float ring = LengthOf(g.lanes[2].to - g.lanes[2].from) * 0.5f - kLaneOvershoot - g.foe.def.radius;
    const int mine = LaneAt(g.lanes, there);
    for (const int side : {-1, 1}) {
        if (mine + side < 0 || mine + side >= static_cast<int>(g.lanes.size()) || IsLit(g, g.lanes[static_cast<std::size_t>(mine + side)])) continue;
        const GunLane& lane = g.lanes[static_cast<std::size_t>(mine)], &safe = g.lanes[static_cast<std::size_t>(mine + side)];
        const float metres = lane.Border(safe, there) + g.foe.def.radius + 0.1f;
        const Vec2 out = there + lane.Towards(safe) * metres;
        if (metres <= reach && LengthOf(out - middle) <= ring && !WayBlocked(g, there, out)) return true;
    }
    return false;
}

// The matches burn. He stays in the lane that will be fired down and may shove whoever would be left in the line by it; when the line is final he jumps.
Command StandAsBait(GensaiLook& g, const Hazard& lit) {
    const Tick left = lit.def.warn - lit.age;
    const MoveDef* move = CurrentMove(g.me);
    const bool pushed = g.me.phase == Phase::Recovery && g.me.hitstop == 0 && move && move->cancelFrom > 0 && RecoveryTick(g.me) + 1 >= move->cancelFrom && move->next.empty();
    if (left <= g.thick) {
        if (g.memory.chargeLanded || (!Ready(g.me) && !pushed)) return {};
        return {CommandKind::Dodge, LeapOut(g), {}};
    }
    if (!Ready(g.me)) return {};
    const Vec2 way = BaitSpot(g) - g.me.position;
    const Tick walk = LengthOf(way) > 0.15f ? static_cast<Tick>(LengthOf(way) / std::max(g.me.def.moveSpeed, 0.1f) * static_cast<float>(kTicksPerSecond)) + 6 : 0, spare = left - g.thick - walk;     // ticks that he has for anything else
    if (const MoveDef* push = Listed(g, "move_gensai_push"); push && g.now >= g.memory.nextThink) {
        const float slow = g.Pace(kSawPush);
        const Tick lands = Slowly(push->startup, slow) + 1;
        const bool inTime = Slowly(push->startup, slow) + push->active + std::max(push->cancelFrom, kPushedEnough) + 2 <= spare;
        const Vec2 there = g.foe.position + g.toward * push->push;
        bool stays = false;                                                                      // in the fire, once he has been shoved
        for (const Hazard& hazard : g.world.Hazards()) stays = stays || (IsOwnLane(hazard, g.me.id) && hazard.age < hazard.def.warn && g.Hits(hazard, there, g.foe.def.radius));
        if (inTime && stays && WayOut(g, there, left - lands) && g.distance <= ReachOf(*push, g.foe.def.radius) - kReachMargin && DotOf(g.me.facing, g.toward) >= kGensaiFront && !Clashes(g.world, g.me, *push, slow)) return Begin(g, *push, kSawPush, 0);
    }
    // First the sign to the platform, with the ramrod down: that is when he is open. Whoever has counted the three calls has his blow ready. The other
    // rows of the second phase need no sign.
    if (lit.age < TunedTicks(g.def, "sign_ticks", 24) && !g.Seen(kWary) && lit.def.cause == RowCause(g.Which(0)) && spare > 0) return Step(g, Face(g.toward));
    if (LengthOf(way) > 0.15f) return Step(g, Walk(RoundThings(g.world, g.me, way, LengthOf(way)) * std::min(1.0f, LengthOf(way) * 3.0f)));
    return KeepOff(g);
}

// Behind a shove in the loading time: away from whoever has not left him even for the volley. The other one keeps his opening.
Command HopsBack(const GensaiLook& g) {
    const MoveDef* move = CurrentMove(g.me);
    if (!g.Seen(kStays) || g.me.phase != Phase::Recovery || g.me.hitstop > 0 || !move || move->push <= 0.0f || move->cancelFrom <= 0 || RecoveryTick(g.me) + 1 < move->cancelFrom || g.distance > kSpearReaches) return {};
    const Vec2 back = g.toward * -1.0f, side{-g.toward.y, g.toward.x};
    const Vec2 middle = (g.lanes[2].from + g.lanes[2].to) * 0.5f;
    const float ring = LengthOf(g.lanes[2].to - g.lanes[2].from) * 0.5f - kLaneOvershoot - g.me.def.radius;
    for (const Vec2 way : {back, UnitOr(back + side, back), UnitOr(back - side, back), side, side * -1.0f}) {
        if (LengthOf(g.me.position + way * g.me.def.dodgeDistance - middle) < ring && !JumpBlocked(g, g.me.position, way)) return {CommandKind::Dodge, way, {}};
    }
    return {};
}

// Whether nothing stands in the line of his pistol: no cover that would take the ball, and none of his own people.
bool ClearShot(const GensaiLook& g) {
    if (Sheltered(g.world.Props(), g.foe.position, g.toward * -1.0f, g.distance)) return false;
    for (const Fighter& f : g.world.Fighters()) {
        const Vec2 offset = f.position - g.me.position;
        if (f.id != g.me.id && f.team == g.me.team && Alive(f) && DotOf(offset, g.toward) > 0.0f && std::fabs(CrossOf(g.toward, offset)) < f.def.radius + 0.4f) return false;
    }
    return true;
}

// Whether the next step that way leads him back into the smoke of a volley, or to a pot that he has had thrown.
bool IntoHarm(const GensaiLook& g, Vec2 way) {
    for (const Hazard& hazard : g.world.Hazards()) {
        if (hazard.def.owner != g.me.id || (hazard.def.lane && hazard.def.warn - hazard.age > g.thick)) continue;
        if (Covers(hazard.def, g.me.position + way * 0.6f, g.me.def.radius) && !Covers(hazard.def, g.me.position, g.me.def.radius)) return true;
    }
    return false;
}

// Between two volleys. Whoever has got away from him, or has let his ramrod alone for a while, he goes for with the string, and behind it he is open.
// Whoever keeps beating at it he shoves away. His last blow falls before the next lanes are lit: while they burn no blade is out.
Command FightOnFoot(GensaiLook& g, Tick quiet, Tick rest) {
    const MoveDef* first = Listed(g, "move_gensai_ramrod_1"), *push = Listed(g, "move_gensai_push"), *pistol = Listed(g, "move_gensai_pistol");
    const MoveDef* second = first ? MoveAt(g.me.def, FindMove(g.me.def, first->next)) : nullptr;
    const float slow = g.Pace(kSawString), slowPush = g.Pace(kSawPush), slowPistol = g.Pace(kSawPistol);
    const Tick blows = first ? Slowly(first->startup, slow) + first->active + first->cancelFrom + first->hitstop + (second ? Slowly(second->startup, slow) + second->active + second->hitstop : 0) : 0;
    const bool rested = g.now >= g.memory.nextThink, after = rested && first && blows + kStruckMeanwhile <= quiet && (g.Seen(kCameAway) || g.LeftAlone() >= TunedTicks(g.def, "wary_ticks", 90));     // after: he goes for him with the string
    if (rested && DotOf(g.me.facing, g.toward) >= kGensaiFront) {
        const auto reaches = [&](const MoveDef& move) { return g.distance <= ReachOf(move, g.foe.def.radius) - kReachMargin; };
        if (after && reaches(*first)) {
            const Command command = Begin(g, *first, kSawString, rest);
            g.memory.nextThink += blows + (second ? second->recovery : 0) - Total(*first);
            g.memory.count &= ~kCameAway;
            return command;
        }
        if (push && reaches(*push) && Slowly(push->startup, slowPush) + push->active <= quiet && !Clashes(g.world, g.me, *push, slowPush)) return Begin(g, *push, kSawPush, TunedTicks(g.def, "push_rest", 100));
        if (pistol && !g.Hunts() && !g.Seen(kShotFired) && g.distance >= Tuned(g.def.tuning, "pistol_from", 5.0f) && g.distance <= Tuned(g.def.tuning, "pistol_to", 7.0f)
            && Slowly(pistol->startup, slowPistol) + pistol->active + pistol->recovery <= quiet && ClearShot(g)) {
            g.memory.count |= kShotFired;
            return Begin(g, *pistol, kSawPistol, rest);
        }
    }
    const Command walk = WalkTo(g.world, g.me, g.foe.position);
    if (g.Hunts() && g.distance > kThrustFrom) return IntoHarm(g, walk.direction) ? KeepOff(g) : Step(g, walk);
    if (g.distance <= kGensaiArm || (g.distance <= kSpearReaches && !after)) return KeepOff(g, rested && !IntoHarm(g, g.toward));
    return IntoHarm(g, walk.direction) ? KeepOff(g) : Step(g, walk);
}

// Ticks since somebody last struck at his ramrod.
void CountPeace(BrainMemory& memory, const CombatWorld& world, FighterId self, FighterId foe) {
    if (memory.step < kLongAgo) ++memory.step;
    for (const CombatEvent& event : world.Events()) if (event.target == self && event.attacker == foe && event.outcome == HitOutcome::Blocked) memory.step = 1;
}

// ---- The brains -----------------------------------------------------------------------------------------------------------------------

// The first two phases: one row and three lanes at a time, or three rows with two lanes each.
Command ThinkVolleys(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng, int rows) {
    const Fighter* me = world.Find(self);
    if (!me || !Alive(*me)) { PutOutMatches(world, self); memory.mechanicState.clear(); return {}; }
    const Fighter* foe = LivingFoe(world, *me, target);
    if (!foe) { memory.mechanicState.clear(); return Stand(*me); }
    const Vec2 offset = foe->position - me->position;
    GensaiLook g{def, memory, world, rng, *me, *foe, world.Now(), UnitOr(offset, me->facing), LengthOf(offset), rows,
        RoundOf(def), TunedTicks(def, "row_gap", 110), TunedTicks(def, "thick_ticks", 18), GunLanes(world), PointsNamed(world, "rack")};
    if (memory.step == 0) {
        memory.step = kLongAgo;
        PutOutMatches(world, self);
        memory.beat = {g.now + TunedTicks(def, "lead_ticks", 150), g.round.Length()};
        memory.count &= kSawString | kSawPush | kSawPistol | kSawCannon | kRacksUp;
        memory.count |= kCameAway;
        memory.chargeLanded = false;
        memory.timer = g.now;
        memory.lastPosition = foe->position;
        memory.nextThink = std::max(memory.nextThink, g.now + 10);
        memory.mechanicState.clear();
    }
    CountPeace(memory, world, self, foe->id);
    BeLate(g);
    MendRacks(g);
    KeepBeat(g);
    DriveOut(g);

    if (Command c; GoesOn(g, c)) return c;
    const Hazard* lit = LitLane(g, me->position);
    if (lit && lit->def.warn - lit->age == g.thick) memory.count = (memory.count & ~(kCameAway | kStays)) | (g.distance > kGensaiAway ? kCameAway : kStays);
    if (lit) return StandAsBait(g, *lit);
    if (!Ready(*me)) return HopsBack(g);
    for (const Hazard& hazard : world.Hazards()) {                                              // half in a lane that is not his
        if (!IsOwnLane(hazard, self) || hazard.age >= hazard.def.warn + hazard.def.active || !Covers(hazard.def, me->position, me->def.radius + 0.1f)) continue;
        const Vec2 way = UnitOr(hazard.def.to - hazard.def.from, {1.0f, 0.0f}), across{-way.y, way.x};
        return Step(g, Walk(across * (CrossOf(way, me->position - hazard.def.from) > 0.0f ? 1.0f : -1.0f)));
    }
    // Somebody has pushed him out of his lane: he waits all the same until it has been fired.
    for (const Hazard& hazard : world.Hazards()) if (IsOwnLane(hazard, self) && hazard.age < hazard.def.warn) return KeepOff(g);
    if (g.Miscounts()) return Step(g, Face(g.lanes[2].way * -1.0f));                            // he looks round at the platform, his ramrod down
    return FightOnFoot(g, g.Quiet(), TunedTicks(def, "rest_ticks", 40));
}
Command ThinkVolleyCount(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng) { return ThinkVolleys(def, memory, world, self, target, rng, 1); }
Command ThinkVolleyRows(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng) { return ThinkVolleys(def, memory, world, self, target, rng, kGunRows); }

// It goes off in his arms. The posture it costs him is a whole break; of his health it leaves one point, for the last blow is the player's.
void Misfire(const BossDef& def, BrainMemory& memory, CombatWorld& world, const Fighter& me, FighterId by) {
    const float more = std::min(static_cast<float>(memory.count / kMeasure) * Tuned(def.tuning, "powder_damage", 10.0f), Tuned(def.tuning, "powder_most", 30.0f));
    const float harm = std::clamp(Tuned(def.tuning, "misfire_damage", 60.0f) + more, 0.0f, std::max(me.health - 1.0f, 0.0f));
    EndSwing(world, me.id);
    world.Inflict(kNoFighter, me.id, harm, 0.0f, "gensai_misfire");
    world.Break(by, me.id, TunedTicks(def, "misfire_broken_ticks", 180), "gensai_misfire");
    memory.mechanicState = "gensai_misfire";
    memory.count %= kMeasure;
    memory.lastPosition = {};
}

// Every shot that goes off makes the next charge bigger, up to flash_measures times, until one of them goes off in his arms: the circle is wider, burns harder
// and shows sooner, and the gun is up again sooner. It is not to be sat out, neither beside him nor by running from it.
float GrownBy(const BossDef& def, int shots) { return std::min(static_cast<float>(shots), Tuned(def.tuning, "flash_measures", 0.0f)); }

// When the big gun goes off, the flash burns whoever is near him as well, on whichever side. The circle shows it in the last ticks, and it goes out
// when the gun does not go off. `left`: ticks until then, below 0 = it does not. `more`: shots that were fired since the last misfire. `struck`: he
// puts the match to it now, and it shows for all the time that is left.
void Flash(const BossDef& def, CombatWorld& world, const Fighter& me, Tick left, int more, bool struck = false) {
    HazardId lit = -1;
    for (const Hazard& hazard : world.Hazards()) if (hazard.def.owner == me.id && hazard.def.cause == kGensaiGun && hazard.age <= hazard.def.warn) lit = hazard.id;
    if (left < 0) { if (lit >= 0) world.RemoveHazard(lit); return; }
    if (Hazard* circle = world.FindHazardMutable(lit)) { circle->def.warn = circle->age + left; return; }      // a blow that he suffers holds him up for some ticks
    const float measures = GrownBy(def, more);
    if (!struck && left > TunedTicks(def, "flash_ticks", 30) + static_cast<Tick>(measures * Tuned(def.tuning, "flash_sooner", 0.0f))) return;
    HazardDef circle;
    circle.from = circle.to = me.position;
    circle.radius = Tuned(def.tuning, "flash_metres", 3.0f) + measures * Tuned(def.tuning, "flash_wider", 0.0f);
    circle.warn = left;
    circle.active = 1;
    circle.damage = Tuned(def.tuning, "flash_damage", 12.0f) + measures * Tuned(def.tuning, "flash_harder", 0.0f);
    circle.postureDamage = Tuned(def.tuning, "flash_posture", 20.0f);
    circle.harms = Harms::Player;
    circle.owner = me.id;
    circle.cause = kGensaiGun;
    world.AddHazard(circle);
}

// Whether the big gun has gone off at the player on the last step. His phase does not tell it for sure: what stops him on that same step, the trap of an
// afterimage or a blow, has taken the gun out of his hands already, and all the same the shot was fired. It counts like any other.
bool WentOff(const CombatWorld& world, FighterId self) {
    for (const WorldEvent& event : world.WorldEvents()) if (event.kind == WorldEventKind::HazardStruck && event.who == self && event.id == kGensaiGun) return true;
    return false;
}

// The last phase: the platform is silent, and he has the big gun.
Command ThinkCannon(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng) {
    std::string& state = memory.mechanicState;
    const Fighter* me = world.Find(self);
    if (!me) return {};
    if (!Alive(*me)) { Flash(def, world, *me, -1, 0); state.clear(); return {}; }
    const Tick now = world.Now(), pause = TunedTicks(def, "cannon_pause", 320);
    if (memory.step == 0) {
        memory.step = kLongAgo;
        PutOutMatches(world, self);                                                             // the matches have been cut
        memory.count %= kPots;
        memory.chargeLanded = false;
        memory.lastPosition = {};
        memory.timer = now + pause;                                                             // he has to fetch it first
        memory.nextThink = now + 40;
        state.clear();
    }
    const Fighter* foe = LivingFoe(world, *me, target);
    const MoveDef* move = CurrentMove(*me);
    const bool cannon = move && move->id == kGensaiGun;
    const int shots = memory.count / kMeasure;                                                  // since the last misfire

    if (WentOff(world, self)) {
        const MoveDef& gun = *MoveAt(me->def, FindMove(me->def, kGensaiGun));
        state = "gensai_fire";
        memory.count += kMeasure;
        memory.timer = now + gun.active + gun.recovery + pause - static_cast<Tick>(GrownBy(def, shots + 1) * Tuned(def.tuning, "cannon_hurry", 0.0f));
        return {};
    }
    if (state == "gensai_white") {                                                              // what the last step has done to him
        const float harm = me->posture - memory.lastPosition.y;
        if (harm > 0.0f) memory.lastPosition.x += harm + me->def.postureRegenPerSecond * kFixedDt;
        const bool holds = me->phase == Phase::Startup && cannon;
        if (me->phase == Phase::Broken || (holds && memory.lastPosition.x >= Tuned(def.tuning, "misfire_posture", 40.0f))) {
            Misfire(def, memory, world, *me, target);
            memory.timer = now + TunedTicks(def, "misfire_broken_ticks", 180) + pause;
            return {};
        }
    }
    memory.lastPosition.y = me->posture;
    if (!cannon || me->phase == Phase::Startup) Flash(def, world, *me, cannon ? me->hitstop + me->action.startup - me->phaseTick - 1 : -1, shots);
    if (cannon && me->phase == Phase::Startup && state == "gensai_load" && !memory.chargeLanded && foe && (StruckBy(world, self, *foe) || StruckBy(world, self, *foe, HitOutcome::Blocked))) {
        // Struck at before the white he does not wait for it: he puts the match to it now, and there is no white any more. The more powder there is in it, the
        // longer it takes: whoever has struck too soon can always get out of the fire.
        memory.chargeLanded = true;
        if (Fighter* body = world.FindMutable(self)) {
            const Tick burns = TunedTicks(def, "early_ticks", 30) + static_cast<Tick>(GrownBy(def, shots) * Tuned(def.tuning, "early_later", 0.0f));
            body->action.startup = std::min(body->action.startup, body->phaseTick + burns);
            body->action.tracking = std::min(body->action.tracking, body->action.startup - (move->startup - move->tracking));
            Flash(def, world, *me, me->hitstop + me->action.startup - me->phaseTick - 1, shots, true);
        }
    }
    if (cannon && me->phase == Phase::Startup && !memory.chargeLanded) {
        const Tick white = static_cast<Tick>(Tuned(def.tuning, "white_from", 58.0f) * static_cast<float>(me->action.startup) / static_cast<float>(std::max(move->startup, 1)));
        const Tick ends = static_cast<Tick>(Tuned(def.tuning, "white_to", 112.0f) * static_cast<float>(me->action.startup) / static_cast<float>(std::max(move->startup, 1)));
        const Tick next = me->phaseTick + 1;                                                    // the step that comes: when it shows, it counts
        if (next < white) { state = "gensai_load"; memory.lastPosition.x = 0.0f; }
        else if (next <= ends) state = "gensai_white";
    }
    if (cannon && me->phase == Phase::Startup) {
        if (Fighter* body = world.FindMutable(self)) body->action.open = state == "gensai_white";       // the barrel comes up, and nothing is before his breast
        return foe && StillTracking(*me) ? Face(foe->position - me->position) : Command{};
    }
    const bool lies = (state == "gensai_misfire" && me->phase == Phase::Broken) || (state == "gensai_fire" && cannon);
    if (!lies) state.clear();
    if (!foe) { if (!lies) state.clear(); return Stand(*me); }

    CountPeace(memory, world, self, foe->id);
    const Vec2 offset = foe->position - me->position;
    GensaiLook g{def, memory, world, rng, *me, *foe, now, UnitOr(offset, me->facing), LengthOf(offset), 1, {}, 0, 0, {}, {}};
    if (Command c; GoesOn(g, c)) return c;
    if (!Ready(*me)) return {};
    // The big gun: from near by, so that there is time to come, and never at somebody whom a stack of stone keeps safe; round that he walks first.
    if (const MoveDef* gun = Listed(g, "move_gensai_cannon"); gun && now >= memory.timer) {
        const float farthest = now >= memory.timer + 180 ? gun->range - 0.5f : Tuned(def.tuning, "cannon_within", 6.0f);
        if (g.distance <= farthest && DotOf(me->facing, g.toward) >= kGensaiFront && !Sheltered(world.Props(), foe->position, g.toward * -1.0f, g.distance, self, gun->breaks)) {
            state = "gensai_load";
            memory.chargeLanded = false;
            return Begin(g, *gun, kSawCannon, 20);
        }
        // Somebody keeps the stone between them: a pot over it, and he stands and waits with the gun for whoever comes out.
        if (now >= memory.timer + TunedTicks(def, "cannon_waits", 300)) {
            for (const Hazard& hazard : world.Hazards()) if (hazard.def.owner == self && hazard.def.cause == "gensai_pot") return KeepOff(g);
            if (now >= memory.nextThink) {
                ThrowPot(g, me->position + g.toward * std::max(g.distance, PotClear(g)), true);
                memory.nextThink = now + TunedTicks(def, "hide_again", 240) / 2;
                return KeepOff(g);
            }
        }
        return g.distance > kGensaiArm ? Step(g, WalkTo(world, *me, foe->position)) : KeepOff(g);
    }
    return FightOnFoot(g, memory.timer - now, TunedTicks(def, "cannon_rest", 90));
}

}  // namespace

// DESIGN.md 4.1. Three lanes: 1 3 5, 1 3 4 or 2 3 5. Two: any but 1 2 and 4 5, which would leave a man in lane 1 or 5 nowhere to go.
std::vector<int> VolleyLanes(int lanes, Rng& rng) { return LanesHolding(lanes, -1, rng); }

std::vector<GunRow> GunRows(const BossDef& def, const BrainMemory& memory, const CombatWorld& world) {
    std::vector<GunRow> rows;
    const std::string& mechanic = MechanicNow(def, memory);
    const bool three = mechanic == "volley_rows";
    if ((!three && mechanic != "volley_count") || memory.step == 0 || memory.beat.every <= 0 || GunLanes(world).empty()) return rows;
    const VolleyRound round = RoundOf(def);
    const Tick gap = TunedTicks(def, "row_gap", 110), loads = round.ignite + round.volley + round.smoke;
    const std::vector<const PointDef*> racks = PointsNamed(world, "rack");
    for (int row = 0; row < (three ? kGunRows : 1); ++row) {
        GunRow one;
        one.silent = three && row < static_cast<int>(racks.size()) && !RackAt(world, racks[static_cast<std::size_t>(row)]->at);
        const Tick tick = RoundTick(memory, gap, row, world.Now()), begins = memory.beat.from + gap * row;
        const bool waits = tick >= 0 && tick <= round.ignite && !one.silent;                     // the lanes are lit and have not been fired
        one.lights = tick < 0 ? begins : world.Now() - tick + (waits ? 0 : memory.beat.every);
        one.fires = one.lights + round.ignite;
        one.calls = tick < loads ? 0 : std::min(3, 1 + (tick - loads) / std::max(round.count, 1));
        rows.push_back(one);
    }
    return rows;
}

}  // namespace hata

namespace hata::ai_detail {

std::vector<MechanicDef> MechanicsOfGensai() {
    std::vector<std::string> beat{"ignite_ticks", "thick_ticks", "volley_ticks", "smoke_ticks", "count_ticks",                  // of one round; count_ticks is one of the three counts
        "lane_damage", "lane_posture", "lane_block_scale", "late_posture", "late_ticks",                                       // late: what he suffers when he is caught in his own lane
        "lead_ticks", "sign_ticks", "wary_ticks", "rest_ticks", "push_rest",                                                   // before the first lanes of a phase; how long his arm is up when he has lanes lit; between two of his own blows
        "pistol_from", "pistol_to",                                                                                            // metres to the player
        "hide_metres", "hide_ticks", "hide_again", "hide_sooner", "pot_damage", "pot_posture"};                                // whoever stays so near to one place for so long gets a pot, the next one after hide_again, and each further one so much sooner
    std::vector<std::string> rows = beat;
    beat.push_back("rack_posture");
    rows.insert(rows.end(), {"row_gap", "empty_ticks", "runner_first", "runner_every", "rack_posture"});                       // empty_ticks: how long he looks up at the platform on the beat of a silent row
    return {
        {"volley_count", ThinkVolleyCount, {}, {}, {"move_gensai_ramrod_1", "move_gensai_push", "move_gensai_pistol"}, beat},  // one row, three lanes at a time
        {"volley_rows", ThinkVolleyRows, {}, {}, {"move_gensai_ramrod_1", "move_gensai_push", "move_gensai_pistol"}, rows},     // three rows, two lanes each; a broken rack silences one
        {"cannon_misfire", ThinkCannon, {}, {}, {"move_gensai_ramrod_1", "move_gensai_cannon"},                                // he shoves as well, if the phase has move_gensai_push
            {"white_from", "white_to", "misfire_posture", "misfire_damage", "misfire_broken_ticks",
             "powder_damage", "powder_most",                                                                                   // every shot that was fired adds a measure: what the next misfire costs him more, and at most
             "early_ticks", "early_later",                                                                                     // so soon it goes off when he is struck at before the white, and so much later with every shot that was fired
             "flash_ticks", "flash_metres", "flash_damage", "flash_posture",                                                   // the circle round him: how long it warns, how far it reaches, what it does
             "flash_measures", "flash_wider", "flash_harder", "flash_sooner", "cannon_hurry",                                  // for how many shots since the last misfire it grows, and by how many metres, health and ticks with each; ticks less between two
             "cannon_within", "cannon_pause", "cannon_waits", "hide_again", "pot_damage", "pot_posture",                       // metres to the player; ticks between two; how long he looks for a line before he throws a pot
             "cannon_rest", "wary_ticks", "push_rest"}}};                                                                      // between two of his own blows; after so long without a blow at his ramrod he uses the string
}

}  // namespace hata::ai_detail
