// Those who fight for the player under a name of their own: whoever holds the ferry with him in chapter 4, and the men whom his orders call in chapter 5.
// Owner: package W0. DESIGN.md 3.7 and 2.6 have the numbers, ARCHITECTURE.md 13.3 and 14.3 say how they come and whom they go for.
//
// BrainMemory.mechanicState:
//   "ally_shield"      he walks in front of the leader with his bundle of bamboo up
//   of whoever has been called by an order, whatever his archetype is:
//   "ally_comes"       he runs in, until he has taken hold of somebody or stands in his place
//   "ally_holds"       he drags one of them away and keeps him busy
//   "ally_goes"        he is done and walks off
//
// Neither of them asks for a turn: see ThinkEnemy. `lastPosition` is where he was put down, `count` 1 once he knows it.
//   ally_hold:   keeps one man busy. While he is near enough he says so in Fighter::holding; that man then goes for him instead of the player (ChooseTarget) and
//                takes no place from the others. He does not go farther than `leash` from where he was put down.
//   ally_shield: stands `ahead` metres before the leader, on the side from which the next enemy comes. A shot ends at his bundle (FighterDef::cover).
#include "AiShared.h"

namespace hata::ai_detail {
namespace {

const MoveDef& OwnMove(const Fighter& me) { return me.def.moves.front(); }        // LoadEnemy has made sure of it
bool HasNear(const Mind& m, const MoveDef& move) { return m.distance <= ReachOf(move, m.foe->def.radius) - kReachMargin; }

// The one whom they follow: he is no man of a banner and has no name to lose.
const Fighter* LeaderOf(const CombatWorld& world, const Fighter& me) {
    for (const Fighter& f : world.Fighters()) if (f.id != me.id && f.team == me.team && Alive(f) && f.def.id.substr(0, 5) != "ally_" && f.def.id.substr(0, 6) != "enemy_") return &f;
    return nullptr;
}

Command GoTo(const Fighter& me, Vec2 place, Vec2 looks) {
    const Vec2 offset = place - me.position;
    const float away = LengthOf(offset);
    return away < 0.2f ? Face(looks) : Walk(UnitOr(offset, looks) * std::min(away * 2.0f, 1.0f));
}

// What is the same for both: his place, and what to do while there is nothing to decide. Returns true when `command` is the answer already.
bool Settles(Mind& m, Command& command) {
    if (!m.me || !Alive(*m.me)) return true;
    if (m.memory.count == 0) { m.memory.count = 1; m.memory.lastPosition = m.me->position; }
    if (m.moment == Moment::Swinging && m.foe && StillTracking(*m.me)) command = Face(m.toward);
    return m.moment == Moment::Swinging || m.moment == Moment::Struck || m.moment == Moment::Gone;
}

// What the order asks of him; the rules of it are in Orders.cpp, which says as well whom he goes for. `lastPosition` is where he came in, and there he goes back.
// He asks nobody for a turn and strikes nobody.
Command ThinkOrdered(BrainMemory& memory, CombatWorld& world, const Fighter& me) {
    constexpr float kHeldWithin = 1.5f;         // farther away than that he lowers his arms and runs after him
    if (memory.count == 0) { memory.count = 1; memory.lastPosition = me.position; }
    if (me.phase == Phase::Dead) { memory.mechanicState.clear(); return {}; }
    if (me.out) {
        memory.mechanicState = "ally_goes";
        const Vec2 offset = memory.lastPosition - me.position;
        return LengthOf(offset) < 0.3f ? Command{} : Walk(UnitOr(offset, me.facing));
    }
    const OrderMan* task = world.OrderOf(me.id);
    const Fighter* leader = task ? world.Find(world.Orders()->who) : nullptr;
    if (!leader) return {};
    if (world.Orders()->kind == OrderKind::Shield) {
        memory.mechanicState = task->busy > 0 ? "ally_shield" : "ally_comes";
        const auto& sent = world.Orders()->sent;
        const ShieldPlace his = PlaceBefore(*leader, leader->def.orders.shield, me.def.radius, static_cast<int>(task - sent.data()), static_cast<int>(sent.size()));
        const Vec2 offset = his.at - me.position;
        const float away = LengthOf(offset);
        const Vec2 step = away < 0.05f ? Vec2{} : UnitOr(offset, his.outward) * std::min(away * 4.0f, 1.0f);
        if (task->busy == 0 && away > 1.5f) return me.phase == Phase::Guard ? Stand(me) : Walk(step);
        return world.Now() % 2 == 0 ? Command{CommandKind::Guard, his.outward, {}} : Walk(step);      // both are kept: his feet and his bundle
    }
    const Fighter* whom = LivingFoe(world, me, task->whom);
    memory.mechanicState = task->busy > 0 ? "ally_holds" : "ally_comes";
    if (!whom) return Stand(me);
    const Vec2 offset = whom->position - me.position, toward = UnitOr(offset, me.facing);
    if (task->busy > 0 && LengthOf(offset) <= kHeldWithin) {
        const Vec2 close = LengthOf(offset) > me.def.radius + whom->def.radius + 0.3f ? toward : Vec2{};
        return world.Now() % 2 == 0 ? Command{CommandKind::Guard, toward, {}} : Walk(close);
    }
    return me.phase == Phase::Guard ? Stand(me) : Walk(toward + Separation(world, me) * 0.3f);
}

// Thrusts whenever he can, and has his spear up before a blow that is meant for him: with that he stands longer than whoever only strikes.
Command ThinkAllyHold(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    constexpr float kHoldsFrom = 3.6f;
    constexpr Tick kBetween = 40;
    if (const Fighter* me = world.Find(self); me && me->ordered) return ThinkOrdered(memory, world, *me);
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    Fighter* body = world.FindMutable(self);
    const float leash = Tuned(def.tuning, "leash", 6.0f);
    const bool near = m.foe && Alive(*body) && m.distance <= kHoldsFrom && LengthOf(m.foe->position - memory.lastPosition) <= leash + kHoldsFrom;
    if (body) body->holding = near ? target : kNoFighter;
    Command command;
    if (Settles(m, command)) return command;
    const MoveDef& thrust = OwnMove(*m.me);
    if (!m.foe || LengthOf(m.foe->position - memory.lastPosition) > leash + ReachOf(thrust, m.foe->def.radius)) return m.me->phase == Phase::Guard ? Stand(*m.me) : GoTo(*m.me, memory.lastPosition, m.toward);
    const bool danger = (m.foe->phase == Phase::Startup || m.foe->phase == Phase::Active) && m.distance <= kHoldsFrom + 1.0f;
    if (danger) return {CommandKind::Guard, m.toward, {}};
    if (HasNear(m, thrust) && WantsTurn(m) && TakeTurn(m, thrust)) {
        memory.timer = m.now + Total(thrust) + kBetween;
        return {CommandKind::Attack, m.toward, thrust.id};
    }
    if (m.me->phase == Phase::Guard) return Stand(*m.me);
    const float off = m.distance - def.preferredRange;
    const Vec2 step = off > 0.2f ? m.toward : off < -0.6f ? m.toward * -1.0f : Vec2{};
    return LengthOf(step) < 0.05f ? Face(m.toward) : Walk(step + Separation(world, *m.me));
}

Command ThinkAllyShield(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    constexpr float kMostAside = 50.0f;
    constexpr Tick kBetween = 60;
    if (const Fighter* me = world.Find(self); me && me->ordered) return ThinkOrdered(memory, world, *me);
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    Command command;
    if (Settles(m, command)) return command;
    const Fighter* leader = LeaderOf(world, *m.me);
    if (!leader) return GoTo(*m.me, memory.lastPosition, m.toward);
    memory.mechanicState = m.me->coverHits > 0 ? "ally_shield" : "";
    const MoveDef& shove = OwnMove(*m.me);
    if (m.foe && HasNear(m, shove) && WantsTurn(m) && TakeTurn(m, shove)) {
        memory.timer = m.now + Total(shove) + kBetween;
        return {CommandKind::Attack, m.toward, shove.id};
    }
    const Vec2 threat = m.foe ? UnitOr(m.foe->position - leader->position, leader->facing) : leader->facing;
    const Vec2 ahead = TurnTowards(leader->facing, threat, kMostAside);
    return GoTo(*m.me, leader->position + ahead * Tuned(def.tuning, "ahead", 1.3f), m.foe ? m.toward : leader->facing);
}

}  // namespace

std::vector<EnemyBrainDef> BrainsOfAllies() {
    return {{Archetype::AllyHold, ThinkAllyHold, {}, {"leash"}}, {Archetype::AllyShield, ThinkAllyShield, {}, {"ahead"}}};
}

}  // namespace hata::ai_detail
