// Saku and Nozomi, two bodies with one breath. Owner: package W4b. DESIGN.md 4.2 has the beat, the moves and the numbers, ARCHITECTURE.md 12.1
// and 12.2 the names and what the engine does with two bodies: ShareBars gives them one bar, `leavesIn` lets Nozomi go on the first tick of the
// last phase, and from then on nobody asks her brain any more.
//
// The heart of them is a score. Which blade falls on which tick, whose it is and which move it is follow from two numbers alone: the tick of the
// first blow of the phase, and how many have fallen since. Both bodies read the same score, so the two never have to agree on anything, and nothing
// that the player does can move it: whoever is staggered, broken or gone misses his own blow, and the next one falls when it is due. A blow is never
// begun late. Whoever is frozen by a hit on the tick on which he has to begin shakes it off, and whoever is frozen in the middle of a swing catches
// up on it: the blade falls on its tick and is announced as early as the table says.
//
// The beat is faster than the blow: 50 ticks of recovery count only after the last blow of a string. Between two of them the brain ends the
// recovery itself, with EndSwing, and submits the next one on the same tick on which beat.On(now + 1 + startup) is true. No `next`, no `cancelFrom`.
// Whoever has cut nothing but air does not wait for that tick; but the recovery after the last blow is the player's, if he has met the blade or slipped past
// it: whole for a parry, forty ticks of it for anything else. See LeavesSwing.
//
// Two things look at the player, and both bodies see them on the same tick and draw the same conclusion:
//   whom he parried last: that one's body takes only `same_man` of the posture from the next parry (Fighter::parryTaken);
//   whom he strikes: after `fill_after` blows into the same one, with no parry, block or blow for the other between, the other takes the place of the next
//   blow that nobody has begun yet, goes round to his back while there is time, and comes with "move_twin_fill". What is struck while they are broken
//   does not count: then nobody can come.
//
// BrainMemory:
//   step             0: the phase has just begun and the clock does not run yet: both must be on their feet, and Saku, who has the first blade, free to
//                    raise it at somebody near enough. When that one is not up on its tick, it is 0 again: no phase begins without its first blade.
//                    From then on 1 and the number, counted from 1, of the last blade of this phase that he has parried or braced against
//   beat.from        the tick of the first blow of this phase; beat.every is the length of a string
//   count            times 2, the blows in a row; the last bit says into whom: 0 Saku, 1 Nozomi.
//   thing            0, or for a fill that is due: times 2, the number of the blow it replaces, counted from 1; the last bit says who comes. In
//                    the last phase: how many blades in a row have fallen into the empty beat and struck him
//   nextThink        blows that he himself has taken since his blade last fell
//   timer            flags: the bell has rung once (the first one is slower); his last blade has been parried; the one in the empty beat has struck him;
//                    the player's lantern stretches his heavy warnings, so he raises them sooner
//   other            the partner
//   mechanicState:
//     "twin_lead"    the next blade that falls is his; "twin_rest" it is not, his sword is across his body with the point low. In the last phase the lead
//                    begins 64 ticks before the blade falls, so ticks 0 to 26 are "saku_empty". When he fills the beat, for the blow at 55 with its
//                    startup, and for the one at 90 as soon as that blow is over; between the two the state is empty for one tick, or nobody would see
//                    and hear a second one
//     "twin_call"    the first half of the line, as the blade of the first of a pair falls; "twin_answer" the rest, as the other one's does
//     "twin_both"    both cut at once, though only the one whose turn it is does harm; "twin_low" the sweep along the water
//     "twin_bell"    he comes from behind, for one of them has been struck too often in a row: a charge, and its bell
//     "saku_empty"   the beat on which her blade would have fallen: from his blow until his next lead begins; "saku_reaches" he reaches for him with an
//                    open hand
#include "AiShared.h"
#include <cstdlib>

namespace hata::ai_detail {
namespace {

constexpr float kTwinFirstTime = 1.25f;         // what is shown for the first time takes so many times as long to raise
constexpr Tick kTwinSettles = 20;               // from the first tick of a phase until the first blade is raised
constexpr Tick kTwinCloses = 6;                 // of a recovery in the middle of a string, after which his blade is before him again
constexpr Tick kTwinShuts = 40;                 // the same behind the last blade when nobody has parried it: time for a quick cut after a dodge, not for a heavy one
constexpr Tick kEmptyLead = 64;                 // in the last phase the sleeve lights up so long before the blade falls: as far as a person counts well enough for the window
enum TwinFlag : Tick { kBellRang = 1, kWasParried = 2, kHasMetHim = 4, kIsStretched = 8 };
constexpr float kTwinStretch = 1.3f;            // so many times as long the lantern of the player makes him raise whatever is no plain cut (CombatBoons.cpp)
constexpr int kGrowsMost = 3;                   // so many times anything grows that nobody answers
constexpr Tick kTwinTakes = 2;                  // so many blows he takes behind the last blade of a string when it has been parried, then his own is before him again; otherwise one
constexpr Tick kTwinThrough = 8;                // after a cut has fallen, until he can begin something else also when it has struck and froze him
constexpr Tick kFillRuns = 2;                   // ticks from the start of the run until it meets somebody three metres away
constexpr float kFillFrom = 3.0f;               // metres
constexpr float kTwinStrikesFrom = 1.55f, kTwinWaitsAt = 2.1f;                  // metres from the player: whoever is next has stepped in half a step
constexpr float kTwinStepsAfter = 1.1f;         // so far outside his reach he still strikes: somebody can walk so far while the blade is up
constexpr float kTwinFaces = 0.97f;             // the cosine up to which he does not turn behind his blade while he walks
constexpr float kTwinApart = 2.0f, kTwinGivesWay = 2.5f;                        // metres between the two; from where on they give way to each other
constexpr float kGapMargin = 12.0f;             // degrees he keeps inside the angle that is asked for, so that a step of the player does not break it

enum class TwinMove : std::uint8_t { Cut, Quick, Cross, Water, Grasp, Fill };
struct TwinBlow {
    Tick falls = 0;
    int number = 0;                             // counted from the first blow of the phase
    int man = 0;                                // 0 Saku, 1 Nozomi
    TwinMove move = TwinMove::Cut;
    bool slowly = false;                        // shown for the first time
    bool answers = false;                       // the second of a pair: whoever has it says the end of the line
    bool last = false;                          // of its string: the recovery after it is the player's
    bool fills = false;                         // the beat that was hers
};

// ---- The score --------------------------------------------------------------------------------------------------------------------------

enum class TwinPart : std::uint8_t { Even, LongShort, Empty };
struct TwinScore {
    TwinPart part;
    Tick from, even, shorter, longer, rest, empty;
    Tick Length() const { return (part == TwinPart::LongShort ? even + shorter + longer : even * 2) + rest; }

    static bool Grasps(int s) { return s % 3 == 1; }                                     // both for the last phase
    static bool Fills(int s) { return s >= 2 && !Grasps(s); }
    // How many blades of the phase come before this number: a string of the last phase has three numbers, and mostly two blades.
    int BladesBefore(int number) const {
        if (part != TwinPart::Empty) return number;
        int blades = std::min(number % 3, Fills(number / 3) ? 3 : 2);
        for (int s = 0; s < number / 3; ++s) blades += Fills(s) ? 3 : 2;
        return blades;
    }
    // The blows of string s, counted from 0. In the second phase the blow that comes in between, after two strings of three, is one for itself.
    std::vector<TwinBlow> String(int s) const {
        std::vector<TwinBlow> blows;
        Tick start = from + s * Length();
        int number = s * 3;
        const auto add = [&](Tick at, TwinMove move, bool slowly) { blows.push_back({start + at, number, part == TwinPart::Empty ? 0 : number % 2, move, slowly, blows.size() % 2 == 1, false, false}); ++number; };
        if (part == TwinPart::Even) {
            for (int i = 0; i < 3; ++i) add(i * even, TwinMove::Cut, s == 0);
        } else if (part == TwinPart::LongShort) {
            const int round = s / 4, place = s % 4;                                       // 13 blows a round, so the next one begins with the other man
            start = from + (round * 3 + std::min(place, 2)) * Length() + (round + (place == 3 ? 1 : 0)) * rest;
            number = round * 13 + (place < 3 ? place * 4 : 9);
            if (place == 2) add(0, round % 2 == 0 ? TwinMove::Cross : TwinMove::Water, round < 2);
            else for (const Tick at : {0, even, even + shorter, even + shorter + longer}) add(at, TwinMove::Cut, s == 0);
        } else {
            add(0, TwinMove::Cut, s == 0);
            if (Fills(s)) { add(empty, TwinMove::Cut, false); blows.back().fills = true; }
            add(even * 2, Grasps(s) ? TwinMove::Grasp : s >= 2 ? TwinMove::Quick : TwinMove::Cut, s < 2);
        }
        blows.back().last = true;
        return blows;
    }
    // Every blow that falls after the tick `now`, of the string that is under way and of the next two.
    std::vector<TwinBlow> After(Tick now) const {
        std::vector<TwinBlow> ahead;
        const int shortest = part == TwinPart::LongShort ? (Length() * 3 + rest) / 4 : Length();
        for (int s = std::max(0, (now - from) / std::max(shortest, 1) - 2), strings = 0; strings < 3; ++s) {
            const std::vector<TwinBlow> blows = String(s);
            if (blows.back().falls <= now) continue;
            ++strings;
            for (const TwinBlow& blow : blows) if (blow.falls > now) ahead.push_back(blow);
        }
        return ahead;
    }
};

Tick TwinTicks(const BossDef& def, std::string_view name, float otherwise) { return ToTicks(Tuned(def.tuning, name, otherwise)); }
TwinScore ScoreOf(const BossDef& def, const BrainMemory& memory, TwinPart part) {
    return {part, memory.beat.from, TwinTicks(def, "beat_even", 45), TwinTicks(def, "beat_short", 30), TwinTicks(def, "beat_long", 60), TwinTicks(def, "rest_ticks", 90), TwinTicks(def, "empty_cut", 55)};
}

// ---- One look at the fight ---------------------------------------------------------------------------------------------------------------

struct TwinLook {
    const BossDef& def;
    BrainMemory& memory;
    CombatWorld& world;
    Fighter& me;
    const Fighter* partner;                     // nullptr when she has gone
    const Fighter& foe;
    Tick now;
    int man;
    Vec2 toward;
    float distance;
    TwinScore score;
    std::vector<TwinBlow> ahead;                // the score from here on, with the fill in its place
    TwinBlow before;                            // the last blow that was his, whether he has struck it or not; number -1 if there was none

    const TwinBlow* Mine() const { for (const TwinBlow& blow : ahead) if (blow.man == man) return &blow; return nullptr; }
};

const MoveDef* MoveOf(const Fighter& me, TwinMove move) {
    static constexpr std::string_view kNames[] = {"move_twin_cut", "move_twin_cut_2", "move_twin_cross", "move_twin_water", "move_saku_grasp", "move_twin_fill"};
    return MoveAt(me.def, FindMove(me.def, kNames[static_cast<std::size_t>(move)]));
}
Tick RaisedIn(const MoveDef& move, bool slowly) { return slowly ? static_cast<Tick>(static_cast<float>(move.startup) * kTwinFirstTime + 0.5f) : move.startup; }   // as the core rounds it
// The tick on which he has to submit it, so that the blade falls when it is due.
Tick BegunOn(const TwinBlow& blow, const MoveDef& move) { return blow.falls - (blow.move == TwinMove::Fill ? kFillRuns : 0) - RaisedIn(move, blow.slowly) - 1; }
bool IsPlainCut(const Fighter& me) { const MoveDef* move = CurrentMove(me); return move && (move == MoveOf(me, TwinMove::Cut) || move == MoveOf(me, TwinMove::Quick)); }
// The last tick on which his blade cuts is behind him: the next one would be the first of the recovery.
bool IsThrough(const Fighter& me) { const MoveDef* move = CurrentMove(me); return move && me.phase == Phase::Active && me.hitstop == 0 && me.phaseTick + 1 >= move->active; }

// ---- Whom he parries and whom he strikes ---------------------------------------------------------------------------------------------------

// Reads the events of the last step. Both bodies do it on the same tick, each for his own memory. Returns whether a blade has been parried, or a run braced against.
bool Heed(const BossDef& def, BrainMemory& memory, const CombatWorld& world, Fighter& me, const Fighter* partner, const Fighter& foe, int man) {
    const auto manOf = [&](FighterId id) { return id == me.id ? man : partner && id == partner->id ? 1 - man : -1; };
    bool answered = false, struck[2] = {false, false}, met[2] = {false, false};                             // into whom he has struck; whose blade he has parried or blocked
    if (me.phase == Phase::Startup) { memory.nextThink = 0; memory.timer &= ~kWasParried; }
    for (const Fighter* f : {static_cast<const Fighter*>(&me), partner}) if (f && f->phase == Phase::Active && CurrentMove(*f) == MoveOf(*f, TwinMove::Fill)) memory.timer |= kBellRang;
    me.postureTaken = me.phase == Phase::Startup || me.phase == Phase::Active ? 1.0f : Tuned(def.tuning, "blow_posture", 1.0f);       // what a parry or a braced spear gives back counts in full
    for (const CombatEvent& e : world.Events()) {
        if (e.tick != world.Now()) continue;                                                                // done between two steps: it belongs to the next one and is still there then
        if (e.target == foe.id && e.outcome == HitOutcome::PostureBroken && manOf(e.attacker) >= 0) me.posture = 0.0f;       // while he gets up they catch their breath
        if (manOf(e.attacker) >= 0 && e.target == foe.id && (e.outcome == HitOutcome::Parried || e.outcome == HitOutcome::Braced)) answered = true;
        if (const int his = manOf(e.attacker); his >= 0 && e.target == foe.id && (e.outcome == HitOutcome::Parried || e.outcome == HitOutcome::Blocked)) {
            met[his] = true;
            if (e.outcome == HitOutcome::Parried && his == man) memory.timer |= kWasParried;
            if (e.outcome == HitOutcome::Parried) me.parryTaken = his == man && partner ? Tuned(def.tuning, "same_man", 0.5f) : 1.0f;
        }
        if (const int his = manOf(e.target); his >= 0 && e.attacker == foe.id && (e.damage > 0.0f || e.outcome == HitOutcome::Blocked) && FindMove(foe.def, e.moveId) >= 0) {
            struck[his] = true;
            if (his == man && e.damage > 0.0f) ++memory.nextThink;
        }
    }
    if (!partner) { if (me.phase != Phase::Startup && me.phase != Phase::Active) me.parryTaken = 1.0f; return answered; }          // what Weigh has written holds for the whole swing
    const int last = memory.count % 2;
    if (me.phase == Phase::Broken || (struck[0] && struck[1])) { memory.count = 0; return answered; }
    if (struck[0] || struck[1]) {
        const int now = struck[1] ? 1 : 0;
        memory.count = (now == last && !met[1 - now] ? memory.count : 0) / 2 * 2 + 2 + now;
    } else if (met[1 - last]) {
        memory.count = 0;
    }
    return answered;
}

// The other one takes the place of the next cut that nobody can have begun yet, and for which he can be on his way in time: his own blade before it has
// to be through, or the bell would never ring and the beat would go by in silence. A cross or a sweep is not given up for it.
void CallForHelp(const TwinLook& g) {
    BrainMemory& memory = g.memory;
    if (!g.partner || memory.thing > 0 || memory.count / 2 < static_cast<int>(TwinTicks(g.def, "fill_after", 3))) return;
    const int comes = 1 - memory.count % 2;
    const MoveDef *fill = MoveOf(g.me, TwinMove::Fill), *cut = MoveOf(g.me, TwinMove::Cut);
    memory.count = 0;
    if (!fill || !cut) return;
    const Tick rings = RaisedIn(*fill, !(memory.timer & kBellRang)) + kFillRuns + 1, least = g.now + std::max(rings, RaisedIn(*cut, true) + 1);
    Tick free = 0;                                                                                         // from when on he can
    for (const TwinBlow& blow : g.score.After(g.now - kTicksPerSecond * 2)) {
        if (blow.move == TwinMove::Cut && blow.falls >= least && blow.falls - rings >= free) { memory.thing = (blow.number + 1) * 2 + comes; return; }
        const MoveDef* own = blow.man == comes ? MoveOf(g.me, blow.move) : nullptr;
        if (own) free = blow.falls + kTwinThrough + (blow.move == TwinMove::Cut ? 0 : own->active + own->recovery);
    }
}
// Puts the fill into the score, in the place of the blow it replaces.
void PlaceFill(TwinLook& g) {
    if (!g.partner || g.memory.thing <= 0) return;
    const auto due = std::find_if(g.ahead.begin(), g.ahead.end(), [&](const TwinBlow& blow) { return blow.number == g.memory.thing / 2 - 1; });
    if (due == g.ahead.end()) { g.memory.thing = 0; return; }          // it has fallen, or was missed
    due->move = TwinMove::Fill;
    due->man = g.memory.thing % 2;
    due->slowly = !(g.memory.timer & kBellRang);
}

// ---- The blade -----------------------------------------------------------------------------------------------------------------------------

// Keeps a blade that is up on its tick, whatever a hit has frozen: what the freeze takes, the rest of the swing gives back, and no more than that.
void CatchUp(TwinLook& g) {
    Fighter& me = g.me;
    const TwinBlow* mine = g.Mine();
    if (const MoveDef* next = mine ? MoveOf(me, mine->move) : nullptr; next && me.phase == Phase::Active)                    // and it is through in time for the next one
        me.hitstop = std::min(me.hitstop, std::max(BegunOn(*mine, *next) - g.now - (CurrentMove(me)->active - me.phaseTick), 0));
    if (me.phase != Phase::Startup) return;
    const Tick lands = g.now + me.hitstop + me.action.startup - me.phaseTick;
    for (const TwinBlow& blow : g.ahead) {
        const MoveDef* move = MoveOf(me, blow.move);
        if (blow.man != g.man || move != CurrentMove(me)) continue;
        const Tick due = blow.falls - (blow.move == TwinMove::Fill ? kFillRuns : 0);
        if (lands == due || std::abs(lands - due) > kTwinSettles) return;                  // early: he had caught up already, and then the freeze was cut short
        if (lands > due && me.phaseTick == 0 && me.hitstop == 0 && !IsPlainCut(me)) g.memory.timer |= kIsStretched;
        me.hitstop = std::min(me.hitstop, std::max(due - g.now - 1, 0));
        me.action.startup = me.phaseTick + due - g.now - me.hitstop;
        me.owed = 0;
        return;
    }
}

// How much there is behind the cut that is raised. Two things grow while nobody answers them, and are small again as soon as he has:
//   how far all of them reach, after so many that nobody has parried. They cost no more for it;
//   the blade that falls into the empty beat. Whoever is in the middle of a swing of his own is thrown off his feet by it, and lies there when the next one
//   falls. The first time that is all, and then both cost him more every time that it happens to him again.
void Weigh(TwinLook& g) {
    Fighter& me = g.me;
    if (g.before.fills && me.phase == Phase::Active) {
        for (const CombatEvent& e : g.world.Events()) {
            if (e.tick != g.now || e.attacker != me.id || e.target != g.foe.id || (e.outcome != HitOutcome::PostureBroken && e.outcome != HitOutcome::Hit)) continue;
            g.memory.thing = std::min(g.memory.thing + 1, kGrowsMost);
            g.memory.timer |= kHasMetHim;
        }
        if (IsThrough(me) && !(g.memory.timer & kHasMetHim)) g.memory.thing = 0;
    }
    if (me.phase != Phase::Startup || me.moveIndex < 0) return;
    const Tick lands = g.now + me.hitstop + me.action.startup - me.phaseTick;
    const auto due = std::find_if(g.ahead.begin(), g.ahead.end(), [&](const TwinBlow& blow) { return blow.falls == lands && blow.man == g.man; });
    if (due == g.ahead.end() || (due->move != TwinMove::Cut && due->move != TwinMove::Quick)) return;
    const MoveDef& plain = g.def.members[static_cast<std::size_t>(g.man)].fighter.moves[static_cast<std::size_t>(me.moveIndex)];
    MoveDef& mine = me.def.moves[static_cast<std::size_t>(me.moveIndex)];
    const int unanswered = g.score.BladesBefore(due->number) - g.score.BladesBefore(g.memory.step - 1), bolder = std::clamp(unanswered / std::max(TwinTicks(g.def, "bolder_after", 4), 1), 0, kGrowsMost);
    mine.range = plain.range + static_cast<float>(bolder) * Tuned(g.def.tuning, "bolder_reach", 0.0f);
    if (g.partner) return;
    const bool greedy = g.foe.phase == Phase::Startup || g.foe.phase == Phase::Active || g.foe.phase == Phase::Recovery;
    const bool meets = due->fills && greedy, follows = !due->fills && g.foe.phase == Phase::Broken;
    if (due->fills) g.memory.timer &= ~kHasMetHim;
    me.parryTaken = due->fills ? Tuned(g.def.tuning, "empty_parry", 1.0f) : 1.0f;
    const int times = meets ? g.memory.thing : follows ? std::max(g.memory.thing - 1, 0) : 0;
    mine.damage = plain.damage + static_cast<float>(times) * Tuned(g.def.tuning, "empty_harder", 0.0f);
    mine.postureDamage = meets ? std::max(plain.postureDamage, g.foe.def.maxPosture) : plain.postureDamage;
}

// He strikes also at somebody who could be back in his reach before the blade falls. In the last phase he has announced it already.
bool WithinTwinReach(const TwinLook& g, const MoveDef& move, TwinMove kind) {
    if (kind == TwinMove::Fill) return g.distance <= move.range + move.lunge;
    return g.distance <= ReachOf(move, g.foe.def.radius) + (g.score.part == TwinPart::Empty ? 2.0f * kTwinStepsAfter : kTwinStepsAfter);
}
// Whether the recovery he is in may be cut short for the next blow. That of a fill, a cross or a sweep is the player's reward.
bool GivesUpRecovery(const TwinLook& g) {
    const MoveDef* move = CurrentMove(g.me);
    return g.me.phase == Phase::Recovery && (IsPlainCut(g.me) || move == MoveOf(g.me, TwinMove::Grasp));
}

// Submits the blow that has to begin on this very tick, if there is one and he can. Otherwise the beat goes by without him.
bool Raises(TwinLook& g, Command& out) {
    std::string& state = g.memory.mechanicState;
    for (const TwinBlow& blow : g.ahead) {
        const MoveDef* move = blow.man == g.man ? MoveOf(g.me, blow.move) : nullptr;
        if (!move) continue;
        // Whoever has seen that the player stretches such a warning begins so much sooner: it is longer then, and the blade falls when it is due. Where he
        // cannot, there is still the usual tick.
        const Tick begins = BegunOn(blow, *move), raised = RaisedIn(*move, blow.slowly), longer = static_cast<Tick>(static_cast<float>(raised) * kTwinStretch + 0.5f) - raised;
        const bool sooner = g.memory.timer & kIsStretched && blow.move != TwinMove::Cut && blow.move != TwinMove::Quick && begins - longer == g.now;
        if (!sooner && begins != g.now) continue;
        const bool can = WithinTwinReach(g, *move, blow.move) && (g.me.phase == Phase::Idle || g.me.phase == Phase::Guard || GivesUpRecovery(g));
        if (!can || Clashes(g.world, g.me, *move, (blow.slowly ? kTwinFirstTime : 1.0f) * (sooner ? kTwinStretch : 1.0f))) { if (sooner) continue; return false; }
        EndSwing(g.world, g.me.id);
        g.me.hitstop = 0;
        state = blow.move == TwinMove::Cross ? "twin_both" : blow.move == TwinMove::Water ? "twin_low" : blow.move == TwinMove::Grasp ? "saku_reaches" : blow.move == TwinMove::Fill ? "twin_bell" : "twin_lead";
        out = {CommandKind::Attack, move->tracking > 0 ? g.me.facing : g.toward, move->id};
        out.slow = blow.slowly ? kTwinFirstTime : 1.0f;
        return true;
    }
    return false;
}

// When his blade comes back before him, and he cannot be cut any more.
//   A cut that has met nothing but air comes back at once. Whoever keeps out of its reach has given no answer, and gets nothing for it; whoever has slipped past
//   it is still near him, and behind the last blade of a string he is open for that one.
//   In the middle of a string it takes six ticks, in the empty beat only when nobody is there to use it.
//   Behind the last blade he takes one blow, two if it has been parried; and only then he is open for the whole recovery, in which there is time for a heavy cut.
bool LeavesSwing(const TwinLook& g) {
    if (g.me.hitstop > 0) return false;
    const bool last = g.before.last, empty = g.score.part == TwinPart::Empty, parried = g.memory.timer & kWasParried;
    if (IsThrough(g.me) && IsPlainCut(g.me) && !g.world.HasMet(g.me.id, g.foe.id)) return (!last && !empty) || g.distance > ReachOf(*CurrentMove(g.me), g.foe.def.radius);
    if (!GivesUpRecovery(g)) return false;
    if (g.memory.nextThink >= (last && parried ? kTwinTakes : 1)) return true;
    if (last) return !parried && IsPlainCut(g.me) && g.me.phaseTick >= kTwinShuts;
    return g.me.phaseTick >= kTwinCloses && (!empty || g.distance > ReachOf(*CurrentMove(g.me), g.foe.def.radius));
}

// ---- What is to be seen and heard of him ---------------------------------------------------------------------------------------------------

// `shown` is the tick after the next step: that is when the state is seen. The states of a swing are set where it begins.
void Show(TwinLook& g) {
    std::string& state = g.memory.mechanicState;
    const Tick shown = g.now + 1;
    const Fighter& me = g.me;
    const bool falls = me.phase == Phase::Startup && me.hitstop == 0 && me.phaseTick + 1 >= me.action.startup;
    if (me.phase == Phase::Stagger || me.phase == Phase::Broken) { state.clear(); return; }
    const TwinBlow* mine = g.Mine();
    if (g.score.part != TwinPart::Empty) {
        const MoveDef *cross = MoveOf(me, TwinMove::Cross), *partners = g.partner ? CurrentMove(*g.partner) : nullptr;
        const bool cuts = CurrentMove(me) == MoveOf(me, TwinMove::Cut);
        if (me.phase == Phase::Startup && !(falls && cuts)) return;                         // what is up stays up; the state of any other blow until the blade is through
        if (falls && g.score.part == TwinPart::LongShort && mine) { state = mine->answers ? "twin_answer" : "twin_call"; return; }
        if (me.phase == Phase::Active) { if (cuts && state == "twin_lead") state = "twin_rest"; return; }
        if ((me.phase == Phase::Idle || me.phase == Phase::Guard) && cross && partners && partners->id == cross->id && g.partner->phase != Phase::Recovery) { state = "twin_both"; return; }
        if (state == "twin_call" || state == "twin_answer") return;                          // it hangs in the air until he raises his blade again
        state = "twin_rest";
        return;
    }
    // Alone. His beat has a hole in it, and it can be seen how long the hole is.
    if (state == "saku_reaches" && (me.phase == Phase::Startup || me.phase == Phase::Active)) return;
    if (!mine) { state = "saku_empty"; return; }
    const MoveDef* move = MoveOf(me, mine->move);
    const bool swings = me.phase == Phase::Startup && !falls;
    const bool missed = !move || (!swings && BegunOn(*mine, *move) < g.now && mine->falls > shown);
    if (mine->falls <= shown) {                                                                // this one is falling now: what comes after it?
        const auto next = std::find_if(g.ahead.begin(), g.ahead.end(), [&](const TwinBlow& blow) { return blow.falls > shown; });
        if (next != g.ahead.end() && next->move == TwinMove::Quick) { state.clear(); return; }
        state = "saku_empty";
        return;
    }
    const Tick lead = mine->move == TwinMove::Grasp || missed ? 0 : mine->move == TwinMove::Quick ? mine->falls - g.before.falls - 1 : mine->falls - g.before.falls < kEmptyLead && g.before.number >= 0 ? move->startup : kEmptyLead;
    if (mine->falls - shown <= lead) state = "twin_lead"; else state = "saku_empty";
}

// ---- Where he stands -------------------------------------------------------------------------------------------------------------------------

Command WalkToSpot(const TwinLook& g, Vec2 spot) {
    Vec2 way = spot - g.me.position;
    if (g.partner) {                                                                                       // the way there does not lead through the other one
        const Vec2 apart = g.me.position - g.partner->position;
        if (const float gap = LengthOf(apart); gap < kTwinGivesWay) way = way + UnitOr(apart, g.toward * -1.0f) * ((kTwinGivesWay - gap) * 3.0f);
    }
    const float left = LengthOf(way), step = std::max(g.me.def.moveSpeed, 0.1f) * kFixedDt;
    if (left < 0.12f) return Face(g.toward);
    return Walk(UnitOr(way, g.toward) * std::min(1.0f, left / (step * 4.0f)));
}
// Whoever strikes next has stepped in half a step, the other stands off, and the player has both before him: neither can hide behind the other.
Command KeepPlace(const TwinLook& g) {
    const Vec2 out = g.toward * -1.0f;
    const TwinBlow* mine = g.Mine();
    const bool isNext = mine && !g.ahead.empty() && g.ahead.front().number == mine->number;
    const float off = isNext || !g.partner ? kTwinStrikesFrom : kTwinWaitsAt;
    if (!g.partner) return WalkToSpot(g, g.foe.position + out * off);
    const bool comes = mine && mine->move == TwinMove::Fill, helped = !comes && std::any_of(g.ahead.begin(), g.ahead.end(), [](const TwinBlow& blow) { return blow.move == TwinMove::Fill; });
    if (comes) return WalkToSpot(g, SideSpot(g.me, g.foe, g.partner->position, 140.0f, 180.0f, kFillFrom));
    if (helped) return WalkToSpot(g, g.foe.position + out * off);
    const float least = Tuned(g.def.tuning, "gap_from", 60.0f) + kGapMargin, most = std::max(least, Tuned(g.def.tuning, "gap_to", 100.0f) - kGapMargin);
    Vec2 spot = SideSpot(g.me, g.foe, g.partner->position, least, most, off);
    const Vec2 apart = spot - g.partner->position;
    if (const float gap = LengthOf(apart); gap < kTwinApart + 0.2f) spot = spot + UnitOr(apart, out) * (kTwinApart + 0.2f - gap);
    return WalkToSpot(g, spot);
}

// ---- The brain -------------------------------------------------------------------------------------------------------------------------------

const Fighter* PartnerOf(const BossDef& def, const CombatWorld& world, FighterId self) {
    for (const Fighter& f : world.Fighters()) if (f.id != self && MemberOf(def, f) >= 0 && Alive(f)) return &f;
    return nullptr;
}
// The clock of a phase begins to run when both are on their feet, and when he who has the first blade can raise it: he is near enough, and no swing of the last
// phase holds him any more. Asked by both on the same tick, of the same two bodies, so they begin together; what the brain of the first has already done on this
// tick changes nothing in the answer.
bool TwinsMayBegin(const Fighter& first, const Fighter* second, const Fighter& foe) {
    for (const Fighter* f : {&first, second}) if (f && (f->phase == Phase::Broken || f->phase == Phase::Stagger)) return false;
    const MoveDef *cut = MoveOf(first, TwinMove::Cut), *grasp = MoveOf(first, TwinMove::Grasp), *move = CurrentMove(first);
    const bool free = first.phase == Phase::Idle || first.phase == Phase::Guard || (first.phase == Phase::Recovery && (IsPlainCut(first) || (grasp && move == grasp))) || (IsThrough(first) && IsPlainCut(first));
    return free && cut && LengthOf(first.position - foe.position) <= ReachOf(*cut, foe.def.radius) + kTwinStepsAfter;
}

Command ThinkTwin(TwinPart part, const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target) {
    std::string& state = memory.mechanicState;
    Fighter* me = world.FindMutable(self);
    if (!me || !Alive(*me)) { state.clear(); return {}; }
    const Fighter *partner = PartnerOf(def, world, self), *foe = LivingFoe(world, *me, target);
    memory.other = partner ? partner->id : kNoFighter;
    if (!foe) { state.clear(); return Stand(*me); }
    const Tick now = world.Now();
    const int man = std::max(MemberOf(def, *me), 0) % 2;
    const bool answered = Heed(def, memory, world, *me, partner, *foe, man);

    const Fighter& first = man == 0 || !partner ? *me : *partner;
    const MoveDef* cut = MoveOf(*me, TwinMove::Cut);
    const Tick opens = cut ? RaisedIn(*cut, true) : 0;
    // Something has come between, and the first blade of the phase is not up on its tick: no phase begins without it. The clock starts once more.
    if (memory.step > 0 && now == memory.beat.from - opens && (man == 0 || partner) && first.phase != Phase::Startup) memory.step = 0;
    if (memory.step == 0 && TwinsMayBegin(first, man == 0 ? partner : me, *foe)) {
        memory.step = 1;
        memory.count = memory.thing = 0;
        memory.beat.from = now + kTwinSettles + 1 + opens;
        memory.beat.every = ScoreOf(def, memory, part).Length();
    }
    const Vec2 offset = foe->position - me->position;
    TwinLook g{def, memory, world, *me, partner, *foe, now, man, UnitOr(offset, me->facing), LengthOf(offset), ScoreOf(def, memory, part), {}, {0, -1, man}};
    if (memory.step > 0) {
        for (const TwinBlow& blow : g.score.After(now - kTicksPerSecond * 2)) {
            if (blow.falls > now) { g.ahead.push_back(blow); continue; }
            if (blow.man == man) g.before = blow;
            if (answered) memory.step = blow.number + 2;
        }
        CallForHelp(g);
        PlaceFill(g);
        if (Command command; Raises(g, command)) return command;
        CatchUp(g);
        Weigh(g);
    }
    Show(g);
    if (me->phase == Phase::Startup) {
        const MoveDef* move = CurrentMove(*me);
        if (!move || !StillTracking(*me)) return {};
        return Face(move->telegraph == Telegraph::Normal ? Lead(*me, *foe, me->action.startup - me->phaseTick) : offset);
    }
    if (LeavesSwing(g)) EndSwing(world, self);
    if ((me->phase != Phase::Idle && me->phase != Phase::Guard) || me->hitstop > 0) return {};
    if (state == "twin_both") return me->phase == Phase::Guard ? Stand(*me) : Face(g.toward);
    if (me->phase == Phase::Guard) me->posture = std::max(0.0f, me->posture - me->def.postureRegenPerSecond * kFixedDt);        // their breath comes back behind the blade as well
    const Command walk = KeepPlace(g);
    if (me->phase != Phase::Guard || DotOf(me->facing, g.toward) < kTwinFaces) return {CommandKind::Guard, g.toward, {}};
    return walk;
}

template <TwinPart Part>
Command ThinkTwinsIn(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng&) { return ThinkTwin(Part, def, memory, world, self, target); }

}  // namespace

std::vector<MechanicDef> MechanicsOfTwins() {
    const std::vector<std::string> beat{
        "beat_even", "beat_short", "beat_long",                         // ticks between two blows that land: of the first phase, and the two of the second
        "rest_ticks",                                                   // after a string
        "blow_posture",                                                 // the share of its posture that a blow does to whoever is not swinging himself
        "bolder_after", "bolder_reach",                                 // for every so many blades in a row that nobody has parried the cuts reach so many metres farther
        "same_man",                                                     // the share of the posture that a parry costs whoever has been parried last as well
        "fill_after",                                                   // so many blows into the same one, and the other comes
        "gap_from", "gap_to"};                                          // degrees between the two, as the player sees them
    std::vector<std::string> alone{"beat_even", "rest_ticks", "blow_posture", "bolder_after", "bolder_reach",
                                   "empty_cut",                                  // the tick of the empty beat on which he fills it himself after all
                                   "empty_parry",                                // so many times the posture a parry of that one costs him
                                   "empty_harder"};                              // health that this one costs more each time that it strikes him again
    return {
        {"twin_even", ThinkTwinsIn<TwinPart::Even>, {}, {}, {"move_twin_cut", "move_twin_fill"}, beat},
        {"twin_long_short", ThinkTwinsIn<TwinPart::LongShort>, {}, {}, {"move_twin_cut", "move_twin_fill", "move_twin_cross", "move_twin_water"}, beat},
        {"twin_empty", ThinkTwinsIn<TwinPart::Empty>, {}, {}, {"move_twin_cut", "move_twin_cut_2", "move_saku_grasp"}, alone}};
}

}  // namespace hata::ai_detail
