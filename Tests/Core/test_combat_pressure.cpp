// Nobody may win by holding one button: guarding wears the guard down, a flurry cannot hold its victim in place, and every
// attack still has an answer at every rank.
#include "Shipped.h"
using namespace shipped;

namespace {

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0};

MoveDef Swing(const char* id, Tick startup, Tick active, Tick recovery, float posture = 10, Telegraph telegraph = Telegraph::Normal) {
    MoveDef m; m.id = id; m.startup = startup; m.active = active; m.recovery = recovery; m.postureDamage = posture; m.telegraph = telegraph; m.hitstop = 0;
    return m;
}
FighterDef Body(std::vector<MoveDef> moves = {}) { FighterDef d; d.id = "body"; d.postureRegenPerSecond = 0; d.dodgeDistance = 0; d.canBrace = true; d.moves = std::move(moves); return d; }
Command Do(CommandKind kind, Vec2 direction = {}) { return {kind, direction, {}}; }
Command Attack(const std::string& id, Vec2 direction = {}) { return {CommandKind::Attack, direction, id}; }
void Run(CombatWorld& w, int steps) { for (int i = 0; i < steps; ++i) w.Step(true); }


// ---- Guard ------------------------------------------------------------------------------------------------------------

// Fighter 0 strikes fighter 1, who has held a guard for long enough that it no longer parries.
CombatWorld Blocked(const FighterDef& defender, float stamina, float posture = 10, Telegraph telegraph = Telegraph::Normal) {
    CombatWorld w; w.Add(Body({Swing("move_a", 5, 1, 5, posture, telegraph)}), Team::Enemy, {0, 0}, kRight); w.Add(defender, Team::Player, {1.5f, 0}, kLeft);
    w.Submit(1, Do(CommandKind::Guard)); Run(w, 20); w.FindMutable(1)->stamina = stamina;
    w.Submit(0, Attack("move_a")); Run(w, 6); CHECK(w.Events().size() == 1 && w.Find(1)->health == w.Find(1)->def.maxHealth);
    return w;
}

void GuardCost() {
    {
        const CombatWorld w = Blocked(Body(), 100);
        CHECK(w.Events()[0].outcome == HitOutcome::Blocked && w.Find(1)->stamina == 90.0f && w.Find(1)->posture == 10.0f && w.Find(1)->phase == Phase::Guard);
    }
    for (const float stamina : {10.5f, 10.0f, 3.0f, 0.0f}) {                                   // the last point of stamina holds the guard
        CombatWorld w = Blocked(Body(), stamina);
        const Fighter& f = *w.Find(1);
        const bool broke = stamina <= 10.0f;
        CHECK(f.phase == (broke ? Phase::Broken : Phase::Guard) && w.Events()[0].outcome == (broke ? HitOutcome::PostureBroken : HitOutcome::Blocked));
        if (!broke) { CHECK(f.stamina == 0.5f && f.posture == 10.0f); continue; }
        CHECK(f.stamina == 0.0f && f.posture == f.def.maxPosture);
        Run(w, 119); CHECK(f.phase == Phase::Broken);
        Run(w, 1); CHECK(f.phase == Phase::Idle && f.posture == 0.0f && f.stamina > f.def.dodgeCost);       // able to act again
    }
    FighterDef steady = Body(); steady.guardStaminaPerPosture = 0.5f; CHECK(Blocked(steady, 100).Find(1)->stamina == 95.0f);
    steady.guardStaminaPerPosture = 0; CHECK(Blocked(steady, 0).Find(1)->phase == Phase::Guard);    // a fighter whose guard is free
    CHECK(Blocked(Body(), 0, 0).Find(1)->phase == Phase::Guard);                                // a blow without force

    // Neither bar comes back behind the guard; both do once it is lowered.
    FighterDef quick = Body(); quick.postureRegenPerSecond = 60;
    CombatWorld w = Blocked(quick, 50); Run(w, 300);
    CHECK(w.Find(1)->posture == 10.0f && w.Find(1)->stamina == 40.0f);
    w.Submit(1, Do(CommandKind::ReleaseGuard)); Run(w, 5); CHECK(w.Find(1)->posture < 6.0f && w.Find(1)->stamina > 42.0f);

    // A parry is free.
    CombatWorld p; p.Add(Body({Swing("move_a", 5, 1, 5)}), Team::Enemy, {0, 0}, kRight); p.Add(Body(), Team::Player, {1.5f, 0}, kLeft);
    p.Submit(0, Attack("move_a")); p.Submit(1, Do(CommandKind::Guard)); p.FindMutable(1)->stamina = 0; Run(p, 6);
    CHECK(p.Events().size() == 1 && p.Events()[0].outcome == HitOutcome::Parried && p.Find(1)->stamina == 0.0f && p.Find(1)->phase == Phase::Guard);
}

// The peasant holds guard and does nothing else while one ordinary attack comes every second.
void Turtle() {
    CombatWorld w; w.Add(ApplyKit(Data().player, Data().kits[0]), Team::Player, {0, 0}, kRight);
    w.Add(Body({Swing("move_cut", 26, 4, 30, 16)}), Team::Enemy, {1.5f, 0}, kLeft);
    int blocks = 0, broken = 0;
    Tick fell = 0;
    for (int i = 0; i < 60 * 60 && w.Find(0)->phase != Phase::Dead; ++i) {
        if (w.Find(0)->phase == Phase::Idle) w.Submit(0, Do(CommandKind::Guard, kRight));
        if (w.Find(1)->phase == Phase::Idle) w.Submit(1, Attack("move_cut", kLeft));
        w.Step(true);
        for (const CombatEvent& e : w.Events()) { blocks += e.outcome == HitOutcome::Blocked; if (e.outcome == HitOutcome::PostureBroken) { ++broken; if (!fell) fell = w.Now(); } }
    }
    std::printf("  holding guard: %d blocks, %d breaks, first after %.1f s, health %.0f\n", blocks, broken, static_cast<double>(fell) / 60, static_cast<double>(w.Find(0)->health));
    CHECK(blocks >= 4 && broken >= 1 && w.Find(0)->health < 50.0f);
}

// ---- Answers ------------------------------------------------------------------------------------------------------------

struct Outcome { bool unhurt, standing; };
// The shipped player at one rank meets an attack that lands 40 ticks after it was announced. Stamina is set right before.
Outcome Answer(const KitDef& kit, Telegraph telegraph, CommandKind how, Tick press, float stamina) {
    CombatWorld w; w.Add(ApplyKit(Data().player, kit), Team::Player, {0, 0}, kRight);
    w.Add(Body({Swing("move_a", 40, 1, 5, 30, telegraph)}), Team::Enemy, {1.5f, 0}, kLeft);
    w.Submit(1, Attack("move_a"));
    w.FindMutable(0)->def.staminaRegenPerSecond = 0;
    for (Tick i = 0; i <= 45; ++i) {
        w.FindMutable(0)->stamina = i <= press ? stamina : w.Find(0)->stamina;
        if (how == CommandKind::Move ? i >= press : i == press) w.Submit(0, Do(how, how == CommandKind::Move ? kLeft : kRight));
        w.Step(true);
        if (w.Now() == 41) return {w.Find(0)->health == w.Find(0)->def.maxHealth, w.Find(0)->phase != Phase::Broken && w.Find(0)->phase != Phase::Stagger};
    }
    return {false, false};
}

void EveryAttackHasAnAnswer() {
    const Telegraph all[] = {Telegraph::None, Telegraph::Normal, Telegraph::Heavy, Telegraph::Unparryable, Telegraph::Undodgeable, Telegraph::Charge, Telegraph::Projectile};
    for (int rank = 0; rank < 5; ++rank) {
        const KitDef& kit = *KitFor(Data().kits, static_cast<Rank>(rank));
        for (const Telegraph t : all) {
            const auto works = [&](CommandKind how, Tick press, float stamina) { const Outcome o = Answer(kit, t, how, press, stamina); return o.unhurt && o.standing; };
            CHECK(works(CommandKind::Dodge, 35, 100) == (t != Telegraph::Undodgeable));
            CHECK(works(CommandKind::Guard, 10, 100) == (t != Telegraph::Unparryable));
            CHECK(works(CommandKind::Brace, 10, 100) == (t == Telegraph::Charge && kit.canBrace));

            // Without any stamina there is no dodge, and an ordinary attack breaks the guard, yet nothing has to cost health:
            // guard still takes the blow, an undodgeable one does not even break it, and there is time to walk away.
            CHECK(!works(CommandKind::Dodge, 35, 0));
            CHECK(Answer(kit, t, CommandKind::Guard, 10, 0).unhurt == (t != Telegraph::Unparryable));
            CHECK(works(CommandKind::Guard, 10, 0) == (t == Telegraph::Undodgeable));
            CHECK(works(CommandKind::Move, 12, 0));
        }
    }
    // One undodgeable attack after another, all on an empty bar.
    CombatWorld w = Blocked(ApplyKit(Data().player, Data().kits[0]), 0, 60, Telegraph::Undodgeable);
    for (int i = 0; i < 30; ++i) { while (w.Find(0)->phase != Phase::Idle) w.Step(true); w.Submit(0, Attack("move_a")); Run(w, 6); CHECK(w.Events().size() == 1 && w.Events()[0].outcome == HitOutcome::Blocked); }
    CHECK(w.Find(1)->phase == Phase::Guard && w.Find(1)->health == 100.0f && w.Find(1)->stamina == 0.0f);
}

// ---- Stagger immunity ---------------------------------------------------------------------------------------------------

// A one-tick attack lands exactly on tick `at`.
void StrikeAt(CombatWorld& w, Tick at) { while (w.Now() < at - 2) w.Step(true); w.Submit(0, Attack("move_a")); Run(w, 2); CHECK(!w.Events().empty() && w.Now() == at); }

void Immunity() {
    const auto start = [](Telegraph telegraph = Telegraph::Normal) {
        CombatWorld w; w.Add(Body({Swing("move_a", 1, 1, 1, 10, telegraph)}), Team::Enemy, {0, 0}, kRight); w.Add(Body({Swing("move_b", 8, 4, 8, 60, Telegraph::Charge)}), Team::Player, {1.5f, 0}, kLeft);
        w.FindMutable(1)->def.maxHealth = w.FindMutable(1)->health = 1000;
        return w;
    };
    constexpr Tick kHit = 2, kFree = kHit + 22;                                                 // staggered on tick 2, free on tick 24
    for (Tick after = 0; after < 70; ++after) {
        CombatWorld w = start(); StrikeAt(w, kHit); CHECK(w.Find(1)->phase == Phase::Stagger);
        StrikeAt(w, kFree + after);
        CHECK(w.Find(1)->phase == (after < 60 ? Phase::Idle : Phase::Stagger));
        CHECK(w.Find(1)->health == 980.0f && w.Find(1)->posture == 20.0f);                      // it still hurts
    }
    {   // frozen ticks do not use the immunity up
        CombatWorld w = start(); StrikeAt(w, kHit); while (w.Now() < kFree) w.Step(true);
        w.FindMutable(1)->hitstop = 7; StrikeAt(w, kFree + 66); CHECK(w.Find(1)->phase == Phase::Idle);
        StrikeAt(w, kFree + 70); CHECK(w.Find(1)->phase == Phase::Stagger);
    }
    {   // a full posture bar still breaks, and getting up from that is protected as well
        CombatWorld w = start(); StrikeAt(w, kHit); w.FindMutable(1)->posture = 95; StrikeAt(w, kFree + 5); CHECK(w.Find(1)->phase == Phase::Broken);
        const Tick up = kFree + 5 + 120; StrikeAt(w, up + 59); CHECK(w.Find(1)->phase == Phase::Idle);
        StrikeAt(w, up + 62); CHECK(w.Find(1)->phase == Phase::Stagger);
    }
    for (const bool brace : {true, false}) {   // a parry or a brace stops a fighter who has just recovered
        CombatWorld w; w.Add(Body({Swing("move_a", 20, 2, 9, 30, brace ? Telegraph::Charge : Telegraph::Normal)}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {1.5f, 0}, kLeft);
        w.FindMutable(0)->staggerImmune = 60; w.Submit(0, Attack("move_a")); Run(w, brace ? 5 : 16);
        w.Submit(1, Do(brace ? CommandKind::Brace : CommandKind::Guard)); Run(w, brace ? 16 : 5);
        CHECK(!w.Events().empty() && w.Events()[0].outcome == (brace ? HitOutcome::Braced : HitOutcome::Parried) && w.Find(0)->phase == Phase::Stagger);
    }
}

// Every move the player has, one button held against somebody who wants to hit back but needs a moment after a stagger,
// as the enemies do. Returns the longest time he could not get a blow in.
Tick LongestHeld(const std::string& button, FighterDef victim, Tick immunity) {
    victim.maxHealth = 1.0e6f; victim.staggerImmunity = immunity; victim.moves = {Swing("move_b", 26, 4, 30)};
    CombatWorld w; w.Add(Data().player, Team::Player, {0, 0}, kRight); w.Add(victim, Team::Enemy, {1.4f, 0}, kLeft);
    w.FindMutable(0)->def.maxHealth = w.FindMutable(0)->health = 1.0e6f;
    Tick wait = 0, held = 0, longest = 0;
    for (int i = 0; i < 90 * 60; ++i) {
        w.SetTransform(0, {0, 0}, kRight); w.SetTransform(1, {1.4f, 0}, kLeft);
        w.Submit(0, Attack(button, kRight));
        const Fighter& v = *w.Find(1);
        if (v.phase == Phase::Stagger || v.phase == Phase::Broken) wait = w.Now() + 20 + 12;       // comes to, then decides
        if (v.phase == Phase::Idle && w.Now() >= wait) w.Submit(1, Attack("move_b", kLeft));
        w.Step(true);
        held = v.phase == Phase::Active ? 0 : held + 1;
        longest = std::max(longest, held);
    }
    return longest;
}

void NobodyIsHeldInPlace() {
    int locked = 0;
    for (const KitDef& kit : Data().kits) for (const std::string& button : {kit.light, kit.thrust, kit.heavy}) {
        for (const float maxPosture : {60.0f, 110.0f, 240.0f}) {
            FighterDef victim = Body(); victim.maxPosture = maxPosture; victim.staggerTicks = 26; victim.postureRegenPerSecond = 10;
            const Tick longest = LongestHeld(button, victim, FighterDef{}.staggerImmunity);
            if (longest > 6 * 60) std::printf("  %s against posture %.0f: held for %.1f s\n", button.c_str(), static_cast<double>(maxPosture), static_cast<double>(longest) / 60);
            CHECK(longest <= 6 * 60);
            locked += LongestHeld(button, victim, 0) >= 80 * 60;
        }
    }
    std::printf("  held for ever without immunity: %d combinations\n", locked);
    CHECK(locked > 0);                                                                          // so the test does look at the problem
}

// ---- Tracking -----------------------------------------------------------------------------------------------------------

void Tracking() {
    for (const Tick tracking : {0, 10}) {
        FighterDef d = Body({Swing("move_a", 20, 2, 8)}); d.moves[0].tracking = tracking; d.turnDegreesPerSecond = 120;    // 2 degrees a tick
        CombatWorld w; w.Add(d, Team::Enemy, {0, 0}, kRight);
        w.Submit(0, Attack("move_a", kRight));
        for (int i = 0; i < 25; ++i) {
            w.Submit(0, Do(CommandKind::Move, {0, 1})); w.Step(true);
            const Fighter& f = *w.Find(0);
            const float degrees = std::atan2(f.facing.y, f.facing.x) * 57.29578f, expected = 2.0f * static_cast<float>(std::min(i + 1, tracking));
            CHECK(std::fabs(degrees - expected) < 0.01f && std::fabs(f.position.x) + std::fabs(f.position.y) < 1e-6f);     // turns, does not walk
        }
    }
    FighterDef d = Body({Swing("move_a", 20, 2, 8)}); d.moves[0].tracking = 10;                 // nobody says where to: the line stays
    CombatWorld w; w.Add(d, Team::Enemy, {0, 0}, kRight); w.Submit(0, Attack("move_a", {0, 1})); Run(w, 15); CHECK(w.Find(0)->facing.y == 1.0f);
}

// ---- Shots and cover ------------------------------------------------------------------------------------------------------

void Cover() {
    MoveDef shot = Swing("move_shot", 5, 3, 5, 10, Telegraph::Projectile); shot.projectileSpeed = 120; shot.range = 20;          // 2 m a tick
    // The engine's part: before each step, stop every shot whose next stretch crosses a wall at x = wall. An early engine
    // announces the wall as soon as the shot is in the air.
    const auto volley = [&](float wall, float target, bool early = false) {
        CombatWorld w; w.Add(Body({shot}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {target, 0}, kLeft);
        w.Submit(0, Attack("move_shot"));
        int removed = 0;
        for (int i = 0; i < 40; ++i) {
            const std::vector<Projectile> shots = w.Projectiles();
            for (const Projectile& p : shots) if (p.position.x <= wall && p.stopAfter < 0 && (early || p.position.x + p.velocity.x * kFixedDt > wall)) { CHECK(w.RemoveProjectile(p.id, wall - p.position.x)); ++removed; }
            w.Step(true);
        }
        CHECK(w.Projectiles().empty());
        return std::pair<bool, int>{w.Find(1)->health < 100.0f, removed};
    };
    CHECK((volley(100, 9) == std::pair<bool, int>{true, 0}));
    for (const bool early : {false, true}) {
        for (const float wall : {0.41f, 1.0f, 5.0f, 8.3f}) CHECK((volley(wall, 9, early) == std::pair<bool, int>{false, 1}));     // also right in front of the muzzle
        CHECK((volley(9.6f, 9, early) == std::pair<bool, int>{true, 1}));                       // the wall at his back does not help him
    }

    CombatWorld w; w.Add(Body({shot}), Team::Enemy, {0, 0}, kRight); w.Add(Body({shot}), Team::Enemy, {0, 3}, kRight);
    CHECK(w.Projectiles().empty() && !w.RemoveProjectile(0) && !w.RemoveProjectile(1));
    w.Submit(0, Attack("move_shot")); w.Submit(1, Attack("move_shot")); Run(w, 6);
    CHECK(w.Projectiles().size() == 2);
    if (w.Projectiles().size() != 2) return;
    const Projectile a = w.Projectiles()[0], b = w.Projectiles()[1];
    CHECK(a.id != b.id && a.owner == 0 && b.owner == 1 && a.position.x == 0.4f && a.from.x == 0.4f && b.position.y == 3.0f && a.velocity.x == 120.0f && a.moveIndex == 0);
    w.Step(true); CHECK(w.Projectiles()[0].from.x == 0.4f && std::fabs(w.Projectiles()[0].position.x - 2.4f) < 1e-5f);
    CHECK(w.RemoveProjectile(a.id) && !w.RemoveProjectile(a.id) && w.Projectiles().size() == 1 && w.Projectiles()[0].id == b.id);
    Run(w, 20); w.Submit(0, Attack("move_shot")); Run(w, 6);
    CHECK(!w.Projectiles().empty() && w.Projectiles().back().id > b.id);                        // ids are not used again
}

}  // namespace

int main() {
    GuardCost(); Turtle(); EveryAttackHasAnAnswer(); Immunity(); NobodyIsHeldInPlace(); Tracking(); Cover();
    return Report("combat_pressure");
}
