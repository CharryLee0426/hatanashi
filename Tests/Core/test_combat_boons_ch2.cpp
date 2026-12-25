// The five boons that chapter 2 adds, each with it and without it and just outside its limits, and what the rules of chapter 2 make of
// the older ones: balls, lanes, pots, kegs, covers, shields, hooks, ropes and shoves, harm that is nobody's, and people who lie down.
#include "BoonFight.h"
#include "Shipped2.h"
using namespace boon_fight;

namespace {

struct Duel : Fight { explicit Duel(std::vector<std::string> owned, const FighterDef& hero = Hero()) : Fight(std::move(owned), hero, Both()) {} };
FighterDef Walker(float dodge = 3.6f) { FighterDef d = Hero(); d.dodgeDistance = dodge; return d; }
PropDef Cover(Vec2 at, float radius = 0.7f) { PropDef p; p.at = at; p.radius = radius; p.tag = "cover"; return p; }
PropDef Keg(Vec2 at) { PropDef p; p.kind = PropKind::Keg; p.at = at; p.radius = 0.35f; p.hits = 1; p.damage = 30; p.postureDamage = 50; p.blast = {3.0f, 0, 60, 0.0f}; p.tag = "keg"; return p; }
PropDef Pot(Vec2 at, FighterId thrower, Tick fuse = 45, float kick = 5.0f) {
    PropDef p; p.kind = PropKind::Pot; p.at = at; p.radius = 0.35f; p.carrier = thrower; p.damage = 20; p.postureDamage = 40; p.blast = {2.3f, 0, fuse, kick}; p.tag = "pot";
    return p;
}
HazardDef Lane(Vec2 from, Vec2 to, float radius, FighterId owner, Tick warn = 5, Tick active = 20) {
    HazardDef h; h.lane = true; h.from = from; h.to = to; h.radius = radius; h.warn = warn; h.active = active; h.damage = 24; h.postureDamage = 34; h.telegraph = Telegraph::Projectile; h.blockOnly = true; h.owner = owner; h.cause = "volley";
    return h;
}
int Count(const Duel& f, const char* cause, FighterId target) { int n = 0; for (const CombatEvent& e : f.w.Events()) n += e.moveId == cause && e.target == target; return n; }

// ---- The five new ones ------------------------------------------------------------------------------------------------------------

// A shot along y = aside, loosed from the right. Returns the tick on which it went by, or 0.
Tick Brush(Duel& f, FighterId shooter, Tick until = 40) {
    f.w.Submit(shooter, Attack("shot", kLeft));
    while (f.w.Now() < until && !f.boons.Grazed()) f.w.Step(true);
    return f.boons.Grazed() ? f.w.Now() : 0;
}

void PowderCount() {
    for (const float aside : {0.51f, 0.99f, -0.99f, 1.01f}) {                              // his body and the ball are 0.5 m together
        Duel f({"boon_powder_count"}); const FighterId near = f.Add({1.5f, -1.2f * (aside > 0 ? 1.0f : -1.0f)}), gunner = f.Add({8, aside}); f.Open();
        const Tick by = Brush(f, gunner);
        CHECK((by > 0) == (std::fabs(aside) < 1.0f) && f.Me().health == 100.0f);
        CHECK(Near(f.Cut(f.w.Now() + 5, near).x, by > 0 ? 14.0f : 10.0f) && !f.boons.Grazed());
        CHECK(Near(f.Cut(f.w.Now() + 5, near).x, 10.0f));                                   // the next hit only
    }
    for (const Tick later : {90, 91}) {
        Duel f({"boon_powder_count"}); const FighterId near = f.Add({1.5f, -0.5f}), gunner = f.Add({8, 0.8f}); f.Open();
        const Tick by = Brush(f, gunner); CHECK(by > 0 && Near(f.Cut(by + later, near).x, later == 90 ? 14.0f : 10.0f));
    }
    {   // off, nothing happens
        Duel f({}); const FighterId near = f.Add({1.5f, -0.5f}), gunner = f.Add({8, 0.8f}); f.Open(); CHECK(Brush(f, gunner) == 0 && Near(f.Cut(45, near).x, 10.0f));
    }
    {   // a ball that hits him, or that he takes on his guard, has not gone by; one that he dodges has
        for (const int answer : {0, 1, 2}) {
            Duel f({"boon_powder_count"}); const FighterId gunner = f.Add({8, 0}); f.Open(); f.w.Submit(gunner, Attack("shot", kLeft)); f.To(8);
            if (answer > 0) f.w.Submit(0, answer == 1 ? kGuard : kDodge);
            bool went = false; HitOutcome what = HitOutcome::Miss; while (f.w.Now() < 40) { f.w.Step(true); went |= f.boons.Grazed(); if (f.Count("shot")) what = f.First(); }
            CHECK(went == (answer == 2) && what == (answer == 0 ? HitOutcome::Hit : answer == 1 ? HitOutcome::Parried : HitOutcome::PerfectDodge));
        }
    }
    {   // nor has one that ends at a cover before it reaches him; one that ends behind him, even on the same step, has
        Duel f({"boon_powder_count"}); const FighterId gunner = f.Add({8, 0.8f}); f.w.AddProp(Cover({2, 0.8f})); f.Open(); CHECK(Brush(f, gunner) == 0);
        Duel g({"boon_powder_count"}); const FighterId other = g.Add({8, 0.8f}); g.w.AddProp(Cover({-0.3f, 0.8f}, 0.3f)); g.Open(); CHECK(Brush(g, other) > 0 && g.w.Projectiles().empty());
        Duel h({"boon_powder_count"}); FighterDef blind = Enemy(); blind.moves[4].harmsAll = true; const FighterId third = h.Add({8, 0.8f}, blind); h.Add({0.5f, 0.8f}); h.Open(); CHECK(Brush(h, third) == 0);       // a body has caught it
    }
    {   // one blow is one hit, whoever stands in it; a blow into the air or on a guard is none
        Duel f({"boon_powder_count"}); const FighterId a = f.Add({1.5f, 0.3f}), b = f.Add({1.5f, -0.3f}), gunner = f.Add({8, 0.9f}); f.Open(); const Tick by = Brush(f, gunner);
        f.At(by + 2, 0, Attack("move_cut", kLeft)); f.To(by + 8); CHECK(f.boons.Grazed());
        f.w.Submit(a, kGuard); f.w.Submit(b, kGuard); f.To(by + 25); f.F(a).facing = f.F(b).facing = kLeft; f.At(by + 26, 0, Attack("move_cut")); f.To(by + 30);
        CHECK(f.F(a).health == 100.0f && f.boons.Grazed());
        f.w.Submit(a, {CommandKind::ReleaseGuard, {}, {}}); f.w.Submit(b, {CommandKind::ReleaseGuard, {}, {}}); f.To(by + 40); f.Cut(by + 45, a);
        CHECK(Near(f.F(a).health, 86.0f) && Near(f.F(b).health, 86.0f)); f.Cut(by + 55, a); CHECK(Near(f.F(a).health, 76.0f) && Near(f.F(b).health, 76.0f));
    }
    for (const float middle : {2.9f, 3.1f, 2.2f}) {                                         // the edge of a volley 0.9 m from him, 1.1 m, and so near that it takes him along
        Duel f({"boon_powder_count"}); const FighterId near = f.Add({1.5f, -0.5f}); f.w.AddHazard(Lane({-9, middle}, {9, middle}, 2.0f, middle == 2.9f ? near : kNoFighter)); f.Open();
        Tick last = 0; bool hurt = false; for (Tick t = 1; t < 40; ++t) { f.To(t); hurt |= f.Me().health < 100.0f; if (f.boons.Grazed()) last = t; }
        CHECK(hurt == (middle == 2.2f) && (last > 0) == (middle == 2.9f));
        if (middle == 2.9f) CHECK(Near(f.Cut(24 + 90, near).x, 14.0f));                     // it burns on the ticks 6 to 25; on the last one it is gone already when boons are asked
    }
    for (const int stops : {0, 1, 2, 3}) for (const float away : {0.45f, 0.75f, -0.45f}) for (int phase = 0; phase < 100; phase += 3) {      // a ball that something has stopped before it was level with him, whatever stopped it and wherever the step began; 1 m further on it has gone by
        Duel f({"boon_powder_count"}); const FighterId gunner = f.Add({8 + 0.01f * static_cast<float>(phase), 0.8f}); f.Open();
        if (stops == 1) f.w.AddProp(Cover({away, 0.8f}, 0.3f));
        if (stops == 2) { f.w.AddProp(Keg({away, 0.8f})); f.w.AddHazard(Lane({away, 5}, {away, 0.75f}, 0.1f, kNoFighter, 1, 1)); f.To(2); CHECK(f.w.Props()[0].fuseEnds > 0); }      // it burns already, so nobody hears of the hit
        if (stops == 3) { PropDef worn = Cover({away, 0.8f}, 0.3f); worn.hits = 1; f.w.AddProp(worn); f.w.AddHazard(Lane({away, 5}, {away, 0.75f}, 0.1f, kNoFighter, 1, 40)); f.To(3); CHECK(f.w.Props()[0].falls > 0); }      // a volley has worn it through, and it still stands
        f.w.Submit(gunner, Attack("shot", kLeft)); bool went = false, flew = false;
        while (f.w.Now() < 30) {
            if (stops == 0) for (const Projectile& p : std::vector<Projectile>(f.w.Projectiles())) if (p.position.x - away <= 1.0f) f.w.RemoveProjectile(p.id, p.position.x - away);      // as the engine does with a wall
            f.w.Step(true); went |= f.boons.Grazed(); flew |= !f.w.Projectiles().empty();
        }
        CHECK(flew && f.w.Projectiles().empty() && f.Me().health == 100.0f && went == (away < 0.0f));
    }
    for (const Tick from : {12, 13, 14}) {                                                  // 收割步: a volley goes through him from its first tick to its last, 6 to 25, or he is up again one tick too early
        Duel f({"boon_powder_count", "boon_harvest_step"}); const FighterId weak = f.Add({1.5f, 0}), near = f.Add({1.5f, 0.6f}); f.Open(); f.Kill(2, weak); const Tick lit = from + 7;
        f.At(from, 0, kDodge); f.w.AddHazard(Lane({-9, 0}, {9, 0}, 1.0f, near, lit - from, 12 + (from == 14))); bool early = false;
        const Tick last = lit + 12 + (from == 14); while (f.w.Now() < last - 1) { f.w.Step(true); early |= f.boons.Grazed(); }
        CHECK(!early && f.Me().phase == Phase::Dodge && f.Me().health == 100.0f && !f.w.Hazards().empty()); (void)near;
        f.To(last); CHECK(f.w.Hazards().empty() && f.boons.Grazed() && f.Me().health == 100.0f);
    }
    {   // one that catches him on its last tick has not, and neither has a ball that only just touches him
        Duel f({"boon_powder_count"}, Walker(0)); f.Open(); f.At(5, 0, kDodge); f.w.AddHazard(Lane({-9, 0}, {9, 0}, 1.0f, kNoFighter, 2, 14)); f.To(20); CHECK(f.Me().health == 100.0f && !f.w.Hazards().empty());
        f.To(21); CHECK(f.Me().health == 76.0f && f.w.Hazards().empty()); while (f.w.Now() < 40) { CHECK(!f.boons.Grazed()); f.w.Step(true); }
        Duel g({"boon_powder_count"}); const FighterId gunner = g.Add({8, 0.5f}); g.Open(); CHECK(Brush(g, gunner) == 0 && g.Me().health == 90.0f);
    }
    {   // behind a cover nothing goes by
        Duel f({"boon_powder_count"}); f.w.AddHazard(Lane({9, 2.9f}, {-9, 2.9f}, 2.0f, kNoFighter)); f.w.AddProp(Cover({1, 0})); f.Open(); for (Tick t = 1; t < 40; ++t) { f.To(t); CHECK(!f.boons.Grazed()); }
    }
}

void GapRunner() {
    for (const bool owned : {true, false}) for (const float away : {5.95f, 6.05f}) {
        FighterDef slow = Enemy(); slow.moves[1].startup = 30; slow.moves.push_back(Swing("reload", Telegraph::Normal, 0, 0)); slow.moves.back().startup = 30;
        Duel f(owned ? std::vector<std::string>{"boon_gap_runner"} : std::vector<std::string>{}); const FighterId a = f.Add({away, 0}, slow); f.Open();
        const auto speed = [&](Tick tick) { f.Me().position = {0, 0}; f.At(tick, 0, Walk(kUp)); return f.Me().desiredVelocity.y; };
        const float free = owned ? 5.31f : 4.5f, watched = owned && away > 6.0f ? 5.31f : 4.5f;
        CHECK(Near(speed(1), free)); f.At(5, a, Attack("heavy", kUp)); CHECK(Near(speed(6), watched)); CHECK(Near(speed(20), watched)); f.To(36); CHECK(f.F(a).phase != Phase::Startup && Near(speed(38), free));
        f.At(50, a, Attack("reload", kUp)); CHECK(f.F(a).phase == Phase::Startup && Near(speed(52), free));      // whoever loads threatens nobody
        f.At(100, a, Attack("heavy", kUp)); f.F(a).health = 0; CHECK(Near(speed(104), free));                    // nor does a dead man
    }
    Duel f({"boon_gap_runner"}, Walker()); f.Add({20, 0}); f.Open(); f.At(1, 0, kDodge); f.To(27); CHECK(Near(f.Me().position.y, 3.6f, 0.01f));      // a dodge goes as far as ever
    // While the way is clear, seven tenths of a ball and of a blast reach him, but the whole of a volley and of a blow; and the whole of everything once somebody near him begins one.
    for (const bool owned : {true, false}) for (const bool watched : {false, true}) for (const char what : {'s', 'k', 'v', 'b'}) {
        FighterDef slow = Enemy(); slow.moves[1].startup = 60;
        Duel g(owned ? std::vector<std::string>{"boon_gap_runner"} : std::vector<std::string>{}); const FighterId gunner = g.Add({what == 'b' ? 1.5f : 8.0f, 0}), other = g.Add({0, 5}, slow); g.Open();
        if (watched) g.At(2, other, Attack("heavy", kUp));
        if (what == 's') g.At(10, gunner, Attack("shot", kLeft));
        if (what == 'k') { g.To(3); g.w.AddProp(Pot({1.5f, 0}, gunner, 10)); }
        if (what == 'v') { g.To(3); g.w.AddHazard(Lane({-9, 0}, {9, 0}, 1.0f, kNoFighter)); }
        if (what == 'b') { g.To(3); g.Struck(12, gunner, "undodgeable"); }
        g.To(40); const float whole = what == 'k' ? 20.0f : what == 'v' ? 24.0f : 10.0f;
        CHECK(Near(100.0f - g.Me().health, owned && !watched && (what == 's' || what == 'k') ? whole * 0.7f : whole));
    }
}

void CoverBreath() {
    FighterDef hero = Hero(); hero.staminaRegenPerSecond = 30;
    for (const bool owned : {true, false}) for (const float away : {1.89f, 1.91f}) {
        Duel f(owned ? std::vector<std::string>{"boon_cover_breath"} : std::vector<std::string>{}, hero); const PropId cover = f.w.AddProp(Cover({0, away})); f.w.AddProp(Cover({0, -1.0f - away})); f.Open(); f.Me().stamina = 10;
        f.To(60); const bool leaning = owned && away < 1.9f; CHECK(Near(f.Me().stamina, leaning ? 52.0f : 40.0f, 0.01f));
        f.w.RemoveProp(cover); f.To(61); f.Me().stamina = 10; f.To(121); CHECK(Near(f.Me().stamina, 40.0f, 0.01f));      // it is gone, and so is the shelter
    }
    for (const bool owned : {true, false}) for (const float away : {1.89f, 1.91f}) for (const char* blow : {"normal", "undodgeable"}) {      // it takes three tenths of whatever hurts him there, until it is gone
        Duel f(owned ? std::vector<std::string>{"boon_cover_breath"} : std::vector<std::string>{}, hero); const PropId cover = f.w.AddProp(Cover({0, away})); const FighterId a = f.Add({1.5f, 0}); f.Open();
        f.Struck(20, a, blow); CHECK(Near(f.Me().health, owned && away < 1.9f ? 93.0f : 90.0f));
        const float before = f.Me().health; f.w.RemoveProp(cover); f.To(100); f.Struck(120, a, blow); CHECK(Near(f.Me().health, before - 10.0f));
    }
    {   // two covers are no better than one, and neither a keg nor the shield of an enemy is one
        Duel f({"boon_cover_breath"}, hero); f.w.AddProp(Cover({0, 1})); f.w.AddProp(Cover({0, -1})); f.Open(); f.Me().stamina = 10; f.To(60); CHECK(Near(f.Me().stamina, 52.0f, 0.01f));
        FighterDef bearer = Enemy(); bearer.cover = {0.7f, 6};
        Duel g({"boon_cover_breath"}, hero); g.Add({1.5f, 0}, bearer); g.w.AddProp(Keg({0, 1})); g.Open(); CHECK(g.w.Props().size() == 2); g.Me().stamina = 10; g.To(60); CHECK(Near(g.Me().stamina, 40.0f, 0.01f));
    }
    Duel f({"boon_cover_breath"}, hero); f.w.AddProp(Cover({0, 1})); f.Open(); f.Me().stamina = 10; f.w.Submit(0, kGuard); f.To(60); CHECK(f.Me().stamina == 10.0f);       // behind a raised guard nobody breathes
}

void BraceCharge(Duel& f, FighterId a, Tick tick = 20) { f.w.Submit(0, kBrace); f.Struck(tick, a, "charge"); CHECK(f.First() == HitOutcome::Braced && f.Me().phase == Phase::Brace); }

void BracePowder() {
    for (const bool owned : {true, false}) {
        Duel f(owned ? std::vector<std::string>{"boon_brace_powder"} : std::vector<std::string>{}); const FighterId a = f.Add({1.5f, 0}), inside = f.Add({1.5f, 1.89f}), outside = f.Add({1.5f, -1.91f}); f.Open();
        BraceCharge(f, a); CHECK(f.F(a).health == 80.0f && f.w.Hazards().size() == (owned ? 1u : 0u));                    // 20 is what the spear itself does
        std::vector<Tick> burnt; while (f.w.Now() < 260) { f.w.Step(true); if (Count(f, "brace_fire", inside)) burnt.push_back(f.w.Now()); }
        CHECK(burnt == (owned ? std::vector<Tick>{21, 51, 81, 111, 141, 171} : std::vector<Tick>{}));
        CHECK(Near(f.F(a).health, owned ? 62.0f : 80.0f) && Near(f.F(inside).health, owned ? 82.0f : 100.0f) && f.F(outside).health == 100.0f);
        CHECK(f.Me().health == 100.0f && f.F(inside).posture == 0.0f && f.w.Hazards().empty());                            // he stands at the edge of it himself
    }
    {   // it does not interrupt anybody, not even a dodge; whoever burns to death is his kill
        Duel f({"boon_brace_powder", "boon_jizo_names"}, Walker()); const FighterId a = f.Add({1.5f, 0}), b = f.Add({2.5f, 0.5f}, Walker(0)), c = f.Add({2.5f, -0.5f}); f.run.health = 50; f.Open(); BraceCharge(f, a);
        f.F(a).health = f.F(c).health = 2; f.F(b).phase = Phase::Idle; f.w.Submit(b, kDodge); f.To(21);
        CHECK(f.F(b).phase == Phase::Dodge && f.F(b).health == 97.0f && f.F(a).phase == Phase::Dead && f.F(c).phase == Phase::Dead && f.Me().health == 56.0f);
    }
    {   // two charges, two fires; powder that stands in one goes off, and spares nobody
        Duel f({"boon_brace_powder"}); const FighterId a = f.Add({1.5f, 0}); f.w.AddProp(Keg({2.5f, 0})); f.Open(); BraceCharge(f, a); f.F(a).phase = Phase::Idle; BraceCharge(f, a, 40);
        f.To(60); CHECK(f.F(a).health == 100.0f - 40.0f - 9.0f && f.w.Hazards().size() == 3);
        f.To(90); CHECK(f.w.Props().empty() && f.Me().health == 70.0f);
    }
}

// A pot lies in front of him, and he sends it 5 m on. The first enemy stands `away` from where it goes off.
struct Kick { float health, posture, mine; float radius; };
Kick KickPot(bool owned, float away, float kick = 5.0f, bool twice = false) {
    Duel f(owned ? std::vector<std::string>{"boon_return_fire"} : std::vector<std::string>{}); const FighterId thrower = f.Add({30, 0}), foe = f.Add({1.5f + kick, away}, Enemy()); f.Open();
    f.w.AddProp(Pot({1.5f, 0}, thrower, 45, kick)); f.At(2, 0, Attack("move_cut")); f.To(3);
    if (twice) { f.To(24); f.Me().position = {kick, 0}; f.F(foe).position.x += kick; f.At(25, 0, Attack("move_cut")); f.To(26); }
    CHECK(f.w.Hazards().size() == 1); const float radius = f.w.Hazards().empty() ? 0.0f : f.w.Hazards()[0].def.radius;
    f.To(60); CHECK(f.w.Props().empty());
    return {f.F(foe).health, f.F(foe).posture, f.Me().health, radius};
}

void ReturnFire() {
    for (const float away : {0.0f, 2.69f, 2.71f, 3.29f, 3.31f}) {                              // to the edge of his body it is 0.4 m less
        const Kick on = KickPot(true, away), off = KickPot(false, away);
        CHECK(on.health == (away < 3.3f ? 70.0f : 100.0f) && on.posture == (away < 3.3f ? 40.0f : 0.0f) && Near(on.radius, 2.9f));
        CHECK(off.health == (away < 2.7f ? 80.0f : 100.0f) && off.posture == (away < 2.7f ? 40.0f : 0.0f) && off.radius == 2.3f);
    }
    const Kick twice = KickPot(true, 0, 3.0f, true); CHECK(Near(twice.radius, 2.9f) && twice.health == 70.0f);              // kicked again it grows no more
    const Kick own = KickPot(true, 9, 1.6f), without = KickPot(false, 9, 1.6f);              // 3.1 m from him: only the wider one reaches him, and it is no harder on him
    CHECK(own.mine == 80.0f && without.mine == 100.0f);
    Duel f({"boon_return_fire"}); const FighterId thrower = f.Add({2.0f, 0}); f.Open(); f.w.AddProp(Pot({1.5f, 0}, thrower)); f.To(60); CHECK(f.F(thrower).health == 80.0f && f.Me().health == 80.0f);      // one that he has not touched is as it was
    int pots = 0;
    const JsonValue json = Parse(ReadData("enemies/chapter2.json"));
    for (const JsonValue& one : json.Find("enemies")->array) { EnemyDef e; Good(LoadEnemy(one, e)); for (const MoveDef& m : e.fighter.moves) if (m.blast.radius > 0.0f) { ++pots; CHECK(m.blast.radius == 2.3f); } }        // the text says so
    CHECK(pots > 0);
}

// Three of the older ones have other numbers from chapter 2 on, and chapter 1 keeps those it had, also for an ashigaru who comes back to it.
void OtherNumbersLater() {
    for (const char* chapter : {"ch1", "ch2", ""}) {
        const bool later = std::string_view(chapter) == "ch2";
        {   // 回枪
            Duel f({"boon_brace_riposte"}); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}); f.run.health = 50; f.Open(); BraceCharge(f, a); CHECK(f.Me().health == (later ? 58.0f : 50.0f)); f.F(a).phase = Phase::Idle; BraceCharge(f, a, 40); CHECK(f.Me().health == (later ? 58.0f : 50.0f));       // once in a room
            Duel g({"boon_brace_riposte"}); g.run.chapterId = chapter; const FighterId b = g.Add({1.5f, 0}); g.run.health = 98; g.Open(); BraceCharge(g, b); CHECK(g.Me().health == (later ? 100.0f : 98.0f));
            Duel h({"boon_brace_advance"}); h.run.chapterId = chapter; const FighterId c = h.Add({1.5f, 0}); h.run.health = 50; h.Open(); BraceCharge(h, c); CHECK(h.Me().health == 50.0f);      // only with it
        }
        {   // 记仇: what he does to the marked man, with the blade and with the braced spear, and what his death gives
            Duel f({"boon_grudge_mark"}); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}); f.run.health = 60; f.Open(); f.Struck(10, a); CHECK(f.boons.Marked() == a && f.Me().health == 50.0f);
            CHECK(Near(f.Cut(60, a).x, later ? 11.5f : 13.0f)); const float before = f.F(a).health; f.To(80); BraceCharge(f, a, 100); CHECK(Near(before - f.F(a).health, later ? 23.0f : 26.0f));
            f.w.Submit(0, {CommandKind::ReleaseGuard, {}, {}}); f.To(110); f.Kill(120, a); CHECK(Near(f.Me().health, later ? 53.0f : 55.0f));
        }
        {   // 共业: what he has suffered, half as much again or just as much
            Duel f({"boon_grudge_mark", "boon_shared_wound"}); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Struck(10, a); CHECK(f.F(a).health == 100.0f); f.Struck(30, a); CHECK(f.Me().health == 80.0f && Near(f.F(a).health, later ? 90.0f : 85.0f));
        }
        for (const char* const who : {"enemy_x", "boss_x"}) for (const Tick again : {599, 600}) {   // 影缝: a boss is caught once in ten seconds, everybody else each time; whoever else touches the image meanwhile is caught
            FighterDef quick = Walker(); quick.staminaRegenPerSecond = 100;
            Duel f({"boon_afterimage", "boon_shadow_stitch"}, quick); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}, Enemy(who)), b = f.Add({-1.5f, 0}); f.Open();
            const auto touch = [&](Tick at) {
                f.To(at - 30); f.Me().position = {0, 0}; f.Me().phase = Phase::Idle; f.w.Submit(0, kDodge); f.To(at - 6);
                for (const FighterId id : {a, b}) { f.F(id).position = {id == a ? 1.5f : -1.5f, 0}; f.F(id).health = 100.0f; f.F(id).posture = 0.0f; f.F(id).phase = Phase::Idle; f.w.Submit(id, Attack("normal", id == a ? kLeft : kRight)); }
                f.To(at);
            };
            touch(40); CHECK(f.F(a).health == 85.0f && f.F(b).health == 100.0f);
            touch(40 + again); const bool wary = later && who[0] == 'b' && again < 600; CHECK(f.F(a).health == (wary ? 100.0f : 85.0f) && f.F(b).health == (wary ? 85.0f : 100.0f));
        }
        for (const int coins : {59, 60, 119, 120}) {   // 渡钱
            Duel f({"boon_ferry_coin"}); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}); f.run.health = 5; f.run.coins = coins; f.Open(); f.Struck(10, a);
            const bool lives = coins >= (later ? 120 : 60); CHECK(f.Me().health == (lives ? 20.0f : 0.0f) && f.run.coins == (lives ? 0 : coins));
        }
    }
    // The texts say so, each in its chapter.
    Profile peasant, ashigaru = Ashigaru(), nobody = Ashigaru();
    CHECK(RunDirector(Both(), peasant).Begin("ch1", 1).ok && RunDirector(Both(), ashigaru).Begin("ch2", 1).ok);
    int changed = 0;
    for (const BoonDef& b : Both().boons) {
        const std::string &first = BoonText(Both(), peasant, b), &later = BoonText(Both(), ashigaru, b);
        CHECK(&first == &b.description && &BoonText(Both(), nobody, b) == &b.description && (b.laterDescription.empty() ? &later == &b.description : &later == &b.laterDescription && later != first));
        changed += !b.laterDescription.empty();
        const auto says = [&](const char* id, const char* before, const char* after) { if (b.id == id) CHECK(first.find(before) != std::string::npos && first.find(after) == std::string::npos && later.find(after) != std::string::npos); };
        says("boon_grudge_mark", "提高 30%；在此期间将其击杀，恢复 5 点", "提高 15%；在此期间将其击杀，恢复 3 点"); says("boon_ferry_coin", " 60 文", " 120 文"); says("boon_shared_wound", " 150% ", " 100% "); says("boon_shadow_stitch", "首领也会中招；", "首领也会中招，但每 10 秒至多一次；"); says("boon_brace_riposte", "接出一次攻击。这次攻击没有起手动作，也不消耗气力。", "每间房第一次架枪迎击成功，恢复 8 点生命。");
    }
    CHECK(changed == 5);
}

// The numbers on the five cards of this chapter are those that the tests above count with.
void WhatIsWritten() {
    const auto tells = [](const char* id, const std::vector<float>& numbers) { return Tells(Boon(Both(), id).description, numbers); };
    CHECK(tells("boon_powder_count", {1, 1.5f, 40}) && tells("boon_gap_runner", {6, 18, 30}) && tells("boon_cover_breath", {1.2f, 40, 30}) && tells("boon_brace_powder", {3, 1.5f, 0.5f, 3}) && tells("boon_return_fire", {2.3f, 2.9f, 50}));
}

// ---- The older ones under the new rules ----------------------------------------------------------------------------------------------

std::vector<std::string> Everything() { std::vector<std::string> ids; for (const BoonDef& b : Both().boons) if (b.id != "boon_jizo_bib" && b.id != "boon_ferry_coin") ids.push_back(b.id); return ids; }

// Harm that nobody is to blame for is held against nobody.
void NobodysHarm() {
    Duel f({"boon_grudge_mark", "boon_shared_wound"}); const FighterId a = f.Add({3, 3}); f.Open();
    f.w.AddHazard(Lane({-9, 0}, {9, 0}, 1.0f, kNoFighter)); f.To(10); CHECK(f.Me().health == 76.0f && f.boons.Marked() == kNoFighter && f.F(a).health == 100.0f);
    f.w.AddHazard(Lane({-9, 0}, {9, 0}, 1.0f, a, 1, 1)); f.To(20); CHECK(f.Me().health == 52.0f && f.boons.Marked() == a && f.F(a).health == 100.0f);       // a volley with a master is
    f.w.AddHazard(Lane({-9, 0}, {9, 0}, 1.0f, kNoFighter, 1, 1)); f.To(30); CHECK(f.Me().health == 28.0f && f.boons.Marked() == a && f.F(a).health == 100.0f);      // and nobody's wrong is not shared
    Duel g({"boon_grudge_mark"}); const FighterId b = g.Add({9, 9}); g.Open(); g.w.AddProp(Pot({1.5f, 0}, b, 45, 1.0f)); g.At(2, 0, Attack("move_cut")); g.To(60); CHECK(g.Me().health == 80.0f && g.boons.Marked() == kNoFighter);      // his own pot
}

// A pot, a keg and a fire are no blows: with every boon there is they do what they say, and only a death counts as his.
void ThingsAreNoBlows() {
    for (const bool keg : {false, true}) {
        Duel f(Everything()); const FighterId a = f.Add({1.5f + (keg ? 0.0f : 5.0f), 0.5f}), behind = f.Add({1.5f + (keg ? 0.0f : 5.0f), 3.6f}), thrower = f.Add({30, 0}); f.run.health = 20; f.Open();
        f.Me().health = 20; f.F(a).position.y = 1.2f;
        f.w.AddProp(keg ? Keg({1.2f, -0.6f}) : Pot({1.2f, -0.6f}, thrower)); f.At(2, 0, Attack("move_cut", Vec2{1.2f, -0.6f})); f.To(5);
        const float before = f.F(a).health; CHECK(before == 100.0f); f.Me().position = {-9, 0}; if (!keg) f.F(a).position = f.F(behind).position = f.w.Hazards()[0].def.from + Vec2{0, 1}; f.F(behind).position = f.w.Hazards()[0].def.from + Vec2{0, keg ? 3.5f : 3.4f};
        f.To(90); CHECK(f.F(a).health == 70.0f && f.F(behind).health == 100.0f && f.F(a).posture == (keg ? 50.0f : 40.0f) && f.F(a).moveScale == 1.0f && f.boons.Marked() == kNoFighter);
    }
    Duel f({"boon_jizo_names", "boon_corpse_fire"}); const FighterId a = f.Add({6.5f, 0}), b = f.Add({6.5f, 1}), c = f.Add({6.5f, 3}); f.run.health = 50; f.Open(); f.F(a).health = f.F(b).health = 1;
    f.w.AddProp(Pot({1.5f, 0}, c)); f.At(2, 0, Attack("move_cut")); f.To(60); CHECK(f.F(a).phase == Phase::Dead && f.F(b).phase == Phase::Dead && f.Me().health == 56.0f); f.To(90); CHECK(f.F(c).health == 85.0f);
}

void NewRulesForDodges() {
    int missed = 0;
    {   // 残影 draws a pot to where it stands, and nobody loads his gun at it
        FighterDef foe = Enemy(); foe.moves.push_back(Swing("throw", Telegraph::Unparryable, 20, 40)); foe.moves.back().range = 12; foe.moves.back().blast = {2.3f, 20, 45, 5.0f}; foe.moves.push_back(Swing("reload", Telegraph::Normal, 0, 0));
        for (const bool owned : {true, false}) {
            Duel f(owned ? std::vector<std::string>{"boon_afterimage"} : std::vector<std::string>{}, Walker()); const FighterId a = f.Add({6, 0}, foe); f.Open(); f.At(1, 0, kDodge); f.To(9);
            f.w.Submit(a, {CommandKind::Attack, f.Me().position - f.F(a).position, "throw", OrderKind::None, Length(f.Me().position - f.F(a).position)}); f.To(16);
            CHECK(f.w.Props().size() == 1 && (Length(f.w.Props()[0].def.at) < 0.01f) == owned);
            f.At(25, a, Attack("reload", kUp)); CHECK(f.F(a).facing.y == 1.0f);
        }
    }
    for (const char* const who : {"enemy_x", "boss_x"}) for (const int what : {0, 1, 2, 3, 4}) {      // 影缝: a pot on the image; a volley over it for twenty ticks, or for one and from the very spot; a circle of one tick that harms nobody, and one that does
        Duel f({"boon_afterimage", "boon_shadow_stitch"}, Walker(6)); const FighterId a = f.Add({9, 9}, Enemy(who)); f.Open(); f.At(1, 0, kDodge); f.To(30);
        HazardDef circle; circle.radius = 2; circle.warn = 5; circle.active = 1; circle.damage = what == 4 ? 5.0f : 0.0f; circle.owner = a; circle.cause = "circle";
        if (what == 0) f.w.AddProp(Pot({1, 0}, a, 10)); else f.w.AddHazard(what > 2 ? circle : Lane({what == 1 ? 9.0f : 0.0f, 0}, {-9, 0}, 0.5f, a, 5, what == 1 ? 20 : 1));
        f.To(70); const bool caught = what == 0 || what == 4; CHECK(f.F(a).health == (caught ? 85.0f : 100.0f) && f.F(a).posture == (caught ? 25.0f : 0.0f) && f.Me().health == 100.0f);
    }
    for (const int breaks : {0, 99}) for (const bool flash : {false, true}) {                 // a shot over the image, or the fire at the muzzle: of a big gun, which smashes covers, neither springs it
        FighterDef gunner = Enemy("boss_x"); gunner.moves.push_back(Swing("gun", Telegraph::Heavy, 30, 50)); gunner.moves.back().range = 10; gunner.moves.back().breaks = breaks;
        Duel f({"boon_afterimage", "boon_shadow_stitch"}, Walker(6)); const FighterId a = f.Add(flash ? Vec2{9, 9} : Vec2{5, 0}, gunner); f.Open(); f.At(1, 0, kDodge); f.To(30); f.Me().position = {-20, 0};
        HazardDef fire; fire.from = fire.to = {1, 0}; fire.radius = 3; fire.warn = 5; fire.active = 1; fire.damage = 5; fire.owner = a; fire.cause = "gun";
        if (flash) f.w.AddHazard(fire); else f.w.Submit(a, Attack("gun", kLeft));
        f.To(60); CHECK(f.F(a).health == (breaks ? 100.0f : 85.0f) && f.F(a).posture == (breaks ? 0.0f : 25.0f));
    }
    {   // whoever holds a bundle in front of him is safe from it until it breaks; meanwhile it takes the next one, also on the same tick
        FighterDef bearer = Enemy(); bearer.cover = {0.7f, 6};
        Duel f({"boon_afterimage", "boon_shadow_stitch"}, Walker()); const FighterId a = f.Add({1.5f, 0}, bearer), b = f.Add({-1.5f, 0}); f.Open(); f.At(1, 0, kDodge); f.Struck(20, a); CHECK(f.F(a).posture == 0.0f && f.F(a).phase != Phase::Stagger);
        f.To(34); f.w.Submit(a, Attack("normal", kLeft)); f.w.Submit(b, Attack("normal", kRight)); f.To(40); CHECK(f.F(a).posture == 0.0f && f.F(b).health == 85.0f && f.F(b).phase == Phase::Stagger);
        f.w.RemoveProp(f.w.Props()[0].id); f.F(a).position = f.Me().position + Vec2{1.5f, 0}; f.At(120, 0, {CommandKind::Dodge, kUp, {}}); f.Struck(150, a); CHECK(f.F(a).coverHits == 0 && f.F(a).health == 85.0f && f.F(a).phase == Phase::Stagger);
    }
    for (const int behind : {0, 1, 2}) for (int phase = 0; phase < 100; phase += 3) {         // a shot that ends on the very step on which it touches the image: at a cover, in him, or, an arrow where nothing stands about, as in chapter 1
        FighterDef gunner = Enemy(); gunner.moves[4].blockOnly = behind == 1;
        Duel f({"boon_afterimage", "boon_shadow_stitch"}, Walker(6)); const FighterId a = f.Add({6 + 0.01f * static_cast<float>(phase), 0}, gunner); f.Open(); f.At(1, 0, kDodge); f.To(28);
        if (behind == 0) f.w.AddProp(Cover({-0.3f, 0})); else f.Me().position = {-0.3f, 0};
        f.At(30, a, Attack("shot", kLeft)); bool caught = false; while (f.w.Now() < 50) { f.w.Step(true); caught |= f.Count("afterimage_trap") > 0; }
        CHECK(f.w.Projectiles().empty() && (behind == 2 || caught) && (f.Me().health == 100.0f) == (behind == 0)); missed += behind == 2 && !caught;
    }
    CHECK(missed > 0);
    {   // 收割步: not even a blast, of which no other dodge knows
        for (const bool owned : {true, false}) {
            Duel f(owned ? std::vector<std::string>{"boon_harvest_step"} : std::vector<std::string>{}); const FighterId weak = f.Add({1.5f, 0}), a = f.Add({9, 9}); f.Open(); f.Kill(2, weak); f.At(20, 0, kDodge); f.w.AddProp(Pot({0, 1}, a, 5)); f.To(30);
            CHECK(f.w.Props().empty() && f.Me().health == (owned ? 100.0f : 80.0f));
        }
    }
    {   // 扬尘 and 钉足 leave alone whoever lies down, and take hold of him again once he stands
        FighterDef tough = Enemy(); tough.downTicks = 600;
        Duel f({"boon_dust_veil", "boon_grudge_mark", "boon_corpse_fire", "boon_jizo_names"}, Walker()); const FighterId a = f.Add({1.5f, 0}, tough), b = f.Add({3, 0}); f.run.health = 50; f.Open();
        f.Struck(10, a); CHECK(f.boons.Marked() == a && f.Me().health == 40.0f); f.F(a).health = 1; f.Cut(40, a); CHECK(f.F(a).phase == Phase::Down && f.boons.Marked() == kNoFighter && f.Me().health == 45.0f); f.To(75); CHECK(f.F(b).health == 85.0f);
        f.At(80, 0, {CommandKind::Dodge, kRight, {}}); f.To(110); CHECK(f.F(a).moveScale == 1.0f);
        f.w.Raise(a, 0.5f); f.F(a).position = f.Me().position - Vec2{1.5f, 0}; f.At(120, 0, {CommandKind::Dodge, kLeft, {}}); f.To(150); CHECK(f.F(a).moveScale == 0.6f);
        f.F(b).position = {40, 40}; f.F(a).position = f.Me().position + Vec2{1.5f, 0}; f.F(a).health = 1; const float health = f.Me().health; f.Cut(160, a); f.To(200);
        CHECK(f.F(a).phase == Phase::Down && f.Me().health == health);                      // one man is one kill, and one fire
    }
    for (const Tick up : {20, 29, 60}) {                                                     // 尸火: whoever is called up again before he burns is not burnt by himself, and burns when he falls for good
        FighterDef tough = Enemy(); tough.downTicks = 600;
        Duel f({"boon_corpse_fire"}); const FighterId a = f.Add({1.5f, 0}, tough), b = f.Add({3, 0}); f.Open(); f.F(a).health = 1; f.Cut(10, a); CHECK(f.F(a).phase == Phase::Down);
        f.To(10 + up); f.w.Raise(a, 0.5f); f.To(100); CHECK(f.F(a).health == 50.0f && f.F(a).posture == 0.0f && f.F(b).health == (up < 30 ? 100.0f : 85.0f));
        f.F(a).health = 1; f.Cut(110, a); CHECK(f.F(a).phase == Phase::Down); f.To(139); CHECK(f.F(b).health == (up < 30 ? 100.0f : 85.0f)); f.To(300); CHECK(f.F(b).health == 85.0f);
    }
    {   // whoever changes sides takes nothing of it along
        Duel f({"boon_dust_veil", "boon_grudge_mark", "boon_shared_wound"}, Walker()); const FighterId a = f.Add({1.5f, 0}), b = f.Add({-9, 0}); f.Open(); f.Struck(10, a); f.At(40, 0, {CommandKind::Dodge, kRight, {}}); f.To(68); CHECK(f.F(a).moveScale == 0.6f && f.boons.Marked() == a);
        f.w.SetTeam(a, Team::Player); f.To(70); CHECK(f.F(a).moveScale == 1.0f && f.F(a).turnScale == 1.0f && f.boons.Marked() == kNoFighter);
        f.F(b).position = f.Me().position + Vec2{1.5f, 0}; f.Struck(90, b); CHECK(f.F(a).health == 100.0f && f.boons.Marked() == b);
    }
}

void NewRulesForSpears() {
    {   // 追枪: whoever breaks his posture, it is open
        Duel f({"boon_follow_through"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Me().stamina = 50; f.To(5);
        f.w.Break(kNoFighter, a, 120, "misfire"); CHECK(Near(f.Cut(10, a).x, 20.0f) && Near(f.Me().stamina, 65.0f)); CHECK(Near(f.Cut(20, a).x, 10.0f));
        f.To(200); CHECK(f.F(a).phase == Phase::Idle); f.F(a).health = 100; f.w.Break(a, a, 120, "misfire"); CHECK(Near(f.Cut(210, a).x, 20.0f));
        f.F(a).health = 100; f.To(400); f.w.AddProp(Pot({3, 0}, kNoFighter, 5)); f.F(a).posture = 90; f.Me().position = {-3, 0}; f.To(410); CHECK(f.F(a).phase == Phase::Broken); f.Me().position = {0, 0}; CHECK(Near(f.Cut(415, a).x, 20.0f));
    }
    for (const bool owned : {true, false}) {                                                  // 劈木: a shield takes 0.3 of a light blow, but not of the 80 % on top
        FighterDef bearer = Enemy(); bearer.guardPostureScale = 0.3f; bearer.guardFullFrom = 30; bearer.parryWindow = 0;
        Duel f(owned ? std::vector<std::string>{"boon_split_guard"} : std::vector<std::string>{}); const FighterId a = f.Add({1.5f, 0}, bearer); f.Open(); f.At(1, a, {CommandKind::Guard, kLeft, {}}); const Vec2 took = f.Cut(5, a);
        CHECK(took.x == 0.0f && Near(took.y, owned ? 5.5f : 1.5f) && Near(f.Me().stamina, owned ? 95.0f : 90.0f));
    }
    {   // 贯穿 does not reach through to somebody who lies down or has left the fight
        FighterDef tough = Enemy(); tough.downTicks = 600;
        Duel f({"boon_skewer"}); const FighterId a = f.Add({1.5f, 0}), down = f.Add({2.5f, 0}, tough), gone = f.Add({3, 0}), up = f.Add({3.5f, 0}); f.Open(); f.F(down).health = 0; f.F(gone).out = true; f.To(3); f.Cut(6, a);
        CHECK(f.F(down).phase == Phase::Down && f.F(gone).health == 100.0f && Near(f.F(up).health, 92.5f));
    }
    {   // 进枪: he pays for what he walks and not for being shoved
        FighterDef foe = Enemy(); foe.moves[0].push = 2.0f; foe.moves[0].damage = foe.moves[0].postureDamage = 0; foe.moves[0].damage = 1;
        for (const bool owned : {true, false}) {
            Duel f(owned ? std::vector<std::string>{"boon_brace_advance"} : std::vector<std::string>{}); const FighterId a = f.Add({1.5f, 0}, foe); f.Open(); f.w.Submit(0, kBrace); f.Struck(20, a); f.To(60);
            CHECK(f.Me().phase == Phase::Brace && Near(f.Me().position.x, -2.0f, 0.01f) && f.Me().stamina == 100.0f);
            for (Tick t = 61; t <= 120; ++t) f.At(t, 0, Walk(kLeft));
            CHECK(Near(f.Me().position.x, owned ? -3.8f : -2.0f, 0.05f) && Near(f.Me().stamina, owned ? 100.0f - 6.0f * 1.8f : 100.0f, 0.2f));
        }
    }
    {   // a stance that gives his own blow back opens nobody
        FighterDef stance = Enemy(); stance.counter = {1, 5, 200, 90};
        Duel f({"boon_follow_through"}); const FighterId a = f.Add({1.5f, 0}, stance); f.Open(); f.At(1, a, {CommandKind::Brace, kLeft, {}}); f.Cut(10, a); CHECK(f.Me().phase == Phase::Broken && f.F(a).health == 100.0f);
    }
}

void NewRulesForWards() {
    for (const int what : {0, 1, 2}) for (const bool owned : {true, false}) {                 // 红围兜: a hook, a rope, a shove that hurt nobody otherwise
        FighterDef foe = Enemy(); MoveDef& m = foe.moves[0]; m.damage = m.postureDamage = 0; m.staminaCost = 0; if (what == 0) m.hold = 40; else if (what == 1) m.slow = 60; else m.push = 2.0f;
        Duel f(owned ? std::vector<std::string>{"boon_jizo_bib"} : std::vector<std::string>{}); const FighterId a = f.Add({1.5f, 0}, foe); f.Open(); CHECK(f.boons.Warded() == owned);
        f.Struck(10, a); CHECK(!f.boons.Warded() && f.Count("normal") == 1 && (f.Me().phase == Phase::Held || f.Me().slowTicks > 0 || f.Me().pushTicks > 0) == !owned);
        f.To(200); f.Me().position = {0, 0}; f.Struck(210, a); CHECK(f.Me().phase == Phase::Held || f.Me().slowTicks > 0 || f.Me().pushTicks > 0);      // once
    }
    {   // 血誓: with the first enemy, also when he comes late
        Duel f({"boon_blood_rush"}); f.Open(); f.To(300); CHECK(f.Me().health == 100.0f); const FighterId a = f.Add({1.5f, 0}); f.To(301); CHECK(f.Me().health == 95.0f); CHECK(Near(f.Cut(1020, a).x, 12.0f)); CHECK(Near(f.Cut(1030, a).x, 10.0f) && f.Me().health == 95.0f);
    }
    {   // 渡钱: a blast and a volley can kill, so they can be bought off
        Duel f({"boon_ferry_coin"}); const FighterId a = f.Add({9, 9}); f.run.health = 10; f.run.coins = 60; f.Open(); f.w.AddProp(Pot({1, 0}, a, 5)); f.To(10); CHECK(f.Me().health == 20.0f && f.run.coins == 0 && f.Me().phase != Phase::Dead);
    }
    {   // 扎根: he is shoved, but he has not walked
        FighterDef foe = Enemy(); foe.moves[1].push = 1.0f;
        Duel f({"boon_rooted"}); const FighterId a = f.Add({1.5f, 0}, foe); f.Open(); f.Struck(60, a, "heavy"); CHECK(Near(f.Me().health, 92.0f)); f.To(90); f.F(a).position = f.Me().position + Vec2{1.5f, 0}; f.Struck(100, a, "normal"); CHECK(Near(f.Me().health, 84.0f));
    }
}

// Where a shot has ended, and what is told of a hazard that is over by the time anybody hears of it. The boons above rest on both.
void WhatHasEnded() {
    for (const int what : {0, 1, 2, 3}) {                                                     // in a body, at a cover, at a wall, at the end of its range
        Duel f({}); FighterDef gunner = Enemy(); if (what == 3) gunner.moves[4].range = 3.0f; const FighterId a = f.Add({8, 0}, gunner); if (what != 0) f.Me().position = {0, 9}; if (what == 1) f.w.AddProp(Cover({0.25f, 0})); f.Open(); f.w.Submit(a, Attack("shot", kLeft));
        Vec2 end{99, 99}; int ends = 0; Vec2 last;
        while (f.w.Now() < 40) {
            for (const Projectile& p : std::vector<Projectile>(f.w.Projectiles())) { last = p.position; if (what == 2 && p.position.x - 0.25f <= 1.0f) f.w.RemoveProjectile(p.id, p.position.x - 0.25f); }
            f.w.Step(true); for (const Projectile& p : f.w.EndedShots()) { ++ends; end = p.position; CHECK(Near(p.from.x, last.x) && p.owner == a); }
        }
        CHECK(ends == 1 && Near(end.y, 0.0f) && Near(end.x, what == 0 ? 0.5f : what == 3 ? 3.6f : 0.25f, what == 3 ? 1.01f : 0.001f));
    }
    for (const bool lane : {false, true}) for (const float damage : {0.0f, 5.0f}) {
        CombatWorld w; HazardDef h; h.lane = lane; h.to = {5, 0}; h.warn = 3; h.active = 1; h.damage = damage; h.cause = "x"; w.AddHazard(h); int told = 0;
        for (int i = 0; i < 10; ++i) { w.Step(true); for (const WorldEvent& e : w.WorldEvents()) { ++told; CHECK(e.lane == lane && e.harms == (damage > 0.0f)); if (e.kind == WorldEventKind::HazardStruck) CHECK(w.Hazards().empty()); } }
        CHECK(told == 2);
    }
}

// Every bonus on a blow multiplies with every other, and from chapter 2 on what comes out above six times the move counts a quarter (DESIGN.md 2.8). With all nine and a
// set-up in which each of them holds at once it would be 16.3 times (18.4 in chapter 1, where 记仇 is worth more). Up to six times nobody notices the rule.
float BiggestBlow(const std::vector<std::string>& without, const char* chapter = "ch2") {
    std::vector<std::string> boons{"boon_shadow_counter", "boon_second_step", "boon_borrowed_breath", "boon_spear_tip", "boon_grudge_mark", "boon_blood_rush", "boon_powder_count", "boon_follow_through", "boon_backstab"};
    std::erase_if(boons, [&](const std::string& id) { return std::find(without.begin(), without.end(), id) != without.end(); });
    Duel f(boons);
    f.run.chapterId = chapter;
    FighterDef giant = Enemy(); giant.maxHealth = 1000; const FighterId a = f.Add({1.9f, 0}, giant), gunner = f.Add({9, 0.8f}); f.Open();
    f.Struck(10, a); f.At(40, 0, kDodge); f.To(41); f.w.Submit(a, Attack("normal", kLeft)); f.w.Submit(gunner, Attack("shot", kLeft)); f.To(66);
    CHECK(f.boons.Marked() == a && f.Me().phase == Phase::Idle); f.Me().stamina = 40; f.F(a).facing = kRight; f.w.Break(kNoFighter, a, 120, "misfire");
    return f.Cut(70, a).x / 10.0f;
}
void TheBiggestBlow() {
    const float first = 1.6f * 1.25f * 1.25f * 1.35f * 1.3f * 1.2f * 1.4f * 2.0f * 1.25f, all = first / 1.3f * 1.15f, most = BiggestBlow({});
    std::printf("  the biggest blow there is: %.2f times its move, %.2f if nothing were held back\n", static_cast<double>(most), static_cast<double>(all));
    CHECK(Near(most, 6.0f + (all - 6.0f) / 4.0f, 0.01f) && most < 9.2f);
    CHECK(Near(BiggestBlow({"boon_follow_through", "boon_backstab"}), 6.0f + (all / 2.5f - 6.0f) / 4.0f, 0.01f));
    CHECK(Near(BiggestBlow({"boon_follow_through", "boon_backstab", "boon_powder_count"}), all / 3.5f, 0.01f) && all / 3.5f < 6.0f && all / 3.5f > 4.6f);
    CHECK(Near(BiggestBlow({}, "ch1"), first, 0.01f) && Near(BiggestBlow({}, ""), first, 0.01f));       // chapter 1 is finished: it stays as it was
}

}  // namespace

int main() {
    PowderCount(); GapRunner(); CoverBreath(); BracePowder(); ReturnFire(); OtherNumbersLater(); WhatIsWritten();
    NobodysHarm(); ThingsAreNoBlows(); NewRulesForDodges(); NewRulesForSpears(); NewRulesForWards();
    WhatHasEnded(); TheBiggestBlow();
    return Report("combat_boons_ch2");
}
