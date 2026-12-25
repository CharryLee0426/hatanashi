// The three ordinary enemies of chapter 3: the swordsman, the man who hides and the catcher. Owner: package W3b. DESIGN.md 3.1 to 3.3 has the
// numbers and what the right answer to each of them is, ARCHITECTURE.md 11.3 how a brain is built, 12.1 every name that is used here.
//
// BrainMemory.mechanicState:
//   "duelist_held"     he holds his blade up and does not strike; "duelist_drop" his shoulder falls, now it comes; "duelist_caught" he has caught the
//                      third blow in a row and answers it; "duelist_waits" another swordsman is at it, he watches from 5 metres; "duelist_lead" the next
//                      blade is his, while two of them take turns
//   "ambusher_hide"    he crouches and waits for a back, Fighter::unseen is true; "ambusher_scrape" he has pushed off; "ambusher_vanish" he goes back there
//   "grappler_level"   the fork follows the player; "grappler_fixed" it does not any more, the moment to step aside; "grappler_hold" he has somebody
//                      on it; "grappler_rope" he swings the rope
//
// Two swordsmen who are the last of their side do not wait for one another: they take turns with single cuts, move_duelist_cut_1 without what
// follows it, on one BeatClock of `pair_beat` ticks: A B A, a rest of 90, B A B. That is the first phase of the twins, and the crossing in the town is
// where it is learned. Where somebody can crouch: HidingPlaces in AiShared.h. The turns of the three are told apart by TakeTurn itself (TurnKind).
//
// What they keep in BrainMemory beside nextThink. `timer` is the tick before which nobody asks for a turn again, if nothing else is said:
//   swordsman: step 1 or 2 = he steps in, for the three cuts or to hold one, until `timer` at most. lastPosition: no place, but the way he looks; who
//              walks round the player faces him, though Fighter::facing says where he goes. thing: the swing of the player that he has judged.
//              chargeLanded: he catches that one. count: so many he has caught in a row, other: the tick of the last one. beat: the common one
//   ambusher:  step 1 = he goes to his place, until `timer` at most; 2 = he crouches there; 3 = he runs up from in front, until `timer`.
//              lastPosition: his place. thing: he does not come before this tick, 0 = he has just arrived. count: for so long he has been looked at,
//              and on the way to his place how far it was when he last came on. other: since when he has been able to come and has not, while he
//              crouches, and on the way there when he last came on; beat.from: the same as the first while he is in the open, where lastPosition and
//              other tell whether he comes on, see IsStuck
//              chargeLanded: he has slipped away and has not struck since
//   grappler:  beat.from: no rope before it, 0 = he has just arrived. thing: since when he has had the player in reach and waited for somebody else to begin
//              count: 1 = there is no way to his side, so he comes straight at him. lastPosition, other: whether he comes on, see IsStuck
#include "AiShared.h"

namespace hata::ai_detail {
namespace {

// ---- What the three have in common -----------------------------------------------------------------------------------------------

const MoveDef* HisMove(const Mind& m, const char* id) { return MoveAt(m.me->def, FindMove(m.me->def, id)); }
bool IsInMove(const Fighter& f, const char* id) { const MoveDef* now = CurrentMove(f); return now && now->id == id; }
bool HasInReach(const Mind& m, const MoveDef& move) { return m.distance <= ReachOf(move, m.foe->def.radius) - kReachMargin; }
bool IsComrade(const Mind& m, const Fighter& f) { return f.id != m.me->id && f.team == m.me->team && Alive(f); }
bool IsLikeHim(const Mind& m, const Fighter& f) { return IsComrade(m, f) && f.def.id == m.me->def.id; }
bool StrikesWithBlade(const MoveDef& move) { return Harmful(move) && move.projectileSpeed <= 0.0f && move.blast.radius <= 0.0f; }
bool FightsInStrings(const Fighter& f) { return std::any_of(f.def.moves.begin(), f.def.moves.end(), [](const MoveDef& move) { return !move.next.empty(); }); }

// Where somebody goes who would like to go `wish`, when a circle is about to go off: out of it, and in any case not into one.
Vec2 ClearOfCircles(const Mind& m, Vec2 wish, bool& inside) {
    constexpr float kSpare = 0.25f, kHeeds = 0.7f;
    inside = false;
    Vec2 out;
    for (const Hazard& hazard : m.world.Hazards()) {
        if (hazard.def.lane || hazard.def.harms == Harms::Player || hazard.age >= hazard.def.warn + hazard.def.active) continue;
        const Vec2 offset = m.me->position - hazard.def.from, away = UnitOr(offset, m.toward * -1.0f);
        const float gap = LengthOf(offset) - m.me->def.radius - hazard.def.radius - kSpare, inward = DotOf(wish, away * -1.0f);
        if (gap < 0.0f) { out = out + away; inside = true; }
        else if (gap < kHeeds && inward > 0.0f) wish = wish + away * inward;
    }
    return inside ? UnitOr(out, m.toward * -1.0f) : wish;
}
// Whether a circle is about to go off where he would come down.
bool LandsInAFire(const Mind& m, Vec2 at) {
    constexpr float kSpare = 0.25f;
    return std::any_of(m.world.Hazards().begin(), m.world.Hazards().end(), [&](const Hazard& hazard) {
        return !hazard.def.lane && hazard.def.harms != Harms::Player && hazard.age < hazard.def.warn + hazard.def.active && LengthOf(at - hazard.def.from) < hazard.def.radius + m.me->def.radius + kSpare;
    });
}
// Goes there, or turns to the player when there is nowhere to go.
Command GoesOrFaces(const Mind& m, Vec2 wish) {
    bool inside = false;
    wish = ClearOfCircles(m, wish, inside);
    return LengthOf(wish) < 0.05f ? Face(m.toward) : Walk(wish);
}
// The way to a place, slower on the last steps.
Vec2 WayTo(const Mind& m, Vec2 place) {
    const Vec2 offset = place - m.me->position;
    const float away = LengthOf(offset);
    return away < 0.12f ? Vec2{} : UnitOr(offset, {}) * std::min(away * 3.0f, 1.0f);
}
// The same for somebody who does not want to pass the player: where the straight way would take him nearer than `keep`, he goes round.
Vec2 WayRound(const Mind& m, Vec2 place, float keep) {
    const Vec2 offset = place - m.me->position, way = UnitOr(offset, m.toward), foe = m.toward * m.distance;
    const float along = DotOf(foe, way);
    if (along <= 0.0f || along >= LengthOf(offset) || std::fabs(CrossOf(way, foe)) >= keep) return WayTo(m, place);
    const Vec2 left{-m.toward.y, m.toward.x};
    return UnitOr(left * (DotOf(left, offset) >= 0.0f ? 1.0f : -1.0f) + m.toward * std::clamp(m.distance - keep, -1.0f, 0.5f), left);
}
// Prowl from AiShared.h for a ring that is not the one in the data.
Vec2 RoundAt(const Mind& m, float distance, float slack, float drift) {
    const float off = m.distance - distance;
    const Vec2 radial = off > slack ? m.toward : off < -slack ? m.toward * -1.0f : Vec2{}, wish = radial + Around(m) * drift + Separation(m.world, *m.me);
    return LengthOf(wish) < 0.05f || off > slack + 1.5f || off < -slack ? wish : UnitOr(wish, m.toward) * drift;
}
// He wants to go somewhere and has not come on for half a second: a wall, a rail or somebody is in his way. It keeps in lastPosition where he was when he
// last came on, and in `other` when that was, so it is only for a brain that does not need these two while he walks.
bool IsStuck(const Mind& m, Vec2 wish) {
    constexpr float kWants = 0.3f, kComesOn = 0.25f;
    constexpr Tick kFor = 30;
    if (LengthOf(wish) < kWants || LengthOf(m.me->position - m.memory.lastPosition) > kComesOn) { m.memory.lastPosition = m.me->position; m.memory.other = m.now; }
    return m.now - m.memory.other >= kFor;
}
Tick UpTo(Rng& rng, Tick most) { return static_cast<Tick>(rng.Below(static_cast<std::uint32_t>(most) + 1)); }

// ---- 城下剑客 ----------------------------------------------------------------------------------------------------------------------

constexpr int kStepsIn = 1, kStepsInToHold = 2;
constexpr Tick kStepsInFor = 75;
constexpr Tick kSwordPause = 40;                // from the end of a string to the next one, and up to as many more
constexpr int kEnough = 3;                      // the blow in a row that he answers
constexpr Tick kInARow = 300;                   // so long he remembers a blow that he has caught, if no blade of his meets the player meanwhile
constexpr Tick kAnswersWithin = 30;             // after the last of them; when he cannot by then he lets it be
constexpr Tick kOffTheBeat = 12;                // so far from a blade of the two who take turns his answer falls
constexpr Tick kKeepsUp = 10;                   // so long into the player's recovery he leaves his guard up
constexpr float kBeforeHisEyes = 0.25881905f;   // 75 degrees to either side, as wide as a guard
constexpr float kLetsGo = 0.3f;                 // so far out of reach of the next cut he does not follow through: whoever steps back finds no open swordsman ...
constexpr Tick kComesAgain = 18;                // ... but one who comes after him, so many ticks later
constexpr Tick kGathers = 90;                   // from the moment when two are left to their first blade
constexpr float kLeadsFrom = 1.9f, kFollowsFrom = 2.5f;     // metres to the player: whose blade is next stands half a step nearer

// The other one, when two swordsmen are all that is left of their side.
const Fighter* LastPartner(const Mind& m) {
    const Fighter* partner = nullptr;
    for (const Fighter& f : m.world.Fighters()) {
        if (!IsComrade(m, f)) continue;
        if (partner || !IsLikeHim(m, f)) return nullptr;
        partner = &f;
    }
    return partner;
}
// One against one: whichever of them is nearest to the player has him. It goes by what everybody sees, so all of them come to the same answer.
bool LeavesHimToAnother(const Mind& m) {
    constexpr float kIsAtIt = 1.5f;
    const auto claim = [&](const Fighter& f) { return LengthOf(f.position - m.foe->position) - (CurrentMove(f) ? kIsAtIt : 0.0f); };
    const float mine = claim(*m.me);
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return IsLikeHim(m, f) && (claim(f) < mine || (claim(f) == mine && f.id < m.me->id)); });
}

// Whose blade a beat is: A B A, one empty, B A B, one empty. -1 = nobody's, 0 = that of the one with the lower number, 1 = of the other.
int WhoseBeat(int beat) { return beat < 0 || beat % 4 == 3 ? -1 : (beat / 4 + beat % 4) % 2; }
// Whether the next blade to fall after this tick is his.
bool IsHisNext(const BeatClock& beat, Tick now, int who) {
    const Tick next = beat.Next(now);
    const int one = WhoseBeat(beat.Count(next));
    return (one >= 0 ? one : WhoseBeat(beat.Count(next + beat.every))) == who;
}

// The player has begun a blow: he decides once whether he catches it. Only one that comes at him and that he sees coming.
void JudgeBlow(Mind& m) {
    const Fighter& foe = *m.foe;
    const MoveDef* his = CurrentMove(foe);
    if (!his || (foe.phase != Phase::Startup && foe.phase != Phase::Active) || !StrikesWithBlade(*his) || foe.action.swing == m.memory.thing) return;
    m.memory.thing = foe.action.swing;
    const bool seen = DotOf(m.memory.lastPosition, m.toward) >= kBeforeHisEyes, meant = DotOf(foe.facing, m.toward) < -0.3f && m.distance <= ReachOf(*his, m.me->def.radius) + 0.5f;
    // Once he has caught three he does not let go of the rest of that string: his answer comes when it is over.
    m.memory.chargeLanded = seen && meant && (m.memory.count >= kEnough || m.rng.Unit() < Tuned(m.def.tuning, "guard_share", 0.8f));
}
// As long as that blow is on its way, and for a moment after it.
bool CatchesBlow(const Mind& m) {
    const Fighter& foe = *m.foe;
    const MoveDef* his = CurrentMove(foe);
    if (!his || !m.memory.chargeLanded || foe.action.swing != m.memory.thing) return false;
    if (his->next.empty()) return foe.phase != Phase::Recovery && !m.world.HasMet(foe.id, m.me->id);        // the last of a string: nothing comes after it
    return foe.phase != Phase::Recovery || RecoveryTick(foe) < kKeepsUp;
}
bool IsHeavy(const MoveDef* move) { return move && move->telegraph == Telegraph::Heavy; }
// How many he has caught in a row. Whoever cuts twice, runs away and comes back is still counting: only a blade of his own that has met the player ends
// the row, or a blow that he has not caught, or time. A heavy one is enough by itself, for three of them break his guard.
void CountCaught(Mind& m) {
    for (const CombatEvent& e : m.world.Events()) {
        if (m.foe && e.attacker == m.me->id && e.target == m.foe->id) m.memory.count = 0;
        if (e.target != m.me->id) continue;
        if (e.outcome == HitOutcome::Blocked) {
            m.memory.count = m.now - m.memory.other > kInARow ? 1 : m.memory.count + 1;
            if (m.foe && IsHeavy(MoveAt(m.foe->def, FindMove(m.foe->def, e.moveId)))) m.memory.count = std::max(m.memory.count, kEnough);
            m.memory.other = m.now;
        }
        else if (e.outcome == HitOutcome::Hit || e.outcome == HitOutcome::PostureBroken) m.memory.count = 0;
    }
    if (m.now - m.memory.other > kInARow) m.memory.count = 0;
}
// A heavy blow shows for long and costs his guard as much as four light ones. When there is time to get out of its reach he steps back and does not
// catch it. Asked anew on every tick: with a wall behind him it says no as soon as he is stuck, and he still raises his guard.
bool GetsOutOf(const Mind& m, float& reach) {
    constexpr float kSpare = 0.1f;
    const Fighter& foe = *m.foe;
    const MoveDef* his = CurrentMove(foe);
    if (!IsHeavy(his) || !m.memory.chargeLanded || foe.action.swing != m.memory.thing || (foe.phase != Phase::Startup && foe.phase != Phase::Active)) return false;
    const bool strikes = foe.phase == Phase::Active;
    const Tick left = strikes ? 0 : foe.action.startup - foe.phaseTick;
    reach = kSpare + m.me->def.radius + his->range + (strikes ? his->lunge * static_cast<float>(his->active - foe.phaseTick) / static_cast<float>(std::max(his->active, 1)) : his->lunge);
    return m.distance + m.me->def.moveSpeed * static_cast<float>(left) * kFixedDt >= reach;
}
// It has gone past him, and whoever has struck it stands there with his blade down.
void NoteTheMiss(Mind& m) {
    const Fighter& foe = *m.foe;
    if (!m.memory.chargeLanded || foe.phase != Phase::Recovery || foe.action.swing != m.memory.thing || !IsHeavy(CurrentMove(foe)) || m.world.HasMet(foe.id, m.me->id)) return;
    m.memory.chargeLanded = false;
    m.memory.count = std::max(m.memory.count, kEnough);
    m.memory.other = m.now;
}

Command ThinkDuelist(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    if (m.moment == Moment::Gone) return {};
    const MoveDef *cut = HisMove(m, "move_duelist_cut_1"), *held = HisMove(m, "move_duelist_held"), *riposte = HisMove(m, "move_duelist_riposte");
    CountCaught(m);
    // Whoever is not busy with his blade turns to the player as he walks, at the pace at which he turns.
    memory.lastPosition = m.moment == Moment::Free ? TurnTowards(memory.lastPosition, m.toward, m.me->def.turnDegreesPerSecond * kFixedDt) : m.me->facing;

    const Fighter* partner = m.foe ? LastPartner(m) : nullptr;
    if (!partner) memory.beat = {};
    else if (memory.beat.every == 0) memory.beat = {m.now + kGathers, std::max(ToTicks(Tuned(def.tuning, "pair_beat", 45)), 1)};
    const int who = partner && partner->id < self ? 1 : 0;
    const bool leads = partner && IsHisNext(memory.beat, m.now, who);

    if (m.moment == Moment::Alone) return Stand(*m.me);
    if (m.moment == Moment::Swinging) {
        const bool stillUp = m.me->phase == Phase::Startup && m.me->phaseTick + 1 < m.me->action.tracking;
        if (held && IsInMove(*m.me, "move_duelist_held")) memory.mechanicState = stillUp ? "duelist_held" : "duelist_drop";
        else if (partner) memory.mechanicState = leads ? "duelist_lead" : "";
        return m.foe && StillTracking(*m.me) ? Face(m.toward) : Command{};
    }
    const auto swing = [&](const MoveDef& move) {
        memory.step = 0;
        memory.timer = m.now + Total(move) + kSwordPause + UpTo(rng, kSwordPause);
        return Command{CommandKind::Attack, m.toward, move.id};
    };
    if (m.moment == Moment::Struck) {
        if (m.me->phase == Phase::Recovery) memory.mechanicState = leads ? "duelist_lead" : "";
        const MoveDef* next = !partner && m.foe ? NextInString(*m.me) : nullptr;
        if (!next) return {};
        if (m.distance > ReachOf(*next, m.foe->def.radius) + kLetsGo) { memory.timer = m.now + kComesAgain; return {}; }
        swing(*next);
        return {CommandKind::Attack, m.me->facing, next->id};                           // he turns only as far as the tracking lets him: whoever has got past him is safe
    }

    JudgeBlow(m);
    NoteTheMiss(m);
    float reach = 0.0f;
    const bool stepsOut = GetsOutOf(m, reach), catches = !stepsOut && CatchesBlow(m), waits = !partner && LeavesHimToAnother(m);
    memory.mechanicState = leads ? "duelist_lead" : waits ? "duelist_waits" : "";
    bool inside = false;
    ClearOfCircles(m, {}, inside);

    if (partner) {
        // The two never ask whether they feel like it: whoever stands where he can strike on his beat strikes, and otherwise the beat stays empty.
        memory.step = 0;
        const Tick lands = m.now + 1 + (cut ? cut->startup : 0);
        if (cut && !inside && memory.beat.On(lands) && WhoseBeat(memory.beat.Count(lands)) == who && HasInReach(m, *cut) && TakeTurn(m, *cut)) return swing(*cut);
    }
    if (memory.count >= kEnough && !catches && !stepsOut) {
        // The player has nothing more to follow with: now it is his turn, for he has waited for this one. Two who take turns do it between two beats.
        const Tick lands = m.now + 1 + (riposte ? riposte->startup : 0), next = partner ? memory.beat.Next(lands - 1) - lands : kOffTheBeat;
        const bool apart = !partner || (next >= kOffTheBeat && memory.beat.every - next >= kOffTheBeat);
        if (riposte && !inside && apart && HasInReach(m, *riposte) && TakeTurn(m, *riposte)) {
            memory.count = 0;
            const Command answer = swing(*riposte);
            memory.mechanicState = "duelist_caught";
            return answer;
        }
        if (m.now - memory.other > kAnswersWithin) memory.count = 0;                    // others are at it, or he has gone: then not
    }
    if (catches) {
        memory.step = 0;
        return {CommandKind::Guard, m.toward, {}};
    }
    if (m.me->phase == Phase::Guard) return {CommandKind::ReleaseGuard, {}, {}};
    if (stepsOut) {
        memory.step = 0;
        return m.distance < reach ? GoesOrFaces(m, m.toward * -1.0f) : Face(m.toward);
    }

    if (partner) return GoesOrFaces(m, WayTo(m, SideSpot(*m.me, *m.foe, partner->position, 60.0f, 110.0f, leads ? kLeadsFrom : kFollowsFrom)));
    if (waits) {
        memory.step = 0;
        return GoesOrFaces(m, RoundAt(m, Tuned(def.tuning, "waits_at", 5.0f), 0.5f, 0.35f));
    }
    if (memory.step != 0) {
        const MoveDef* wanted = memory.step == kStepsInToHold ? held : cut;
        if (wanted && !inside && m.now < memory.timer && HoldTurn(m)) {
            if (!HasInReach(m, *wanted)) return GoesOrFaces(m, m.toward + Separation(world, *m.me) * 0.5f);
            if (TakeTurn(m, *wanted)) {
                const bool holds = memory.step == kStepsInToHold;
                const Command blow = swing(*wanted);
                if (holds) memory.mechanicState = "duelist_held";
                return blow;
            }
        }
        memory.step = 0;
        memory.timer = m.now + kSwordPause / 2;
    }
    if (cut && !inside && m.distance < def.preferredRange + 1.5f && WantsTurn(m) && HoldTurn(m)) {
        memory.step = held && rng.Unit() < Tuned(def.tuning, "held_share", 0.3f) ? kStepsInToHold : kStepsIn;
        memory.timer = m.now + kStepsInFor;
    }
    return GoesOrFaces(m, RoundAt(m, def.preferredRange, 0.4f, 0.4f));
}

// ---- 乱波 --------------------------------------------------------------------------------------------------------------------------

constexpr int kGoesHome = 1, kCrouches = 2, kRunsUp = 3;
constexpr Tick kGoesHomeFor = 300, kRunsUpFor = 80;
constexpr Tick kPushesFor = 45;                 // so long he tries to get to his place without coming on ...
constexpr int kComesOnBy = 25;                  // ... that is by so many centimetres
constexpr Tick kSettles = 50;                   // from his arrival, or from the moment when he had to come out, to the first leap at the earliest
constexpr Tick kRestless = 300;                 // so long he crouches in vain, then he comes out whether the player looks at him or not
constexpr Tick kTriesFor = 240;                 // so long he looks for the back of somebody who has a wall behind him, then he comes from in front
constexpr float kLooksAtCos = 0.76604444f;      // 40 degrees: whom the player has before his eyes
constexpr float kLooksAsFarAs = 10.0f;
constexpr float kIsFound = 2.6f;                // so near the player finds him, wherever he crouches
constexpr float kKeepsOff = 3.5f;               // metres from the player on his way round him
constexpr float kIsSought = 5.0f;               // whoever comes nearer than this and looks at him is looking for him
constexpr float kLikeItself = 0.05f;            // metres: the same place
constexpr float kInHisPlace = 0.6f;             // whoever has been pushed farther away from it than this is not hidden any more
constexpr float kTaken = 1.2f;                  // so near a place somebody else has it
constexpr Tick kWaitsForTheThird = 200;         // so long he waits for a swordsman to begin a string, once he could leap

bool IsLookedAt(const Mind& m) { return m.distance < kLooksAsFarAs && DotOf(m.foe->facing, m.toward) < -kLooksAtCos; }
bool HasHisBack(const Mind& m) { return DotOf(m.foe->facing, m.toward * -1.0f) < RotationOf(std::clamp(Tuned(m.def.tuning, "behind_degrees", 100.0f), 0.0f, 180.0f)).cos; }

// Where he can go to hide: the nearest place, but none that is taken, none beside the player, and none for which he would have to run past him.
// `elsewhere`: not where he is now, for there he has been seen.
bool FindsAPlace(const Mind& m, bool elsewhere, Vec2& found) {
    constexpr float kTooNear = 3.5f, kPassesHim = 1.8f, kWorse = 8.0f, kHere = 2.0f;
    bool any = false;
    float best = 0.0f;
    for (const PointDef& place : HidingPlaces(m.world)) {
        const Vec2 way = place.at - m.me->position;
        const float length = LengthOf(way);
        const bool taken = std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) {
            const float his = LengthOf(place.at - f.position);
            return IsLikeHim(m, f) && (his < kTaken || (his < length && his < 4.0f && !CurrentMove(f)));
        });
        if (taken || (elsewhere && length < kHere)) continue;
        const Vec2 unit = UnitOr(way, m.me->facing), foe = m.foe->position - m.me->position;
        const float along = DotOf(foe, unit), aside = std::fabs(CrossOf(unit, foe));
        float costs = length;
        if (LengthOf(place.at - m.foe->position) < kTooNear) costs += kWorse;
        if (along > 0.0f && along < length && aside < kPassesHim) costs += kWorse;
        if (!any || costs < best) { any = true; best = costs; found = place.at; }
    }
    return any;
}
bool IsStillAPlace(const Mind& m, Vec2 at) {
    const std::vector<PointDef> places = HidingPlaces(m.world);
    return std::any_of(places.begin(), places.end(), [&](const PointDef& place) { return LengthOf(place.at - at) < kLikeItself; });
}

// Another one has been quicker and crouches there already.
bool IsTaken(const Mind& m, Vec2 at) {
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return IsLikeHim(m, f) && f.unseen && LengthOf(f.position - at) < kTaken; });
}

// What the swordsman beside him is doing: he leaps with the last blade of a string, and does not spoil the first ones. Strings are told by `next`.
// Soon: somebody who fights in strings stands before the player and will begin one before long.
enum class Cue : std::uint8_t { Nothing, Soon, Wait, Now };
Cue CueOfOthers(const Mind& m) {
    constexpr Tick kInTime = 6;
    constexpr float kIsAtHim = 4.0f;
    Cue cue = Cue::Nothing;
    for (const Fighter& f : m.world.Fighters()) {
        if (!IsComrade(m, f) || IsLikeHim(m, f)) continue;
        if (cue == Cue::Nothing && FightsInStrings(f) && f.phase != Phase::Broken && LengthOf(f.position - m.foe->position) < kIsAtHim) cue = Cue::Soon;
        const MoveDef* move = CurrentMove(f);
        if (!move) continue;
        const bool last = move->next.empty() && std::any_of(f.def.moves.begin(), f.def.moves.end(), [&](const MoveDef& other) { return other.next == move->id; });
        if (last && f.phase == Phase::Startup && f.phaseTick < kInTime) return Cue::Now;
        if (!move->next.empty()) cue = Cue::Wait;
    }
    return cue;
}

Command ThinkAmbusher(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    const auto shows = [&](bool hidden) { if (Fighter* body = world.FindMutable(self)) body->unseen = hidden; };
    if (m.moment != Moment::Free) { shows(false); if (memory.step == 0 || memory.step == kGoesHome) memory.other = m.now; }          // he stands still because he strikes, not because something is in his way
    if (m.moment == Moment::Gone) return {};
    if (m.moment == Moment::Alone) return Stand(*m.me);
    const MoveDef *leap = HisMove(m, "move_ambusher_leap"), *low = HisMove(m, "move_ambusher_low_cut"), *vanish = HisMove(m, "move_ambusher_vanish");
    const Tick seen = ToTicks(Tuned(def.tuning, "seen_ticks", 20)), gone = ToTicks(Tuned(def.tuning, "gone_ticks", 180));
    if (m.moment == Moment::Swinging) return m.foe && StillTracking(*m.me) ? Face(m.toward) : Command{};
    const bool looked = m.foe && IsLookedAt(m);
    if (m.moment == Moment::Struck) {
        memory.mechanicState.clear();
        if (m.me->phase == Phase::Stagger || m.me->phase == Phase::Broken) memory.count = seen;        // whoever has struck him has seen him
        else if (looked) ++memory.count;
        return {};
    }

    const auto goHome = [&](bool elsewhere) {
        Vec2 place;
        memory.step = FindsAPlace(m, elsewhere, place) ? kGoesHome : 0;
        if (memory.step == kGoesHome) memory.lastPosition = place;
        memory.timer = memory.step == kGoesHome ? m.now + kGoesHomeFor : m.now;
        memory.count = memory.beat.from = 0;
        memory.other = m.now;
        return memory.step == kGoesHome;
    };
    const auto comesOut = [&] { memory.step = memory.count = memory.beat.from = 0; memory.lastPosition = m.me->position; memory.other = m.now; memory.mechanicState.clear(); shows(false); };
    const auto attack = [&](const MoveDef& move, const char* state) {
        comesOut();
        memory.chargeLanded = false;
        memory.timer = m.now + Total(move);
        memory.mechanicState = state;
        return Command{CommandKind::Attack, m.toward, move.id};
    };
    const Vec2 straight = m.toward * -1.0f;
    const auto wayOut = [&](Vec2 place) { const Vec2 way = UnitOr(place - m.me->position, straight); return DotOf(way, m.toward) > 0.2f ? straight : way; };       // never past the player: he goes round him later
    // Nobody else keeps the player busy. He runs faster than the player, so then he slips away once, and has to come at him before he may do it again.
    const bool byHimself = std::none_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) { return IsComrade(m, f) && !IsLikeHim(m, f); });
    const auto mayLeave = [&] { return vanish && !(byHimself && memory.chargeLanded) && !LandsInAFire(m, m.me->position + straight * std::fabs(vanish->lunge)); };
    const auto leaves = [&] {
        shows(false);
        Vec2 way = goHome(true) ? wayOut(memory.lastPosition) : straight;
        if (LandsInAFire(m, m.me->position + way * std::fabs(vanish->lunge))) way = straight;
        memory.thing = m.now + Total(*vanish) + gone;
        memory.chargeLanded = true;
        memory.mechanicState = "ambusher_vanish";
        return Command{CommandKind::Attack, way * -1.0f, vanish->id};
    };
    if (memory.thing == 0) { memory.thing = m.now + kSettles; goHome(false); }                             // he is there: first of all out of sight
    memory.mechanicState.clear();

    bool inside = false;
    ClearOfCircles(m, {}, inside);
    // Somebody has cut his shelf to pieces, or a pot lies there, or he has been pushed out from behind it.
    if (memory.step == kCrouches && (inside || !IsStillAPlace(m, memory.lastPosition) || LengthOf(memory.lastPosition - m.me->position) > kInHisPlace)) {
        comesOut();
        memory.thing = std::max(memory.thing, m.now + kSettles);
    }

    const bool ready = m.now >= memory.thing, back = HasHisBack(m);
    // He looks where the player will be, for whoever walks away from him is out of reach by the time he comes down.
    const Vec2 later = m.foe->position + (m.foe->phase == Phase::Idle || m.foe->phase == Phase::Guard ? m.foe->desiredVelocity : Vec2{}) * (static_cast<float>(leap ? leap->startup : 0) * kFixedDt);
    const bool leaps = leap && !inside && ready && back && m.distance >= Tuned(def.tuning, "leap_from", 3.0f) && m.distance <= Tuned(def.tuning, "leap_to", 6.0f)
        && LengthOf(later - m.me->position) <= ReachOf(*leap, m.foe->def.radius) - kReachMargin && !LandsInAFire(m, m.me->position + m.toward * std::min(leap->lunge, m.distance));
    const Cue cue = leaps ? CueOfOthers(m) : Cue::Nothing;
    const Tick able = memory.step == kCrouches ? memory.other : memory.beat.from;                       // since when he could come, 0 = since now
    const bool waits = cue == Cue::Wait || (cue == Cue::Soon && (able == 0 || m.now - able < kWaitsForTheThird));
    if (leaps && !waits && (cue == Cue::Now || WantsTurn(m)) && TakeTurn(m, *leap)) return attack(*leap, "ambusher_scrape");

    if (memory.step == kGoesHome) {
        if ((!IsStillAPlace(m, memory.lastPosition) || IsTaken(m, memory.lastPosition)) && !goHome(false)) return GoesOrFaces(m, RoundAt(m, def.preferredRange, 0.5f, 0.6f));
        const float left = LengthOf(memory.lastPosition - m.me->position);
        if (const int now = static_cast<int>(left * 100.0f); std::abs(now - memory.count) > kComesOnBy) { memory.count = now; memory.other = m.now; }
        if (left < 0.25f && !inside) { memory.step = kCrouches; memory.count = memory.other = 0; memory.timer = m.now; }
        else if (m.now < memory.timer && m.now - memory.other < kPushesFor) return GoesOrFaces(m, WayRound(m, memory.lastPosition, kKeepsOff));
        else comesOut();                                                                // something is in the way, or somebody who wants to get past him there
    }
    if (memory.step == kCrouches) {
        memory.count = looked && m.distance < kIsSought ? memory.count + 1 : 0;
        if (Vec2 other; ready && memory.count >= seen && FindsAPlace(m, true, other) && mayLeave()) return leaves();      // he slips away, but not twice running
        if (low && !back && m.distance < kIsFound && HoldTurn(m)) {                      // the player has found him: up, and at him
            comesOut();
            memory.step = kRunsUp;
            memory.timer = m.now + kRunsUpFor;
            return Face(m.toward);
        }
        if (!ready) memory.other = 0; else if (memory.other == 0) memory.other = m.now;
        // Too far away for a leap he has to come out first, but only behind a back.
        const bool creeps = back && m.distance > Tuned(def.tuning, "leap_to", 6.0f);
        if (!ready || (!creeps && m.now - memory.other < kRestless)) {
            memory.mechanicState = "ambusher_hide";
            shows(true);
            return Face(m.toward);
        }
        comesOut();
    }

    // In the open. He is there to be killed now, and knows it.
    if (looked) ++memory.count; else memory.count = std::max(memory.count - 1, 0);
    // Where there is no place to go to he has jumped back already, and does not hop on and on: only when the player is near him again.
    const float far = Tuned(def.tuning, "leap_to", 6.0f);
    if (Vec2 any; memory.step != kRunsUp && memory.count >= seen && !inside && (m.distance < kIsFound || (ready && (m.distance < far || FindsAPlace(m, true, any)))) && mayLeave()) return leaves();
    const auto lowCut = [&] { return low && !inside && HasInReach(m, *low) && TakeTurn(m, *low); };
    if (memory.step == kRunsUp) {
        if (lowCut()) return attack(*low, "");
        if (low && !inside && m.now < memory.timer && HoldTurn(m)) return GoesOrFaces(m, m.toward);
        memory.step = 0;
        memory.timer = memory.other = m.now;
    }
    // He is by himself, or the player stands with his back to a wall, so there will be no back: then he has to come from in front.
    if (!ready) memory.beat.from = 0; else if (memory.beat.from == 0) memory.beat.from = m.now;
    const bool noBack = (byHimself && looked) || (ready && m.now - memory.beat.from >= kTriesFor);
    if (ready && low && !inside && (HasInReach(m, *low) || noBack) && WantsTurn(m)) {
        if (lowCut()) return attack(*low, "");
        if (noBack && HoldTurn(m)) { memory.step = kRunsUp; memory.timer = m.now + kRunsUpFor; memory.count = 0; return GoesOrFaces(m, m.toward); }
    }
    if (!ready) return GoesOrFaces(m, RoundAt(m, def.preferredRange + 2.0f, 0.5f, 0.6f));      // he has shown himself just now, and there is no place to hide
    const float behind = std::min(Tuned(def.tuning, "behind_degrees", 100.0f) + 20.0f, 180.0f);
    const Vec2 way = WayRound(m, SideSpot(*m.me, *m.foe, m.foe->position + m.foe->facing, behind, 180.0f, def.preferredRange - 0.5f), kKeepsOff) + Separation(world, *m.me) * 0.5f;
    if (IsStuck(m, way)) {                                                              // the way to his back leads through a wall
        memory.beat.from = std::min(memory.beat.from, m.now - kTriesFor);
        if (!inside) return Face(m.toward);
    }
    return GoesOrFaces(m, way);
}

// ---- 捕手 --------------------------------------------------------------------------------------------------------------------------

constexpr Tick kForkPause = 50;                 // and up to as many more
constexpr Tick kWaitsForOthers = 200;           // so long he waits for somebody else to begin
constexpr Tick kLetsHimGo = 90;                 // after his own pause
constexpr float kPushedOff = 0.3f;              // metres out of reach
constexpr Tick kFirstRope = 150;
constexpr Tick kSways = 120;
constexpr float kIsThere = 0.4f;                // metres from where he would like to stand
constexpr float kSwaysAt = 0.35f, kWorthAStep = 0.25f;  // shares of his pace

// Whom the player is to have before him while he comes from the side: a swordsman rather than anybody else, and whoever is nearest.
const Fighter* WhoHasTheFront(const Mind& m) {
    const Fighter* best = nullptr;
    float nearest = 0.0f;
    for (const Fighter& f : m.world.Fighters()) {
        if (!IsComrade(m, f) || IsLikeHim(m, f)) continue;
        const float distance = LengthOf(f.position - m.foe->position) - (FightsInStrings(f) ? 3.0f : 0.0f);
        if (!best || distance < nearest) { best = &f; nearest = distance; }
    }
    return best;
}
// Somebody else has begun, so the player has his hands full.
bool AnotherHasBegun(const Mind& m) {
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) {
        const MoveDef* move = IsComrade(m, f) && !IsLikeHim(m, f) ? CurrentMove(f) : nullptr;
        return move && Harmful(*move);
    });
}
// Only one of them may be at it. Whoever has struck last lets the other go first, when that one is there and has his hands free, but not for ever.
bool LetsTheOtherGo(const Mind& m, const MoveDef& hook) {
    if (m.now >= m.memory.timer + kLetsHimGo) return false;
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) {
        return IsLikeHim(m, f) && f.phase == Phase::Idle && f.action.began < m.me->action.began && LengthOf(f.position - m.foe->position) <= ReachOf(hook, m.foe->def.radius) - kReachMargin;
    });
}
// Whether he will still be near enough when the rope is there: whoever runs straight away has outrun it.
bool RopeReaches(const Mind& m, const MoveDef& rope) {
    const float flies = m.distance / std::max(rope.projectileSpeed, 1.0f) + static_cast<float>(rope.startup) * kFixedDt;
    return m.distance + std::max(DotOf(m.foe->desiredVelocity, m.toward), 0.0f) * flies <= rope.range;
}
// Nobody of his own and no stone stands where the rope would fly.
bool RopeFliesFree(const Mind& m) {
    constexpr float kRoomBeside = 0.15f;
    const auto blocks = [&](Vec2 at, float radius) { const Vec2 to = at - m.me->position; const float along = DotOf(to, m.toward); return along > 0.0f && along < m.distance && std::fabs(CrossOf(m.toward, to)) < radius + kProjectileRadius + kRoomBeside; };
    return std::none_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return IsComrade(m, f) && blocks(f.position, f.def.radius); })
        && std::none_of(m.world.Props().begin(), m.world.Props().end(), [&](const Prop& prop) { return prop.def.kind == PropKind::Cover && blocks(prop.position, prop.def.radius); });
}

Command ThinkGrappler(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    if (m.moment == Moment::Gone) return {};
    if (m.moment == Moment::Alone) return Stand(*m.me);
    const MoveDef *hook = HisMove(m, "move_grappler_hook"), *rope = HisMove(m, "move_grappler_rope"), *shove = HisMove(m, "move_grappler_shove");
    const bool holds = m.foe && m.foe->phase == Phase::Held && m.foe->heldBy == self;
    if (m.moment == Moment::Swinging) {
        const bool follows = m.me->phase == Phase::Startup && m.me->phaseTick + 1 < m.me->action.tracking;
        if (holds) memory.mechanicState = "grappler_hold";
        else if (IsInMove(*m.me, "move_grappler_hook")) memory.mechanicState = follows ? "grappler_level" : "grappler_fixed";
        return m.foe && StillTracking(*m.me) ? Face(m.toward) : Command{};
    }
    memory.mechanicState = holds ? "grappler_hold" : "";
    if (m.moment == Moment::Struck) { memory.other = m.now; return {}; }
    if (holds) return Face(m.toward);                                                   // the others strike; he has his hands full

    bool inside = false;
    ClearOfCircles(m, {}, inside);
    if (memory.beat.from == 0) memory.beat.from = m.now + kFirstRope;
    const auto attack = [&](const MoveDef& move, const char* state) {
        memory.timer = m.now + Total(move) + kForkPause + UpTo(rng, kForkPause);
        memory.thing = 0;
        memory.mechanicState = state;
        return Command{CommandKind::Attack, m.toward, move.id};
    };
    const Fighter* front = WhoHasTheFront(m);
    const bool inReach = hook && HasInReach(m, *hook), free = m.foe->phase != Phase::Held && m.foe->slowTicks == 0;
    if (inReach) memory.count = 0;
    // In a crowd they push him to and fro across that line. Then he is still waiting.
    if (!front || !hook || m.distance > ReachOf(*hook, m.foe->def.radius) + kPushedOff) memory.thing = 0; else if (memory.thing == 0 && inReach) memory.thing = m.now;
    const bool waited = memory.thing > 0 && m.now - memory.thing >= kWaitsForOthers, second = !front || AnotherHasBegun(m) || waited;
    if (!inside && free && !(hook && LetsTheOtherGo(m, *hook)) && (WantsTurn(m) || (waited && m.now >= memory.timer))) {               // whoever has waited so long takes the first place that is free
        // Into the arms of the others, when one of them stands behind the player.
        const bool intoArms = shove && HasInReach(m, *shove) && std::any_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) {
            const Vec2 to = f.position - m.foe->position;
            return IsComrade(m, f) && LengthOf(to) < 4.0f && DotOf(UnitOr(to, m.toward * -1.0f), m.toward) > 0.3f;
        });
        if (second && intoArms && TakeTurn(m, *shove)) return attack(*shove, "");
        // What he has just come free of cannot catch him again: then the fork would only scratch him.
        if (second && inReach && m.foe->holdImmune <= hook->startup && TakeTurn(m, *hook)) return attack(*hook, "grappler_level");
        if (rope && m.now >= memory.beat.from && m.foe->holdImmune <= rope->startup && m.distance >= Tuned(def.tuning, "rope_from", 4.0f) && RopeReaches(m, *rope) && RopeFliesFree(m) && TakeTurn(m, *rope)) {
            memory.beat.from = m.now + ToTicks(Tuned(def.tuning, "rope_every", 420));
            return attack(*rope, "grappler_rope");
        }
    }
    const Vec2 ahead = front ? front->position : m.foe->position + m.foe->facing;
    const float least = Tuned(def.tuning, "side_from", 60.0f), most = Tuned(def.tuning, "side_to", 120.0f);
    const Vec2 spot = SideSpot(*m.me, *m.foe, ahead, least, most, def.preferredRange);
    Vec2 way = memory.count != 0 ? m.toward : WayTo(m, spot);
    if (LengthOf(spot - m.me->position) < kIsThere) {
        // While he waits for the others he does not stand still: two seconds to the one side, two to the other, and not as far as either edge.
        const float there = least + (most - least) * ((m.now / kSways + self) % 2 == 0 ? 0.33f : 0.67f);
        way = WayTo(m, SideSpot(*m.me, *m.foe, ahead, there, there, def.preferredRange));
        way = UnitOr(way, {}) * std::min(LengthOf(way), kSwaysAt);
    }
    if (IsStuck(m, way)) {
        if (inReach && !inside) return Face(m.toward);                                  // it is as good a place as any
        memory.count = 1;                                                               // a rail or a wall is where he would like to stand
    }
    way = way + Separation(world, *m.me) * 0.5f;
    return LengthOf(way) < kWorthAStep && !inside ? Face(m.toward) : GoesOrFaces(m, way);       // or he trembles between his place and his neighbour
}

}  // namespace

std::vector<EnemyBrainDef> EnemyBrainsOfChapter3() {
    return {
        {Archetype::Duelist, ThinkDuelist, {"move_duelist_cut_1", "move_duelist_cut_2", "move_duelist_cut_3", "move_duelist_held", "move_duelist_riposte"},
            {"held_share",                                              // how often he holds the blade up in place of the three cuts, 0 to 1
             "guard_share",                                             // how often he blocks a blow that begins before his eyes
             "waits_at",                                                // metres to the player while another swordsman is at it
             "pair_beat"}},                                             // ticks from the blade of the one to that of the other, when only two are left
        {Archetype::Ambusher, ThinkAmbusher, {"move_ambusher_leap", "move_ambusher_low_cut", "move_ambusher_vanish"},
            {"behind_degrees",                                          // so far from the line on which the player looks he counts as unseen
             "leap_from", "leap_to",                                    // metres to the player
             "seen_ticks", "gone_ticks"}},                              // looked at for so long he leaves; so long he does not show himself
        {Archetype::Grappler, ThinkGrappler, {"move_grappler_hook", "move_grappler_rope", "move_grappler_shove"},
            {"rope_from", "rope_every",                                 // metres to the player; ticks between two throws, at least
             "side_from", "side_to"}}};                                 // degrees beside the line from the player to his partner
}

}  // namespace hata::ai_detail
