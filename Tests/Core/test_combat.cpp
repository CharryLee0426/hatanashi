// Combat rules, each checked at its boundary tick.
#include "Check.h"
#include "Hata/Combat.h"
#include <limits>
using namespace hata;

namespace {

MoveDef Swing(const char* id, Tick startup, Tick active, Tick recovery, Telegraph telegraph = Telegraph::Normal) {
    MoveDef m;
    m.id = id; m.startup = startup; m.active = active; m.recovery = recovery; m.telegraph = telegraph; m.hitstop = 0;
    return m;
}
FighterDef Body(std::vector<MoveDef> moves = {}) {
    FighterDef d;
    d.id = "body"; d.postureRegenPerSecond = 0; d.dodgeDistance = 0; d.canBrace = true; d.moves = std::move(moves);
    return d;
}
Command Do(CommandKind kind, Vec2 direction = {}) { return {kind, direction, {}}; }
Command Attack(const char* id, Vec2 direction = {}) { return {CommandKind::Attack, direction, id}; }
int Count(const CombatWorld& w, HitOutcome outcome) { int n = 0; for (const auto& e : w.Events()) n += e.outcome == outcome; return n; }
void Run(CombatWorld& w, int steps) { for (int i = 0; i < steps; ++i) w.Step(true); }

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0};

// An attacker (id 0) and a defender (id 1) 1.5 m apart, facing each other.
struct Duel {
    CombatWorld w;
    explicit Duel(const FighterDef& attacker, const FighterDef& defender = Body(), Vec2 defenderFacing = kLeft) {
        w.Add(attacker, Team::Enemy, {0, 0}, kRight);
        w.Add(defender, Team::Player, {1.5f, 0}, defenderFacing);
    }
    Fighter& A() { return *w.FindMutable(0); }
    Fighter& D() { return *w.FindMutable(1); }
};

// Lets a one-tick attack land when the defender's stance is exactly `tick` ticks old, and returns the outcome.
HitOutcome Meet(Telegraph telegraph, CommandKind stance, Tick tick, const FighterDef& defender = Body(), Vec2 facing = kLeft, Duel* keep = nullptr) {
    constexpr Tick kStartup = 40;
    Duel d(Body({Swing("move_a", kStartup, 1, 10, telegraph)}), defender, facing);
    d.w.Submit(0, Attack("move_a"));
    for (Tick step = 0; step <= kStartup; ++step) {
        if (step == kStartup - tick) d.w.Submit(1, Do(stance));
        d.w.Step(true);
        CHECK(step == kStartup || d.w.Events().empty());
    }
    CHECK(d.w.Events().size() >= 1);
    const HitOutcome outcome = d.w.Events().empty() ? HitOutcome::Miss : d.w.Events()[0].outcome;
    if (keep) *keep = d;
    return outcome;
}

void Phases() {
    Duel d(Body({Swing("move_a", 5, 3, 7)}));
    d.w.Submit(0, Attack("move_a"));
    for (int i = 0; i < 5; ++i) { d.w.Step(true); CHECK(d.A().phase == Phase::Startup && d.A().phaseTick == i && d.w.Events().empty()); }
    for (int i = 0; i < 3; ++i) { d.w.Step(true); CHECK(d.A().phase == Phase::Active && d.A().phaseTick == i && Count(d.w, HitOutcome::Hit) == (i == 0)); }
    for (int i = 0; i < 7; ++i) { d.w.Step(true); CHECK(d.A().phase == Phase::Recovery && d.A().phaseTick == i); }
    d.w.Step(true);
    CHECK(d.A().phase == Phase::Idle && d.A().moveIndex == -1 && d.D().health == 90.0f && d.w.Now() == 16);
}

void InputBuffer() {
    for (const Tick left : {1, 9, 10}) {                       // steps between the press and the first free step
        Duel d(Body({Swing("move_a", 5, 3, 20), Swing("move_b", 5, 3, 20)}));
        d.w.Submit(0, Attack("move_a"));
        Run(d.w, 1 + 5 + 3 + 20 - left);
        CHECK(d.A().phase == Phase::Recovery);
        d.w.Submit(0, Attack("move_b"));
        Run(d.w, left);
        CHECK(d.A().phase == (left <= CombatWorld::kInputBufferTicks ? Phase::Startup : Phase::Idle));
        Run(d.w, 1);
        CHECK(d.A().phase == (left <= CombatWorld::kInputBufferTicks ? Phase::Startup : Phase::Idle));
    }
    {   // the newest press wins, except that attack never displaces a waiting dodge
        Duel d(Body({Swing("move_a", 5, 3, 20)}));
        d.w.Submit(0, Attack("move_a")); d.w.Submit(0, Do(CommandKind::Guard)); d.w.Step(true);
        CHECK(d.A().phase == Phase::Guard);
        d.w.Submit(1, Do(CommandKind::Dodge)); d.w.Submit(1, Attack("move_a")); d.w.Step(true);
        CHECK(d.D().phase == Phase::Dodge);
        d.w.Submit(0, Do(CommandKind::Dodge)); d.w.Submit(0, Attack("move_a")); d.w.Step(true);
        CHECK(d.A().phase == Phase::Dodge);
    }
    {   // movement does not use up the action slot, lasts as long as the buffer, and stops at once on a zero direction
        Duel d(Body({Swing("move_a", 5, 3, 20)}));
        d.w.Submit(1, Do(CommandKind::Move, {0, 1}));
        Run(d.w, 9); CHECK(Length(d.D().desiredVelocity) > 4.4f);
        Run(d.w, 1); CHECK(Length(d.D().desiredVelocity) == 0.0f);
        d.w.Submit(1, Do(CommandKind::Move, {0, 1})); Run(d.w, 1); d.w.Submit(1, Do(CommandKind::Move)); Run(d.w, 1);
        CHECK(Length(d.D().desiredVelocity) == 0.0f);
        d.w.Submit(0, Attack("move_a")); d.w.Submit(0, Do(CommandKind::Move, {0, 1})); d.w.Step(true);
        CHECK(d.A().phase == Phase::Startup && Length(d.A().desiredVelocity) == 0.0f);
    }
}

void RecoveryCancels() {
    std::vector<MoveDef> chain{Swing("move_1", 4, 2, 20), Swing("move_2", 4, 2, 20), Swing("move_3", 4, 2, 20), Swing("move_other", 4, 2, 20)};
    chain[0].next = "move_2"; chain[1].next = "move_3";
    chain[0].cancelFrom = chain[1].cancelFrom = 8;
    const auto recoveringAt = [&](Tick tick) { Duel d(Body(chain)); d.w.Submit(0, Attack("move_1")); Run(d.w, 4 + 2 + 1 + tick); CHECK(d.A().phase == Phase::Recovery && d.A().phaseTick == tick); return d; };
    for (const Command& c : {Do(CommandKind::Dodge), Attack("move_1"), Attack("move_2")}) {
        Duel d = recoveringAt(5);
        d.w.Submit(0, c);
        Run(d.w, 2); CHECK(d.A().phase == Phase::Recovery && d.A().phaseTick == 7);
        Run(d.w, 1); CHECK(d.A().phase == (c.kind == CommandKind::Dodge ? Phase::Dodge : Phase::Startup) && d.A().phaseTick == 0);
        if (c.kind == CommandKind::Attack) CHECK(d.A().moveIndex == 1);
    }
    for (const Command& c : {Attack("move_other"), Do(CommandKind::Guard)}) {      // only dodge and the next link may cancel
        Duel d = recoveringAt(10);
        d.w.Submit(0, c); Run(d.w, 9);
        CHECK(d.A().phase == Phase::Recovery && d.A().phaseTick == 19);
    }
    Duel mash(Body(chain));                                    // pressing one button walks the chain, then starts it again
    std::vector<int> seen;
    for (int i = 0; i < 80; ++i) { mash.w.Submit(0, Attack("move_1")); mash.w.Step(true); if (mash.A().phase == Phase::Startup && mash.A().phaseTick == 0) seen.push_back(mash.A().moveIndex); }
    CHECK(seen.size() >= 4 && seen[0] == 0 && seen[1] == 1 && seen[2] == 2 && seen[3] == 0);
    for (MoveDef& m : chain) m.cancelFrom = 0;                 // 0 means never
    Duel never = recoveringAt(0);
    for (int i = 0; i < 19; ++i) { never.w.Submit(0, Do(CommandKind::Dodge)); never.w.Step(true); CHECK(never.A().phase == Phase::Recovery); }
    never.w.Submit(0, Do(CommandKind::Dodge)); never.w.Step(true); CHECK(never.A().phase == Phase::Dodge);
}

void DodgeWindows() {
    const FighterDef d = Body();                               // i-frames 3..15, perfect 3..8, 26 ticks in all
    for (Tick t = 0; t < 26; ++t) {
        const HitOutcome expected = t < 3 || t > 15 ? HitOutcome::Hit : t <= 8 ? HitOutcome::PerfectDodge : HitOutcome::Dodged;
        CHECK(Meet(Telegraph::Normal, CommandKind::Dodge, t) == expected);
        CHECK(Meet(Telegraph::Unparryable, CommandKind::Dodge, t) == expected);
        CHECK(Meet(Telegraph::Undodgeable, CommandKind::Dodge, t) == HitOutcome::Hit);
    }
    Duel kept(d);
    Meet(Telegraph::Normal, CommandKind::Dodge, 8, d, kLeft, &kept);
    CHECK(kept.D().stamina == 100.0f && kept.D().health == 100.0f);                // a perfect dodge returns its cost
    Meet(Telegraph::Normal, CommandKind::Dodge, 9, d, kLeft, &kept);
    CHECK(kept.D().stamina == 78.0f && kept.D().health == 100.0f);

    // One dodge answers the whole swing, even when the i-frames end while the blade is still out.
    Duel lingering(Body({Swing("move_a", 20, 30, 10)}));
    lingering.w.Submit(0, Attack("move_a")); Run(lingering.w, 5); lingering.w.Submit(1, Do(CommandKind::Dodge));
    int dodged = 0; for (int i = 0; i < 50; ++i) { lingering.w.Step(true); dodged += static_cast<int>(lingering.w.Events().size()); }
    CHECK(dodged == 1 && lingering.D().health == 100.0f);

    FighterDef mover = Body(); mover.dodgeDistance = 3.6f;
    for (const Vec2 direction : {Vec2{0, 2}, Vec2{}}) {        // without a direction the hop goes backwards
        CombatWorld w; const FighterId id = w.Add(mover, Team::Player, {0, 0}, kRight);
        w.Submit(id, Do(CommandKind::Dodge, direction)); Run(w, 26);
        CHECK(w.Find(id)->phase == Phase::Dodge && w.Find(id)->phaseTick == 25);
        const Vec2 end = direction.y > 0 ? Vec2{0, 3.6f} : Vec2{-3.6f, 0};
        CHECK(Length(w.Find(id)->position - end) < 1e-3f && w.Find(id)->facing.x == 1.0f);
        Run(w, 1); CHECK(w.Find(id)->phase == Phase::Idle);
    }
    FighterDef tired = Body(); tired.maxStamina = 21.9f;
    CombatWorld w; w.Add(tired, Team::Player, {0, 0}, kRight); w.Submit(0, Do(CommandKind::Dodge)); w.Step(true);
    CHECK(w.Find(0)->phase == Phase::Idle);
}

void GuardAndParry() {
    for (Tick t = 0; t < 14; ++t) {                            // parry window is ticks 0..8
        const HitOutcome expected = t < 9 ? HitOutcome::Parried : HitOutcome::Blocked;
        CHECK(Meet(Telegraph::Normal, CommandKind::Guard, t) == expected);
        CHECK(Meet(Telegraph::Undodgeable, CommandKind::Guard, t) == expected);
        CHECK(Meet(Telegraph::Unparryable, CommandKind::Guard, t) == HitOutcome::Hit);
        CHECK(Meet(Telegraph::Normal, CommandKind::Guard, t, Body(), kRight) == HitOutcome::Hit);      // struck from behind
    }
    FighterDef untaught = Body(); untaught.parryWindow = 0;
    CHECK(Meet(Telegraph::Normal, CommandKind::Guard, 0, untaught) == HitOutcome::Blocked);

    Duel kept(Body());
    Meet(Telegraph::Normal, CommandKind::Guard, 8, Body(), kLeft, &kept);
    CHECK(kept.A().posture == 10.0f && kept.A().phase == Phase::Stagger && kept.D().posture == 0.0f && kept.D().health == 100.0f);
    Meet(Telegraph::Normal, CommandKind::Guard, 9, Body(), kLeft, &kept);
    CHECK(kept.A().posture == 0.0f && kept.A().phase == Phase::Active && kept.D().posture == 10.0f && kept.D().health == 100.0f && kept.D().phase == Phase::Guard);
    FighterDef swordsman = Body({Swing("move_x_parry", 5, 3, 9), Swing("move_answer", 5, 3, 9)}); swordsman.moves[0].postureDamage = 40; swordsman.moves[1].postureDamage = 100;
    Meet(Telegraph::Normal, CommandKind::Guard, 0, swordsman, kLeft, &kept);       // a name alone means nothing
    CHECK(kept.A().posture == 10.0f);
    swordsman.parryMove = "move_answer";                                           // this field sets the posture returned
    Meet(Telegraph::Normal, CommandKind::Guard, 0, swordsman, kLeft, &kept);
    CHECK(kept.A().phase == Phase::Broken && kept.w.Events().size() == 2 && kept.w.Events()[1].outcome == HitOutcome::PostureBroken);
    CHECK(kept.w.Events()[1].attacker == 1 && kept.w.Events()[1].target == 0 && kept.w.Events()[1].moveId == "move_answer");
}

void GuardRelease() {
    CombatWorld w; w.Add(Body({Swing("move_a", 5, 3, 9)}), Team::Player, {0, 0}, kRight);
    const Fighter& f = *w.Find(0);
    w.Submit(0, Do(CommandKind::Guard)); w.Submit(0, Do(CommandKind::ReleaseGuard));   // a tap within one tick
    for (int i = 0; i < 9; ++i) { w.Step(true); CHECK(f.phase == Phase::Guard && f.phaseTick == i); }
    w.Step(true); CHECK(f.phase == Phase::Idle);
    // Tapping again soon guards, but opens no new parry window until 12 ticks after the last one closed (tick 21).
    for (int now = 10; now < 21; ++now) { CombatWorld copy = w; copy.Submit(0, Do(CommandKind::Guard)); copy.Step(true); CHECK(copy.Find(0)->phase == Phase::Guard && copy.Find(0)->phaseTick == 9); w.Step(true); }
    w.Submit(0, Do(CommandKind::Guard)); w.Step(true); CHECK(f.phase == Phase::Guard && f.phaseTick == 0);
    Run(w, 200); CHECK(f.phase == Phase::Guard);                                       // held until released
    w.Submit(0, Do(CommandKind::Guard, {0, 1})); w.Step(true);
    CHECK(f.phaseTick == 201 && f.facing.y > 0.1f && f.facing.y < 0.2f);               // aiming turns at the turn rate, 9 degrees a tick
    w.Submit(0, Do(CommandKind::Move, {0, 1})); w.Step(true); CHECK(std::fabs(Length(f.desiredVelocity) - 1.8f) < 1e-4f);
    w.Submit(0, Do(CommandKind::ReleaseGuard)); w.Step(true); CHECK(f.phase == Phase::Idle);
    w.Submit(0, Do(CommandKind::Guard)); w.Step(true); w.Submit(0, Attack("move_a")); w.Step(true); CHECK(f.phase == Phase::Startup);
    Run(w, 40); CHECK(f.phase == Phase::Idle);

    // Released and pressed again inside the window: the second press must not be lost, nor the first release drop it.
    w.Submit(0, Do(CommandKind::Guard)); Run(w, 3); w.Submit(0, Do(CommandKind::ReleaseGuard)); Run(w, 2); w.Submit(0, Do(CommandKind::Guard));
    Run(w, 60); CHECK(f.phase == Phase::Guard);
    w.Submit(0, Do(CommandKind::ReleaseGuard)); w.Submit(0, Do(CommandKind::Brace)); Run(w, 30); CHECK(f.phase == Phase::Brace);
    w.Submit(0, Do(CommandKind::ReleaseGuard)); w.Step(true); CHECK(f.phase == Phase::Idle);

    // A successful parry earns a fresh window straight away.
    Duel d(Body({Swing("move_a", 12, 1, 5)}));
    d.w.Submit(0, Attack("move_a")); Run(d.w, 10); d.w.Submit(1, Do(CommandKind::Guard)); d.w.Submit(1, Do(CommandKind::ReleaseGuard));
    Run(d.w, 3); CHECK(Count(d.w, HitOutcome::Parried) == 1);
    Run(d.w, 7); CHECK(d.D().phase == Phase::Idle);
    d.w.Submit(1, Do(CommandKind::Guard)); d.w.Step(true); CHECK(d.D().phase == Phase::Guard && d.D().phaseTick == 0);
}

void Brace() {
    FighterDef spear = Body({Swing("move_counter", 8, 4, 20)});
    spear.braceMove = "move_counter"; spear.moves[0].damage = 45; spear.moves[0].postureDamage = 60; spear.moves[0].hitstop = 7;
    for (Tick t = 0; t < 30; ++t) {
        CHECK(Meet(Telegraph::Charge, CommandKind::Brace, t, spear) == (t >= 8 ? HitOutcome::Braced : HitOutcome::Hit));
        CHECK(Meet(Telegraph::Charge, CommandKind::Brace, t) == (t >= 6 ? HitOutcome::Braced : HitOutcome::Hit));   // no brace move
    }
    for (const Telegraph other : {Telegraph::None, Telegraph::Normal, Telegraph::Heavy, Telegraph::Unparryable, Telegraph::Undodgeable, Telegraph::Projectile})
        CHECK(Meet(other, CommandKind::Brace, 20, spear) == HitOutcome::Hit);          // the price of standing still
    CHECK(Meet(Telegraph::Charge, CommandKind::Brace, 20, spear, {0, 1}) == HitOutcome::Hit);

    Duel kept(Body());
    Meet(Telegraph::Charge, CommandKind::Brace, 20, spear, kLeft, &kept);
    CHECK(kept.D().health == 100.0f && kept.D().posture == 0.0f && kept.A().health == 55.0f && kept.A().posture == 60.0f);
    CHECK(kept.A().phase == Phase::Stagger && kept.A().hitstop == 7 && kept.D().hitstop == 7);
    CHECK(kept.w.Events().size() == 2 && kept.w.Events()[1].outcome == HitOutcome::Hit && kept.w.Events()[1].attacker == 1 && kept.w.Events()[1].target == 0 && kept.w.Events()[1].damage == 45.0f);

    // Without permission the command does nothing at all: it must not even push a waiting attack out of the buffer.
    FighterDef untaught = Body({Swing("move_a", 5, 3, 9)}); untaught.canBrace = false;
    CHECK(Meet(Telegraph::Charge, CommandKind::Brace, 20, untaught) == HitOutcome::Hit);
    CombatWorld w; w.Add(untaught, Team::Player, {0, 0}, kRight); w.Submit(0, Attack("move_a")); w.Submit(0, Do(CommandKind::Brace)); w.Step(true);
    CHECK(w.Find(0)->phase == Phase::Startup); Run(w, 40); CHECK(w.Find(0)->phase == Phase::Idle);
}

void PostureAndStagger() {
    Duel d(Body({Swing("move_a", 5, 1, 5)}));
    d.A().def.moves[0].postureDamage = 40; d.A().def.moves[0].damage = 1;
    const auto hit = [&] { while (d.A().phase != Phase::Idle) d.w.Step(true); d.w.Submit(0, Attack("move_a")); do d.w.Step(true); while (d.w.Events().empty()); };
    hit(); CHECK(d.D().posture == 40.0f && d.D().phase == Phase::Stagger);
    Run(d.w, 21); CHECK(d.D().phase == Phase::Stagger && d.D().phaseTick == 21);
    Run(d.w, 1); CHECK(d.D().phase == Phase::Idle);
    hit(); CHECK(d.D().posture == 80.0f);
    hit(); CHECK(d.D().phase == Phase::Broken && d.D().posture == 100.0f && Count(d.w, HitOutcome::PostureBroken) == 1 && d.w.Events().size() == 1);
    hit(); CHECK(d.D().phase == Phase::Broken && Count(d.w, HitOutcome::Hit) == 1 && d.D().phaseTick > 0);     // hits do not restart it
    while (d.D().phase == Phase::Broken && d.D().phaseTick < 119) d.w.Step(true);
    CHECK(d.D().phase == Phase::Broken && d.D().posture == 100.0f);
    Run(d.w, 1); CHECK(d.D().phase == Phase::Idle && d.D().posture == 0.0f);

    d.D().def.postureRegenPerSecond = 60; d.D().posture = 10; Run(d.w, 4); CHECK(std::fabs(d.D().posture - 6.0f) < 1e-4f);
    Run(d.w, 10); CHECK(d.D().posture == 0.0f);

    // Guarding past the limit breaks the guard, but never against an undodgeable attack, which has no other answer up close.
    for (const Telegraph t : {Telegraph::Normal, Telegraph::Undodgeable}) {
        Duel g(Body({Swing("move_a", 20, 1, 5, t)})); g.A().def.moves[0].postureDamage = 100;
        g.w.Submit(1, Do(CommandKind::Guard)); g.w.Submit(0, Attack("move_a")); Run(g.w, 21);
        CHECK(g.D().phase == (t == Telegraph::Normal ? Phase::Broken : Phase::Guard) && g.D().health == 100.0f && g.w.Events().size() == 1);
    }
    // A tenth of the maximum posture staggers, less does not.
    for (const float posture : {10.0f, 9.9f}) {
        Duel g(Body({Swing("move_a", 5, 1, 5)})); g.A().def.moves[0].postureDamage = posture;
        g.w.Submit(0, Attack("move_a")); Run(g.w, 6);
        CHECK(g.D().phase == (posture == 10.0f ? Phase::Stagger : Phase::Idle) && g.D().health == 90.0f);
    }
    // Ordinary attacks are interrupted; specially telegraphed ones carry on.
    for (const Telegraph t : {Telegraph::None, Telegraph::Normal, Telegraph::Projectile, Telegraph::Heavy, Telegraph::Unparryable, Telegraph::Undodgeable, Telegraph::Charge}) {
        Duel g(Body({Swing("move_a", 5, 1, 5)}), Body({Swing("move_slow", 30, 1, 5, t)}));
        g.w.Submit(1, Attack("move_slow")); g.w.Submit(0, Attack("move_a")); Run(g.w, 6);
        CHECK(g.D().phase == (t < Telegraph::Heavy || t == Telegraph::Projectile ? Phase::Stagger : Phase::Startup) && g.D().health == 90.0f);
    }
    // A group cannot restart a stagger: the victim is free 22 ticks after the first hit.
    CombatWorld w; w.Add(Body(), Team::Player, {0, 0}, kRight);
    for (int i = 0; i < 3; ++i) w.Add(Body({Swing("move_a", 5 + 6 * i, 1, 60)}), Team::Enemy, {1.0f, 0.2f * static_cast<float>(i)}, kLeft);
    for (int i = 1; i <= 3; ++i) w.Submit(i, Attack("move_a"));
    Run(w, 6); CHECK(w.Find(0)->phase == Phase::Stagger);
    Run(w, 21); CHECK(w.Find(0)->phase == Phase::Stagger && w.Find(0)->health == 70.0f);
    w.Submit(0, Do(CommandKind::Dodge)); Run(w, 1); CHECK(w.Find(0)->phase == Phase::Dodge);
}

void Hitstop() {
    FighterDef hitter = Body({Swing("move_a", 5, 3, 20)}); hitter.moves[0].hitstop = 4;
    Duel d(hitter);
    const FighterId other = d.w.Add(Body({Swing("move_b", 10, 1, 40)}), Team::Enemy, {20, 20}, kRight);
    d.w.Submit(0, Attack("move_a")); d.w.Submit(other, Attack("move_b"));
    Run(d.w, 6); CHECK(d.A().hitstop == 4 && d.D().hitstop == 4 && d.w.Find(other)->hitstop == 0);
    d.w.Submit(1, Do(CommandKind::Dodge));                     // pressed during the freeze
    for (int i = 0; i < 4; ++i) {
        d.w.Step(true);
        CHECK(d.A().phase == Phase::Active && d.A().phaseTick == 0 && d.D().phase == Phase::Stagger && d.D().phaseTick == 0 && d.w.Events().empty());
    }
    CHECK(d.w.Find(other)->phaseTick == 9);                    // a bystander never stops
    Run(d.w, 1); CHECK(d.A().phaseTick == 1 && d.D().phaseTick == 1);

    Duel late(hitter); late.D().def.staggerTicks = 9; late.w.Submit(0, Attack("move_a")); Run(late.w, 6);
    late.w.Submit(1, Do(CommandKind::Dodge));
    Run(late.w, 4 + 9); CHECK(late.D().phase == Phase::Dodge);  // frozen ticks do not use up the 9-tick buffer

    Duel walkIn(hitter);                                       // a frozen blade does not cut whoever walks into it
    const FighterId visitor = walkIn.w.Add(Body(), Team::Player, {9, 9}, kLeft);
    walkIn.w.Submit(0, Attack("move_a")); Run(walkIn.w, 6); walkIn.w.SetTransform(visitor, {1.5f, 0.2f}, kLeft);
    for (int i = 0; i < 4; ++i) { walkIn.w.Step(true); CHECK(walkIn.w.Events().empty()); }
    walkIn.w.Step(true); CHECK(walkIn.w.Events().size() == 1 && walkIn.w.Events()[0].target == visitor);
}

void OneHitPerSwing() {
    CombatWorld w;
    w.Add(Body({Swing("move_a", 5, 20, 5)}), Team::Player, {0, 0}, kRight);
    w.Add(Body(), Team::Enemy, {1, 0}, kLeft); w.Add(Body(), Team::Enemy, {1.2f, 0.4f}, kLeft); w.Add(Body(), Team::Player, {1, -0.4f}, kLeft);
    for (int swing = 1; swing <= 2; ++swing) {
        w.Submit(0, Attack("move_a"));
        int events = 0; for (int i = 0; i < 31; ++i) { w.Step(true); events += static_cast<int>(w.Events().size()); }
        CHECK(events == 2 && w.Find(1)->health == 100.0f - 10.0f * static_cast<float>(swing) && w.Find(2)->health == w.Find(1)->health && w.Find(3)->health == 100.0f);
    }
}

void Reach() {
    const auto hits = [](Vec2 at, float arc, float range) {
        CombatWorld w; MoveDef m = Swing("move_a", 1, 1, 5); m.arcDegrees = arc; m.range = range;
        w.Add(Body({m}), Team::Player, {0, 0}, kRight); w.Add(Body(), Team::Enemy, at, kLeft);
        w.Submit(0, Attack("move_a")); Run(w, 2); return w.Events().size() == 1;
    };
    CHECK(hits({2.39f, 0}, 90, 2) && !hits({2.41f, 0}, 90, 2));                         // range reaches the edge of the 0.4 m body
    CHECK(hits({1.0f, 0.99f}, 90, 2) && hits({1.0f, 1.5f}, 90, 2) && !hits({0.5f, 1.8f}, 90, 2));
    CHECK(hits({2.0f, 0.5f}, 20, 3) && !hits({2.0f, 0.9f}, 20, 3) && hits({2.0f, -0.5f}, 20, 3) && !hits({2.0f, -0.9f}, 20, 3));
    CHECK(!hits({-1, 0}, 180, 2) && hits({-1, 0}, 360, 2) && hits({-1, 0.5f}, 360, 2) && hits({0, 1}, 180, 2));
    MoveDef lunge = Swing("move_a", 5, 4, 5); lunge.lunge = 2.0f;
    CombatWorld w; w.Add(Body({lunge}), Team::Player, {0, 0}, kRight); w.Submit(0, Attack("move_a", {0, 3})); Run(w, 5);
    CHECK(w.Find(0)->position.y == 0.0f); Run(w, 4); CHECK(std::fabs(w.Find(0)->position.y - 2.0f) < 1e-4f); Run(w, 6); CHECK(std::fabs(w.Find(0)->position.y - 2.0f) < 1e-4f);
    w.Step(false); w.Submit(0, Do(CommandKind::Move, kRight)); const Vec2 before = w.Find(0)->position; w.Step(false);
    CHECK(w.Find(0)->position.x == before.x && w.Find(0)->desiredVelocity.x > 4.4f);    // inside Unreal the capsule moves, not the core
}

void Projectiles() {
    MoveDef shot = Swing("move_shot", 5, 3, 5, Telegraph::Projectile); shot.projectileSpeed = 120; shot.range = 20; shot.hitstop = 4;    // 2 m a tick
    const auto volley = [&](CommandKind stance, Tick press) {
        CombatWorld w; w.Add(Body({shot}), Team::Enemy, {0, 0}, kRight);
        w.Add(Body(), Team::Player, {9.7f, 0}, kLeft); w.Add(Body(), Team::Player, {15.1f, 0}, kLeft);
        w.Submit(0, Attack("move_shot"));
        std::vector<CombatEvent> events;
        for (Tick i = 0; i < 40; ++i) {
            if (i == press) w.Submit(1, Do(stance));
            w.Step(true); for (const auto& e : w.Events()) events.push_back(e);
            CHECK(w.Find(0)->hitstop == 0);                    // the archer is not part of the clash
        }
        return events;
    };
    auto e = volley(CommandKind::None, 0);                     // fast shots do not tunnel, and stop at the first body
    CHECK(e.size() == 1 && e[0].outcome == HitOutcome::Hit && e[0].target == 1 && e[0].moveId == "move_shot" && e[0].tick == 11);
    e = volley(CommandKind::Guard, 5); CHECK(e.size() == 1 && e[0].outcome == HitOutcome::Parried);
    e = volley(CommandKind::Guard, 0); CHECK(e.size() == 1 && e[0].outcome == HitOutcome::Blocked);
    e = volley(CommandKind::Dodge, 5); CHECK(e.size() == 2 && e[0].outcome == HitOutcome::PerfectDodge && e[1].outcome == HitOutcome::Hit && e[1].target == 2);

    shot.projectileSpeed = 3;                                  // a slow one overlaps a body for many ticks but is judged once
    CombatWorld slow; slow.Add(Body({shot}), Team::Enemy, {0, 0}, kRight); slow.Add(Body(), Team::Player, {1.2f, 0}, kLeft);
    slow.Submit(0, Attack("move_shot")); Run(slow, 8); slow.Submit(1, Do(CommandKind::Dodge));
    int total = 0; for (int i = 0; i < 400; ++i) { slow.Step(true); total += static_cast<int>(slow.Events().size()); }
    CHECK(total == 1 && slow.Find(1)->health == 100.0f);

    shot.projectileSpeed = 120;                                // a corpse is no cover
    CombatWorld field; field.Add(Body({shot}), Team::Enemy, {0, 0}, kRight); field.Add(Body(), Team::Player, {4, 0}, kLeft); field.Add(Body(), Team::Player, {8, 0}, kLeft);
    field.FindMutable(1)->health = 0; field.Submit(0, Attack("move_shot")); Run(field, 30); CHECK(field.Find(2)->health == 90.0f);

    shot.projectileSpeed = 60; shot.range = 5;                 // spent at the end of its range
    for (const float at : {5.5f, 7.5f}) { CombatWorld w; w.Add(Body({shot}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {at, 0}, kLeft); w.Submit(0, Attack("move_shot")); Run(w, 60); CHECK((w.Find(1)->health < 100.0f) == (at < 6)); }
}

void EveryAttackHasAnAnswer() {
    for (const Telegraph t : {Telegraph::None, Telegraph::Normal, Telegraph::Heavy, Telegraph::Unparryable, Telegraph::Undodgeable, Telegraph::Charge, Telegraph::Projectile}) {
        FighterDef peasant = Body(); peasant.parryWindow = 0;  // the first rank has neither parry nor brace
        const bool dodge = Meet(t, CommandKind::Dodge, 5, peasant) == HitOutcome::PerfectDodge, guard = Meet(t, CommandKind::Guard, 5, peasant) == HitOutcome::Blocked;
        CHECK(dodge == (t != Telegraph::Undodgeable) && guard == (t != Telegraph::Unparryable) && (dodge || guard));
    }
}

void Trades() {
    for (const bool swapped : {false, true}) {                 // the first id gets no advantage
        const FighterDef def = Body({Swing("move_a", 6, 2, 8)});
        CombatWorld w; w.Add(def, swapped ? Team::Enemy : Team::Player, {0, 0}, kRight); w.Add(def, swapped ? Team::Player : Team::Enemy, {1.5f, 0}, kLeft);
        w.FindMutable(0)->health = w.FindMutable(1)->health = 10;
        w.Submit(0, Attack("move_a")); w.Submit(1, Attack("move_a")); Run(w, 7);
        CHECK(Count(w, HitOutcome::Killed) == 2 && w.Find(0)->phase == Phase::Dead && w.Find(1)->phase == Phase::Dead);
    }
    {   // two killers on the same tick: one death
        CombatWorld w; const FighterDef def = Body({Swing("move_a", 6, 2, 8)});
        w.Add(def, Team::Enemy, {0, 0}, kRight); w.Add(def, Team::Enemy, {0, 0.3f}, kRight); w.Add(Body(), Team::Player, {1.5f, 0}, kLeft);
        w.FindMutable(2)->health = 5; w.Submit(0, Attack("move_a")); w.Submit(1, Attack("move_a")); Run(w, 7);
        CHECK(w.Events().size() == 1 && w.Events()[0].outcome == HitOutcome::Killed && w.Events()[0].attacker == 0 && w.Events()[0].damage == 5.0f);
    }
    {   // a charger killed by an ally on the tick it is braced does not die twice
        CombatWorld w; w.Add(Body({Swing("move_a", 20, 2, 8)}), Team::Player, {0, 0.5f}, kRight);
        w.Add(Body({Swing("move_c", 20, 2, 8, Telegraph::Charge)}), Team::Enemy, {1.5f, 0}, kLeft); w.Add(Body(), Team::Player, {0, 0}, kRight);
        w.FindMutable(1)->health = 5; w.FindMutable(1)->def.moves[0].arcDegrees = 10; w.SetTransform(0, {1.5f, 1.5f}, {0, -1});
        w.Submit(0, Attack("move_a")); w.Submit(1, Attack("move_c")); w.Submit(2, Do(CommandKind::Brace)); Run(w, 21);
        CHECK(w.Events().size() == 2 && Count(w, HitOutcome::Killed) == 1 && Count(w, HitOutcome::Braced) == 1 && w.Find(2)->health == 100.0f);
    }
}

void InvalidAndDead() {
    CombatWorld w; w.Step(true); CHECK(w.Fighters().empty() && w.Find(0) == nullptr);
    const FighterDef def = Body({Swing("move_a", 3, 2, 5)});
    const FighterId a = w.Add(def, Team::Player, {0, 0}, kRight), b = w.Add(def, Team::Enemy, {1.5f, 0}, kLeft);
    CHECK(a == 0 && b == 1);
    for (const FighterId id : {kNoFighter, 2, -2147483647 - 1, 2147483647}) {
        CHECK(!w.Find(id) && !w.FindMutable(id));
        w.SetTransform(id, {1, 1}, {1, 0}); w.Submit(id, Attack("move_a")); w.Submit(id, Do(CommandKind::Move, kRight));
    }
    w.Submit(a, Attack("move_missing")); w.Submit(a, Attack("")); w.Submit(a, {}); w.Step(true);
    CHECK(w.Find(a)->phase == Phase::Idle && w.Events().empty());
    const float nan = std::nanf(""), inf = std::numeric_limits<float>::infinity();
    w.SetTransform(a, {nan, 0}, {0, inf}); w.SetTransform(a, {0, inf}, {0, 0}); w.Submit(a, Do(CommandKind::Move, {nan, nan})); w.Step(true);
    CHECK(w.Find(a)->position.x == 0.0f && w.Find(a)->position.y == 0.0f && w.Find(a)->facing.x == 1.0f);
    w.SetTransform(a, {0, 0}, {5, 0}); CHECK(w.Find(a)->facing.x == 1.0f);

    // Killed in mid-swing with another press waiting: neither may outlive the fighter.
    w.FindMutable(b)->health = 10; w.FindMutable(a)->def.moves[0].startup = 1;
    w.Submit(a, Attack("move_a")); w.Submit(b, Attack("move_a")); w.Step(true); w.Submit(b, Do(CommandKind::Dodge)); w.Step(true);
    CHECK(Count(w, HitOutcome::Killed) == 1 && w.Events().size() == 1 && w.Events()[0].damage == 10.0f);
    const Fighter& dead = *w.Find(b);
    CHECK(dead.phase == Phase::Dead && dead.health == 0.0f && dead.moveIndex == -1);
    int events = 0;
    for (int i = 0; i < 120; ++i) {
        for (const Command& c : {Attack("move_a"), Do(CommandKind::Dodge), Do(CommandKind::Guard), Do(CommandKind::Move, kRight), Do(CommandKind::ReleaseGuard)}) if ((i + static_cast<int>(c.kind)) % 3 == 0) w.Submit(b, c);
        w.Submit(a, Attack("move_a")); w.Step(true); events += static_cast<int>(w.Events().size());
        CHECK(dead.phase == Phase::Dead && dead.health == 0.0f && dead.position.x == 1.5f && Length(dead.desiredVelocity) == 0.0f);
    }
    CHECK(events == 0 && w.Find(a)->health == 100.0f);
    w.FindMutable(a)->health = 0; w.Submit(a, Attack("move_a")); w.Step(true); CHECK(w.Find(a)->phase == Phase::Dead);     // killed by the engine, e.g. a fall
}

void Stamina() {
    MoveDef m = Swing("move_a", 5, 1, 10); m.staminaCost = 60;
    CombatWorld w; w.Add(Body({m}), Team::Player, {0, 0}, kRight);
    w.Submit(0, Attack("move_a")); Run(w, 6); CHECK(w.Find(0)->stamina == 40.0f);      // no recovery while swinging
    Run(w, 10); CHECK(w.Find(0)->stamina == 45.0f);
    Run(w, 1); w.Submit(0, Attack("move_a")); Run(w, 1); CHECK(w.Find(0)->phase == Phase::Idle);
    Run(w, 40); w.Submit(0, Attack("move_a")); Run(w, 1); CHECK(w.Find(0)->phase == Phase::Startup);
}

}  // namespace

int main() {
    Phases(); InputBuffer(); RecoveryCancels(); DodgeWindows(); GuardAndParry(); GuardRelease(); Brace(); PostureAndStagger();
    Hitstop(); OneHitPerSwing(); Reach(); Projectiles(); EveryAttackHasAnAnswer(); Trades(); InvalidAndDead(); Stamina();
    return Report("combat");
}
