// The eight boons that chapter 4 adds, seven of which speak of the banner that he has planted and one of the banner that he has not: each with it and
// without it and just outside its limits, what they do beside the older ones, and that neither planting nor men who sit upset any boon.
#include "BoonFight.h"
#include "Chapter5.h"
#include "Hata/Ai.h"
using namespace boon_fight;

namespace {

using Boons = std::vector<std::string>;

const BannerDef& Kit() { return KitFor(Data().kits, Rank::Hatamoto)->banner; }
FighterDef Bearer() {                                  // the hero of the other boon tests, with the banner of the shipped kit
    FighterDef d = Hero();
    d.canPlant = true;
    d.banner = Kit();
    for (const std::string& id : {Kit().plantMove, Kit().pullMove}) d.moves.push_back(*std::find_if(Data().player.moves.begin(), Data().player.moves.end(), [&](const MoveDef& m) { return m.id == id; }));
    MoveDef heavy = Swing("move_heavy", Telegraph::Heavy, 30, 20); heavy.startup = 3; d.moves.push_back(heavy);
    return d;
}
FighterDef Man(const char* id = "enemy_x") { FighterDef d = Enemy(id); d.maxHealth = d.maxPosture = 1000; return d; }
const std::string& Card(const char* id) { return Boon(Four().content, id).description; }
const Command kPlant{CommandKind::Plant, {}, {}};

struct Duel : Fight {
    std::vector<WorldEvent> told;
    explicit Duel(Boons owned, const FighterDef& hero = Bearer()) : Fight(std::move(owned), hero, Four().content) { run.chapterId = "ch4"; run.health = hero.maxHealth; }
    void Go(Tick ticks) { for (Tick t = 0; t < ticks; ++t) { w.Step(true); told.insert(told.end(), w.WorldEvents().begin(), w.WorldEvents().end()); } }
    int Told(WorldEventKind kind) const { return static_cast<int>(std::count_if(told.begin(), told.end(), [&](const WorldEvent& e) { return e.kind == kind; })); }
    const Prop* Pole() const { return w.BannerOf(0); }
    // Two who only stand there, so that the circle gives what it gives.
    void Crowd() { for (const float y : {3.0f, -3.0f}) Add({3.0f, y}, Man("enemy_idle")); }
    void PlantIt() { w.Submit(0, kPlant); Go(21); CHECK(Pole() && !Pole()->given); Go(9); CHECK(Me().phase == Phase::Idle); }
    void PullIt() { w.Submit(0, kPlant); Go(13); CHECK(!Pole()); Go(9); CHECK(Me().phase == Phase::Idle); }
    // He gives it up from two metres away and is back where he was afterwards.
    void GiveIt() {
        const Vec2 at = Me().position;
        Me().position = Pole()->position + Vec2{-2.0f, 0};
        for (Tick t = 0; t < Kit().holdTicks && !Pole()->given; ++t) { w.Submit(0, kPlant); Go(1); }
        CHECK(Pole() && Pole()->given); Me().position = at;
    }
    // The pole is struck so that this swing sweeps it and nobody else.
    void Fell(FighterId who, const char* move = "heavy") {
        F(who).position = Pole()->position + Vec2{0, 1.4f};
        w.Submit(who, Attack(move, {0, -1})); Go(6);
    }
};
// Whoever stands a metre from the pole and strikes at it does not reach him behind it.
FighterDef Woodman(const char* id = "enemy_x") { FighterDef d = Man(id); for (MoveDef& m : d.moves) if (m.projectileSpeed <= 0) { m.range = 0.9f; m.arcDegrees = 20; } return d; }

// ---- 宽旗, 深桩 ---------------------------------------------------------------------------------------------------------------------------

void WideCloth() {
    const auto reach = [](const Boons& owned) {
        Duel f(owned); f.Crowd(); f.Open(); f.PlantIt();
        float last = 0;
        for (int i = 0; i <= 80; ++i) { f.Me().position = f.Pole()->position + Vec2{-0.1f * static_cast<float>(i), 0}; f.Go(1); if (f.w.InBanner(0) && f.Me().gains.staminaRegen == Kit().staminaRegen && f.w.DrumSilent(f.Me().position)) last = 0.1f * static_cast<float>(i); }
        return last;
    };
    const float before = reach({}), after = reach({"boon_wide_cloth"});
    CHECK(Near(before, 4.5f, 0.11f) && Near(after, 6.0f, 0.11f) && Tells(Card("boon_wide_cloth"), {Kit().radius, 6, 1}) && Near(Kit().radius, 4.5f));
    Duel f({"boon_wide_cloth"}); f.Open(); CHECK(f.Me().def.banner.radius == 6.0f && f.Me().def.banner.feltWithin == Kit().feltWithin && f.Me().def.banner.hits == Kit().hits); f.Open(); CHECK(f.Me().def.banner.radius == 6.0f);
    FighterDef wider = Bearer(); wider.banner.radius = 7; Duel g({"boon_wide_cloth"}, wider); g.Open(); CHECK(g.Me().def.banner.radius == 7.0f);        // it never takes anything away
    // One enemy near the pole is enough for it, whoever he is; without him it gives nothing either.
    for (const char* who : {"enemy_x", "boss_x"}) for (const bool owned : {true, false}) {
        Duel h(owned ? Boons{"boon_wide_cloth"} : Boons{}); const FighterId a = h.Add({3, 0}, Man(who)); h.Open(); h.PlantIt(); const Vec2 pole = h.Pole()->position;
        CHECK(h.w.InBanner(0) == owned && (h.Me().gains.postureShare > 1.0f) == owned);
        h.F(a).position = pole + Vec2{7.9f, 0}; h.Go(1); CHECK(h.w.InBanner(0) == owned); h.F(a).position = pole + Vec2{8.1f, 0}; h.Go(1); CHECK(!h.w.InBanner(0));
    }
}

void DeepPole() {
    const auto blows = [](const Boons& owned, const char* move) {
        Duel f(owned); const FighterId a = f.Add({1.5f, 5}, Woodman()); f.Open(); f.PlantIt();
        int n = 0;
        while (f.Pole() && n < 20) { f.Fell(a, move); f.Go(4); ++n; }
        CHECK(f.Me().health == 100.0f && f.Told(WorldEventKind::BannerFallen) == 1 && f.Me().plant.wait > Kit().fallCooldown - 10);
        return n;
    };
    CHECK(blows({}, "normal") == 3 && blows({"boon_deep_pole"}, "normal") == 5 && blows({}, "unparryable") == 3 && blows({"boon_deep_pole"}, "undodgeable") == 5);
    for (const char* heavy : {"heavy", "charge"}) CHECK(blows({}, heavy) == 1 && blows({"boon_deep_pole"}, heavy) == 3);
    Duel f({"boon_deep_pole"}); const FighterId a = f.Add({1.5f, 5}, Woodman()); f.Open(); f.PlantIt(); CHECK(f.Pole()->hitsLeft == 5);
    const int first = f.Pole()->hitsLeft; f.Fell(a); CHECK(first - f.Pole()->hitsLeft == 2 && Tells(Card("boon_deep_pole"), {5, static_cast<float>(Kit().hits), 2}));
    f.Go(10); PropDef pot; pot.kind = PropKind::Pot; pot.at = f.Pole()->position + Vec2{0, 1.5f}; pot.radius = 0.35f; pot.damage = 20; pot.postureDamage = 40; pot.blast = {2.3f, 0, 45, 5}; pot.tag = "pot"; pot.side = Team::Player;
    f.w.AddProp(pot); f.Go(60); CHECK(!f.Pole() && Kit().wearBlast == 3 && f.Me().def.banner.wearBlast == 3);      // powder is another matter: it takes the three that are left
    // Planting and pulling it out take him half the time, from the first tick to the one on which he may do something else again; and a blow that comes before still stops him.
    for (const bool owned : {true, false}) {
        Duel g(owned ? Boons{"boon_deep_pole"} : Boons{}); const FighterId b = g.Add({-1.5f, 0}, Man(), kRight); g.Open(); g.Open();
        for (const bool pulls : {false, true}) {
            const int stands = pulls ? 12 : 20, whole = stands + 6;
            g.w.Submit(0, kPlant); Tick n = 0; while ((g.Pole() != nullptr) == pulls && n < 100) { g.Go(1); ++n; } CHECK(n == (owned ? stands / 2 : stands) + 1);
            while (g.Me().phase != Phase::Idle && n < 100) { g.Go(1); ++n; } CHECK(n == (owned ? whole / 2 : whole) + 1);
        }
        g.Go(200); g.w.Submit(0, kPlant); g.Struck(g.w.Now() + 8, b); g.Go(30); CHECK(!g.Pole() && g.Told(WorldEventKind::BannerPlanted) == 1 && g.Me().plant.wait == 0);
    }
}

// ---- 不举旗 ------------------------------------------------------------------------------------------------------------------------------

// Metres that he walks and stamina that he regains in a second.
Vec2 Pace(Duel& f) {
    const Vec2 from = f.Me().position; f.Me().stamina = 20;
    for (int i = 0; i < 60; ++i) { f.w.Submit(0, Walk(kUp)); f.Go(1); }
    const Vec2 way = f.Me().position - from; f.Me().position = from;
    return {Length(way), f.Me().stamina - 20.0f};
}
void NoBanner() {
    FighterDef hero = Bearer(); hero.staminaRegenPerSecond = 30;
    const auto pace = [&](const Boons& owned) { Duel f(owned, hero); f.Crowd(); f.Open(); return Pace(f); };
    const Vec2 plain = pace({}), light = pace({"boon_no_banner"});
    CHECK(Near(plain.x, hero.moveSpeed, 0.05f) && Near(light.x / plain.x, 1.08f) && Near(light.y / plain.y, 1.2f) && Tells(Card("boon_no_banner"), {8, 20, 30}));
    {   // until the pole stands, not until he begins with it; then for the whole room, also when he has it back in his hands
        Duel f({"boon_no_banner"}, hero); f.Crowd(); const FighterId a = f.Add({-1.5f, 0}, Man(), kRight); f.Open(); CHECK(f.boons.BannerFree());
        f.w.Submit(0, kPlant); f.Go(10); f.Struck(f.w.Now() + 6, a); f.Go(40); CHECK(!f.Pole() && f.boons.BannerFree() && Near(Pace(f).x, light.x));     // a blow has stopped him
        f.F(a).position = {20, 20}; f.w.Submit(0, kPlant); f.Go(20); CHECK(!f.Pole() && f.boons.BannerFree()); f.Go(1); CHECK(f.Pole() && !f.boons.BannerFree() && f.Me().moveScale == 1.0f);
        f.Go(10); CHECK(Near(Pace(f).x, plain.x)); f.PullIt(); CHECK(!f.boons.BannerFree() && Near(Pace(f).x, plain.x) && Near(Pace(f).y, plain.y));
        f.Go(300); CHECK(!f.boons.BannerFree());
    }
    {   // his blows shake them more, by the sword as by the parry, until he has planted it; then the circle gives what it gives anybody, and outside he has nothing
        const auto cut = [&](const Boons& owned, int then) { Duel f(owned, hero); const FighterId a = f.Add({0, 1.5f}, Woodman()); f.Crowd(); f.Open(); if (then > 0) f.PlantIt(); if (then > 1) f.PullIt(); f.Go(30); f.Me().stamina = 100; return f.Cut(f.w.Now() + 5, a); };
        const Vec2 bare = cut({}, 0), more = cut({"boon_no_banner"}, 0);
        CHECK(bare.y > 0.0f && Near(more.y / bare.y, 1.3f, 2e-3f) && Near(more.x, bare.x));
        CHECK(Near(cut({"boon_no_banner"}, 1).y, cut({}, 1).y) && Near(cut({}, 1).y / bare.y, Kit().postureShare, 2e-3f) && Near(cut({"boon_no_banner"}, 2).y, bare.y));
        const auto thrown = [&](const Boons& owned) {
            FighterDef parries = hero; parries.parryWindow = 11;
            Duel f(owned, parries); f.Crowd(); const FighterId a = f.Add({1.5f, 0}, Man()); f.Open(); f.F(a).def.maxPosture = 10000;
            f.w.Submit(a, Attack("normal", kLeft)); f.Go(4); f.w.Submit(0, kGuard); for (int i = 0; i < 5 && f.w.Events().empty(); ++i) f.Go(1); CHECK(f.First() == HitOutcome::Parried); return f.F(a).posture;
        };
        const float back = thrown({}); CHECK(back > 0.0f && Near(thrown({"boon_no_banner"}) / back, 1.3f, 2e-3f));
    }
    {   // what others do to a banner is no planting of his
        Duel f({"boon_no_banner"}, hero); f.Crowd(); f.Open(); f.w.RaiseField(FieldDef{}, {4, 0}); f.w.GiveField(FieldOwner::Player, 0, true, 0); f.Go(5); CHECK(f.boons.BannerFree());
    }
    {   // beside 走空 and 靠壁, which touch the same two numbers: factors, and each goes and comes by itself
        const Vec2 run = pace({"boon_gap_runner"}), both = pace({"boon_gap_runner", "boon_no_banner"});
        CHECK(run.x > plain.x && Near(both.x / run.x, 1.08f, 2e-3f) && Near(both.y / plain.y, 1.2f));
        const auto lean = [&](const Boons& owned) { Duel f(owned, hero); f.Crowd(); PropDef cart; cart.kind = PropKind::Cover; cart.at = {-1.0f, 0}; cart.radius = 0.6f; f.w.AddProp(cart); f.Open(); f.Me().stamina = 20; f.Go(30); return f.Me().stamina - 20.0f; };
        const float bare = lean({}), wall = lean({"boon_cover_breath"}), two = lean({"boon_cover_breath", "boon_no_banner"});
        CHECK(wall > bare * 1.3f && Near(two / wall, 1.2f, 0.02f));
        Duel f({"boon_cover_breath", "boon_gap_runner", "boon_no_banner"}, hero); f.Crowd(); f.Open(); f.PlantIt(); CHECK(Near(Pace(f).x, run.x));
    }
    {   // the next room is another one
        Duel f({"boon_no_banner"}); f.Open(); f.PlantIt(); CHECK(!f.boons.BannerFree()); f.Open(); CHECK(f.boons.BannerFree()); Duel g({}); g.Open(); CHECK(!g.boons.BannerFree() && g.Me().moveScale == 1.0f);
    }
}

// 走空 from chapter 4 on: as long as a boss stands in the room it gives nothing at all, however far away he is; without one, after him and in the chapters before it is what it was.
void NoGapBesideABoss() {
    struct Case { const char* chapter; const char* who; float away; bool dead, helps; };
    for (const Case& c : {Case{"ch4", "enemy_idle", 3, false, true}, Case{"ch4", "boss_x", 3, false, false}, Case{"ch4", "boss_x", 20, false, false}, Case{"ch4", "boss_x", 3, true, true}, Case{"ch5", "boss_x", 20, false, false},
             Case{"ch3", "boss_x", 3, false, true}, Case{"ch2", "boss_x", 3, false, true}}) for (const bool owned : {true, false}) {
        FighterDef hero = Bearer(); hero.maxHealth = 1000;
        Fight f(owned ? Boons{"boon_gap_runner"} : Boons{}, hero, Five().content); f.run.chapterId = c.chapter; f.run.health = 1000;
        const FighterId a = f.Add({c.away, 0}, Man(c.who)), gunner = f.Add({-8, 0}, Man("enemy_idle"), kRight); f.Open();
        if (c.dead) { f.F(a).health = 0; f.F(a).phase = Phase::Dead; }
        f.w.Step(true); f.w.Submit(0, Walk(kUp)); f.w.Step(true);
        CHECK(Near(Length(f.Me().desiredVelocity), hero.moveSpeed * (owned && c.helps ? 1.18f : 1.0f), 0.01f));
        f.To(30); f.Me().position = {0, 0}; const float before = f.Me().health; f.w.Submit(gunner, Attack("shot", kRight));
        for (int i = 0; i < 60 && f.Me().health == before; ++i) f.w.Step(true);
        CHECK(Near(before - f.Me().health, owned && c.helps ? 7.0f : 10.0f, 0.01f));
    }
    // And the card says so, from that chapter on and not before.
    for (const char* chapter : {"ch2", "ch3", "ch4", "ch5"}) {
        Profile profile = Taisho(); profile.run = RunState{}; profile.run.active = true; profile.run.chapterId = chapter;
        const BoonDef& card = Boon(Five().content, "boon_gap_runner"); const std::string& text = BoonText(Five().content, profile, card);
        const bool late = chapter[2] >= '4';
        CHECK(&text == (late ? &card.fourthDescription : &card.description) && (text.find("首领在场时") != std::string::npos) == late && Tells(text, {6, 18, 30}));
        for (const BoonDef& b : Five().content.boons) CHECK(!b.fourthDescription.empty() ? &BoonText(Five().content, profile, b) == &b.fourthDescription || !late : true);
    }
}

// ---- 饵旗 --------------------------------------------------------------------------------------------------------------------------------

void BaitCloth() {
    const auto stands = [](const Boons& owned) { Duel f(owned); f.Crowd(); f.Open(); f.PlantIt(); f.GiveIt(); Tick n = 0; while (f.Pole() && n < 1000) { f.Go(1); ++n; } CHECK(f.Told(WorldEventKind::BannerBack) == 1 && f.Me().plant.wait == Kit().decoyCooldown); return n; };
    const Tick before = stands({}), after = stands({"boon_bait_cloth"});
    CHECK(before == Kit().decoyTicks && after == 240 && Tells(Card("boon_bait_cloth"), {Seconds(after), Seconds(before), 100}));
    for (const bool owned : {true, false}) {
        const float more = owned ? 20.0f : 10.0f;
        Duel f(owned ? Boons{"boon_bait_cloth"} : Boons{}); const FighterId a = f.Add({1.5f, 1.5f}, Woodman()), b = f.Add({1.5f, -1.5f}, Woodman()); f.Crowd(); f.Open(); f.PlantIt();
        f.F(a).position = f.Pole()->position + Vec2{1.0f, 0}; f.F(b).position = f.Pole()->position + Vec2{0.5f, -1.2f};
        f.w.Submit(a, Attack("normal", kLeft)); f.Go(7); CHECK(f.Pole()->hitsLeft == 2 && !f.boons.Baited(f.F(a)) && Near(f.Cut(f.w.Now() + 5, a).x, 10.0f));       // it is his, and stands: whoever strikes at it is no fool
        f.GiveIt(); CHECK(!f.boons.Baited(f.F(a)) && Near(f.Cut(f.w.Now() + 5, a).x, 10.0f));                         // he only stands beside it; what he did before does not count
        f.w.Submit(a, Attack("normal", kLeft)); f.Go(1); CHECK(f.F(a).phase == Phase::Startup && f.boons.Baited(f.F(a)) == owned && !f.boons.Baited(f.F(b)));      // from the beginning of the blow
        f.Go(6); CHECK(f.Pole() && f.Pole()->hitsLeft == 1 && Near(f.Cut(f.w.Now() + 8, a).x, more) && Near(f.Cut(f.w.Now() + 5, b).x, 10.0f));       // and on, as long as it stands there
        f.Me().stamina = 100; f.w.Submit(b, Attack("shot", {-0.5f, 1.2f})); f.Go(8); CHECK(!f.boons.Baited(f.F(b)));       // a shot goes past
        while (f.Pole()) f.Go(1); CHECK(!f.boons.Baited(f.F(a)) && Near(f.Cut(f.w.Now() + 5, a).x, 10.0f));                // it is back in his hands
        if (owned) CHECK(f.Told(WorldEventKind::BannerBack) == 1);
    }
    {   // the blow that fells it he still brings to its end, and no more. The next banner is another matter
        FighterDef slow = Woodman(); slow.moves[1].recovery = 30; Duel f({"boon_bait_cloth"}); const FighterId a = f.Add({1.5f, 1.5f}, slow); f.Crowd(); f.Open(); f.PlantIt(); f.GiveIt();
        f.F(a).position = f.Pole()->position + Vec2{1.0f, 0}; f.w.Submit(a, Attack("heavy", kLeft)); f.Go(7); CHECK(!f.Pole() && f.Told(WorldEventKind::BannerFallen) == 1 && f.F(a).phase == Phase::Recovery && f.boons.Baited(f.F(a)));
        CHECK(Near(f.Cut(f.w.Now() + 5, a).x, 20.0f)); while (f.F(a).phase != Phase::Idle) f.Go(1); CHECK(!f.boons.Baited(f.F(a)));
        f.Go(Kit().decoyCooldown); f.Me().stamina = 100; f.PlantIt(); f.GiveIt(); CHECK(!f.boons.Baited(f.F(a)));
    }
    {   // he has struck at it: that he goes on to the player, somewhere else, does not help him as long as it stands there
        Duel f({"boon_bait_cloth"}); const FighterId a = f.Add({1.5f, 1.5f}, Woodman()); f.Crowd(); f.Open(); f.PlantIt(); f.GiveIt(); f.F(a).position = f.Pole()->position + Vec2{1.0f, 0};
        f.w.Submit(a, Attack("normal", kLeft)); f.Go(20); f.F(a).position = f.Me().position + Vec2{1.5f, 0}; CHECK(f.Pole() && f.boons.Baited(f.F(a)) && Near(f.Cut(f.w.Now() + 5, a).x, 20.0f));
    }
    {   // a boss does not fall for it, nor does his one careless sweep open him; and whoever throws his pots strikes at nothing, whether the pot goes off at the pole or not
        FighterDef thrower = Woodman(); for (MoveDef& m : thrower.moves) if (m.id == "heavy") { m.blast.radius = 2.3f; m.damage = 20; }
        for (const bool boss : {true, false}) {
            Duel f({"boon_bait_cloth"}); const FighterId a = f.Add({1.5f, 1.5f}, boss ? Woodman("boss_x") : thrower); f.Crowd(); f.Open(); f.PlantIt(); f.GiveIt(); f.F(a).position = f.Pole()->position + Vec2{1.0f, 0};
            f.w.Submit(a, Attack(boss ? "normal" : "heavy", kLeft)); f.Go(1); CHECK(f.F(a).phase == Phase::Startup && !f.boons.Baited(f.F(a))); f.Go(6);
            CHECK((boss ? f.Pole()->hitsLeft == 2 : true) && !f.boons.Baited(f.F(a)) && Near(f.Cut(f.w.Now() + 60, a).x, 10.0f));            // later: the pot has shaken him as well
        }
    }
    {   // a blow that is meant for him and sweeps the pole as well: he strikes the banner. One that goes the other way does not
        Duel f({"boon_bait_cloth"}); const FighterId a = f.Add({1.5f, 1.5f}, Woodman()); f.Open(); f.PlantIt(); f.GiveIt(); f.F(a).position = f.Pole()->position + Vec2{1.0f, 0};
        f.w.Submit(a, Attack("normal", kRight)); f.Go(8); CHECK(!f.boons.Baited(f.F(a)) && f.Pole()->hitsLeft == 3); f.w.Submit(a, Attack("normal", {-1, 0.1f})); f.Go(1); CHECK(f.boons.Baited(f.F(a)));
    }
}

// ---- 绣名 --------------------------------------------------------------------------------------------------------------------------------

void NameThread() {
    const auto fallen = [](Duel& f, Vec2 at) { const FighterId id = f.Add(at, Enemy()); f.F(id).health = 0.5f; f.w.Inflict(kNoFighter, id, 1, 0, "test"); f.Go(1); CHECK(f.F(id).phase == Phase::Dead); return id; };
    const auto felled = [](Duel& f, Vec2 at) { const Vec2 was = f.Me().position; const FighterId id = f.Add(at, Enemy()); f.Me().position = at + kLeft * 1.5f; f.Me().stamina = 100; f.Kill(f.w.Now() + 5, id); f.Me().position = was; f.Go(4); return id; };
    const auto cut = [](Duel& f, FighterId a) { f.Me().stamina = 100; const float lost = f.Cut(f.w.Now() + 5, a).x; f.Go(3); return lost; };
    CHECK(Tells(Card("boon_name_thread"), {4, 8, 16}));
    {   // whoever falls, wherever that is and whoever has felled him: a little more for each, up to four, with the banner on his back
        Duel f({"boon_name_thread"}); const FighterId a = f.Add({0, 1.5f}, Woodman()); f.Crowd(); f.Open(); CHECK(f.boons.Names() == 0 && Near(cut(f, a), 10.0f));
        for (int n = 1; n <= 6; ++n) { if (n % 2) felled(f, {9, 9}); else fallen(f, {-9, 9}); const int names = std::min(n, 4); CHECK(f.boons.Names() == names && Near(cut(f, a), 10.0f + 0.8f * static_cast<float>(names), 5e-3f)); }
        // Twice as much in the circle of his banner, as long as it helps him at all; and no more behind it
        f.PlantIt(); const Vec2 pole = f.Pole()->position; CHECK(f.w.InBanner(0) && Near(cut(f, a), 16.4f, 5e-3f));
        for (const FighterId id : {1, 2, 3}) if (id != a) f.F(id).position = pole + Vec2{20, 0}; f.Go(1); CHECK(!f.w.InBanner(0) && Near(cut(f, a), 13.2f, 5e-3f));
        for (const FighterId id : {1, 2, 3}) if (id != a) f.F(id).position = pole + Vec2{3, 0}; f.Go(1); CHECK(f.w.InBanner(0) && Near(cut(f, a), 16.4f, 5e-3f));
        const Vec2 at = f.Me().position; f.Me().position = pole + Vec2{-5, 0}; f.F(a).position = f.Me().position + Vec2{0, 1.5f}; f.Go(1); CHECK(Near(cut(f, a), 13.2f, 5e-3f)); f.Me().position = at; f.F(a).position = at + Vec2{0, 1.5f};
        f.PullIt(); CHECK(f.boons.Names() == 4 && Near(cut(f, a), 13.2f, 5e-3f)); f.Go(200); f.PlantIt(); CHECK(f.boons.Names() == 4);                 // taken back it keeps them
        f.F(a).position = {1.5f, 5}; f.Fell(a); CHECK(!f.Pole() && f.boons.Names() == 0); f.F(a).position = f.Me().position + Vec2{0, 1.5f}; f.Go(10); CHECK(Near(cut(f, a), 10.0f));
        fallen(f, {2, 0}); CHECK(f.boons.Names() == 1 && f.Me().plant.wait > 0);                                               // and he begins again at once
        f.Open(); CHECK(f.boons.Names() == 0);                                             // the next room
        Duel off({}); off.Open(); off.PlantIt(); felled(off, {2, 0}); CHECK(off.boons.Names() == 0);
    }
    {   // half of it against a boss, in the circle and outside it
        Duel f({"boon_name_thread"}); const FighterId a = f.Add({0, 1.5f}, Woodman("boss_x")); f.Crowd(); f.Open(); for (int i = 0; i < 5; ++i) fallen(f, {-9, 9});
        CHECK(Near(cut(f, a), 11.6f, 5e-3f)); f.PlantIt(); CHECK(Near(cut(f, a), 13.2f, 5e-3f) && Card("boon_name_thread").find("首领减半") != std::string::npos);
    }
    {   // one that he has given up is the same cloth: cut down it loses them, back in his hands it does not
        for (const bool down : {true, false}) {
            Duel f({"boon_name_thread"}); const FighterId a = f.Add({1.5f, 5}, Woodman()); f.Open(); f.PlantIt(); felled(f, {2, 0}); f.GiveIt(); felled(f, {2, 0}); CHECK(f.boons.Names() == 2);
            if (down) f.Fell(a); else f.Go(Kit().decoyTicks); CHECK(!f.Pole() && f.boons.Names() == (down ? 0 : 2));
        }
    }
    {   // whoever gets up again and falls once more is not written down again
        FighterDef twice = Enemy(); twice.downTicks = 30; Duel f({"boon_name_thread"}); const FighterId a = f.Add({1.5f, 0}, twice); f.Open(); f.PlantIt(); f.F(a).undying = true;
        f.F(a).health = 1; f.Cut(f.w.Now() + 5, a); CHECK(f.F(a).phase == Phase::Down && f.boons.Names() == 1); f.Go(40); CHECK(InFight(f.F(a)));
        f.F(a).undying = false; f.F(a).health = 1; f.Cut(f.w.Now() + 5, a); f.Go(40); CHECK(f.F(a).phase == Phase::Dead && f.boons.Names() == 1);
    }
    {   // it multiplies with the others
        Duel f({"boon_name_thread", "boon_shadow_counter"}); f.Open(); for (int i = 0; i < 4; ++i) fallen(f, {2, 0});
        const FighterId a = f.Add({1.5f, 0}, Man()); f.w.Submit(a, Attack("normal", kLeft)); f.w.Step(true); f.w.Submit(0, kDodge); f.Go(5); CHECK(f.First() == HitOutcome::PerfectDodge); while (f.Me().phase != Phase::Idle) f.Go(1);
        CHECK(Near(f.Cut(f.w.Now() + 5, a).x, 20.0f * 1.32f, 0.01f));
    }
}

// ---- 背旗 --------------------------------------------------------------------------------------------------------------------------------

bool Same(const BannerGains& a, const BannerGains& b) { return Near(a.staminaRegen, b.staminaRegen) && Near(a.guardShare, b.guardShare) && Near(a.postureShare, b.postureShare); }
void CarriedBanner() {
    const BannerGains none, whole{Kit().staminaRegen, Kit().guardShare, Kit().postureShare}, some{1 + (whole.staminaRegen - 1) * 0.2f, 1 + (whole.guardShare - 1) * 0.2f, 1 + (whole.postureShare - 1) * 0.2f};
    CHECK(Tells(Card("boon_carried_banner"), {Seconds(600)}) && Card("boon_carried_banner").find("两成") != std::string::npos);
    for (const bool owned : {true, false}) {   // a fifth of it on his back, wherever he is and whether anybody is near; all of it for ten seconds after he has pulled it out; and nobody more strikes at him for that
        const Boons boons = owned ? Boons{"boon_carried_banner"} : Boons{};
        const BannerGains back = owned ? some : none;
        Duel f(boons); f.Open(); f.Go(2); CHECK(Same(f.Me().gains, back)); f.Crowd(); f.Go(3); CHECK(Same(f.Me().gains, back) && AttackersAllowed(f.w, 0) == 2);
        f.w.Submit(0, kPlant); f.Go(20); CHECK(!f.Pole() && Same(f.Me().gains, back)); f.Go(10); CHECK(f.Pole() && Same(f.Me().gains, whole) && AttackersAllowed(f.w, 0) == 3);
        const Vec2 at = f.Me().position; f.Me().position = {-8, 0}; f.Go(1); CHECK(Same(f.Me().gains, none)); f.Me().position = at;       // it stands there, and he is somewhere else
        f.w.Submit(0, kPlant); f.Go(12); CHECK(f.Pole()); f.Go(1); CHECK(!f.Pole() && AttackersAllowed(f.w, 0) == 2);
        f.Me().position = {40, 40};                                                    // wherever he goes
        Tick n = 0; f.Go(1); while (Same(f.Me().gains, whole) && n < 2000) { ++n; if (n == 100) CHECK(f.boons.CarriedFor() == 500); f.Go(1); }
        CHECK(n == (owned ? 600 : 0) && Same(f.Me().gains, back) && f.boons.CarriedFor() == 0); f.Go(1000); CHECK(Same(f.Me().gains, back));
    }
    {   // planted again it is off his back: what it gives within the circle, nothing outside it. Cut down it lies there, until he may plant it again
        Duel f({"boon_carried_banner"}); const FighterId a = f.Add({1.5f, 6}, Woodman()); f.Crowd(); f.Open(); f.PlantIt(); f.PullIt(); f.Go(180); CHECK(Same(f.Me().gains, whole) && f.boons.CarriedFor() > 0); f.PlantIt(); CHECK(Same(f.Me().gains, whole) && f.boons.CarriedFor() == 0);
        const Vec2 at = f.Me().position; f.Me().position = {-8, 0}; f.Go(2); CHECK(Same(f.Me().gains, none)); f.Me().position = at; f.Fell(a); f.Go(2); CHECK(!f.Pole() && Same(f.Me().gains, none) && f.boons.CarriedFor() == 0);
        const Tick waits = f.Me().plant.wait; CHECK(waits > Kit().fallCooldown - 20); f.Go(waits - 1); CHECK(Same(f.Me().gains, none)); f.Go(2); CHECK(f.Me().plant.wait == 0 && Same(f.Me().gains, some));
    }
    {   // given up it stands there for the others; back in his hands it is on his back, but it has not been pulled out
        Duel f({"boon_carried_banner"}); f.Crowd(); f.Open(); f.PlantIt(); f.GiveIt(); f.Go(2); CHECK(Same(f.Me().gains, none)); f.Go(Kit().decoyTicks); CHECK(!f.Pole() && Same(f.Me().gains, some) && f.boons.CarriedFor() == 0); f.Open(); f.Go(2); CHECK(Same(f.Me().gains, some));
    }
    {   // what it does: his blows, and what he blocks
        for (const bool pulled : {true, false}) {
            const BannerGains now = pulled ? whole : some;
            Duel f({"boon_carried_banner"}); const FighterId a = f.Add({1.5f, 0}, Man()); f.Open(); if (pulled) { f.PlantIt(); f.PullIt(); } CHECK(Near(f.Cut(f.w.Now() + 5, a).y, 5.0f * now.postureShare));
            f.Go(5); f.Me().stamina = 100; f.Me().posture = 0; f.At(f.w.Now() + 5, 0, kGuard); f.Struck(f.w.Now() + 20, a); CHECK(f.First() == HitOutcome::Blocked && Near(f.Me().posture, 30.0f * now.guardShare) && Near(f.Me().stamina, 100.0f - 30.0f * now.guardShare));
        }
    }
    {   // 不举旗 is for whoever leaves it there, and goes with it; 绣名 counts the ten seconds as the circle; so does the braced spear, see BannerHedge
        Duel f({"boon_carried_banner", "boon_no_banner"}); f.Crowd(); f.Open(); f.Go(2); CHECK(Near(f.Me().gains.postureShare, some.postureShare * 1.3f) && Near(f.Me().gains.guardShare, some.guardShare)); f.PlantIt(); f.PullIt(); CHECK(Same(f.Me().gains, whole));
        Duel g({"boon_carried_banner", "boon_name_thread"}); const FighterId a = g.Add({0, 1.5f}, Woodman()); g.Crowd(); g.Open(); const FighterId dies = g.Add({9, 9}, Enemy()); g.F(dies).health = 0.5f; g.w.Inflict(kNoFighter, dies, 1, 0, "test"); g.Go(1);
        CHECK(Near(g.Cut(g.w.Now() + 5, a).x, 10.8f)); g.Go(5); g.PlantIt(); g.PullIt(); g.Me().stamina = 100; CHECK(Near(g.Cut(g.w.Now() + 5, a).x, 11.6f)); g.Go(620); CHECK(Near(g.Cut(g.w.Now() + 5, a).x, 10.8f));
    }
}

// ---- 倒旗火 ------------------------------------------------------------------------------------------------------------------------------

void FallenFire() {
    CHECK(Tells(Card("boon_fallen_fire"), {3, 30, 40}));
    for (const bool owned : {true, false}) for (const bool given : {true, false}) {
        Duel f(owned ? Boons{"boon_fallen_fire"} : Boons{}); const FighterId a = f.Add({1.5f, 5}, Woodman()), in = f.Add({9, 9}, Man()), out = f.Add({9, 9}, Man()); f.Open(); f.PlantIt(); if (given) f.GiveIt();
        const Vec2 pole = f.Pole()->position; f.F(in).position = pole + Vec2{2.95f, 0}; f.F(out).position = pole + Vec2{3.05f, 0};
        f.Fell(a); f.Go(5); CHECK(!f.Pole());
        CHECK(Near(1000.0f - f.F(in).health, owned ? 30.0f : 0.0f) && Near(f.F(in).posture, owned ? 40.0f : 0.0f) && Near(1000.0f - f.F(a).health, owned ? 30.0f : 0.0f) && f.F(out).health == 1000.0f && f.F(out).posture == 0.0f);
        CHECK(f.Me().health == 100.0f); f.Go(60); CHECK(Near(1000.0f - f.F(in).health, owned ? 30.0f : 0.0f));      // once
    }
    {   // pulled out or back in his hands it has not fallen; what dies of it is his kill, and burns with 尸火; it is told with the name of the behaviour
        Duel f({"boon_fallen_fire", "boon_corpse_fire", "boon_harvest_step"}); const FighterId a = f.Add({1.5f, 5}, Woodman()), weak = f.Add({9, 9}, Enemy()), next = f.Add({9, 9}, Man()); f.Open(); f.PlantIt(); f.PullIt(); CHECK(f.F(a).health == 1000.0f);
        f.Go(200); f.PlantIt(); const Vec2 pole = f.Pole()->position; f.F(weak).position = pole + Vec2{2.0f, 0}; f.F(weak).health = 25; f.F(next).position = pole + Vec2{4.0f, 0};
        int fires = 0; f.F(a).position = pole + Vec2{0, 1.4f}; f.w.Submit(a, Attack("heavy", {0, -1})); for (int i = 0; i < 6; ++i) { f.Go(1); fires += f.Count("banner_fire"); }
        CHECK(fires == 2 && f.F(weak).phase == Phase::Dead && f.F(next).health == 1000.0f); f.Go(40); CHECK(Near(1000.0f - f.F(next).health, 15.0f));
        f.Me().stamina = 100; f.At(f.w.Now() + 1, 0, kDodge); CHECK(f.Me().stamina == 100.0f);                          // 收割步: the dodge after a kill of his
    }
    {   // his own men are not touched, nor who sits; a boss is, like anybody else
        Duel f({"boon_fallen_fire"}); const FighterId a = f.Add({1.5f, 5}, Woodman()), friends = f.w.Add(Man(), Team::Player, {1.5f, 0}, kRight), sits = f.Add({1.5f, -1}, Man()), boss = f.Add({-1, 1}, Man("boss_x")); f.w.SitDown(sits); f.Open(); f.PlantIt(); f.Fell(a); f.Go(2);
        CHECK(f.F(friends).health == 1000.0f && f.F(sits).health == 1000.0f && Near(f.F(boss).health, 970.0f) && f.F(boss).phase == Phase::Idle);
    }
    {   // his fire goes out with him
        Duel f({"boon_fallen_fire"}); const FighterId a = f.Add({1.5f, 5}, Woodman()); f.Open(); f.PlantIt(); f.Me().health = 0.5f; f.w.Inflict(kNoFighter, 0, 1, 0, "test"); f.Go(1); CHECK(f.Me().phase == Phase::Dead && f.Pole()); f.Fell(a); f.Go(2);
        CHECK(!f.Pole() && f.F(a).health == 1000.0f);
    }
    {   // that of a field is nobody's own: it may fall without a fire
        Duel f({"boon_fallen_fire", "boon_name_thread"}); const FighterId a = f.Add({3.0f, 0.5f}, Man()); f.Open(); FieldDef def; f.w.RaiseField(def, {2, 0}); f.w.PlantField({2, 0}, 1);
        f.At(f.w.Now() + 1, 0, Attack("move_cut", kRight)); f.Go(5); CHECK(f.w.Field()->prop == 0 && f.F(a).health >= 990.0f);
    }
}

// ---- 旗下枪列 ----------------------------------------------------------------------------------------------------------------------------

struct Met { HitOutcome outcome; float lost, health, posture; Phase after; };
// The pole stands behind him then, and their blows are too short for it.
FighterDef Short(const char* id = "enemy_x") { FighterDef d = Man(id); for (MoveDef& m : d.moves) if (m.projectileSpeed <= 0) m.range = 1.2f; return d; }
const Command kLeftBrace{CommandKind::Brace, kLeft, {}};
struct Row : Duel {                                    // he looks away from the pole, at whoever stands on the left
    explicit Row(Boons owned) : Duel(std::move(owned)) {}
    void Set() { w.Submit(0, kLeftBrace); Go(5); CHECK(Me().phase == Phase::Brace); }
    // He takes his stance `set` ticks before the blow lands.
    void Meet(FighterId who, const char* move, Tick set = 3) {
        const Vec2 at = F(who).position - Me().position;
        const Tick lands = w.Now() + std::max(set, 6) + 2;
        while (w.Now() < lands) { if (w.Now() + 1 == lands - 5) w.Submit(who, Attack(move, at * -1.0f)); if (w.Now() + 1 == lands - set) w.Submit(0, kLeftBrace); w.Step(true); }
        for (int more = 0; more < 3 && w.Events().empty(); ++more) w.Step(true);          // a shot is on its way
    }
};
Met Braced(const Boons& owned, const char* move, Tick set = 3, Vec2 at = {-1.5f, 0}, int others = 1, bool planted = true, bool afar = false) {
    Row f(owned); const FighterId a = f.Add(at, Short(), at * -1.0f); f.F(a).def.maxPosture = 1000; for (int i = 0; i < others; ++i) f.Add({5, i ? 3.0f : -3.0f}, Man("enemy_idle")); f.Open(); if (planted) f.PlantIt();
    if (afar) { f.Me().position = {-5.0f, 0}; f.F(a).position = f.Me().position + at; }
    f.Me().facing = kLeft; f.Meet(a, move, set);
    const Fighter& foe = f.F(a);
    return {f.First(), 100.0f - f.Me().health, 1000.0f - foe.health, foe.posture, foe.phase};
}
bool Held(const Met& m, float health = 15, float posture = 40 * 0.75f * 3.0f) { return m.outcome == HitOutcome::Braced && m.lost == 0.0f && Near(m.health, health) && Near(m.posture, posture) && m.after == Phase::Stagger; }
bool Through(const Met& m) { return m.outcome == HitOutcome::Hit && m.lost > 0.0f && m.health == 0.0f; }
void BannerHedge() {
    const Boons hedge{"boon_banner_hedge"};
    CHECK(Held(Braced(hedge, "charge"), 20, 120) && Held(Braced({}, "charge"), 20, 120));              // against a charge it is as it was: 20 and 40, and in the circle three times as much
    for (const char* move : {"normal", "heavy"}) CHECK(Held(Braced(hedge, move)) && Through(Braced({}, move)) && Through(Braced(hedge, move, 2)) && Held(Braced(hedge, move, 30)));       // the spear needs its three ticks here as well
    for (const char* move : {"unparryable", "undodgeable", "shot"}) CHECK(Through(Braced(hedge, move)));
    CHECK(Through(Braced(hedge, "normal", 3, {-1.5f, 0}, 1, false)) && Through(Braced(hedge, "normal", 3, {-1.5f, 0}, 0)) && Through(Braced(hedge, "heavy", 3, {-1.5f, 0}, 1, true, true)));      // without a banner; one enemy only; outside the circle
    CHECK(Held(Braced(hedge, "normal", 3, Polar(180 - 44, 1.5f))) && Through(Braced(hedge, "normal", 3, Polar(180 - 46, 1.5f))));                // the front quarter, as against a charge
    {   // what flies has nobody at the other end of the spear, whatever it is announced as
        FighterDef plain = Short(); for (MoveDef& m : plain.moves) if (m.projectileSpeed > 0) m.telegraph = Telegraph::Normal;
        Row f(hedge); const FighterId a = f.Add({-1.5f, 0}, plain); f.Crowd(); f.Open(); f.PlantIt(); f.Me().facing = kLeft; f.Meet(a, "shot"); CHECK(f.Me().phase != Phase::Idle && f.First() == HitOutcome::Hit && f.F(a).health == 1000.0f);
    }
    {   // whoever stands before the pole and sweeps it together with him runs into the spear all the same, on the very tick on which the pole falls
        Duel f(hedge); const FighterId a = f.Add({1.5f, 0}, Man()); f.Crowd(); f.Open(); f.PlantIt(); f.w.Submit(0, kBrace); f.Go(5); f.Struck(f.w.Now() + 6, a, "heavy");
        CHECK(!f.Pole() && f.First() == HitOutcome::Braced && f.Me().health == 100.0f); f.Go(40); CHECK(f.Me().phase == Phase::Brace); f.Struck(f.w.Now() + 6, a, "normal"); CHECK(f.First() == HitOutcome::Hit);        // now there is no circle any more
    }
    for (const bool owned : {true, false}) {                                               // what the hands of the player ask before they turn his spear
        Duel f(owned ? hedge : Boons{}); f.Crowd(); f.Open(); f.Go(1); CHECK(!f.boons.Hedges()); f.PlantIt(); f.Go(1); CHECK(f.boons.Hedges() == owned);
        const Vec2 at = f.Me().position; f.Me().position = {-8, 0}; f.Go(1); CHECK(!f.boons.Hedges()); f.Me().position = at; f.Go(1); CHECK(f.boons.Hedges() == owned); f.PullIt(); f.Go(1); CHECK(!f.boons.Hedges());
        if (!owned) continue;
        // Somebody strikes from the left while he looks to the right: told so, the help of the game turns him, and else it does not.
        f.Go(200); f.PlantIt(); const FighterId a = f.Add(f.Me().position + Vec2{-1.5f, 0}, Man(), kRight); f.w.Submit(a, Attack("normal", kRight)); f.Go(1); CHECK(f.boons.Hedges());
        CHECK(DefenceAim(f.w, 0, kRight, !f.boons.Hedges()).x < -0.9f && DefenceAim(f.w, 0, kRight, true).x > 0.9f);
    }
    {   // anybody else as often as he comes
        Row f(hedge); const FighterId a = f.Add({-1.5f, 0}, Short()); f.Crowd(); f.Open(); f.PlantIt(); f.Me().facing = kLeft; f.Set();
        for (int n = 0; n < 4; ++n) { f.w.Submit(0, kLeftBrace); f.Struck(f.w.Now() + 60, a, n % 2 ? "heavy" : "normal"); CHECK(f.First() == HitOutcome::Braced && f.Me().health == 100.0f && Near(1000.0f - f.F(a).health, 15.0f * static_cast<float>(n + 1))); f.F(a).posture = 0; f.F(a).position = f.Me().position + Vec2{-1.5f, 0}; }
    }
    {   // 背旗: for ten seconds after he has pulled it out the circle is where he is, for the spear as well. On his back afterwards it is not
        Row f({"boon_banner_hedge", "boon_carried_banner"}); const FighterId a = f.Add({-1.5f, 0}, Short()); f.Open(); f.PlantIt(); f.PullIt(); f.Me().facing = kLeft; f.Set(); CHECK(f.boons.Hedges()); f.Struck(f.w.Now() + 6, a); CHECK(f.First() == HitOutcome::Braced && f.Me().health == 100.0f);
        while (f.boons.CarriedFor() > 0) f.Go(1); f.F(a).position = f.Me().position + Vec2{-1.5f, 0}; f.w.Submit(0, kLeftBrace); f.Go(5); CHECK(!f.boons.Hedges()); f.Struck(f.w.Now() + 6, a); CHECK(f.First() == HitOutcome::Hit);
    }
    {   // a boss: once in ten seconds, whether he has one body or two
        for (const bool two : {false, true}) for (const char* move : {"normal", "heavy"}) {
            Row f(hedge); const FighterId a = f.Add({-1.5f, 0}, Short("boss_x")), b = f.Add({-1.4f, 0.4f}, Short("boss_x")); if (two) f.F(a).sharesWith = f.F(b).sharesWith = a; f.Crowd(); f.Open(); f.PlantIt(); f.Me().facing = kLeft; f.Set();
            const auto met = [&](Tick tick, FighterId who, const char* what) { f.To(tick - 30); f.Me().health = 100; f.w.Submit(0, kLeftBrace); f.Struck(tick, who, what); return f.First(); };
            const Tick first = f.w.Now() + 40; CHECK(met(first, a, move) == HitOutcome::Braced); CHECK(met(first + 60, b, move) == (two ? HitOutcome::Hit : HitOutcome::Braced));
            CHECK(met(first + 599, a, move) == HitOutcome::Hit && met(first + 660, a, move) == HitOutcome::Braced);
            CHECK(met(first + 720, a, "charge") == HitOutcome::Braced);                                 // into a charge he may run as often as he likes
            CHECK(met(first + 1259, a, move) == HitOutcome::Hit);
        }
        Row f(hedge); const FighterId a = f.Add({-1.5f, 0}, Short("boss_x")); f.Crowd(); f.Open(); f.PlantIt(); f.Me().facing = kLeft; f.Set(); const Tick first = f.w.Now() + 6; f.Struck(first, a); f.Struck(first + 600, a); CHECK(f.First() == HitOutcome::Braced);
        CHECK(Tells(Card("boon_banner_hedge"), {75, Seconds(600), static_cast<float>(Kit().needs), 1}));
    }
    {   // 枪衾 and 引火 speak of a charge, 回枪 and 进枪 of bracing
        for (const char* move : {"normal", "charge"}) {
            const bool ran = move[0] == 'c'; Row f({"boon_banner_hedge", "boon_brace_riposte", "boon_brace_shock", "boon_brace_powder", "boon_brace_advance"}); const FighterId a = f.Add({-1.5f, 0}, Short()), b = f.Add({-2.5f, 1}, Man()); f.Open(); f.PlantIt(); f.Me().facing = kLeft; f.Me().health = 50; f.Set();
            f.Struck(f.w.Now() + 6, a, move); CHECK(f.First() == HitOutcome::Braced && Near(1000.0f - f.F(a).health, ran ? 26.0f : 19.5f) && Near(1000.0f - f.F(b).health, ran ? 15.0f : 0.0f) && f.w.Hazards().size() == (ran ? 1u : 0u));
            CHECK(Near(f.Me().health, 58.0f)); f.Me().stamina = 50; f.w.Submit(0, Attack("move_cut", kLeft)); f.Go(3); CHECK(f.Me().stamina == 50.0f && f.F(a).health < (ran ? 974.0f : 987.0f));      // a blow out of the brace, and it costs nothing
        }
    }
    {   // a ward is not used up by what the spear stops, and whoever dies on the spear is his
        Row f({"boon_banner_hedge", "boon_jizo_bib", "boon_name_thread"}); const FighterId a = f.Add({-1.5f, 0}, Short()); f.Crowd(); f.Open(); f.PlantIt(); f.Me().facing = kLeft; f.Set(); f.F(a).health = 5; f.Struck(f.w.Now() + 6, a, "heavy");
        CHECK(f.F(a).phase == Phase::Dead && f.boons.Warded() && f.boons.Names() == 1);
    }
}

// ---- What planting and men who sit do to the older ones ------------------------------------------------------------------------------------------

void PlantingIsNoDeed() {
    {   // 回身镰: the blow after a perfect dodge is still to come; 影缝's image goes on standing where he dodged
        Duel f({"boon_shadow_counter", "boon_afterimage"}); const FighterId a = f.Add({1.5f, 0}, Man()); f.Open(); f.w.Submit(a, Attack("normal", kLeft)); f.w.Step(true); f.w.Submit(0, kDodge); f.Go(5); CHECK(f.First() == HitOutcome::PerfectDodge && f.boons.Afterimage());
        while (f.Me().phase != Phase::Idle) f.Go(1); const Vec2 image = f.boons.Afterimage() ? *f.boons.Afterimage() : Vec2{99, 0}; f.w.Submit(0, kPlant); f.Go(3); CHECK(f.Me().phase == Phase::Startup && f.boons.Afterimage() && Length(*f.boons.Afterimage() - image) == 0);
        f.Go(27); CHECK(f.Pole() && Near(f.Cut(f.w.Now() + 5, a).x, 20.0f));
    }
    {   // 还刃: neither planting nor taking it back is the first blow; 收割步: nor is it a dodge
        Duel f({"boon_answering_cut", "boon_harvest_step"}); f.Me().def.parryWindow = 11; const FighterId a = f.Add({1.5f, 0}, Man()), dies = f.Add({-1.5f, 0}, Enemy()); f.Open(); f.PlantIt(); f.Kill(f.w.Now() + 5, dies); f.Go(5);
        f.w.Submit(a, Attack("normal", kLeft)); f.Go(3); f.w.Submit(0, kGuard); f.Go(3); CHECK(f.First() == HitOutcome::Parried && f.boons.Answers()); f.w.Submit(0, {CommandKind::ReleaseGuard, {}, {}}); f.w.Submit(0, kPlant); f.Go(22); CHECK(!f.Pole() && f.boons.Answers());
        CHECK(Near(f.Cut(f.w.Now() + 6, a).x, 15.0f)); f.Go(5); f.Me().stamina = 100; f.At(f.w.Now() + 1, 0, kDodge); CHECK(f.Me().stamina == 100.0f);
    }
    {   // 抵血: what costs no stamina costs no health
        Duel f({"boon_borrowed_breath"}); f.Open(); f.Me().stamina = 0; f.w.Submit(0, kPlant); f.Go(30); CHECK(f.Pole() && f.Me().health == 100.0f);
    }
}

void WhoSitsIsNotDead() {
    Duel f({"boon_corpse_fire", "boon_name_thread", "boon_harvest_step"}); const FighterId sits = f.Add({1.5f, 0}, Enemy()), lies = f.Add({2, 2}, Enemy()), near = f.Add({3, 0}, Man()); f.w.SitDown(sits); f.F(lies).health = 0; f.F(lies).phase = Phase::Dead; f.F(near).position = {3.0f, 0};
    f.Open(); f.PlantIt(); f.Go(60); CHECK(f.F(near).health == 1000.0f && f.boons.Names() == 0);                       // nobody has fallen here
    CHECK(f.w.Rise(sits, Team::Enemy)); f.Go(61); CHECK(InFight(f.F(sits))); f.Kill(f.w.Now() + 5, sits); f.Go(40); CHECK(Near(1000.0f - f.F(near).health, 15.0f) && f.boons.Names() == 1);
}

// ---- The list ----------------------------------------------------------------------------------------------------------------------------

void WhatIsWritten() {
    const Boons order{"boon_wide_cloth", "boon_deep_pole", "boon_no_banner", "boon_bait_cloth", "boon_name_thread", "boon_carried_banner", "boon_fallen_fire", "boon_banner_hedge"};
    const std::vector<std::string> does{"banner_wide", "banner_deep", "banner_none", "banner_bait", "banner_names", "banner_carried", "banner_fire", "banner_hedge"};
    std::vector<const BoonDef*> found;
    for (const BoonDef& b : Four().content.boons) if (b.fromChapterId == "ch4") found.push_back(&b);
    CHECK(Four().content.boons.size() == 50 && ImplementedBehaviours().size() == 56 && found.size() == order.size());
    for (std::size_t i = 0; i < found.size() && i < order.size(); ++i) {
        const BoonDef& b = *found[i];
        CHECK(b.id == order[i] && b.behaviour == does[i] && ImplementedBehaviours()[42 + i] == does[i] && b.minRank == Rank::Hatamoto && b.mods.empty() && b.requires_.empty() && b.laterDescription.empty());
        CHECK(b.school == (i < 6 ? "旗印" : i == 6 ? "怨火" : "竹枪") && b.rarity == (i < 3 ? 0 : i < 7 ? 1 : 2));
    }
}

}  // namespace

int main() {
    WhatIsWritten(); WideCloth(); DeepPole(); NoBanner(); NoGapBesideABoss(); BaitCloth(); NameThread(); CarriedBanner(); FallenFire(); BannerHedge(); PlantingIsNoDeed(); WhoSitsIsNotDead();
    return Report("combat_boons_ch4");
}
