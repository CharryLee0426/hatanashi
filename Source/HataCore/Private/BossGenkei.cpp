// 黑汐严景, the last boss. Owner: package W4d. DESIGN.md 4.4 has the numbers and what the right answer to each part is, ARCHITECTURE.md 14.1 every name that is used here, and
// GenkeiGround.h what he stands on.
//
// The heart of him: five questions. In each part he holds one of the answers that the player has learned, and whoever goes on giving that one is paid back for it. First it is the spear on the
// ground: he does not move, and what comes at him from the front comes back. Then the parry: the third blow with one key. Then a banner of his own, in whose circle he gives nothing away. Then
// orders, against which there is an order each. At last nothing at all, one sword, and four questions in a row that want four different answers.
//
// Where he is open is always the same kind of moment: something of his has come to its end. Behind the brace, behind the third thrust, behind a run that a spear has met; behind the fourth cut;
// when his banner lies there; when his order has been beaten, and for less long when it has come to nothing by itself; behind each right answer in the last part, and for long behind four. Between
// these he strikes, or he is out of reach, or his guard is up. In the second part his guard is that he reads. Where his guard is up he turns so quickly that nobody gets behind him: in his
// circle, and wherever he gives orders.
//
// Each part has an answer that needs none of what is new in it. Round his side while he braces, and a pillar for his spear to run into; to strike only behind the fourth cut; to stay out of the
// circle, once his men lie there, until he comes; a pillar against a volley, a braced spear against a run, a heavy cut against a bundle, or to wait until they are tired of holding it. What
// nobody does anything about grows: the circle, and the health with which his men get up; the volley has a second one behind it, and the next order comes sooner. It never strikes harder. An
// order that nobody has answered is owed, and so is one that has been met with the wrong order: a slow answer pays for one of those first, and only when nothing is owed it opens him. That is why
// a pillar is an answer to one of the three orders and none to all of them, and why no single order of the player's is either. See OrderIsOver. Whoever has no order left is not left with nothing
// to do: a slow answer by his own hand, when nothing is owed, brings him one back; and whoever has beaten two gets him to come himself.
//
// BrainMemory.mechanicState:
//   "genkei_brace"   the spear is on the ground (AnnounceCounter says so, on the tick on which he raises the stance); "genkei_open" he has taken it up again and is open, also behind the
//                    third thrust and behind a run that has been braced; "genkei_charge" from the first tick of a run to the end of its recovery; "genkei_stuck" his spear is in a pillar
//   "genkei_draw"    the second part begins: he lays the spear down and draws; "genkei_reads" two blows with one key have been struck, and he waits for the third; "genkei_read" it has been
//                    parried, and this is his own
//   "genkei_men"     summon.state, for one tick at the beginning of the third part, or of the fourth if the third has been skipped: his two attendants come in, once; "genkei_banner" the black
//                    banner stands; "genkei_calls" whoever lies there gets up, in both parts; "genkei_pole" it has been cut down or met
//   "genkei_order_volley", "genkei_order_charge", "genkei_order_shield"  an order, from the first tick on which he raises his arm until it has come to an end; "genkei_beaten" the player has
//                    beaten it, or it has come to nothing; "genkei_flank" he sends his men round the pillar: for a moment before the volley, or
//                    from the middle of one until it has come to an end, when he sees only then that the player stands where he stood
//   "genkei_alone"   the last part: he puts everything away, and between two strings; "genkei_five_cut", "genkei_five_fall", "genkei_five_sweep", "genkei_five_seize" the four questions;
//                    "genkei_answered" all four right; "genkei_asks" he asks one himself, once
//   ""               whatever lies between
//
// What else he keeps in BrainMemory, beside bossPhase and phaseSince:
//   step          what he is at: one of GenkeiAct; 0 = this part has not begun yet
//   timer         the tick on which that is over at the latest
//   nextThink     the first tick on which he may begin a blow, an order, a string
//   count         the bits of GenkeiNoted, and among them five small numbers
//   beat          from: the tick on which his banner has been planted, or has fallen; the first tick of his order; that of a string of questions. every: the order that is under way, an OrderKind
//   thing         third part: the place where he plants, its number from 1; fourth: the pillar behind which the player has waited for the last volley; fifth: the order of the questions,
//                 two bits for each
//   rest          the tick on which he has last leapt after somebody
//   heard         third part: the last tick on which the player was in his circle or one of his men stood; fourth: the tick on which those whom he has called are up
//   lastPosition  third part: the place to which he goes
//
// He knows the room by its marks: "plant", "window", "pillar" (Cover). Without them he plants where he stands, his gunners stand behind him, and nothing holds his spear.
#include "GenkeiGround.h"

namespace hata::ai_detail {
namespace {

constexpr float kGenkeiFirstTime = 1.25f;       // DESIGN.md 4: how much slower a blow is when it is shown for the first time
constexpr float kGenkeiFront = 0.85f;           // he turns first and strikes after
constexpr float kGenkeiFaces = 0.97f;           // the same for what does not turn with him any more once it has begun: the banner, an order
constexpr float kGenkeiArm = 1.9f;              // metres to the player at which he stops walking
constexpr float kGenkeiNear = 3.2f;             // whoever is so near has his guard before him, where he has one
constexpr float kLeavesRoom = 3.6f;             // so near he hops back before something new
constexpr float kLeapsFrom = 4.2f;              // whoever is farther away than this he leaps after ...
constexpr Tick kLeapsAgain = 100;               // ... no more often than that
constexpr float kFarFromSpear = 4.6f;           // metres from which he runs at somebody rather than waiting for him
constexpr float kNearSpear = 2.4f;              // nearer than this he never runs, he thrusts
constexpr Tick kBracesAfter = 14;               // from the end of his recovery until the spear is on the ground again
constexpr Tick kCutsAfterHim = 240;             // so long he has not got near enough to cut: whoever only runs from him is cut at from farther away ...
constexpr float kCutsFarther = 3.0f;            // ... by so many metres
constexpr Tick kGivesUpAim = 70;                // he does not get near enough for a thrust: he braces, or he runs
constexpr Tick kDrawsFor = 44;                  // the spear laid down, the sword drawn
constexpr Tick kReadsFor = 80;                  // between two strings of the second part, and up to 20 more
constexpr Tick kStringRest = 40;                // the same in the later parts
constexpr Tick kAnswersParry = 40;              // after a parry; then the moment has gone
constexpr float kInHisShade = 0.4f;             // metres inside the edge of his circle at which he stops
constexpr Tick kShutsAfter = 5;                 // in his circle he strikes twice, and his guard is up again after so many ticks of the recovery
constexpr Tick kCircleRest = 110, kCircleSooner = 20;       // from there to the next, and up to 20 more; sooner by so much each time the circle has grown: the first one hardly hurts, it shows
constexpr float kPoleFar = 0.6f;                // where he drives it in, before him
constexpr Tick kGoesFor = 240;                  // to the place where he plants, at most
constexpr float kNotNearTheirs = 5.5f;          // metres from the banner of the player: there his own is worth nothing
constexpr int kGenkeiGrowsMost = 4;             // so many times anything grows that nobody answers
constexpr Tick kCallsFor = 40;                  // the names: as long as somebody needs to get up
constexpr float kOrdersFrom = 5.2f;             // metres to the player at which he gives an order; nearer than that he makes room first, twice at most
constexpr float kOrdersTo = 6.5f;               // ... and from farther away than this he comes up first
constexpr Tick kComesFor = 150;                 // at most so long
constexpr Tick kComesHimself = 300;             // so long at most he tries to get at somebody with his own sword, before he gives the next order
constexpr Tick kOrderRest = 74, kOrderSooner = 14, kOrderLeast = 24;            // between two orders; sooner by so much each time nobody has beaten one
constexpr Tick kLaneFinal = 26;                 // the last ticks of a volley, in which its lanes do not follow him any more
constexpr float kLaneBeside = 1.6f;             // metres to either side of him where the other two are aimed
constexpr Tick kSecondWarn = 54;                // the second volley, once orders have gone unbeaten
constexpr int kSecondFrom = 2;                  // so many of them
constexpr Tick kMenNeed = 34;                   // after an order until they are at it, at the latest
constexpr Tick kRoundFor = 300;                 // so long they go round a pillar
constexpr Tick kFlankFor = 30;                  // the sign for it
constexpr Tick kLiesAsLong = 36000;             // his men do not die: he remembers their names. See KeepsThem
constexpr Tick kPutsAwayFor = 70;               // the last part: banner, orders, men
constexpr float kAsksFrom = 1.5f;               // metres at which a string of questions begins: all four reach that far
constexpr Tick kAsksAnyway = 150;               // if he has not got so near by then, three of the four have to be enough ...
constexpr float kAsksFar = 2.4f;                // ... from here
constexpr Tick kAloneRest = 34;                 // between two strings, and up to 20 more
constexpr int kFour = 4;

enum GenkeiAct : int {
    kGenkeiBegins, kGenkeiHops, kGenkeiWaits, kGenkeiStrikes, kGenkeiOpen,
    kGenkeiBraces, kGenkeiAims,                                                         // the first part
    kGenkeiDraws, kGenkeiAnswers,                                                       // the second
    kGenkeiToPole, kGenkeiPlants, kGenkeiInCircle, kGenkeiFelled,                       // the third
    kGenkeiSends, kGenkeiOrders, kGenkeiOrderRuns,                                      // the fourth
    kGenkeiPutsAway, kGenkeiFour, kGenkeiAsks                                           // the fifth
};
enum GenkeiNoted : int {
    kSawThrusts = 1, kSawTheRun = 2, kSawTheCuts = 4, kSawTheAnswer = 8, kSawVolley = 16, kSawRush = 32, kSawShields = 64, kSawTheFour = 128,       // what he has shown
    kHasAsked = 256,
    kOrderHurt = 512, kOrderMet = 1024, kOrderHid = 2048,                               // this order: it has struck him; he has braced against it, or beaten down a guard behind a bundle; he has waited behind a pillar
    kIsDrawn = 512,                                                                     // the third part: somebody outside has drawn him out, for one string
    kOrderAgain = 4096,                                                                 // the second volley has been lit
    kFiveHurt = 512, kFiveMet = 1024, kFiveDodged = 2048, kFiveJudged = 4096,           // the last part, this question: it has struck him; he has met it; he has dodged; it is over and counted
    kHasSent = 1073741824,                                                              // his men are on their way round the pillar, and this is the volley for it
    kCameHimself = 536870912,                                                           // the fourth part: he has cut himself since the last order
    kGenkeiGrown = 8192,                                                                // times what has gone unanswered in a row, up to 7
    kGenkeiQuestion = 65536,                                                            // times the questions of this string that have been put, up to 7
    kGenkeiBeaten = 65536,                                                              // the fourth part: times his orders that have been beaten, up to 7
    kGenkeiRight = 524288,                                                              // times those that have been answered, up to 7
    kGenkeiHopped = 4194304,                                                            // times the hops in a row, up to 3
    kGenkeiBefore = 16777216,                                                           // times the last order, up to 3
    kGenkeiHides = 67108864                                                             // times the volleys that he has waited for behind the pillar `thing`, up to 7
};

struct GenkeiLook {
    const BossDef& def;
    BrainMemory& memory;
    CombatWorld& world;
    Rng& rng;
    Fighter& me;
    const Fighter& foe;
    Tick now;
    Vec2 toward;                                // to the player
    float distance;

    std::string& State() const { return memory.mechanicState; }
    float Number(std::string_view name, float otherwise) const { return Tuned(def.tuning, name, otherwise); }
    Tick Ticks(std::string_view name, float otherwise) const { return ToTicks(Number(name, otherwise)); }
    float Tempo() const { return std::max(def.phases[static_cast<std::size_t>(memory.bossPhase)].tempo, 0.1f); }
    bool Over() const { return now >= memory.timer; }
    bool Ready() const { return (me.phase == Phase::Idle || me.phase == Phase::Guard) && me.hitstop == 0; }
    bool Learning() const { return Learns(memory, now, Ticks("learn_ticks", 600)); }
    bool Struck() const { return me.phase == Phase::Stagger || me.phase == Phase::Broken || me.phase == Phase::Held; }
    void Do(GenkeiAct act, Tick ticks, const char* state) { memory.step = act; memory.timer = now + ticks; State() = state; }
    void Rests(Tick ticks) { memory.step = kGenkeiWaits; memory.nextThink = now + static_cast<Tick>(static_cast<float>(ticks + static_cast<int>(rng.Below(21))) / Tempo()); }
    bool Has(int bit) const { return (memory.count & bit) != 0; }
    void Note(int bit) { memory.count |= bit; }
    void Forget(int bits) { memory.count &= ~bits; }
    int Counted(int unit, int most = 7) const { return memory.count / unit % (most + 1); }
    void Count(int unit, int to, int most = 7) { memory.count += (std::clamp(to, 0, most) - Counted(unit, most)) * unit; }
    int Grown() const { return Counted(kGenkeiGrown); }
    const FieldState* Pole() const { const FieldState* field = world.Field(); return field && field->prop != 0 && field->owner == FieldOwner::Enemy && field->circle > 0.0f ? field : nullptr; }
};

const MoveDef& GenkeiMove(const GenkeiLook& g, std::string_view id) { return *MoveAt(g.me.def, FindMove(g.me.def, id)); }      // LoadBoss has checked those that a part names; the rest stands in one string with them
std::vector<Vec2> GenkeiMarks(const CombatWorld& world, std::string_view id) {
    std::vector<const PointDef*> found;
    for (const PointDef& point : world.Points()) if (point.id == id) found.push_back(&point);
    std::stable_sort(found.begin(), found.end(), [](const PointDef* a, const PointDef* b) { return a->order < b->order; });
    std::vector<Vec2> places;
    for (const PointDef* point : found) places.push_back(point->at);
    return places;
}
// The middle of the room, and how far it goes. The core knows no walls, but it knows the pillars and the windows.
struct GenkeiRoom { Vec2 centre; float edge = 11.0f; };
GenkeiRoom RoomOfGenkei(const CombatWorld& world) {
    GenkeiRoom room;
    int pillars = 0;
    for (const Prop& prop : world.Props()) if (prop.def.kind == PropKind::Cover && prop.def.tag == "pillar") { room.centre = room.centre + prop.position; ++pillars; }
    room.centre = pillars > 0 ? room.centre * (1.0f / static_cast<float>(pillars)) : Vec2{};
    float edge = 0.0f;
    for (const Vec2 window : GenkeiMarks(world, "window")) edge = std::max(edge, LengthOf(window - room.centre));
    if (edge > 0.0f) room.edge = edge;
    return room;
}
bool SawBlow(const GenkeiLook& g, FighterId by, FighterId whom, std::string_view move, HitOutcome outcome) {
    return std::any_of(g.world.Events().begin(), g.world.Events().end(), [&](const CombatEvent& e) { return e.attacker == by && e.target == whom && e.outcome == outcome && (move.empty() || e.moveId == move); });
}
bool GenkeiHurts(HitOutcome outcome) { return outcome == HitOutcome::Hit || outcome == HitOutcome::PostureBroken || outcome == HitOutcome::Killed; }

// ---- Walking -------------------------------------------------------------------------------------------------------------------------

// Round whatever stands in the way.
Vec2 GenkeiWay(const GenkeiLook& g, Vec2 goal) {
    const Vec2 wish = goal - g.me.position;
    const float distance = LengthOf(wish);
    Vec2 way = UnitOr(wish, g.me.facing);
    for (const Prop& prop : g.world.Props()) {
        if (prop.def.kind != PropKind::Cover || prop.def.carrier != kNoFighter) continue;
        const Vec2 offset = prop.position - g.me.position;
        const float along = DotOf(offset, way), aside = CrossOf(way, offset), clear = prop.def.radius + g.me.def.radius + 0.25f;
        if (along <= 0.0f || along > std::min(distance, 2.5f) + prop.def.radius || std::fabs(aside) >= clear) continue;
        way = UnitOr(way * 0.35f + (aside > 0.0f ? Vec2{way.y, -way.x} : Vec2{-way.y, way.x}), way);
    }
    return way;
}
bool IsBarred(const GenkeiLook& g, Vec2 there) {
    const Vec2 way = UnitOr(there - g.me.position, g.toward);
    for (const Prop& prop : g.world.Props()) {
        if (prop.def.kind != PropKind::Cover || prop.def.carrier != kNoFighter) continue;
        const Vec2 offset = prop.position - g.me.position;
        const float along = DotOf(offset, way);
        if (along > 0.0f && along < LengthOf(there - g.me.position) && std::fabs(CrossOf(way, offset)) < prop.def.radius + g.me.def.radius) return true;
    }
    return false;
}
Command GenkeiGoes(const GenkeiLook& g, Vec2 goal, float pace = 1.0f) {
    if (g.me.phase == Phase::Guard) return {CommandKind::ReleaseGuard, {}, {}};
    return LengthOf(goal - g.me.position) < 0.15f ? Face(g.toward) : Walk(GenkeiWay(g, goal) * pace);
}
// A guard that goes up turns whoever raises it to where he wants it, at once. He is no faster with it than with his feet: whoever gets behind him is behind him.
Command GenkeiGuards(const GenkeiLook& g) { return {CommandKind::Guard, g.me.phase == Phase::Guard ? g.toward : TurnTowards(g.me.facing, g.toward, g.me.def.turnDegreesPerSecond * kFixedDt), {}}; }
// The same with his guard before him, turned to the player all the time.
Command GenkeiShields(const GenkeiLook& g, Vec2 goal) {
    const bool walks = g.me.phase == Phase::Guard && DotOf(g.me.facing, g.toward) > 0.9f && LengthOf(goal - g.me.position) > 0.3f;
    return walks ? Walk(GenkeiWay(g, goal)) : GenkeiGuards(g);
}
// Comes up to the player; whoever is far away, or runs from him, he leaps after.
Command GenkeiCloses(GenkeiLook& g, float arm = kGenkeiArm) {
    if (g.me.phase == Phase::Guard) return {CommandKind::ReleaseGuard, {}, {}};
    // Round a pillar he would run after somebody for ever: he turns to him and cuts past it.
    if (g.distance <= (IsBarred(g, g.foe.position) ? ReachOf(GenkeiMove(g, "move_genkei_cut_1"), g.foe.def.radius) - kReachMargin : arm)) return Face(g.toward);
    if (g.distance > kLeapsFrom && g.now - g.memory.rest >= kLeapsAgain && g.Ready()) {
        g.memory.rest = g.now;
        return {CommandKind::Dodge, GenkeiWay(g, g.foe.position), {}};
    }
    return GenkeiGoes(g, g.foe.position);
}
// Away from the player, to where there is room.
Command GenkeiHops(const GenkeiLook& g) {
    const GenkeiRoom room = RoomOfGenkei(g.world);
    const float leap = g.me.def.dodgeDistance;
    Vec2 best = g.toward * -1.0f;
    float most = -1000.0f;
    for (const float degrees : {0.0f, 40.0f, -40.0f, 75.0f, -75.0f, 110.0f, -110.0f}) {
        const Rotation turn = RotationOf(std::fabs(degrees));
        const float s = degrees < 0.0f ? -turn.sin : turn.sin;
        const Vec2 back = g.toward * -1.0f, way{back.x * turn.cos - back.y * s, back.x * s + back.y * turn.cos}, there = g.me.position + way * leap;
        const float over = std::max(LengthOf(there - room.centre) - (room.edge - 1.2f), 0.0f);
        const float worth = LengthOf(there - g.foe.position) - over * 3.0f - (IsBarred(g, there) ? 3.0f : 0.0f);
        if (worth > most + 0.01f) { most = worth; best = way; }
    }
    return {CommandKind::Dodge, best, {}};
}
// Before he does something for which he wants room: up to `hops` hops. False: he has it, or it cannot be had.
bool GenkeiMakesRoom(GenkeiLook& g, float room, int hops, Command& out) {
    if (g.distance >= room || g.Counted(kGenkeiHopped, 3) >= hops) { g.Count(kGenkeiHopped, 0, 3); return false; }
    g.Count(kGenkeiHopped, g.Counted(kGenkeiHopped, 3) + 1, 3);
    out = GenkeiHops(g);
    return true;
}

// ---- Striking ------------------------------------------------------------------------------------------------------------------------

Command GenkeiStrikes(GenkeiLook& g, std::string_view id, int bit, const char* state) {
    const MoveDef& move = GenkeiMove(g, id);
    g.Do(kGenkeiStrikes, 2, state);
    Command command{CommandKind::Attack, move.tracking > 0 ? g.me.facing : g.toward, move.id};
    command.slow = g.Has(bit) ? 1.0f : kGenkeiFirstTime;
    g.Note(bit);
    return command;
}
// A pillar between them does not matter: he cuts round it, and only a spear is caught in it.
bool GenkeiReaches(const GenkeiLook& g, std::string_view id) { return g.distance <= ReachOf(GenkeiMove(g, id), g.foe.def.radius) - kReachMargin && DotOf(g.me.facing, g.toward) >= kGenkeiFront; }
// Whether it is time for his four cuts. Behind somebody who only runs round him he would come up for ever: after a while he strikes at his heels, and whoever waits for that has his opening.
bool GenkeiMayCut(const GenkeiLook& g) {
    const float farther = g.now - g.memory.nextThink > kCutsAfterHim ? kCutsFarther : 0.0f;
    return g.now >= g.memory.nextThink && g.distance <= ReachOf(GenkeiMove(g, "move_genkei_cut_1"), g.foe.def.radius) - kReachMargin + farther && DotOf(g.me.facing, g.toward) >= kGenkeiFront;
}
// The blow that he is in: aims it, and goes on with the string while `strings` holds. Returns whether there is nothing else to decide on this tick.
bool GenkeiGoesOn(GenkeiLook& g, bool strings, Command& out) {
    const MoveDef* move = CurrentMove(g.me);
    if (const MoveDef* next = strings && g.memory.step == kGenkeiStrikes ? NextInString(g.me) : nullptr) {
        out = {CommandKind::Attack, next->tracking > 0 ? g.me.facing : g.toward, next->id};
        out.slow = g.me.action.startup > move->startup ? kGenkeiFirstTime : 1.0f;
        return true;
    }
    if (g.me.phase == Phase::Startup && move && StillTracking(g.me)) {
        const Tick left = g.me.action.startup - g.me.phaseTick;
        out = Face(move->telegraph == Telegraph::Charge ? Lead(g.me, g.foe, left + RunTicks(*move, g.distance)) : Lead(g.me, g.foe, left));
        return true;
    }
    return !g.Ready();
}
// He stands there open for so long, whatever he was at.
void GenkeiHalts(GenkeiLook& g, GenkeiAct act, Tick ticks, const char* state) {
    g.world.Inflict(kNoFighter, g.me.id, 0.0f, 0.0f, state, ticks);
    g.Do(act, g.me.phase == Phase::Broken ? g.me.brokenTicks - g.me.phaseTick : ticks, state);
}
// A string that does not stop before its last blow, and everything that belongs to it. Returns whether he is at it.
bool GenkeiAtString(GenkeiLook& g, Tick rest, Command& out, bool whole = true) {
    if (g.memory.step != kGenkeiStrikes) return false;
    if (g.Struck()) { g.State().clear(); g.Rests(rest / 2); return true; }
    const MoveDef* move = CurrentMove(g.me);
    if (GenkeiGoesOn(g, whole || !move || move->id != "move_genkei_cut_2", out) || !g.Over()) return true;
    g.State().clear();
    g.Rests(rest);
    return false;
}

// What every part does first: he takes back what belonged to the one before, and hops away from the player. True as long as that takes.
bool GenkeiBegins(GenkeiLook& g, Command& out) {
    if (g.memory.step == kGenkeiBegins) {
        TurnsAt(g.def, g.me, 0.0f);
        g.me.reading = {};
        if (g.Pole()) g.world.LiftField();
        for (MoveDef& move : g.me.def.moves) move.keepsGuard = false;
        g.me.postureTaken = 1.0f;
        if (g.me.phase != Phase::Broken) g.me.posture = 0.0f;                            // every question is asked anew
        std::vector<HazardId> lanes;
        for (const Hazard& hazard : g.world.Hazards()) if (hazard.def.lane && hazard.def.owner == g.me.id) lanes.push_back(hazard.id);
        for (const HazardId id : lanes) g.world.RemoveHazard(id);
        g.Forget(kOrderHurt | kOrderMet | kOrderHid | kOrderAgain);
        g.Count(kGenkeiGrown, 0);
        g.Count(kGenkeiBeaten, 0);
        g.Count(kGenkeiHopped, 0, 3);
        g.memory.thing = 0;
        g.memory.beat = {};
        g.memory.rest = g.now;
        g.Do(kGenkeiHops, 0, "");
    }
    if (g.memory.step != kGenkeiHops) return false;
    if (g.me.phase == Phase::Brace) { out = {CommandKind::ReleaseGuard, {}, {}}; return true; }
    if (!g.Ready()) { GenkeiGoesOn(g, false, out); return true; }
    return GenkeiMakesRoom(g, kLeavesRoom, 1, out);
}

// ---- The first part: the spear on the ground -------------------------------------------------------------------------------------------

// He looks whether he runs or thrusts. `thing`: he runs if there is room for it.
void GenkeiAims(GenkeiLook& g) {
    g.Do(kGenkeiAims, kGivesUpAim, "");
    g.memory.thing = !g.Has(kSawTheRun) || g.rng.Below(2) == 0;
}

Command ThinkGenkeiBrace(GenkeiLook& g) {
    Command out;
    if (g.memory.step == kGenkeiBegins) { g.memory.nextThink = g.now + 40; g.memory.step = kGenkeiWaits; g.memory.rest = g.now; }           // he does not hop: he stands there, and that is what he says
    for (const WorldEvent& e : g.world.WorldEvents()) if (e.kind == WorldEventKind::Caught && e.who == g.me.id && GetStuck(g.def, g.memory, g.me, g.now, "genkei_stuck")) { g.memory.step = kGenkeiOpen; g.memory.chargeLanded = true; }
    const MoveDef& brace = GenkeiMove(g, "move_genkei_brace");
    g.me.def.moves[static_cast<std::size_t>(FindMove(g.me.def, "move_genkei_thrust_3"))].recovery = g.Ticks("open_thrust", 60);
    switch (g.memory.step) {
        case kGenkeiBraces: {
            if (g.me.phase == Phase::Brace && g.me.phaseTick < brace.startup + brace.active) return {CommandKind::Brace, g.toward, {}};
            if (g.me.phase == Phase::Brace) { TurnsAt(g.def, g.me, 0.0f); g.Do(kGenkeiOpen, g.Ticks("open_brace", 30), "genkei_open"); return {CommandKind::ReleaseGuard, {}, {}}; }
            if (!g.Over()) return {CommandKind::Brace, g.toward, {}};
            TurnsAt(g.def, g.me, 0.0f);                                                  // a blow from the side has brought him out of it
            g.Do(kGenkeiOpen, 0, "");
            return {};
        }
        case kGenkeiOpen:
            if (!g.Over() || !g.Ready()) return Stand(g.me);
            g.State().clear();
            if (g.memory.chargeLanded) { g.memory.chargeLanded = false; g.memory.nextThink = g.now + kBracesAfter; g.memory.step = kGenkeiWaits; break; }          // behind a blow he braces again; behind the brace he strikes
            GenkeiAims(g);
            break;
        case kGenkeiStrikes: {
            const MoveDef* move = CurrentMove(g.me);
            // The spear that has met him has thrown him out of the run already: there is no move any more to ask about.
            if (SawBlow(g, g.me.id, g.foe.id, "move_genkei_charge", HitOutcome::Braced)) { g.memory.chargeLanded = true; GenkeiHalts(g, kGenkeiOpen, g.Ticks("open_charge", 90), "genkei_open"); return {}; }
            if (g.Struck()) { g.State().clear(); g.memory.nextThink = g.now + kBracesAfter; g.memory.step = kGenkeiWaits; return {}; }
            if (move && move->id == "move_genkei_thrust_3" && g.me.phase == Phase::Recovery) g.State() = "genkei_open";
            if (GenkeiGoesOn(g, true, out) || !g.Over()) return out;
            g.State().clear();
            g.memory.nextThink = g.now + kBracesAfter;
            g.memory.step = kGenkeiWaits;
            break;
        }
        default: break;
    }
    if (!g.Ready()) return {};
    if (g.memory.step == kGenkeiAims) {
        const bool runs = !g.Learning() && g.distance > kNearSpear && (g.memory.thing != 0 || g.distance > kFarFromSpear || g.Over());
        if (runs) return DotOf(g.me.facing, g.toward) < kGenkeiFront ? Face(g.toward) : GenkeiStrikes(g, "move_genkei_charge", kSawTheRun, "genkei_charge");
        if (GenkeiReaches(g, "move_genkei_thrust_1")) return GenkeiStrikes(g, "move_genkei_thrust_1", kSawThrusts, "");
        if (g.Over()) g.memory.step = kGenkeiWaits;
        else return g.distance > kGenkeiArm ? GenkeiGoes(g, g.foe.position) : Face(g.toward);
    }
    if (g.now < g.memory.nextThink) return Face(g.toward);
    if (!g.Learning() && g.distance > kFarFromSpear + 2.0f) { GenkeiAims(g); return Face(g.toward); }            // whoever does not come is fetched
    TurnsAt(g.def, g.me, g.Number("brace_turn", 120.0f));
    g.Do(kGenkeiBraces, 3, "");
    return {CommandKind::Brace, g.toward, {}};
}

// ---- The second part: three blows with one key -----------------------------------------------------------------------------------------

Command ThinkGenkeiRead(GenkeiLook& g) {
    Command out;
    if (GenkeiBegins(g, out)) return out;
    if (g.memory.step == kGenkeiHops) { g.me.reading = {g.Ticks("read_window", 120), g.Number("read_posture", 35.0f)}; g.Do(kGenkeiDraws, kDrawsFor, "genkei_draw"); return Stand(g.me); }
    if (g.memory.step == kGenkeiDraws) {
        if (!g.Over() && !g.Struck()) return Stand(g.me);
        g.State().clear();
        g.memory.step = kGenkeiWaits;
        g.memory.nextThink = g.now;
    }
    if (g.foe.action.read && !CurrentMove(g.me) && SawBlow(g, g.foe.id, g.me.id, {}, HitOutcome::Parried)) g.Do(kGenkeiAnswers, kAnswersParry, "genkei_read");      // in the middle of a string of his own he parries, and goes on with it
    if (g.memory.step == kGenkeiAnswers) {
        if (g.Struck() || g.Over()) { g.State().clear(); g.Rests(kReadsFor / 2); return {}; }
        return g.Ready() ? GenkeiStrikes(g, "move_genkei_answer", kSawTheAnswer, "genkei_read") : Command{};
    }
    if (GenkeiAtString(g, kReadsFor, out)) return out;
    if (!g.Ready()) return {};
    g.State() = g.world.SameKeys(g.foe.id) >= 2 ? "genkei_reads" : "";
    if (GenkeiMayCut(g)) return GenkeiStrikes(g, "move_genkei_cut_1", kSawTheCuts, "");
    return GenkeiCloses(g);
}

// ---- The third part: a banner of his own ----------------------------------------------------------------------------------------------

// He remembers their names: whoever of his men falls does not die, he lies there until he is called. The black banner calls him after `rise_after`, and the fourth part all of them.
void KeepsThem(const GenkeiLook& g) { for (const FighterId id : MenWhoLie(g.world, g.def, g.me.id)) g.world.FindMutable(id)->def.downTicks = kLiesAsLong; }

// Nobody has ever come in. Who is just getting up neither stands nor lies, and is here all the same: he never has more than two.
bool HasNoMen(const GenkeiLook& g) { return std::none_of(g.world.Fighters().begin(), g.world.Fighters().end(), [&](const Fighter& f) { return f.team == g.me.team && f.def.id == g.def.summon.enemyId; }); }

Vec2 WhereHePlants(GenkeiLook& g) {
    const std::vector<Vec2> places = GenkeiMarks(g.world, "plant");
    const Prop* theirs = g.world.BannerOf(g.foe.id);
    float most = -1000.0f;
    Vec2 best = g.me.position + g.me.facing * kPoleFar;
    for (std::size_t i = 0; i < places.size(); ++i) {
        float worth = LengthOf(places[i] - g.foe.position) - 0.5f * LengthOf(places[i] - g.me.position);
        if (static_cast<int>(i) + 1 == g.memory.thing) worth -= 4.0f;                    // never twice in one place, when there is another
        if (theirs && LengthOf(places[i] - theirs->position) < kNotNearTheirs) worth -= 20.0f;
        if (worth > most) { most = worth; best = places[i]; g.memory.other = static_cast<FighterId>(i); }
    }
    if (!places.empty()) g.memory.thing = g.memory.other + 1;
    return best;
}
bool InHisCircle(const GenkeiLook& g, Vec2 at, float inside = 0.0f) { const FieldState* pole = g.Pole(); return pole && LengthOf(at - pole->at) <= pole->circle - inside; }

Command ThinkGenkeiBanner(GenkeiLook& g) {
    Command out;
    const bool first = g.memory.step == kGenkeiBegins;
    const bool begins = GenkeiBegins(g, out);
    if (first && HasNoMen(g)) g.State() = g.def.summon.state;
    if (begins) return out;
    KeepsThem(g);
    if (g.memory.step == kGenkeiHops) { g.memory.lastPosition = WhereHePlants(g); g.memory.step = kGenkeiToPole; g.memory.timer = g.now + kGoesFor; }

    // What has become of the banner is settled before anything else, whatever he is at.
    const bool fell = std::any_of(g.world.WorldEvents().begin(), g.world.WorldEvents().end(), [](const WorldEvent& e) { return e.kind == WorldEventKind::FieldFallen; }), met = g.world.BannersMeet();
    if (fell || met) {
        if (met) g.world.LiftField();
        g.Count(kGenkeiGrown, 0);
        g.memory.beat.from = g.now;
        GenkeiHalts(g, kGenkeiFelled, g.Ticks("pole_ticks", 90), "genkei_pole");
        return {};
    }
    const FieldState* pole = g.Pole();
    if (pole) {
        // He calls them from beside his banner, not in the middle of a string and not when he has been drawn out of the circle.
        if (g.memory.step != kGenkeiStrikes && InHisCircle(g, g.me.position) && !g.Has(kIsDrawn) && CallMen(g.world, g.def, g.me.id, g.Ticks("rise_after", 900), BlackBannerNow(g.def.tuning, g.Grown()).share) > 0) g.memory.beat.every = g.now + kCallsFor;
        g.State() = g.memory.beat.every == 0 ? "" : g.now < g.memory.beat.every ? "genkei_calls" : "genkei_banner";             // while he drives it in anew it is heard anew
    }

    const auto rests = [&](Tick ticks) {
        if (pole && (g.Has(kIsDrawn) || !InHisCircle(g, g.me.position))) g.memory.beat.from = g.memory.heard = g.now;          // to be drawn out is an answer as well: nothing grows from that, and after one string he goes back in
        g.Forget(kIsDrawn);
        g.Rests(ticks);
        if (pole) g.memory.step = kGenkeiInCircle;
    };
    // In his circle his guard stays up through whatever he does, and what gets through to his posture is little: from the front nobody takes anything from him there. He looks at it blow by blow,
    // so that nobody who stands outside with him finds him closed.
    const bool sheltered = InHisCircle(g, g.me.position) && !g.Has(kIsDrawn);
    if (!CurrentMove(g.me)) {
        for (const char* id : {"move_genkei_cut_1", "move_genkei_cut_2", "move_genkei_plant"}) g.me.def.moves[static_cast<std::size_t>(FindMove(g.me.def, id))].keepsGuard = sheltered;
        g.me.postureTaken = sheltered ? g.Number("circle_posture", 0.25f) : 1.0f;
        TurnsAt(g.def, g.me, sheltered ? g.Number("watch_turn", 300.0f) : 0.0f);         // nobody gets behind him there with a leap
    }
    switch (g.memory.step) {
        case kGenkeiFelled:
            if (!g.Over() || !g.Ready()) return {};
            g.State().clear();
            g.Rests(10);
            break;
        case kGenkeiPlants: {
            const MoveDef* move = CurrentMove(g.me);
            const bool stands = g.memory.beat.every != 0;
            if (!stands && (g.Struck() || (!move && g.Over()))) { g.memory.step = kGenkeiToPole; g.memory.timer = g.now + kGoesFor; return {}; }          // it is not in the ground: he does it again
            if (!stands && (!move || move->id != "move_genkei_plant" || g.me.phase == Phase::Startup)) return Face(g.toward);
            if (!stands) {                                                               // the one tick on which it stands
                PlantBlack(g.world, g.def, g.me.id, g.memory.lastPosition, BlackBannerNow(g.def.tuning, g.Grown()));
                g.memory.beat = {g.now, 1};
                g.memory.heard = g.now;
                g.State() = "genkei_banner";
            }
            if (!g.Ready()) return {};
            g.Rests(20);
            g.memory.step = kGenkeiInCircle;
            return Face(g.toward);
        }
        case kGenkeiStrikes: {
            const MoveDef* move = CurrentMove(g.me);
            const bool inside = move && move->keepsGuard;                                // where the blow was begun
            if (g.Struck()) { rests(kStringRest / 2); return {}; }
            // In his circle he gives nothing away: two cuts, and his guard is up again.
            if (inside && move->id == "move_genkei_cut_2" && g.me.phase == Phase::Recovery && g.me.hitstop == 0 && RecoveryTick(g.me) >= kShutsAfter) {
                EndSwing(g.world, g.me.id);
                rests(kCircleRest - kCircleSooner * std::min(g.Grown(), 4));
                return GenkeiGuards(g);
            }
            if (GenkeiGoesOn(g, !(inside && move->id == "move_genkei_cut_2"), out) || !g.Over()) return out;
            rests(kStringRest);
            break;
        }
        default: break;
    }
    if (!g.Ready()) return {};
    if (g.memory.step == kGenkeiToPole) {
        const Vec2 off = g.memory.lastPosition - g.me.position;
        if (LengthOf(off) > kPoleFar + 0.3f && !g.Over()) {
            if (LengthOf(off) > kLeapsFrom && g.now - g.memory.rest >= kLeapsAgain) { g.memory.rest = g.now; return {CommandKind::Dodge, GenkeiWay(g, g.memory.lastPosition), {}}; }
            return pole && g.distance <= kGenkeiNear + 0.4f ? GenkeiShields(g, g.memory.lastPosition) : GenkeiGoes(g, g.memory.lastPosition);
        }
        if (LengthOf(off) > kPoleFar + 0.3f) g.memory.lastPosition = g.me.position + g.me.facing * kPoleFar;          // he does not get there: here, then
        const Vec2 aim = pole ? g.toward : UnitOr(off, g.toward);
        if (DotOf(g.me.facing, aim) < kGenkeiFaces && g.now < g.memory.timer + kComesFor) return g.me.phase == Phase::Guard ? GenkeiGuards(g) : Face(aim);
        g.memory.beat.every = 0;
        g.memory.step = kGenkeiPlants;
        g.memory.timer = g.now + 4;
        return {CommandKind::Attack, g.me.facing, "move_genkei_plant"};
    }
    if (!pole) {                                                                         // it lies there, or he has never got so far: he fights as before, and plants it anew
        if (g.now - g.memory.beat.from >= g.Ticks("pole_ticks", 90) + g.Ticks("plants_again", 240)) { g.memory.lastPosition = WhereHePlants(g); g.memory.step = kGenkeiToPole; g.memory.timer = g.now + kGoesFor; return Face(g.toward); }
        if (GenkeiMayCut(g)) return GenkeiStrikes(g, "move_genkei_cut_1", kSawTheCuts, "");
        return GenkeiCloses(g);
    }
    if (g.now - g.memory.beat.from >= g.Ticks("stands_ticks", 300)) {                     // nobody has done anything about it: he drives it in once more, and it is wider
        g.Count(kGenkeiGrown, std::min(g.Grown() + 1, kGenkeiGrowsMost));
        g.memory.lastPosition = pole->at;
        g.memory.step = kGenkeiToPole;
        g.memory.timer = g.now + kGoesFor;
        g.memory.beat.from = g.now;
        return Face(g.toward);
    }
    const Vec2 off = g.foe.position - pole->at;
    const bool within = LengthOf(off) <= pole->circle - 1.0f;
    // Whoever stays outside draws him out. As long as one of his men is up he has them to go instead of him, and it is no use to wait.
    if (InHisCircle(g, g.foe.position) || !MenWhoStand(g.world, g.def, g.me.id, g.foe.position).empty()) g.memory.heard = g.now;
    if (g.now >= g.memory.nextThink && g.now - g.memory.heard >= g.Ticks("lure_ticks", 90)) g.Note(kIsDrawn);
    const bool drawn = g.Has(kIsDrawn);
    // Under the first banner he leaves it to his men as long as both of them are up: that one is there to be seen.
    const bool leaves = g.Grown() == 0 && !drawn && MenWhoStand(g.world, g.def, g.me.id, g.foe.position).size() > 1;
    if (!leaves && g.now >= g.memory.nextThink && GenkeiReaches(g, "move_genkei_cut_1")) return GenkeiStrikes(g, "move_genkei_cut_1", kSawTheCuts, "genkei_banner");
    if (drawn) return GenkeiCloses(g);
    const Vec2 spot = within ? g.foe.position - g.toward * kGenkeiArm : pole->at + UnitOr(off, g.toward) * (pole->circle - 1.4f);
    if (InHisCircle(g, g.me.position, kInHisShade) && g.distance <= kGenkeiNear + 0.4f) return GenkeiShields(g, within && g.distance <= kGenkeiArm ? g.me.position : spot);
    return LengthOf(spot - g.me.position) > 0.4f ? GenkeiGoes(g, spot) : Face(g.toward);
}

// ---- The fourth part: order against order ----------------------------------------------------------------------------------------------

std::vector<HazardId> GenkeiLanes(const GenkeiLook& g) {
    std::vector<HazardId> lanes;
    for (const Hazard& hazard : g.world.Hazards()) if (hazard.def.lane && hazard.def.owner == g.me.id) lanes.push_back(hazard.id);
    return lanes;
}
// What the player stands behind, seen from there. Two pillars can stand in one line, and the one that counts is the one beside him: ShelterFrom would name the first that it finds.
PropId GenkeiShelter(const GenkeiLook& g, Vec2 from) {
    const Vec2 back = from - g.foe.position;
    PropId best = 0;
    float least = 0.0f;
    for (const Prop& prop : g.world.Props()) {
        const float gap = LengthOf(prop.position - g.foe.position);
        if (prop.def.carrier == kNoFighter && Shelters(prop, g.foe.position, UnitOr(back, {1.0f, 0.0f}), LengthOf(back)) && (best == 0 || gap < least)) { best = prop.id; least = gap; }
    }
    return best;
}
// Where the lanes go: the first one through the player, the other two past him on either side, so that a step does not get him out of it. The first is that of the window that is nearest to him.
// `all`: all three at him, for whoever waits behind a pillar that he knows by now; what shelters him from one window does not shelter him from the next.
void AimLanes(GenkeiLook& g, const std::vector<HazardId>& lanes, bool all = false) {
    const GenkeiRoom room = RoomOfGenkei(g.world);
    const Vec2 main = lanes.empty() ? Vec2{} : g.world.FindHazard(lanes[0])->def.from, ahead = UnitOr(g.foe.position - main, g.toward);
    float side = 1.0f;
    for (std::size_t i = 0; i < lanes.size(); ++i) {
        HazardDef& lane = g.world.FindHazardMutable(lanes[i])->def;
        Vec2 at = g.foe.position;
        if (i > 0 && !all) {
            float mine = CrossOf(ahead, lane.from - main) >= 0.0f ? 1.0f : -1.0f;
            if (i == 2 && mine == side) mine = -mine;                                    // never both on one side
            side = mine;
            const Vec2 his = UnitOr(at - lane.from, ahead);
            at = at + Vec2{-his.y, his.x} * (mine * kLaneBeside);                        // across this lane, not across the first: whoever is sheltered from the first is clear of the others
        }
        const Vec2 way = UnitOr(at - lane.from, ahead);
        lane.to = lane.from + way * std::max(-2.0f * DotOf(lane.from - room.centre, way), LengthOf(at - lane.from) + 2.0f);
    }
}
void LightLanes(GenkeiLook& g, Tick warn, bool again) {
    const MoveDef& volley = GenkeiMove(g, "move_genkei_volley");
    std::vector<Vec2> windows = GenkeiMarks(g.world, "window");
    // The second rank stands in the doors at the sides: what shelters him from the windows does not shelter him from there.
    if (again) if (const std::vector<Vec2> doors = GenkeiMarks(g.world, "attendant"); !doors.empty()) { windows.insert(windows.begin(), doors.begin(), doors.end()); if (windows.size() > 3) windows.resize(3); }
    if (windows.empty()) { const Vec2 left{-g.toward.y, g.toward.x}; windows = {g.me.position - g.toward, g.me.position - g.toward + left * 3.0f, g.me.position - g.toward - left * 3.0f}; }
    const auto counts = [&](Vec2 window) { return LengthOf(window - g.foe.position) + (again && ShelterFrom(g.world, g.foe.id, window) != 0 ? 100.0f : 0.0f); };          // and the first of them is one who sees him
    std::stable_sort(windows.begin(), windows.end(), [&](Vec2 a, Vec2 b) { return counts(a) < counts(b); });
    HazardDef lane;
    lane.lane = true;
    lane.radius = volley.range;
    lane.warn = warn;
    lane.active = volley.active;
    lane.thick = kLaneFinal;
    lane.damage = volley.damage;
    lane.postureDamage = volley.postureDamage;
    lane.blockScale = volley.blockScale;
    lane.blockOnly = volley.blockOnly;
    lane.telegraph = volley.telegraph;
    lane.harms = Harms::Player;
    lane.owner = g.me.id;
    lane.cause = volley.id;
    lane.hitstop = volley.hitstop;
    for (const Vec2 window : windows) { lane.from = window; lane.to = g.foe.position; g.world.AddHazard(lane); }
    AimLanes(g, GenkeiLanes(g));
}

struct GenkeiOrderDef { OrderKind kind; const char* move; const char* state; int bit; };
constexpr GenkeiOrderDef kGenkeiOrderList[] = {{OrderKind::Volley, "move_genkei_volley", "genkei_order_volley", kSawVolley}, {OrderKind::Charge, "move_genkei_rush", "genkei_order_charge", kSawRush}, {OrderKind::Shield, "move_genkei_guard", "genkei_order_shield", kSawShields}};
const GenkeiOrderDef& OrderListed(OrderKind kind) { for (const GenkeiOrderDef& one : kGenkeiOrderList) if (one.kind == kind) return one; return kGenkeiOrderList[0]; }

// Nobody has come through this part in this save: Worn has made it no shorter than the last one, through which nobody comes.
bool IsNewTo(const GenkeiLook& g) {
    const std::vector<BossPhaseDef>& parts = g.def.phases;
    const std::size_t at = static_cast<std::size_t>(g.memory.bossPhase);
    return at + 1 < parts.size() && parts[at].healthBelow - parts[at + 1].healthBelow > parts.back().healthBelow * 0.95f;
}
// Each of the three once, in an order of chance, and then never the same one twice in a row. Without men who stand there is only the volley.
OrderKind NextOrder(GenkeiLook& g, bool men) {
    if (!men) return OrderKind::Volley;
    if (g.Counted(kGenkeiBefore, 3) == 0 && IsNewTo(g)) return OrderKind::Charge;
    std::vector<OrderKind> open;
    for (const bool unseen : {true, false}) {
        for (const GenkeiOrderDef& one : kGenkeiOrderList) if (static_cast<int>(one.kind) != g.Counted(kGenkeiBefore, 3) && (!unseen || !g.Has(one.bit))) open.push_back(one.kind);
        if (!open.empty()) break;
    }
    return open[g.rng.Below(static_cast<std::uint32_t>(open.size()))];
}
bool MenAreAt(const GenkeiLook& g, std::string_view move) {
    for (const FighterId id : MenWhoStand(g.world, g.def, g.me.id, g.foe.position)) { const Fighter& man = *g.world.Find(id); const MoveDef* now = CurrentMove(man); if (now && now->id == move && !(now->keepsGuard && man.action.open)) return true; }
    return false;
}

// His men stop whatever they are at and listen, to a volley until it has gone off: only then it is one thing at a time.
void MenListen(GenkeiLook& g, const GenkeiOrderDef& order, Tick speaks) { HearNames(g.world, g.def, g.me.id, speaks + (order.kind == OrderKind::Volley ? GenkeiMove(g, order.move).active : 0)); }

// The player has no order left, and none under way.
bool HasNoOrders(const GenkeiLook& g) { return g.world.WhyNot(g.foe.id, OrderKind::Volley) == OrderBar::Spent; }

// His order has come to an end: he stands there for long, for less long, or not at all. `byHand`: the slow answer was something that the player has done, and not only that he has waited.
void OrderIsOver(GenkeiLook& g, Duel duel, bool slow, bool byHand, bool owed = true) {
    // What nobody has done anything about is owed: the slow answer pays for one of those first, and only then it brings him to a stand. Whoever has only come through it unhurt has paid for one as well,
    // down to the last: or somebody who has fallen behind would never come out of it again.
    // Only an order that was given after his own has answered it. Whoever has given the wrong one has not looked: that is owed twice, whatever else he has done. What still stands there from before
    // has stopped him by luck, and that is worth as much as a slow answer.
    const bool meant = duel != Duel::Unanswered && g.world.Orders()->lastAt >= g.memory.beat.from, beaten = meant && duel == Duel::Beaten, wrong = meant && duel == Duel::Answered;
    const bool pays = !wrong && (slow || duel == Duel::Beaten), stands = beaten || (pays && g.Grown() == 0);
    // Whoever has none left, owes nothing and has met this one with his own hands gets one back: there is something to win in every order of his, also behind the last own one.
    if (stands && !beaten && byHand && HasNoOrders(g)) g.world.Reinforce(g.foe.id, 1, "ally_newcomer");
    if (beaten) g.Count(kGenkeiBeaten, g.Counted(kGenkeiBeaten) + 1);
    g.Count(kGenkeiGrown, beaten ? 0 : pays ? std::max(g.Grown() - 1, 0) : owed || wrong ? std::min(g.Grown() + (wrong ? 2 : 1), kGenkeiGrowsMost) : std::max(g.Grown() - 1, std::min(g.Grown(), 1)));
    if (stands) { GenkeiHalts(g, kGenkeiOpen, beaten ? g.Ticks("beaten_ticks", 120) : g.Ticks("slow_ticks", 54), "genkei_beaten"); return; }
    g.State().clear();
    g.Rests(std::max(kOrderRest - kOrderSooner * g.Grown(), kOrderLeast) - 10);
}

// Whoever stands at him has his guard before him, whatever he waits for.
Command GenkeiBides(const GenkeiLook& g) { return g.distance <= kGenkeiNear + 0.4f ? GenkeiGuards(g) : g.me.phase == Phase::Guard ? Command{CommandKind::ReleaseGuard, {}, {}} : Face(g.toward); }

Command ThinkGenkeiOrder(GenkeiLook& g) {
    Command out;
    const bool first = g.memory.step == kGenkeiBegins;
    if (first) {
        KeepsThem(g);
        const bool called = CallMen(g.world, g.def, g.me.id, 0, BlackBannerNow(g.def.tuning, g.Grown()).share) > 0;                  // before the count of the part before is forgotten
        g.world.Reinforce(g.foe.id, 3, "ally_newcomer");
        (void)GenkeiBegins(g, out);
        TurnsAt(g.def, g.me, g.Number("watch_turn", 300.0f));                            // until the next part begins
        if (called) g.State() = "genkei_calls";
        else if (HasNoMen(g)) g.State() = g.def.summon.state;                           // an order without men is no order
        return out;                                                                      // whatever it is, it stands for one tick at least
    }
    if (GenkeiBegins(g, out)) return out;
    KeepsThem(g);
    if (g.me.phase == Phase::Dodge) g.me.facing = TurnTowards(g.me.facing, g.toward, g.me.def.turnDegreesPerSecond * kFixedDt);          // he turns to him in the leap, no faster than on his feet
    if (g.memory.step == kGenkeiHops) { g.State().clear(); g.Count(kGenkeiBefore, 0, 3); g.Count(kGenkeiHides, 0); g.Rests(20); }
    for (const WorldEvent& e : g.world.WorldEvents()) if (e.kind == WorldEventKind::OrderGiven && e.who == g.foe.id) HearNames(g.world, g.def, g.me.id, g.Ticks("listens_ticks", 60));

    const OrderKind order = static_cast<OrderKind>(g.memory.beat.every);
    if (g.memory.step == kGenkeiOrders || g.memory.step == kGenkeiOrderRuns) {
        const std::vector<HazardId> lanes = GenkeiLanes(g);
        for (const CombatEvent& e : g.world.Events()) {
            // Somebody behind a bundle whose guard he has beaten down: that is met by hand, and one of the two is enough.
            if (order == OrderKind::Shield && g.memory.step == kGenkeiOrderRuns && e.attacker == g.foe.id && e.target != g.me.id && (e.outcome == HitOutcome::PostureBroken || e.outcome == HitOutcome::Killed)) g.Note(kOrderMet);
            if (e.target != g.foe.id) continue;
            if (e.moveId == "move_genkei_volley" && !g.Has(kOrderAgain) && (GenkeiHurts(e.outcome) || e.outcome == HitOutcome::Blocked)) g.Note(kOrderHurt);          // the second volley is the price for what is owed, and not another question
            if (e.moveId == "move_attendant_rush") g.Note(e.outcome == HitOutcome::Braced ? kOrderMet : GenkeiHurts(e.outcome) ? kOrderHurt : 0);
        }
        if (!lanes.empty()) {
            const Hazard& lane = *g.world.FindHazard(lanes[0]);
            // Whoever has raised his shields in time has them before him, wherever they stand: it goes off, and the bundles have it.
            if (lane.age >= lane.def.warn && OrdersCross(g.world, order, g.memory.beat.from) == Duel::Beaten) for (const HazardId id : lanes) { HazardDef& shot = g.world.FindHazardMutable(id)->def; shot.damage = shot.postureDamage = 0.0f; }
            const PropId shelter = GenkeiShelter(g, lane.def.from);
            const bool same = shelter != 0 && shelter == g.memory.thing && g.Counted(kGenkeiHides) + 1 >= g.Ticks("hides", 2);
            if (lane.age < lane.def.warn - kLaneFinal) AimLanes(g, lanes, same);
            // Behind the same pillar as last time: the other two gunners aim past it, and the men go round it, one on each side, and bring him out.
            if (same && lane.age == lane.def.warn / 2) { g.State() = "genkei_flank"; SendRound(g.world, g.def, g.me.id, shelter, kRoundFor); for (const FighterId id : MenWhoStand(g.world, g.def, g.me.id, g.foe.position)) g.world.FindMutable(id)->halts = 0; }
            if (lane.age == lane.def.warn && shelter != 0 && !g.Has(kOrderAgain)) {
                if (!same) g.Note(kOrderHid);
                g.Count(kGenkeiHides, shelter == g.memory.thing ? g.Counted(kGenkeiHides) + 1 : 1);
                g.memory.thing = shelter;
            }
        }
        if (g.me.phase == Phase::Broken) {                                               // his posture is gone in the middle of it: whatever has not gone off does not
            for (const HazardId id : lanes) if (const Hazard* lane = g.world.FindHazard(id); lane->age < lane->def.warn) g.world.RemoveHazard(id);
            g.Do(kGenkeiOpen, g.me.brokenTicks - g.me.phaseTick, "");
            return {};
        }
        const Duel duel = OrdersCross(g.world, order, g.memory.beat.from);
        // Whoever of them had decided on a cut before he opened his mouth, on the same tick, begins it all the same: he has heard it one tick later.
        if (g.now == g.memory.beat.from + 1) MenListen(g, OrderListed(order), g.me.action.startup - 1);
        // Whoever goes round him while he speaks does not get behind him: he turns with him, no faster than on his feet, until his arm is down again.
        if (CurrentMove(g.me) && g.me.hitstop == 0) g.me.facing = TurnTowards(g.me.facing, g.toward, g.me.def.turnDegreesPerSecond * kFixedDt);
        if (CurrentMove(g.me)) g.me.staggerImmune = std::max(g.me.staggerImmune, 2);     // a blow does not take an order back, and neither does a volley
        if (g.memory.step == kGenkeiOrders) {
            if (CurrentMove(g.me) && g.me.phase == Phase::Startup) return Face(g.toward);
            if (!CurrentMove(g.me) && !g.Over()) return Face(g.toward);
            if (duel != Duel::Beaten && order != OrderKind::Volley) TellMen(g.world, g.def, g.me.id, order);
            g.memory.step = kGenkeiOrderRuns;
            g.memory.timer = g.now + kMenNeed;
        }
        if (duel == Duel::Beaten) { OrderIsOver(g, duel, false, false); return {}; }
        if (order == OrderKind::Volley) {
            if (!lanes.empty()) return g.Ready() ? GenkeiBides(g) : Command{};
            if (g.Grown() >= kSecondFrom && !g.Has(kOrderAgain)) { g.Note(kOrderAgain); LightLanes(g, kSecondWarn, true); return {}; }
            const bool hid = g.Has(kOrderHid) && !g.Has(kOrderHurt);
            OrderIsOver(g, duel, hid, hid);
            return {};
        }
        const std::string_view work = order == OrderKind::Charge ? "move_attendant_rush" : "move_attendant_guard";
        const bool atIt = MenAreAt(g, work), open = order == OrderKind::Shield && std::any_of(g.world.WorldEvents().begin(), g.world.WorldEvents().end(), [&](const WorldEvent& e) { return e.kind == WorldEventKind::PropBroken && e.id == "shield" && g.world.Find(e.who) && g.world.Find(e.who)->team == g.foe.team; });
        if (atIt) g.memory.timer = std::max(g.memory.timer, g.now);
        if ((atIt && !open) || !g.Over()) {
            return g.Ready() ? GenkeiBides(g) : Command{};
        }
        // Whoever hides from them behind a pillar has not answered. When his men have fallen before they were at him, there is nothing to answer, and nothing is owed.
        const bool behind = !open && ShelterFrom(g.world, g.foe.id, g.me.position) != 0;
        OrderIsOver(g, duel, !behind && (order == OrderKind::Shield || g.Has(kOrderMet)), !behind && g.Has(kOrderMet), behind || g.Has(kOrderHurt));           // one of the two spears met is enough
        return {};
    }
    if (g.memory.step == kGenkeiOpen) {
        if (!g.Over() || !g.Ready()) return {};
        g.State().clear();
        g.Rests(kOrderLeast);
        if (!g.Learning() && GenkeiReaches(g, "move_genkei_cut_1")) return GenkeiStrikes(g, "move_genkei_cut_1", kSawTheCuts, "");           // whoever stays at him is driven off
    }
    if (GenkeiAtString(g, kStringRest, out, g.Has(kCameHimself))) return out;
    if (g.memory.step == kGenkeiSends) {
        if (!g.Over()) return GenkeiBides(g);
        g.State().clear();
        g.memory.step = kGenkeiWaits;
    }
    if (!g.Ready()) return {};
    if (g.now < g.memory.nextThink) {
        return g.distance > kOrdersTo ? GenkeiGoes(g, g.foe.position) : GenkeiBides(g);
    }
    const bool calls = g.State() == "genkei_calls";
    if (calls && g.now < g.memory.heard) return GenkeiBides(g);
    // Whoever has beaten two of his and has none left has nothing more to show him with orders: he comes himself before each of his next, with all four cuts, and is open behind the fourth as in
    // the second part. Only for right answers: whoever has thrown his orders away would win by it.
    if (g.Counted(kGenkeiBeaten) >= g.Ticks("comes_himself", 2) && !calls && !g.Has(kCameHimself | kHasSent) && HasNoOrders(g) && g.now < g.memory.nextThink + kComesHimself) {
        if (!GenkeiMayCut(g)) return GenkeiCloses(g);
        g.Note(kCameHimself);
        return GenkeiStrikes(g, "move_genkei_cut_1", kSawTheCuts, "");
    }
    if (g.distance > kOrdersTo && g.now < g.memory.nextThink + kComesFor) return GenkeiGoes(g, g.foe.position);
    if (DotOf(g.me.facing, g.toward) < kGenkeiFaces && g.now < g.memory.nextThink + kComesFor) return GenkeiBides(g);          // before he counts his hops: turned away he would begin them anew
    if (!calls && GenkeiMakesRoom(g, kOrdersFrom, 2, out)) return out;
    // Those who have lain there long enough get up for an order, as they did for the banner, and sooner: an order needs somebody who carries it out.
    if (CallMen(g.world, g.def, g.me.id, g.Ticks("order_rise", 480), BlackBannerNow(g.def.tuning, g.Grown()).share) > 0) { g.State() = "genkei_calls"; g.memory.heard = g.now + kCallsFor; return GenkeiBides(g); }
    const bool men = !MenWhoStand(g.world, g.def, g.me.id, g.foe.position).empty();
    if (g.me.phase == Phase::Guard) return {CommandKind::ReleaseGuard, {}, {}};
    const GenkeiOrderDef& next = OrderListed(g.Has(kHasSent) ? OrderKind::Volley : NextOrder(g, men));
    if (next.kind == OrderKind::Volley && men && g.Counted(kGenkeiHides) + 1 >= g.Ticks("hides", 2) && !g.Has(kHasSent) && std::any_of(g.world.Props().begin(), g.world.Props().end(), [&](const Prop& p) { return p.id == g.memory.thing && LengthOf(p.position - g.foe.position) < p.def.radius + 1.6f; })) {
        SendRound(g.world, g.def, g.me.id, g.memory.thing, kRoundFor);                   // he stands there again already
        g.Note(kHasSent);
        g.Do(kGenkeiSends, kFlankFor, "genkei_flank");
        return Face(g.toward);
    }
    const float slow = g.Has(next.bit) ? 1.0f : kGenkeiFirstTime;
    g.Note(next.bit);
    g.Forget(kOrderHurt | kOrderMet | kOrderHid | kOrderAgain | kHasSent | kCameHimself);
    g.Count(kGenkeiBefore, static_cast<int>(next.kind), 3);
    g.memory.beat = {g.now, static_cast<Tick>(next.kind)};
    g.Do(kGenkeiOrders, 3, next.state);
    if (next.kind == OrderKind::Volley) LightLanes(g, static_cast<Tick>(static_cast<float>(GenkeiMove(g, next.move).startup) * slow + 0.5f), false);
    // His own blade lies across before him: whoever runs up to him while he speaks has not answered.
    MenListen(g, next, static_cast<Tick>(static_cast<float>(GenkeiMove(g, next.move).startup) * slow + 0.5f));
    g.me.def.moves[static_cast<std::size_t>(FindMove(g.me.def, next.move))].keepsGuard = true;
    Command command{CommandKind::Attack, g.me.facing, next.move};
    command.slow = slow;
    return command;
}

// ---- The fifth part: nothing at all ----------------------------------------------------------------------------------------------------

struct GenkeiQuestionDef { const char* move; const char* state; };
constexpr GenkeiQuestionDef kGenkeiQuestions[kFour] = {{"move_genkei_five_cut", "genkei_five_cut"}, {"move_genkei_five_fall", "genkei_five_fall"}, {"move_genkei_five_sweep", "genkei_five_sweep"}, {"move_genkei_five_seize", "genkei_five_seize"}};

// The how manieth of this string. His own copy of the blow ends on the beat, and the last one stays open longer.
Command PutsQuestion(GenkeiLook& g, int number) {
    const GenkeiQuestionDef& one = kGenkeiQuestions[(g.memory.thing >> (2 * number)) & 3];
    const float slow = g.Has(kSawTheFour) ? 1.0f : kGenkeiFirstTime;
    MoveDef& move = g.me.def.moves[static_cast<std::size_t>(FindMove(g.me.def, one.move))];
    const Tick startup = static_cast<Tick>(static_cast<float>(move.startup) * slow + 0.5f), every = static_cast<Tick>(g.Number("question_every", 60.0f) * slow + 0.5f);
    move.recovery = number == kFour - 1 ? g.Ticks("last_recovery", 54) : std::max(every - startup - move.active, 1);
    move.keepsGuard = true;                                                              // he gives nothing away for a blow that has not been answered
    g.Count(kGenkeiQuestion, number + 1);
    g.Forget(kFiveHurt | kFiveMet | kFiveDodged | kFiveJudged);
    g.State() = one.state;
    g.memory.timer = g.now + 3;
    Command command{CommandKind::Attack, move.tracking > 0 ? g.me.facing : g.toward, move.id};
    command.slow = slow;
    return command;
}

// Between two strings his guard is up, as soon as the player is near.
Command GenkeiComes(GenkeiLook& g) {
    if (g.distance > kGenkeiNear + 0.4f) return GenkeiCloses(g, kAsksFrom - 0.1f);
    return GenkeiShields(g, g.distance <= kAsksFrom - 0.1f ? g.me.position : g.foe.position);
}

Command ThinkGenkeiAlone(GenkeiLook& g) {
    Command out;
    if (g.memory.step == kGenkeiBegins) PutEverythingAway(g.world, g.def, g.me.id);         // at once: nobody of his strikes any more while he goes and stands there
    if (GenkeiBegins(g, out)) return out;
    if (g.memory.step == kGenkeiHops) { g.Do(kGenkeiPutsAway, kPutsAwayFor, "genkei_alone"); return Stand(g.me); }
    if (g.memory.step == kGenkeiPutsAway) {
        if (!g.Over()) return g.Ready() ? GenkeiShields(g, g.me.position) : Command{};       // his blade lies across before him meanwhile
        g.memory.nextThink = g.now;
        g.memory.step = kGenkeiWaits;
    }
    if (g.memory.step == kGenkeiFour) {
        for (const CombatEvent& e : g.world.Events()) {
            if (e.attacker != g.me.id || e.target != g.foe.id) continue;
            if (std::none_of(std::begin(kGenkeiQuestions), std::end(kGenkeiQuestions), [&](const GenkeiQuestionDef& one) { return e.moveId == one.move; })) continue;
            const bool met = e.outcome == HitOutcome::Parried || e.outcome == HitOutcome::Dodged || e.outcome == HitOutcome::PerfectDodge || (e.outcome == HitOutcome::Blocked && e.moveId != "move_genkei_five_fall");
            g.Note(met ? kFiveMet : kFiveHurt);
        }
        // A dodge that has carried him out of reach answers as well as one through the blade; the sweep alone wants to be met. Whoever only walks away from him has answered nothing.
        const MoveDef* blow = CurrentMove(g.me);
        if (blow && (g.me.phase == Phase::Startup || g.me.phase == Phase::Active) && g.foe.phase == Phase::Dodge && blow->id != "move_genkei_five_sweep") g.Note(kFiveDodged);
        if (g.me.phase == Phase::Recovery && !g.Has(kFiveJudged)) {
            g.Note(kFiveJudged);
            const bool right = g.Has(kFiveMet) || (g.Has(kFiveDodged) && !g.Has(kFiveHurt));
            if (right) g.Count(kGenkeiRight, g.Counted(kGenkeiRight) + 1);
            g.me.action.open = right;                                                    // behind a blow that has been answered he is open until the next one, longest behind the last
        }
        if (g.me.phase == Phase::Broken) { g.State() = "genkei_alone"; g.Note(kSawTheFour); g.Rests(kAloneRest / 2); return {}; }
        const int put = g.Counted(kGenkeiQuestion);
        if (put == kFour && g.me.phase == Phase::Recovery && g.Counted(kGenkeiRight) >= kFour) {          // the fourth is over: all of them
            g.Note(kSawTheFour);
            EndSwing(g.world, g.me.id);
            GenkeiHalts(g, kGenkeiOpen, g.Ticks("answered_ticks", 150), "genkei_answered");
            return {};
        }
        if (GenkeiGoesOn(g, false, out) || !g.Over()) return out;
        if (put < kFour) return PutsQuestion(g, put);
        g.Note(kSawTheFour);
        g.State() = "genkei_alone";
        g.Rests(kAloneRest);
    }
    if (g.memory.step == kGenkeiOpen) {
        if (!g.Over() || !g.Ready()) return {};
        g.State() = "genkei_alone";
        g.Rests(kAloneRest / 2);
    }
    // One question of his own, for whoever has been where his son stands. His sword stays down for it; whoever strikes at him now has answered.
    if (g.memory.step == kGenkeiWaits && g.Has(kSawTheFour) && !g.Has(kHasAsked) && g.Ready() && g.Ticks("asks_ticks", 0.0f) > 0) {
        g.Note(kHasAsked);
        g.Do(kGenkeiAsks, g.Ticks("asks_ticks", 0.0f), "genkei_asks");
        g.memory.lastPosition = {g.me.health, g.me.posture};
        return Stand(g.me);
    }
    if (g.memory.step == kGenkeiAsks) {
        const bool struck = g.me.health < g.memory.lastPosition.x || g.me.posture > g.memory.lastPosition.y + 0.01f || g.Struck();
        g.memory.lastPosition.y = g.me.posture;
        if (!g.Over() && !struck) return Stand(g.me);
        g.State() = "genkei_alone";
        g.memory.nextThink = g.now;
        g.memory.step = kGenkeiWaits;
    }
    if (!g.Ready()) return {};
    g.State() = "genkei_alone";
    const float from = g.now - g.memory.nextThink < kAsksAnyway ? kAsksFrom : kAsksFar;
    if (g.now < g.memory.nextThink || g.distance > from || DotOf(g.me.facing, g.toward) < kGenkeiFront) return GenkeiComes(g);
    int all[kFour] = {0, 1, 2, 3};
    g.memory.thing = 0;
    for (int i = 0; i < kFour; ++i) { std::swap(all[i], all[i + static_cast<int>(g.rng.Below(static_cast<std::uint32_t>(kFour - i)))]); g.memory.thing |= all[i] << (2 * i); }
    g.memory.step = kGenkeiFour;
    g.memory.beat.from = g.now;
    g.Count(kGenkeiRight, 0);
    return PutsQuestion(g, 0);
}

// What is the same in every part: whom he looks at, and what there is when he has fallen or stands alone.
using GenkeiPart = Command (*)(GenkeiLook&);
template <GenkeiPart part> Command ThinkGenkei(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng) {
    Fighter* me = world.FindMutable(self);
    if (!me || !Alive(*me)) {
        std::vector<HazardId> lanes;
        for (const Hazard& hazard : world.Hazards()) if (hazard.def.lane && hazard.def.owner == self) lanes.push_back(hazard.id);
        for (const HazardId id : lanes) world.RemoveHazard(id);
        memory.mechanicState.clear();
        return {};
    }
    const Fighter* foe = LivingFoe(world, *me, target);
    if (!foe) { memory.mechanicState.clear(); return Stand(*me); }
    me->volleyTaken = memory.mechanicState == "genkei_beaten" ? 1.0f : Tuned(def.tuning, "volley_share", 1.0f);          // he knows the word and turns aside; only when he stands there beaten it gets him whole
    GenkeiLook g{def, memory, world, rng, *me, *foe, world.Now(), UnitOr(foe->position - me->position, me->facing), LengthOf(foe->position - me->position)};
    return part(g);
}

}  // namespace

std::vector<MechanicDef> MechanicsOfGenkei() {
    const std::string learns = "learn_ticks";                               // so long at the beginning of a part he shows only what is new in it
    const std::vector<std::string> cuts{"move_genkei_cut_1"};
    const auto with = [&](std::vector<std::string> own) { own.push_back(learns); own.push_back("worn_share"); own.push_back("volley_share"); return own; };         // worn_share: see Worn
    return {
        {"genkei_brace", ThinkGenkei<ThinkGenkeiBrace>, {}, {BossRole::Stuck}, {"move_genkei_brace", "move_genkei_thrust_1", "move_genkei_charge"},
            with({"brace_turn",                                             // degrees a second while he braces
                  "open_brace", "open_thrust", "open_charge"})},            // ticks for which he stands open: after the brace, after the third thrust, after a charge that was braced
        {"genkei_read", ThinkGenkei<ThinkGenkeiRead>, {}, {}, {"move_genkei_cut_1", "move_genkei_answer"},
            with({"read_window", "read_posture"})},                         // see Reading
        {"genkei_banner", ThinkGenkei<ThinkGenkeiBanner>, {}, {}, {"move_genkei_plant", "move_genkei_cut_1"},
            with({"circle", "circle_step", "circle_regen", "pole_hits", "pole_ticks", "rise_after", "rise_share", "rise_step",
                  "circle_posture",                                         // in his circle he takes only this share of all posture damage
                  "watch_turn",                                             // ... and turns by so many degrees a second
                  "stands_ticks",                                           // so long it stands without anybody doing anything about it, and then it grows
                  "plants_again",                                           // from the end of his daze until he goes to plant the next one
                  "lure_ticks"})},                                          // whoever stays outside of the circle for so long draws him out
        {"genkei_order", ThinkGenkei<ThinkGenkeiOrder>, {}, {}, {"move_genkei_volley", "move_genkei_rush", "move_genkei_guard", "move_genkei_cut_1"},
            with({"beaten_ticks", "slow_ticks",                             // he stands open for so long when his order has been beaten, and when it has come to nothing by itself
                  "listens_ticks",                                          // see HearNames
                  "watch_turn",                                             // degrees a second, all the time: whoever leads men looks everywhere
                  "order_rise",                                             // his men get up for an order when they have lain there for so long
                  "hides",                                                  // the how manieth time somebody waits for a volley behind the same pillar the men go round it
                  "comes_himself"})},                                       // so many of his orders beaten, and whoever has none left meets him in person before the next
        {"genkei_alone", ThinkGenkei<ThinkGenkeiAlone>, {}, {}, {"move_genkei_five_cut", "move_genkei_five_fall", "move_genkei_five_sweep", "move_genkei_five_seize"},
            with({"question_every", "answered_ticks", "last_recovery", "asks_ticks"})}};
}

}  // namespace hata::ai_detail
