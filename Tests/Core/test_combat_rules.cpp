// The rules that chapter 2 and later add to fighters and their moves: balls that no blade turns, strings that keep their beat, shoves,
// hooks and ropes, a guard behind a shield, the counter stance, lying down and getting up, changing sides, and where to turn a guard.
#include "Shipped.h"
using namespace shipped;

namespace {

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0}, kUp{0, 1};

MoveDef Swing(const char* id, Tick startup, Tick active, Tick recovery, float damage = 10, float posture = 10, Telegraph telegraph = Telegraph::Normal) {
    MoveDef m; m.id = id; m.startup = startup; m.active = active; m.recovery = recovery; m.damage = damage; m.postureDamage = posture; m.telegraph = telegraph; m.hitstop = 0;
    return m;
}
MoveDef Ball(float speed = 60) {
    MoveDef m = Swing("move_ball", 20, 2, 40, 24, 34, Telegraph::Projectile);
    m.projectileSpeed = speed; m.range = 18; m.blockOnly = true; m.blockScale = 1.8f; m.harmsAll = true;
    return m;
}
FighterDef Body(std::vector<MoveDef> moves = {}) {
    FighterDef d; d.id = "body"; d.maxHealth = 1000; d.postureRegenPerSecond = d.staminaRegenPerSecond = 0; d.canBrace = true; d.moves = std::move(moves);
    return d;
}
Command Do(CommandKind kind, Vec2 direction = {}) { return {kind, direction, {}}; }
Command Attack(const std::string& id, Vec2 direction = {}) { return {CommandKind::Attack, direction, id}; }
void Run(CombatWorld& w, int steps) { for (int i = 0; i < steps; ++i) w.Step(true); }
bool Near(float a, float b, float by = 1e-3f) { return std::fabs(a - b) < by; }
int Count(const CombatWorld& w, HitOutcome outcome) { int n = 0; for (const CombatEvent& e : w.Events()) n += e.outcome == outcome; return n; }
int Told(const CombatWorld& w, WorldEventKind kind) { int n = 0; for (const WorldEvent& e : w.WorldEvents()) n += e.kind == kind; return n; }

// Fighter 0 strikes fighter 1 with his first move; fighter 1 raises his guard so many steps before the blow lands (-1 = never).
CombatWorld Struck(const FighterDef& attacker, const FighterDef& target, int guardedFor, float apart = 1.5f) {
    CombatWorld w; w.Add(attacker, Team::Enemy, {0, 0}, kRight); w.Add(target, Team::Player, {apart, 0}, kLeft);
    const int lands = attacker.moves[0].startup;
    CHECK(guardedFor < lands);
    w.Submit(0, Attack(attacker.moves[0].id, kRight));
    for (int i = 0; i <= lands; ++i) {
        if (guardedFor >= 0 && i == lands - guardedFor) w.Submit(1, Do(CommandKind::Guard, kLeft));
        w.Step(true);
    }
    return w;
}

// ---- What a guard makes of a blow ------------------------------------------------------------------------------------------------

void BallsAreOnlyBlocked() {
    // From the first tick of the guard to long after the parry window: always blocked, for 1.8 times the force.
    for (const int guarded : {0, 3, 8, 9, 30}) {
        CombatWorld w; w.Add(Body({Ball()}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {5, 0}, kLeft);
        w.Submit(0, Attack("move_ball", kRight));
        int lands = 0;
        { CombatWorld probe = w; while (probe.Events().empty() && lands < 100) { probe.Step(true); ++lands; } CHECK(lands < 100 && probe.Events()[0].outcome == HitOutcome::Hit); }
        for (int i = 1; i <= lands; ++i) { if (i == std::max(1, lands - guarded)) w.Submit(1, Do(CommandKind::Guard, kLeft)); w.Step(true); }
        CHECK(w.Events().size() == 1 && w.Events()[0].outcome == HitOutcome::Blocked && w.Find(1)->health == 1000);
        CHECK(Near(w.Find(1)->posture, 61.2f) && Near(w.Find(1)->stamina, 38.8f) && w.Find(1)->phase == Phase::Guard && w.Projectiles().empty() && w.Find(0)->posture == 0);
    }
    // The same shot without blockOnly is parried, as an arrow always was.
    MoveDef arrow = Ball(); arrow.blockOnly = false;
    CombatWorld w; w.Add(Body({arrow}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {5, 0}, kLeft);
    w.Submit(0, Attack("move_ball", kRight)); Run(w, 22); w.Submit(1, Do(CommandKind::Guard, kLeft)); int parried = 0; for (int i = 0; i < 8; ++i) { w.Step(true); parried += Count(w, HitOutcome::Parried); }
    CHECK(parried == 1);
    // The second ball in a row breaks a full bar.
    CombatWorld two; two.Add(Body({Ball()}), Team::Enemy, {0, 0}, kRight); two.Add(Body(), Team::Player, {5, 0}, kLeft);
    int broken = 0;
    for (int i = 0; i < 160; ++i) { two.Submit(1, Do(CommandKind::Guard, kLeft)); two.Submit(0, Attack("move_ball", kRight)); two.Step(true); broken += Count(two, HitOutcome::PostureBroken); }
    CHECK(broken == 1);
}

void AVolleyStrikesOnlyThroughItsLanes() {
    MoveDef volley = Ball(); volley.id = "move_volley"; volley.projectileSpeed = 0; volley.lane = true;
    CombatWorld w; w.Add(Body({volley}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {1, 0}, kLeft);
    w.Submit(0, Attack("move_volley", kRight));
    for (int i = 0; i < 70; ++i) { w.Step(true); CHECK(w.Events().empty() && w.Projectiles().empty()); }
    CHECK(w.Find(1)->health == 1000 && w.Find(0)->phase == Phase::Idle);
}

void HeavyBlowsParried() {
    const auto cost = [](const FighterDef& target, Telegraph telegraph) {
        FighterDef attacker = Body({Swing("move_a", 20, 2, 20, 10, 10, telegraph)});
        const CombatWorld w = Struck(attacker, target, 3);
        CHECK(Count(w, HitOutcome::Parried) == 1 && w.Find(0)->phase == Phase::Stagger);
        return w.Find(0)->posture;
    };
    FighterDef hero = ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai));
    CHECK(hero.heavyParry == 1.6f && Near(cost(hero, Telegraph::Normal), 35) && Near(cost(hero, Telegraph::Heavy), 56) && Near(cost(hero, Telegraph::Undodgeable), 35) && Near(cost(hero, Telegraph::Charge), 35));
    hero.heavyParry = 1.0f; CHECK(Near(cost(hero, Telegraph::Heavy), 35));
    CHECK(Near(cost(Body(), Telegraph::Heavy), 10));                                         // nobody else is that strong unless his data says so
    FighterDef attacker = Body({Swing("move_a", 20, 2, 20, 10, 10, Telegraph::Heavy)});
    CombatWorld w; w.Add(attacker, Team::Enemy, {0, 0}, kRight); w.Add(ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai)), Team::Player, {1.5f, 0}, kLeft);
    w.FindMutable(0)->parryTaken = 0.5f; w.Submit(0, Attack("move_a", kRight)); Run(w, 18); w.Submit(1, Do(CommandKind::Guard, kLeft)); Run(w, 3);
    CHECK(Near(w.Find(0)->posture, 28));                                                     // a brain can make its body harder to unsettle
    for (const bool guarded : {false, true}) {
        CombatWorld v; v.Add(Body({Swing("move_a", 5, 1, 5, 10, 20)}), Team::Player, {0, 0}, kRight); FighterDef foe = Body(); foe.parryWindow = 0; v.Add(foe, Team::Enemy, {1.5f, 0}, kLeft); v.FindMutable(1)->postureTaken = 0.25f;
        if (guarded) v.Submit(1, Do(CommandKind::Guard, kLeft)); v.Submit(0, Attack("move_a", kRight)); Run(v, 6); CHECK(v.Find(1)->posture == 5 && (v.Find(1)->health == 1000) == guarded);
    }
}

// ---- Strings that keep their beat -----------------------------------------------------------------------------------------------

FighterDef Duelist() {
    std::vector<MoveDef> moves{Swing("move_1", 34, 3, 6, 10, 18), Swing("move_2", 22, 3, 8, 10, 18), Swing("move_3", 28, 4, 52, 14, 26)};
    for (MoveDef& m : moves) m.hitstop = 5;
    moves[0].unbroken = moves[1].unbroken = true;
    FighterDef d = Body(moves); d.maxPosture = 1000;
    return d;
}
enum class Answer { None, Block, Parry, Dodge };
struct Beat { std::vector<Tick> hits; Phase after = Phase::Idle; float posture = 0; };
Beat PlayString(Answer answer, float maxPosture = 120) {
    FighterDef duelist = Duelist(); duelist.maxPosture = maxPosture;
    FighterDef hero = ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai)); hero.maxHealth = hero.maxPosture = hero.maxStamina = 1.0e5f; hero.staggerTicks = 1; hero.dodgeDistance = 0;
    CombatWorld w; w.Add(duelist, Team::Enemy, {0, 0}, kRight); w.Add(hero, Team::Player, {1.5f, 0}, kLeft);
    Beat beat;
    const Tick due[] = {34, 65, 104};
    int next = 0;
    w.Submit(0, Attack("move_1", kRight));
    for (Tick t = 0; t < 130; ++t) {
        const Fighter& f = *w.Find(0);
        const MoveDef* move = f.moveIndex >= 0 ? &f.def.moves[static_cast<std::size_t>(f.moveIndex)] : nullptr;
        if (next < 2 && move && MayFollow(f, move->recovery)) w.Submit(0, Attack(next++ == 0 ? "move_2" : "move_3", kRight));
        for (const Tick d : due) {
            if (answer == Answer::Block && t == 1) w.Submit(1, Do(CommandKind::Guard, kLeft));
            if (answer == Answer::Parry) { if (t == d - 2) w.Submit(1, Do(CommandKind::Guard, kLeft)); if (t == d + 4) w.Submit(1, Do(CommandKind::ReleaseGuard)); }
            if (answer == Answer::Dodge && t == d - 5) w.Submit(1, Do(CommandKind::Dodge, kUp));
        }
        w.Step(true);
        for (const CombatEvent& e : w.Events()) {
            if (e.attacker != 0) continue;
            beat.hits.push_back(t);
            const HitOutcome want = answer == Answer::None ? HitOutcome::Hit : answer == Answer::Block ? HitOutcome::Blocked : HitOutcome::Parried;
            CHECK(answer == Answer::Dodge ? e.outcome == HitOutcome::Dodged || e.outcome == HitOutcome::PerfectDodge : e.outcome == want);
            if (beat.hits.size() < 3 && answer != Answer::Dodge) CHECK(w.Find(0)->hitstop == 3 && w.Find(1)->hitstop == 3 && (maxPosture < 100 || w.Find(0)->phase == Phase::Active));
        }
        if (t == 106) { beat.after = w.Find(0)->phase; beat.posture = w.Find(0)->posture; }
    }
    return beat;
}
void Strings() {
    const std::vector<Tick> beats{34, 65, 104};
    for (const Answer answer : {Answer::None, Answer::Block, Answer::Parry, Answer::Dodge}) {
        const Beat beat = PlayString(answer);
        CHECK(beat.hits == beats);
        CHECK((beat.after == Phase::Stagger) == (answer == Answer::Parry) && Near(beat.posture, answer == Answer::Parry ? 105.0f : 0.0f));      // only the third parry stops him
    }
    const Beat broken = PlayString(Answer::Parry, 60);                                       // the second breaks his posture, and that ends the string
    CHECK(broken.hits.size() == 2 && broken.after == Phase::Broken);
    // What a string owes is forgotten with the next move: an ordinary one recovers in full.
    FighterDef d = Duelist(); d.moves.push_back(Swing("move_plain", 5, 2, 30));
    CombatWorld w; w.Add(d, Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {1.5f, 0}, kLeft);
    w.Submit(0, Attack("move_1", kRight)); while (w.Find(0)->phase != Phase::Idle || w.Now() < 5) w.Step(true);
    w.SetTransform(1, {20, 0}, kLeft); w.Submit(0, Attack("move_plain", kRight)); int ticks = 0; do { w.Step(true); ++ticks; } while (w.Find(0)->phase != Phase::Idle);
    CHECK(ticks == 5 + 2 + 30 + 1 && w.Find(0)->owed == 0);
}

// He who strikes the attacker freezes him as well, and those ticks count from the first tick of the recovery on: they can carry him past its end at once.
// The four cuts of Genkei from the design, against the real samurai who cuts in at every moment. As long as nothing stops him, all four of them come.
struct CutInto { int landed = 0, broken = 0, late = 0; };
CutInto PlayCutInto(const std::vector<const char*>& cuts, bool atLeast) {
    std::vector<MoveDef> moves{Swing("move_1", 36, 4, 10, 12, 20), Swing("move_2", 22, 4, 8, 12, 20), Swing("move_3", 18, 4, 8, 12, 20), Swing("move_4", 24, 4, 80, 12, 20)};
    for (MoveDef& m : moves) { m.hitstop = 5; m.range = 2.2f; m.arcDegrees = 90; m.unbroken = true; }
    FighterDef genkei = Body(moves); genkei.maxPosture = 260; genkei.staggerTicks = 18;
    FighterDef hero = ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai)); hero.maxHealth = hero.maxPosture = hero.maxStamina = 1.0e5f;
    CutInto all;
    for (int at = 0; at < 100; ++at) {
        CombatWorld w; w.Add(genkei, Team::Enemy, {0, 0}, kRight); w.Add(hero, Team::Player, {1.6f, 0}, kLeft);
        std::size_t begun = 1, cut = 0; bool hit = false, stopped = false; std::vector<Tick> fell;
        w.Submit(0, Attack("move_1", kRight));
        for (int t = 0; t < 190; ++t) {
            const Fighter& f = *w.Find(0); const MoveDef* move = f.moveIndex >= 0 ? &f.def.moves[static_cast<std::size_t>(f.moveIndex)] : nullptr;
            const bool now = move && (atLeast ? MayFollow(f, move->recovery) : f.phase == Phase::Recovery && f.hitstop == 0 && RecoveryTick(f) + 1 == move->recovery);
            if (now && begun < 4) w.Submit(0, Attack(moves[begun].id, kRight));
            if (cut < cuts.size() && t >= at) { w.Submit(1, Attack(cuts[cut], kLeft)); }
            const int swing = w.Find(1)->action.swing;
            w.Step(false);
            cut += w.Find(1)->action.swing != swing;
            if (f.phase == Phase::Startup && f.phaseTick == 0 && f.hitstop == 0 && f.moveIndex == static_cast<int>(begun)) ++begun;
            for (const CombatEvent& e : w.Events()) { hit = hit || (e.attacker == 1 && e.outcome != HitOutcome::Dodged); if (e.attacker == 0) fell.push_back(t); }
            stopped = stopped || f.phase == Phase::Stagger || f.phase == Phase::Broken || f.phase == Phase::Dead;
        }
        if (!hit || stopped) continue;
        const std::vector<Tick> beats{36, 72, 102, 138};
        ++all.landed; all.broken += begun < 4; all.late += begun == 4 && fell != beats;
    }
    return all;
}
void StringsCutInto() {
    const char *thrust = "move_player_katana_thrust", *light = "move_player_katana_1";
    for (const std::vector<const char*>& cuts : {std::vector<const char*>{thrust}, {light, light}, {light}}) {
        const CutInto exact = PlayCutInto(cuts, false), good = PlayCutInto(cuts, true);
        std::printf("a string cut into %d times: %d broke off on the very tick, %d from that tick on, %d of those had a late blow\n", good.landed, exact.broken, good.broken, good.late);
        CHECK(good.landed > 30 && good.landed == exact.landed && exact.broken > 0 && good.broken == 0);
    }
    // Whom nobody owes anything is asked once: a string that he has let drop stays dropped. That is how chapter 1 has it.
    FighterDef d = Duelist(); d.moves[0].unbroken = false; d.moves[0].recovery = 20; d.moves[0].cancelFrom = 8; d.moves[0].next = "move_2";
    for (const Tick frozen : {0, 5}) {                                                         // frozen on that very tick he is asked when he can move again
        CombatWorld w; w.Add(d, Team::Enemy, {0, 0}, kRight); w.Submit(0, Attack("move_1", kRight));
        int asked = 0; for (int t = 1; t < 80; ++t) { w.Step(true); if (t == 34 + 3 + 8) w.FindMutable(0)->hitstop = frozen; if (MayFollow(*w.Find(0), 8)) { ++asked; CHECK(t == 34 + 3 + 8 + frozen && w.Find(0)->phaseTick == 7); } } CHECK(asked == 1);
    }
}
// So many ticks he stands still in the startup, during the blow, or in the recovery. The blow itself comes so much later when it had not fallen yet; the
// next one is late only by what no longer fits into the rest of his recovery, of which one tick always remains.
void WhatARecoveryTakes() {
    for (const Tick recovery : {6, 10}) for (const Tick when : {20, 35, 38, 41}) for (Tick frozen = 0; frozen < 16; ++frozen) {
        FighterDef d = Duelist(); d.moves[0].recovery = recovery;
        CombatWorld w; w.Add(d, Team::Enemy, {0, 0}, kRight); w.Submit(0, Attack("move_1", kRight));
        std::vector<Tick> strikes;
        for (Tick t = 0; t < 120 && strikes.size() < 2; ++t) {
            if (t == when) w.FindMutable(0)->hitstop = frozen;
            const Fighter& f = *w.Find(0);
            if (f.moveIndex == 0 && MayFollow(f, recovery)) w.Submit(0, Attack("move_2", kRight));
            const Phase before = f.phase;
            w.Step(true);
            if (f.phase == Phase::Active && before != Phase::Active) strikes.push_back(t);
        }
        const Tick room = recovery - 1 - std::max(0, when - 38);                     // in tick 38 its recovery begins
        CHECK(strikes.size() == 2 && strikes[0] == 34 + (when == 20 ? frozen : 0) && strikes[1] == 34 + 3 + recovery + 22 + std::max(0, frozen - room));
    }
}

// ---- Whom a blow meets and where it sends him --------------------------------------------------------------------------------------

void FriendsAreHitToo() {
    MoveDef wide = Swing("move_wide", 5, 2, 5); wide.arcDegrees = 360;
    for (const bool all : {false, true}) {
        wide.harmsAll = all;
        CombatWorld w; w.Add(Body({wide}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Enemy, {-1.5f, 0}, kRight); w.Add(Body(), Team::Player, {1.5f, 0}, kLeft);
        w.Submit(0, Attack("move_wide", kRight)); Run(w, 12);
        CHECK(w.Find(0)->health == 1000 && w.Find(1)->health == (all ? 990 : 1000) && w.Find(2)->health == 990);
    }
    // The ball stops at the first body in its line, whoever it is; nobody behind him feels it.
    CombatWorld w; w.Add(Body({Ball()}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {9, 0}, kLeft); w.Add(Body(), Team::Enemy, {5, 0.3f}, kRight);
    w.Submit(0, Attack("move_ball", kRight)); Run(w, 60);
    CHECK(w.Find(2)->health == 976 && w.Find(1)->health == 1000 && w.Projectiles().empty());
    w.FindMutable(2)->out = true; w.Submit(0, Attack("move_ball", kRight)); Run(w, 60);          // whoever has left stops nothing
    CHECK(w.Find(2)->health == 976 && w.Find(1)->health == 976);
}

void InnerRadius() {
    MoveDef sweep = Swing("move_sweep", 5, 2, 5, 14, 30, Telegraph::Undodgeable); sweep.range = 3.4f; sweep.arcDegrees = 240; sweep.innerRadius = 1.5f;
    for (const float apart : {0.9f, 1.49f, 1.51f, 3.7f, 3.9f}) {
        CombatWorld w; w.Add(Body({sweep}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {apart, 0}, kLeft);
        w.Submit(0, Attack("move_sweep", kRight)); Run(w, 5); Run(w, 1);
        CHECK((w.Find(1)->health < 1000) == (apart > 1.5f && apart < 3.8f) && SwingReaches(*w.Find(0), {apart, 0}, 0.4f) == (apart > 1.5f && apart < 3.8f));
    }
}

void Shoves() {
    MoveDef press = Swing("move_press", 12, 2, 40, 12, 20, Telegraph::Heavy); press.push = 2; press.hitstop = 6;
    for (const int guarded : {-1, 11, 3}) {                                                     // hit, blocked, parried
        CombatWorld w = Struck(Body({press}), Body(), guarded);
        const HitOutcome outcome = guarded < 0 ? HitOutcome::Hit : guarded == 11 ? HitOutcome::Blocked : HitOutcome::Parried;
        CHECK(w.Events()[0].outcome == outcome && w.Find(1)->hitstop == 6);
        Run(w, 6); CHECK(w.Find(1)->position.x == 1.5f);                                        // he stands still for as long as the hitstop lasts
        w.Step(true); CHECK((w.Find(1)->position.x > 1.6f) == (outcome != HitOutcome::Parried));
        Run(w, 40); CHECK(Near(w.Find(1)->position.x, outcome == HitOutcome::Parried ? 1.5f : 3.5f) && Near(w.Find(1)->position.y, 0) && w.Find(1)->pushTicks == 0);
        CHECK(w.Find(0)->position.x == 0);
    }
    {   // Inside the engine the way is a velocity and nothing else, so that a wall can stop it.
        CombatWorld w = Struck(Body({press}), Body(), -1); Run(w, 6);
        float way = 0; for (int i = 0; i < 40; ++i) { const Vec2 was = w.Find(1)->position; w.Step(false); way += w.Find(1)->desiredVelocity.x * kFixedDt; CHECK(w.Find(1)->position.x == was.x); }
        CHECK(Near(way, 2));
    }
    {   // A dodge takes him out of it.
        MoveDef light = press; light.postureDamage = 5;
        CombatWorld w = Struck(Body({light}), Body(), -1); Run(w, 7); w.Submit(1, Do(CommandKind::Dodge, kUp)); Run(w, 40);
        CHECK(Near(w.Find(1)->position.y, 3.6f) && w.Find(1)->position.x < 2);
    }
    {   // Dodged is dodged.
        MoveDef dodged = press; dodged.telegraph = Telegraph::Unparryable;
        CombatWorld w; w.Add(Body({dodged}), Team::Enemy, {0, 0}, kRight); FighterDef light = Body(); light.dodgeDistance = 0; w.Add(light, Team::Player, {1.5f, 0}, kLeft);
        w.Submit(0, Attack("move_press", kRight)); Run(w, 6); w.Submit(1, Do(CommandKind::Dodge, kUp)); Run(w, 50); CHECK(w.Find(1)->health == 1000 && w.Find(1)->position.x == 1.5f);
    }
    struct Rooted final : CombatHooks {                                                         // whoever cannot be interrupted is not moved either
        void OnStart(CombatWorld&, const Fighter&, Action&) override {}
        void OnContact(CombatWorld&, Contact& c) override { c.canStagger = false; }
        void AfterStep(CombatWorld&, const std::vector<Contact>&) override {}
    } rooted;
    MoveDef both = press; both.hold = 90;
    CombatWorld w; w.SetHooks(&rooted); w.Add(Body({both}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {1.5f, 0}, kLeft); w.Submit(0, Attack("move_press", kRight)); Run(w, 60);
    CHECK(w.Find(1)->health == 988 && w.Find(1)->position.x == 1.5f && w.Find(1)->phase == Phase::Idle);
}

// ---- Hooks and ropes ---------------------------------------------------------------------------------------------------------------

MoveDef Hook() { MoveDef m = Swing("move_hook", 10, 2, 20, 6, 10, Telegraph::Unparryable); m.hold = 90; return m; }
MoveDef Rope() { MoveDef m = Swing("move_rope", 10, 2, 20, 0, 8, Telegraph::Projectile); m.slow = 120; m.projectileSpeed = 14; m.range = 7; return m; }
int HeldFor(CombatWorld& w, int most = 400) { int n = 0; while (n < most && w.Find(1)->phase == Phase::Held) { w.Step(true); ++n; } return n; }

void Hooks() {
    FighterDef hero = Body(); hero.staminaRegenPerSecond = 30;
    const FighterDef catcher = Body({Hook(), Swing("move_poke", 10, 2, 10, 5, 20)});
    {   // Ninety ticks, in which stamina comes back and nothing else can be done; a guard is no answer.
        CombatWorld w = Struck(catcher, hero, 5);
        const Fighter& f = *w.Find(1);
        CHECK(Count(w, HitOutcome::Hit) == 1 && f.phase == Phase::Held && f.heldBy == 0 && f.health == 994);
        w.FindMutable(1)->stamina = 10; w.Submit(1, Do(CommandKind::Move, kUp)); w.Submit(1, Do(CommandKind::Guard, kLeft)); CHECK(HeldFor(w) == 90 && Near(f.stamina, 55, 1) && f.position.y == 0 && f.phase == Phase::Idle);
        // For ninety ticks after it neither a hook nor a stagger takes, but the blows still hurt.
        CHECK(f.holdImmune == 90 && f.staggerImmune >= 90);
        int caught = 0, held = 0;
        for (int i = 0; i < 90 && !caught; ++i) { w.Submit(0, Attack("move_hook", kRight)); w.Step(true); caught = f.phase != Phase::Idle ? i + 1 : 0; held += Count(w, HitOutcome::Hit); }
        CHECK(caught == 0 && held >= 2);
        for (int i = 0; i < 60 && !caught; ++i) { w.Submit(0, Attack("move_hook", kRight)); w.Step(true); caught = f.phase == Phase::Held; }
        CHECK(caught == 1);
    }
    {   // One press of the dodge tears him loose after thirty ticks and costs what a dodge costs. Pressing on does nothing more.
        CombatWorld w = Struck(catcher, hero, -1); w.FindMutable(1)->def.staminaRegenPerSecond = 0; Run(w, 5);
        w.Submit(1, Do(CommandKind::Dodge, kUp)); w.Step(true); CHECK(w.Find(1)->phase == Phase::Held && w.Find(1)->stamina == 78.0f);
        for (int i = 0; i < 10; ++i) { w.Submit(1, Do(CommandKind::Dodge, kUp)); w.Step(true); }
        CHECK(w.Find(1)->stamina == 78.0f && w.Find(1)->phase == Phase::Held); Run(w, 13); CHECK(w.Find(1)->phase == Phase::Held); w.Step(true); CHECK(w.Find(1)->phase == Phase::Idle);
        // Late, it frees him at once; without the stamina it does nothing.
        CombatWorld late = Struck(catcher, hero, -1); Run(late, 50); late.Submit(1, Do(CommandKind::Dodge, kUp)); Run(late, 2); CHECK(late.Find(1)->phase == Phase::Idle);
        CombatWorld tired = Struck(catcher, Body(), -1); tired.FindMutable(1)->stamina = 21.9f; tired.Submit(1, Do(CommandKind::Dodge, kUp)); CHECK(HeldFor(tired) == 90 && tired.Find(1)->stamina == 21.9f);
    }
    {   // A blow of anybody else frees him and does not stagger him, a blow of the holder does not free him.
        CombatWorld w = Struck(catcher, hero, -1); w.Add(catcher, Team::Enemy, {1.5f, 1.5f}, {0, -1}); w.Submit(2, Attack("move_poke", {0, -1})); Run(w, 11);
        CHECK(Count(w, HitOutcome::Hit) == 1 && w.Find(1)->phase == Phase::Idle && w.Find(1)->holdImmune > 0);
        CombatWorld own = Struck(catcher, hero, -1); CHECK(own.Inflict(0, 1, 5, 20, "test") == HitOutcome::Hit && own.Find(1)->phase == Phase::Held);
        CHECK(own.Inflict(0, 1, 5, 500, "test") == HitOutcome::PostureBroken && own.Find(1)->phase == Phase::Broken);
    }
    for (int how = 0; how < 6; ++how) {                                                          // the end of the holder is the end of the hold
        CombatWorld w = Struck(catcher, hero, -1); Run(w, 3); CHECK(w.Find(1)->phase == Phase::Held);
        if (how == 0) w.Inflict(1, 0, 5000, 0, "test"); else if (how == 1) w.Inflict(1, 0, 1, 0, "test", 20); else if (how == 2) w.Break(1, 0, 50, "test");
        else if (how == 3) w.FindMutable(0)->out = true; else if (how == 4) w.SetTeam(0, Team::Player); else w.SetTeam(1, Team::Enemy);
        w.Step(true); CHECK(w.Find(1)->phase == Phase::Idle && w.Find(1)->heldBy == kNoFighter);
    }
    {   // The armour of a heavy blow is no help against it: he cannot trade with the fork.
        CombatWorld w; w.Add(catcher, Team::Enemy, {0, 0}, kRight); w.Add(Body({Swing("move_heavy", 30, 3, 20, 10, 10, Telegraph::Heavy)}), Team::Player, {1.5f, 0}, kLeft);
        w.Submit(1, Attack("move_heavy", kLeft)); w.Submit(0, Attack("move_hook", kRight)); Run(w, 60); CHECK(w.Find(1)->phase == Phase::Held && w.Find(0)->health == 1000);
    }
    // On one and the same tick with the blow of somebody else, a hook, a rope or a ball: who has the lower id must not decide anything.
    for (const bool second : {false, true}) for (const float posture : {0.0f, 20.0f}) {
        CombatWorld w; const Vec2 at[] = {{0, 0}, {1.5f, 1.5f}}, facing[] = {kRight, {0, -1}};
        const FighterDef puncher = Body({Swing("move_poke", 10, 2, 10, 5, posture)});
        w.Add(second ? puncher : catcher, Team::Enemy, at[second], facing[second]); w.Add(hero, Team::Player, {1.5f, 0}, kLeft); w.Add(second ? catcher : puncher, Team::Enemy, at[!second], facing[!second]);
        const FighterId hook = second ? 2 : 0; w.Submit(hook, Attack("move_hook", facing[0])); w.Submit(2 - hook, Attack("move_poke", facing[1])); Run(w, 11);
        CHECK(Count(w, HitOutcome::Hit) == 2 && w.Find(1)->phase == Phase::Held && w.Find(1)->heldBy == hook && w.Find(1)->holdImmune == 0 && w.Find(1)->health == 989); Run(w, 5); CHECK(w.Find(1)->phase == Phase::Held && HeldFor(w) == 85);
    }
    for (const Tick later : {0, 1}) {                                                              // one tick later it does free him
        CombatWorld w; w.Add(catcher, Team::Enemy, {0, 0}, kRight); w.Add(hero, Team::Player, {1.5f, 0}, kLeft); w.Add(Body({Swing("move_poke", 10 + later, 2, 10, 5, 20)}), Team::Enemy, {1.5f, 1.5f}, {0, -1});
        w.Submit(0, Attack("move_hook", kRight)); w.Submit(2, Attack("move_poke", {0, -1})); Run(w, 12); CHECK(w.Find(1)->health == 989 && (w.Find(1)->phase == Phase::Held) == (later == 0));
    }
    {   // Two hooks do not undo each other, and the first of them has him; a hook goes before a rope.
        CombatWorld w = Struck(catcher, hero, -1); CHECK(w.Find(1)->heldBy == 0);
        CombatWorld two; two.Add(catcher, Team::Enemy, {0, 0}, kRight); two.Add(hero, Team::Player, {1.5f, 0}, kLeft); two.Add(catcher, Team::Enemy, {1.5f, 1.5f}, {0, -1});
        two.Submit(0, Attack("move_hook", kRight)); two.Submit(2, Attack("move_hook", {0, -1})); Run(two, 11);
        CHECK(Count(two, HitOutcome::Hit) == 2 && two.Find(1)->phase == Phase::Held && two.Find(1)->heldBy == 0 && two.Find(1)->health == 988 && HeldFor(two) == 90);
        MoveDef lash = Hook(); lash.id = "move_lash"; lash.hold = 0; lash.slow = 120;
        for (const bool second : {false, true}) {
            CombatWorld both; both.Add(Body({second ? lash : Hook()}), Team::Enemy, {0, 0}, kRight); both.Add(hero, Team::Player, {1.5f, 0}, kLeft); both.Add(Body({second ? Hook() : lash}), Team::Enemy, {1.5f, 1.5f}, {0, -1});
            both.Submit(0, Attack(second ? "move_lash" : "move_hook", kRight)); both.Submit(2, Attack(second ? "move_hook" : "move_lash", {0, -1})); Run(both, 11);
            CHECK(both.Find(1)->phase == Phase::Held && both.Find(1)->heldBy == (second ? 2 : 0) && both.Find(1)->slowTicks == 0);
        }
    }
    {   // A hook that runs into a braced spear holds nobody, though it is he who comes with it that is hit.
        MoveDef rush = Hook(); rush.telegraph = Telegraph::Charge; CombatWorld w; w.Add(Body({rush}), Team::Enemy, {0, 0}, kRight); w.Add(hero, Team::Player, {1.5f, 0}, kLeft);
        w.Submit(1, Do(CommandKind::Brace, kLeft)); Run(w, 10); w.Submit(0, Attack("move_hook", kRight)); Run(w, 11); CHECK(Count(w, HitOutcome::Braced) == 1 && w.Find(0)->phase == Phase::Stagger && w.Find(1)->phase == Phase::Brace);
    }
    {   // Whoever was held already is freed by a blow, also when a third man's hook comes on that very tick.
        CombatWorld w = Struck(catcher, hero, -1); w.Add(catcher, Team::Enemy, {1.5f, 1.5f}, {0, -1}); w.Submit(2, Attack("move_hook", {0, -1})); Run(w, 11);
        CHECK(Count(w, HitOutcome::Hit) == 1 && w.Find(1)->phase == Phase::Idle && w.Find(1)->holdImmune == 90);
    }
    {   // Death and a broken posture go before a hook.
        FighterDef weak = Body(); weak.maxHealth = 6; CHECK(Struck(catcher, weak, -1).Find(1)->phase == Phase::Dead);
        FighterDef shaky = Body(); shaky.maxPosture = 10; CHECK(Struck(catcher, shaky, -1).Find(1)->phase == Phase::Broken);
    }
}

void Ropes() {
    FighterDef hero = Body({Swing("move_cut", 5, 2, 5)}); hero.dodgeCost = 0;
    const auto roped = [&](bool guard = false) {
        CombatWorld w; w.Add(Body({Rope(), Hook()}), Team::Enemy, {0, 0}, kRight); w.Add(hero, Team::Player, {4, 0}, kLeft); w.Submit(0, Attack("move_rope", kRight));
        for (int i = 0; i < 60 && w.Events().empty(); ++i) { if (guard) w.Submit(1, Do(CommandKind::Guard, kLeft)); w.Step(true); }
        return w;
    };
    CombatWorld w = roped();
    const Fighter& f = *w.Find(1);
    CHECK(Count(w, HitOutcome::Hit) == 1 && f.phase == Phase::Idle && f.slowTicks == 120);
    int slow = 0, dodged = 0;
    for (; slow < 300 && f.slowTicks > 0; ++slow) {
        w.Submit(1, Do(CommandKind::Move, kUp)); w.Submit(1, Do(CommandKind::Dodge, kUp)); w.Step(true); dodged += f.phase == Phase::Dodge && f.slowTicks > 0;
        if (f.slowTicks > 0) CHECK(Near(Length(f.desiredVelocity), f.def.moveSpeed * 0.6f));
    }
    CHECK(slow == 120 && dodged == 0 && f.holdImmune == 90); w.Submit(1, Do(CommandKind::Dodge, kUp)); w.Step(true); CHECK(f.phase == Phase::Dodge);
    CombatWorld cut = roped(); cut.Submit(1, Attack("move_cut", kLeft)); cut.Step(true); CHECK(cut.Find(1)->slowTicks == 0 && cut.Find(1)->phase == Phase::Startup && cut.Find(1)->holdImmune == 90);
    // While the rope is on no dodge can start, so one that waits is in nobody's way: neither of a cut that comes after it nor of one that waits already.
    const auto starts = [&](int dodgeEvery, int cutEvery) {
        CombatWorld v = roped(); int n = 0;
        while (n < 200 && v.Find(1)->slowTicks > 0) { if (n % dodgeEvery == 0) v.Submit(1, Do(CommandKind::Dodge, kUp)); if (n % cutEvery == 1) v.Submit(1, Attack("move_cut", kLeft)); v.Step(true); ++n; }
        CHECK(v.Find(1)->phase == Phase::Startup); return n;
    };
    CHECK(starts(1000, 1000) == 2 && starts(8, 10) == 2 && starts(12, 10) == 2 && starts(1, 10) == 2);
    CombatWorld busy = roped(); busy.Submit(0, Attack("move_rope", kRight)); busy.FindMutable(1)->hitstop = 6; busy.Submit(1, Attack("move_cut", kLeft)); busy.Submit(1, Do(CommandKind::Dodge, kUp)); Run(busy, 7);
    CHECK(busy.Find(1)->phase == Phase::Startup && busy.Find(1)->slowTicks == 0);
    CombatWorld guards = roped(); guards.FindMutable(1)->hitstop = 6; guards.Submit(1, Do(CommandKind::Guard, kLeft)); guards.Submit(1, Do(CommandKind::Dodge, kUp)); Run(guards, 7); CHECK(guards.Find(1)->phase == Phase::Guard);
    // A dodge that is pressed in the last ticks of the rope still starts when it is off, and without a rope an escape goes before a cut as ever.
    CombatWorld late = roped(); Run(late, 116); late.Submit(1, Do(CommandKind::Dodge, kUp)); Run(late, 4); CHECK(late.Find(1)->phase == Phase::Dodge && late.Find(1)->slowTicks == 0);
    CombatWorld loose; loose.Add(hero, Team::Player, {0, 0}, kLeft); loose.FindMutable(0)->hitstop = 3; loose.Submit(0, Attack("move_cut", kLeft)); loose.Submit(0, Do(CommandKind::Dodge, kUp)); loose.Submit(0, Attack("move_cut", kLeft)); Run(loose, 4); CHECK(loose.Find(0)->phase == Phase::Dodge);
    CombatWorld held = roped(true); CHECK(held.Find(1)->slowTicks == 0 && Count(held, HitOutcome::Hit) == 0);
    CombatWorld second = roped(); second.SetTransform(1, {1.5f, 0}, kLeft); second.Submit(0, Attack("move_hook", kRight)); Run(second, 60);      // neither while the rope is on
    CHECK(second.Find(1)->health == 994 && second.Find(1)->phase != Phase::Held);
}

// ---- Behind a shield --------------------------------------------------------------------------------------------------------------

FighterDef Bearer() {
    MoveDef press = Swing("move_press", 44, 24, 40, 12, 40, Telegraph::Heavy), jab = Swing("move_jab", 30, 4, 32, 8, 14); press.keepsGuard = jab.keepsGuard = true; press.guardOpen = 24; press.range = jab.range = 0.1f;
    FighterDef d = Body({press, jab}); d.id = "enemy_shield"; d.maxPosture = d.maxStamina = 130; d.guardPostureScale = 0.3f; d.guardFullFrom = 30; d.cover = {0.7f, 6}; d.parryWindow = 0;
    d.postureRegenPerSecond = 16; d.staminaRegenPerSecond = 20;
    return d;
}
void Shields() {
    // Light blows count for three tenths, heavy ones in full, and nothing comes back behind the shield.
    for (const float posture : {13.0f, 46.0f}) {
        CombatWorld w; w.Add(Body({Swing("move_a", 5, 1, 5, 10, posture)}), Team::Player, {0, 0}, kRight); w.Add(Bearer(), Team::Enemy, {1.6f, 0}, kLeft);
        int blows = 0;
        for (int i = 0; i < 1000 && w.Find(1)->phase != Phase::Broken; ++i) { w.Submit(1, Do(CommandKind::Guard, kLeft)); if (i > 2) w.Submit(0, Attack("move_a", kRight)); w.Step(true); blows += static_cast<int>(w.Events().size()); }
        CHECK(blows == (posture < 30 ? 34 : 3) && w.Find(1)->health == 1000);
    }
    // How fast he walks behind it is his own: four tenths of his pace unless the data says otherwise. Nothing else about the walk changes.
    for (const float share : {0.4f, 1.0f, 0.0f}) {
        FighterDef d = Bearer(); d.moveSpeed = 2.2f; if (share != 0.4f) d.guardMoveScale = share;
        CombatWorld w; w.Add(d, Team::Enemy, {0, 0}, kRight);
        w.Submit(0, Do(CommandKind::Guard, kRight)); Run(w, 2); w.Submit(0, Do(CommandKind::Move, kUp)); Run(w, 1);
        CHECK(w.Find(0)->phase == Phase::Guard && Near(Length(w.Find(0)->desiredVelocity), 2.2f * share) && Near(w.Find(0)->facing.x, 1.0f));
    }
    CombatWorld strolls; { FighterDef d = Bearer(); d.moveSpeed = 2.2f; strolls.Add(d, Team::Enemy, {0, 0}, kRight); } strolls.Submit(0, Do(CommandKind::Move, kUp)); Run(strolls, 1); CHECK(Near(Length(strolls.Find(0)->desiredVelocity), 2.2f));
    // Nor does anything come back in a move that keeps it up, until the recovery opens it.
    CombatWorld tired; tired.Add(Bearer(), Team::Enemy, {0, 0}, kRight); tired.FindMutable(0)->stamina = 50; tired.FindMutable(0)->posture = 60; tired.Submit(0, Attack("move_jab", kRight)); Run(tired, 30 + 4 + 32);
    CHECK(tired.Find(0)->phase == Phase::Recovery && tired.Find(0)->stamina == 50 && tired.Find(0)->posture == 60); Run(tired, 1); CHECK(tired.Find(0)->stamina > 50 && tired.Find(0)->posture < 60);
    // The shield stays up for the whole of a move but for the first ticks of its recovery; from behind it never helps.
    for (const char* id : {"move_press", "move_jab"}) {
        const bool press = id[5] == 'p';
        CombatWorld w; w.Add(Bearer(), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {9, 0}, kLeft); w.Submit(0, Attack(id, kRight));
        const int whole = press ? 44 + 24 + 40 : 30 + 4 + 32, open = press ? 44 + 24 : -1;
        MoveDef poke = Swing("move_poke", 0, 1, 1, 1, 1);
        for (int i = 0; i < whole; ++i) {
            w.Step(true);
            for (const bool behind : {false, true}) {
                CombatWorld probe = w; probe.Add(Body({poke}), Team::Player, {behind ? -1.5f : 1.5f, 0}, behind ? kRight : kLeft);
                probe.Submit(2, Attack("move_poke", behind ? kRight : kLeft)); probe.Step(true);
                const bool up = !behind && !(open >= 0 && i + 1 >= open && i + 1 < open + 24) && i + 1 < whole;
                CHECK(probe.Events().size() == 1 && (probe.Events()[0].outcome == HitOutcome::Blocked) == up);
            }
        }
    }
    // Worn through by six balls it is gone, and his arms alone stop nothing.
    MoveDef shot = Ball(); shot.damage = 1; shot.postureDamage = 0; shot.startup = 2; shot.recovery = 2;
    CombatWorld w; w.Add(Body({shot, Swing("move_a", 5, 1, 5)}), Team::Player, {0, 0}, kRight); w.Add(Bearer(), Team::Enemy, {5, 0}, kLeft);
    int balls = 0, broken = 0;
    for (int i = 0; i < 400 && !broken; ++i) { w.Submit(1, Do(CommandKind::Guard, kLeft)); w.Submit(0, Attack("move_ball", kRight)); w.Step(true); balls += Told(w, WorldEventKind::PropHit); broken += Told(w, WorldEventKind::PropBroken); CHECK(w.Find(1)->health == 1000); }
    CHECK(balls == 6 && broken == 1 && w.Props().empty() && w.Find(1)->coverHits == 0 && w.Find(1)->phase == Phase::Guard);
    w.SetTransform(1, {1.5f, 0}, kLeft); Run(w, 30); const float health = w.Find(1)->health; w.Submit(0, Attack("move_a", kRight)); w.Submit(1, Do(CommandKind::Guard, kLeft)); Run(w, 6); CHECK(w.Find(1)->health < health);
}

// ---- The counter stance ---------------------------------------------------------------------------------------------------------------

void Counters() {
    FighterDef stance = Body(); stance.counter = {12, 20, 30, 60};
    const auto met = [&](int bracedFor, float degrees, Tick startup, Telegraph telegraph = Telegraph::Normal, float speed = 0) {
        MoveDef cut = Swing("move_a", startup, 2, 20, 10, 10, telegraph); cut.projectileSpeed = speed;
        CombatWorld w; const float angle = degrees * 0.0174533f; w.Add(Body({cut}), Team::Player, Vec2{std::cos(angle), std::sin(angle)} * 1.5f, {-std::cos(angle), -std::sin(angle)});
        w.Add(stance, Team::Enemy, {0, 0}, kRight);
        w.Submit(1, Do(CommandKind::Brace, kRight)); Run(w, bracedFor - startup); w.Submit(0, Attack("move_a", w.Find(0)->facing)); Run(w, startup + 1);
        for (int i = 0; i < 5 && w.Events().empty(); ++i) w.Step(true);
        return w;
    };
    CombatWorld w = met(30, 0, 10);
    CHECK(Count(w, HitOutcome::Braced) == 1 && w.Find(1)->health == 1000 && w.Find(0)->health == 980 && w.Find(0)->posture == 30 && w.Find(0)->phase == Phase::Stagger);
    CHECK(Count(met(30, 55, 10), HitOutcome::Braced) == 1 && Count(met(30, 65, 10), HitOutcome::Hit) == 1 && Count(met(30, 180, 10), HitOutcome::Hit) == 1);
    CHECK(Count(met(12, 0, 5), HitOutcome::Hit) == 1 && Count(met(13, 0, 5), HitOutcome::Braced) == 1);      // from its twelfth tick
    CHECK(Count(met(30, 0, 10, Telegraph::Unparryable), HitOutcome::Braced) == 1 && Count(met(30, 0, 10, Telegraph::Projectile, 30), HitOutcome::Hit) == 1);
    // A swing that was under way before he took the stance goes through, however long the stance has stood when it lands.
    CombatWorld old; old.Add(Body({Swing("move_a", 40, 2, 20)}), Team::Player, {1.5f, 0}, kLeft); old.Add(stance, Team::Enemy, {0, 0}, kRight);
    old.Submit(0, Attack("move_a", kLeft)); Run(old, 5); old.Submit(1, Do(CommandKind::Brace, kRight)); Run(old, 36); CHECK(Count(old, HitOutcome::Hit) == 1 && old.Find(0)->health == 1000 && old.Find(1)->health == 990);
    FighterDef plain = stance; plain.counter = {}; stance = plain; CHECK(Count(met(30, 0, 10), HitOutcome::Hit) == 1);            // nobody else has one
}

// ---- Lying down, standing up, leaving, changing sides ---------------------------------------------------------------------------------------

void LyingDown() {
    MoveDef cut = Swing("move_a", 5, 1, 5, 50, 0); cut.arcDegrees = 360;
    FighterDef monk = Body({cut}); monk.maxHealth = 40; monk.downTicks = 300;
    const auto felled = [&](bool undying) {
        CombatWorld w; w.Add(Body({cut}), Team::Player, {0, 0}, kRight); w.Add(monk, Team::Enemy, {1.5f, 0}, kLeft); w.FindMutable(1)->undying = undying;
        w.Submit(0, Attack("move_a", kRight)); Run(w, 6); CHECK(Count(w, HitOutcome::Killed) == 1 && Told(w, WorldEventKind::WentDown) == 1 && w.Find(1)->phase == Phase::Down && w.Find(1)->health == 0 && !InFight(*w.Find(1)));
        return w;
    };
    CombatWorld w = felled(false);
    int events = 0; w.Submit(1, Attack("move_a", kLeft)); for (int i = 0; i < 299; ++i) { w.Submit(0, Attack("move_a", kRight)); w.Step(true); events += static_cast<int>(w.Events().size() + w.WorldEvents().size()); CHECK(w.Find(1)->phase == Phase::Down); }
    CHECK(events == 0 && w.Inflict(0, 1, 5, 5, "test") == HitOutcome::Miss); w.Step(true); CHECK(w.Find(1)->phase == Phase::Dead && w.Events().empty());
    w.Raise(1, 0.4f); w.Step(true); CHECK(w.Find(1)->phase == Phase::Dead);                      // too late
    CombatWorld up = felled(false); Run(up, 100); up.Raise(1, 0); CHECK(up.Find(1)->phase == Phase::Down); up.Raise(1, 0.4f); up.Step(true);
    CHECK(up.Find(1)->phase == Phase::Idle && up.Find(1)->health == 16 && Told(up, WorldEventKind::Raised) == 1 && InFight(*up.Find(1)));
    up.Raise(1, 1); up.Raise(0, 0.1f); CHECK(up.Find(1)->health == 16 && up.Find(0)->health == 1000);   // only for those who lie there
    up.Submit(0, Attack("move_a", kRight)); Run(up, 6); CHECK(up.Find(1)->phase == Phase::Down);         // and down he goes again
    CombatWorld self = felled(true); int raised = 0, ticks = 0; while (self.Find(1)->phase == Phase::Down && ticks < 1000) { self.Step(true); ++ticks; raised += Told(self, WorldEventKind::Raised); }
    CHECK(ticks == 300 && raised == 1 && self.Find(1)->health == 24 && self.Find(1)->phase == Phase::Idle);
    CombatWorld ends = felled(false); Run(ends, 10); ends.FindMutable(1)->def.downTicks = 0; ends.Step(true); CHECK(ends.Find(1)->phase == Phase::Dead);      // his priest is gone
    CombatWorld stays = felled(true); Run(stays, 10); stays.FindMutable(1)->def.downTicks = 0; int again = 0; for (int i = 0; i < 400; ++i) { stays.Step(true); again += Told(stays, WorldEventKind::Raised); if (i == 0) CHECK(stays.Find(1)->phase == Phase::Dead); }
    CHECK(again == 0 && stays.Find(1)->phase == Phase::Dead && stays.Find(1)->health == 0);                 // also when he would have stood up by himself
    CombatWorld drained; drained.Add(monk, Team::Enemy, {0, 0}, kRight); drained.FindMutable(0)->health = 0; drained.Step(true); CHECK(drained.Find(0)->phase == Phase::Down && Told(drained, WorldEventKind::WentDown) == 1);
}

void WhoeverIsOut() {
    MoveDef cut = Swing("move_a", 5, 1, 5); cut.arcDegrees = 360; cut.harmsAll = true;
    FighterDef lying = Body(); lying.downTicks = 100;
    CombatWorld w; w.Add(Body({cut}), Team::Player, {0, 0}, kRight); for (int i = 0; i < 3; ++i) w.Add(i == 2 ? lying : Body({cut}), Team::Enemy, {1.5f, static_cast<float>(i) - 1.0f}, kLeft);
    w.Submit(1, Attack("move_a", kLeft)); Run(w, 5); w.FindMutable(1)->out = true; Run(w, 5);
    CHECK(w.Find(0)->health == 1000 && w.Find(1)->phase == Phase::Idle);                        // the blow that he had begun does not land
    w.Submit(0, Attack("move_a", kRight)); w.Submit(1, Attack("move_a", kLeft)); Run(w, 6); CHECK(w.Find(1)->health == 1000 && w.Find(2)->health == 990 && w.Find(1)->phase == Phase::Idle);
    const float x = w.Find(1)->position.x; w.Submit(1, Do(CommandKind::Move, kRight)); Run(w, 5); CHECK(w.Find(1)->position.x > x);          // but he may walk away
    w.Inflict(0, 3, 5000, 0, "test"); CHECK(w.Find(3)->phase == Phase::Down);
    w.FallTogether(Team::Enemy); Run(w, 2);
    CHECK(w.Find(0)->phase == Phase::Idle && w.Find(2)->phase == Phase::Dead && w.Find(3)->phase == Phase::Dead && w.Find(1)->phase == Phase::Idle && w.Find(1)->health == 1000 && w.Events().empty());
    w.FindMutable(1)->health = 0; Run(w, 3); CHECK(w.Find(1)->phase == Phase::Idle);             // also when somebody drains the health of them all
}

void ChangingSides() {
    MoveDef cut = Swing("move_a", 10, 4, 5), arrow = Swing("move_arrow", 5, 1, 5, 10, 10, Telegraph::Projectile), ball = Ball(); arrow.projectileSpeed = 10; arrow.range = 20; ball.projectileSpeed = 10; ball.startup = 5;
    for (const Tick at : {5, 10, 11}) {                                                         // in the wind-up, at the first and at the second tick of the blade
        CombatWorld w; w.Add(Body({cut}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {at == 10 ? 9.0f : 1.5f, 0}, kLeft); w.Add(Body(), Team::Enemy, {1.5f, 0.5f}, kLeft);
        w.Submit(0, Attack("move_a", kRight)); Run(w, at); w.SetTeam(0, Team::Player); w.SetTransform(1, {1.5f, 0}, kLeft); const float before = w.Find(1)->health; Run(w, 30);
        CHECK(w.Find(1)->health == before && w.Find(2)->health == 1000 && w.Find(0)->phase == Phase::Idle);
        w.Submit(0, Attack("move_a", kRight)); Run(w, 12); CHECK(w.Find(1)->health == before && w.Find(2)->health == 990);           // the next one is for his new enemies
    }
    for (const bool all : {false, true}) {                                                      // his arrow in the air is gone, a ball flies on: it never cared
        CombatWorld w; w.Add(Body({arrow, ball}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {6, 0}, kLeft); w.Submit(0, Attack(all ? "move_ball" : "move_arrow", kRight)); Run(w, 10); CHECK(w.Projectiles().size() == 1);
        w.SetTeam(0, Team::Player); CHECK(Told(w, WorldEventKind::TeamChanged) == 1 && w.Projectiles().size() == (all ? 1u : 0u)); Run(w, 60); CHECK((w.Find(1)->health < 1000) == all);
    }
}

// ---- Where to turn the guard ----------------------------------------------------------------------------------------------------------------

// Locked on the one in front; the other strikes from behind. Whoever presses in time parries him, wherever he stands and whatever he does.
void ParriesFromBehind() {
    FighterDef hero = ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai)); hero.maxHealth = 1000;
    int tried = 0, parried = 0, unaided = 0;
    for (int angle = 0; angle < 360; angle += 15) for (const Tick startup : {12, 20, 34, 60}) for (const int kind : {0, 1, 2, 3}) for (const Tick early : {1, 4, 8}) {
        MoveDef cut = Swing("move_a", startup, 4, 20, 10, 20, kind == 1 ? Telegraph::Heavy : kind == 2 ? Telegraph::Charge : kind == 3 ? Telegraph::Projectile : Telegraph::Normal);
        float apart = 1.6f;
        if (kind == 0) cut.tracking = startup / 2;
        if (kind == 2) { cut.lunge = 9; cut.active = 30; cut.range = 1.2f; apart = 6; }
        if (kind == 3) { cut.projectileSpeed = 25; cut.range = 14; apart = 8; }
        const float a = static_cast<float>(angle) * 0.0174533f;
        const Vec2 away{std::cos(a), std::sin(a)};
        CombatWorld w; w.Add(hero, Team::Player, {0, 0}, kRight); w.Add(Body({cut}), Team::Enemy, {1.8f, 0}, kLeft); w.Add(Body({cut}), Team::Enemy, away * apart, away * -1.0f);
        w.Submit(2, Attack("move_a", away * -1.0f));
        int lands = 0; { CombatWorld probe = w; while (probe.Events().empty() && lands < 200) { probe.Step(true); ++lands; } CHECK(lands < 200); }
        for (const bool aided : {true, false}) {
            CombatWorld fight = w; const Vec2 locked = fight.Find(1)->position;
            for (int i = 1; i <= lands; ++i) {
                if (i == lands - early) fight.Submit(0, Do(CommandKind::Guard, aided ? DefenceAim(fight, 0, locked, false) : locked));
                fight.Step(true);
            }
            CHECK(fight.Events().size() == 1);
            if (aided) { ++tried; parried += Count(fight, HitOutcome::Parried); } else unaided += Count(fight, HitOutcome::Parried);
        }
    }
    CHECK(tried == 24 * 4 * 4 * 3 && parried == tried && unaided < tried / 2);
    std::printf("parried %d of %d with DefenceAim, %d without\n", parried, tried, unaided);
}

void DefenceAims() {
    const Vec2 fallback{0.3f, -0.7f};
    const auto kept = [&](Vec2 aim) { return aim.x == fallback.x && aim.y == fallback.y; };
    const auto faces = [](Vec2 aim, Vec2 to) { return Dot(Normalized(aim), Normalized(to)) > 0.999f; };
    MoveDef slow = Swing("move_slow", 40, 3, 20), quick = Swing("move_quick", 15, 3, 20), special = Swing("move_special", 10, 3, 20, 10, 10, Telegraph::Unparryable), feint = Swing("move_feint", 10, 3, 20, 0, 0), charge = Swing("move_charge", 30, 30, 20, 10, 10, Telegraph::Charge);
    charge.lunge = 9; charge.range = 1.2f;
    const std::vector<MoveDef> moves{slow, quick, special, feint, charge, Ball()};
    CombatWorld w; w.Add(Body(), Team::Player, {0, 0}, kRight); w.Add(Body(moves), Team::Enemy, {1.5f, 0}, kLeft); w.Add(Body(moves), Team::Enemy, {0, 1.5f}, {0, -1}); w.Add(Body(moves), Team::Enemy, {-5, 0}, kRight);
    CHECK(kept(DefenceAim(w, 0, fallback, false)) && kept(DefenceAim(w, 77, fallback, false)));
    const auto after = [&](std::vector<std::pair<int, const char*>> orders, int steps = 1) { CombatWorld v = w; for (const auto& [who, id] : orders) v.Submit(who, Attack(id, v.Find(who)->facing)); Run(v, steps); return v; };
    CHECK(faces(DefenceAim(after({{1, "move_slow"}}), 0, fallback, false), kRight) && kept(DefenceAim(after({{1, "move_slow"}}), 0, fallback, true)));
    CHECK(faces(DefenceAim(after({{1, "move_slow"}, {2, "move_quick"}}), 0, fallback, false), kUp));        // the one that lands first
    CHECK(faces(DefenceAim(after({{1, "move_quick"}, {2, "move_quick"}}), 0, fallback, false), kRight));    // on the same tick the one with the lower id
    CHECK(kept(DefenceAim(after({{1, "move_special"}, {2, "move_feint"}}), 0, fallback, false)));           // no guard stops it; no blow comes of it
    CHECK(faces(DefenceAim(after({{1, "move_special"}, {2, "move_slow"}}), 0, fallback, false), kUp));
    CHECK(faces(DefenceAim(after({{1, "move_quick"}, {3, "move_charge"}}), 0, fallback, true), kLeft) && faces(DefenceAim(after({{1, "move_quick"}, {3, "move_charge"}}), 0, fallback, false), kRight));
    CHECK(kept(DefenceAim(after({{3, "move_quick"}}), 0, fallback, false)));                                 // it does not reach that far
    CombatWorld passed = after({{1, "move_quick"}}, 17); CHECK(passed.HasMet(1, 0) && !passed.HasMet(1, 2) && passed.Find(1)->phase == Phase::Active && kept(DefenceAim(passed, 0, fallback, false)));   // it has landed already
    CombatWorld soon = w; MoveDef late = slow; late.startup = 60; soon.FindMutable(1)->def.moves[0] = late; soon.Submit(1, Attack("move_slow", kLeft)); Run(soon, 10); CHECK(kept(DefenceAim(soon, 0, fallback, false))); Run(soon, 10); CHECK(faces(DefenceAim(soon, 0, fallback, false), kRight));
    // A ball: before it is loosed, in the air, from a friend as well; not when a cover takes it.
    CHECK(faces(DefenceAim(after({{3, "move_ball"}}), 0, fallback, false), kLeft)); { const CombatWorld v = after({{3, "move_ball"}}, 22); CHECK(v.Projectiles().size() == 1 && faces(DefenceAim(v, 0, fallback, false), kLeft)); }
    { CombatWorld v = after({{3, "move_ball"}}); v.SetTeam(3, Team::Player); v.Submit(3, Attack("move_ball", kRight)); v.Step(true); CHECK(faces(DefenceAim(v, 0, fallback, false), kLeft)); }
    { CombatWorld v = after({{3, "move_ball"}}); PropDef cover; cover.at = {-2, 0}; v.AddProp(cover); CHECK(kept(DefenceAim(v, 0, fallback, false))); }
    for (const float aside : {0.55f, 0.65f}) for (const float body : {0.45f, -0.45f}) {                    // it is the line of the ball that has to meet the cover
        CombatWorld v = w; v.SetTransform(0, {0, body}, kRight); PropDef cover; cover.at = {-1, aside}; v.AddProp(cover); v.Submit(3, Attack("move_ball", kRight)); v.Step(true); const Vec2 aim = DefenceAim(v, 0, fallback, false);
        Run(v, 40); CHECK(kept(aim) == (aside < 0.6f) && (v.Find(0)->health == 1000) == kept(aim));
    }
    // Nor when another body takes it, whoever's side he is on, on its way as well; but he has to stand in front, in its line and in the fight.
    const auto bodies = [&](Vec2 at, bool inTheAir, int how = 0) {
        CombatWorld v = w; const FighterId third = v.Add(Body(), how == 1 ? Team::Player : Team::Enemy, at, kLeft); if (how == 2) v.FindMutable(third)->out = true;
        v.Submit(3, Attack("move_ball", kRight)); Run(v, inTheAir ? 22 : 1); CHECK(v.Projectiles().size() == (inTheAir ? 1u : 0u)); const Vec2 aim = DefenceAim(v, 0, fallback, false);
        for (int i = 0; i < 40 && v.Find(0)->health == 1000; ++i) v.Step(true);
        CHECK((v.Find(0)->health < 1000) == faces(aim, kLeft) && (faces(aim, kLeft) || kept(aim))); return !kept(aim);           // he is told of it exactly when it would have hit him
    };
    for (const bool air : {false, true}) CHECK(!bodies({-2, 0}, air) && !bodies({-0.5f, 0}, air) && !bodies({-2, 0.4f}, air) && !bodies({-2, 0}, air, 1) && bodies({-2, 0}, air, 2) && bodies({-2, 0.6f}, air) && bodies({1, 0.4f}, air) && bodies({-6.5f, 0}, air));
    {   // Whoever is dodging is no wall: the ball flies through him.
        FighterDef nimble = Body(); nimble.dodgeDistance = 0; CombatWorld v = w; const FighterId third = v.Add(nimble, Team::Enemy, {-2, 0}, kLeft); v.Submit(3, Attack("move_ball", kRight)); Run(v, 17); CHECK(kept(DefenceAim(v, 0, fallback, false)));
        v.Submit(third, Do(CommandKind::Dodge, kUp)); Run(v, 5); CHECK(v.Projectiles().size() == 1 && faces(DefenceAim(v, 0, fallback, false), kLeft)); Run(v, 20); CHECK(v.Find(0)->health < 1000 && v.Find(third)->health == 1000);
    }
    {   // Nor is he whom it has passed already, while it is still level with him.
        FighterDef nimble = Body(); nimble.dodgeDistance = nimble.dodgeCost = 0; nimble.dodgeTicks = nimble.dodgeIFrames = 4; nimble.dodgeIFrameStart = 0; MoveDef slowBall = Ball(10); slowBall.id = "move_slow_ball";
        CombatWorld v = w; v.FindMutable(3)->def.moves.push_back(slowBall); const FighterId third = v.Add(nimble, Team::Enemy, {-2, 0}, kLeft); v.Submit(3, Attack("move_slow_ball", kRight));
        for (int i = 0; i < 80 && Count(v, HitOutcome::PerfectDodge) + Count(v, HitOutcome::Dodged) == 0; ++i) { if (v.Find(third)->phase == Phase::Idle || v.Find(third)->phaseTick == 3) v.Submit(third, Do(CommandKind::Dodge, kUp)); v.Step(true); }
        while (v.Find(third)->phase == Phase::Dodge) v.Step(true);
        CHECK(v.Projectiles().size() == 1 && v.Projectiles()[0].position.x < -1.6f && faces(DefenceAim(v, 0, fallback, false), kLeft)); Run(v, 40); CHECK(v.Find(0)->health < 1000 && v.Find(third)->health == 1000);
    }
    {   // Two who are equally near: it meets the one with the lower id, and only he is told.
        CombatWorld v = w; v.SetTransform(0, {0, 0.2f}, kRight); const FighterId third = v.Add(Body(), Team::Player, {0, -0.2f}, kRight); v.Submit(3, Attack("move_ball", kRight)); v.Step(true);
        CHECK(faces(DefenceAim(v, 0, fallback, false), kLeft) && kept(DefenceAim(v, third, fallback, false))); Run(v, 40); CHECK(v.Find(0)->health < 1000 && v.Find(third)->health == 1000);
    }
    {   // An arrow stops at a friend of his and flies past its own side.
        MoveDef arrow = Ball(); arrow.id = "move_arrow"; arrow.harmsAll = false;
        for (const Team side : {Team::Player, Team::Enemy}) { CombatWorld v = w; v.FindMutable(3)->def.moves.push_back(arrow); v.Add(Body(), side, {-2, 0}, kLeft); v.Submit(3, Attack("move_arrow", kRight)); v.Step(true); CHECK(kept(DefenceAim(v, 0, fallback, false)) == (side == Team::Player)); }
    }
    // A cannon smashes the cover that does not withstand it and hits whoever stands behind it, on the same tick.
    MoveDef cannon = Swing("move_cannon", 40, 3, 40, 30, 40, Telegraph::Heavy); cannon.range = 8; cannon.arcDegrees = 30; cannon.harmsAll = true; cannon.breaks = 3;
    for (const int hits : {0, 1, 3, 4, 6}) for (const bool worn : {false, true}) {
        CombatWorld v; v.Add(Body(), Team::Player, {0, 0}, kRight); v.Add(Body({cannon}), Team::Enemy, {-6, 0}, kRight);
        PropDef cover; cover.at = {-2, 0}; cover.hits = hits; const PropId id = v.AddProp(cover); v.Submit(1, Attack("move_cannon", kRight)); v.Step(true);
        if (worn) { HazardDef volley; volley.lane = true; volley.from = {-2, 3}; volley.to = {-2, -3}; volley.radius = 0.2f; volley.active = 60; volley.damage = 1; volley.harms = Harms::Player; v.AddHazard(volley); v.Step(true); }       // it takes two, and what it wears through stands until it is over
        const bool holds = hits == 0 || (worn ? hits <= 2 || hits - 2 > 3 : hits > 3);
        CHECK(kept(DefenceAim(v, 0, fallback, false)) == holds); CHECK(holds || faces(DefenceAim(v, 0, fallback, false), kLeft));
        while (v.Find(1)->phase != Phase::Active) v.Step(true);
        CHECK((v.Find(0)->health == 1000) == holds && (v.FindProp(id) != nullptr) == holds);
        for (; v.Find(1)->phase == Phase::Active; v.Step(true)) if (holds) CHECK(kept(DefenceAim(v, 0, fallback, false)) && v.Find(0)->health == 1000);        // it takes nothing more from what it has met already
    }
    // A lane from the side; a circle is not to be guarded against.
    HazardDef lane; lane.lane = true; lane.from = {0, 10}; lane.to = {0, -10}; lane.radius = 2; lane.warn = 60; lane.active = 20; lane.damage = 24; lane.postureDamage = 34; lane.blockOnly = true; lane.telegraph = Telegraph::Projectile;
    { CombatWorld v = w; v.AddHazard(lane); Run(v, 10); CHECK(kept(DefenceAim(v, 0, fallback, false))); Run(v, 10); CHECK(faces(DefenceAim(v, 0, fallback, false), kUp)); v.SetTransform(0, {5, 0}, kRight); CHECK(kept(DefenceAim(v, 0, fallback, false))); }
    { CombatWorld v = w; lane.lane = false; lane.from = {0, 1}; lane.warn = 20; lane.telegraph = Telegraph::Unparryable; v.AddHazard(lane); Run(v, 5); CHECK(kept(DefenceAim(v, 0, fallback, false))); }
}

}  // namespace

int main() {
    BallsAreOnlyBlocked(); AVolleyStrikesOnlyThroughItsLanes(); HeavyBlowsParried(); Strings(); StringsCutInto(); WhatARecoveryTakes(); FriendsAreHitToo(); InnerRadius(); Shoves(); Hooks(); Ropes(); Shields(); Counters(); LyingDown(); WhoeverIsOut(); ChangingSides(); ParriesFromBehind(); DefenceAims();
    return Report("combat_rules");
}
