// 近习, the two who stand by 严景. Owner: W0. DESIGN.md 3.7 and 4.4, ARCHITECTURE.md 14.1 and 14.2. No room draws them: they come with him, lie there when they fall, and stand up when he
// calls them (GenkeiGround.h). By themselves they cut; the run and the bundle they do when they are told, and never otherwise. Sent round a pillar (SendRound), they fetch the player out from
// behind it, with the same cut.
//
// BrainMemory.mechanicState:
//   "attendant_rush"     he has been told to run, from the first tick until he stands again
//   "attendant_guard"    he has been told to stand behind his bundle, for as long as it is up
//   "attendant_listens"  he has heard the name of one of his own, and does nothing
//   "attendant_goes"     he has been sent off: he walks to the nearest door and stands there
// `thing`: the bundle in his hands, 0 = none.
#include "AiShared.h"

namespace hata::ai_detail {
namespace {

constexpr Tick kCutsAgain = 70;                 // from the end of one cut to the next, and up to as many more
constexpr float kBundle = 0.7f;                 // metres, as that of the shield bearer ...
constexpr int kBundleHits = 6;                  // ... and it stops as many balls
constexpr float kPastTheCorner = 0.6f;          // metres between him and the thing round which he goes
constexpr float kIsOut = 2.5f;                  // so far from it nobody stands behind it any more

// The way to the player's flank, on his own side of the thing. The two sides are those which somebody has who looks over it at the player.
Vec2 RoundIt(const Mind& m, const Prop& thing, float reach) {
    const Vec2 over = UnitOr(m.foe->position - thing.position, m.toward), left{-over.y, over.x}, side = m.me->roundLeft ? left : left * -1.0f, mine = m.me->position - thing.position;
    const Vec2 corner = side * (thing.def.radius + m.me->def.radius + kPastTheCorner), flank = m.foe->position - thing.position + side * reach;
    return (DotOf(mine, over) < 0.0f && DotOf(mine, side) < LengthOf(corner) - 0.2f ? corner : flank) - mine;
}

Command ThinkAttendant(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    const auto told = [&](std::string_view id) { return MoveAt(def.fighter, FindMove(def.fighter, id)); };
    const MoveDef *cut = told("move_attendant_cut"), *rush = told("move_attendant_rush"), *guard = told("move_attendant_guard");
    const MoveDef* now = m.me ? CurrentMove(*m.me) : nullptr;
    const auto isAt = [&](const MoveDef* move) { return now && move && now->id == move->id; };

    // The bundle is there while he stands behind it, and it goes with whatever ends that.
    const bool stands = isAt(guard) && m.moment != Moment::Gone && (m.me->phase == Phase::Startup || m.me->phase == Phase::Active);
    if (!stands && memory.thing != 0) { world.RemoveProp(memory.thing); memory.thing = 0; }
    if (m.moment == Moment::Gone) {
        if (!m.me || !m.me->out || m.me->phase == Phase::Dead) return {};
        memory.mechanicState = "attendant_goes";
        const PointDef* door = nullptr;
        for (const PointDef& p : world.Points()) if (p.id == "attendant" && (!door || LengthOf(p.at - m.me->position) < LengthOf(door->at - m.me->position))) door = &p;
        return door && LengthOf(door->at - m.me->position) > 0.3f ? Walk(UnitOr(door->at - m.me->position, m.me->facing)) : Stand(*m.me);
    }
    Fighter& me = *world.FindMutable(self);
    if (stands) {
        // Whoever is held by one of the player's men has let go of it: that is what a charge is for.
        if (std::any_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) { return f.holding == self && InFight(f); })) {
            if (memory.thing != 0) world.RemoveProp(memory.thing);
            memory.thing = 0;
            memory.mechanicState.clear();
            EndSwing(world, self);
            return {};
        }
        if (me.phase == Phase::Active && me.phaseTick == 0 && memory.thing == 0) {
            PropDef bundle;
            bundle.radius = kBundle;
            bundle.hits = kBundleHits;
            bundle.side = me.team;
            bundle.carrier = self;
            bundle.at = me.position;
            bundle.tag = "shield";
            memory.thing = world.AddProp(bundle);
        } else if (me.phase == Phase::Active && !world.FindProp(memory.thing)) {
            me.action.open = true;                                                      // it is broken: his hands are empty
        }
    }
    if (me.halts > m.now) {                                                              // never while he runs or stands behind his bundle: see HearNames
        memory.mechanicState = "attendant_listens";
        me.told = OrderKind::None;
        tokens.Release(self);
        return Stand(me);
    }
    if (memory.mechanicState == "attendant_listens") memory.mechanicState.clear();
    if (m.moment == Moment::Swinging) return m.foe && StillTracking(me) ? Face(isAt(rush) ? Lead(me, *m.foe, me.action.startup - me.phaseTick + RunTicks(*rush, m.distance)) : m.toward) : Command{};
    if (m.moment == Moment::Struck) return {};
    memory.mechanicState.clear();
    if (m.moment == Moment::Alone || !cut) return Stand(me);

    if (const OrderKind order = me.told; order != OrderKind::None) {
        const MoveDef* const move = order == OrderKind::Charge ? rush : order == OrderKind::Shield ? guard : nullptr;
        me.told = OrderKind::None;
        if (move) {
            memory.mechanicState = order == OrderKind::Charge ? "attendant_rush" : "attendant_guard";
            memory.timer = m.now + Total(*move) + kCutsAgain;
            return {CommandKind::Attack, m.toward, move->id};
        }
    }
    if (m.distance <= ReachOf(*cut, m.foe->def.radius) - kReachMargin && WantsTurn(m) && TakeTurn(m, *cut)) {
        memory.timer = m.now + Total(*cut) + kCutsAgain + static_cast<Tick>(rng.Below(static_cast<std::uint32_t>(kCutsAgain) + 1));
        return {CommandKind::Attack, m.toward, cut->id};
    }
    if (me.round != 0) {
        const Prop* thing = m.now < me.roundUntil ? world.FindProp(me.round) : nullptr;
        if (!thing || LengthOf(m.foe->position - thing->position) > thing->def.radius + kIsOut) {
            me.round = 0;
        } else {
            const Vec2 way = RoundIt(m, *thing, ReachOf(*cut, m.foe->def.radius) - 2.0f * kReachMargin);
            return LengthOf(way) < 0.2f ? Face(m.toward) : Walk(UnitOr(way, m.toward) + Separation(world, me) * 0.3f);
        }
    }
    // He keeps his ring until it is his turn, and then he steps in.
    if (m.now + 30 >= memory.timer && m.distance > ReachOf(*cut, m.foe->def.radius) - kReachMargin) return Walk(m.toward + Separation(world, me) * 0.5f);
    return Prowl(m, 0.4f, 0.4f);
}

}  // namespace

std::vector<EnemyBrainDef> EnemyBrainsOfChapter5() {
    return {{Archetype::Attendant, ThinkAttendant, {"move_attendant_cut", "move_attendant_rush", "move_attendant_guard"}, {}}};
}

}  // namespace hata::ai_detail
