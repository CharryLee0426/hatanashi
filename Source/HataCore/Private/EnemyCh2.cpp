// The three enemies of chapter 2. Owner: package W3a. DESIGN.md 3.1 to 3.6 says who they are, what the right answer to each is, and what was
// settled while they were built.
//
// mechanicState, agreed with the parts that draw and sound them:
//   musketeer: "musketeer_aim" he holds the match over the pan and follows the player; "musketeer_locked" the line is fixed, the ball leaves
//              when the startup of the shot is over; "musketeer_load_1", "_2", "_3" powder, ball, match
//   bomber:    "bomber_toss" he weighs the pot in his hand and looks for open ground
//   shield:    "bundle_plant" he has set the bundle down and stands behind it
//
// What they keep in BrainMemory beside nextThink. `timer` is the tick before which nobody asks for a turn again, if nothing else is said:
//   shield bearer: step 1 = he lifts the bundle that he had set down, until `timer`. beat.from: no press before it. thing: the bundle is not
//                  set down before this tick. other: whom he covers. count: on which side of that man's line he stands, 1 = left.
//                  beat.every: since when the player has been at hand and he himself not where he may strike from, 0 = he is there, or has struck
//   musketeer:     step 1 = the gun is up, until `timer` at most. count: how many of the three calls are still to come, 0 = the gun is loaded.
//                  thing: while he loads, how many calls were done when he began; before that, since when he has been without a clear line, 0 =
//                  he is not. timer: while he loads, no blow with the butt before it. beat.from: when the ball of a comrade left.
//                  lastPosition: no place, but the way on which he goes round whatever is in his line; it fades once the line is clear
//   bomber:        step 1 = he weighs the pot, until `timer` at most; 2 = he runs, until `timer`. beat.from: he drops none before it.
//                  count: for so many ticks he has tried to give ground and could not, or while he runs, how long he has gone along
//                  whatever stands behind him. lastPosition: where he was a tick ago. thing: since when somebody has been too near for him to
//                  throw, 0 = nobody is, or a pot has left his hand since
#include "AiShared.h"

namespace hata::ai_detail {
namespace {

const MoveDef* MoveThat(const FighterDef& body, bool (*wanted)(const MoveDef&)) {
    for (const MoveDef& move : body.moves) if (wanted(move)) return &move;
    return nullptr;
}
bool FliesStraight(const MoveDef& m) { return m.projectileSpeed > 0.0f; }
bool GoesOff(const MoveDef& m) { return m.blast.radius > 0.0f; }
bool HarmsNobody(const MoveDef& m) { return !Harmful(m); }
bool StrikesByHand(const MoveDef& m) { return Harmful(m) && !FliesStraight(m) && !GoesOff(m); }
bool IsThis(const Fighter& f, const MoveDef* move) { const MoveDef* now = CurrentMove(f); return move && now && now->id == move->id; }
bool WithinReach(const Mind& m, const MoveDef& move) { return m.distance <= ReachOf(move, m.foe->def.radius) - kReachMargin; }
Command AttackWith(const MoveDef& move, Vec2 aim) { return {CommandKind::Attack, aim, move.id}; }

// ---- Fire ------------------------------------------------------------------------------------------------------------------------

// The bundle that this man carries; nullptr when he has none.
const Prop* BundleOf(const CombatWorld& world, const Fighter& f) {
    for (const Prop& prop : world.Props()) if (prop.def.kind == PropKind::Cover && prop.def.carrier == f.id) return &prop;
    return nullptr;
}

// Where somebody goes who would like to go `wish`, when a circle is about to go off: out of it if he stands in one, and in any case not into one.
// A blast that only reaches his bundle breaks him as well, so that counts as a part of him.
Vec2 KeepOutOfFire(const Mind& m, Vec2 wish, bool& inside) {
    constexpr float kMargin = 0.25f, kHeed = 0.7f;
    inside = false;
    const Prop* bundle = BundleOf(m.world, *m.me);
    Vec2 out;
    for (const Hazard& hazard : m.world.Hazards()) {
        if (hazard.def.lane || hazard.def.harms == Harms::Player || hazard.age >= hazard.def.warn + hazard.def.active) continue;
        const Vec2 offset = m.me->position - hazard.def.from, away = UnitOr(offset, m.toward * -1.0f);
        const float nearest = std::min(LengthOf(offset) - m.me->def.radius, bundle ? LengthOf(bundle->position - hazard.def.from) - bundle->def.radius : LengthOf(offset));
        const float gap = nearest - hazard.def.radius - kMargin, inward = DotOf(wish, away * -1.0f);
        if (gap < 0.0f) { out = out + away; inside = true; }
        else if (gap < kHeed && inward > 0.0f) wish = wish + away * inward;
    }
    return inside ? UnitOr(out, m.toward * -1.0f) : wish;
}

// ---- Lines -----------------------------------------------------------------------------------------------------------------------

struct Hindrance { bool any = false, friendly = false; float left = 0.0f; };        // left: metres by which it stands to the left of the line
// What a ball meets first on its way from the gunner to the foe: one of his own people, or a cover, their bundle as well.
Hindrance LookDownTheLine(const CombatWorld& world, const Fighter& gunner, const Fighter& foe) {
    constexpr float kElbowRoom = 0.1f;
    const Vec2 offset = foe.position - gunner.position, way = UnitOr(offset, gunner.facing), left{-way.y, way.x};
    float nearest = LengthOf(offset);
    Hindrance found;
    for (const Fighter& f : world.Fighters()) {
        const Vec2 to = f.position - gunner.position;
        const float along = DotOf(to, way), aside = DotOf(to, left);
        if (f.id == gunner.id || f.id == foe.id || !InFight(f) || along <= 0.0f || along >= nearest || std::fabs(aside) > f.def.radius + kProjectileRadius + kElbowRoom) continue;
        nearest = along;
        found = {true, f.team == gunner.team, aside};
    }
    for (const Prop& prop : world.Props()) {
        const Vec2 to = prop.position - gunner.position;
        const float along = DotOf(to, way), aside = DotOf(to, left);
        if (prop.def.kind != PropKind::Cover || prop.def.carrier == gunner.id || along <= 0.0f || along >= nearest || std::fabs(aside) > prop.def.radius) continue;
        nearest = along;
        const Fighter* carrier = world.Find(prop.def.carrier);
        found = {true, carrier && carrier->team == gunner.team, aside};
    }
    return found;
}

// ---- 竹束手 ------------------------------------------------------------------------------------------------------------------------

constexpr float kBesideLine = 1.62f;             // metres from the line to his middle: nearer, and the bundle itself would stop the ball
constexpr float kPressFrom = 1.9f, kPressTo = 4.4f, kPlantFrom = 4.0f, kPlantTo = 2.2f;
constexpr float kFromPots = 4.0f;               // so far from the player he keeps while a pot is meant for the player: then the circle does not reach the bundle
constexpr float kRoomBehind = 1.0f;             // metres that he leaves between himself and the man he covers when he gives ground
constexpr float kPast = 0.8f;                   // so far behind the player he does not get between the two any more
constexpr float kAlignedCos = 0.9781476f;       // 12 degrees
constexpr float kTurnedCos = 0.5f;              // 60 degrees: he has to lift the bundle to face the player again
constexpr Tick kLiftTicks = 22;
constexpr Tick kReelTicks = 56;                 // after a blow that shook the whole bundle he strikes nobody for so long: enough for the next heavy one
constexpr float kAtHand = 3.0f;
constexpr Tick kOffPostTicks = 120;             // so long, with the player at hand, he tries to get to a place from which he may strike; then he does without it
constexpr int kLifts = 1;

bool HasAGun(const Fighter& f) { return MoveThat(f.def, FliesStraight) != nullptr; }
// Whoever shoots or throws needs somebody in front of him. With several bearers and several of them each bearer has his own.
const Fighter* WhomHeCovers(const Mind& m) {
    std::vector<const Fighter*> wards;
    std::size_t before = 0;
    for (const bool gun : {true, false}) for (const Fighter& f : m.world.Fighters()) {
        if (f.team == m.me->team && f.id != m.me->id && Alive(f) && f.def.cover.hits == 0 && HasAGun(f) == gun && (gun || MoveThat(f.def, GoesOff))) wards.push_back(&f);
    }
    for (const Fighter& f : m.world.Fighters()) before += f.team == m.me->team && f.id < m.me->id && Alive(f) && f.def.cover.hits > 0;
    return wards.empty() ? nullptr : wards[before % wards.size()];
}
// Whether the ball may leave at any moment, so that nobody must stand in the way. A gun that has to be loaded shows it; of a bow one knows only
// that it is drawn, because then the archer is taking his turn.
bool NeedsHisLine(const Mind& m, const Fighter& ward) {
    if (!HasAGun(ward)) return false;
    if (!MoveThat(ward.def, HarmsNobody)) return m.tokens.Holds(ward.id);
    const MoveDef* move = CurrentMove(ward);
    if (std::any_of(m.world.Projectiles().begin(), m.world.Projectiles().end(), [&](const Projectile& ball) { return ball.owner == ward.id; })) return true;
    if (ward.phase == Phase::Stagger || ward.phase == Phase::Broken) return false;
    return !move || (FliesStraight(*move) && ward.phase != Phase::Recovery);
}

// Whether one of his own has a pot in hand, or one of theirs is still to go off. It is meant for the spot on which the player stands.
bool PotIsComing(const Mind& m) {
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return f.id != m.me->id && f.team == m.me->team && Alive(f) && MoveThat(f.def, GoesOff) && m.tokens.Holds(f.id); });
}

// Where he wants to stand: close to the player, on the line between him and whoever is covered, or beside that line while it has to be open.
// Farther off while a pot is coming, and past whoever is covered when that one stands too near himself.
Vec2 PlaceBehindTheBundle(Mind& m, const Fighter* ward, bool open, bool pot, float near) {
    const float range = pot ? kFromPots : near;
    const Vec2 close = m.foe->position - m.toward * range;
    if (!ward) return close;
    const Vec2 offset = m.foe->position - ward->position, line = UnitOr(offset, m.toward), left{-line.y, line.x}, mine = m.me->position - ward->position;
    const float length = LengthOf(offset), aside = DotOf(mine, left);
    if (open || (pot && length < range + kRoomBehind)) {
        if (m.memory.count == 0 || std::fabs(aside) > 0.5f) m.memory.count = aside > 0.0f || (aside == 0.0f && m.me->id % 2 == 0) ? 1 : -1;
        const float back = std::sqrt(std::max(range * range - kBesideLine * kBesideLine, 0.0f));
        return m.foe->position - line * back + left * (kBesideLine * static_cast<float>(m.memory.count));
    }
    m.memory.count = 0;
    if (pot && m.distance < range) return close;                                               // no time to go round the player: straight back
    if (DotOf(mine, line) > length + kPast) return close;                                      // the player has got past him: after him
    return ward->position + line * std::max(length - range, pot ? kRoomBehind : length * 0.5f);
}

// Whether he stands where his gunner needs him: out of the line, or in it. Whoever has got past him has to be stopped wherever he is. Without
// the bundle he covers nobody any more and only has to keep out of the way.
bool IsAtHisPost(const Mind& m, const Fighter& ward, bool open, bool bundle) {
    constexpr float kLoose = 0.35f;
    const Vec2 offset = m.foe->position - ward.position, line = UnitOr(offset, m.toward), mine = m.me->position - ward.position;
    const float aside = std::fabs(CrossOf(line, mine));
    if (!bundle) return !open || aside > m.def.fighter.radius + kProjectileRadius + kLoose;
    return open ? aside > kBesideLine - kLoose : aside < kLoose || DotOf(mine, line) > LengthOf(offset) + kPast;
}

// A blow that the bundle does not soften makes him find his feet again before he strikes back.
bool WasShaken(const Mind& m) {
    return std::any_of(m.world.Events().begin(), m.world.Events().end(), [&](const CombatEvent& e) {
        const Fighter* by = e.target == m.me->id && e.outcome == HitOutcome::Blocked ? m.world.Find(e.attacker) : nullptr;
        return by && std::any_of(by->def.moves.begin(), by->def.moves.end(), [&](const MoveDef& move) { return move.id == e.moveId && move.postureDamage >= m.me->def.guardFullFrom; });
    });
}

// Who guards is turned by one kind of order and walks by another, and an order to walk stands for kInputBufferTicks. So he is told to walk every
// now and then, and turned in between.
Command ShuffleBehindTheBundle(const Mind& m, Vec2 wish) {
    constexpr Tick kEvery = CombatWorld::kInputBufferTicks - 1;
    return (m.now + m.me->id) % kEvery == 0 ? Walk(wish) : Command{CommandKind::Guard, m.toward, {}};
}

Command ThinkShieldBearer(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    if (m.moment == Moment::Gone) return {};
    const bool shaken = WasShaken(m);
    if (shaken) memory.timer = std::max(memory.timer, m.now + kReelTicks);
    if (m.moment == Moment::Alone) return Stand(*m.me);
    const FighterDef& body = m.me->def;
    const MoveDef* press = MoveThat(body, [](const MoveDef& move) { return StrikesByHand(move) && move.lunge > 1.0f; });
    const MoveDef* jab = MoveThat(body, [](const MoveDef& move) { return StrikesByHand(move) && move.lunge <= 1.0f; });
    const MoveDef* plant = MoveThat(body, HarmsNobody);
    const Fighter* ward = m.foe ? WhomHeCovers(m) : nullptr;
    const bool open = ward && NeedsHisLine(m, *ward), faces = DotOf(m.me->facing, m.toward) >= kAlignedCos;
    const bool bundle = body.cover.hits <= 0 || m.me->coverHits > 0;
    memory.other = ward ? ward->id : kNoFighter;

    bool inside = false;
    KeepOutOfFire(m, {}, inside);
    const bool pot = PotIsComing(m);
    if (m.moment == Moment::Struck) {
        // The bundle never leaves his hands for a jab. So whoever dodges past him has him turning after him at once, and not at his back.
        const bool past = m.foe && bundle && m.me->phase == Phase::Recovery && m.me->hitstop == 0 && IsThis(*m.me, jab) && DotOf(m.me->facing, m.toward) < kTurnedCos;
        if (!past) return {};
        EndSwing(world, self);
        return {CommandKind::Guard, m.me->facing, {}};
    }
    if (m.moment == Moment::Swinging) {
        if (shaken && IsThis(*m.me, jab) && m.me->phase == Phase::Startup) {             // and the blow that he was about to strike comes to nothing
            EndSwing(world, self);
            return {CommandKind::Guard, m.me->facing, {}};
        }
        if (!IsThis(*m.me, plant)) return m.foe && StillTracking(*m.me) ? Face(m.toward) : Command{};
        memory.mechanicState = "bundle_plant";
        const bool turned = m.foe && DotOf(m.me->facing, m.toward) < kTurnedCos;
        if (m.foe && bundle && !turned && !open && !inside && m.distance > (pot ? kFromPots - 0.3f : kPlantTo)) return {};
        EndSwing(world, self);
        memory.mechanicState.clear();
        if (!turned) return {CommandKind::Guard, m.me->facing, {}};                     // up again in the same step
        memory.step = kLifts;                                                           // the player has come round him: that is worth something
        memory.timer = m.now + kLiftTicks;
        return Face(m.toward);
    }
    memory.mechanicState.clear();
    if (memory.step == kLifts) {
        if (m.now < memory.timer) return Face(m.toward);
        memory.step = 0;
    }

    const Tick pause = 50;
    const auto strike = [&](const MoveDef& move) {
        memory.timer = m.now + Total(move) + pause + static_cast<Tick>(rng.Below(static_cast<std::uint32_t>(pause / 2 + 1)));
        memory.beat.every = 0;
        return AttackWith(move, m.me->facing);
    };
    const bool atHisPost = !ward || IsAtHisPost(m, *ward, open, bundle);
    if (pot || m.distance > kAtHand || (atHisPost && jab && WithinReach(m, *jab))) memory.beat.every = 0; else if (memory.beat.every == 0) memory.beat.every = m.now;
    const bool gaveUp = memory.beat.every > 0 && m.now - memory.beat.every >= kOffPostTicks;        // a wall is in the way, a stone, or the player himself
    if (WantsTurn(m) && faces && !inside && !pot && (atHisPost || gaveUp)) {
        // With the gun up he only jabs: a press would carry him into the line.
        if (press && bundle && !open && m.now >= memory.beat.from && m.distance >= kPressFrom && m.distance <= kPressTo && TakeTurn(m, *press)) {
            memory.beat.from = m.now + ToTicks(Tuned(def.tuning, "press_every", 240));
            return strike(*press);
        }
        if (jab && WithinReach(m, *jab) && TakeTurn(m, *jab)) return strike(*jab);
    }

    const float near = std::min(def.preferredRange, jab ? ReachOf(*jab, m.foe->def.radius) - kReachMargin - 0.1f : def.preferredRange);      // never farther off than he can strike
    const Vec2 place = PlaceBehindTheBundle(m, gaveUp ? nullptr : ward, open, pot, near), offset = place - m.me->position;
    const float away = LengthOf(offset);
    Vec2 wish = away < 0.08f ? Vec2{} : UnitOr(offset, {}) * std::min(away * 3.0f, 1.0f);
    wish = KeepOutOfFire(m, wish + Separation(world, *m.me) * 0.5f, inside);
    if (!bundle && m.me->phase == Phase::Guard) return {CommandKind::ReleaseGuard, {}, {}};      // it broke in his hands: whoever keeps up the guard cannot turn by walking
    if (!bundle) {                                                                      // he looks where he walks now, so he gives no ground: that would show the player his back
        const float ahead = DotOf(wish, m.toward);
        if (!inside && ahead < 0.0f) wish = wish - m.toward * ahead;
        const bool there = !inside && (atHisPost || gaveUp) && (m.distance <= near || (jab && WithinReach(m, *jab)));
        return there || LengthOf(wish) < 0.3f ? Face(m.toward) : Walk(wish);
    }
    if (m.me->phase != Phase::Guard) return {CommandKind::Guard, m.me->facing, {}};      // raised where he looks: it must not snap round
    const bool between = ward && !open && DotOf(m.toward, UnitOr(ward->position - m.me->position, m.toward)) < -0.9f;
    if (plant && between && faces && !inside && m.distance > kPlantFrom && m.now >= memory.thing) {
        memory.thing = m.now + ToTicks(Tuned(def.tuning, "plant_every", 600));
        return AttackWith(*plant, m.me->facing);
    }
    return ShuffleBehindTheBundle(m, wish);
}

// ---- 铁炮足轻 ----------------------------------------------------------------------------------------------------------------------

constexpr int kCalls = 3, kGunUp = 1;
constexpr Tick kSteadyTicks = 30;               // from bringing the gun up to the first moment on which it can go off
constexpr Tick kOverdueTicks = 90;              // so much longer than aim_ticks he waits for his own people to get out of the line
constexpr Tick kNoLineTicks = 240;              // without a clear line for so long he brings the gun up all the same
constexpr Tick kButtPause = 90;
constexpr float kRaisesWithin = 0.85f, kRaisesLateWithin = 0.94f, kLowersBeyond = 1.25f;       // shares of the range of the gun. Once it is up it stays up until his
                                                // count is over, or whoever stepped back for a moment would make him begin anew, again and again
constexpr float kFadeTicks = 15.0f;             // the line has to be clear for so long before he takes it for clear

// He holds a turn and does nothing: his gun is up.
bool IsGunUp(const Mind& m, const Fighter& comrade) {
    const MoveDef* shot = MoveThat(comrade.def, FliesStraight);
    return shot && shot->harmsAll && m.tokens.Holds(comrade.id) && !CurrentMove(comrade);
}
// Two of them take turns: one gun is up at a time, and their balls leave at least partner_gap ticks apart.
bool AnotherGunIsUp(const Mind& m) {
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return f.id != m.me->id && f.team == m.me->team && Alive(f) && IsGunUp(m, f); });
}
void ListenForShots(Mind& m) {
    for (const Fighter& f : m.world.Fighters()) {
        const MoveDef* move = CurrentMove(f);
        if (f.id != m.me->id && f.team == m.me->team && f.phase == Phase::Active && f.phaseTick == 0 && move && FliesStraight(*move) && move->harmsAll) m.memory.beat = {m.now, ToTicks(Tuned(m.def.tuning, "partner_gap", 125))};
    }
}

Command ThinkMusketeer(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    if (m.moment == Moment::Gone) return {};
    const FighterDef& body = m.me->def;
    const MoveDef *shot = MoveThat(body, FliesStraight), *load = MoveThat(body, HarmsNobody), *butt = MoveThat(body, StrikesByHand);
    ListenForShots(m);
    if (load && std::any_of(world.Projectiles().begin(), world.Projectiles().end(), [&](const Projectile& ball) { return ball.owner == self; })) memory.count = kCalls;      // it is there for a tick before it moves
    if (m.moment == Moment::Struck) return {};
    if (m.moment == Moment::Alone || !shot) return Stand(*m.me);

    // Only while he loads: whoever comes close gets the butt, and the call that it interrupts begins anew.
    const auto fendsOff = [&] {
        if (!butt || !m.foe || m.now < memory.timer || m.now < memory.nextThink || !WithinReach(m, *butt)) return false;
        memory.nextThink = m.now + def.thinkInterval;
        return TakeTurn(m, *butt);
    };
    const auto swingButt = [&] {
        memory.mechanicState.clear();
        memory.timer = m.now + Total(*butt) + kButtPause;
        return AttackWith(*butt, m.toward);
    };
    if (m.moment == Moment::Swinging) {
        if (!IsThis(*m.me, load)) {
            if (IsThis(*m.me, shot) && m.me->phase == Phase::Active) memory.mechanicState.clear();
            return m.foe && StillTracking(*m.me) ? Face(m.toward) : Command{};
        }
        const Tick call = std::max(load->startup / kCalls, 1), done = memory.thing * call + m.me->phaseTick;
        const int called = std::clamp(done / call, 0, kCalls - 1);
        memory.count = kCalls - called;
        memory.mechanicState = called == 0 ? "musketeer_load_1" : called == 1 ? "musketeer_load_2" : "musketeer_load_3";
        if (done + 1 >= kCalls * call) {                                                // the third call is over; when he had to begin one anew, before the swing is
            EndSwing(world, self);
            memory.count = memory.thing = 0;
            memory.mechanicState.clear();
            memory.timer = m.now;
            return m.foe ? Face(m.toward) : Stand(*m.me);
        }
        if (!fendsOff()) return {};
        EndSwing(world, self);
        return swingButt();
    }

    bool inside = false;
    KeepOutOfFire(m, {}, inside);
    if (memory.count > 0 && !inside) {
        memory.step = 0;
        if (fendsOff()) return swingButt();
        memory.thing = kCalls - memory.count;
        return AttackWith(*load, m.me->facing);
    }

    if (memory.step == kGunUp) {
        const Tick raised = memory.timer - ToTicks(Tuned(def.tuning, "aim_ticks", 300));
        if (!inside && m.distance < shot->range * (m.now < memory.timer ? kLowersBeyond : 1.0f) && HoldTurn(m)) {
            const Vec2 line = m.me->facing, offset = m.foe->position - m.me->position;
            const bool ahead = DotOf(line, m.toward) > 0.7f, onIt = ahead && std::fabs(CrossOf(line, offset)) <= m.foe->def.radius + kProjectileRadius;
            const MoveDef* his = m.foe->phase == Phase::Startup ? CurrentMove(*m.foe) : nullptr;
            const bool startled = his && onIt && m.distance < Tuned(def.tuning, "fires_at_swing_within", 12.0f), near = ahead && m.distance < Tuned(def.tuning, "fires_within", 6.0f);
            const bool counted = m.now >= memory.timer && (m.now >= memory.timer + kOverdueTicks || !LookDownTheLine(world, *m.me, *m.foe).friendly);
            const bool gap = memory.beat.every == 0 || m.now + 1 + shot->startup >= memory.beat.from + memory.beat.every;
            if (m.now >= raised + kSteadyTicks && gap && (startled || near || counted) && TakeTurn(m, *shot)) {
                memory.step = 0;
                memory.mechanicState = "musketeer_locked";                              // from here on the line does not move any more
                return AttackWith(*shot, line);
            }
            const float pace = m.now < raised + kSteadyTicks ? body.turnDegreesPerSecond : Tuned(def.tuning, "aim_turn", 60.0f);
            return Face(TurnTowards(line, m.toward, pace / static_cast<float>(kTicksPerSecond)));
        }
        memory.step = 0;
        memory.mechanicState.clear();
        memory.timer = m.now + kSteadyTicks;
    }

    // At the edge of a stone the line comes and goes with every step. So he goes on for a moment when it has become clear, and always round on the
    // same side; and only a line that stays clear ends the time for which he has been without one.
    const Hindrance blocked = LookDownTheLine(world, *m.me, *m.foe);
    const Vec2 left{-m.toward.y, m.toward.x}, before = memory.lastPosition;
    const float lasts = LengthOf(before);
    if (blocked.any) {
        const bool goLeft = lasts > 0.0f ? DotOf(before, left) > 0.0f : std::fabs(blocked.left) > 0.05f ? blocked.left < 0.0f : m.me->id % 2 == 0;
        memory.lastPosition = goLeft ? left : left * -1.0f;
        if (memory.thing == 0) memory.thing = m.now;
    } else {
        memory.lastPosition = UnitOr(before, {}) * std::max(lasts - 1.0f / kFadeTicks, 0.0f);
        if (LengthOf(memory.lastPosition) <= 0.0f) memory.thing = 0;
    }
    const bool overdue = memory.thing > 0 && m.now - memory.thing >= kNoLineTicks;       // nobody is safe behind a stone for good
    const bool could = !inside && (!blocked.any || overdue) && m.distance < shot->range * (overdue ? kRaisesLateWithin : kRaisesWithin) && !AnotherGunIsUp(m);
    if (could && WantsTurn(m) && HoldTurn(m)) {                                         // asked last: the answer is given once in thinkInterval ticks, whether he can or not
        memory.step = kGunUp;
        memory.thing = 0;
        memory.lastPosition = {};
        memory.timer = m.now + ToTicks(Tuned(def.tuning, "aim_ticks", 300));
        memory.mechanicState = "musketeer_aim";
        return Face(m.toward);
    }
    Vec2 wish = Prowl(m, 1.5f, 0.5f).direction;
    if (LengthOf(memory.lastPosition) > 0.0f) {                                         // round whatever is in the way
        const float off = m.distance - def.preferredRange;
        wish = UnitOr(memory.lastPosition, left) + m.toward * std::clamp(off * 0.4f, -0.6f, 0.6f) + Separation(world, *m.me);
    }
    wish = KeepOutOfFire(m, wish, inside);
    return LengthOf(wish) < 0.05f ? Face(m.toward) : Walk(wish);
}

// ---- 焙烙手 ------------------------------------------------------------------------------------------------------------------------

constexpr int kWeighs = 1, kRuns = 2;
constexpr Tick kTossTicks = 30, kTossAtMost = 110;      // he weighs the pot at least and at most for so long
constexpr Tick kRunTicks = 80, kDropPause = 170;
constexpr Tick kPinned = 5, kCornered = 30, kAlongWall = 40;
constexpr Tick kFedUpTicks = 240;               // with somebody at his heels for so long, and no pot, he turns round
constexpr float kBreath = 5.5f;                 // so far away he stops running

// Whether a pot that lands there would reach a bundle of his own people. Whoever carries one is slow, and breaks with it.
bool ReachesABundle(const Mind& m, Vec2 at, float radius) {
    return std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) {
        const Prop* bundle = f.team == m.me->team && Alive(f) ? BundleOf(m.world, f) : nullptr;
        return bundle && LengthOf(bundle->position - at) < radius + bundle->def.radius;
    });
}

// Nobody of his own stands where the pot is to land, and no bundle of theirs. What they do once it is in the air is their own business.
bool IsOpenGround(const Mind& m, float radius) {
    return !ReachesABundle(m, m.foe->position, radius) && std::none_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return f.team == m.me->team && Alive(f) && LengthOf(f.position - m.foe->position) < radius + f.def.radius; });
}

// Two circles must not go off one right after the other: whoever has left the first would not know where to go for the second. What another
// one begins on this very tick nobody can see yet, so they take it in turns, each on his own ticks.
bool HasTheFireToHimself(const Mind& m, const MoveDef& pot) {
    Tick before = 0, all = 0;
    for (const Fighter& f : m.world.Fighters()) if (f.team == m.me->team && Alive(f) && MoveThat(f.def, GoesOff)) { ++all; before += f.id < m.me->id; }
    if (m.now % all != before) return false;
    const auto near = [&](Tick other) { return std::abs(m.now + 1 + pot.startup + pot.blast.flight + pot.blast.fuse - other) < AttackTokens::kApart; };
    return std::none_of(m.world.Hazards().begin(), m.world.Hazards().end(), [&](const Hazard& h) { return !h.def.lane && h.age < h.def.warn && near(m.now + h.def.warn - h.age); })
        && std::none_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) {
            const MoveDef* move = f.id != m.me->id && Alive(f) && f.phase == Phase::Startup ? CurrentMove(f) : nullptr;
            return move && GoesOff(*move) && near(m.now + SwingTicksLeft(f) - move->active + move->blast.flight + move->blast.fuse);
        });
}

Command ThinkBomber(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    if (m.moment == Moment::Gone || m.moment == Moment::Struck) return {};
    if (m.moment == Moment::Alone) return Stand(*m.me);
    const MoveDef* toss = MoveThat(m.me->def, [](const MoveDef& move) { return GoesOff(move) && move.blast.flight > 0; });
    const MoveDef* drop = MoveThat(m.me->def, [](const MoveDef& move) { return GoesOff(move) && move.blast.flight == 0; });
    if (m.moment == Moment::Swinging) {
        memory.mechanicState.clear();
        if (!m.foe || !StillTracking(*m.me)) return {};
        Command follow = Face(m.toward);                                                // where it will land is settled with the last tick of the tracking
        follow.distance = m.distance;
        return follow;
    }

    bool inside = false;
    const bool stands = LengthOf(m.me->position - memory.lastPosition) < m.me->def.moveSpeed * kFixedDt * 0.4f;
    memory.lastPosition = m.me->position;
    const float from = Tuned(def.tuning, "throw_from", 6.0f), to = Tuned(def.tuning, "throw_to", 9.0f);
    KeepOutOfFire(m, {}, inside);
    const auto run = [&](Tick least) {
        memory.step = kRuns;
        memory.count = 0;
        memory.timer = m.now + least + kRunTicks;
        memory.mechanicState.clear();
    };
    if (drop && !inside && m.distance < Tuned(def.tuning, "drop_within", 3.0f) && memory.step != kRuns) {
        // With a wall behind him he would only catch himself, and with a bundle where the pot lands (before his feet, towards the player) his own man.
        if (memory.count >= kPinned || ReachesABundle(m, m.me->position + m.toward * drop->range, drop->blast.radius)) { tokens.Release(self); run(0); }
        else if (m.now >= memory.beat.from && HasTheFireToHimself(m, *drop) && TakeTurn(m, *drop)) {
            memory.beat.from = m.now + Total(*drop) + kDropPause;
            memory.thing = 0;
            run(Total(*drop));
            return AttackWith(*drop, m.toward);
        }
    }
    // Whoever stays behind him, too near for a throw and too far for a drop, does not keep him running for ever.
    const bool cramped = m.distance < from, farEnough = toss && m.distance > toss->blast.radius + 1.2f;
    if (!cramped) memory.thing = 0; else if (memory.thing == 0) memory.thing = m.now;
    const bool turns = memory.thing > 0 && m.now - memory.thing >= kFedUpTicks && farEnough && !inside;
    if (memory.step == kRuns && turns) memory.timer = m.now;
    if (memory.step == kRuns && (m.now >= memory.timer || (!inside && m.distance > kBreath))) memory.step = memory.count = 0;
    if (memory.step == kRuns) {
        const Vec2 away = KeepOutOfFire(m, m.toward * -1.0f + Around(m) * 0.5f + Separation(world, *m.me), inside), along{-away.y, away.x};
        if (memory.count == 0 && !stands) return Walk(away);
        // Something stands behind him: along it for a while, and straight on, for whoever keeps turning away from the pot goes round it.
        const Vec2 on = memory.count == 0 ? along * (DotOf(along, Around(m)) < 0.0f ? -1.0f : 1.0f) : UnitOr(m.me->desiredVelocity, along);
        memory.count = memory.count >= kAlongWall ? 0 : memory.count + 1;
        return Walk(on);
    }

    // Too near to throw he gives ground. With a wall behind him he throws from where he is.
    memory.count = !cramped ? 0 : stands ? memory.count + 1 : std::max(memory.count - 1, 0);
    const bool range = toss && m.distance <= std::min(to, toss->range) && (!cramped || turns || (memory.count >= kCornered && farEnough));
    if (memory.step == kWeighs) {
        const Tick began = memory.timer - kTossAtMost;
        const bool late = m.now >= memory.timer;
        if (inside || !toss || m.distance > to + 1.5f || m.distance < toss->blast.radius || (late && !range) || !HoldTurn(m)) {
            memory.step = 0;
            memory.mechanicState.clear();
            memory.timer = m.now + kTossTicks;
        } else if (m.now >= began + kTossTicks && range && (late || IsOpenGround(m, toss->blast.radius)) && HasTheFireToHimself(m, *toss) && TakeTurn(m, *toss)) {
            const Tick pause = 70;
            memory.step = memory.count = 0;
            memory.thing = 0;
            memory.mechanicState.clear();
            memory.timer = m.now + Total(*toss) + toss->blast.fuse + pause + static_cast<Tick>(rng.Below(static_cast<std::uint32_t>(pause / 2 + 1)));
            Command pot = AttackWith(*toss, m.toward);
            pot.distance = m.distance;
            return pot;
        }
    } else if (WantsTurn(m) && range && !inside && HoldTurn(m)) {
        memory.step = kWeighs;
        memory.timer = m.now + kTossAtMost;
        memory.mechanicState = "bomber_toss";
    }
    const Vec2 wish = KeepOutOfFire(m, Prowl(m, 1.0f, 0.5f).direction, inside);
    return LengthOf(wish) < 0.05f ? Face(m.toward) : Walk(wish);
}

}  // namespace

std::vector<EnemyBrainDef> EnemyBrainsOfChapter2() {
    return {
        {Archetype::ShieldBearer, ThinkShieldBearer, {"move_shield_press", "move_shield_jab", "move_shield_plant"},
            {"press_every",                                             // ticks between two presses, at least
             "plant_every"}},                                           // ticks between two times he sets the bundle down
        {Archetype::Musketeer, ThinkMusketeer, {"move_musketeer_shot", "move_musketeer_reload", "move_musketeer_butt"},
            {"aim_ticks", "aim_turn",                                   // how long he waits at most; degrees per second while he aims
             "fires_within", "fires_at_swing_within",                   // metres: fires when the player comes this close, or starts any move this close
             "partner_gap"}},                                           // ticks between the shots of two of them
        {Archetype::Bomber, ThinkBomber, {"move_bomber_throw", "move_bomber_drop"},
            {"throw_from", "throw_to", "drop_within"}}};                // metres to the player
}

}  // namespace hata::ai_detail
