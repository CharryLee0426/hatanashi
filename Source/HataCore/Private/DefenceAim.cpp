// Where to turn a raised guard or a braced spear. Owner: package W1.
// It foresees with the same shapes that Step judges by, for a fighter who stays where he is.
#include "CombatShared.h"

namespace hata {
namespace {

using namespace combat_detail;

constexpr Tick kForeseen = 45;

struct Threat { Tick in = kForeseen + 1; Vec2 from; };
void Consider(Threat& first, Tick in, Vec2 from) { if (in < first.in) first = {in, from}; }     // on the same tick the one that was found first

// Whether the line of a shot touches him, and after how many metres; below 0 when it starts inside him.
bool LineTouches(const Fighter& f, Vec2 muzzle, Vec2 direction, float& after) {
    const Vec2 offset = f.position - muzzle;
    const float along = DotOf(offset, direction), aside = CrossOf(offset, direction), radius = f.def.radius + kProjectileRadius, inside = radius * radius - aside * aside;
    if (inside < 0.0f || along + std::sqrt(inside) < 0.0f) return false;
    after = along - std::sqrt(inside);
    return true;
}
// Metres until a shot that starts at `muzzle` touches him; below 0 = never, also because a Cover takes it, or somebody who stands nearer.
// Whoever is in a dodge may let it through. `passed`: whom it has met already.
float ShotMeets(const CombatWorld& world, const Fighter& self, Vec2 muzzle, Vec2 direction, const Fighter& shooter, bool harmsAll, const std::vector<FighterId>& passed) {
    float after = 0.0f, nearer = 0.0f;
    const float level = DotOf(self.position - muzzle, direction);
    if (!LineTouches(self, muzzle, direction, after) || Sheltered(world.Props(), muzzle + direction * level, direction * -1.0f, level, shooter.id)) return -1.0f;       // the line of the shot counts, not that to his middle
    for (const Fighter& f : world.Fighters()) {
        if (f.id == self.id || !CanMeet(shooter, harmsAll, f) || f.phase == Phase::Dodge || std::find(passed.begin(), passed.end(), f.id) != passed.end()) continue;
        if (LineTouches(f, muzzle, direction, nearer) && (nearer < after || (nearer == after && f.id < self.id))) return -1.0f;
    }
    return std::max(after, 0.0f);
}
Tick StepsFor(float metres, float speed) { return 1 + static_cast<Tick>(std::min(metres / std::max(speed * kFixedDt, 1.0e-4f), 1.0e6f)); }

void ForeseeSwing(Threat& first, const CombatWorld& world, const Fighter& self, const Fighter& f, const MoveDef& move) {
    const bool begun = f.phase == Phase::Active;
    Tick in = f.hitstop + (begun ? 1 : f.action.startup - f.phaseTick), tick = begun ? f.phaseTick + 1 : 0;
    Vec2 at = f.position, facing = f.facing;
    if (!begun) facing = TurnToward(facing, UnitOr(self.position - at, facing), TurnStep(f) * static_cast<float>(std::max(f.action.tracking - f.phaseTick - 1, 0)));
    if (move.projectileSpeed > 0.0f) {
        const float metres = begun ? -1.0f : ShotMeets(world, self, at + facing * f.def.radius, facing, f, move.harmsAll, {});
        if (metres >= 0.0f && metres <= move.range) Consider(first, in + StepsFor(metres, move.projectileSpeed), facing * -1.0f);
        return;
    }
    if (move.lane || (world.HasMet(f.id, self.id) && begun)) return;
    const Vec2 stride = facing * (move.lunge / static_cast<float>(std::max(move.active, 1)));
    for (; in <= kForeseen && tick < move.active; ++in, ++tick, at = at + stride) {
        if (!SectorTouches(at, facing, move, self.position, self.def.radius)) continue;
        const Vec2 toward = at - self.position;
        if (move.breaks > 0 && Sheltered(world.Props(), self.position, UnitOr(toward, facing), LengthOf(toward), f.id, begun ? 0 : move.breaks)) continue;      // once begun it has taken from the Cover what it takes
        Consider(first, in, UnitOr(toward, facing * -1.0f));
        return;
    }
}

}  // namespace

Vec2 DefenceAim(const CombatWorld& world, FighterId id, Vec2 fallback, bool charges) {
    const Fighter* self = world.Find(id);
    if (!self || !InFight(*self)) return fallback;
    const auto answered = [&](Telegraph telegraph) { return charges ? telegraph == Telegraph::Charge : telegraph != Telegraph::Unparryable; };
    Threat first;
    for (const Fighter& f : world.Fighters()) {
        const MoveDef* move = MoveAt(f.def, f.moveIndex);
        if (f.id == id || !InFight(f) || !move || (f.phase != Phase::Startup && f.phase != Phase::Active)) continue;
        if (!Hurts(*move) || move->blast.radius > 0.0f || !answered(move->telegraph) || (f.team == self->team && !move->harmsAll)) continue;
        ForeseeSwing(first, world, *self, f, *move);
    }
    for (const Projectile& p : world.Projectiles()) {
        const Fighter& owner = *world.Find(p.owner);
        const MoveDef* move = MoveAt(owner.def, p.moveIndex);
        if (!move || p.owner == id || !Hurts(*move) || !answered(move->telegraph) || (owner.team == self->team && !move->harmsAll)) continue;
        if (std::find(p.hit.begin(), p.hit.end(), id) != p.hit.end()) continue;
        const Vec2 direction = UnitOr(p.velocity, {1.0f, 0.0f});
        const float metres = ShotMeets(world, *self, p.position, direction, owner, move->harmsAll, p.hit);
        if (metres < 0.0f || (p.stopAfter >= 0.0f && metres > p.stopAfter)) continue;
        const Tick in = StepsFor(metres, LengthOf(p.velocity));
        if (in <= p.ttl) Consider(first, in, direction * -1.0f);
    }
    for (const Hazard& hazard : world.Hazards()) {
        const HazardDef& def = hazard.def;
        if ((def.damage <= 0.0f && def.postureDamage <= 0.0f) || !answered(def.telegraph) || (def.harms != Harms::All && (def.harms == Harms::Player) != (self->team == Team::Player))) continue;
        const auto before = std::find_if(hazard.hurt.begin(), hazard.hurt.end(), [&](const Hazard::Touched& touched) { return touched.id == id; });
        Tick in = std::max(def.warn - hazard.age, 0) + 1;
        if (before != hazard.hurt.end()) { if (def.every <= 0) continue; in = std::max(before->again - world.Now(), 1); }
        if (hazard.age + in > def.warn + def.active || !Endangers(world, def, self->position, self->def.radius)) continue;
        Consider(first, in, def.lane ? UnitOr(def.from - def.to, {-1.0f, 0.0f}) : UnitOr(def.from - self->position, self->facing));
    }
    return first.in <= kForeseen ? first.from : fallback;
}

}  // namespace hata
