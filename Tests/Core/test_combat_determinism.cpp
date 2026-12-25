// Long random fights: the same seed must give bit-identical results, on this run and on every other compiler.
#include "Precise.h"
#include "Check.h"
#include "Hash.h"
using namespace hata;

namespace {

// The test keeps its own fighters so that tuning the shipped data does not change the expected hash.
FighterDef Brawler(int kind) {
    FighterDef d; d.id = "brawler";
    d.maxHealth = 300.0f + 17.3f * static_cast<float>(kind); d.maxPosture = 60.0f + 45.0f * static_cast<float>(kind);
    d.moveSpeed = 3.1f + 0.37f * static_cast<float>(kind); d.turnDegreesPerSecond = 211.0f + 97.0f * static_cast<float>(kind);
    const Telegraph telegraphs[] = {Telegraph::Normal, Telegraph::Heavy, Telegraph::Unparryable, Telegraph::Undodgeable, Telegraph::Charge, Telegraph::Projectile};
    for (int i = 0; i < 6; ++i) {
        const float f = static_cast<float>(i);
        MoveDef m; m.id = "move_" + std::to_string(i); m.next = "move_" + std::to_string((i + 1) % 6);
        m.startup = 6 + 3 * i; m.active = 3 + i; m.recovery = 12 + i; m.cancelFrom = i % 3 == 2 ? 0 : 4 + i; m.hitstop = i; m.tracking = 2 * i;
        m.range = 1.3f + 0.31f * f; m.arcDegrees = 25.0f + 51.7f * f; m.lunge = 0.23f * f; m.damage = 3.7f + 1.9f * f; m.postureDamage = 6.1f + 3.3f * f; m.staminaCost = 1.7f * f;
        m.telegraph = telegraphs[i]; if (i == 5) { m.projectileSpeed = 23.7f; m.range = 14.3f; }
        d.moves.push_back(m);
    }
    d.moves.push_back(d.moves[4]); d.moves.back().id = "move_brawl_brace"; d.moves.back().startup = 5; d.braceMove = "move_brawl_brace"; d.canBrace = true;
    return d;
}

struct Bystander final : CombatHooks {
    long starts = 0, contacts = 0, steps = 0;
    void OnStart(CombatWorld&, const Fighter&, Action&) override { ++starts; }
    void OnContact(CombatWorld&, Contact&) override { ++contacts; }
    void AfterStep(CombatWorld&, const std::vector<Contact>&) override { ++steps; }
};

std::uint64_t Fight(std::uint64_t seed, int ticks, bool check, int outcomes[9], CombatHooks* hooks = nullptr) {
    Hash hash;
    Rng rng(seed);
    CombatWorld w;
    for (int tick = 0; tick < ticks; ++tick) {
        bool alive[2] = {false, false};
        for (const Fighter& f : w.Fighters()) if (f.phase != Phase::Dead) alive[f.team == Team::Player] = true;
        if (!alive[0] || !alive[1]) {                          // next bout
            w = CombatWorld();
            w.SetHooks(hooks);
            for (int i = 0; i < 6; ++i) {
                const Vec2 at{rng.Unit() * 6.0f, rng.Unit() * 6.0f};       // separate statements: compilers evaluate arguments in different orders
                const Vec2 facing{rng.Unit() - 0.5f, rng.Unit() - 0.5f};
                w.Add(Brawler(i), i % 2 ? Team::Enemy : Team::Player, at, facing);
            }
        }
        const int count = static_cast<int>(w.Fighters().size());
        std::vector<float> before;
        for (int i = 0; i < count; ++i) {
            before.push_back(w.Find(i)->health);
            if (rng.Below(4)) continue;
            const int foe = static_cast<int>(rng.Below(static_cast<std::uint32_t>(count)));
            Vec2 toward = w.Find(foe)->position - w.Find(i)->position;                       // mostly fight, sometimes wander
            if (rng.Below(5) == 0) toward = {rng.Unit() - 0.5f, rng.Unit() - 0.5f};
            const std::uint32_t roll = rng.Below(16);
            Command c{CommandKind::Move, toward, {}};
            if (roll >= 6) c.kind = roll < 10 ? CommandKind::Attack : roll < 12 ? CommandKind::Dodge : roll < 14 ? CommandKind::Guard : roll < 15 ? CommandKind::Brace : CommandKind::ReleaseGuard;
            if (c.kind == CommandKind::Attack) c.moveId = "move_" + std::to_string(rng.Below(6));
            w.Submit(i, c);
        }
        const std::vector<Projectile> shots = w.Projectiles();
        for (const Projectile& p : shots) if (rng.Below(12) == 0) w.RemoveProjectile(p.id, rng.Unit());        // some fly into cover
        w.Step(true);
        hash.Add(w.Now());
        for (const Projectile& p : w.Projectiles()) { hash.Add(p.id); hash.Add(p.owner); hash.Add(p.position); hash.Add(p.velocity); }
        for (const Fighter& f : w.Fighters()) {
            hash.Add(f.position); hash.Add(f.facing); hash.Add(f.desiredVelocity); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina);
            hash.Add(static_cast<std::int32_t>(f.phase)); hash.Add(f.phaseTick); hash.Add(f.hitstop); hash.Add(f.moveIndex); hash.Add(f.staggerImmune);
        }
        std::vector<float> lost(static_cast<std::size_t>(count), 0.0f);
        for (const CombatEvent& e : w.Events()) {
            hash.Add(e.tick); hash.Add(static_cast<std::int32_t>(e.outcome)); hash.Add(e.attacker); hash.Add(e.target); hash.Add(e.damage);
            ++outcomes[static_cast<int>(e.outcome)];
            lost[static_cast<std::size_t>(e.target)] += e.damage;
            if (check) CHECK(e.tick == w.Now() && e.attacker != e.target && w.Find(e.attacker)->team != w.Find(e.target)->team && !e.moveId.empty());
        }
        if (check) for (int i = 0; i < count; ++i) {
            const Fighter& f = *w.Find(i);
            CHECK(f.health >= 0 && f.health <= f.def.maxHealth && f.posture >= 0 && f.posture <= f.def.maxPosture && f.stamina >= 0 && f.stamina <= f.def.maxStamina);
            CHECK(std::fabs(Length(f.facing) - 1.0f) < 1e-5f && (f.phase == Phase::Dead) == (f.health == 0));
            CHECK(f.phase == Phase::Dead || (f.phase == Phase::Broken) == (f.posture >= f.def.maxPosture));   // a corpse keeps its last posture
            CHECK(std::fabs(before[static_cast<std::size_t>(i)] - f.health - lost[static_cast<std::size_t>(i)]) < 1e-3f && f.hitstop >= 0 && f.hitstop <= 5);
        }
    }
    return hash.value;
}

}  // namespace

int main() {
    int outcomes[9] = {}, again[9] = {};
    const std::uint64_t first = Fight(20260101, 150000, true, outcomes), second = Fight(20260101, 150000, false, again);
    std::printf("hash 0x%016llx, outcomes", static_cast<unsigned long long>(first));
    for (int i = 0; i < 9; ++i) { std::printf(" %d", outcomes[i]); CHECK(outcomes[i] == again[i] && (outcomes[i] > 20) == (i != 0)); }   // every outcome occurs; Miss is never sent
    std::printf("\n");
    CHECK(first == second);
    Bystander hook;                                            // hooks that change nothing are the same as none
    CHECK(Fight(20260104, 20000, false, again) == Fight(20260104, 20000, false, again, &hook) && hook.steps == 20000 && hook.starts > 1000 && hook.contacts > 1000);
    CHECK(Fight(20260102, 2000, false, again) != Fight(20260103, 2000, false, again));
    // A different value on another compiler means the rules are not portable. Update it only when a rule changes on purpose.
    CHECK(first == 0xbb93db11a219ddfbull);
    return Report("combat_determinism");
}
