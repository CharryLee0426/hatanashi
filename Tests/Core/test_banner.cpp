// The banner of the hatamoto, DESIGN.md 2.5: planting it, taking it back, giving it up; what its circle gives and to whom; what wears the pole
// and what it costs when it falls; the decoy. Every number is that of the shipped kit.
#include "Hata/Boons.h"
#include "Shipped2.h"
using namespace shipped;

namespace {

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0};
const Tick kPlant = 21, kPull = 13;                                  // steps from the press to the banner in the ground, and back in his hands

const KitDef& Flag() { return *KitFor(Data().kits, Rank::Hatamoto); }
const BannerDef& Def() { return Flag().banner; }
FighterDef Hatamoto() { return ApplyKit(Data().player, Flag(), true, Rank::Hatamoto, true); }

MoveDef Swing(const char* id, Telegraph telegraph, float damage = 6, float posture = 5, float range = 2.0f) {
    MoveDef m; m.id = id; m.startup = 2; m.active = 2; m.recovery = 4; m.range = range; m.arcDegrees = 100; m.damage = damage; m.postureDamage = posture; m.telegraph = telegraph; m.hitstop = 0;
    if (telegraph == Telegraph::Projectile) { m.projectileSpeed = 30; m.range = 20; }
    return m;
}
FighterDef Foe(std::vector<MoveDef> moves = {}) { FighterDef d; d.id = "enemy_test"; d.maxHealth = d.maxPosture = 5000; d.postureRegenPerSecond = 0; d.moves = std::move(moves); return d; }

struct Field {
    CombatWorld w;
    FighterId me;
    std::vector<WorldEvent> told;
    std::vector<CombatEvent> blows;
    explicit Field(const FighterDef& hero = Hatamoto(), Vec2 at = {}) { me = w.Add(hero, Team::Player, at, kRight); }
    FighterId Add(const FighterDef& def, Vec2 at, Vec2 facing = kLeft) { return w.Add(def, Team::Enemy, at, facing); }
    void Two(float x = 5.0f) { Add(Foe(), {x, 2}); Add(Foe(), {x, -2}); }            // two who only stand there
    const Fighter& Me() const { return *w.Find(me); }
    void Step(int steps = 1) {
        for (int i = 0; i < steps; ++i) { w.Step(true); told.insert(told.end(), w.WorldEvents().begin(), w.WorldEvents().end()); blows.insert(blows.end(), w.Events().begin(), w.Events().end()); }
    }
    void Press() { w.Submit(me, {CommandKind::Plant, {}, {}}); Step(); }             // one tick of the button
    void Hold(int ticks) { for (int i = 0; i < ticks; ++i) Press(); }
    void Attack(FighterId who, const char* move, Vec2 way) { w.Submit(who, {CommandKind::Attack, way, move}); }
    void PlantIt() { Press(); Step(kPlant - 1); CHECK(w.BannerOf(me) && !w.BannerOf(me)->given); Step(8); CHECK(Me().phase == Phase::Idle); told.clear(); blows.clear(); }
    int Told(WorldEventKind kind) const { int n = 0; for (const WorldEvent& e : told) n += e.kind == kind; return n; }
    const Prop* Pole() const { return w.BannerOf(me); }
};
bool Near(float a, float b, float by = 1e-3f) { return std::fabs(a - b) < by; }

// ---- The kit ------------------------------------------------------------------------------------------------------------------------

void KitHasIt() {
    const KitDef& kit = Flag();
    const KitDef& before = *KitFor(Data().kits, Rank::Samurai);
    CHECK(kit.rank == Rank::Hatamoto && kit.canPlant && !kit.canOrder && !before.canPlant && before.banner.radius == 0 && before.higher.empty());
    CHECK(kit.light == before.light && kit.thrust == before.thrust && kit.heavy == before.heavy && kit.parryWindow == before.parryWindow && kit.later.parryWindow == before.later.parryWindow);
    CHECK(KitHealth(kit, Rank::Hatamoto) == 130 && KitHealth(kit, Rank::Taisho) == 140);
    CHECK(KitFor(Data().kits, Rank::Taisho) == &kit);                                             // the baton comes with chapter 5
    // Before chapter 4 the rank is what it was when those chapters were measured: more health and nothing else.
    const FighterDef early = ApplyKit(Data().player, kit, true, Rank::Hatamoto), late = Hatamoto(), old = ApplyKit(Data().player, before, true, Rank::Samurai);
    CHECK(!early.canPlant && early.banner.radius == 0 && early.moves.size() == old.moves.size() && early.maxHealth == 130 && early.parryWindow == old.parryWindow);
    CHECK(late.canPlant && late.banner.radius == Def().radius && late.moves.size() == old.moves.size() + 2);
    CHECK(!ApplyKit(Data().player, before, true, Rank::Samurai, true).canPlant);                    // nobody plants what his rank does not have
    // Which chapter it is, HeroFor finds out. Until chapter 4 is loaded nobody has a banner.
    CHECK(!HeroFor(Both(), Data().player, Data().kits, Rank::Hatamoto, "ch2").canPlant && !HeroFor(Both(), Data().player, Data().kits, Rank::Hatamoto, "ch4").canPlant);
    CHECK(HeroFor(Both(), Data().player, {}, Rank::Hatamoto, "ch2").moves.size() == Data().player.moves.size());
}

void KitIsChecked() {
    const std::string whole = ReadData("combat/player_moves.json");
    const auto refused = [&](const std::string& from, const std::string& to, const char* says) {
        std::string text = whole;
        const std::size_t at = text.find(from);
        CHECK(at != std::string::npos);
        text.replace(at, from.size(), to);
        std::vector<KitDef> kits;
        const Result result = LoadKits(Parse(text), Data().player, kits);
        if (result.ok || result.error.find(says) == std::string::npos) std::printf("  %s: %s\n", says, result.error.c_str());
        CHECK(!result.ok && result.error.find(says) != std::string::npos);
    };
    refused("\"decoyRadius\": 4", "\"decoyRadios\": 4", "decoyRadius: is missing");
    refused("\"decoyRadius\": 4", "\"decoyRadius\": 4, \"colour\": 4", "colour: is not known here");
    refused("\"canPlant\": true,", "", "goes together with canPlant");
    refused("\"plantMove\": \"move_player_flag_plant\"", "\"plantMove\": \"move_player_katana_1\"", "does nothing to anybody");
    refused("\"pullMove\": \"move_player_flag_pull\"", "\"pullMove\": \"move_player_flag_plant\"", "must not be the move with which he plants it");
    refused("\"pullMove\": \"move_player_flag_pull\"", "\"pullMove\": \"move_player_flag\"", "no move has the id");
    refused("\"guardShare\": 0.5", "\"guardShare\": 1.5", "guardShare");
}

// ---- Planting ----------------------------------------------------------------------------------------------------------------------

void StandsOnTheTwentiethTick() {
    Field s;
    s.w.Submit(s.me, {CommandKind::Plant, {}, {}});
    s.w.Submit(s.me, {CommandKind::Move, {0, 1}, {}});
    s.Step();
    CHECK(s.Me().phase == Phase::Startup && s.Me().def.moves[static_cast<std::size_t>(s.Me().moveIndex)].id == Def().plantMove && Length(s.Me().desiredVelocity) == 0);
    for (Tick t = 1; t < 20; ++t) { s.Step(); CHECK(!s.Pole() && s.Me().phase == Phase::Startup && s.Me().phaseTick == t); }
    s.Step();
    CHECK(s.Pole() && s.told.size() == 1 && s.told[0].kind == WorldEventKind::BannerPlanted && s.told[0].who == s.me && s.told[0].thing == s.Pole()->id && s.told[0].id == "banner");
    CHECK(s.Pole()->hitsLeft == 3 && s.Pole()->by == s.me && s.Pole()->def.side == Team::Player && Length(s.Pole()->position - s.Me().position) < Def().reach && s.Pole()->position.x > 0);
    int busy = 21;
    while (s.Me().phase != Phase::Idle) { s.Step(); ++busy; }
    CHECK(busy == 27);                                               // 26 ticks of the move, and the first step on which he is free again
    s.Step(300);
    CHECK(s.Pole() && s.told.size() == 1);                           // it stays, and tells nothing more
    // Nobody else has one, and the move alone plants nothing.
    Field samurai(ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai), true, Rank::Samurai));
    samurai.Hold(60); CHECK(!samurai.Pole() && samurai.told.empty() && samurai.Me().phase == Phase::Idle);
    Field sly; sly.Attack(sly.me, "move_player_flag_plant", kRight); sly.Step(30); CHECK(!sly.Pole() && sly.told.empty());
}

// A blow on the very tick on which it stands freezes him there for a few ticks, and in one of them the pole falls: he has planted once, and pays for the fall.
void ItLandsOnce() {
    for (const Tick stop : {0, 3, 5, 8}) for (int later = 0; later <= 9; ++later) {
        MoveDef nudge = Swing("move_nudge", Telegraph::Normal, 3, 5); nudge.hitstop = stop;
        Field s; const FighterId a = s.Add(Foe({nudge}), {-1.4f, 0}, kRight), b = s.Add(Foe({Swing("move_big", Telegraph::Heavy, 20, 40, 1.0f)}), {1.7f, 0});
        for (int t = 1; t <= 60; ++t) { if (t == 1) s.w.Submit(s.me, {CommandKind::Plant, {}, {}}); if (t == 19) s.Attack(a, "move_nudge", kRight); if (t == 19 + later) s.Attack(b, "move_big", kLeft); s.Step(); }
        CHECK(s.Told(WorldEventKind::BannerPlanted) == 1 && s.Told(WorldEventKind::BannerFallen) == 1 && !s.Pole() && s.Me().plant.wait > 800);
    }
    // The same when he takes it back, and the next planting is another one.
    for (const Tick stop : {0, 3, 8}) {
        MoveDef nudge = Swing("move_nudge", Telegraph::Normal, 3, 5, 0.8f); nudge.hitstop = stop;
        Field s; s.PlantIt(); const FighterId a = s.Add(Foe({nudge}), {-1.1f, 0}, kRight);
        s.w.Submit(s.me, {CommandKind::Plant, {}, {}}); for (int t = 1; t <= 40; ++t) { if (t == kPull - 2) s.Attack(a, "move_nudge", kRight); s.Step(); }
        CHECK(s.blows.size() == 1 && s.Told(WorldEventKind::BannerPulled) == 1 && !s.Pole());
        s.Step(180); s.Press(); s.Step(kPlant - 1); CHECK(s.Pole() && s.Told(WorldEventKind::BannerPlanted) == 1);
    }
}

// Every move has a number of its own, which is how a boon knows its blow again; and what he stood still in the last move does not make this one shorter.
void ItIsAMoveLikeAnyOther() {
    Field s; s.Attack(s.me, "move_player_katana_1", kRight); s.Step(); const int blow = s.Me().action.swing; s.Step(60); s.w.FindMutable(s.me)->owed = 5;
    s.Press(); const int plant = s.Me().action.swing; CHECK(plant > blow && s.Me().owed == 0);
    int busy = 1; while (s.Me().phase != Phase::Idle) { s.Step(); ++busy; } CHECK(busy == 27 && s.Pole());
    s.Attack(s.me, "move_player_katana_1", kRight); s.Step(); CHECK(s.Me().action.swing > plant);
}

// He does not drive it into a wall of shields: it stands as far ahead as there is room, at worst at his feet.
void ItStandsWhereThereIsRoom() {
    const auto planted = [](const std::vector<PropDef>& things) { Field s; for (const PropDef& def : things) s.w.AddProp(def); s.Press(); s.Step(kPlant - 1); CHECK(s.Pole()); return s.Pole() ? s.Pole()->position : Vec2{99, 99}; };
    const auto cover = [](Vec2 at, float radius) { PropDef def; def.kind = PropKind::Cover; def.at = at; def.radius = radius; def.hits = 3; return def; };
    const float usual = planted({}).x; CHECK(Near(usual, 0.5f));
    CHECK(Near(planted({cover({0.9f, 0}, 0.3f)}).x, usual) && Near(planted({cover({0.5f, 1.0f}, 0.5f)}).x, usual));           // near by is not in the way
    const Vec2 nearer = planted({cover({0.9f, 0}, 0.5f)}); CHECK(nearer.x > 0.15f && nearer.x <= 0.36f && nearer.y == 0);
    const Vec2 feet = planted({cover({0.7f, 0}, 0.7f)}); CHECK(feet.x == 0 && feet.y == 0);
    const Vec2 between = planted({cover({0.9f, 0}, 0.5f), cover({0.3f, 0.3f}, 0.3f)}); CHECK(Length(between - Vec2{0.9f, 0}) >= 0.5f && Length(between - Vec2{0.3f, 0.3f}) >= 0.3f);
    // A shield that somebody carries goes with him.
    Field s; const FighterId bearer = s.Add(Foe(), {0.9f, 0}); PropDef shield = cover({0.9f, 0}, 0.5f); shield.carrier = bearer; s.w.AddProp(shield); s.Press(); s.Step(kPlant - 1); CHECK(s.Pole() && Near(Length(s.Pole()->position - s.Me().position), 0.5f));
    // What the core cannot know, a wall of the room, the engine sees and moves it. Nothing is told, and it is the same banner.
    const PropId pole = s.Pole()->id; s.told.clear(); s.w.LandProp(pole, {0.2f, 0.1f}); CHECK(s.Pole()->id == pole && s.Pole()->position.x == 0.2f && s.Pole()->def.at.y == 0.1f); s.Step(5); CHECK(s.Pole() && s.Pole()->position.x == 0.2f && s.told.empty());
    s.w.LandProp(pole, {std::nanf(""), 0}); CHECK(s.Pole()->position.x == 0.2f);
}

void PressIsOnePress() {
    Field held; held.Hold(200);                                      // planted once; he stands beside it, so holding on gives up nothing
    CHECK(held.Pole() && !held.Pole()->given && held.told.size() == 1);
    held.w.SetTransform(held.me, {-4, 0}, kRight); held.Hold(100);     // nor when he walks away with the button still down
    CHECK(held.Pole() && !held.Pole()->given && held.Me().plant.held == 0);
    // A press waits like any other: behind a blow of his own, and while a hit has frozen him.
    Field late; late.Attack(late.me, "move_player_katana_heavy", kRight); late.Step(24 + 4 + 28 - 6); CHECK(late.Me().phase == Phase::Recovery);
    late.Press(); CHECK(late.Me().phase == Phase::Recovery); late.Step(30); CHECK(late.Pole());
    Field early; early.Attack(early.me, "move_player_katana_heavy", kRight); early.Step(10); early.Press(); early.Step(80); CHECK(!early.Pole());
    Field frozen; frozen.w.FindMutable(frozen.me)->hitstop = 30; frozen.Press(); frozen.Step(30 + kPlant); CHECK(frozen.Pole());
    // It keeps no other command out: he strikes and walks with the button down.
    Field busy; busy.PlantIt(); busy.w.SetTransform(busy.me, {-1.3f, 0}, kLeft);
    for (int i = 0; i < 5; ++i) { busy.w.Submit(busy.me, {CommandKind::Attack, kLeft, "move_player_katana_1"}); busy.Step(); }
    CHECK(busy.Me().phase == Phase::Startup || busy.Me().phase == Phase::Active);
}

void AnyBlowSendsHimBack() {
    for (Tick lands = 1; lands <= 22; ++lands) {                     // on every tick of it, with a blow that is too light to stagger him
        Field s;
        const FighterId foe = s.Add(Foe({Swing("move_nudge", Telegraph::Normal, 1, 1)}), {1.6f, 0});
        for (Tick t = 0; t < 40; ++t) {
            if (t == lands + 5 - 3) s.Attack(foe, "move_nudge", kLeft);
            if (t == 5) s.w.Submit(s.me, {CommandKind::Plant, {}, {}});
            s.Step();
        }
        CHECK(s.blows.size() == 1 && s.blows[0].outcome == HitOutcome::Hit && s.blows[0].tick == 5 + lands);
        CHECK((s.Pole() != nullptr) == (lands > 20) && s.Told(WorldEventKind::BannerPlanted) == (lands > 20));
        CHECK(lands > 20 || (s.Me().phase == Phase::Idle && s.Me().plant.wait == 0));
        if (lands <= 20) { s.Press(); s.Step(kPlant - 1); CHECK(s.Pole()); }                         // he has lost nothing but the time
    }
    // Fire counts as well, and what has no blow in it does not.
    Field fire; HazardDef ground; ground.radius = 2; ground.active = 5; ground.damage = 3; ground.harms = Harms::Player; fire.Press(); fire.w.AddHazard(ground); fire.Step(30); CHECK(!fire.Pole());
    Field calm; calm.Press(); calm.w.Inflict(kNoFighter, calm.me, 0, 0, "nothing"); calm.Step(30); CHECK(calm.Pole());
    // His guard goes down for it.
    Field guard; const FighterId foe = guard.Add(Foe({Swing("move_nudge", Telegraph::Normal, 1, 1)}), {1.6f, 0});
    guard.w.Submit(guard.me, {CommandKind::Guard, kRight, {}}); guard.Step(30); CHECK(guard.Me().phase == Phase::Guard);
    guard.Press(); guard.Attack(foe, "move_nudge", kLeft); guard.Step(6); CHECK(guard.blows.size() == 1 && guard.blows[0].outcome == HitOutcome::Hit);
}

// ---- What it gives ------------------------------------------------------------------------------------------------------------------

float Regained(Field& s, int ticks = 30) { s.w.FindMutable(s.me)->stamina = 10; s.Step(ticks); return (s.Me().stamina - 10) / static_cast<float>(ticks) * 60.0f; }

void CircleGives() {
    Field s; s.Two(); s.PlantIt();
    CHECK(s.w.InBanner(s.me) && Near(Regained(s), 64, 0.1f));
    const Vec2 pole = s.Pole()->position;
    s.w.SetTransform(s.me, pole + Vec2{-4.45f, 0}, kRight); CHECK(s.w.InBanner(s.me) && Near(Regained(s), 64, 0.1f));
    s.w.SetTransform(s.me, pole + Vec2{-4.55f, 0}, kRight); CHECK(!s.w.InBanner(s.me) && Near(Regained(s), 32, 0.1f));
    s.w.SetTransform(s.me, {}, kRight);
    // Two who are in the fight, within eight metres of the pole, wherever he stands himself.
    s.w.SetTransform(1, pole + Vec2{8.1f, 0}, kLeft); CHECK(!s.w.InBanner(s.me) && Near(Regained(s), 32, 0.1f));
    s.w.SetTransform(1, pole + Vec2{7.9f, 0}, kLeft); CHECK(s.w.InBanner(s.me));
    CHECK(s.w.SitDown(2) && !s.w.InBanner(s.me) && Near(Regained(s), 32, 0.1f));                    // whoever sits does not count
    s.Add(Foe(), {3, 0}); CHECK(s.w.InBanner(s.me));
    s.w.Inflict(s.me, 3, 5000, 0, "test"); CHECK(!s.w.InBanner(s.me));                               // nor do the dead
    // One against one it only costs.
    Field duel; duel.Add(Foe(), {5, 0}); duel.PlantIt(); CHECK(!duel.w.InBanner(duel.me) && AttackersAllowed(duel.w, 0) == 3);
    Field none; none.Two(); CHECK(!none.w.InBanner(none.me) && Near(Regained(none), 32, 0.1f));
}

// The paper of 2.5: the blow of 24 breaks him with the ninth instead of the fifth, that of 34 with the sixth instead of the third.
void GuardLastsLonger() {
    const auto breaksOn = [](float posture, bool banner) {
        FighterDef hero = Hatamoto(); hero.postureRegenPerSecond = 0;
        Field s(hero); s.Two();
        const FighterId foe = s.Add(Foe({Swing("move_blow", Telegraph::Undodgeable, 1, posture, 1.4f)}), {-1.7f, 0}, kRight);          // too short to reach the pole behind him
        s.w.FindMutable(foe)->def.moves[0].telegraph = Telegraph::Normal;
        if (banner) s.PlantIt();
        s.w.SetTransform(s.me, {}, kLeft);
        for (int blow = 1; blow < 20; ++blow) {
            s.w.Submit(s.me, {CommandKind::Guard, kLeft, {}}); s.Step(20);                            // his window has closed
            s.w.Submit(foe, {CommandKind::Attack, kRight, "move_blow"}); s.Step(9);
            if (s.Me().phase == Phase::Broken) return blow;
        }
        return 0;
    };
    CHECK(breaksOn(24, false) == 5 && breaksOn(24, true) == 9);
    CHECK(breaksOn(34, false) == 3 && breaksOn(34, true) == 6);
}

// A volley is no blow of anybody, and what he blocks of it costs him less all the same.
void AndAgainstBalls() {
    const auto cost = [](bool banner) {
        FighterDef hero = Hatamoto(); hero.postureRegenPerSecond = hero.staminaRegenPerSecond = 0; Field s(hero); s.Two(); if (banner) s.PlantIt();
        const float before = s.Me().stamina; s.w.Submit(s.me, {CommandKind::Guard, kRight, {}}); s.Step(30);
        HazardDef volley; volley.lane = true; volley.from = {10, 0}; volley.to = {-10, 0}; volley.radius = 0.5f; volley.warn = 5; volley.active = 10; volley.damage = 5; volley.postureDamage = 20; volley.telegraph = Telegraph::Projectile;
        s.w.AddHazard(volley); s.Step(12); CHECK(s.blows.size() == 1 && s.blows[0].outcome == HitOutcome::Blocked && s.Me().posture > 0);
        return std::pair<float, float>{s.Me().posture, before - s.Me().stamina};
    };
    const auto without = cost(false), with = cost(true);
    CHECK(Near(with.first, without.first * Def().guardShare, 0.01f) && Near(with.second, without.second * Def().guardShare, 0.01f) && without.second > 0);
}

void PostureHeDeals() {
    for (const bool banner : {false, true}) {
        const float share = banner ? 3.0f : 1.0f;
        Field s; s.Two(); const FighterId near = s.Add(Foe({Swing("move_blow", Telegraph::Normal, 1, 10), Swing("move_run", Telegraph::Charge, 1, 10)}), {-1.8f, 0}, kRight); s.w.FindMutable(near)->def.maxPosture = 1000;
        if (banner) s.PlantIt();
        s.w.SetTransform(s.me, {}, kLeft);
        const auto posture = [&] { return s.w.Find(near)->posture; };
        s.Attack(s.me, "move_player_katana_1", kLeft); s.Step(30);
        CHECK(Near(posture(), 12 * share) && Near(5000 - s.w.Find(near)->health, 14));                // more posture and not more harm
        s.w.FindMutable(near)->posture = 0;
        s.w.Submit(near, {CommandKind::Attack, kRight, "move_blow"}); s.w.Submit(s.me, {CommandKind::Guard, kLeft, {}}); s.Step(8);
        CHECK(Near(posture(), 35 * share));                                                            // his parry
        s.w.Submit(s.me, {CommandKind::ReleaseGuard, {}, {}}); s.Step(40);
        s.w.FindMutable(near)->posture = 0;
        s.w.Submit(s.me, {CommandKind::Brace, kLeft, {}}); s.Step(12); s.w.Submit(near, {CommandKind::Attack, kRight, "move_run"}); s.Step(6);
        CHECK(Near(posture(), 60 * share));                                                            // and his spear
        CHECK(Near(s.Me().posture, 0));
    }
}

void DrumAndPlaces() {
    Field s; s.Two(); CHECK(!s.w.DrumSilent({0.5f, 0}) && AttackersAllowed(s.w, 0) == 2);
    s.PlantIt();
    const Vec2 pole = s.Pole()->position;
    CHECK(s.w.DrumSilent(pole) && s.w.DrumSilent(pole + Vec2{0, 4.4f}) && !s.w.DrumSilent(pole + Vec2{0, 4.6f}));
    CHECK(AttackersAllowed(s.w, 0) == 3 && AttackersAllowed(s.w, 1) == 4 && AttackersAllowed(s.w, 3) == 4);
    s.w.SetTransform(s.me, {-9, 0}, kRight); s.Step();
    CHECK(s.w.DrumSilent(pole) && AttackersAllowed(s.w, 0) == 3);       // wherever he is
    s.w.SetTransform(s.me, {}, kRight); s.Press(); s.Step(kPull); CHECK(!s.Pole() && !s.w.DrumSilent(pole) && AttackersAllowed(s.w, 0) == 2);
}

// ---- The pole ------------------------------------------------------------------------------------------------------------------------

void WhatWearsIt() {
    struct Case { Telegraph telegraph; int left; };
    for (const Case one : {Case{Telegraph::Normal, 2}, Case{Telegraph::Unparryable, 2}, Case{Telegraph::Undodgeable, 2}, Case{Telegraph::Heavy, 0}, Case{Telegraph::Charge, 0}}) {
        Field s; s.PlantIt(); const PropId pole = s.Pole()->id;
        s.w.SetTransform(s.me, {-5, 0}, kRight);                         // he is not there: whether the blow meets anybody does not matter
        const FighterId foe = s.Add(Foe({Swing("move_blow", one.telegraph)}), {2.5f, 0});
        s.w.Submit(foe, {CommandKind::Attack, kLeft, "move_blow"}); s.Step(12);
        CHECK(s.blows.empty() && s.Told(WorldEventKind::PropHit) == 1 && s.told[0].who == foe && s.told[0].thing == pole);
        CHECK(one.left ? s.Pole() && s.Pole()->hitsLeft == one.left : !s.Pole());
        CHECK(s.Told(WorldEventKind::BannerFallen) == !one.left && s.Told(WorldEventKind::PropBroken) == 0);
    }
    // Two blows leave it standing, the third does not. A long string of active ticks is still one blow.
    Field s; s.PlantIt(); s.w.SetTransform(s.me, {-5, 0}, kRight);
    MoveDef sweep = Swing("move_blow", Telegraph::Normal); sweep.active = 12;
    const FighterId foe = s.Add(Foe({sweep}), {2.5f, 0});
    for (int blow = 1; blow <= 3; ++blow) { s.w.Submit(foe, {CommandKind::Attack, kLeft, "move_blow"}); s.Step(24); CHECK(blow < 3 ? s.Pole() && s.Pole()->hitsLeft == 3 - blow : !s.Pole()); }
    // Beside the pole: 0.6 metres are its own.
    for (const float beside : {0.55f, 0.75f}) {
        Field t; t.PlantIt(); t.w.SetTransform(t.me, {-5, 0}, kRight); MoveDef thrust = Swing("move_blow", Telegraph::Normal); thrust.arcDegrees = 1;
        const FighterId spear = t.Add(Foe({thrust}), {2, beside}); t.w.Submit(spear, {CommandKind::Attack, kLeft, "move_blow"}); t.Step(12);
        CHECK(t.Pole()->hitsLeft == (beside < 0.6f ? 2 : 3));
    }
}

void WhatDoesNot() {
    // His own blade, and that of a friend.
    Field own; own.PlantIt(); own.Attack(own.me, "move_player_katana_heavy", kRight); own.Step(60); CHECK(own.Pole()->hitsLeft == 3 && own.told.empty());
    const FighterId friendly = own.w.Add(Foe({Swing("move_blow", Telegraph::Heavy)}), Team::Player, {2, 0}, kLeft); own.w.Submit(friendly, {CommandKind::Attack, kLeft, "move_blow"}); own.Step(12); CHECK(own.Pole()->hitsLeft == 3);
    // An arrow and a ball fly past it and strike whoever stands behind.
    for (const bool ball : {false, true}) {
        Field s; s.PlantIt(); s.w.SetTransform(s.me, {-3, 0}, kRight); MoveDef shot = Swing("move_shot", Telegraph::Projectile); shot.blockOnly = shot.harmsAll = ball;
        const FighterId archer = s.Add(Foe({shot}), {6, 0}); s.w.Submit(archer, {CommandKind::Attack, kLeft, "move_shot"}); s.Step(40);
        CHECK(s.Pole()->hitsLeft == 3 && s.told.empty() && s.blows.size() == 1 && s.blows[0].target == s.me);
    }
    // So does a lane, and fire on the ground does nothing to it.
    Field lane; lane.PlantIt(); HazardDef volley; volley.lane = true; volley.from = {10, 0}; volley.to = {-10, 0}; volley.warn = 5; volley.active = 10; volley.damage = 5; volley.telegraph = Telegraph::Projectile;
    lane.w.AddHazard(volley); lane.Step(30); CHECK(lane.Pole()->hitsLeft == 3 && lane.Told(WorldEventKind::PropHit) == 0 && lane.blows.size() == 1);
    Field fire; fire.PlantIt(); HazardDef ground; ground.radius = 3; ground.active = 60; ground.every = 10; ground.damage = 1; fire.w.AddHazard(ground); fire.Step(70); CHECK(fire.Pole()->hitsLeft == 3 && fire.Told(WorldEventKind::PropHit) == 0);
    // A pot and a keg throw it over, whoever has lit them.
    for (const PropKind kind : {PropKind::Pot, PropKind::Keg}) {
        Field s; s.PlantIt(); s.w.SetTransform(s.me, {-6, 0}, kRight);
        PropDef pot; pot.kind = kind; pot.at = {2, 0}; pot.radius = 0.35f; pot.hits = kind == PropKind::Keg; pot.damage = 20; pot.postureDamage = 40; pot.blast = {2.3f, 0, 45, 5}; pot.tag = "pot"; pot.side = Team::Player;
        s.w.AddProp(pot);
        if (kind == PropKind::Keg) { const FighterId foe = s.Add(Foe({Swing("move_blow", Telegraph::Normal, 1, 1, 1.0f)}), {3.2f, 0}); s.w.Submit(foe, {CommandKind::Attack, kLeft, "move_blow"}); }
        s.Step(80); CHECK(!s.Pole() && s.Told(WorldEventKind::BannerFallen) == 1);
    }
}

void WhatFallingCosts() {
    Field s; s.PlantIt(); s.w.SetTransform(s.me, {-5, 0}, kRight);
    const FighterId foe = s.Add(Foe({Swing("move_blow", Telegraph::Heavy)}), {2.5f, 0});
    const PropId pole = s.Pole()->id; const Vec2 at = s.Pole()->position;
    s.w.Submit(foe, {CommandKind::Attack, kLeft, "move_blow"});
    while (s.Pole()) { CHECK(s.Me().stamina == 100); s.Step(); }
    CHECK(Near(s.Me().stamina, 60) && s.Me().plant.wait == 900 && s.Me().phase == Phase::Idle);
    const WorldEvent& fallen = s.told.back(); CHECK(fallen.kind == WorldEventKind::BannerFallen && fallen.who == s.me && fallen.thing == pole && fallen.at.x == at.x && fallen.id == "banner");
    s.told.clear();
    for (int i = 0; i < 880; i += 10) { s.Press(); s.Step(9); CHECK(s.Me().phase == Phase::Idle); }  // whatever he presses
    CHECK(s.told.empty() && s.Me().plant.wait == 20); s.Step(20); CHECK(s.Me().plant.wait == 0); s.Press(); s.Step(kPlant - 1); CHECK(s.Pole());
    // With little breath left he loses what there is.
    Field tired; tired.PlantIt(); tired.w.SetTransform(tired.me, {-5, 0}, kRight); const FighterId other = tired.Add(Foe({Swing("move_blow", Telegraph::Heavy)}), {2.5f, 0});
    tired.w.Submit(other, {CommandKind::Attack, kLeft, "move_blow"}); while (tired.Pole()) { tired.w.FindMutable(tired.me)->stamina = 15; tired.Step(); } CHECK(tired.Me().stamina == 0 && tired.Me().phase == Phase::Idle);
}

// ---- Taking it back and giving it up ---------------------------------------------------------------------------------------------

void TakesItBack() {
    Field s; s.PlantIt(); const PropId pole = s.Pole()->id;
    s.Press(); CHECK(s.Me().phase == Phase::Startup); s.Step(kPull - 2); CHECK(s.Pole()); s.Step();
    CHECK(!s.Pole() && s.told.size() == 1 && s.told[0].kind == WorldEventKind::BannerPulled && s.told[0].who == s.me && s.told[0].thing == pole && s.Me().plant.wait == 180 && s.Me().stamina == 100);
    int busy = kPull; while (s.Me().phase != Phase::Idle) { s.Step(); ++busy; } CHECK(busy == 19);
    s.Step(100); s.Press(); s.Step(kPlant + 5); CHECK(!s.Pole()); s.Step(180 - 6 - 100 - 1 - kPlant - 5); s.Press(); s.Step(kPlant); CHECK(s.Pole());
    for (const float away : {1.45f, 1.55f}) {                             // within a metre and a half
        Field t; t.PlantIt(); t.w.SetTransform(t.me, t.Pole()->position + Vec2{0, away}, kRight); t.Press(); t.Step(20); CHECK((t.Pole() == nullptr) == (away < 1.5f));
    }
    // A blow keeps it in the ground, and it costs nothing to try again.
    Field hit; hit.PlantIt(); const FighterId foe = hit.Add(Foe({Swing("move_nudge", Telegraph::Normal, 1, 1, 0.8f)}), {-1.1f, 0}, kRight);
    hit.Press(); hit.w.Submit(foe, {CommandKind::Attack, kRight, "move_nudge"}); hit.Step(20); CHECK(hit.Pole() && hit.Me().plant.wait == 0 && hit.blows.size() == 1); hit.Press(); hit.Step(kPull); CHECK(!hit.Pole());
    // It falls while he is pulling at it: then it has fallen.
    Field late; late.PlantIt(); const FighterId heavy = late.Add(Foe({Swing("move_blow", Telegraph::Heavy, 1, 1, 0.5f)}), {1.3f, 0}); late.Press(); late.Step(6); late.w.Submit(heavy, {CommandKind::Attack, kLeft, "move_blow"}); late.Step(20);
    CHECK(!late.Pole() && late.Told(WorldEventKind::BannerFallen) == 1 && late.Told(WorldEventKind::BannerPulled) == 0 && late.Me().plant.wait > 800);
}

void GivesItUp() {
    Field s; s.Two(); s.PlantIt(); const PropId pole = s.Pole()->id; const Vec2 at = s.Pole()->position;
    s.w.SetTransform(s.me, {-2, 0}, kLeft);
    s.Hold(39); CHECK(!s.Pole()->given && s.Me().plant.held == 39); s.Step(); CHECK(s.Me().plant.held == 0);      // he has thought better of it
    s.Hold(20); s.w.SetTransform(s.me, at + Vec2{-1, 0}, kLeft); s.Hold(30); CHECK(!s.Pole() || !s.Pole()->given);     // back at the pole
    Field t; t.Two(); t.PlantIt(); t.w.SetTransform(t.me, {-2, 0}, kLeft); t.w.FindMutable(t.me)->stamina = 50;
    t.Hold(40);
    CHECK(t.Pole() && t.Pole()->given && t.told.size() == 1 && t.told[0].kind == WorldEventKind::BannerLeft && t.told[0].who == t.me && t.Me().stamina > 50 && t.Me().phase == Phase::Idle);
    // From now on it is of no more use to him than any other pole.
    CHECK(!t.w.InBanner(t.me) && !t.w.DrumSilent(at) && AttackersAllowed(t.w, 0) == 2);
    t.Hold(60); CHECK(t.Pole()->given && t.told.size() == 1);
    t.Step(59); CHECK(t.Pole()); t.Step();
    CHECK(!t.Pole() && t.told.back().kind == WorldEventKind::BannerBack && t.told.back().tick - t.told.front().tick == 120 && t.Me().plant.wait == 480 && t.Me().stamina > 50);
    t.Step(470); t.Press(); t.Step(5); CHECK(t.Me().phase == Phase::Idle); t.Step(10); t.Press(); t.Step(kPlant); CHECK(t.Pole());
    // Struck down before its time: it was meant for that. He loses no breath, and waits as if it had come back.
    Field down; down.PlantIt(); down.w.SetTransform(down.me, {-3, 0}, kRight); down.Hold(40); CHECK(down.Pole()->given);
    const FighterId foe = down.Add(Foe({Swing("move_blow", Telegraph::Heavy)}), {2.5f, 0}); down.w.Submit(foe, {CommandKind::Attack, kLeft, "move_blow"}); down.Step(12);
    CHECK(!down.Pole() && down.Told(WorldEventKind::BannerFallen) == 1 && down.Me().stamina == 100 && down.Me().plant.wait > 460 && down.Me().plant.wait <= 480); down.Step(150); CHECK(down.Told(WorldEventKind::BannerBack) == 0);
    CHECK(pole != 0);
}

// ---- Other rules that look on ------------------------------------------------------------------------------------------------------

struct Listener : CombatHooks {
    int asked = 0, started = 0; BannerGains seen, wants; bool changes = false;
    std::vector<WorldEventKind> told;
    void OnStart(CombatWorld&, const Fighter&, Action& action) override { started += action.kind == CommandKind::Plant; }
    void OnBanner(CombatWorld&, const Fighter&, BannerGains& gains) override { ++asked; seen = gains; if (changes) gains = wants; }
    void OnContact(CombatWorld&, Contact&) override {}
    void AfterStep(CombatWorld&, const std::vector<Contact>&) override {}
    void OnWorldEvent(CombatWorld&, const WorldEvent& e) override { told.push_back(e.kind); }
};

void HooksAreAsked() {
    Field s; s.Two(); Listener hook; s.w.SetHooks(&hook);
    s.Step(); CHECK(hook.asked == 1 && hook.seen.staminaRegen == 1 && hook.seen.guardShare == 1 && hook.seen.postureShare == 1);
    s.PlantIt(); s.Step(); CHECK(hook.started == 1 && hook.seen.staminaRegen == Def().staminaRegen && hook.seen.guardShare == Def().guardShare && hook.seen.postureShare == Def().postureShare && hook.told.size() == 1 && hook.told[0] == WorldEventKind::BannerPlanted);
    s.w.SetTransform(s.me, {-20, 0}, kRight); hook.changes = true; hook.wants.staminaRegen = 2;     // what a boon gives he has without a pole as well
    CHECK(Near(Regained(s), 64, 0.2f));
    Field other(ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai))); Listener quiet; other.w.SetHooks(&quiet); other.Step(5); CHECK(quiet.asked == 0);
    // To the boons it is neither a blow nor a dodge.
    RunState run; for (const BoonDef& boon : Both().boons) run.boons.push_back(boon.id);
    BoonEffects effects(Both(), run); Field all; all.Two(); effects.EnterRoom(all.w, all.me); all.w.FindMutable(all.me)->stamina = 40;
    all.Press(); CHECK(all.Me().phase == Phase::Startup && all.Me().action.startup == 20 && all.Me().stamina >= 40); all.Step(kPlant - 1); CHECK(all.Pole()); all.w.SetHooks(nullptr);
}

// ---- The decoy -------------------------------------------------------------------------------------------------------------------------

struct Men : Field {
    AttackTokens tokens{2};
    Rng rng{7};
    std::vector<EnemyDef> defs;
    std::vector<BrainMemory> minds;
    std::vector<FighterId> ids;
    void Join(const std::string& id, Vec2 at) { defs.push_back(Enemy(id)); minds.emplace_back(); ids.push_back(Add(defs.back().fighter, at, Normalized(Vec2{} - at))); }
    void Fight(int ticks) {
        for (int i = 0; i < ticks; ++i) { tokens.SetCapacity(AttackersAllowed(w, 0)); for (std::size_t n = 0; n < ids.size(); ++n) w.Submit(ids[n], ThinkEnemy(defs[n], minds[n], w, ids[n], me, tokens, rng)); Step(); }
    }
};

void DecoyDrawsThem() {
    int struck = 0, felled = 0, hurt = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        Men s; s.rng = Rng(seed); s.PlantIt();
        s.Join("enemy_ashigaru_swarmer", {2.5f, 2}); s.Join("enemy_ashigaru_swarmer", {2.5f, -2}); s.Join("enemy_spear_wall", {3.8f, 0});
        s.w.SetTransform(s.me, {-6, 0}, kRight); s.Hold(40); CHECK(s.Pole() && s.Pole()->given); s.told.clear(); s.blows.clear();
        const float health = s.Me().health;
        s.Fight(120);
        int hits = 0; for (const WorldEvent& e : s.told) hits += e.kind == WorldEventKind::PropHit;
        struck += hits > 0; felled += s.Told(WorldEventKind::BannerFallen); hurt += s.Me().health < health;
        CHECK(!s.Pole());
        s.Fight(900); CHECK(s.Me().health < health);                     // afterwards they come for him again
    }
    std::printf("  a decoy with three men near it: struck in %d of 40 rooms, down before its time in %d, somebody still came for him in %d\n", struck, felled, hurt);
    CHECK(struck >= 38 && hurt == 0);
}

void DecoyIsNotForEverybody() {
    Men s; s.PlantIt(); const Vec2 pole = s.Pole()->position;
    s.Join("enemy_ashigaru_swarmer", pole + Vec2{0, 5}); s.Join("enemy_archer", pole + Vec2{0, -3});
    s.w.SetTransform(s.me, {-3, 0}, kRight); s.Hold(40); s.told.clear();
    const float before = Length(s.w.Find(1)->position - s.Me().position);
    s.Fight(60);
    CHECK(s.Told(WorldEventKind::PropHit) == 0 && Length(s.w.Find(1)->position - s.Me().position) < before);       // from five metres away nobody turns round for it
    bool shot = false; for (int i = 0; i < 300 && !shot; ++i) { s.Fight(1); shot = !s.w.Projectiles().empty(); } CHECK(shot && s.Told(WorldEventKind::PropHit) == 0);
    // One that has not been given up draws nobody, however near they stand.
    Men t; t.PlantIt(); t.Join("enemy_spear_wall", {3.5f, 3}); t.w.SetTransform(t.me, {-6, 6}, kRight); const float far = Length(t.w.Find(1)->position - t.Me().position); t.Fight(90); CHECK(Length(t.w.Find(1)->position - t.Me().position) < far && t.Told(WorldEventKind::PropHit) == 0);
}

// Whoever can plant and does not fights the very same fight as before.
void CostsNothingUnused() {
    const auto fight = [](bool banner) {
        Men s; if (!banner) { s.w.FindMutable(s.me)->def.canPlant = false; }
        s.Join("enemy_ashigaru_swarmer", {4, 1}); s.Join("enemy_charger", {8, -2});
        for (int i = 0; i < 600; ++i) { if (i % 40 == 0) s.w.Submit(s.me, {CommandKind::Attack, s.w.Find(1)->position - s.Me().position, "move_player_katana_1"}); s.Fight(1); }
        return std::vector<float>{s.Me().health, s.Me().stamina, s.Me().posture, s.w.Find(1)->health, s.w.Find(1)->posture, s.w.Find(2)->position.x, s.w.Find(2)->position.y};
    };
    CHECK(fight(true) == fight(false));
}

}  // namespace

int main() {
    KitHasIt(); KitIsChecked();
    StandsOnTheTwentiethTick(); ItLandsOnce(); ItIsAMoveLikeAnyOther(); ItStandsWhereThereIsRoom(); PressIsOnePress(); AnyBlowSendsHimBack();
    CircleGives(); GuardLastsLonger(); AndAgainstBalls(); PostureHeDeals(); DrumAndPlaces();
    WhatWearsIt(); WhatDoesNot(); WhatFallingCosts();
    TakesItBack(); GivesItUp(); HooksAreAsked();
    DecoyDrawsThem(); DecoyIsNotForEverybody(); CostsNothingUnused();
    return Report("banner");
}
