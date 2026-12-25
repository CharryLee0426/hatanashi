// The six boons that chapter 5 adds. Five of them speak of the orders that he gives and one of those that he does not: each with it and without it and just
// outside its limits, beside each other, and that what one of the older ones says of a blow of his is not meant for his men.
#include "BoonFight.h"
#include "BotsOrders.h"
#include "Chapter5.h"
using namespace shipped;
using boon_fight::Near;
using boon_fight::Seconds;
using boon_fight::Tells;

namespace {

using Boons = std::vector<std::string>;
constexpr Vec2 kAhead{1, 0};

const std::string& Card(const char* id) { return Boon(Five().content, id).description; }
// The words on which the sense of a card hangs, in their order: numbers alone do not say whether something is more or less, or when it holds.
bool Says(const char* id, const std::vector<const char*>& words) {
    std::size_t at = 0;
    for (const char* word : words) { at = Card(id).find(word, at); if (at == std::string::npos) { std::printf("  \"%s\" should say \"%s\"\n", Card(id).c_str(), word); return false; } at += std::string_view(word).size(); }
    return true;
}
constexpr int kAll = 6;                                                                       // ChapterOrders::most
const OrdersDef& Plain() { static const OrdersDef orders = orders::General().orders; return orders; }
const career::Place& Hall() { static const career::Place place = [] { career::Place p; p.edge = 20; p.start = {0, 0}; p.spawns = career::Ring(20); return p; }(); return place; }

// He stands in the middle of a wide hall with a baton in his belt. Whoever else is there does what the test says and nothing else.
struct Scene : orders::Field {
    RunState run; BoonEffects boons;
    explicit Scene(Boons owned, const FighterDef& hero = orders::General(100000), int left = 5) : orders::Field(Hall(), 1, hero, left), boons(Five().content, run) { run.chapterId = "ch5"; run.boons = std::move(owned); run.health = hero.maxHealth; }
    Scene(const Scene&) = delete;
    void Open() { boons.EnterRoom(world, player); }
    Fighter& Me() { return *world.FindMutable(player); }
    FighterId Post(Vec2 at, const char* id = "enemy_post") {
        FighterDef d = boon_fight::Enemy(id); d.maxHealth = d.maxPosture = 100000; d.moveSpeed = 0;
        for (MoveDef& m : d.moves) m.range = 4;
        d.moves.push_back(boon_fight::Swing("seize", Telegraph::Unparryable, 12, 0)); d.moves.back().range = 4; d.moves.back().arcDegrees = 160;
        return world.Add(d, Team::Enemy, at, kAhead * -1.0f);
    }
    void Strikes(FighterId who, const char* move) { world.Submit(who, {CommandKind::Attack, Hero().position - Of(who).position, move}); Wait(8); }
    // What a cut of his own takes from somebody.
    float Cut(FighterId who) {
        Me().stamina = Me().def.maxStamina; Fighter& foe = *world.FindMutable(who); const Vec2 at = foe.position; foe.position = Me().position + Vec2{1.4f, 0}; const float before = foe.health;
        Go({CommandKind::Attack, kAhead, "move_player_katana_1"}); Wait(45); const float lost = before - Of(who).health; world.FindMutable(who)->position = at; return lost;
    }
};

// ---- What they make of the orders ----------------------------------------------------------------------------------------------------------

void WhatTheyChange() {
    const auto of = [](const Boons& owned, FighterDef hero = orders::General(), int times = 1) { Scene s(owned, hero); for (int i = 0; i < times; ++i) s.Open(); return s.Me().def.orders; };
    CHECK(Plain().charge.ticks == 420 && Plain().shield.ticks == 300 && Plain().shield.hits == 2 && Plain().volley.again == 0 && !Plain().spares);
    const OrdersDef none = of({}); CHECK(none.charge.ticks == 420 && none.shield.ticks == 300 && none.shield.hits == 2 && none.volley.again == 0 && !none.spares);
    for (const int times : {1, 3}) {                                                       // whoever goes in again has it no better and no worse
        const OrdersDef drum = of({"boon_long_drum"}, orders::General(), times); CHECK(drum.charge.ticks == 780 && drum.charge.men == 2 && drum.shield.ticks == 300 && drum.shield.hits == 2 && drum.volley.again == 0 && !drum.spares);
        const OrdersDef shield = of({"boon_double_shield"}, orders::General(), times); CHECK(shield.shield.hits == 4 && shield.shield.ticks == 450 && shield.shield.men == 2 && shield.charge.ticks == 420 && shield.volley.again == 0);
        const OrdersDef rank = of({"boon_second_rank"}, orders::General(), times); CHECK(rank.volley.again == 40 && rank.volley.againShare == 0.5f && rank.volley.men == 3 && rank.volley.after == Plain().volley.after && rank.charge.ticks == 420);
        const OrdersDef spare = of({"boon_spare_men"}, orders::General(), times); CHECK(spare.spares && spare.volley.men == 3 && spare.charge.men == 2 && spare.shield.men == 2 && spare.charge.ticks == 420 && spare.shield.ticks == 300 && spare.shield.hits == 2 && spare.volley.again == 0 && spare.volley.after == Plain().volley.after);
        const OrdersDef all = of({"boon_spare_men", "boon_double_shield", "boon_long_drum", "boon_second_rank"}, orders::General(), times); CHECK(all.spares && all.charge.ticks == 780 && all.charge.men == 2 && all.shield.ticks == 450 && all.shield.men == 2 && all.shield.hits == 4 && all.volley.again == 40 && all.volley.men == 3);
        const OrdersDef quiet = of({"boon_walk_alone", "boon_called_name"}, orders::General(), times); CHECK(quiet.charge.ticks == 420 && quiet.shield.ticks == 300 && !quiet.spares && quiet.volley.again == 0);
    }
    FighterDef better = orders::General(); better.orders.charge.ticks = 800; better.orders.shield.hits = 5; better.orders.shield.ticks = 460; const OrdersDef kept = of({"boon_long_drum", "boon_double_shield"}, better); CHECK(kept.charge.ticks == 800 && kept.shield.hits == 5 && kept.shield.ticks == 460);      // they never take anything away
    // Where a boss is, the bundles stand as long as always.
    Scene s({"boon_long_drum", "boon_double_shield"}); s.Post({9, 0}, "boss_x"); s.Open(); CHECK(s.Me().def.orders.shield.hits == 4 && s.Me().def.orders.shield.ticks == 300 && s.Me().def.orders.charge.ticks == 780);
}

// ---- 长鼓, 叠盾, 二列 ---------------------------------------------------------------------------------------------------------------------------

// For how long two men keep busy whom they have hold of; how often he is sheltered by bundles that nobody strikes at.
Tick Holds(const Boons& owned) {
    Scene s(owned); s.Post({5, 1}); s.Post({5, -1}); s.Open(); s.Give(OrderKind::Charge, kAhead); Tick from = 0;
    for (int i = 0; i < 900 && s.Told(WorldEventKind::ManGoes) < 2; ++i) { s.Go(); if (from == 0 && s.Mine().sent.size() == 2 && s.Mine().sent[0].first > 0) from = s.Mine().sent[0].first; if (s.Told(WorldEventKind::ManGoes) > 0) return s.world.Now() - from; }
    return 0;
}
void LongDrum() { CHECK(Holds({}) == 420 && Holds({"boon_long_drum"}) == 780 && Tells(Card("boon_long_drum"), {Seconds(780), Seconds(420)}) && Says("boon_long_drum", {"下令突击时", "缠住", "原来是"})); }

struct Bundles { int blows = 0; Tick stand = 0; };
Bundles Shelter(const Boons& owned) {
    Bundles out;
    {   Scene s(owned); const FighterId foe = s.Post({2.6f, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); const float whole = s.Hero().health;
        for (; out.blows < 20 && s.Told(WorldEventKind::ManGoes) == 0; ++out.blows) s.Strikes(foe, "normal");
        CHECK(s.Hero().health == whole && s.Told(WorldEventKind::AllyFell) == 0); }
    {   Scene s(owned); s.Post({9, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); Tick from = 0; for (int i = 0; i < 600 && s.Told(WorldEventKind::ManGoes) < 1; ++i) { s.Go(); if (from == 0 && s.Mine().sent.size() == 2 && s.Mine().sent[0].busy > 0) from = s.Mine().sent[0].busy; } out.stand = s.world.Now() - from; }
    return out;
}
void DoubleShield() {
    // Each blow takes one off one bundle; the first of the two is gone when it has met as many as it withstands.
    const Bundles plain = Shelter({}), twice = Shelter({"boon_double_shield"});
    std::printf("  a bundle: %d blows, with 叠盾 %d; they stand %d ticks, %d\n", plain.blows, twice.blows, plain.stand, twice.stand);
    CHECK(twice.blows > plain.blows && plain.stand == 300 && twice.stand == 450);
    for (const bool owned : {false, true}) {                                              // both bundles together
        Scene s(owned ? Boons{"boon_double_shield"} : Boons{}); s.Post({2.6f, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); int all = 0; for (const FighterId id : s.came) all += s.Of(id).coverHits; CHECK(all == (owned ? 8 : 4));
    }
    CHECK(Tells(Card("boon_double_shield"), {4, static_cast<float>(Plain().shield.hits), Seconds(450 - Plain().shield.ticks)}) && Says("boon_double_shield", {"下令护卫时", "每面竹束", "原来是", "多立", "只要有一面立到最后", "还给你", "首领在场时只多挡", "不多立", "令也不还"}));
}

// The order comes back when a bundle has stood to the end: one of the two is enough, once for each order, and not where a boss is.
void ComesBack() {
    const auto left = [](const Boons& owned, int broken, const char* who = "enemy_post") {
        Scene s(owned); s.Post({9, 0}, who); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); CHECK(s.Mine().left == 4);
        for (int i = 0; i < broken; ++i) for (const Prop& p : std::vector<Prop>(s.world.Props().begin(), s.world.Props().end())) if (p.def.carrier == s.came[static_cast<std::size_t>(i)]) { s.world.FindMutable(p.def.carrier)->coverHits = 0; CHECK(s.world.RemoveProp(p.id)); }
        s.Wait(600); CHECK(s.Mine().kind == OrderKind::None && s.Mine().given == 1 && s.Mine().men.size() == 9); return s.Mine().left;
    };
    const Boons with{"boon_double_shield"};
    CHECK(left({}, 0) == 4 && left(with, 0) == 5 && left(with, 1) == 5 && left(with, 2) == 4 && left(with, 0, "boss_x") == 4);
    // Every one of them, and no other order; and it stays an order that he has given.
    { Scene s({"boon_double_shield", "boon_walk_alone"}, orders::General(100000), kAll); s.Post({9, 0}); s.Open(); CHECK(s.boons.WalksAlone(s.world)); for (int i = 1; i <= 3; ++i) { s.Give(OrderKind::Shield, kAhead); CHECK(s.Mine().left == kAll - 1); s.Wait(600); CHECK(s.Mine().left == kAll && s.Mine().given == i && !s.boons.WalksAlone(s.world)); }
      s.Give(OrderKind::Charge, kAhead); s.Wait(600); s.Give(OrderKind::Volley, kAhead); s.Wait(200); CHECK(s.Mine().left == kAll - 2 && s.Mine().given == 5); }
    // The fight ends while they stand: he has it back at once, and only once, whether they go or a later wave breaks them.
    { Scene s(with); const FighterId foe = s.Post({9, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); s.world.Inflict(s.player, foe, 1e6f, 0, "test"); s.Go(); CHECK(s.Of(foe).phase == Phase::Dead); s.Go(); CHECK(s.Mine().left == 5 && s.Mine().kind == OrderKind::Shield); s.Post({9, 0}); s.Wait(600); CHECK(s.Mine().left == 5 && s.Mine().kind == OrderKind::None); }
    { Scene s({}); const FighterId foe = s.Post({9, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); s.world.Inflict(s.player, foe, 1e6f, 0, "test"); s.Wait(600); CHECK(s.Mine().left == 4); }
    // The fight ends before anybody has come in with one, or when the last is broken: nothing.
    { Scene s(with); const FighterId foe = s.Post({9, 0}); s.late = true; s.Open(); s.Give(OrderKind::Shield, kAhead); s.world.Inflict(s.player, foe, 1e6f, 0, "test"); s.Wait(300); CHECK(s.Mine().left == 4 && s.Mine().kind == OrderKind::None); }
    // Men who have to go back before the time is over bring nothing home, with 惜兵 as little as without it.
    for (const bool spares : {false, true}) {
        Scene s(spares ? Boons{"boon_double_shield", "boon_spare_men"} : with); const FighterId foe = s.Post({2.6f, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); for (const FighterId id : s.came) s.world.FindMutable(id)->health = 5;
        s.Strikes(foe, "seize"); s.Wait(600); CHECK(s.Mine().kind == OrderKind::None && s.Told(WorldEventKind::ManRetires) == (spares ? 2 : 0) && s.Mine().left == 4);
    }
    // Whoever falls while they stand has nothing back, and an order more than there are men to hear it is none.
    { Scene s(with, orders::General()); s.Post({9, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); s.world.Inflict(1, s.player, 1e6f, 0, "test"); s.Wait(30); CHECK(s.Hero().phase == Phase::Dead && s.Mine().left == 4); }
    { Scene s(with); s.world.TakeBaton(s.player, 5, {orders::Nine()[0], orders::Nine()[1], orders::Nine()[2]}); s.Post({9, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(600); CHECK(s.Mine().left == 4 && s.Mine().men.size() == 3); for (const std::string& id : s.Mine().men) CHECK(!id.empty()); }
}

void SecondRank() {
    Scene s({"boon_second_rank"}); const FighterId a = s.Post({6, 0}), b = s.Post({8, 1}), c = s.Post({8, -1}), d = s.Post({12, 0}); s.Open();
    const auto lost = [&](FighterId id) { const Fighter& f = s.Of(id); return Vec2{f.def.maxHealth - f.health, f.posture}; };
    s.Go(orders::Orders(OrderKind::Volley, kAhead)); s.Wait(49); CHECK(lost(a).x == 0); s.Go(); const Tick first = s.world.Now(); CHECK(lost(a).x == 45 && lost(b).x == 45 && lost(c).x == 45 && lost(d).x == 0 && Near(lost(a).y, 40, 0.5f));
    const float before = lost(a).y; s.Wait(39); CHECK(lost(a).x == 45 && s.Mine().kind == OrderKind::Volley && s.world.WhyNot(s.player, OrderKind::Charge) == OrderBar::UnderWay); const float settled = lost(a).y; s.Go();
    CHECK(s.world.Now() - first == 40 && lost(a).x == 67.5f && lost(b).x == 67.5f && lost(c).x == 67.5f && lost(d).x == 0 && Near(lost(a).y - settled, 20, 0.5f) && before >= settled);
    s.Wait(200); CHECK(lost(a).x == 67.5f && s.Mine().given == 1 && s.Mine().left == 4 && s.Mine().men.size() == 9);        // it is one order, there is no third round, and it costs one
    CHECK(Tells(Card("boon_second_rank"), {0.67f}) && Says("boon_second_rank", {"下令齐射时", "头一轮响过", "再放一轮", "伤害和架势伤害减半", "首领会闪开第二轮"}));
    // The fan is that of the order: whoever has walked out of it by then is not hit again, and whoever has come into it is.
    Scene t({"boon_second_rank"}); const FighterId out = t.Post({6, 0}), in = t.Post({-6, 0}); t.Open(); t.Go(orders::Orders(OrderKind::Volley, kAhead)); t.Wait(52); t.world.FindMutable(out)->position = {0, 9}; t.world.FindMutable(in)->position = {7, 1}; t.Wait(60);
    CHECK(t.Of(out).def.maxHealth - t.Of(out).health == 45 && t.Of(in).def.maxHealth - t.Of(in).health == 22.5f);
    // A boss takes the first round as he takes any, whole or his share of it, and steps out of the second; his men beside him do not. The next volley has a first round again.
    for (const float share : {0.6f, 1.0f}) {
        Scene u({"boon_second_rank"}); const FighterId boss = u.Post({6, 0}, "boss_x"), man = u.Post({7, 1}); u.world.FindMutable(boss)->volleyTaken = share; u.Open(); int evaded = 0;
        for (int i = 1; i <= 2; ++i) {
            u.Go(orders::Orders(OrderKind::Volley, kAhead)); for (int k = 0; k < 150; ++k) { u.Go(); for (const CombatEvent& e : u.world.Events()) evaded += e.target == boss && e.attacker == u.player && e.outcome == HitOutcome::Dodged; }
            CHECK(Near(u.Of(boss).def.maxHealth - u.Of(boss).health, 45 * share * static_cast<float>(i), 0.05f) && u.Of(man).def.maxHealth - u.Of(man).health == 67.5f * static_cast<float>(i) && evaded == i);
        }
        const float before = u.Of(boss).health; CHECK(u.Cut(boss) > 5 && u.Of(boss).health < before);      // and out of nothing else
    }
    // A bundle is worn by one for each ball.
    Scene v({"boon_second_rank"}); v.Post({8, 0}); PropDef cover; cover.at = {6, 0}; cover.radius = 0.7f; cover.hits = 5; const PropId stone = v.world.AddProp(cover); v.Open(); v.Give(OrderKind::Volley, kAhead); v.Wait(90); CHECK(v.world.FindProp(stone) && v.world.FindProp(stone)->hitsLeft == 3);
}

// ---- 应名 ---------------------------------------------------------------------------------------------------------------------------------

void CalledName() {
    const FighterDef hero = orders::General(); CHECK(hero.maxHealth == 140);
    const auto gives = [&](const Boons& owned, float health, OrderKind kind) { Scene s(owned, hero); s.Post({8, 0}); s.Open(); s.Me().health = health; s.Go(orders::Orders(kind, kAhead)); s.Wait(19); CHECK(s.Hero().health == health); s.Go(); CHECK(s.Told(WorldEventKind::OrderGiven) == 1 && s.run.health == s.Hero().health); s.Wait(30); return s.Hero().health - health; };
    for (const OrderKind kind : {OrderKind::Volley, OrderKind::Charge, OrderKind::Shield}) { CHECK(gives({"boon_called_name"}, 56, kind) == 15 && gives({"boon_called_name"}, 1, kind) == 15 && gives({"boon_called_name"}, 56.5f, kind) == 0 && gives({}, 40, kind) == 0); }
    CHECK(Tells(Card("boon_called_name"), {40, 15, 8}) && Says("boon_called_name", {"不高于上限的", "时下令", "恢复", "首领在场时是", "每间房只有一次"}));
    // Two fifths of what he can have, whatever that is: with 160 it is 64. And never more than all of it.
    for (const float most : {160.0f, 100.0f, 20.0f}) for (const float above : {0.0f, 0.5f}) {
        Scene s({"boon_called_name"}, orders::General(most)); s.Post({8, 0}); s.Open(); const float has = most * 0.4f + above; s.Me().health = has; s.Give(OrderKind::Volley, kAhead); CHECK(s.Hero().health == (above > 0 ? has : std::min(most, has + 15)));
    }
    { Scene s({"boon_called_name"}, hero); s.Post({8, 0}, "boss_x"); s.Open(); s.Me().health = 40; s.Give(OrderKind::Volley, kAhead); CHECK(s.Hero().health == 48 && !s.boons.HearsHisName()); }
    // An order that comes too early leaves the next one its chance; the one that heals takes it, however often he is hurt again. In the next room he has it again.
    Scene s({"boon_called_name"}, hero); s.Post({8, 0}); s.Open(); CHECK(s.boons.HearsHisName()); s.Me().health = 100; s.Give(OrderKind::Volley, kAhead); s.Wait(60); CHECK(s.Hero().health == 100 && s.boons.HearsHisName());
    s.Me().health = 30; s.Give(OrderKind::Volley, kAhead); CHECK(s.Hero().health == 45 && !s.boons.HearsHisName()); s.Wait(60);
    for (int i = 0; i < 2; ++i) { s.Me().health = 20; s.Give(OrderKind::Volley, kAhead); CHECK(s.Hero().health == 20); s.Wait(60); } CHECK(s.Told(WorldEventKind::OrderGiven) == 4);
    s.run.health = 20; s.Open(); CHECK(s.boons.HearsHisName()); s.Give(OrderKind::Volley, kAhead); CHECK(s.Hero().health == 35);
    // What was not given heals nobody: a blow comes first, he has none left, nobody stands against him.
    { Scene t({"boon_called_name"}, hero); t.Post({8, 0}); t.Open(); t.Me().health = 50; t.Go(orders::Orders(OrderKind::Volley, kAhead)); t.Wait(10); t.world.Inflict(1, t.player, 1, 1, "test"); t.Wait(60); CHECK(t.Hero().health == 49 && t.boons.HearsHisName()); }
    { Scene t({"boon_called_name"}, hero, 0); t.Post({8, 0}); t.Open(); t.Me().health = 50; t.Give(OrderKind::Volley, kAhead); t.Wait(60); CHECK(t.Hero().health == 50 && t.boons.HearsHisName()); }
    { Scene t({"boon_called_name"}, hero); t.Open(); t.Me().health = 50; t.Give(OrderKind::Volley, kAhead); t.Wait(60); CHECK(t.Hero().health == 50 && t.boons.HearsHisName()); }
    // On the tick of the order the last blow lands: it is given, and calls nobody back.
    { Scene t({"boon_called_name"}, hero); const FighterId foe = t.Post({2, 0}); t.world.FindMutable(foe)->def.moves[0].damage = 500; t.Open(); t.Me().health = 50; t.Go(orders::Orders(OrderKind::Volley, kAhead)); t.Wait(14); t.world.Submit(foe, {CommandKind::Attack, kAhead * -1.0f, "normal"});
      t.Wait(6); CHECK(t.Told(WorldEventKind::OrderGiven) == 1); t.Wait(10); CHECK(t.Hero().phase == Phase::Dead && t.Hero().health == 0 && t.run.health == 0); }
    // Nor does an order of somebody else's.
    { Scene t({"boon_called_name"}, hero); t.Post({8, 0}); const FighterId other = t.world.Add(orders::General(), Team::Player, {0, 2}, kAhead); t.world.TakeBaton(other, 3, orders::Nine()); t.Open(); t.Me().health = 50; t.world.Submit(other, orders::Orders(OrderKind::Volley, kAhead)); t.Wait(60); CHECK(t.Told(WorldEventKind::OrderGiven) == 1 && t.Hero().health == 50 && t.boons.HearsHisName()); }
    CHECK(!BoonEffects(Five().content, s.run).HearsHisName());                               // nobody has gone into a room with it yet
}

// What a blow that he meets with his guard up, or a ground that burns, does to his health and his posture; with his men there, or without them.
Vec2 Suffers(const Boons& owned, bool ground, bool men, int left = 5) {
    Scene s(owned, orders::General(100000), left); const FighterId foe = s.Post({2.6f, 0}); s.Post({-9, 1}); s.Post({-9, -1}); s.world.FindMutable(foe)->def.moves[0].damage = 200; s.Open(); if (men) { s.Me().facing = kAhead * -1.0f; s.Give(OrderKind::Charge, kAhead * -1.0f); s.Wait(80); }
    const float before = s.Me().health;
    if (ground) { HazardDef fire; fire.from = s.Me().position; fire.warn = 5; fire.active = 1; fire.damage = 20; fire.harms = Harms::Player; fire.owner = foe; fire.cause = "fire"; s.world.AddHazard(fire); s.Wait(12); return {before - s.Me().health, s.Me().posture}; }
    s.Me().posture = 0;
    s.world.Submit(s.player, {CommandKind::Guard, kAhead, {}}); s.Wait(30, {CommandKind::Guard, kAhead, {}}); bool blocked = false;
    s.world.Submit(foe, {CommandKind::Attack, kAhead * -1.0f, "normal"}); for (int i = 0; i < 10; ++i) { s.Go({CommandKind::Guard, kAhead, {}}); for (const CombatEvent& e : s.world.Events()) blocked = blocked || (e.target == s.player && e.outcome == HitOutcome::Blocked); }
    CHECK(blocked); return {before - s.Me().health, s.Me().posture};
}

// ---- 惜兵 ---------------------------------------------------------------------------------------------------------------------------------

void SpareMen() {
    for (const bool owned : {false, true}) {
        Scene s(owned ? Boons{"boon_spare_men"} : Boons{}); const FighterId foe = s.Post({2.6f, 0}); s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(75); for (const FighterId id : s.came) s.world.FindMutable(id)->health = 5;
        s.Strikes(foe, "seize"); s.Wait(20);
        CHECK(s.Told(WorldEventKind::AllyFell) == (owned ? 0 : 2) && s.Told(WorldEventKind::ManRetires) == (owned ? 2 : 0) && s.Mine().fallen.size() == (owned ? 0u : 2u) && s.Mine().men.size() == (owned ? 9u : 7u) && s.Mine().kind == OrderKind::None);
        s.Give(OrderKind::Charge, kAhead); CHECK(s.Mine().given == 2 && s.Mine().sent.size() == 2);                          // and nobody waits for them
    }
    // As long as they are there he is hurt less: from the tick on which the first of them comes in to the one on which the last is gone. What it does to his posture stays, and a volley brings nobody.
    const auto hurts = [](Scene& s, FighterId by) { const float before = s.Me().health; s.world.Inflict(by, s.player, 0, 0, "test"); s.Strikes(by, "normal"); return before - s.Me().health; };
    float whole = 0, posture = 0; { Scene s({}); const FighterId foe = s.Post({2.6f, 0}); s.Open(); whole = hurts(s, foe); posture = s.Me().posture; CHECK(whole > 0 && posture > 0); }
    for (const OrderKind kind : {OrderKind::Volley, OrderKind::Charge, OrderKind::Shield}) for (const bool owned : {false, true}) {
        Scene s(owned ? Boons{"boon_spare_men"} : Boons{}); const FighterId foe = s.Post({2.6f, 0}); s.Post({-9, 0}); s.Open(); s.Me().facing = kAhead * -1.0f;
        CHECK(!s.boons.Attended(s.world) && Near(hurts(s, foe), whole, 1e-3f)); s.Wait(60); s.Go(orders::Orders(kind, kAhead * -1.0f)); s.Wait(10); CHECK(!s.boons.Attended(s.world)); s.Wait(80);          // behind his back, where no bundle stands
        const bool there = owned && kind != OrderKind::Volley; CHECK(s.boons.Attended(s.world) == there); s.Me().posture = 0; const float share = hurts(s, foe) / whole; CHECK(Near(share, there ? 0.75f : 1.0f, 1e-3f) && Near(s.Me().posture, posture, 0.5f));
        s.Wait(700); CHECK(s.Mine().kind == OrderKind::None && !s.boons.Attended(s.world) && Near(hurts(s, foe), whole, 1e-3f));
    }
    { Scene s({"boon_spare_men"}); s.Post({9, 0}); s.late = true; s.Open(); s.Give(OrderKind::Shield, kAhead); s.Wait(60); CHECK(s.Mine().sent.size() == 2 && !s.boons.Attended(s.world)); }      // they have been called, and nobody has come in
    {   // one of them has come in and is gone again, the other is still on his way
        Scene s({"boon_spare_men"}); s.Post({9, 0}); s.late = true; s.Open(); s.Give(OrderKind::Shield, kAhead); const FighterId one = s.world.AddOrdered(Enemy4(s.Mine().sent[0].id).fighter, 0, {-3, 0}); s.Wait(5); CHECK(one != kNoFighter && s.boons.Attended(s.world));
        s.world.Inflict(1, one, 1000, 0, "test"); s.Wait(3); CHECK(s.Told(WorldEventKind::ManRetires) == 1 && s.Mine().sent.size() == 2 && !s.boons.Attended(s.world));
    }
    // Where a boss is, it is the smaller share. And it is a share of whatever takes health from him, a ground that burns too. What he blocks takes none, and weighs on his posture as it always does.
    const auto blow = [](const Boons& owned, const char* who) { Scene s(owned); const FighterId foe = s.Post({2.6f, 0}, who); s.Open(); s.Me().facing = kAhead * -1.0f; s.Give(OrderKind::Charge, kAhead * -1.0f); s.Wait(80); const float before = s.Me().health; s.Strikes(foe, "normal"); return before - s.Me().health; };
    CHECK(Near(blow({"boon_spare_men"}, "boss_x") / blow({}, "boss_x"), 0.9f, 1e-3f) && Near(blow({"boon_spare_men"}, "enemy_post") / blow({}, "enemy_post"), 0.75f, 1e-3f));
    const Vec2 fire = Suffers({}, true, true), guard = Suffers({}, false, true), less = Suffers({"boon_spare_men"}, true, true), same = Suffers({"boon_spare_men"}, false, true);
    CHECK(fire.x > 0 && Near(less.x / fire.x, 0.75f, 1e-3f) && guard.x == 0 && guard.y > 0 && same.x == 0 && same.y == guard.y);
    CHECK(Tells(Card("boon_spare_men"), {25, 10}) && Says("boon_spare_men", {"自己退下", "不会死", "突击和护卫的人在场时", "你受到的伤害降低", "首领在场时是"}));
}

// ---- 独行 ---------------------------------------------------------------------------------------------------------------------------------

void WalkAlone() {
    const FighterDef hero = orders::General(100000); Scene off({}, hero, kAll); const FighterId there = off.Post({5, 0}); off.Open(); const float plain = off.Cut(there), presses = off.Of(there).posture; CHECK(plain > 5 && presses > 0 && !off.boons.WalksAlone(off.world));
    CHECK(kAll == Five().content.chapters.at(4).orders.most && Five().content.chapters.at(4).id == "ch5");
    for (const char* who : {"enemy_post", "boss_x"}) {
        const float more = std::string(who) == "boss_x" ? 1.1f : 1.35f; Scene s({"boon_walk_alone"}, hero, kAll); const FighterId foe = s.Post({5, 0}, who); s.Open(); CHECK(s.boons.WalksAlone(s.world) && Near(s.Cut(foe) / plain, more, 2e-3f) && Near(s.Of(foe).posture, presses, 0.01f));
        // To point is not to have given: a blow that stops him leaves him what he has. The tenth of a second in which it is given takes it.
        s.Go(orders::Orders(OrderKind::Volley, kAhead)); s.Wait(10); s.world.Inflict(foe, s.player, 1, 1, "test"); s.Wait(40); CHECK(s.boons.WalksAlone(s.world) && Near(s.Cut(foe) / plain, more, 2e-3f));
        s.Give(OrderKind::Shield, kAhead * -1.0f); CHECK(!s.boons.WalksAlone(s.world)); s.Wait(500); CHECK(Near(s.Cut(foe) / plain, 1.0f, 2e-3f) && !s.boons.WalksAlone(s.world));      // and it stays so when they are gone
        s.world.TakeBaton(s.player, kAll, orders::Nine()); s.Open(); CHECK(s.boons.WalksAlone(s.world) && Near(s.Cut(foe) / plain, more, 2e-3f));                    // the next room
    }
    // Where a boss is, it is the smaller share against everybody, also when he comes later.
    { Scene s({"boon_walk_alone"}, hero, kAll); const FighterId foe = s.Post({5, 0}); s.Open(); CHECK(Near(s.Cut(foe) / plain, 1.35f, 2e-3f)); s.Post({9, 3}, "boss_x"); CHECK(Near(s.Cut(foe) / plain, 1.1f, 2e-3f)); }
    // It is for whoever gives none, and not for whoever has one to spare: who has fewer than he can have has nothing of it, except where a boss is.
    for (const int left : {0, 3, kAll - 1, kAll, kAll + 1}) {
        Scene s({"boon_walk_alone"}, hero, left); const FighterId foe = s.Post({5, 0}); s.Open(); CHECK(s.boons.WalksAlone(s.world) == (left >= kAll) && Near(s.Cut(foe) / plain, left >= kAll ? 1.35f : 1.0f, 2e-3f));
        Scene t({"boon_walk_alone"}, hero, left); const FighterId lord = t.Post({5, 0}, "boss_x"); t.Open(); CHECK(t.boons.WalksAlone(t.world) && Near(t.Cut(lord) / plain, 1.1f, 2e-3f));
    }
    // And he is hurt less, by whatever it is, but where a boss is.
    const Boons walks{"boon_walk_alone"}; const Vec2 fire = Suffers({}, true, false, kAll), guard = Suffers({}, false, false, kAll);
    CHECK(fire.x > 0 && Near(Suffers(walks, true, false, kAll).x / fire.x, 0.85f, 1e-3f) && Suffers(walks, true, false, kAll - 1).x == fire.x && guard.y > 0 && Suffers(walks, false, false, kAll).y == guard.y);
    const auto bare = [&](const Boons& owned, const char* who) { Scene s(owned, hero, kAll); const FighterId foe = s.Post({2.6f, 0}, who); s.Open(); const float before = s.Me().health; s.Strikes(foe, "normal"); return Vec2{before - s.Me().health, s.Me().posture}; };
    CHECK(Near(bare({"boon_walk_alone"}, "enemy_post").x / bare({}, "enemy_post").x, 0.85f, 1e-3f) && bare({"boon_walk_alone"}, "enemy_post").y == bare({}, "enemy_post").y && bare({"boon_walk_alone"}, "boss_x").x == bare({}, "boss_x").x);
    // A guard that his cut meets takes no more of it.
    const auto pushes = [&](const Boons& owned) { Scene s(owned, hero, kAll); const FighterId foe = s.Post({5, 0}); s.Open(); s.world.FindMutable(foe)->position = {1.4f, 0}; s.Wait(20); const auto up = [&] { s.world.Submit(foe, {CommandKind::Guard, kAhead * -1.0f, {}}); }; bool blocked = false;
        for (int i = 0; i < 80; ++i) { up(); s.Go(i == 30 ? Command{CommandKind::Attack, kAhead, "move_player_katana_1"} : Command{}); for (const CombatEvent& e : s.world.Events()) blocked = blocked || (e.target == foe && e.outcome == HitOutcome::Blocked); } CHECK(blocked); return Vec2{s.Of(foe).def.maxHealth - s.Of(foe).health, s.Of(foe).posture}; };
    CHECK(pushes({"boon_walk_alone"}).x == pushes({}).x && pushes({"boon_walk_alone"}).y == pushes({}).y);
    // What all of them together make of a blow beyond six times counts a quarter, and this one stands under that rule with the others.
    const auto blow = [](std::vector<std::string> owned) {
        for (const char* id : {"boon_borrowed_breath", "boon_spear_tip", "boon_follow_through", "boon_backstab"}) owned.push_back(id);
        boon_fight::Fight f(owned, boon_fight::Hero(), Five().content); f.run.chapterId = "ch5"; FighterDef giant = boon_fight::Enemy(); giant.maxHealth = 1000; const FighterId foe = f.Add({1.9f, 0}, giant, kAhead); f.Open(); f.To(5);
        f.Me().stamina = 40; f.w.Break(kNoFighter, foe, 120, "misfire"); return f.Cut(10, foe).x / 10.0f;
    };
    const float four = blow({}), five = blow(walks); CHECK(four > 4.6f && four < 6 && four * 1.35f > 6.2f && Near(five, 6 + (four * 1.35f - 6) / 4, 0.01f));
    // The volley is not a blow of his, neither for this one nor for any other that makes his blows the stronger.
    for (const char* id : {"boon_walk_alone", "boon_blood_rush", "boon_spear_tip"}) { Scene s({id}); const FighterId foe = s.Post({6, 0}); s.Open(); s.Give(OrderKind::Volley, kAhead); s.Wait(60); CHECK(s.Of(foe).def.maxHealth - s.Of(foe).health == 45); }
    // And without a baton he walks alone all the time.
    { Scene s({"boon_walk_alone"}, hero, -1); const FighterId foe = s.Post({5, 0}); s.Open(); CHECK(s.boons.WalksAlone(s.world) && Near(s.Cut(foe) / plain, 1.35f, 2e-3f)); }
    // The order that he brings home, by the way of the game: out of a room in which he has given none, never beyond what he can have, and neither out of a rest nor out of a shop.
    const auto after = [&](const Boons& owned, const char* room, int orders, bool gives, bool fought = true) {
        Profile p = Taisho(); RunDirector d(Five().content, p); CHECK(d.Begin("ch5", 5).ok); p.run.boons = owned; p.run.orders = orders; p.run.roomId = room; p.run.given = 0; p.run.depth = 3; p.run.group = fought ? 0 : -1;
        orders::Field s(Hall(), 1, HeroIn(Five().content, "ch5", Rank::Taisho), -1); d.HandBaton(s.world, s.player); FighterDef post; post.id = "enemy_post"; post.maxHealth = 1000; post.moveSpeed = 0; s.world.Add(post, Team::Enemy, {6, 0}, {-1, 0});
        if (gives) { s.Go(orders::Orders(OrderKind::Volley, kAhead)); s.Wait(60); d.KeepOrders(s.world); CHECK(p.run.given == 1); }
        d.FightWon(fought); return p.run.orders;
    };
    const Boons alone{"boon_walk_alone"}; const int most = Five().content.chapters.at(4).orders.most;
    CHECK(after({}, "room_ch5_stone_steps", 3, false) == 3 && after(alone, "room_ch5_stone_steps", 3, false) == 4 && after(alone, "room_ch5_stone_steps", 3, true) == 2 && after(alone, "room_ch5_stone_steps", most, false) == most && after(alone, "room_ch5_armoury", 3, false, false) == 3 && after(alone, "room_ch5_stone_steps", 3, false, false) == 3);
    CHECK(Tells(Card("boon_walk_alone"), {1, static_cast<float>(most), static_cast<float>(most), 35, 15, 10}) && Says("boon_walk_alone", {"没有下过令就打完一间房", "多", "至多攒到", "攒满了", "又没有下过时", "你命中敌人的伤害提高", "受到的伤害降低", "首领在场时不必攒满", "只提高伤害"}));
}

// ---- Together ------------------------------------------------------------------------------------------------------------------------------

// The same fight twice is the same to the last bit, and a fight in which he owns them and gives no order is the one of somebody who does not have them (独行 aside).
void AlwaysTheSame() {
    const auto fight = [](const Boons& owned, bool gives) {
        Scene s(owned, orders::General(), kAll); for (const char* id : {"enemy_spear_wall", "enemy_ashigaru_swarmer", "enemy_shield_bearer", "enemy_archer"}) s.Enter(id, false);
        s.Open(); double sum = 0;
        for (int i = 0; i < 1500; ++i) { const OrderKind kinds[] = {OrderKind::Volley, OrderKind::Charge, OrderKind::Shield}; s.Go(gives && i % 200 == 40 ? orders::Orders(kinds[i / 200 % 3], kAhead) : i % 30 == 0 ? Command{CommandKind::Attack, kAhead, "move_player_katana_1"} : Command{}); for (const Fighter& f : s.world.Fighters()) sum = sum * 0.999 + static_cast<double>(f.health + f.position.x * 3 + f.posture); }
        return sum;
    };
    const Boons five{"boon_long_drum", "boon_double_shield", "boon_second_rank", "boon_called_name", "boon_spare_men"};
    CHECK(fight(five, true) == fight(five, true) && fight(five, true) != fight({}, true) && fight(five, false) == fight({}, false) && fight({"boon_walk_alone"}, false) != fight({}, false));
}

void TheyBeginInChapterFive() {
    int n = 0;
    for (const BoonDef& b : Five().content.boons) if (b.fromChapterId == "ch5") { ++n; CHECK(b.school == "军配" && b.minRank == Rank::Taisho && b.requires_.empty() && b.mods.empty() && b.laterDescription.empty() && b.behaviour.rfind("order_", 0) == 0); }
    CHECK(n == 6);
}

}  // namespace

int main() {
    TheyBeginInChapterFive(); WhatTheyChange(); LongDrum(); DoubleShield(); ComesBack(); SecondRank(); CalledName(); SpareMen(); WalkAlone(); AlwaysTheSame();
    return Report("combat_boons_ch5");
}
