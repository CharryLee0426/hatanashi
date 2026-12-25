// The two ordinary enemies of chapter 4: the monk with his naginata and the drummer. Owner: package W3c. DESIGN.md 3.1 to 3.3 has the numbers and what the
// right answer to each of them is, ARCHITECTURE.md 11.3 how a brain is built, 13.1 every name that is used here, 13.2 what the rules do with a beat.
//
// BrainMemory.mechanicState:
//   "monk_wide"     the sweep, from its first tick: a dodge to the side is no answer, go in or parry; "monk_back" the one that comes back; "monk_high" the
//                   blow from above; "monk_stands" he has put himself between the drummer and the player; "monk_muster" he reads the list, from its first tick,
//                   and "monk_named" somebody has heard his name: the recovery of it. Only from chapter 5 on has he that move, see LaterEnemy in Ai.h and Muster.cpp
//   "drum_beat"     the beat, from its first tick; "drum_on" it has fallen and is in their ears, until the next one; "drum_signal" the three strokes;
//                   "drum_dead" it has fallen where CombatWorld::DrumSilent is true, and nothing was heard; "drum_away" he goes to his place, or away from the
//                   player
//
// What they keep in BrainMemory beside nextThink. `timer` is the tick before which nobody asks for a turn again, if nothing else is said:
//   monk:      step 1 or 2 = he has made up his mind, for the sweep or for the blow from above, until `other` at most. count: so many of his blows have gone
//              past somebody who stood inside his ring, and so many times has somebody come in there; since he last used the butt. thing: so many strings of
//              sweeps since he last struck from above. chargeLanded: somebody is inside his ring. lastPosition, other: on the way to his place before the
//              drummer, whether he comes on. beat.from: while he covers a drummer, the last tick on which one of them was striking; a tick that is
//              still to come: he is on his way out, until then at most. beat.every: before this tick he does not read the list again
//   drummer:   timer: the tick on which the next beat has to begin. While the player is too near he walks first, but not for ever: see kGivesGroundFor.
//              count: beats that were heard since the last strokes. thing: so many in a row that nobody heard. chargeLanded: he has been at his place, or has
//              been driven away before he got there. lastPosition, other: whether he comes on. beat.from: before this tick he does not use the stick again.
//              beat.every: 0 until his first beat has fallen, which waits for nothing but the player at his chest
#include "AiShared.h"

#include <array>

namespace hata::ai_detail {
namespace {

// ---- What both of them have in common ------------------------------------------------------------------------------------------------------

const MoveDef* OneOfHis(const Mind& m, const char* id) { return MoveAt(m.me->def, FindMove(m.me->def, id)); }
bool IsAtMove(const Fighter& f, std::string_view id) { const MoveDef* now = CurrentMove(f); return now && now->id == id; }
bool CanTouch(const Mind& m, const MoveDef& move) { return m.distance <= ReachOf(move, m.foe->def.radius) - kReachMargin; }
bool StandsByHim(const Mind& m, const Fighter& f) { return f.id != m.me->id && f.team == m.me->team && Alive(f); }
bool HasADrum(const Fighter& f) { return FindMove(f.def, "move_drummer_beat") >= 0; }

// Where somebody goes who would like to go `wish`, when a circle is about to go off: out of it, and in any case not into one.
Vec2 PastTheCircles(const Mind& m, Vec2 wish, bool& inside) {
    constexpr float kClear = 0.25f, kMinds = 0.7f;
    inside = false;
    Vec2 out;
    for (const Hazard& hazard : m.world.Hazards()) {
        if (hazard.def.lane || hazard.def.harms == Harms::Player || hazard.age >= hazard.def.warn + hazard.def.active) continue;
        const Vec2 offset = m.me->position - hazard.def.from, away = UnitOr(offset, m.toward * -1.0f);
        const float gap = LengthOf(offset) - m.me->def.radius - hazard.def.radius - kClear, inward = DotOf(wish, away * -1.0f);
        if (gap < 0.0f) { out = out + away; inside = true; }
        else if (gap < kMinds && inward > 0.0f) wish = wish + away * inward;
    }
    return inside ? UnitOr(out, m.toward * -1.0f) : wish;
}
// Goes there, or turns to the player when there is nowhere to go.
Command StepsOrFaces(const Mind& m, Vec2 wish) {
    bool inside = false;
    wish = PastTheCircles(m, wish, inside);
    return LengthOf(wish) < 0.05f ? Face(m.toward) : Walk(wish);
}
// The way to a place, slower on the last steps.
Vec2 StepsTo(const Mind& m, Vec2 place) {
    const Vec2 offset = place - m.me->position;
    const float away = LengthOf(offset);
    return away < 0.15f ? Vec2{} : UnitOr(offset, {}) * std::min(away * 3.0f, 1.0f);
}

// ---- 薙刀僧 ------------------------------------------------------------------------------------------------------------------------------

constexpr int kSweeps = 1, kFromAbove = 2;
constexpr Tick kMonkRests = 40;                 // from the end of a string to the next one, and up to as many more
constexpr Tick kWalksUpFor = 90;                // so long he tries to come near enough for a blow that he has made up his mind for
constexpr float kMakesUpHisMind = 0.6f;         // metres beyond the distance that he keeps: so near he begins to think of a blow, and nobody passes him nearer than that
constexpr float kOpensFrom = 2.6f;              // from so near he sweeps. The blade reaches much farther; but from farther away a jump to the side in good time would carry somebody out of its reach
constexpr float kMonkLetsGo = 0.3f;              // so far out of reach of the sweep that comes back he does not send it: whoever steps back finds nobody open
constexpr Tick kIsBackIn = 24;                  // ... but one who comes after him, so many ticks later
constexpr float kOutOfTheRing = 0.4f;           // metres beyond the ring: only from there he can come in again
constexpr Tick kTurnsItRound = 6;
constexpr Tick kRoundIt = 20, kTriesOneSide = 45;
constexpr float kOnHisPost = 0.5f, kOffHisPost = 1.6f;      // metres from the place where he covers the drummer
constexpr Tick kNobodyStrikes = 360;            // three beats without a blow from anybody: then there is nobody but him to go, and he goes out for one string
constexpr Tick kGoesOutFor = 600;               // so long he may be on his way for that: from one end of the largest room to the other
constexpr Tick kLooksRound = 30;                // so long after somebody has fallen he takes the list out
constexpr Tick kInTime = 15;                    // and not for one who would be dead before he comes to his name, or just after it
constexpr float kAstray = 2.0f;                 // so many metres farther from the drummer than his place he lets the player go, and walks back

// Somebody on his side who is no drummer is striking, or runs, shoots or throws.
bool SomebodyStrikes(const Mind& m) {
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) {
        const MoveDef* move = CurrentMove(f);
        return f.team == m.me->team && Alive(f) && !HasADrum(f) && move && Harmful(*move);
    });
}

// The drummer before whom he stands. Of two monks it is the one who is nearer to him; the other one is free.
const Fighter* DrummerHeCovers(const Mind& m) {
    const Fighter* ward = nullptr;
    float nearest = 0.0f;
    for (const Fighter& f : m.world.Fighters()) {
        if (!StandsByHim(m, f) || !HasADrum(f)) continue;
        const float mine = LengthOf(f.position - m.me->position);
        const bool taken = std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& other) {
            const float his = LengthOf(f.position - other.position);
            return StandsByHim(m, other) && other.def.id == m.me->def.id && (his < mine || (his == mine && other.id < m.me->id));
        });
        if (!taken && (!ward || mine < nearest)) { ward = &f; nearest = mine; }
    }
    return ward;
}
bool SomebodyAnswers(const Mind& m) { return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return f.team == m.me->team && f.answers > 0; }); }
// The player stands by his banner: there he wants to stay, and a sweep reaches him wherever in the circle he goes.
bool KeepsToHisBanner(const Mind& m) {
    const Prop* banner = m.world.BannerOf(m.foe->id);
    return banner && !banner->given && LengthOf(m.foe->position - banner->position) <= m.foe->def.banner.radius;
}

Command ThinkMonk(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    if (m.moment == Moment::Gone) { memory.chargeLanded = false; return {}; }
    const MoveDef *sweep = OneOfHis(m, "move_monk_sweep_1"), *drop = OneOfHis(m, "move_monk_drop"), *butt = OneOfHis(m, "move_monk_butt");
    if (m.moment == Moment::Alone || !sweep || !drop || !butt) return Stand(*m.me);
    // Coming inside the ring counts, and so does a whole string that has gone over somebody who stayed there.
    const float ring = sweep->innerRadius;
    const bool close = m.distance < ring;
    if (close && !memory.chargeLanded) ++memory.count;
    memory.chargeLanded = m.distance < ring + (memory.chargeLanded ? kOutOfTheRing : 0.0f);
    if (m.moment == Moment::Swinging) return m.foe && StillTracking(*m.me) ? Face(m.toward) : Command{};
    if ((IsAtMove(*m.me, "move_monk_sweep_2") || IsAtMove(*m.me, drop->id)) && m.me->phase == Phase::Recovery && m.me->phaseTick == 0 && m.me->hitstop == 0 && close) ++memory.count;
    const bool knows = memory.count >= ToTicks(Tuned(def.tuning, "butt_after", 2));
    const Fighter* ward = DrummerHeCovers(m);
    const float thinks = def.preferredRange + kMakesUpHisMind, guard = Tuned(def.tuning, "guard_distance", 3.0f);
    const bool astray = ward && LengthOf(ward->position - m.me->position) > guard + kAstray && m.me->staggerImmune == 0;          // he answers whoever has just struck him all the same
    if (!ward || memory.beat.from == 0 || SomebodyStrikes(m)) memory.beat.from = m.now;        // 0: he has just come in
    const bool called = tokens.CalledFor(self, m.now) != 0 && (!ward || m.distance <= thinks);           // no drum calls him away from the drummer
    bool burns = false;
    PastTheCircles(m, {}, burns);

    const MoveDef* list = OneOfHis(m, "move_monk_muster");
    const auto swing = [&](const MoveDef& move, Vec2 aim) {
        memory.step = 0;
        memory.timer = m.now + Total(move) + kMonkRests + static_cast<Tick>(rng.Below(static_cast<std::uint32_t>(kMonkRests) + 1));
        if (move.id == butt->id) memory.count = 0;
        if (move.id == drop->id) memory.thing = 0;
        if (move.id == sweep->id) ++memory.thing;
        memory.mechanicState = move.id == sweep->id ? "monk_wide" : move.id == drop->id ? "monk_high" : move.id == butt->id ? "" : "monk_back";
        return Command{CommandKind::Attack, aim, move.id};
    };
    if (m.moment == Moment::Struck) {
        if (m.me->phase != Phase::Recovery) return {};
        memory.mechanicState = list && IsAtMove(*m.me, list->id) && (memory.mechanicState == "monk_named" || SomebodyAnswers(m)) ? "monk_named" : "";
        if (const MoveDef* back = NextInString(*m.me)) {
            if (m.distance > ReachOf(*back, m.foe->def.radius) + kMonkLetsGo) { memory.timer = m.now + kIsBackIn; return {}; }
            // Instead of a second blade that would go over his head whoever has come in there once too often gets the other end of it.
            const bool instead = close && knows && !OutOfTurn(m, *butt);
            if (instead) EndSwing(world, self);
            // The tracking lets him turn by 50 degrees more, and the blade goes round for 240: past him nobody is safe but in a narrow piece straight behind. Inside is, and away is.
            return instead ? swing(*butt, m.toward) : swing(*back, m.me->facing);
        }
        // He has struck the guard out of the player's hands: that one stands there for longer than it takes to turn the shaft round.
        if (m.foe->phase == Phase::Broken && IsAtMove(*m.me, drop->id) && RecoveryTick(*m.me) >= kTurnsItRound && CanTouch(m, *butt) && TakeTurn(m, *butt)) { EndSwing(world, self); return swing(*butt, m.toward); }
        return {};
    }

    // Nobody whom the player leaves lying there stays there, unless he goes for the one who reads. With somebody at his chest he has no hand free for it, nor when the drum calls him.
    if (list && !close && !called && !burns && m.now >= memory.beat.every) {
        const Fighter* man = m.world.LastFallen(m.me->team, m.me->position, list->range);
        if (man && m.now >= man->fellOn + kLooksRound && m.now + list->startup + kInTime < man->fellOn + man->lies) {
            memory.step = 0;
            memory.beat.every = m.now + Total(*list) + ToTicks(Tuned(def.tuning, "muster_rests", 240));
            memory.timer = std::max(memory.timer, m.now + Total(*list));
            memory.mechanicState = "monk_muster";
            return {CommandKind::Attack, UnitOr(man->position - m.me->position, m.toward), list->id};
        }
    }

    if (close) memory.timer = std::min(memory.timer, m.now);                            // somebody who stands at his chest leaves him no rest
    if (memory.step != 0 && (m.now >= memory.other || (!called && m.tokens.InTurn(m.now) && memory.beat.from <= m.now))) { memory.step = 0; memory.timer = std::max(memory.timer, m.now + kIsBackIn); memory.beat.from = std::min(memory.beat.from, m.now); }
    if (memory.step == 0 && (called || m.distance <= thinks + (ward ? 0.0f : 1.0f)) && (close || !astray) && WantsTurn(m, close ? 1.0f : 0.0f)) {
        // The first thing that anybody sees of him is a sweep, and after every blow from above there is one again.
        memory.step = memory.thing >= 1 && !KeepsToHisBanner(m) && rng.Below(2) == 0 ? kFromAbove : kSweeps;
        memory.other = m.now + kWalksUpFor;
    }
    if (memory.step == 0 && ward && m.now - memory.beat.from > kNobodyStrikes) {        // or the last two of a room would stand there for ever, and the player before them
        memory.step = kSweeps;
        memory.other = m.now + kGoesOutFor;
        memory.beat.from = memory.other;
    }
    if (memory.step != 0 && !burns) {
        // Called by the drum he strikes once, from above: his two sweeps would leave no room for the one whose turn is forty ticks later.
        const MoveDef& blow = close && knows ? *butt : close || called || memory.step == kFromAbove ? *drop : *sweep;
        const bool near = CanTouch(m, blow) && (called || blow.id != sweep->id || m.distance <= kOpensFrom);
        if (near && TakeTurn(m, blow)) return swing(blow, m.toward);
        if (!near) { memory.mechanicState.clear(); return StepsOrFaces(m, m.toward + Separation(world, *m.me) * 0.5f); }
    }

    if (ward && !close && (m.distance > thinks || (astray && memory.step == 0))) {
        // He goes no farther from the drummer than this, whatever the others do. Whoever wants the drum has to come past his blade.
        const Vec2 ahead = UnitOr(m.foe->position - ward->position, m.toward);
        const Vec2 place = ward->position + ahead * std::min(guard, LengthOf(m.foe->position - ward->position));
        const float away = LengthOf(place - m.me->position);
        memory.mechanicState = away <= (memory.mechanicState == "monk_stands" ? kOffHisPost : kOnHisPost) ? "monk_stands" : "";
        if (away < 0.3f || LengthOf(m.me->position - memory.lastPosition) > 0.25f) { memory.lastPosition = m.me->position; memory.other = m.now; }
        Vec2 way = away < 0.3f ? Vec2{} : StepsTo(m, place) + Separation(world, *m.me) * 0.5f;
        // A stone, or the drummer himself, is in his way: he goes round it, and when the one side is barred round the other.
        if (const Tick stuck = m.now - memory.other; stuck > kRoundIt) way = Vec2{-way.y, way.x} * ((stuck / kTriesOneSide + self) % 2 == 0 ? 1.0f : -1.0f) + way * 0.3f;
        return StepsOrFaces(m, way);
    }
    memory.mechanicState.clear();
    return StepsOrFaces(m, Prowl(m, 0.4f, 0.4f).direction);
}

// ---- 阵太鼓 ------------------------------------------------------------------------------------------------------------------------------

constexpr Tick kGivesGroundFor = 90;            // so much later than he should he may beat it because he walks: out of the player's way, to his place, or nearer to the fight. Then he has to beat, and stands still for two seconds: that is when he can be had
constexpr float kHeardThere = 1.0f;             // metres that he is nearer to the player than his drum can be heard, for that is where his men are
constexpr Tick kLooksAtIt = 60;                 // so long he looks down at a drum that has made no sound
constexpr int kNobodyHeard = 2;                 // after so many of them he understands, and carries it out of the circle
constexpr Tick kCarriesItFor = 120;
constexpr Tick kSticksRest = 180;               // from one blow with the stick to the next. He is no fighter: between two of them there is a beat
constexpr Tick kGetsNowhere = 15;               // a wall, a rail or somebody is in his way
constexpr float kStepsOnto = 0.4f;              // metres ahead of him that he looks at, so as not to walk into the circle in which no drum sounds
constexpr float kKeepsClear = 3.0f;             // so near the player he does not pass on his way to a place

// The nearest of the places that the room has for a drummer: far enough from the player and near enough to be heard there, with no banner by it, not taken, and not
// behind the player's back.
bool FindsADrumPlace(const Mind& m, float keeps, float farthest, Vec2& found) {
    constexpr float kOnTheSpot = 1.5f;
    bool any = false;
    float best = 0.0f;
    for (const PointDef& place : m.world.Points()) {
        const float theirs = LengthOf(place.at - m.foe->position);
        if (place.id != "drum" || theirs < keeps || theirs > farthest || m.world.DrumSilent(place.at)) continue;
        const Vec2 way = place.at - m.me->position, unit = UnitOr(way, m.toward), foe = m.foe->position - m.me->position;
        const float length = LengthOf(way), along = std::clamp(DotOf(foe, unit), 0.0f, length);
        if (length > kOnTheSpot && LengthOf(foe - unit * along) < kKeepsClear) continue;
        // Another drummer goes to the one that is nearest to himself.
        const bool taken = std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) {
            const float his = LengthOf(f.position - place.at);
            return StandsByHim(m, f) && HasADrum(f) && (his < length || (his == length && f.id < m.me->id)) && std::none_of(m.world.Points().begin(), m.world.Points().end(), [&](const PointDef& p) { return p.id == "drum" && LengthOf(f.position - p.at) < his; });
        });
        if (taken || (any && length >= best)) continue;
        any = true; best = length; found = place.at;
    }
    return any;
}
// Away from the player, and a little to that side on which one of his own people stands between the two.
Vec2 BehindTheMen(const Mind& m) {
    const Vec2 away = m.toward * -1.0f, left{-m.toward.y, m.toward.x};
    const Fighter* shield = nullptr;
    for (const Fighter& f : m.world.Fighters()) if (StandsByHim(m, f) && !HasADrum(f) && LengthOf(f.position - m.foe->position) < m.distance && (!shield || LengthOf(f.position - m.me->position) < LengthOf(shield->position - m.me->position))) shield = &f;
    if (!shield) return away;
    const Vec2 line = UnitOr(shield->position - m.foe->position, away);
    return UnitOr(away + left * std::clamp(DotOf(line, left) * 1.5f, -0.8f, 0.8f), away);
}

Command ThinkDrummer(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    if (m.moment == Moment::Gone) return {};
    const MoveDef *beat = OneOfHis(m, "move_drummer_beat"), *strokes = OneOfHis(m, "move_drummer_signal"), *stick = OneOfHis(m, "move_drummer_stick");
    if (!beat || !strokes || !stick) return Stand(*m.me);
    const Tick every = std::max(ToTicks(Tuned(def.tuning, "beat_every", 120)), 1);
    const auto next = [&]() -> const MoveDef& { return memory.count >= std::max(ToTicks(Tuned(def.tuning, "signal_after", 3)), 1) ? *strokes : *beat; };

    if (m.moment == Moment::Swinging) {
        const bool struck = m.me->phase == Phase::Active && m.me->phaseTick == 0 && m.me->hitstop == 0, isBeat = IsAtMove(*m.me, beat->id);
        if (!struck || IsAtMove(*m.me, stick->id)) return StillTracking(*m.me) && m.foe ? Face(m.toward) : Command{};
        if (world.DrumSilent(m.me->position)) {
            tokens.Drum(0, self);
            ++memory.thing;
            memory.mechanicState = "drum_dead";
        } else {
            memory.count = isBeat ? memory.count + 1 : 0;
            memory.thing = 0;
            // It stays in their ears until the next one, and the three strokes that come in the place of a beat take a little longer.
            const Tick rest = std::max(Total(*CurrentMove(*m.me)) - m.me->action.startup, every - next().startup);
            tokens.Drum(m.now + std::max(every, rest + next().startup) + 1, self, m.me->position, beat->range);
            if (!isBeat) CallInTurn(m, strokes->range, m.now + every, std::max(ToTicks(Tuned(def.tuning, "signal_gap", 40)), 1));
            memory.mechanicState = "drum_on";
        }
        memory.beat.every = every;
        memory.timer = m.now - 1 + every - next().startup;                              // it fell on the tick before this one
        return {};
    }
    if (m.moment == Moment::Alone) return Stand(*m.me);
    // On the last tick of a beat he is free already as far as the next one goes, so that they fall two seconds apart and not a tick more.
    const bool drums = IsAtMove(*m.me, beat->id) || IsAtMove(*m.me, strokes->id), over = m.me->hitstop == 0 && drums && m.me->phase == Phase::Recovery && RecoveryTick(*m.me) + 1 >= CurrentMove(*m.me)->recovery;
    if (memory.mechanicState == "drum_dead" && m.now - (memory.timer - every + next().startup) >= kLooksAtIt) memory.mechanicState.clear();
    if (m.moment == Moment::Struck && !over) return {};

    if (CanTouch(m, *stick) && m.now >= memory.beat.from && WantsTurn(m) && TakeTurn(m, *stick)) {
        memory.timer = m.now + Total(*stick);
        memory.beat.from = memory.timer + kSticksRest;
        memory.mechanicState.clear();
        return {CommandKind::Attack, m.toward, stick->id};
    }

    // Where he would like to go before he beats it again, and how much later than he should he may be for that.
    const float keeps = Tuned(def.tuning, "keeps_from", 8.0f), farthest = std::max(beat->range - kHeardThere, keeps);
    const auto hears = [&](const Fighter& f) { return StandsByHim(m, f) && !HasADrum(f); };
    const Fighter* man = nullptr;                                                       // the nearest of those for whom he beats it
    for (const Fighter& f : world.Fighters()) if (hears(f) && (!man || LengthOf(f.position - m.me->position) < LengthOf(man->position - m.me->position))) man = &f;
    Vec2 wish, place;
    Tick most = 0;
    if (man && memory.thing >= kNobodyHeard && world.DrumSilent(m.me->position)) {
        const Prop* banner = world.BannerOf(m.foe->id);
        const Vec2 out = UnitOr(banner ? UnitOr(m.me->position - banner->position, m.toward * -1.0f) - m.toward * 0.7f : m.toward * -1.0f, m.toward * -1.0f), left{-out.y, out.x};
        // Straight out of it. When that has not helped there is a wall: then along it, straight out from there, and the next time along it to the other side.
        wish = std::array{out, left, out, left * -1.0f}[static_cast<std::size_t>((memory.thing - kNobodyHeard) % 4)];
        most = kCarriesItFor;
    } else if (man && m.distance < keeps) {
        wish = FindsADrumPlace(m, keeps, farthest, place) ? StepsTo(m, place) : BehindTheMen(m);
        most = kGivesGroundFor;
        memory.chargeLanded = true;
    } else if (man && m.distance > farthest) {
        wish = m.toward;                                                                // out of hearing of the fight a beat is worth nothing
        most = kGivesGroundFor;
    } else if (man && !memory.chargeLanded && FindsADrumPlace(m, keeps, farthest, place) && LengthOf(place - m.me->position) > 0.4f) {
        wish = StepsTo(m, place);
        most = memory.beat.every == 0 ? 0 : kGivesGroundFor;                            // the first one he beats where he stands: that is how he is noticed
    } else if (man && LengthOf(man->position - m.me->position) > beat->range && DotOf(UnitOr(man->position - m.me->position, {}), m.toward) * m.me->def.moveSpeed * kFixedDt < m.distance - keeps) {
        wish = StepsTo(m, man->position);
        most = kGivesGroundFor;
    }
    if (const Prop* banner = world.BannerOf(m.foe->id); banner && !world.DrumSilent(m.me->position) && world.DrumSilent(m.me->position + UnitOr(wish, {}) * kStepsOnto)) {
        const Vec2 in = UnitOr(banner->position - m.me->position, m.toward);            // round the circle of the banner, and not into it
        wish = wish - in * std::max(DotOf(wish, in), 0.0f);
    }
    bool burns = false;
    const Vec2 out = PastTheCircles(m, wish, burns);
    if (burns) return Walk(out);
    if (memory.mechanicState != "drum_away" || LengthOf(m.me->position - memory.lastPosition) > 0.25f) { memory.lastPosition = m.me->position; memory.other = m.now; }
    if (LengthOf(out) >= 0.3f && m.now < memory.timer + most && m.now - memory.other < kGetsNowhere) {
        memory.mechanicState = "drum_away";
        return Walk(out);
    }
    if (m.now >= memory.timer) {
        memory.mechanicState = &next() == strokes ? "drum_signal" : "drum_beat";
        return {CommandKind::Attack, m.toward, next().id};
    }
    if (memory.mechanicState == "drum_away") memory.mechanicState.clear();
    return Face(m.toward);
}

}  // namespace

std::vector<EnemyBrainDef> EnemyBrainsOfChapter4() {
    return {
        {Archetype::Monk, ThinkMonk, {"move_monk_sweep_1", "move_monk_sweep_2", "move_monk_drop", "move_monk_butt"},
            {"butt_after",                                              // so many of his blows have gone past somebody inside his ring before he uses the butt
             "guard_distance",                                          // metres before the drummer while he covers him
             "muster_rests"}},                                          // ticks from the end of one reading to the next one
        {Archetype::Drummer, ThinkDrummer, {"move_drummer_beat", "move_drummer_signal", "move_drummer_stick"},
            {"beat_every",                                              // ticks from one beat to the next
             "signal_after",                                            // so many beats, and then the three strokes
             "signal_gap",                                              // ticks between the blows that they call for
             "keeps_from"}}};                                           // nearer than this to the player he goes away from him first
}

}  // namespace hata::ai_detail
