// Decisions of ordinary enemies. ThinkEnemy must be called once per simulation tick for each of them, also after death,
// so that it can keep or return its attack token. The numbers behind each decision come from Content/Data/enemies.
#include "AiShared.h"

namespace hata {
namespace {

using namespace ai_detail;

constexpr Tick kGiveUpTicks = 100;              // a swarmer that cannot reach the player lets somebody else have the turn
constexpr float kSquareCos = 0.9659258f;        // 15 degrees: a spear thrust goes where the wall already points
constexpr float kFacedCos = 0.9961947f;         // 5 degrees: close enough to stop turning and shuffle on

const MoveDef* FindTelegraph(const FighterDef& fighter, bool (*wanted)(Telegraph)) {
    for (const MoveDef& move : fighter.moves) if (Harmful(move) && wanted(move.telegraph)) return &move;
    return nullptr;
}
bool IsCharge(Telegraph t) { return t == Telegraph::Charge; }
bool IsShot(Telegraph t) { return t == Telegraph::Projectile; }
bool IsBlow(Telegraph t) { return t != Telegraph::Charge && t != Telegraph::Projectile; }

// The four of chapter 1 ask the tokens, which know what every other ordinary enemy is up to, and not Clashes, which also looks at the boss: the
// chapter must stay as it is, and no room of the game puts one of them beside a boss with a blow of the opposite kind.
Command Swing(Mind& m, const MoveDef& move, Vec2 aim, Tick pause) {
    if (OutOfTurn(m, move)) return Face(aim);
    m.memory.step = 0;
    m.memory.mechanicState.clear();
    if (m.me->stamina < move.staminaCost || !m.tokens.TryAcquire(m.me->id, m.now, TokenTicks(move, move.startup + move.active, m.distance), BlowsOf(m.me->def, move, m.now + 1 + move.startup), false)) return {};
    m.memory.timer = m.now + Total(move) + pause + static_cast<Tick>(m.rng.Below(static_cast<std::uint32_t>(pause / 2 + 1)));
    return {CommandKind::Attack, aim, move.id};
}

// One of the ring steps in when it gets a turn, cuts once, and is then slow to recover. Nobody wants to go first, but
// they jump at a player who is busy swinging at somebody else.
Command ThinkSwarmer(Mind& m) {
    const MoveDef& cut = *FindTelegraph(m.me->def, IsBlow);
    const Tick pause = 70;
    if (m.memory.step == 1) {
        if (m.now < m.memory.timer && m.tokens.TryAcquire(m.me->id, m.now, kHoldSlack)) {
            if (m.distance <= ReachOf(cut, m.foe->def.radius) - kReachMargin) return Swing(m, cut, m.toward, pause);
            return Walk(m.toward + Separation(m.world, *m.me) * 0.5f);
        }
        m.tokens.Release(m.me->id);
        m.memory.step = 0;
        m.memory.timer = m.now + pause;
    }
    const bool busy = m.foe->phase == Phase::Startup || m.foe->phase == Phase::Active || m.foe->phase == Phase::Recovery;
    if (WantsTurn(m, busy ? 1.0f : 0.0f) && m.distance < m.def.preferredRange + 2.0f && m.tokens.TryAcquire(m.me->id, m.now, kHoldSlack)) {
        m.memory.step = 1;
        m.memory.timer = m.now + kGiveUpTicks;
        return Walk(m.toward);
    }
    return Prowl(m, 0.4f, 0.45f);
}

// Shuffles forward behind a raised guard. It turns slowly and only thrusts straight ahead, so its side is the way in.
Command ThinkSpearWall(Mind& m) {
    const MoveDef& thrust = *FindTelegraph(m.me->def, IsBlow);
    const bool guarding = m.me->phase == Phase::Guard;
    if (m.distance > m.def.preferredRange + (guarding ? 4.0f : 2.5f)) return guarding ? Stand(*m.me) : Walk(m.toward + Separation(m.world, *m.me));
    if (!guarding) return {CommandKind::Guard, m.me->facing, {}};                       // raised where it points: it must not snap round to a player at its side
    const bool lined = DotOf(m.me->facing, m.toward) >= kSquareCos && m.distance <= ReachOf(thrust, m.foe->def.radius) - kReachMargin;
    if (WantsTurn(m) && lined) return Swing(m, thrust, m.me->facing, 55);
    // One command per tick, so it either turns or shuffles. Each Guard command turns it by one tick of its turn rate.
    if (DotOf(m.me->facing, m.toward) < kFacedCos) return {CommandKind::Guard, m.toward, {}};
    const float off = m.distance - m.def.preferredRange;
    const Vec2 step = off > 0.1f ? m.toward : off < -1.0f ? m.toward * -1.0f : Vec2{};
    return Walk(step + Separation(m.world, *m.me));
}

// Hops back to make room, then runs down a line it chose before it moved. A player who stays right next to it may get a
// shove instead.
Command ThinkCharger(Mind& m) {
    const MoveDef& charge = *FindTelegraph(m.me->def, IsCharge);
    const MoveDef* shove = FindTelegraph(m.me->def, IsBlow);
    constexpr float kRunUp = 3.0f;
    // Half of its reach: the run is long enough to catch a player who only backs away from it.
    const bool inReach = m.distance <= ReachOf(charge, m.foe->def.radius) * 0.5f, madeRoom = m.memory.step == 1;
    const auto run = [&] {
        const Tick arrives = charge.startup + RunTicks(charge, m.distance);
        const bool predicts = m.rng.Below(2) == 0;                                      // so neither standing still nor strolling on is safe
        return Swing(m, charge, predicts ? Lead(*m.me, *m.foe, arrives) : m.toward, 50);
    };
    if (madeRoom && inReach) return run();
    m.memory.step = 0;
    const bool close = shove && m.distance <= ReachOf(*shove, m.foe->def.radius) - kReachMargin;
    if (close && m.foe->phase == Phase::Guard) m.memory.timer = std::min(m.memory.timer, m.now);   // no need to wait for an opening
    if (WantsTurn(m)) {
        const bool rested = m.me->stamina >= m.me->def.dodgeCost;
        if (inReach && (m.distance >= kRunUp || (!rested && !close))) return run();         // too winded to hop back: he runs from where he is
        if (close && (!rested || m.foe->phase == Phase::Guard || m.rng.Below(2) == 0)) return Swing(m, *shove, m.toward, 25);   // a guard does not stop it
        if (rested && m.distance < kRunUp) { m.memory.step = 1; return {CommandKind::Dodge, m.toward * -1.0f, {}}; }
    }
    return Prowl(m, 1.0f, 0.4f);
}

// Stands still to aim, looses one arrow, and then needs time to nock the next. Rushed, he hops back and draws in the air, so
// that running straight at him ends in an arrow. Out of breath or with a wall behind him he can only run, and then he falls.
Command ThinkArcher(Mind& m) {
    const MoveDef& shot = *FindTelegraph(m.me->def, IsShot);
    const float farthest = ReachOf(shot, m.foe->def.radius) * 0.85f;
    constexpr Tick kAimTicks = 24, kNockTicks = 70;
    constexpr float kRushed = 4.2f, kBeside = 2.4f;
    const auto draw = [&](int step) { m.memory.step = step; m.memory.timer = m.now + kAimTicks; m.memory.mechanicState = "aim"; };
    if (m.memory.step != 2 && m.distance < kRushed && m.now >= m.memory.nextThink && m.me->stamina >= m.me->def.dodgeCost) {
        m.memory.nextThink = m.now + m.def.thinkInterval;
        draw(2);                                                                        // more sideways than back: there is often a wall behind him
        return {CommandKind::Dodge, UnitOr(m.toward * -1.0f + Around(m) * 1.5f, m.toward * -1.0f), {}};
    }
    if (m.memory.step != 0) {
        if (m.distance <= farthest && m.distance >= kBeside && m.tokens.TryAcquire(m.me->id, m.now, kHoldSlack)) {
            if (m.now < m.memory.timer) return Face(m.toward);
            const Tick arrives = shot.startup + FlightTicks(shot, m.distance);
            const bool predicts = m.rng.Below(2) == 0;
            return Swing(m, shot, predicts ? Lead(*m.me, *m.foe, arrives) : m.toward, kNockTicks);
        }
        m.memory.step = 0;
        m.memory.mechanicState.clear();
        m.memory.timer = m.now + kAimTicks;
    }
    if (WantsTurn(m) && m.distance <= farthest && m.distance >= kBeside && m.tokens.TryAcquire(m.me->id, m.now, kHoldSlack)) {
        draw(1);
        return Face(m.toward);
    }
    return Prowl(m, 1.5f, 0.7f);
}

// memory.step is above 0 while the enemy is acting on a turn it took: stepping in, aiming, or hopping back (2 for the archer);
// memory.timer is when it may attack again, or when that turn runs out. The only mechanicState is "aim": the archer draws
// and still follows the player. Its line is fixed when the attack's startup begins.
Command ThinkOwn(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    if (const EnemyBrainDef* own = BrainOf(def.archetype); own && own->think) return own->think(def, memory, world, self, target, tokens, rng);
    Mind mind = Attend(def, memory, world, self, target, tokens, rng);
    switch (mind.moment) {
        case Moment::Gone: case Moment::Struck: return {};
        case Moment::Swinging: return mind.foe && StillTracking(*mind.me) ? Face(mind.foe->position - mind.me->position) : Command{};
        case Moment::Alone: return Stand(*mind.me);
        case Moment::Free: break;
    }
    const FighterDef& body = mind.me->def;
    switch (def.archetype) {
        case Archetype::Swarmer: if (FindTelegraph(body, IsBlow)) return ThinkSwarmer(mind); break;
        case Archetype::SpearWall: if (FindTelegraph(body, IsBlow)) return ThinkSpearWall(mind); break;
        case Archetype::Charger: if (FindTelegraph(body, IsCharge)) return ThinkCharger(mind); break;
        case Archetype::Archer: if (FindTelegraph(body, IsShot)) return ThinkArcher(mind); break;
        case Archetype::ShieldBearer: case Archetype::Musketeer: case Archetype::Bomber: break;      // EnemyCh2.cpp
        // LoadEnemy rejects these until each has a behaviour of its own.
        case Archetype::Duelist: case Archetype::Drummer: case Archetype::Ambusher: case Archetype::Grappler: case Archetype::Monk:
        case Archetype::Attendant: case Archetype::AllyHold: case Archetype::AllyShield: break;
    }
    return Stand(*mind.me);
}

// The banner that somebody has given up and that is near enough to draw him, and the blow that he would strike it with; nullptr without either. A bow or a
// gun is no use against a pole, and a man in hiding does not come out for it.
const Prop* BaitFor(const CombatWorld& world, const Fighter& me, const MoveDef*& with) {
    if (world.Props().empty() || !Alive(me) || me.unseen) return nullptr;
    for (const Fighter& bearer : world.Fighters()) {
        const Prop* bait = bearer.team != me.team ? world.BannerOf(bearer.id) : nullptr;
        if (!bait || !bait->given || LengthOf(bait->position - me.position) > bearer.def.banner.decoyRadius) continue;
        const auto reaches = [&](const MoveDef& move) { return (move.damage > 0.0f || move.postureDamage > 0.0f) && !move.lane && move.blast.radius <= 0.0f && move.innerRadius <= 0.0f && IsBlow(move.telegraph); };
        const auto blow = std::find_if(me.def.moves.begin(), me.def.moves.end(), reaches);
        if (blow == me.def.moves.end()) return nullptr;
        with = &*blow;
        return bait;
    }
    return nullptr;
}

// Steps up to the pole and strikes at it whenever he has a turn. The turn is a real one: whoever stands beside the pole is in the way of the blade,
// and those who are at it leave no place for others to come after the man.
Command StrikeBait(Mind& m, const Prop& bait, const MoveDef& blow) {
    const Vec2 offset = bait.position - m.me->position, toward = UnitOr(offset, m.me->facing);
    m.memory.step = 0;
    m.memory.mechanicState.clear();
    if (m.moment == Moment::Swinging) return StillTracking(*m.me) ? Face(toward) : Command{};
    if (m.moment != Moment::Free) return {};
    if (LengthOf(offset) <= std::max(blow.range + bait.def.radius - kReachMargin, m.me->def.radius + bait.def.radius)) return TakeTurn(m, blow) ? Command{CommandKind::Attack, toward, blow.id} : Face(toward);
    if (m.me->phase == Phase::Guard || m.me->phase == Phase::Brace) return Stand(*m.me);
    return Walk(toward + Separation(m.world, *m.me) * 0.5f);
}

}  // namespace

Command ThinkEnemy(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    const Fighter* me = world.Find(self);
    const MoveDef* blow = nullptr;
    if (const Prop* bait = me ? BaitFor(world, *me, blow) : nullptr) {
        Mind mind = Attend(def, memory, world, self, target, tokens, rng);
        return AnnounceCounter(def.counterState, me, StrikeBait(mind, *bait, *blow), memory);
    }
    const Fighter* foe = world.Find(target);
    if (me && (me->team == Team::Player || (foe && foe->holding == self))) {
        tokens.Release(self);                                                           // he may have had one a moment ago
        AttackTokens own(AttackTokens::kMostAttackers);
        const bool enemy = me->team == Team::Enemy;
        if (enemy) own.Overhear(tokens);
        const Command command = ThinkOwn(def, memory, world, self, target, own, rng);
        if (enemy) tokens.Overhear(own);                                                // a drummer whom somebody keeps busy is still heard by the others
        return AnnounceCounter(def.counterState, me, command, memory);
    }
    const Command command = ThinkOwn(def, memory, world, self, target, tokens, rng);
    return AnnounceCounter(def.counterState, me, command, memory);
}

}  // namespace hata
