// Higaki and the banner of the field. Owner: package W4c. DESIGN.md 4.3 has the fight, the moves and the numbers, ARCHITECTURE.md 13.1 and 13.2 the names,
// and which rules stand already.
//
// The heart of him: he is worth fighting only where the banner is not his. First it is nobody's, and he runs from one end of the field to the other, three
// times and three times, through the player or through the banner. A run ends at the ring, or where it meets something: a spear that is braced, the horse, a cart,
// two of the men who stand up for the player. All of these leave him standing for long. Then he shoulders the banner and plants it where he likes, and in the
// circle round it he gives nothing away: he strikes one blow at a time, no parry makes him stagger, and behind each blow his spear is up again. Whoever stays outside for a moment draws him
// out of it for one string, and there he fights like anybody; then he goes back in. Three blows at the pole take it from him together with his balance, wherever he is at that moment. As long as nobody cuts it down each planting is
// wider than the last, his blows are harder and one more of his men gets up; and when it cannot grow any more it stays where it is. At last he puts it back, the men
// sit down, and there is only he, and his strings are one blow longer each time.
//
// Near the player his spear is always up, and whoever strikes at it is paid back at once, unless he has the pole on his shoulder: he takes that where he wants it. What is open is
// what is behind a blow, a run, a planting, a fall.
//
// Nobody waits this fight out. Whoever keeps away from him he runs at, in the later phases too, where a run bends after whoever runs from it; and there a braced spear only holds him
// up for a moment, and he stays at the one who held it. The horse stops him once. From then on he runs past it, and strikes over it with his spear, three times and then he has to get
// his breath back: whoever hides behind it is in a fight like any other. Through a cart he goes with his shoulder.
//
// The rules of the banner are in Banner.cpp: who wins it and how, who sits and who stands, the posture that he gets back in his circle. This file only says when.
//
// BrainMemory.mechanicState:
//   "higaki_charge"  from the first tick of a run to the end of its recovery; "higaki_turns" between two runs, and while he gets his breath back after the last
//   "higaki_halted"  braced, held up by men, run into the horse or a cart, out of breath behind three blows over the horse: now strike him
//   "higaki_carry"   the banner is on his shoulder; "higaki_planted" it stands and is his; "higaki_calls" nobody has cut it down, and one more man gets up;
//   "higaki_pole"    it has been cut down
//   "higaki_alone"   the last phase, all of it
//   ""               on foot in the first phase, and on his way to a banner that lies or stands somewhere
//
// What else he keeps in BrainMemory, beside bossPhase:
//   step          what he is at: one of HigakiAct; 0 = this phase has not begun yet
//   timer         the tick on which that is over at the latest
//   nextThink     the first tick on which he may begin a blow
//   count         the bits of HigakiNoted, and among them three small numbers: kHigakiRun (over the horse: his blows since he last got his breath back), kHigakiBlow, kHigakiGrown
//   thing         the place where he has planted it last: its number, from 1
//   lastPosition  where he was one tick ago, while he runs; chargeLanded: this run is over, and he recovers from it
//   beat          from: the last tick on which he still moved freely in a run; while his banner stands, the last one on which the player was in the circle, or he
//                 himself was at a blow outside of it
//   rest          the last tick on which the two have come to a blow, whoever struck and whatever became of it, or on which he set off after the player: the clock of HigakiHunts.
//                 A blow that has met nobody does not count: whoever runs round and round him makes him strike the air.
//
// Without "run" points he runs from ring to ring, without "plant" points he plants it at three places round the mound.
#include "AiShared.h"

namespace hata {
namespace {

using namespace ai_detail;

constexpr float kLanePast = 4.0f;               // metres by which both ends of the lane lie outside the ring
constexpr float kRingWithout = 11.5f, kPlantWithout = 7.0f;     // metres from the mound, for a map without the points
constexpr float kLaneAside = 1.5f;              // so far off its middle line he still runs on into the lane
constexpr float kRunRoom = 6.0f, kLittleRoom = 3.4f;            // metres to whom he runs at, at least; and when somebody does not let him get away
constexpr float kBetweenMen = 3.0f, kManAside = 0.9f;           // a row of men: so far behind each other at most, and off his line
constexpr float kBends = 0.0175f;               // radians for each tick of a run after somebody: a degree
constexpr Tick kHeldUpTicks = 4;                // held in place for so long: something is in the way that the core does not know
constexpr float kHeldUpShare = 0.5f;
constexpr float kHigakiFirstTime = 1.25f;       // DESIGN.md 4: how much slower a blow is when it is shown for the first time
constexpr float kHigakiFront = 0.8f;            // he turns first and strikes after
constexpr float kHigakiArm = 1.9f;              // metres to the player at which he stops walking
constexpr float kInHisWay = 2.5f;               // metres: whoever is so near when he has somewhere to go gets a blow for it
constexpr float kPoleArm = 1.5f;                // metres to the pole from which he can take it
constexpr float kPoleAhead = 0.6f;              // where he drives it in
constexpr float kOutOfHisCircle = 2.0f;         // metres beyond it: farther than that he does not go after anybody
constexpr float kAtTheEdge = 0.4f;              // so far over it is not outside yet
constexpr float kWaryFrom = 3.2f, kGuardsFrom = 4.2f;          // metres at which he raises his spear between two blows; in his circle
constexpr float kFromPole = 2.8f;               // metres: whoever is so near to the pole he shoves away from it rather than anything else
constexpr float kSpearOnHim = 0.9f;             // so exactly it points at him while he walks behind it
constexpr Tick kSpearUp = 5;                    // of a recovery in his circle: then his spear is up again
constexpr Tick kGoesOnAfter = 12;               // ticks of a recovery behind which the next blow of a string of the last phase begins
constexpr float kTight = 0.1f;                  // metres that he leaves between himself and the horse when he follows somebody round it: less than that one, or he would never have him
constexpr Tick kLosesPatience = 900;            // ticks without a blow between them, after which he runs in the first phase as he does later
constexpr float kStopsShort = 3.0f;             // metres from the middle of the horse at which he stops when there is no way past it
constexpr float kPastIt = 0.6f;                 // metres that he leaves between himself and the horse when he runs past it: his spear goes before him
constexpr Tick kTurnsFor = 50;                  // ... or when he has turned round, at most so long after
constexpr float kStaysAtHim = 3.6f;             // metres within which somebody still stands in it
constexpr Tick kShovesAgain = 240;              // while he carries the pole: he has somewhere to go
constexpr int kBlowsOnFoot = 1;                 // between two sets of runs

enum HigakiAct : int {
    kHigakiBegins, kToTheEnd, kHigakiRuns, kHigakiTurns, kOnFoot, kHigakiHalted,                    // the first phase; the last one is kOnFoot after kBringsBack
    kFetches, kHigakiCarries, kHigakiPlants, kStandsBy, kHigakiCalls, kHigakiFelled, kBringsBack, kPutsBack, kAtHim
};
enum HigakiNoted : int {
    kSawRun = 1, kSawCut = 2, kSawSweep = 4, kSawFall = 8, kSawShoulder = 16,                       // the blows he has shown
    kKnowsIt = 32,                              // he has run into something that did not give way: from now on he runs past it
    kHigakiRun = 64,                            // times the runs of this set, up to 3
    kHigakiBlow = 256,                          // times the blows on foot since the last set; later the blows that are left of a string; up to 7
    kHigakiGrown = 2048,                        // times the plantings in a row that nobody has cut down, up to 15
    kRunsPast = 32768                           // this run goes past the horse, and is over when he is beside whoever stands behind it
};
int Counted(int count, int unit, int most) { return count / unit % (most + 1); }
void SetCounted(int& count, int unit, int most, int to) { count += (std::clamp(to, 0, most) - Counted(count, unit, most)) * unit; }

struct HigakiLook {
    const BossDef& def;
    BrainMemory& memory;
    CombatWorld& world;
    Rng& rng;
    Fighter& me;
    const Fighter& foe;
    Tick now;
    Vec2 toward;                                // to the player
    float distance;
    Vec2 mound;
    std::vector<Vec2> ends;                     // of the lane; two of them
    float ring;                                 // metres from the mound at which a run is over

    std::string& State() const { return memory.mechanicState; }
    Tick Ticks(std::string_view name, float otherwise) const { return ToTicks(Tuned(def.tuning, name, otherwise)); }
    const FieldState* Banner() const { return world.Field(); }
    float Tempo() const { return std::max(def.phases[static_cast<std::size_t>(memory.bossPhase)].tempo, 0.1f); }
    bool Over() const { return now >= memory.timer; }
    bool Ready() const { return (me.phase == Phase::Idle || me.phase == Phase::Guard) && me.hitstop == 0; }
    int Runs() const { return Counted(memory.count, kHigakiRun, 3); }
    int Blows() const { return Counted(memory.count, kHigakiBlow, 7); }
    int Grown() const { return Counted(memory.count, kHigakiGrown, 15); }
    void Runs(int to) { SetCounted(memory.count, kHigakiRun, 3, to); }
    void Blows(int to) { SetCounted(memory.count, kHigakiBlow, 7, to); }
    void Grown(int to) { SetCounted(memory.count, kHigakiGrown, 15, to); }
    void Do(HigakiAct act, Tick ticks, const char* state) { memory.step = act; memory.timer = now + ticks; State() = state; }
    // In his circle, with the banner behind him.
    bool Sheltered() const { const FieldState* field = Banner(); return field && field->prop != 0 && field->owner == FieldOwner::Enemy && field->circle > 0.0f && LengthOf(me.position - field->at) <= field->circle; }
};

std::vector<Vec2> HigakiPoints(const CombatWorld& world, std::string_view id) {
    std::vector<const PointDef*> found;
    for (const PointDef& point : world.Points()) if (point.id == id) found.push_back(&point);
    std::stable_sort(found.begin(), found.end(), [](const PointDef* a, const PointDef* b) { return a->order < b->order; });
    std::vector<Vec2> places;
    for (const PointDef* point : found) places.push_back(point->at);
    return places;
}

HigakiLook LookOfHigaki(const BossDef& def, BrainMemory& memory, CombatWorld& world, Rng& rng, Fighter& me, const Fighter& foe) {
    HigakiLook h{def, memory, world, rng, me, foe, world.Now(), UnitOr(foe.position - me.position, me.facing), LengthOf(foe.position - me.position), {}, HigakiPoints(world, "run"), kRingWithout};
    if (const std::vector<Vec2> mounds = HigakiPoints(world, "banner"); !mounds.empty()) h.mound = mounds.front();
    if (h.ends.size() >= 2) { h.ends.resize(2); h.ring = std::max(LengthOf(h.ends[0] - h.mound) - kLanePast, kRunRoom); }
    else h.ends = {h.mound + Vec2{-kRingWithout, 0.0f}, h.mound + Vec2{kRingWithout, 0.0f}};
    return h;
}

const MoveDef* HigakiMove(const HigakiLook& h, std::string_view id) {
    const std::vector<std::string>& moves = h.def.phases[static_cast<std::size_t>(h.memory.bossPhase)].moves;
    return std::find(moves.begin(), moves.end(), id) != moves.end() ? MoveAt(h.me.def, FindMove(h.me.def, id)) : nullptr;
}

bool IsThingOfTheField(const Prop& prop) { return prop.def.kind == PropKind::Cover && prop.def.carrier == kNoFighter; }
// The horse or a cart, if it lies in somebody's way from here to there.
const Prop* LiesInTheWay(const HigakiLook& h, Vec2 from, Vec2 to, float room = 0.0f) {
    const Vec2 way = UnitOr(to - from, h.toward);
    for (const Prop& prop : h.world.Props()) {
        if (!IsThingOfTheField(prop)) continue;
        const Vec2 offset = prop.position - from;
        const float along = DotOf(offset, way);
        if (along > 0.0f && along < LengthOf(to - from) && std::fabs(CrossOf(way, offset)) < prop.def.radius + h.me.def.radius + room) return &prop;
    }
    return nullptr;
}
const Prop* StandsBetween(const HigakiLook& h) { return LiesInTheWay(h, h.me.position, h.foe.position); }

// The horse has held him up once, and that was the last time: a run at somebody who stands behind it goes past it, on the side on which there is more of him.
bool KnowsIt(const HigakiLook& h, const Prop& thing) { return thing.def.hits == 0 && (h.memory.count & kKnowsIt) != 0; }
bool HidesBehindTheHorse(const HigakiLook& h) { const Prop* thing = StandsBetween(h); return thing && KnowsIt(h, *thing); }

// ---- Walking and striking on foot ------------------------------------------------------------------------------------------------------

// Round whatever stands in the way: the core knows nothing of walls, but it knows the horse and the carts. With the player near him he goes backwards or
// sideways, his spear on him: there is nothing to be had by running after him.
Command HigakiGoes(const HigakiLook& h, Vec2 goal, float pace = 1.0f) {
    const Vec2 wish = goal - h.me.position;
    const float distance = LengthOf(wish);
    const Prop* between = StandsBetween(h);
    const bool wary = h.distance <= (between ? kInHisWay : h.Sheltered() ? kGuardsFrom : kWaryFrom);            // nobody strikes at him over the horse
    if (h.me.phase == Phase::Guard && !wary) return {CommandKind::ReleaseGuard, {}, {}};
    if (wary && (h.me.phase != Phase::Guard || distance < 0.1f || DotOf(h.me.facing, h.toward) < kSpearOnHim)) return {CommandKind::Guard, h.toward, {}};
    if (distance < 0.1f) return Face(h.toward);
    Vec2 way = UnitOr(wish, h.me.facing);
    for (const Prop& prop : h.world.Props()) {
        if (prop.def.kind != PropKind::Cover || prop.def.carrier != kNoFighter) continue;
        const Vec2 offset = prop.position - h.me.position;
        const float along = DotOf(offset, way), aside = CrossOf(way, offset), clear = prop.def.radius + h.me.def.radius + (&prop == between ? kTight : 0.4f);
        if (along <= 0.0f || along > std::min(distance, 2.5f) + prop.def.radius || std::fabs(aside) >= clear) continue;
        const Vec2 off = aside > 0.0f ? Vec2{way.y, -way.x} : Vec2{-way.y, way.x};
        way = UnitOr(way * 0.3f + off, way);
    }
    return Walk(way * pace);
}

float HigakiPace(const HigakiLook& h, int bit) { return (h.memory.count & bit) != 0 ? 1.0f : kHigakiFirstTime; }
Tick WholeString(const Fighter& me, const MoveDef& move) {
    const MoveDef* next = move.next.empty() ? nullptr : MoveAt(me.def, FindMove(me.def, move.next));
    return next ? move.startup + move.active + move.cancelFrom + Total(*next) : Total(move);
}
// His own copy of a string: while his banner stands each blow costs so much more for every planting that nobody has cut down, and in his circle a parry does not make
// him stagger: it costs him posture, as with everything that is `unbroken`.
void SetsString(HigakiLook& h, const MoveDef& move) {
    const FieldState* field = h.Banner();
    const bool his = field && field->prop != 0 && field->owner == FieldOwner::Enemy;
    const float harder = his ? static_cast<float>(h.Grown()) * Tuned(h.def.tuning, "circle_harder", 0.0f) : 0.0f;
    for (int at = FindMove(h.me.def, move.id), left = 3; at >= 0 && left > 0; --left) {
        MoveDef& mine = h.me.def.moves[static_cast<std::size_t>(at)];
        const MoveDef& plain = h.def.fighter.moves[static_cast<std::size_t>(at)];
        mine.damage = plain.damage + harder;
        mine.unbroken = plain.unbroken || h.Sheltered();
        at = mine.next.empty() ? -1 : FindMove(h.me.def, mine.next);
    }
}
Command HigakiStrikes(HigakiLook& h, const MoveDef& move, int bit, Vec2 at) {
    SetsString(h, move);
    Command command{CommandKind::Attack, move.tracking > 0 ? h.me.facing : at, move.id};
    command.slow = HigakiPace(h, bit);
    h.memory.count |= bit;
    const Tick rest = HidesBehindTheHorse(h) ? 0 : h.Ticks(h.Sheltered() ? "circle_rest" : "foot_rest", 26) + static_cast<int>(h.rng.Below(20));          // whoever hides gets no pause
    h.memory.nextThink = h.now + (h.Sheltered() ? static_cast<Tick>(static_cast<float>(move.startup) * command.slow) + move.active + kSpearUp : WholeString(h.me, move)) + static_cast<Tick>(static_cast<float>(rest) / h.Tempo());
    return command;
}

// Whom he strikes at: the player, or one of the men who fight for him, when the player is out of reach and that one is not.
const Fighter& HigakiFoe(const HigakiLook& h) {
    constexpr float kTurnsToMen = 3.6f;
    const Fighter* best = &h.foe;
    float nearest = h.distance;
    if (const FieldState* field = h.Banner(); field && h.distance > kTurnsToMen) for (const FighterId id : field->men) {
        const Fighter& man = *h.world.Find(id);
        if (man.team == h.me.team || !Alive(man)) continue;
        if (const float distance = LengthOf(man.position - h.me.position); distance < std::min(nearest, kTurnsToMen)) { best = &man; nearest = distance; }
    }
    return *best;
}
int FoesWithin(const HigakiLook& h, float metres) {
    int count = 0;
    for (const Fighter& f : h.world.Fighters()) count += f.team != h.me.team && Alive(f) && LengthOf(f.position - h.me.position) <= metres;
    return count;
}

// Where the player is so many ticks from now, if he walks on as he does. Whoever runs from him comes to the ring and runs along it: he is led round the mound, as far away
// from it as he goes, and not straight out of the field. Whoever pushes against the horse or a cart stays where he is.
Vec2 WillBe(const HigakiLook& h, Tick ticks) {
    if (h.foe.phase != Phase::Idle && h.foe.phase != Phase::Guard) return h.foe.position;
    if (const Prop* thing = LiesInTheWay(h, h.foe.position, h.foe.position + UnitOr(h.foe.desiredVelocity, {}) * 2.0f); thing && LengthOf(thing->position - h.foe.position) < thing->def.radius + h.foe.def.radius + 0.1f) return h.foe.position;
    const Vec2 out = h.foe.position - h.mound, drift = h.foe.desiredVelocity * (static_cast<float>(ticks) * kFixedDt), outward = UnitOr(out, h.toward);
    if (LengthOf(out) < kRunRoom) return h.foe.position + drift;
    const float farther = DotOf(drift, outward);
    return h.mound + UnitOr(out + drift - outward * farther, outward) * std::clamp(LengthOf(out) + farther, 0.0f, std::max(h.ring, LengthOf(out)));
}

// The blow that he is in: aims it and goes on with the string, whether the first one has met or not. In his circle there are no strings, and nothing is open
// behind a blow: his spear is up again after kSpearUp ticks. Returns whether there is nothing else to decide.
bool HigakiGoesOn(HigakiLook& h, Command& out) {
    const MoveDef* move = CurrentMove(h.me);
    const bool sheltered = h.Sheltered();
    if (const MoveDef* next = sheltered ? nullptr : NextInString(h.me)) {
        out = {CommandKind::Attack, next->tracking > 0 ? h.me.facing : h.toward, next->id};
        out.slow = h.me.action.startup > move->startup ? kHigakiFirstTime : 1.0f;
        return true;
    }
    if (h.me.phase == Phase::Startup && move && StillTracking(h.me)) {
        const Fighter& foe = HigakiFoe(h);
        out = Face(move->telegraph == Telegraph::Normal ? Lead(h.me, foe, h.me.action.startup - h.me.phaseTick) : foe.position - h.me.position);
        return true;
    }
    if (sheltered && h.me.phase == Phase::Recovery && move && Harmful(*move) && h.me.hitstop == 0 && RecoveryTick(h.me) >= kSpearUp) {
        EndSwing(h.world, h.me.id);
        out = {CommandKind::Guard, h.toward, {}};
        return true;
    }
    return !h.Ready();
}

// Chooses a blow against whoever is in reach, or returns false. Never the same one twice in a row, when there is another.
bool HigakiBlow(HigakiLook& h, Command& out) {
    if (h.now < h.memory.nextThink) return false;
    // He does not take his spear down from a blow that is on its way: he lets it ring, and pays it back.
    if (h.me.phase == Phase::Guard && (h.foe.phase == Phase::Startup || h.foe.phase == Phase::Active) && h.distance < kGuardsFrom) return false;
    const Fighter& foe = HigakiFoe(h);
    const Vec2 offset = foe.position - h.me.position, toward = UnitOr(offset, h.me.facing);
    const float distance = LengthOf(offset), front = DotOf(h.me.facing, toward);
    struct Way { std::string_view id; int bit, weight; };
    const bool guarded = foe.phase == Phase::Guard, crowd = FoesWithin(h, 3.2f) > 1, atPole = h.Sheltered() && LengthOf(foe.position - h.Banner()->at) < kFromPole;
    const Prop* barred = &foe == &h.foe ? StandsBetween(h) : nullptr;
    const Way ways[] = {{"move_higaki_cut_1", kSawCut, 4}, {"move_higaki_sweep", kSawSweep, crowd ? 8 : 3}, {"move_higaki_fall", kSawFall, 3}, {"move_higaki_shoulder", kSawShoulder, atPole ? 6 : guarded ? 3 : 2}};
    std::vector<std::pair<const MoveDef*, int>> usable;
    std::vector<int> weights;
    const MoveDef* last = MoveAt(h.me.def, h.me.action.moveIndex);
    if (last && last->id == "move_higaki_cut_2") last = MoveAt(h.me.def, FindMove(h.me.def, "move_higaki_cut_1"));
    for (const Way& way : ways) {
        const MoveDef* move = HigakiMove(h, way.id);
        if (!move || distance > ReachOf(*move, foe.def.radius) - (barred ? 0.0f : kReachMargin) || (front < kHigakiFront && move->arcDegrees < 180.0f)) continue;
        if (barred && (barred->def.hits == 0 ? move->lunge > 0.0f : move->breaks == 0)) continue;             // the horse lies on the ground: his spear goes over it, he does not. Through a cart only his shoulder goes
        if (Clashes(h.world, h.me, *move, HigakiPace(h, way.bit))) continue;
        usable.push_back({move, way.bit});
        weights.push_back(way.weight);
    }
    if (usable.size() > 1) for (std::size_t i = 0; i < usable.size(); ++i) if (usable[i].first == last) { usable.erase(usable.begin() + static_cast<std::ptrdiff_t>(i)); weights.erase(weights.begin() + static_cast<std::ptrdiff_t>(i)); break; }
    if (usable.empty()) return false;
    int all = 0;
    for (const int weight : weights) all += weight;
    int pick = static_cast<int>(h.rng.Below(static_cast<std::uint32_t>(all)));
    std::size_t chosen = 0;
    while (pick >= weights[chosen]) pick -= weights[chosen++];
    out = HigakiStrikes(h, *usable[chosen].first, usable[chosen].second, toward);
    return true;
}

// Outside of his circle and in the last phase a string goes on behind its last blow, as many blows as Blows() says. Whoever stays at him gets all of it, and only
// behind the last one he is open; whoever is out of his reach by then has ended it. A parry costs nothing, a dodge does. When somebody has got behind him he
// turns behind his spear, and goes on.
bool HigakiStringGoesOn(HigakiLook& h, Command& out) {
    const MoveDef* move = CurrentMove(h.me);
    if (h.Blows() == 0) return false;
    if (h.me.phase == Phase::Recovery) {
        if (!move || !move->next.empty() || !Harmful(*move) || h.me.hitstop > 0 || RecoveryTick(h.me) < kGoesOnAfter) return false;
        if (h.distance > kStaysAtHim) { h.Blows(0); return false; }
        EndSwing(h.world, h.me.id);
        h.memory.nextThink = h.now;
    }
    if (h.me.phase == Phase::Stagger || h.me.phase == Phase::Broken) h.Blows(0);
    if (!h.Ready() || h.Blows() == 0) return false;
    if (h.now - h.memory.nextThink > kTurnsFor) { h.Blows(0); return false; }                                    // he has lost him
    if (HigakiBlow(h, out)) h.Blows(h.Blows() - 1);
    else out = {CommandKind::Guard, h.toward, {}};
    return true;
}

// Between his blows he comes up to whoever he is at, and near him his spear is up: what is open is what is behind a blow, or behind a run.
Command HigakiCloses(const HigakiLook& h) {
    const Fighter& foe = HigakiFoe(h);
    const Vec2 toward = UnitOr(foe.position - h.me.position, h.me.facing);
    const float distance = LengthOf(foe.position - h.me.position);
    if (&foe == &h.foe && StandsBetween(h)) return HigakiGoes(h, foe.position);             // round it
    if (distance <= (h.Sheltered() ? kGuardsFrom : kWaryFrom)) {
        if (h.me.phase == Phase::Guard && distance > kHigakiArm && DotOf(h.me.facing, toward) > kSpearOnHim) return Walk(toward);          // step by step, behind it
        return {CommandKind::Guard, toward, {}};
    }
    if (h.me.phase == Phase::Guard) return {CommandKind::ReleaseGuard, {}, {}};
    return distance > kHigakiArm ? HigakiGoes(h, foe.position) : Face(toward);
}

// ---- The runs ------------------------------------------------------------------------------------------------------------------------

// Whether he runs to have the player, and not to and fro: in the later phases, and in the first one when they have not come to a blow for a quarter of a minute.
bool AfterHim(const HigakiLook& h) { return h.memory.bossPhase > 0 || h.now - h.memory.rest >= kLosesPatience; }

Vec2 PastIt(const HigakiLook& h, const Prop& thing, Vec2 there) {
    const Vec2 offset = thing.position - h.me.position;
    const float away = LengthOf(offset), clear = std::min((thing.def.radius + h.me.def.radius + kPastIt) / std::max(away, 0.1f), 0.95f);
    const Vec2 ahead = UnitOr(offset, h.toward), aside = CrossOf(ahead, there - h.me.position) >= 0.0f ? Vec2{-ahead.y, ahead.x} : Vec2{ahead.y, -ahead.x};
    return ahead * std::sqrt(1.0f - clear * clear) + aside * clear;
}

// What he runs through: the player; with the second run of a set the banner, which then has whoever stands there in its way.
Vec2 RunsThrough(const HigakiLook& h, Tick left) {
    const FieldState* field = h.Banner();
    const auto knownBefore = [&](Vec2 there) { const Prop* thing = LiesInTheWay(h, h.me.position, there, kPastIt); return thing && KnowsIt(h, *thing) ? thing : nullptr; };
    if (h.Runs() == 2 && field && field->prop != 0 && LengthOf(field->at - h.me.position) > kRunRoom && !knownBefore(field->at)) return UnitOr(field->at - h.me.position, h.me.facing);
    const MoveDef* move = HigakiMove(h, "move_higaki_charge");
    Vec2 there = h.foe.position;
    // The first run of a set goes to where the player is when he sets off: whoever walks behind the horse meanwhile has him run into it. With the third one he has seen where he runs to,
    // and later he hunts, and means to have him.
    const bool leads = AfterHim(h) || h.Runs() >= 3;
    if (move) for (int i = 0; i < (leads ? 3 : 1); ++i) there = WillBe(h, left + (leads ? RunTicks(*move, LengthOf(there - h.me.position)) : 0));
    if (const Prop* thing = knownBefore(there)) return PastIt(h, *thing, there);
    return UnitOr(there - h.me.position, h.me.facing);
}

// Where a run is over although it has met nothing: at the ring, or in the lane at its end.
bool HasCrossed(const HigakiLook& h) {
    const Vec2 out = h.me.position - h.mound;
    const float away = LengthOf(out);
    if (DotOf(h.me.facing, out) <= 0.0f) return false;
    for (const Vec2 end : h.ends) {
        const Vec2 lane = UnitOr(end - h.mound, {1.0f, 0.0f});
        if (DotOf(h.me.facing, lane) > 0.9f && DotOf(out, lane) > 0.0f && std::fabs(CrossOf(lane, out)) < kLaneAside) return away >= LengthOf(end - h.mound) - 0.3f;
    }
    return away >= h.ring;
}

void HaltHigaki(HigakiLook& h, Tick ticks, std::string_view cause) {
    h.world.Inflict(kNoFighter, h.me.id, 0.0f, 0.0f, cause, ticks);
    h.Do(kHigakiHalted, h.me.phase == Phase::Broken ? h.me.brokenTicks - h.me.phaseTick : ticks, "higaki_halted");
}

// Whom or what the last step has brought him up against.
enum class Met : std::uint8_t { Nothing, Somebody, Spear, Thing };
Met HasMetInRun(const HigakiLook& h) {
    for (const CombatEvent& e : h.world.Events()) {
        if (e.attacker != h.me.id || e.target != h.foe.id || e.moveId != "move_higaki_charge") continue;
        if (e.outcome == HitOutcome::Braced) return Met::Spear;
        if (e.outcome != HitOutcome::Dodged && e.outcome != HitOutcome::PerfectDodge) return Met::Somebody;
    }
    for (const WorldEvent& e : h.world.WorldEvents()) if (e.who == h.me.id && (e.kind == WorldEventKind::PropHit || e.kind == WorldEventKind::PropBroken) && e.id != "banner") return Met::Thing;
    return Met::Nothing;
}

// Two of the men of the field one behind the other: the first one falls, and he stands.
bool TheMenStopHim(HigakiLook& h, const MoveDef& move) {
    const FieldState* field = h.Banner();
    if (!field || field->owner != FieldOwner::Player) return false;
    const std::vector<FighterId> row = MenAhead(h.world, h.me, move.range + kBetweenMen, kManAside);
    if (row.size() < 2) return false;
    const Fighter& first = *h.world.Find(row.front());
    if (DotOf(first.position - h.me.position, h.me.facing) > move.range + first.def.radius + move.lunge / static_cast<float>(std::max(move.active, 1))) return false;
    h.world.Inflict(h.me.id, first.id, first.health, 0.0f, move.id);
    HaltHigaki(h, h.Ticks("stopped_ticks", 110), "higaki_stopped");
    return true;
}

Command BeginRun(HigakiLook& h) {
    const MoveDef* move = HigakiMove(h, "move_higaki_charge");
    if (!move) { h.Do(kOnFoot, 0, ""); return {}; }
    h.Runs(h.Runs() + 1);
    h.Do(kHigakiRuns, 0, "higaki_charge");
    h.memory.chargeLanded = false;
    h.memory.beat.from = h.now;
    h.memory.count &= ~kRunsPast;
    SetsString(h, *move);
    Command command{CommandKind::Attack, h.me.facing, move->id};
    command.slow = HigakiPace(h, kSawRun);
    h.memory.count |= kSawRun;
    return command;
}
void EndRun(HigakiLook& h, bool met) {
    const bool last = met || h.Runs() >= static_cast<int>(h.Ticks("runs", 3));             // whom he has met he stays with
    h.me.phase = Phase::Recovery;                                                         // his own body, as Gonzo does it with a spear that is stuck
    h.me.phaseTick = 0;
    h.me.desiredVelocity = {};
    h.memory.chargeLanded = true;
    if (met) h.Runs(0);
    const MoveDef& move = *CurrentMove(h.me);
    h.memory.timer = h.now + (last && !met ? h.Ticks("tired_ticks", 96) : last ? move.recovery : move.recovery + h.Ticks("run_gap", 40));
}

// What a cart does not do: nothing will ever break it.
bool RanIntoWhatStands(const HigakiLook& h) {
    for (const WorldEvent& e : h.world.WorldEvents()) {
        if (e.who != h.me.id || e.kind != WorldEventKind::PropHit || e.id == "banner") continue;
        const Prop* thing = h.world.FindProp(e.thing);
        if (thing && thing->def.hits == 0) return true;
    }
    return false;
}
// Behind a run that has brought him to somebody: he stays there and strikes, without getting his breath back.
void AtHimNow(HigakiLook& h) {
    h.Runs(0);
    h.Blows(0);
    h.memory.nextThink = h.now;
    if (h.memory.bossPhase == 1) h.Do(kAtHim, h.Ticks("stays_ticks", 300), "higaki_planted");
    else h.Do(kOnFoot, h.Ticks("foot_ticks", 300), h.memory.bossPhase == 0 ? "" : "higaki_alone");
}
// Somebody stood before the horse and has stepped aside: he knows it, and stops short of it.
bool BeforeTheHorse(const HigakiLook& h) { const Prop* thing = LiesInTheWay(h, h.me.position, h.me.position + h.me.facing * kStopsShort); return thing && KnowsIt(h, *thing); }
// He does not run on past somebody he has only run at to have him: whoever stood behind the horse, and in the later phases whoever he hunts.
bool IsBesideHim(const HigakiLook& h) {
    const bool past = (h.memory.count & kRunsPast) != 0;
    return (past || AfterHim(h)) && h.distance <= (past ? kRunRoom : kStaysAtHim) && DotOf(h.me.facing, h.toward) <= 0.0f;
}
void StaysBesideHim(HigakiLook& h) {
    EndSwing(h.world, h.me.id);
    AtHimNow(h);
}

// He runs after whoever keeps away from him, and somebody who runs round and round is never where he was going to be: so he bends his run after him, a little
// at a time. Not in the last metres: there a step aside gets anybody out of his way, as ever.
Vec2 Bent(const HigakiLook& h, float speed) {
    const Vec2 wish = UnitOr(WillBe(h, static_cast<Tick>(h.distance / speed)) - h.me.position, h.me.facing);
    if (DotOf(wish, h.me.facing) <= 0.0f || StandsBetween(h)) return h.me.facing;
    const float turn = std::clamp(CrossOf(h.me.facing, wish), -kBends, kBends);
    const Vec2 bent = UnitOr(h.me.facing + Vec2{-h.me.facing.y, h.me.facing.x} * turn, h.me.facing);
    return LiesInTheWay(h, h.me.position, h.me.position + bent * h.distance, kPastIt) ? h.me.facing : bent;                      // nor into the horse
}

Command InARun(HigakiLook& h) {
    const MoveDef* move = CurrentMove(h.me);
    const Met met = HasMetInRun(h);
    if (met == Met::Spear || met == Met::Thing) {
        if (met == Met::Thing && RanIntoWhatStands(h)) h.memory.count |= kKnowsIt;
        h.Runs(0);
        HaltHigaki(h, met == Met::Spear && h.memory.bossPhase > 0 ? h.Ticks("hunt_halt", 50) : h.Ticks("halt_ticks", 150), met == Met::Spear ? "higaki_braced" : "higaki_ran_into");
        return {};
    }
    if (h.me.phase == Phase::Startup && move) {
        h.memory.beat.from = h.now;
        if (!StillTracking(h.me)) return {};
        h.memory.count = HidesBehindTheHorse(h) ? h.memory.count | kRunsPast : h.memory.count & ~kRunsPast;
        return Face(RunsThrough(h, h.me.action.startup - h.me.phaseTick));
    }
    if (h.me.phase == Phase::Active && move) {
        if (TheMenStopHim(h, *move)) return {};
        const float expected = move->lunge / static_cast<float>(std::max(move->active, 1)), moved = DotOf(h.me.position - h.memory.lastPosition, h.me.facing);
        if (h.me.phaseTick == 0 || h.me.hitstop > 0 || moved >= expected * kHeldUpShare) h.memory.beat.from = h.now;
        h.memory.lastPosition = h.me.position;
        if (AfterHim(h) && h.distance > kRunRoom * 0.5f) h.me.facing = Bent(h, expected);
        if (met == Met::Somebody) EndRun(h, true);
        else if (IsBesideHim(h)) StaysBesideHim(h);
        else if (HasCrossed(h) || BeforeTheHorse(h) || h.now - h.memory.beat.from >= kHeldUpTicks) EndRun(h, false);
        return {};
    }
    if (h.me.phase == Phase::Recovery) {
        if (!h.memory.chargeLanded) EndRun(h, met == Met::Somebody);                       // it has run its whole length
        return {};
    }
    if (h.me.phase == Phase::Stagger || h.me.phase == Phase::Broken) {                      // his balance has gone before he began to run, or a boon has thrown him
        h.Runs(0);
        h.Do(kHigakiHalted, h.me.phase == Phase::Broken ? h.me.brokenTicks - h.me.phaseTick : h.me.staggerTicks - h.me.phaseTick, "higaki_halted");
        return {};
    }
    h.memory.step = kHigakiTurns;
    h.State() = "higaki_turns";
    return {};
}

// In the later phases he runs only at whoever he cannot get at: for hunt_ticks he has not come to a blow, because the player keeps away from him, or keeps the horse between them.
// Whoever hides from him makes him run into what he hides behind, and has to come out then to have something of it.
bool HigakiHunts(HigakiLook& h, Command& out) {
    const Tick since = h.now - h.memory.rest;
    if (since < h.Ticks("hunt_ticks", 300) || !h.Ready() || !HigakiMove(h, "move_higaki_charge")) return false;
    const Prop* thing = StandsBetween(h);
    // Whoever walks round and round before him, always just out of reach and too near for a run, gets a short one in the end.
    const bool follows = !thing && since >= 2 * h.Ticks("hunt_ticks", 300) && h.distance >= kInHisWay;
    if (h.distance < kRunRoom && !follows) return false;
    if (h.me.phase == Phase::Guard) { out = {CommandKind::ReleaseGuard, {}, {}}; return true; }
    if (DotOf(h.me.facing, h.toward) < 0.5f) { out = Face(h.toward); return true; }
    h.Runs(0);
    h.Blows(0);
    h.memory.nextThink = h.memory.rest = h.now;
    out = BeginRun(h);
    return true;
}

// Somebody sits behind the horse, and he is there: three blows over it without a pause, and then he has to get his breath back, as after three runs. That is what
// the one behind it has to come out for; whoever only sits there is struck, and whoever answers him is in a fight like any other.
Command HacksOverIt(HigakiLook& h) {
    Command command;
    if (h.Runs() >= static_cast<int>(h.Ticks("runs", 3))) {
        h.Runs(0);
        h.Blows(0);
        HaltHigaki(h, h.Ticks("breath_ticks", 90), "higaki_tired");
        return {};
    }
    if (HigakiHunts(h, command)) return command;                                            // round and round it, and never near enough
    if (!HigakiBlow(h, command)) return HigakiCloses(h);
    h.Runs(h.Runs() + 1);
    return command;
}

// To the end of the lane that is nearer to him, but not to the one beside which the player stands.
Vec2 EndToRunFrom(const HigakiLook& h) {
    const auto costs = [&](Vec2 end) { return LengthOf(end - h.me.position) + (LengthOf(end - h.foe.position) < kRunRoom + 2.0f ? 100.0f : 0.0f); };
    const Vec2 end = costs(h.ends[0]) <= costs(h.ends[1]) ? h.ends[0] : h.ends[1], lane = UnitOr(end - h.mound, {1.0f, 0.0f}), way = h.foe.position - end;
    // From the end of the lane there is no way to somebody who stands beside its mouth: the wall is between them. At him he runs from the mouth.
    const float ahead = LengthOf(end - h.mound) - h.ring, into = -DotOf(way, lane);
    return ahead > 0.0f && std::fabs(CrossOf(lane, way)) * ahead > kLaneAside * std::max(into, 0.1f) ? h.mound + lane * (h.ring - 1.0f) : end;
}

Command ThinkHigakiRuns(HigakiLook& h) {
    Command command;
    switch (h.memory.step) {
        case kHigakiBegins:
            h.Runs(0);
            h.Do(kToTheEnd, h.Ticks("walk_ticks", 260), "");
            [[fallthrough]];
        case kToTheEnd: {
            if (HigakiGoesOn(h, command)) return command;
            const Vec2 end = EndToRunFrom(h);
            const bool there = LengthOf(end - h.me.position) < 0.8f;
            if ((there && h.distance >= kRunRoom) || (h.Over() && h.distance >= kLittleRoom)) {
                if (DotOf(h.me.facing, h.toward) < 0.5f) return Face(h.toward);
                return BeginRun(h);
            }
            if (h.distance <= kInHisWay && HigakiBlow(h, command)) return command;                      // whoever keeps at him on the way
            if (h.Over()) {                                                                                      // and does not let him get away: he makes room
                if (h.distance < kInHisWay && h.now < h.memory.nextThink) return HigakiGoes(h, end);
                h.memory.timer = h.now + 60;
                return {CommandKind::Dodge, UnitOr(h.toward * -1.0f + UnitOr(h.mound - h.me.position, {}) * 0.6f, h.toward * -1.0f), {}};
            }
            return HigakiGoes(h, end);
        }
        case kHigakiRuns: return InARun(h);
        case kHigakiTurns: {
            if (!h.Ready()) return {};
            const bool more = h.Runs() < static_cast<int>(h.Ticks("runs", 3)) && h.Runs() > 0;
            if (!h.Over()) return more ? Face(h.toward) : Command{};                                             // out of breath he does not even look round
            if (more && h.distance >= kRunRoom) return BeginRun(h);
            h.Runs(0);
            h.Blows(0);
            h.Do(kOnFoot, h.Ticks("foot_ticks", 300), "");
            return {};
        }
        case kHigakiHalted:
            if (h.me.phase == Phase::Broken || h.me.phase == Phase::Stagger || !h.Over()) return {};
            h.Blows(0);
            h.Do(kOnFoot, h.Ticks("foot_ticks", 300), "");
            [[fallthrough]];
        default:
            if (HigakiGoesOn(h, command)) return command;
            // With the horse between them he does not go away to run again: it would hold him up no more, and he would never come to a blow.
            if (HidesBehindTheHorse(h)) return HacksOverIt(h);
            if (h.Blows() >= kBlowsOnFoot || h.Over()) { h.Runs(0); h.Do(kToTheEnd, h.Ticks("walk_ticks", 260), ""); return {}; }
            if (HigakiBlow(h, command)) { h.Blows(h.Blows() + 1); return command; }
            return HigakiCloses(h);
    }
}

// ---- The banner in his hands -----------------------------------------------------------------------------------------------------------

std::vector<Vec2> PlantingPlaces(const HigakiLook& h) {
    std::vector<Vec2> places = HigakiPoints(h.world, "plant");
    if (places.empty()) places = {h.mound + Vec2{kPlantWithout, 0.0f}, h.mound + Vec2{-kPlantWithout * 0.5f, kPlantWithout * 0.866f}, h.mound + Vec2{-kPlantWithout * 0.5f, -kPlantWithout * 0.866f}};
    return places;
}
// Any of them, but not the one where it stood last.
// The widest circle is the one that stays: it does not take in the horse, or somebody could sit behind it in there for ever. So the place that is farthest from it is
// kept for that one, and the one before does not go there.
void ChoosePlace(HigakiLook& h) {
    const std::vector<Vec2> places = PlantingPlaces(h);
    const Prop* horse = nullptr;
    for (const Prop& prop : h.world.Props()) if (IsThingOfTheField(prop) && prop.def.hits == 0) { horse = &prop; break; }
    int farthest = 0;
    if (horse) for (int i = 1; i < static_cast<int>(places.size()); ++i) if (LengthOf(places[static_cast<std::size_t>(i)] - horse->position) > LengthOf(places[static_cast<std::size_t>(farthest)] - horse->position)) farthest = i;
    const auto widest = [&](int grown) { return Tuned(h.def.tuning, "circle", 5.0f) + Tuned(h.def.tuning, "circle_step", 1.0f) * static_cast<float>(grown) >= Tuned(h.def.tuning, "circle_most", 8.0f); };
    std::vector<int> open;
    for (int i = 0; i < static_cast<int>(places.size()); ++i) if (i + 1 != h.memory.thing && !(horse && widest(h.Grown()) && i != farthest) && !(horse && !widest(h.Grown()) && widest(h.Grown() + 1) && i == farthest)) open.push_back(i + 1);
    h.memory.thing = open.empty() ? 1 : open[h.rng.Below(static_cast<std::uint32_t>(open.size()))];
}

// He takes it out of the ground, or up from it: from now on it is his, and so are as many men as have got up for him.
void Shoulder(HigakiLook& h, int men, bool his) {
    h.world.LiftField();
    h.world.GiveField(his ? FieldOwner::Enemy : FieldOwner::Nobody, men, false, h.me.id);
}
// Nobody has cut it down for so long that the circle cannot grow any more: now it stays where it is until somebody does, and all of his men are up.
bool AsFarAsItGoes(const HigakiLook& h) {
    return Tuned(h.def.tuning, "circle", 5.0f) + Tuned(h.def.tuning, "circle_step", 1.0f) * static_cast<float>(h.Grown()) >= Tuned(h.def.tuning, "circle_most", 8.0f);
}
int MenOfHis(const HigakiLook& h) {
    const int most = static_cast<int>(h.Ticks("men_most", 4));
    return AsFarAsItGoes(h) ? most : std::min(h.Grown(), most);
}

// On his way to the pole: whoever is only at his heels does not keep him from it, or he would never have it; whoever has stood before him for a second does.
bool BarsHisWay(const HigakiLook& h, Vec2 goal) { return h.distance <= kInHisWay && h.now - h.memory.nextThink > kTicksPerSecond && DotOf(UnitOr(goal - h.me.position, h.toward), h.toward) > kHigakiFront; }

// On his way with the pole. Whoever is at his heels gets the shoulder.
Command CarriesIt(HigakiLook& h, Vec2 goal, const char* move, bool& there) {
    Command command;
    there = false;
    if (HigakiGoesOn(h, command)) return command;
    if (LengthOf(goal - h.me.position) <= 0.5f + kPoleAhead) {
        there = true;
        return {CommandKind::Attack, UnitOr(goal - h.me.position, h.me.facing), move};
    }
    const MoveDef* shoulder = HigakiMove(h, "move_higaki_shoulder");
    if (shoulder && h.now >= h.memory.nextThink && h.distance <= ReachOf(*shoulder, h.foe.def.radius) - kReachMargin) {
        if (DotOf(h.me.facing, h.toward) < kHigakiFront) return h.me.phase == Phase::Guard ? Command{CommandKind::Guard, h.toward, {}} : Face(h.toward);        // behind his spear only a guard turns him
        if (!Clashes(h.world, h.me, *shoulder, HigakiPace(h, kSawShoulder))) {
            command = HigakiStrikes(h, *shoulder, kSawShoulder, h.toward);
            h.memory.nextThink = h.now + Total(*shoulder) + kShovesAgain;
            return command;
        }
    }
    return HigakiGoes(h, goal);
}

// A blow can take him past two phases, or end one in the middle of a run: that is over then.
bool InHisRun(const HigakiLook& h) { const MoveDef* move = CurrentMove(h.me); return move && move->telegraph == Telegraph::Charge; }
bool PlantLands(const HigakiLook& h) { const MoveDef* move = CurrentMove(h.me); return move && move->id == "move_higaki_plant" && h.me.phase == Phase::Active; }
Vec2 PoleBefore(const HigakiLook& h) { return h.me.position + h.me.facing * kPoleAhead; }

// Blows in a string outside of his circle: one more for every planting that nobody has cut down.
int LongOutside(const HigakiLook& h) { return std::min(h.Grown() + 1, static_cast<int>(h.Ticks("string_most", 4))); }

Command ThinkHigakiCarries(HigakiLook& h) {
    const FieldState* field = h.Banner();
    Command command;
    if (!field) return HigakiGoesOn(h, command) || HigakiBlow(h, command) ? command : HigakiCloses(h);
    // Cut down: whatever he was at, he stands there and calls his men.
    const bool stood = h.memory.step == kStandsBy || h.memory.step == kHigakiCalls || h.memory.step == kAtHim || (h.memory.step == kFetches && h.State() == "higaki_planted");
    if (stood && field->prop == 0 && !field->carried) {
        h.Grown(0);
        const Tick ticks = h.Ticks("fall_ticks", 60);
        h.world.Inflict(kNoFighter, h.me.id, 0.0f, Tuned(h.def.tuning, "fall_posture", 60.0f), "higaki_pole", ticks);
        h.Do(kHigakiFelled, h.me.phase == Phase::Broken ? h.me.brokenTicks - h.me.phaseTick : ticks, "higaki_pole");
        return {};
    }
    // Behind a raised guard nobody gets his posture back (Regenerate in Combat.cpp), and in his circle his spear is always up: without this the circle would give him next to nothing.
    if (h.Sheltered() && h.me.phase == Phase::Guard) h.me.posture = std::max(0.0f, h.me.posture - field->regen / static_cast<float>(kTicksPerSecond));
    // Under a banner that nobody has touched for so long he even has his wounds bound: nobody wears him down in there, however long he takes. Never beyond what he came
    // into this phase with.
    if (AsFarAsItGoes(h) && h.Sheltered() && LengthOf(h.foe.position - field->at) <= field->circle) {
        const float full = h.me.def.maxHealth * h.def.phases[static_cast<std::size_t>(h.memory.bossPhase)].healthBelow;
        h.me.health = std::max(h.me.health, std::min(full, h.me.health + Tuned(h.def.tuning, "widest_heals", 0.0f) / static_cast<float>(kTicksPerSecond)));
    }
    switch (h.memory.step) {
        case kHigakiBegins:
            h.Grown(0);
            h.Blows(0);
            if (InHisRun(h)) EndSwing(h.world, h.me.id);
            h.Do(kFetches, 0, "");
            [[fallthrough]];
        case kFetches:
            if (HigakiGoesOn(h, command)) return command;
            if (LengthOf(field->at - h.me.position) > kPoleArm) return BarsHisWay(h, field->at) && HigakiBlow(h, command) ? command : HigakiGoes(h, field->at);
            Shoulder(h, MenOfHis(h), true);
            ChoosePlace(h);
            h.Do(kHigakiCarries, 0, "higaki_carry");
            return {};
        case kHigakiCarries: {
            const std::vector<Vec2> places = PlantingPlaces(h);
            bool there = false;
            command = CarriesIt(h, places[static_cast<std::size_t>(std::clamp(h.memory.thing, 1, static_cast<int>(places.size())) - 1)], "move_higaki_plant", there);
            if (there) h.memory.step = kHigakiPlants;
            return command;
        }
        case kHigakiPlants:
            if (PlantLands(h)) {
                const float circle = std::min(Tuned(h.def.tuning, "circle", 5.0f) + Tuned(h.def.tuning, "circle_step", 1.0f) * static_cast<float>(h.Grown()), Tuned(h.def.tuning, "circle_most", 8.0f));
                h.world.PlantField(PoleBefore(h), 3, circle, Tuned(h.def.tuning, "circle_regen", 28.0f));
                h.Do(kStandsBy, h.Ticks("stands_ticks", 480), "higaki_planted");
                h.memory.beat.from = h.now;
                return {};
            }
            if (h.Ready()) h.memory.step = kHigakiCarries;                                  // he has been struck out of it: once more
            return {};
        case kAtHim:                                                                        // wherever that is; and then back to his banner. In his circle he is there
            h.memory.beat.from = h.now;
            if (HigakiStringGoesOn(h, command) || HigakiGoesOn(h, command)) return command;
            if (HidesBehindTheHorse(h)) return HacksOverIt(h);
            if (h.Over() || (h.Ready() && h.Sheltered())) { h.Do(kStandsBy, 0, "higaki_planted"); return {}; }
            if (HigakiHunts(h, command)) return command;
            if (!HigakiBlow(h, command)) return HigakiCloses(h);
            h.Blows(LongOutside(h) - 1);
            return command;
        case kStandsBy: {
            if (CurrentMove(h.me) && !h.Sheltered()) h.memory.beat.from = h.now;            // one string out there, and he goes back: he does not stay away from his banner
            if (HigakiStringGoesOn(h, command) || HigakiGoesOn(h, command)) return command;
            if (h.Over() && !AsFarAsItGoes(h)) {                                            // nobody has cut it down: it goes farther, and one more man with it
                h.Grown(h.Grown() + 1);
                h.world.GiveField(FieldOwner::Enemy, MenOfHis(h), false, h.me.id);
                h.Do(kHigakiCalls, CombatWorld::kRiseTicks, "higaki_calls");
                return {};
            }
            const float out = LengthOf(h.foe.position - field->at), mine = LengthOf(h.me.position - field->at);
            if (out <= field->circle + kAtTheEdge) h.memory.beat.from = h.now;
            if (HigakiHunts(h, command)) return command;
            // Whoever steps over the edge for a moment does not draw him over it. Whoever stays out there does, unless he goes too far away.
            const bool drawn = h.now - h.memory.beat.from >= h.Ticks("lure_ticks", 90) && out <= field->circle + kOutOfHisCircle + kHigakiArm;
            if (!drawn && mine > field->circle) return HigakiGoes(h, field->at);             // a shove has carried him over it: back in first
            if (HigakiBlow(h, command)) {
                h.Blows(h.Sheltered() ? 0 : LongOutside(h) - 1);
                return command;
            }
            if (!drawn && out > field->circle + kAtTheEdge) {
                const Vec2 before = field->at + UnitOr(h.foe.position - field->at, h.toward) * std::max(field->circle - 1.0f, 1.4f);
                return LengthOf(before - h.me.position) > 0.5f ? HigakiGoes(h, before) : HigakiGoes(h, h.me.position);
            }
            if (!drawn && mine > field->circle - kAtTheEdge) return HigakiGoes(h, field->at);
            return HigakiCloses(h);
        }
        case kHigakiCalls:
            if (!h.Over()) return h.Ready() ? Command{CommandKind::Guard, h.toward, {}} : Command{};
            h.Do(kFetches, 0, "higaki_planted");
            return {};
        case kHigakiRuns: return InARun(h);
        case kHigakiHalted: case kHigakiTurns:                                              // behind a run, on which he has left his banner alone
            if (h.me.phase == Phase::Broken || h.me.phase == Phase::Stagger || !h.Over()) return {};
            if (h.memory.step == kHigakiHalted && h.State() == "higaki_halted") AtHimNow(h);                                     // the spear has held him up, not driven him off
            else h.Do(kStandsBy, 0, "higaki_planted");                                      // it stands still: then it goes farther now. Or somebody has cut it down
            return {};
        default:                                                                            // kHigakiFelled
            if (h.me.phase == Phase::Broken || h.me.phase == Phase::Stagger || !h.Over()) return {};
            h.Do(kFetches, 0, "");
            return {};
    }
}

// ---- Alone -----------------------------------------------------------------------------------------------------------------------------

// The men sit from the first tick on, and nobody can win the banner any more. He carries it back to the mound, unless it stands there still, and then fights.
Command ThinkHigakiWatched(HigakiLook& h) {
    const FieldState* field = h.Banner();
    Command command;
    if (h.memory.step != kHigakiRuns && h.memory.step != kHigakiHalted) h.State() = "higaki_alone";
    switch (h.memory.step) {
        case kHigakiBegins:
            h.State() = "higaki_alone";
            if (field) h.world.GiveField(FieldOwner::Nobody, 0, false, h.me.id);
            h.Grown(0);
            h.Blows(0);
            if (InHisRun(h)) EndSwing(h.world, h.me.id);
            h.memory.step = !field || (field->prop != 0 && field->circle <= 0.0f) ? kOnFoot : field->carried ? kPutsBack : kBringsBack;
            return HigakiGoesOn(h, command) ? command : Command{};
        case kBringsBack:
            if (HigakiGoesOn(h, command)) return command;
            if (LengthOf(field->at - h.me.position) > kPoleArm) return BarsHisWay(h, field->at) && HigakiBlow(h, command) ? command : HigakiGoes(h, field->at);
            h.world.LiftField();
            h.memory.step = kPutsBack;
            return {};
        case kPutsBack: {
            if (PlantLands(h)) { h.world.PlantField(h.mound, 0); h.memory.step = kOnFoot; return {}; }
            bool there = false;
            return CarriesIt(h, h.mound, "move_higaki_plant", there);
        }
        case kHigakiRuns: return InARun(h);
        case kHigakiHalted: case kHigakiTurns:
            if (h.me.phase == Phase::Broken || h.me.phase == Phase::Stagger || !h.Over()) return {};
            AtHimNow(h);
            [[fallthrough]];
        default: {
            // Nobody helps him and nothing stops him: his strings grow, one blow longer each time.
            if (HigakiStringGoesOn(h, command) || HigakiGoesOn(h, command)) return command;
            if (HidesBehindTheHorse(h)) return HacksOverIt(h);
            if (HigakiHunts(h, command)) return command;
            if (HigakiBlow(h, command)) {
                h.Blows(std::min(h.Grown() + 1, static_cast<int>(h.Ticks("string_most", 4)) - 1));
                h.Grown(h.Grown() + 1);
                return command;
            }
            return HigakiCloses(h);
        }
    }
}

template <Command (*Think)(HigakiLook&)>
Command ThinkHigaki(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng) {
    Fighter* me = world.FindMutable(self);
    if (!me || !Alive(*me)) { memory.mechanicState.clear(); return {}; }
    const Fighter* foe = LivingFoe(world, *me, target);
    if (!foe) { memory.mechanicState.clear(); return Stand(*me); }
    HigakiLook h = LookOfHigaki(def, memory, world, rng, *me, *foe);
    // A blow on his raised spear he pays back at once, without his usual pause. Not with the pole on his shoulder, in either phase: one could make him shove again
    // and again, and he would never get to where he wants to have it.
    if (memory.step != kHigakiCarries && memory.step != kPutsBack) for (const CombatEvent& e : world.Events()) if (e.target == self && e.attacker == foe->id && e.outcome == HitOutcome::Blocked) memory.nextThink = std::min(memory.nextThink, h.now);
    // The clock of his patience.
    if (memory.step == kHigakiBegins) memory.rest = h.now;
    for (const CombatEvent& e : world.Events()) if (((e.attacker == self && e.target == foe->id) || (e.attacker == foe->id && e.target == self)) && e.outcome != HitOutcome::Miss) memory.rest = h.now;
    return Think(h);
}

}  // namespace

namespace ai_detail {

std::vector<MechanicDef> MechanicsOfHigaki() {
    const std::vector<std::string> onFoot{
        "foot_rest"};                                                   // ticks after a blow before the next one, and up to 20 more
    const std::string hunts = "hunt_ticks";                             // so long without coming to a blow: then he runs at whoever keeps away from him, or hides
    const std::string breath = "breath_ticks";                          // how long he stands after three blows over the horse
    std::vector<std::string> runs{
        "runs",                                                         // in a set
        "run_gap",                                                      // ticks between two of them
        "halt_ticks", "stopped_ticks", "tired_ticks",                   // how long he stands: braced or run into something; held up by the men; after the last run
        hunts, breath,
        "walk_ticks", "foot_ticks"};                                    // so long at most he walks to the end of the lane; so long at most he fights on foot between two sets
    std::vector<std::string> carries{
        "circle", "circle_step", "circle_most",                         // metres round his banner, so many more each time that nobody has cut it down, at most
        "circle_regen",                                                 // posture that he gets back in a second in there
        "fall_posture", "fall_ticks",                                   // what it costs him when it is cut down
        "men_most",                                                     // so many of them fight for him at last
        "stands_ticks",                                                 // so long it stands without being cut down before its circle grows and one more man gets up
        "hunt_halt",                                                    // instead of halt_ticks for a run that is braced now
        "stays_ticks",                                                  // so long he stays after somebody he has run at, before he goes back to his banner
        "circle_rest",                                                  // instead of foot_rest while he is in his circle
        "lure_ticks",                                                   // so long somebody has to stay outside of it before he comes out after him
        hunts, breath, "runs",
        "widest_heals",                                                 // health that he gets back in a second in there, once it cannot grow any more
        "string_most",                                                  // blows in a string at last, when he has been drawn out of it: one more for every planting that nobody has cut down
        "circle_harder"};                                               // so much more health each of his blows costs while it stands, for every planting that nobody has cut down
    std::vector<std::string> watched{
        hunts, breath, "runs",
        "hunt_halt",
        "string_most"};                                                 // blows in a string at last; the first one has two, and each has one more than the one before
    for (std::vector<std::string>* names : {&runs, &carries, &watched}) names->insert(names->end(), onFoot.begin(), onFoot.end());
    return {
        {"higaki_runs", ThinkHigaki<ThinkHigakiRuns>, {BossRole::Charge}, {}, {"move_higaki_charge", "move_higaki_cut_1", "move_higaki_sweep"}, runs},
        {"higaki_carries", ThinkHigaki<ThinkHigakiCarries>, {}, {}, {"move_higaki_plant", "move_higaki_cut_1", "move_higaki_sweep", "move_higaki_shoulder"}, carries},
        {"higaki_watched", ThinkHigaki<ThinkHigakiWatched>, {}, {}, {"move_higaki_plant", "move_higaki_cut_1", "move_higaki_sweep", "move_higaki_fall", "move_higaki_shoulder"}, watched}};
}

}  // namespace ai_detail
}  // namespace hata
