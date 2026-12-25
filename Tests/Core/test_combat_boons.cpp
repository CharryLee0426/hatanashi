// Every boon that chapter 1 offers: once where its rule applies, and once just outside its limit. Those of chapter 2, and what its
// rules make of the older ones, are in test_combat_boons_ch2.cpp.
#include "BoonFight.h"
#include <set>
using namespace boon_fight;

namespace {

void EveryBehaviourIsImplemented() {
    std::set<std::string> written, known(ImplementedBehaviours().begin(), ImplementedBehaviours().end());
    for (const char* later : {"run/boons_chapter2.json", "run/boons_samurai.json", "run/boons_hatamoto.json", "run/boons_taisho.json"}) for (const JsonValue& b : List(later, "boons")) written.insert(b.Find("behaviour")->string);
    for (const BoonDef& b : Content().boons) written.insert(b.behaviour);
    CHECK(Content().boons.size() == 26 && written == known && known.size() == ImplementedBehaviours().size());
}

// A perfect dodge on tick 6: an attack reaches the hero while his dodge is 5 ticks old.
void DodgePerfectly(Fight& f, FighterId foe) { f.w.Submit(foe, Attack("normal", f.Me().position - f.F(foe).position)); f.At(1, 0, kDodge); f.To(6); CHECK(f.First() == HitOutcome::PerfectDodge); }

void ShadowCounter() {
    for (const Tick start : {96, 97}) {        // 90 ticks after the dodge, and one later
        Fight f({"boon_shadow_counter"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); DodgePerfectly(f, a);
        const float before = f.Me().stamina, damage = f.Cut(start + 1, a).x;
        CHECK(Near(damage, start == 96 ? 16.0f : 10.0f) && Near(before - f.Me().stamina, start == 96 ? 0.0f : 10.0f));
        CHECK(Near(f.Cut(start + 10, a).x, 10.0f));                                     // only the first attack
    }
    Fight f({"boon_shadow_counter"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); DodgePerfectly(f, a);
    f.At(40, 0, Attack("move_cut", kLeft)); f.To(45);                                    // a miss uses it up as well
    CHECK(f.F(a).health == 100.0f && f.Me().stamina == 100.0f && Near(f.Cut(50, a).x, 10.0f) && f.Me().stamina == 90.0f);
}

void Backstab() {
    for (const float degrees : {0.0f, 59.5f, -59.5f, 60.5f, 180.0f}) {
        Fight f({"boon_backstab"}); const FighterId a = f.Add({1.5f, 0}, Enemy(), Polar(degrees)); f.Open();
        const Vec2 took = f.Cut(5, a); const bool behind = std::fabs(degrees) < 60;
        CHECK(Near(took.x, behind ? 12.5f : 10.0f) && Near(took.y, behind ? 9.0f : 5.0f));
    }
}

void DustVeil() {
    for (const float aside : {0.39f, 0.41f}) {
        FighterDef hero = Hero(); hero.dodgeDistance = 3.6f;
        Fight f({"boon_dust_veil"}, hero); const FighterId a = f.Add({1.5f, aside}), b = f.Add({1.5f, 5}); f.Open();
        f.At(1, 0, {CommandKind::Dodge, kRight, {}});
        int slow = 0;
        for (Tick t = 2; t < 200; ++t) {
            f.w.Submit(a, Walk(t > 30 ? kUp : Vec2{}));
            slow += f.F(a).moveScale == 0.6f; const float speed = f.F(a).moveScale == 0.6f ? 2.7f : 4.5f;
            f.To(t); CHECK(t <= 30 || Near(f.F(a).desiredVelocity.y, speed)); CHECK(f.F(b).moveScale == 1.0f);
        }
        CHECK(slow == 0 || aside < 0.4f);
        if (aside < 0.4f) CHECK(slow >= 120 && slow <= 124);                             // he is inside the body for a few ticks, each of which starts the 2 seconds again
    }
    // Turning is slower too, a second pass does not add up, and walking through does nothing.
    FighterDef hero = Hero(); hero.dodgeDistance = 3.6f;
    Fight f({"boon_dust_veil"}, hero); const FighterId a = f.Add({1.5f, 0}); f.Open();
    f.At(1, 0, {CommandKind::Dodge, kRight, {}}); f.At(40, 0, {CommandKind::Dodge, kLeft, {}}); f.To(70);
    CHECK(f.F(a).moveScale == 0.6f && f.F(a).turnScale == 0.6f);
    f.F(a).facing = kRight; f.At(71, a, Walk(kUp)); CHECK(Near(std::atan2(f.F(a).facing.y, f.F(a).facing.x) * 57.29578f, 5.4f, 0.01f));     // 9 degrees a tick otherwise
    Fight g({"boon_dust_veil"}, hero); const FighterId c = g.Add({1, 0}); g.Open(); for (Tick t = 1; t < 60; ++t) { g.At(t, 0, Walk(kRight)); CHECK(g.F(c).moveScale == 1.0f); }
}

void Afterimage() {
    FighterDef hero = Hero(); hero.dodgeDistance = 3.6f;
    for (const char* id : {"enemy_x", "boss_x"}) for (const Tick start : {2, 73, 74}) {   // the image stands until 72 ticks after the dodge
        Fight f({"boon_afterimage"}, hero); const FighterId a = f.Add({5, 0}, Enemy(id)); f.Open();
        f.At(1, 0, kDodge); CHECK(f.boons.Afterimage() && f.boons.Afterimage()->x == 0.0f && f.boons.Afterimage()->y == 0.0f);
        f.At(start, a, Attack("normal", kUp));
        const bool fooled = start <= 73 && f.F(a).def.id == "enemy_x";
        CHECK(f.F(a).facing.x == (fooled ? -1.0f : 0.0f) && f.F(a).facing.y == (fooled ? 0.0f : 1.0f));
        CHECK((f.boons.Afterimage() != nullptr) == (start < 73));
    }
    {   // it does not turn back to the player during the wind-up
        FighterDef foe = Enemy(); foe.moves[0].tracking = 5;
        Fight f({"boon_afterimage"}, hero); const FighterId a = f.Add({5, 0}, foe); f.Open(); f.At(1, 0, kDodge); f.At(30, a, Attack("normal", kUp));
        for (Tick t = 31; t < 35; ++t) f.At(t, a, Walk(kUp));
        CHECK(f.F(a).phase == Phase::Startup && f.F(a).facing.x == -1.0f);
    }
    Fight f({"boon_afterimage"}, hero); f.Add({5, 0}); f.Open(); f.At(1, 0, kDodge); f.At(30, 0, kDodge);     // a new one replaces the old one
    CHECK(f.boons.Afterimage() && Near(f.boons.Afterimage()->y, 3.6f));
}

void SecondStep() {
    // The first dodge runs from tick 1 to 26, so it has ended on tick 27.
    for (const Tick again : {27, 57, 58}) {
        Fight f({"boon_second_step"}); f.Open(); f.At(1, 0, kDodge); f.At(again, 0, kDodge);
        const bool second = again <= 57;
        CHECK(f.Me().phase == Phase::Dodge && f.Me().phaseTick == 0 && Near(f.Me().stamina, second ? 67.0f : 56.0f));
        if (!second) continue;
        f.At(again + 26, 0, kDodge); CHECK(f.Me().phase == Phase::Dodge && Near(f.Me().stamina, 45.0f));        // the third one costs the full price
        f.At(again + 52, 0, kDodge); CHECK(f.Me().phase == Phase::Dodge && Near(f.Me().stamina, 34.0f));        // and may be followed by a cheap one again
    }
    for (const Tick start : {27, 57, 58}) {
        Fight f({"boon_second_step"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.At(1, 0, kDodge);
        CHECK(Near(f.Cut(start + 1, a).x, start <= 57 ? 12.5f : 10.0f));
    }
    Fight f({"boon_second_step"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); CHECK(Near(f.Cut(5, a).x, 10.0f));     // nobody has dodged yet
}

void HarvestStep() {
    for (const Tick start : {182, 183}) {      // killed on tick 2
        Fight f({"boon_harvest_step"}); const FighterId weak = f.Add({1.5f, 0}), a = f.Add({0, 1.5f}); f.Open(); f.Kill(2, weak);
        const float before = f.Me().stamina;
        f.To(start - 6); f.w.Submit(a, Attack("normal", {0, -1})); f.At(start, 0, kDodge);  // struck on the very first tick
        const bool free = start == 182;
        CHECK(f.First() == (free ? HitOutcome::Dodged : HitOutcome::Hit) && Near(before - f.Me().stamina, free ? 0.0f : 22.0f));
        if (!free) continue;
        f.Struck(start + 25, a); CHECK(f.First() == HitOutcome::Dodged && f.Me().phase == Phase::Dodge);        // and on the very last one
        f.At(start + 30, 0, kDodge); CHECK(Near(before - f.Me().stamina, 22.0f));         // one dodge only
    }
    Fight f({"boon_harvest_step"}); const FighterId weak = f.Add({1.5f, 0}), a = f.Add({0, 1.5f}); f.Open(); f.Kill(2, weak);
    f.At(20, 0, kDodge); f.Struck(40, a, "undodgeable"); CHECK(f.First() == HitOutcome::Dodged && f.Me().health == 100.0f);          // even what no other dodge avoids
    f.At(60, 0, kDodge); f.Struck(68, a, "undodgeable"); CHECK(f.First() == HitOutcome::Hit);                    // the next dodge is an ordinary one
    f.Me().phase = Phase::Idle; f.F(a).position = {1.5f, 0}; f.Kill(90, a); f.At(100, 0, kDodge); CHECK(f.Me().action.staminaCost == 0.0f);
    Fight g({"boon_harvest_step"}); const FighterId c = g.Add({1.5f, 0}), d = g.Add({0, 1.5f}); g.Open(); g.Kill(2, c); g.At(20, 0, kDodge); g.To(50);
    CHECK(g.Me().phase == Phase::Idle); g.Struck(60, d, "undodgeable"); CHECK(g.First() == HitOutcome::Hit);      // it ends with the dodge
}

void ShadowStitch() {
    FighterDef hero = Hero(); hero.dodgeDistance = 3.6f;
    for (const float distance : {2.39f, 2.41f}) {                                         // the attack reaches 2 m, the image is as wide as the player
        Fight f({"boon_afterimage", "boon_shadow_stitch"}, hero); const FighterId a = f.Add({distance, 0}); f.Open();
        f.At(1, 0, kDodge); f.Struck(40, a); const bool caught = distance < 2.4f;
        CHECK(f.F(a).posture == (caught ? 25.0f : 0.0f) && (f.F(a).phase == Phase::Stagger) == caught && f.boons.Afterimage() && f.Count("afterimage_trap") == static_cast<int>(caught));
        if (!caught) continue;
        f.To(40 + 47); CHECK(f.F(a).phase == Phase::Stagger); f.To(40 + 48); CHECK(f.F(a).phase == Phase::Idle && f.F(a).health == 85.0f && f.Me().health == 100.0f);
    }
    {   // two on the same tick: one pays; an arrow counts, and so does the boss
        Fight f({"boon_afterimage", "boon_shadow_stitch"}, hero); const FighterId a = f.Add({1.5f, 0}), b = f.Add({-1.5f, 0}); f.Open(); f.At(1, 0, kDodge);
        f.To(34); f.w.Submit(a, Attack("normal", kLeft)); f.w.Submit(b, Attack("normal", kRight)); f.To(40);
        CHECK(f.F(a).phase == Phase::Stagger && f.F(b).posture == 0.0f && f.Count("afterimage_trap") == 1);
        f.Struck(60, b); CHECK(f.F(b).facing.x == 1.0f && f.F(b).health == 100.0f && f.Me().health == 100.0f);       // the image still draws the next attack, but the trap is spent
        f.At(70, 0, kDodge); f.F(b).position = {-1.5f, 3.6f}; f.Struck(100, b); CHECK(f.F(b).health == 85.0f);        // a new image has a new trap
    }
    Fight f({"boon_afterimage", "boon_shadow_stitch"}, hero); const FighterId archer = f.Add({8, 0}), boss = f.Add({1.5f, 0}, Enemy("boss_x")); f.Open(); f.At(1, 0, kDodge);
    f.At(20, archer, Attack("shot")); f.To(36); CHECK(f.F(archer).posture == 25.0f && f.F(archer).phase == Phase::Stagger);
    f.At(40, 0, kDodge); f.F(boss).position = {1.5f, 3.6f}; f.At(42, boss, Attack("heavy", kLeft)); f.To(47); CHECK(f.F(boss).posture == 25.0f && f.F(boss).phase == Phase::Stagger);
    f.To(300); CHECK(f.F(boss).posture == 25.0f);
}

void SpearTip() {
    for (const auto& [distance, damage] : {std::pair<float, float>{1.81f, 13.5f}, {1.79f, 10.0f}, {1.21f, 10.0f}, {1.19f, 8.5f}}) {
        Fight f({"boon_spear_tip"}); const FighterId a = f.Add({distance, 0}); f.Open(); CHECK(Near(f.Cut(5, a).x, damage));
    }
}

void Rooted() {
    const auto struck = [](Tick tick, const char* move, const auto& before) {
        Fight f({"boon_rooted"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.To(tick - 6); before(f); f.Struck(tick, a, move);
        while (f.w.Events().empty() && f.w.Now() < tick + 3) f.w.Step(true);                 // a shot still has to fly
        CHECK(f.Me().health == (f.Me().posture == 15.0f ? 92.0f : 90.0f));                    // rooted: a fifth less harm, half the posture damage
        return std::pair<float, bool>{f.Me().posture, f.Me().phase == Phase::Stagger};
    };
    const auto nothing = [](Fight&) {};
    CHECK((struck(48, "normal", nothing) == std::pair<float, bool>{15.0f, false}) && (struck(47, "normal", nothing) == std::pair<float, bool>{30.0f, true}));
    CHECK((struck(48, "heavy", nothing) == std::pair<float, bool>{15.0f, true}) && (struck(100, "shot", nothing) == std::pair<float, bool>{15.0f, true}));
    CHECK((struck(100, "normal", [](Fight& f) { f.w.Submit(0, Walk(kUp)); }).first == 30.0f));                    // the smallest step ends it at once
    CHECK((struck(100, "normal", [](Fight& f) { f.w.Submit(0, Attack("move_cut", kLeft)); }).first == 15.0f));      // an attack does not
    Fight f({"boon_rooted"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.At(60, 0, kDodge); f.Struck(85 + 47, a); CHECK(f.Me().posture == 30.0f);
    Fight g({"boon_rooted"}); const FighterId b = g.Add({1.5f, 0}); g.Open(); g.At(60, 0, kDodge); g.Struck(85 + 48, b); CHECK(g.Me().posture == 15.0f);
}

void FollowThrough() {
    Fight f({"boon_follow_through"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Me().stamina = 50;
    f.F(a).posture = 96; CHECK(Near(f.Cut(5, a).x, 10.0f) && f.F(a).phase == Phase::Broken && f.Me().stamina == 40.0f);     // the breaking hit itself is not doubled
    CHECK(Near(f.Cut(15, a).x, 20.0f) && f.Me().stamina == 55.0f);
    CHECK(Near(f.Cut(25, a).x, 10.0f) && f.Me().stamina == 45.0f && f.F(a).phase == Phase::Broken);
    f.To(130); CHECK(f.F(a).phase == Phase::Idle && Near(f.Cut(135, a).x, 10.0f));
    f.F(a).posture = 96; f.Cut(145, a); CHECK(f.F(a).phase == Phase::Broken && Near(f.Cut(155, a).x, 20.0f));       // the next break counts again
}

void Pinning() {
    const std::vector<std::string> owned{"boon_spear_tip", "boon_pinning"};
    for (const float distance : {1.81f, 1.79f}) {
        Fight f(owned); const FighterId a = f.Add({distance, 0}); f.Open(); f.Cut(5, a);
        const Vec2 at = f.F(a).position;
        int still = 0;
        for (Tick t = 6; t < 100; ++t) { f.w.Submit(a, Walk(kUp)); const float y = f.F(a).position.y; f.To(t); still += f.F(a).position.y == y; }
        CHECK(still == (distance > 1.8f ? 60 : 0) && f.F(a).position.y > at.y);
    }
    {   // it turns and attacks on the spot, but does not hop away
        FighterDef foe = Enemy(); foe.moves[0].lunge = 5; foe.dodgeDistance = 3;
        Fight f(owned); const FighterId a = f.Add({1.9f, 0}, foe); f.Open(); f.Cut(5, a);
        f.At(6, a, Walk(kUp)); CHECK(f.F(a).facing.y > 0.1f);
        f.At(8, a, {CommandKind::Dodge, kUp, {}}); CHECK(f.F(a).phase == Phase::Idle);
        f.w.Submit(a, Attack("normal", kLeft)); f.To(20); CHECK(f.Me().health == 90.0f && f.F(a).position.x == 1.9f && f.F(a).position.y == 0.0f);
    }
    for (const Tick again : {244, 245}) { Fight f(owned); const FighterId a = f.Add({1.9f, 0}); f.Open(); f.Cut(5, a); f.To(100); f.Cut(again, a); CHECK((f.F(a).moveScale == 0.0f) == (again == 245)); }
    Fight f(owned); const FighterId boss = f.Add({1.9f, 0}, Enemy("boss_x")); f.Open(); f.Cut(5, boss);
    int slow = 0; for (Tick t = 6; t < 100; ++t) { f.At(t, boss, Walk(kUp)); slow += Near(Length(f.F(boss).desiredVelocity), 4.5f * 0.7f); } CHECK(slow == 60);
    Fight g(owned); const FighterId hopper = g.Add({1.9f, 0}, Enemy("boss_x")); g.Open(); g.Cut(5, hopper); g.At(6, hopper, kDodge); CHECK(g.F(hopper).phase == Phase::Dodge);
}

void Skewer() {
    const auto behind = [](float degrees, float distance) {
        Fight f({"boon_skewer"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add(Vec2{1.5f, 0} + Polar(degrees, distance)); f.Open(); f.Cut(5, a);
        CHECK(f.F(a).health == 90.0f && f.F(a).posture == 5.0f);
        return Vec2{100.0f - f.F(b).health, f.F(b).posture};
    };
    for (const float degrees : {0.0f, 19.9f, -19.9f, 20.1f, 180.0f}) CHECK(behind(degrees, 2.0f).x == (std::fabs(degrees) < 20 ? 7.5f : 0.0f) && behind(degrees, 2.0f).y == (std::fabs(degrees) < 20 ? 3.75f : 0.0f));
    CHECK(behind(0, 2.49f).x == 7.5f && behind(0, 2.51f).x == 0.0f);
    // Whoever is pierced does not pass it on, and a blocked hit pierces nobody.
    Fight f({"boon_skewer"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add({3.5f, 0}), c = f.Add({5.0f, 0}); f.Open(); f.Cut(5, a);
    CHECK(f.F(b).health == 92.5f && f.F(c).health == 100.0f && f.Count("line_pierce") == 1);
    f.At(10, a, {CommandKind::Guard, kLeft, {}}); f.Cut(30, a); CHECK(f.First() == HitOutcome::Blocked && f.F(b).health == 92.5f);
}

void SplitGuard() {
    Fight f({"boon_split_guard"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Me().stamina = 50;
    CHECK(f.Cut(5, a).y == 5.0f && f.Me().stamina == 40.0f);                               // not blocked: nothing special
    f.At(10, a, {CommandKind::Guard, kLeft, {}}); CHECK(Near(f.Cut(30, a).y, 9.0f) && f.First() == HitOutcome::Blocked && f.Me().stamina == 35.0f && f.F(a).stamina == 95.0f);
    Fight g({"boon_split_guard"}); const FighterId b = g.Add({1.5f, 0.3f}), c = g.Add({1.5f, -0.3f}); g.Open(); g.w.Submit(b, {CommandKind::Guard, kLeft, {}}); g.w.Submit(c, {CommandKind::Guard, kLeft, {}}); g.Me().stamina = 50; g.Cut(30, b);
    CHECK(Near(g.F(b).posture, 9.0f) && Near(g.F(c).posture, 9.0f) && g.Me().stamina == 45.0f);     // two shields, one refund
}

// A braced charge reaches the hero on tick 20.
void BraceCharge(Fight& f, FighterId a) { f.w.Submit(0, kBrace); f.Struck(20, a, "charge"); CHECK(f.First() == HitOutcome::Braced && f.Me().phase == Phase::Brace); }

void BraceRiposte() {
    for (const Tick start : {21, 56, 57}) {
        Fight f({"boon_brace_riposte"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); BraceCharge(f, a); f.At(start, 0, Attack("move_cut"));
        const bool quick = start <= 56;
        CHECK(f.Me().phase == (quick ? Phase::Active : Phase::Startup) && f.Me().stamina == (quick ? 100.0f : 90.0f) && f.F(a).health == (quick ? 70.0f : 80.0f));
        f.w.Submit(0, kBrace); f.To(start + 12); CHECK(f.Me().phase == Phase::Brace); f.At(start + 13, 0, Attack("move_cut")); CHECK(f.Me().phase == Phase::Startup);      // once
    }
    Fight f({"boon_brace_riposte"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); BraceCharge(f, a);
    f.At(25, 0, {CommandKind::ReleaseGuard, {}, {}}); f.At(26, 0, Attack("move_cut")); CHECK(f.Me().phase == Phase::Startup && f.Me().stamina == 90.0f);      // only straight out of the brace
}

void BraceAdvance() {
    for (const bool owned : {true, false}) {
        Fight f(owned ? std::vector<std::string>{"boon_brace_advance"} : std::vector<std::string>{}); f.Open(); f.At(1, 0, kBrace);
        f.To(30); CHECK(f.Me().stamina == 100.0f && f.Me().phase == Phase::Brace);           // standing still is free
        for (Tick t = 31; t <= 90; ++t) f.At(t, 0, Walk(kUp));
        f.At(91, 0, Walk({})); f.To(92);
        CHECK(f.Me().phase == Phase::Brace && f.Me().facing.x == 1.0f && Near(f.Me().position.y, owned ? 1.8f : 0.0f) && Near(f.Me().stamina, owned ? 100.0f - 1.8f * 6.0f : 100.0f, 0.01f));
        f.Me().stamina = 1.0f;
        for (Tick t = 93; t <= 120; ++t) { f.w.Submit(0, Walk(kUp)); if (f.Me().phase != Phase::Brace) break; f.To(t); }
        CHECK((f.Me().phase == Phase::Brace) == !owned && (f.Me().stamina == 0.0f) == owned && f.Me().position.y < 1.8f + 0.2f);
    }
    Fight f({"boon_brace_advance"}); f.Open(); f.At(1, 0, kBrace);                          // against a wall, or pushed about, he pays nothing
    for (Tick t = 2; t < 60; ++t) { f.At(t, 0, Walk(kUp)); f.w.SetTransform(0, {0, 0}, kRight); }
    CHECK(f.Me().stamina == 100.0f); f.At(60, 0, Walk({})); f.To(61); f.w.SetTransform(0, {5, 0}, kRight); f.To(65); CHECK(f.Me().stamina == 100.0f && f.Me().phase == Phase::Brace);
}

void BraceShock() {
    Fight f({"boon_brace_riposte", "boon_brace_shock"}); const FighterId a = f.Add({1.5f, 0}), in = f.Add({1.5f, 2.99f}), out = f.Add({1.5f, -3.01f}); f.Open(); BraceCharge(f, a);
    CHECK(f.F(in).posture == 30.0f && f.F(in).phase == Phase::Stagger && f.F(in).health == 85.0f && f.F(out).health == 100.0f && f.F(out).posture == 0.0f && f.F(out).phase == Phase::Idle && f.F(a).posture == 40.0f && f.Count("brace_shockwave") == 1);
    f.To(20 + 29); CHECK(f.F(in).phase == Phase::Stagger); f.To(20 + 30); CHECK(f.F(in).phase == Phase::Idle);
    Fight g({"boon_brace_riposte", "boon_brace_shock"}); const FighterId b = g.Add({1.5f, 0}), c = g.Add({1.5f, 1}); g.Open(); g.Struck(20, b, "charge"); CHECK(g.First() == HitOutcome::Hit && g.F(c).posture == 0.0f);
}

void LastEmber() {
    for (const float health : {34.0f, 35.0f, 100.0f}) {
        Fight f({"boon_last_ember"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add({3, 0}); f.run.health = health; f.Open(); CHECK(f.Me().health == health);
        CHECK(Near(f.Cut(5, a).x, health < 35 ? 16.6f : 10.0f) && f.F(b).health == 100.0f);
    }
    // It is not pierced on and other boons do not raise it, but an enemy it kills is a kill like any other.
    Fight f({"boon_last_ember", "boon_corpse_fire", "boon_skewer", "boon_harvest_step", "boon_grudge_mark"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add({3, 0}); f.run.health = 20; f.Open(); f.Struck(10, a);
    CHECK(f.Me().health == 10.0f && f.boons.Marked() == a); f.F(a).health = 15; f.To(35);
    f.Cut(40, a); CHECK(f.F(a).phase == Phase::Dead && f.F(b).health == 90.25f && f.Count("low_health_bonus") == 1 && f.Me().health == 15.0f);        // 13 from the cut, 2 from the ember
    f.At(50, 0, kDodge); CHECK(f.Me().action.staminaCost == 0.0f); f.To(70); CHECK(f.F(b).health == 75.25f && f.F(b).posture == 23.75f);
    Fight three({"boon_last_ember", "boon_jizo_names"}); std::vector<FighterId> foes; for (int i = 0; i < 2; ++i) foes.push_back(three.Add({1.5f, 0})); three.run.health = 10; three.Open(); three.Me().stamina = 50;
    for (int i = 0; i < 2; ++i) { for (const FighterId id : foes) three.F(id).position = {9, 9}; const FighterId id = foes[static_cast<std::size_t>(i)]; three.F(id).position = {1.5f, 0}; three.F(id).health = 15; three.Cut(10 + 10 * i, id); CHECK(three.F(id).phase == Phase::Dead); }
    CHECK(three.Me().stamina == 100.0f);
}

void GrudgeMark() {
    for (const Tick cut : {490, 491}) { Fight f({"boon_grudge_mark"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Struck(10, a); CHECK(f.boons.Marked() == a); CHECK(Near(f.Cut(cut, a).x, cut == 490 ? 13.0f : 10.0f)); }
    for (const Tick kill : {490, 491}) { Fight f({"boon_grudge_mark"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Struck(10, a); f.Kill(kill, a); CHECK(f.Me().health == (kill == 490 ? 95.0f : 90.0f) && f.boons.Marked() == kNoFighter); }
    Fight f({"boon_grudge_mark"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add({0, 1.5f}, Enemy(), {0, -1}); f.Open();
    f.Struck(10, a); f.Struck(40, b); CHECK(f.boons.Marked() == b && Near(f.Cut(70, a).x, 10.0f) && Near(f.Cut(80, b).x, 13.0f));      // the latest one only
    f.At(85, 0, kGuard); f.Struck(110, a); CHECK(f.First() == HitOutcome::Blocked && f.boons.Marked() == b);                        // a blocked blow hurts nobody
    f.Me().health = 97; f.Kill(130, b); CHECK(f.Me().health == 100.0f);
    f.F(a).position = {1.5f, 0}; f.Struck(140, a); f.F(a).health = 0; f.To(142); CHECK(f.boons.Marked() == kNoFighter && f.Me().health == 90.0f);       // a fall ends the mark, without the reward
}

void FerryCoin() {
    for (const int coins : {60, 59}) {
        Fight f({"boon_ferry_coin"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add({-1.5f, 0}, Enemy(), kRight); f.run.health = 10; f.run.coins = coins; f.Open();
        f.To(4); f.w.Submit(b, Attack("normal", kRight)); f.Struck(10, a);                  // both on the same tick
        if (coins < 60) { CHECK(f.Me().phase == Phase::Dead && f.run.coins == 59 && f.run.health == 0.0f); continue; }
        CHECK(f.Me().health == 20.0f && f.run.health == 20.0f && f.run.coins == 0 && f.Me().phase == Phase::Idle && f.Me().posture == 0.0f);
        f.Struck(70, a, "undodgeable"); CHECK(f.Me().health == 20.0f && f.w.Events().empty()); f.Struck(78, a); CHECK(f.Me().health == 10.0f);
    }
    for (const Tick tick : {70, 71}) { Fight f({"boon_ferry_coin"}); const FighterId a = f.Add({1.5f, 0}); f.run.health = 5; f.run.coins = 500; f.Open(); f.Struck(10, a); CHECK(f.run.coins == 0); f.Struck(tick, a); CHECK(f.Me().health == (tick == 70 ? 20.0f : 10.0f)); }
    Fight f({"boon_ferry_coin"}); const FighterId a = f.Add({1.5f, 0}); f.run.health = 10.5f; f.run.coins = 90; f.Open(); f.Struck(10, a); CHECK(f.Me().health == 0.5f && f.run.coins == 90);     // it was not fatal
}

void BorrowedBreath() {
    const auto swing = [](float stamina, float health, const Command& c) { Fight f({"boon_borrowed_breath"}); f.run.health = health; f.Open(); f.Me().stamina = stamina; f.At(1, 0, c); return std::pair<float, float>{f.Me().phase == Phase::Idle ? -1.0f : f.Me().stamina, f.Me().health}; };
    CHECK((swing(4, 50, Attack("move_cut")) == std::pair<float, float>{0.0f, 47.0f}) && (swing(10, 50, Attack("move_cut")) == std::pair<float, float>{0.0f, 50.0f}));
    CHECK((swing(2, 50, kDodge) == std::pair<float, float>{0.0f, 40.0f}) && (swing(0, 3, kDodge) == std::pair<float, float>{0.0f, 1.0f}));
    CHECK((swing(9, 1, Attack("move_cut")) == std::pair<float, float>{-1.0f, 1.0f}) && (swing(10, 1, Attack("move_cut")) == std::pair<float, float>{0.0f, 1.0f}));
    for (const float stamina : {59.0f, 60.0f}) { Fight f({"boon_borrowed_breath"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Me().stamina = stamina; CHECK(Near(f.Cut(5, a).x, stamina < 60 ? 12.5f : 10.0f)); }     // the cut itself costs 10
    // A perfect dodge gives back the stamina that was paid, not what was paid in health.
    Fight f({"boon_borrowed_breath"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Me().stamina = 2; DodgePerfectly(f, a); CHECK(f.Me().stamina == 2.0f && f.Me().health == 90.0f);
}

void CorpseFire() {
    Fight f({"boon_corpse_fire"}); const FighterId a = f.Add({1.5f, 0}), in = f.Add({1.5f, 2.49f}), out = f.Add({1.5f, -2.51f}), next = f.Add({1.5f, 4.9f}); f.Open(); f.F(in).health = 15; f.Kill(10, a);
    f.To(39); CHECK(f.F(in).health == 15.0f);
    f.To(40); CHECK(f.F(in).phase == Phase::Dead && f.F(out).health == 100.0f && f.F(next).health == 100.0f && f.Me().health == 100.0f && f.Count("kill_explosion") == 1);
    f.To(69); CHECK(f.F(next).health == 100.0f); f.To(70); CHECK(f.F(next).health == 85.0f && f.F(next).posture == 20.0f);              // whoever burns to death burns in turn
    f.To(400); CHECK(f.F(next).health == 85.0f);
    Fight g({"boon_corpse_fire"}); const FighterId b = g.Add({3, 0}), c = g.Add({4, 0}), gone = g.Add({4, 1}); g.F(gone).health = 0; g.Open(); g.To(5); g.F(b).health = 0;     // pushed off a roof
    g.To(100); CHECK(g.F(c).health == 85.0f);                                              // and the one who was dead before the fight stays cold
}

void BloodRush() {
    const auto enter = [](float health, bool enemy) { Fight f({"boon_blood_rush"}); if (enemy) f.Add({1.5f, 0}); f.run.health = health; f.Open(); return f.run.health; };
    CHECK(Near(enter(80, true), 76.0f) && enter(80, false) == 80.0f && enter(1.05f, true) == 1.0f && enter(1, true) == 1.0f && enter(0.5f, true) == 0.5f);
    const auto staggers = [](Tick tick, const char* move) { Fight f({"boon_blood_rush"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.To(tick - 10); f.Me().posture = 0; f.Struck(tick, a, move); while (f.w.Events().empty() && f.w.Now() < tick + 3) f.w.Step(true); CHECK(f.Me().health == 85.0f && f.Me().posture == 30.0f); return f.Me().phase == Phase::Stagger; };
    for (const Tick cut : {720, 721}) { Fight f({"boon_blood_rush"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); CHECK(Near(f.Cut(cut, a).x, cut == 720 ? 12.0f : 10.0f)); }
    CHECK(!staggers(720, "normal") && staggers(721, "normal") && !staggers(100, "shot") && staggers(100, "heavy") && staggers(100, "charge"));
}

void SharedWound() {
    Fight f({"boon_grudge_mark", "boon_shared_wound"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add({-1.5f, 0}, Enemy(), kRight); f.Open();
    f.Struck(10, a); CHECK(f.F(a).health == 100.0f && f.boons.Marked() == a);                                                       // nobody was marked yet
    f.Struck(40, b); CHECK(f.F(a).health == 85.0f && f.F(b).health == 100.0f && f.boons.Marked() == b && f.Count("mark_shares_damage") == 1);     // the mark from before this blow pays
    f.Struck(70, b); CHECK(f.F(b).health == 85.0f);                                                                             // also when it strikes the blow itself
    f.Struck(551, a); CHECK(f.F(b).health == 85.0f);                                                                            // 481 ticks later the mark is gone
    Fight g({"boon_grudge_mark", "boon_shared_wound"}); const FighterId c = g.Add({1.5f, 0}), d = g.Add({-1.5f, 0}, Enemy(), kRight); g.Open(); g.Struck(10, c); g.F(c).health = 12; g.Struck(40, d);
    CHECK(g.F(c).phase == Phase::Dead && g.Me().health == 85.0f && g.boons.Marked() == d);                                         // killed while marked: 5 health
}

void JizoBib() {
    Fight f({"boon_jizo_bib"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); CHECK(f.boons.Warded());
    f.w.Submit(0, kDodge); f.Struck(8, a); CHECK(f.First() == HitOutcome::PerfectDodge && f.boons.Warded());                         // an attack that does not reach him costs nothing
    f.Struck(40, a, "heavy"); CHECK(!f.boons.Warded() && f.Me().health == 100.0f && f.Me().posture == 0.0f && f.Me().phase == Phase::Idle);
    f.Struck(50, a, "heavy"); CHECK(f.Me().health == 90.0f && f.Me().posture == 30.0f && f.Me().phase == Phase::Stagger);
    f.Open(); CHECK(f.boons.Warded()); f.Open(); f.Struck(80, a); f.Struck(110, a); CHECK(f.Me().health == 80.0f);                    // never more than one layer
    Fight g({"boon_jizo_bib"}); const FighterId b = g.Add({1.5f, 0}); g.Open(); g.w.Submit(0, kGuard); g.Struck(30, b); CHECK(!g.boons.Warded() && g.Me().posture == 0.0f && g.Me().stamina == 100.0f && g.First() == HitOutcome::Blocked);
}

void JizoLantern() {
    for (const float distance : {5.99f, 6.01f}) for (const char* move : {"normal", "shot", "heavy", "unparryable", "undodgeable", "charge"}) {
        FighterDef foe = Enemy(); for (MoveDef& m : foe.moves) m.startup = 36;
        Fight f({"boon_jizo_lantern"}); const FighterId a = f.Add({distance, 0}, foe); f.Open(); f.At(1, a, Attack(move, kLeft)); f.w.SetTransform(0, {distance > 6 ? 0.0f : -20.0f, 0}, kRight);
        const bool longer = distance < 6 && std::string(move) != "normal" && std::string(move) != "shot";
        const Tick strikes = 1 + (longer ? 47 : 36);                                         // decided once, wherever the hero goes afterwards
        f.To(strikes - 1); CHECK(f.F(a).phase == Phase::Startup && f.F(a).action.startup == strikes - 1); f.To(strikes); CHECK(f.F(a).phase == Phase::Active);
    }
}

void JizoNames() {
    for (const int kills : {2, 1}) for (const Tick struck : {45, 200, 201}) {               // the second kill is on tick 20
        Fight f({"boon_jizo_names"}); const FighterId a = f.Add({-1.5f, 0}, Enemy(), kRight); std::vector<FighterId> weak; for (int i = 0; i < 2; ++i) weak.push_back(f.Add({1.5f, 0})); f.run.health = 50; f.Open();
        for (int i = 2 - kills; i < 2; ++i) { for (const FighterId w : weak) f.F(w).position = {9, 9}; f.F(weak[static_cast<std::size_t>(i)]).position = {1.5f, 0}; f.Kill(10 + 10 * i, weak[static_cast<std::size_t>(i)]); }
        const bool full = kills == 2;
        CHECK(f.Me().stamina == (full ? 100.0f : 90.0f) && f.Me().health == (full ? 56.0f : 50.0f));
        f.Me().stamina = 50; f.At(struck - 12, 0, kDodge); f.Struck(struck, a);              // 12 ticks into the dodge: no longer perfect
        CHECK(f.First() == (full && struck <= 200 ? HitOutcome::PerfectDodge : HitOutcome::Dodged) && f.Me().stamina == (full && struck <= 200 ? 50.0f : 28.0f));
    }
    Fight f({"boon_jizo_names"}); const FighterId a = f.Add({1.5f, 0}), b = f.Add({9, 0}); f.Open();
    f.Kill(10, a); f.Open(); f.F(b).position = {1.5f, 0}; f.Kill(20, b); CHECK(f.Me().stamina == 80.0f);       // a new room starts from zero
}

// The four stats that a FighterDef has no field for.
void StatsWithoutAField() {
    RunContent own; const auto add = [&](const char* id, ModStat stat, float plus, float times) { BoonDef b; b.id = id; b.mods = {{stat, plus, times}}; own.boons.push_back(b); };
    add("boon_heal", ModStat::HealOnKill, 5, 2); add("boon_dodge", ModStat::PerfectDodgeDamage, 4, 1.5f); add("boon_parry", ModStat::ParryPosture, 10, 1.2f); add("boon_brace", ModStat::BraceDamage, 5, 2);
    Fight h({"boon_heal"}, Hero(), own); const FighterId a = h.Add({1.5f, 0}); h.run.health = 50; h.Open(); h.Cut(5, a); CHECK(h.Me().health == 50.0f); h.Kill(10, a); CHECK(h.Me().health == 60.0f && h.run.health == 60.0f);
    h.w.FindMutable(0)->health = 95; const FighterId late = h.Add({1.5f, 0}); h.Kill(20, late); CHECK(h.Me().health == 100.0f);
    for (const Tick cut : {96, 97}) { Fight f({"boon_dodge"}, Hero(), own); const FighterId b = f.Add({1.5f, 0}); f.Open(); DodgePerfectly(f, b); CHECK(Near(f.Cut(cut, b).x, cut == 96 ? 21.0f : 10.0f)); }
    Fight p({"boon_parry"}, Hero(), own); const FighterId c = p.Add({1.5f, 0}); p.Open(); p.To(4); p.w.Submit(c, Attack("normal", kLeft)); p.To(8); p.w.Submit(0, kGuard); p.To(10); CHECK(p.First() == HitOutcome::Parried && Near(p.F(c).posture, 60.0f));
    Fight s({"boon_brace"}, Hero(), own); const FighterId d = s.Add({1.5f, 0}); s.Open(); BraceCharge(s, d); CHECK(Near(s.F(d).health, 50.0f));
}

void OutsideAFight() {
    Fight f({"boon_unknown", "boon_ferry_coin"}); f.run.health = 250; f.Open(); CHECK(f.Me().health == 100.0f && f.run.health == 100.0f && !f.boons.Warded() && !f.boons.Afterimage() && f.boons.Marked() == kNoFighter);
    CombatWorld empty; f.boons.EnterRoom(empty, 0); empty.Step(true); f.boons.EnterRoom(empty, kNoFighter); empty.Step(true);      // no player: nothing to do, and no crash
}

}  // namespace

int main() {
    EveryBehaviourIsImplemented();
    ShadowCounter(); Backstab(); DustVeil(); Afterimage(); SecondStep(); HarvestStep(); ShadowStitch();
    SpearTip(); Rooted(); FollowThrough(); Pinning(); Skewer(); SplitGuard(); BraceRiposte(); BraceAdvance(); BraceShock();
    LastEmber(); GrudgeMark(); FerryCoin(); BorrowedBreath(); CorpseFire(); BloodRush(); SharedWound();
    JizoBib(); JizoLantern(); JizoNames();
    StatsWithoutAField(); OutsideAFight();
    return Report("combat_boons");
}
