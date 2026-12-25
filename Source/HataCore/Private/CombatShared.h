#pragma once
// Shared by the Combat*.cpp files that take part in a fight. Include it first.
//
// The same inputs must give the same fight on every compiler. This header therefore turns off fast-math and fused
// multiply-add for the whole file, and its users take no trigonometry from the C library and avoid Dot, Length and
// Normalized from Types.h: those are inline, so the linker may keep a copy that another file compiled with looser rules.
#if defined(__clang__)
#if defined(__FAST_MATH__)
#error "Clang fuses multiply-add under -ffast-math whatever the pragmas say: build HataCore with FPSemantics = Precise"
#endif
#pragma float_control(precise, on)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma float_control(precise, on)
#pragma fp_contract(off)
#endif

#include "Hata/Combat.h"
#include <algorithm>
#include <string_view>

namespace hata::combat_detail {

constexpr float kProjectileRadius = 0.1f;
constexpr float kWorldLimit = 1.0e6f;
constexpr float kShieldAhead = 0.3f;            // metres between his chest and the shield that he carries
constexpr float kBodyReach = 1.0f;              // no body is wider than this from its centre

inline bool Usable(Vec2 a) { return std::fabs(a.x) <= kWorldLimit && std::fabs(a.y) <= kWorldLimit; }   // also false for NaN

inline float DotOf(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float CrossOf(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline float LengthOf(Vec2 a) { return std::sqrt(DotOf(a, a)); }
inline Vec2 UnitOr(Vec2 a, Vec2 fallback) { const float l = LengthOf(a); return l > 1e-5f ? Vec2{a.x / l, a.y / l} : fallback; }

struct Rotation { float cos, sin; };
inline Rotation RotationOf(float degrees) {            // 0..180 degrees; std::sin and std::cos differ between C libraries
    double x = static_cast<double>(degrees) * 0.017453292519943295;
    const bool obtuse = degrees > 90.0f;
    if (obtuse) x = 3.141592653589793 - x;
    const double square = x * x;
    double cosine = 1.0, sine = 1.0;
    for (int n = 16; n >= 2; n -= 2) {
        cosine = 1.0 - square / (n * (n - 1)) * cosine;
        sine = 1.0 - square / (n * (n + 1)) * sine;
    }
    return {static_cast<float>(obtuse ? -cosine : cosine), static_cast<float>(sine * x)};
}

inline Vec2 TurnToward(Vec2 facing, Vec2 goal, float degrees) {
    const Rotation step = RotationOf(std::clamp(degrees, 0.0f, 180.0f));
    if (DotOf(facing, goal) >= step.cos) return goal;
    const float s = CrossOf(facing, goal) < 0.0f ? -step.sin : step.sin;
    return UnitOr({facing.x * step.cos - facing.y * s, facing.x * s + facing.y * step.cos}, goal);
}

// Tests a swing's sector against a circle, so a narrow thrust still catches the edge of a body. `arc`: see Action::arcDegrees.
inline bool SectorTouches(Vec2 at, Vec2 facing, const MoveDef& move, Vec2 centre, float radius, float arc = 0.0f) {
    const Vec2 offset = centre - at;
    const float distance = DotOf(offset, offset), reach = move.range + radius;
    if (distance > reach * reach || distance < move.innerRadius * move.innerRadius) return false;
    if (distance <= radius * radius) return true;
    const float along = DotOf(facing, offset), aside = std::fabs(CrossOf(facing, offset));
    const Rotation edge = RotationOf(std::clamp((arc > 0.0f ? arc : move.arcDegrees) * 0.5f, 0.0f, 180.0f));
    if (aside * edge.cos - along * edge.sin <= 0.0f) return true;
    const float nearest = std::clamp(along * edge.cos + aside * edge.sin, 0.0f, move.range);
    const Vec2 gap{along - nearest * edge.cos, aside - nearest * edge.sin};
    return DotOf(gap, gap) <= radius * radius;
}

// Whether a move of `f` can meet `t` at all.
inline bool CanMeet(const Fighter& f, bool harmsAll, const Fighter& t) { return (harmsAll ? t.id != f.id : t.team != f.team) && InFight(t); }

// Whether this Cover stands between a body and whatever comes at it from the unit direction `back`, `open` metres away. A shield does not
// shelter others from the man who carries it. `breaks`: of a swing that is still to come, see MoveDef::breaks. What does not withstand it is
// no shelter; what a volley has worn through already feels nothing more and stands until that is over.
inline bool Shelters(const Prop& prop, Vec2 centre, Vec2 back, float open, FighterId from = kNoFighter, int breaks = 0) {
    if (prop.def.kind != PropKind::Cover || (from != kNoFighter && prop.def.carrier == from)) return false;
    if (breaks > 0 && prop.def.hits > 0 && prop.falls == 0 && prop.hitsLeft <= breaks) return false;
    const Vec2 offset = prop.position - centre;
    const float along = DotOf(offset, back);
    return along > 0.0f && along < open && std::fabs(CrossOf(back, offset)) <= prop.def.radius;
}
// Whether any of them does.
inline bool Sheltered(const std::vector<Prop>& props, Vec2 centre, Vec2 back, float open, FighterId from = kNoFighter, int breaks = 0) {
    for (const Prop& prop : props) if (Shelters(prop, centre, back, open, from, breaks)) return true;
    return false;
}

inline int FindMove(const FighterDef& def, std::string_view id) {
    for (std::size_t i = 0; i < def.moves.size(); ++i) if (def.moves[i].id == id) return static_cast<int>(i);
    return -1;
}
inline const MoveDef* MoveAt(const FighterDef& def, int index) {
    return index >= 0 && index < static_cast<int>(def.moves.size()) ? &def.moves[static_cast<std::size_t>(index)] : nullptr;
}
// Whether he is running, or about to: nothing but a parried spear, a post, a wall or a volley stops him.
inline bool Charging(const Fighter& f) {
    const MoveDef* move = MoveAt(f.def, f.moveIndex);
    return move && move->telegraph == Telegraph::Charge && (f.phase == Phase::Startup || f.phase == Phase::Active);
}
inline bool IsOrderMove(const OrdersDef& orders, std::string_view id) { return !id.empty() && (id == orders.volleyMove || id == orders.chargeMove || id == orders.shieldMove); }
inline bool CanBeCaught(const FighterDef& def) { return std::any_of(def.moves.begin(), def.moves.end(), [](const MoveDef& move) { return !move.caughtBy.empty(); }); }
inline bool CallsTheRoll(const FighterDef& def) { return std::any_of(def.moves.begin(), def.moves.end(), [](const MoveDef& move) { return move.muster.lies > 0; }); }
// He reads the list, and nobody has stopped him yet.
inline bool Reads(const Fighter& f) {
    const MoveDef* move = MoveAt(f.def, f.moveIndex);
    return move && move->muster.lies > 0 && f.phase == Phase::Startup;
}
// How long he lies there when he has fallen.
inline Tick LiesFor(const Fighter& f) { return f.def.downTicks > 0 ? f.def.downTicks : f.answered ? 0 : f.lies; }
inline bool Hurts(const MoveDef& move) { return move.damage > 0.0f || move.postureDamage > 0.0f; }
// Whether he may begin whatever is no Attack: to plant, to give an order. Neither ever waits for a recovery.
inline bool CanBegin(const Fighter& f) { return InFight(f) && f.hitstop == 0 && (f.phase == Phase::Idle || f.phase == Phase::Guard || f.phase == Phase::Brace); }
// Where the how manieth of so many men with bundles stands before his leader, and which way he looks. Side by side their bundles shelter him from -halfAngle to
// halfAngle, seen from him: each covers the same share of it, and a little of his neighbour's.
struct ShieldPlace { Vec2 at, outward; };
inline ShieldPlace PlaceBefore(const Fighter& leader, const OrdersDef::Shield& def, float body, int man, int of) {
    constexpr float kOverlap = 3.0f;            // degrees to either side, or a ball would find the crack between them
    const float share = 2.0f * def.halfAngle / static_cast<float>(std::max(of, 1)), angle = (static_cast<float>(man) + 0.5f) * share - def.halfAngle;
    const Rotation turn = RotationOf(std::fabs(angle)), half = RotationOf(std::min(share * 0.5f + kOverlap, 90.0f));
    const float s = angle < 0.0f ? -turn.sin : turn.sin;
    const Vec2 outward{leader.facing.x * turn.cos - leader.facing.y * s, leader.facing.x * s + leader.facing.y * turn.cos};
    return {leader.position + outward * std::max(def.radius / std::max(half.sin, 0.1f) - body - kShieldAhead, body + leader.def.radius), outward};
}
inline float TurnStep(const Fighter& f) { return f.def.turnDegreesPerSecond * kFixedDt * f.turnScale; }

}  // namespace hata::combat_detail
