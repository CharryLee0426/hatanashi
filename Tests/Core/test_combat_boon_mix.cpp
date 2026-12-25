// Boons together: whatever one sets off in another has to end, and a fight with all of them has to replay exactly.
#include "Precise.h"
#include "Hash.h"
#include "Shipped.h"
#include <algorithm>
#include <map>
using namespace shipped;

namespace {

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0};

std::vector<std::string> AllBoons() { std::vector<std::string> ids; for (const BoonDef& b : Content().boons) ids.push_back(b.id); CHECK(ids.size() == 26); return ids; }

MoveDef Swing(std::string id, Telegraph telegraph, Tick startup, float damage, float posture) {
    MoveDef m; m.id = std::move(id); m.telegraph = telegraph; m.startup = startup; m.damage = damage; m.postureDamage = posture; m.hitstop = 2; m.recovery = 14; m.cancelFrom = 6;
    return m;
}
FighterDef Hero() {
    FighterDef d; d.id = "player"; d.canBrace = true; d.braceMove = d.parryMove = "move_counter"; d.moveSpeed = 4.8f; d.guardStaminaPerPosture = 0.7f;
    d.moves = {Swing("move_cut", Telegraph::None, 7, 9.3f, 11.1f), Swing("move_thrust", Telegraph::None, 11, 14.7f, 14.3f), Swing("move_heavy", Telegraph::Heavy, 20, 27.9f, 36.7f), Swing("move_counter", Telegraph::None, 6, 33.3f, 45.1f)};
    d.moves[0].staminaCost = 5; d.moves[0].range = 1.7f; d.moves[1].staminaCost = 10; d.moves[1].range = 3; d.moves[1].arcDegrees = 24; d.moves[1].lunge = 0.6f; d.moves[2].staminaCost = 20; d.moves[2].arcDegrees = 150;
    return d;
}
FighterDef Foe(int kind) {
    FighterDef d; d.id = kind == 5 ? "boss_mix" : "enemy_" + std::to_string(kind); d.maxHealth = kind == 5 ? 260.0f : 31.7f + 9.1f * static_cast<float>(kind); d.maxPosture = 70.0f + 17.3f * static_cast<float>(kind); d.moveSpeed = 3.7f;
    const Telegraph telegraphs[] = {Telegraph::Normal, Telegraph::Heavy, Telegraph::Unparryable, Telegraph::Undodgeable, Telegraph::Charge, Telegraph::Projectile};
    for (int i = 0; i < 6; ++i) d.moves.push_back(Swing("move_" + std::to_string(i), telegraphs[i], 14 + 2 * i, 4.1f + 0.7f * static_cast<float>(i), 9.3f + 3.1f * static_cast<float>(i)));
    d.moves[0].tracking = 8; d.moves[4].lunge = 4.3f; d.moves[4].active = 15; d.moves[5].projectileSpeed = 21.7f; d.moves[5].range = 14;
    return d;
}

struct Arena {
    std::vector<std::string> owned = AllBoons(); RunState run; BoonEffects boons{Content(), run}; CombatWorld w;
    Arena() { run.boons = owned; run.health = 100; w.Add(Hero(), Team::Player, {0, 0}, kRight); }
    Arena(const Arena&) = delete;
    void Own(std::vector<std::string> ids) { run.boons = std::move(ids); }
};
struct Tally { long events = 0; std::map<std::string, int> by; std::map<FighterId, int> deaths; Tick last = 0; };
Tally Watch(CombatWorld& w, int ticks) {
    Tally t;
    for (int i = 0; i < ticks; ++i) { w.Step(true); for (const CombatEvent& e : w.Events()) { ++t.events; ++t.by[e.moveId]; t.deaths[e.target] += e.outcome == HitOutcome::Killed; t.last = w.Now(); } }
    return t;
}

// ---- Chains that must end -----------------------------------------------------------------------------------------------

void CorpseFireChains() {
    for (const bool grid : {false, true}) {
        Arena a; a.Own({"boon_corpse_fire", "boon_skewer", "boon_harvest_step", "boon_jizo_names"});
        const int n = 120; FighterDef weak = Foe(0); weak.maxHealth = 15; weak.moves.clear();
        for (int i = 0; i < n; ++i) a.w.Add(weak, Team::Enemy, grid ? Vec2{1.5f + static_cast<float>(i % 12), static_cast<float>(i / 12)} : Vec2{1.5f + 2.4f * static_cast<float>(i), 0}, kLeft);
        a.boons.EnterRoom(a.w, 0); a.w.FindMutable(1)->health = 1; a.w.Submit(0, {CommandKind::Attack, kRight, "move_cut"});
        const Tally t = Watch(a.w, n * 30 + 200);
        long dead = 0; for (const auto& [id, deaths] : t.deaths) { CHECK(deaths <= 1); dead += deaths; }
        std::printf("  corpse fire, %s of %d: %ld dead, %ld events, last on tick %d\n", grid ? "a crowd" : "a line", n, dead, t.events, t.last);
        CHECK(dead == n && t.events <= static_cast<long>(n) * 21 + 10 && t.last <= n * 30 + 60 && a.w.Find(0)->health == 100.0f);     // at most 21 neighbours are within 2.5 m
        CHECK(Watch(a.w, 600).events == 0);
    }
}

void PierceInACrowd() {
    Arena a; a.Own({"boon_skewer"});
    FighterDef hero = Hero(); hero.moves[0].range = 6; hero.moves[0].arcDegrees = 360; a.w = CombatWorld(); a.w.Add(hero, Team::Player, {0, 0}, kRight);
    FighterDef tough = Foe(0); tough.maxHealth = 1.0e5f; tough.moves.clear();
    const int n = 40; for (int i = 0; i < n; ++i) a.w.Add(tough, Team::Enemy, {1.0f + 0.1f * static_cast<float>(i), 0.01f * static_cast<float>(i % 3)}, kLeft);
    a.boons.EnterRoom(a.w, 0); a.w.Submit(0, {CommandKind::Attack, kRight, "move_cut"});
    const Tally t = Watch(a.w, 300);
    std::printf("  one swing through %d enemies: %d hits, %d pierced\n", n, t.by.at("move_cut"), t.by.at("line_pierce"));
    CHECK(t.by.at("move_cut") == n && t.by.at("line_pierce") > n && t.by.at("line_pierce") <= n * (n - 1) / 2 && t.last < 30);     // nobody is behind somebody who is behind him
}

void SharedWoundUnderFire() {
    Arena a; a.Own({"boon_grudge_mark", "boon_shared_wound", "boon_corpse_fire"});
    a.w.FindMutable(0)->def.maxHealth = 1.0e4f; a.run.health = 1.0e4f;
    const int n = 30; for (int i = 0; i < n; ++i) a.w.Add(Foe(0), Team::Enemy, {1.0f + 0.01f * static_cast<float>(i), 0}, kLeft);
    a.boons.EnterRoom(a.w, 0); for (int i = 1; i <= n; ++i) a.w.Submit(i, {CommandKind::Attack, kLeft, "move_0"});
    a.w.Step(true); while (a.w.Events().empty()) a.w.Step(true);
    int shared = 0; for (const CombatEvent& e : a.w.Events()) { shared += e.moveId == "mark_shares_damage"; CHECK(e.moveId != "mark_shares_damage" || std::fabs(e.damage - 6.15f) < 1e-3f); }
    CHECK(shared == n - 1 && static_cast<int>(a.w.Events().size()) == 2 * n - 1);                   // each blow hands on one wound, to whoever struck before it
}

// ---- All of them at once ------------------------------------------------------------------------------------------------

std::uint64_t Rooms(std::uint64_t seed, int ticks, std::map<std::string, int>* seen, bool hooks = true, bool boons = true) {
    Arena a; Hash hash; Rng rng(seed);
    if (!boons) a.Own({});
    const auto note = [&](const char* what, bool yes) { if (seen && yes) ++(*seen)[what]; };
    std::vector<bool> dead; int left = 0;
    for (int tick = 0; tick < ticks; ++tick) {
        const Fighter* hero = a.w.Find(0);
        bool enemies = false; for (const Fighter& f : a.w.Fighters()) enemies = enemies || (f.team == Team::Enemy && f.phase != Phase::Dead);
        if (hero->phase == Phase::Dead || !enemies || --left <= 0) {                               // the next room
            if (hero->phase == Phase::Dead || !boons) a.run.health = 100;
            a.run.coins += 45; a.w = CombatWorld(); a.w.Add(Hero(), Team::Player, {0, 0}, kRight);
            const int count = 3 + static_cast<int>(rng.Below(4));
            for (int i = 0; i < count; ++i) { const float x = rng.Unit() * 8 - 4, y = rng.Unit() * 8 - 4; a.w.Add(Foe(static_cast<int>(rng.Below(6))), Team::Enemy, {x, y}, kLeft); }
            const float before = a.run.health;
            if (hooks) a.boons.EnterRoom(a.w, 0);
            if (boons) CHECK(a.boons.Warded() && a.run.health == (before > 1 ? std::max(1.0f, before * 0.95f) : before));
            dead.assign(a.w.Fighters().size(), false); left = 60 * 40; hero = a.w.Find(0);
        }
        const Fighter* near = nullptr;
        for (const Fighter& f : a.w.Fighters()) if (f.team == Team::Enemy && f.phase != Phase::Dead && (!near || Length(f.position - hero->position) < Length(near->position - hero->position))) near = &f;
        for (const Fighter& f : a.w.Fighters()) {
            if (rng.Below(f.id == 0 ? 7 : 10)) continue;
            Command c; const std::uint32_t roll = rng.Below(20);
            c.direction = f.id == 0 ? near->position - hero->position : hero->position - f.position;
            if (f.id == 0) {
                // Sometimes he stands his ground for a while, long enough to take root.
                const bool still = a.w.Now() % 400 < 110;
                c.kind = roll < 5 && !still ? CommandKind::Move : roll < 12 ? CommandKind::Attack : roll < 15 && !still ? CommandKind::Dodge : roll < 17 ? CommandKind::Guard : CommandKind::Brace;
                c.moveId = roll < 8 ? "move_cut" : roll < 11 ? "move_thrust" : "move_heavy";
                if (hero->phase == Phase::Brace && roll < 6 && !still) c.kind = CommandKind::Move;
            } else {
                c.kind = roll < 7 ? CommandKind::Move : roll < 17 ? CommandKind::Attack : roll < 18 ? CommandKind::Dodge : roll < 19 ? CommandKind::Guard : CommandKind::ReleaseGuard;
                c.moveId = "move_" + std::to_string(rng.Below(6));
            }
            a.w.Submit(f.id, c);
        }
        const std::vector<Fighter> was = a.w.Fighters();
        const int coins = a.run.coins; const bool ward = a.boons.Warded(), image = a.boons.Afterimage() != nullptr;
        a.w.Step(true);

        const Fighter& me = *a.w.Find(0);
        if (boons) { hash.Add(a.run.coins); hash.Add(a.run.health); }
        for (const Fighter& f : a.w.Fighters()) {
            hash.Add(f.position); hash.Add(f.facing); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina); hash.Add(static_cast<std::int32_t>(f.phase)); hash.Add(f.phaseTick); hash.Add(f.action.startup); hash.Add(f.moveScale);
            if (!seen) continue;
            CHECK(f.health >= 0 && f.health <= f.def.maxHealth && f.posture >= 0 && f.posture <= f.def.maxPosture && f.stamina >= 0 && f.stamina <= f.def.maxStamina && (f.phase == Phase::Dead) == (f.health == 0));
            CHECK(f.phase == Phase::Dead || (f.phase == Phase::Broken) == (f.posture >= f.def.maxPosture));
        }
        std::map<std::string, int> causes;
        for (const CombatEvent& e : a.w.Events()) {
            hash.Add(static_cast<std::int32_t>(e.outcome)); hash.Add(e.attacker); hash.Add(e.target); hash.Add(e.damage); for (const char ch : e.moveId) hash.Add(static_cast<std::int32_t>(ch));
            if (!seen) continue;
            ++causes[e.moveId];
            CHECK(!dead[static_cast<std::size_t>(e.target)] || e.outcome != HitOutcome::Killed);
            if (e.outcome == HitOutcome::Killed) dead[static_cast<std::size_t>(e.target)] = true;
        }
        if (!seen) continue;
        if (boons && hooks) CHECK(a.run.health == me.health && a.run.coins >= 0 && a.w.Events().size() <= 80);
        for (const auto& [cause, times] : causes) (*seen)[cause] += times;
        note("coins_cheat_death", a.run.coins < coins); note("room_ward", ward && !a.boons.Warded()); note("dodge_afterimage", !image && a.boons.Afterimage());
        const Fighter& old = was[0]; const bool dodged = me.phase == Phase::Dodge && me.phaseTick == 0 && me.hitstop == 0 && (old.phase != Phase::Dodge || old.phaseTick > 0);
        note("double_dodge", dodged && std::fabs(me.action.staminaCost - me.def.dodgeCost * 0.5f) < 1e-4f); note("kill_free_dodge", dodged && me.action.iFrameStart == 0);
        note("health_pays_stamina", me.health < old.health && a.w.Events().empty());
        const bool struck = me.phase == Phase::Active && me.phaseTick == 0 && old.phase == Phase::Brace;
        note("brace_riposte", struck && me.action.startup == 0); note("brace_advance", me.phase == Phase::Brace && Length(me.desiredVelocity) > 0.1f);
        note("kill_grace", me.stamina == me.def.maxStamina && old.stamina < 60 && !dodged);
        for (const Fighter& f : a.w.Fighters()) if (f.team == Team::Enemy) {
            note("dodge_through_slow", f.moveScale == 0.6f || f.moveScale == 0.6f * 0.7f); note("tip_pin", f.moveScale == 0.0f); note("tip_pin on a boss", std::fabs(f.moveScale - 0.7f) < 1e-6f);
            const MoveDef* move = f.phase == Phase::Startup ? &f.def.moves[static_cast<std::size_t>(f.moveIndex)] : nullptr; note("slow_heavy_windup", move && f.action.startup > move->startup);
        }
    }
    return hash.value;
}

void EverythingAtOnce() {
    std::map<std::string, int> seen;
    const std::uint64_t first = Rooms(20260201, 90000, &seen), second = Rooms(20260201, 90000, nullptr);
    std::printf("hash 0x%016llx\n", static_cast<unsigned long long>(first));
    for (const auto& [what, times] : seen) std::printf("  %-22s %d\n", what.c_str(), times);
    CHECK(first == second && Rooms(1, 3000, nullptr) != Rooms(2, 3000, nullptr));
    // Those with a trace of their own; the other boons only change numbers, which test_combat_boons.cpp checks one by one.
    for (const char* what : {"coins_cheat_death", "room_ward", "dodge_afterimage", "double_dodge", "kill_free_dodge", "health_pays_stamina", "brace_riposte", "brace_advance", "kill_grace", "dodge_through_slow", "tip_pin", "tip_pin on a boss", "slow_heavy_windup",
             "afterimage_trap", "line_pierce", "brace_shockwave", "low_health_bonus", "kill_explosion", "mark_shares_damage"}) { if (seen[what] < 3) std::printf("  rarely seen: %s\n", what); CHECK(seen[what] >= 3); }
    CHECK(Rooms(7, 20000, nullptr, true, false) == Rooms(7, 20000, nullptr, false, false));      // the hooks of a run without boons change nothing
    // A different value on another compiler means the rules are not portable. Update it only when a rule changes on purpose.
    CHECK(first == 0x7c84ee02265fda98ull);
}

}  // namespace

int main() {
    CorpseFireChains(); PierceInACrowd(); SharedWoundUnderFire(); EverythingAtOnce();
    return Report("combat_boon_mix");
}
