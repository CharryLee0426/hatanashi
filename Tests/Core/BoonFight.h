#pragma once
// A small fight in which every number is exact: a hero with two blows, and enemies with one of each kind. For the tests of the boons.
#include "Shipped.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace boon_fight {
using namespace shipped;

inline constexpr Vec2 kRight{1, 0}, kLeft{-1, 0}, kUp{0, 1};
inline bool Near(float a, float b, float slack = 1e-3f) { return std::fabs(a - b) <= slack; }
inline Vec2 Polar(float degrees, float length = 1.0f) { return {std::cos(degrees * 0.01745329f) * length, std::sin(degrees * 0.01745329f) * length}; }

inline MoveDef Swing(const char* id, Telegraph telegraph, float damage, float posture) {
    MoveDef m; m.id = id; m.telegraph = telegraph; m.startup = 5; m.active = 1; m.recovery = 1; m.hitstop = 0; m.damage = damage; m.postureDamage = posture;
    return m;
}
inline FighterDef Body(const char* id) {              // nothing recovers and nobody slides about, so every number below is exact
    FighterDef d; d.id = id; d.postureRegenPerSecond = 0; d.staminaRegenPerSecond = 0; d.dodgeDistance = 0; d.staggerImmunity = 0; d.canBrace = true;
    return d;
}
inline FighterDef Hero() {
    FighterDef d = Body("player");
    d.moves = {Swing("move_cut", Telegraph::None, 10, 5), Swing("move_counter", Telegraph::None, 20, 40)};
    d.moves[0].startup = 1; d.moves[0].staminaCost = 10; d.moves[1].startup = 3; d.braceMove = d.parryMove = "move_counter";
    return d;
}
inline FighterDef Enemy(const char* id = "enemy_x") {
    FighterDef d = Body(id);
    d.moves = {Swing("normal", Telegraph::Normal, 10, 30), Swing("heavy", Telegraph::Heavy, 10, 30), Swing("undodgeable", Telegraph::Undodgeable, 10, 30), Swing("charge", Telegraph::Charge, 10, 30), Swing("shot", Telegraph::Projectile, 10, 30), Swing("unparryable", Telegraph::Unparryable, 10, 30)};
    d.moves[4].projectileSpeed = 60; d.moves[4].range = 20;                              // 1 m a tick
    return d;
}

struct Fight {
    RunState run; BoonEffects boons; CombatWorld w;
    explicit Fight(std::vector<std::string> owned, const FighterDef& hero = Hero(), const RunContent& content = Content()) : boons(content, run) { run.boons = std::move(owned); w.Add(hero, Team::Player, {0, 0}, kRight); }
    Fight(const Fight&) = delete;
    FighterId Add(Vec2 at, const FighterDef& def = Enemy(), Vec2 facing = kLeft) { return w.Add(def, Team::Enemy, at, facing); }
    void Open() { boons.EnterRoom(w, 0); }
    Fighter& Me() { return *w.FindMutable(0); }
    Fighter& F(FighterId id) { return *w.FindMutable(id); }
    void To(Tick tick) { CHECK(w.Now() <= tick); while (w.Now() < tick) w.Step(true); }
    void At(Tick tick, FighterId id, const Command& c) { To(tick - 1); w.Submit(id, c); w.Step(true); }     // takes effect on this tick
    // One of the enemy's attacks reaches the hero on exactly this tick.
    void Struck(Tick tick, FighterId id, const char* move = "normal") { To(tick - 6); w.Submit(id, {CommandKind::Attack, Me().position - F(id).position, move}); To(tick); }
    // The hero's cut lands on this tick. Returns the damage and posture damage the enemy took.
    Vec2 Cut(Tick tick, FighterId id) {
        const float health = F(id).health, posture = F(id).posture;
        At(tick - 1, 0, {CommandKind::Attack, F(id).position - Me().position, "move_cut"}); To(tick);
        return {health - F(id).health, F(id).posture - posture};
    }
    void Kill(Tick tick, FighterId id) { F(id).health = 1; Cut(tick, id); CHECK(F(id).phase == Phase::Dead); }
    int Count(const char* cause) const { int n = 0; for (const CombatEvent& e : w.Events()) n += e.moveId == cause; return n; }
    HitOutcome First() const { return w.Events().empty() ? HitOutcome::Miss : w.Events()[0].outcome; }
};
// Whether the numbers on a card, from left to right, are these: the ones that a test has just measured, so that neither can change without the other.
inline bool Tells(const std::string& text, const std::vector<float>& numbers) {
    std::vector<float> told;
    for (std::size_t i = 0; i < text.size();) {
        if (text[i] < '0' || text[i] > '9') { ++i; continue; }
        std::size_t end = i;
        while (end < text.size() && ((text[end] >= '0' && text[end] <= '9') || text[end] == '.')) ++end;
        told.push_back(std::strtof(text.substr(i, end - i).c_str(), nullptr));
        i = end;
    }
    bool same = told.size() == numbers.size();
    for (std::size_t i = 0; same && i < told.size(); ++i) same = std::fabs(told[i] - numbers[i]) < 0.005f;      // a hundredth more is another number; 8 ticks are 0.13 seconds
    if (!same) { std::printf("  \"%s\" should say", text.c_str()); for (const float n : numbers) std::printf(" %g", static_cast<double>(n)); std::printf("\n"); }
    return same;
}
inline float Seconds(Tick ticks) { return static_cast<float>(ticks) / kTicksPerSecond; }
inline const Command kDodge{CommandKind::Dodge, kUp, {}}, kGuard{CommandKind::Guard, kRight, {}}, kBrace{CommandKind::Brace, kRight, {}};
inline Command Walk(Vec2 direction) { return {CommandKind::Move, direction, {}}; }
inline Command Attack(const char* id, Vec2 direction = kRight) { return {CommandKind::Attack, direction, id}; }

}  // namespace boon_fight
