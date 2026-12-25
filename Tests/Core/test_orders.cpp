// The baton of command, DESIGN.md 2.6: when an order is given and when it is not, what each of the three does and how it is wasted, who comes, who goes and who
// falls. Every rule of Orders.cpp by itself; test_orders_enemies.cpp sets every enemy against every order, test_orders_play.cpp plays whole rooms.
#include "BotsOrders.h"
using namespace orders;

namespace {

career::Place Wide() { career::Place place; place.edge = 20.0f; place.start = {0, 0}; place.spawns = career::Ring(place.edge); return place; }
const career::Place& Ground() { static const career::Place place = Wide(); return place; }
constexpr OrderKind kAll[] = {OrderKind::Volley, OrderKind::Charge, OrderKind::Shield};
const std::string kBundles = "enemy_shield_bearer";

// Somebody who stands there and does nothing, whatever he is.
FighterId Stands(Field& s, Vec2 at, float health = 100, float posture = 100, bool still = true) {
    FighterDef def; def.id = "enemy_post"; def.maxHealth = health; def.maxPosture = posture; def.postureRegenPerSecond = 0; def.moveSpeed = still ? 0.0f : 4.0f; def.staggerTicks = 22;
    MoveDef m; m.id = "cut"; m.startup = 30; m.damage = 10; m.postureDamage = 18; m.range = 2; def.moves.push_back(m);
    m.id = "heavy"; m.telegraph = Telegraph::Heavy; m.damage = 20; m.postureDamage = 46; def.moves.push_back(m);
    m.id = "run"; m.telegraph = Telegraph::Charge; m.lunge = 9; m.active = 40; m.damage = 22; m.postureDamage = 45; def.moves.push_back(m);
    m.id = "seize"; m.telegraph = Telegraph::Unparryable; m.lunge = 0; m.active = 4; m.damage = 12; def.moves.push_back(m);
    m.id = "sweep"; m.telegraph = Telegraph::Undodgeable; m.arcDegrees = 220; m.range = 3; def.moves.push_back(m);
    return s.world.Add(def, Team::Enemy, at, s.Hero().position - at);
}
void Strikes(Field& s, FighterId who, const char* move) { const Fighter& f = s.Of(who); s.world.Submit(who, {CommandKind::Attack, s.Hero().position - f.position, move}); }

// ---- When it is given ---------------------------------------------------------------------------------------------------------------------

void TheKit() {
    const KitDef& kit = Data().kits.back();
    const OrdersDef* orders = KitOrders(kit, Rank::Taisho);
    CHECK(orders && !KitOrders(kit, Rank::Hatamoto) && !kit.canOrder && orders->fromChapterId == "ch5" && KitHealth(kit, Rank::Taisho) == 140);
    const FighterDef with = General(), without = General(0, false), before = ApplyKit(Data().player, kit, true, Rank::Hatamoto, true, true);
    CHECK(with.canOrder && !without.canOrder && !before.canOrder && with.moves.size() == without.moves.size() + 3 && before.moves.size() == without.moves.size() && without.orders.volleyMove.empty());
    for (const std::string& id : {with.orders.volleyMove, with.orders.chargeMove, with.orders.shieldMove}) { const MoveDef& m = MoveNamed(with, id); CHECK(m.startup == 20 && m.active == 1 && m.recovery == 5 && !m.touches); }
    // Every number has to be there, and a move that hurts somebody is no order.
    const JsonValue file = Parse(ReadData("combat/player_moves.json"));
    FighterDef player; CHECK(LoadFighter(file, player).ok);
    std::vector<KitDef> out;
    const auto part = [](JsonValue& in, std::string_view key) -> JsonValue& { for (auto& [name, value] : in.object) if (name == key) return value; CHECK(false); return in; };
    const auto broken = [&](const std::function<void(JsonValue&)>& change, const char* word) { JsonValue copy = file; change(part(part(copy, "kits").array.back(), "higher").array.at(0)); const Result r = LoadKits(copy, player, out); if (r.ok || r.error.find(word) == std::string::npos) std::printf("  wanted '%s', got '%s'\n", word, r.error.c_str()); CHECK(!r.ok && r.error.find(word) != std::string::npos); };
    for (const char* key : {"walk", "from", "man", "volley", "charge", "shield", "fromChapterId", "volleyMove"}) broken([&](JsonValue& up) { std::erase_if(part(up, "orders").object, [&](const auto& m) { return m.first == key; }); }, key);
    for (const auto& [group, keys] : std::vector<std::pair<const char*, std::vector<const char*>>>{{"man", {"health", "posture", "speed", "radius"}}, {"volley", {"men", "after", "halfAngle", "range", "damage", "posture"}}, {"charge", {"men", "ticks", "pull", "pullTicks", "every", "posture"}}, {"shield", {"men", "ticks", "hits", "halfAngle", "radius"}}})
        for (const char* key : keys) broken([&, group = group](JsonValue& up) { std::erase_if(part(part(up, "orders"), group).object, [&](const auto& m) { return m.first == key; }); }, key);
    broken([&](JsonValue& up) { part(part(up, "orders"), "volleyMove").string = "move_player_katana_1"; }, "volleyMove");
    broken([&](JsonValue& up) { part(part(up, "orders"), "chargeMove").string = "move_player_order_volley"; }, "own");
    broken([&](JsonValue& up) { part(part(part(up, "orders"), "charge"), "pullTicks").number = 421; }, "pullTicks");
}

void TwentyTicks() {
    for (const OrderKind kind : kAll) {
        Field s(Ground(), 1, General()); Stands(s, {8, 0});
        CHECK(s.world.WhyNot(s.player, kind) == OrderBar::None && s.Mine().left == 5 && s.world.OrdersGiven(s.player) == 0);
        s.Go(Orders(kind, {1, 0}));
        CHECK(s.Hero().phase == Phase::Startup && s.Hero().action.kind == CommandKind::Order);
        const float from = s.Hero().position.y;
        for (int i = 0; i < 19; ++i) { CHECK(s.told.empty() && s.Mine().left == 5); s.Go(Run(Vec2{0, 1})); }
        CHECK(s.Told(WorldEventKind::OrderGiven, NameOf(kind)) == 0);
        s.Go(Run(Vec2{0, 1}));
        CHECK(s.Told(WorldEventKind::OrderGiven, NameOf(kind)) == 1 && s.Mine().left == 4 && s.Mine().kind == kind && s.world.OrdersGiven(s.player) == 1);
        CHECK(std::fabs((s.Hero().position.y - from) - 20 * 4.8f * 0.5f / 60) < 0.05f && std::fabs(s.Hero().facing.x - 1) < 1e-4f);       // half his pace, and he goes on pointing
        CHECK(s.world.WhyNot(s.player, kind) == OrderBar::UnderWay);
        s.Wait(6); CHECK(s.Hero().phase == Phase::Idle);
        s.Go(Orders(kind)); s.Wait(25); CHECK(s.world.OrdersGiven(s.player) == 1);                                  // one at a time
    }
}

// A blow that gets through costs him the twenty ticks and nothing else. One that he blocks cannot come: his guard is down. A press during a swing waits nine ticks, no more.
void ABlowBreaksIt() {
    for (const int at : {1, 10, 19, 20}) {
        Field s(Ground(), 1, General()); Stands(s, {8, 0});
        s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(at - 1);
        s.world.Inflict(1, s.player, 1, 1, "test"); s.Go();
        CHECK(s.Hero().phase == Phase::Idle && s.told.empty() && s.Mine().left == 5 && s.world.WhyNot(s.player, OrderKind::Volley) == OrderBar::None);
        s.Wait(60); CHECK(s.told.empty());
    }
    { Field s(Ground(), 1, General()); Stands(s, {8, 0}); s.Give(OrderKind::Volley, {1, 0}); s.world.Inflict(1, s.player, 1, 1, "test"); s.Wait(40); CHECK(s.Mine().left == 4 && s.Told(WorldEventKind::OrderGiven) == 1); }      // given is given
    for (const auto& [wait, comes] : {std::pair{4, true}, std::pair{20, false}}) {
        Field s(Ground(), 1, General()); Stands(s, {8, 0});
        const MoveDef& cut = MoveNamed(s.Hero().def, "move_player_katana_heavy");
        s.Go({CommandKind::Attack, {1, 0}, cut.id}); const int total = cut.startup + cut.active + cut.recovery; s.Wait(total - 1 - wait);
        s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(45); CHECK((s.Told(WorldEventKind::OrderGiven) == 1) == comes);
    }
    // It pushes no other command out of the buffer, and none pushes it out.
    { Field s(Ground(), 1, General()); Stands(s, {8, 0}); s.Go({CommandKind::Attack, {1, 0}, "move_player_katana_1"}); for (int i = 0; i < 60 && s.Hero().phase != Phase::Recovery; ++i) s.Go(); s.Go({CommandKind::Attack, {1, 0}, "move_player_katana_1"}); s.Go(Orders(OrderKind::Volley)); s.Wait(20); CHECK(MoveOf(s.Hero()) && MoveOf(s.Hero())->id == "move_player_katana_2"); }
    // Nobody gives one with the attack button.
    { Field s(Ground(), 1, General()); Stands(s, {8, 0}); s.Go({CommandKind::Attack, {1, 0}, "move_player_order_volley"}); s.Wait(30); CHECK(s.told.empty() && s.Hero().phase == Phase::Idle); }
}

void WhoMayNot() {
    { Field s(Ground(), 1, General(), 1); Stands(s, {8, 0}, 1000); s.Give(OrderKind::Volley, {1, 0}); s.Wait(60); CHECK(s.world.WhyNot(s.player, OrderKind::Charge) == OrderBar::Spent); s.Give(OrderKind::Charge); CHECK(s.Told(WorldEventKind::OrderGiven) == 1); }
    { Field s(Ground(), 1, General(), 5, {}); Stands(s, {8, 0}); CHECK(s.world.WhyNot(s.player, OrderKind::Shield) == OrderBar::NoMen); s.Give(OrderKind::Shield); CHECK(s.told.empty() && s.Mine().left == 5); }
    { Field s(Ground(), 1, General(0, false)); Stands(s, {8, 0}); CHECK(s.world.WhyNot(s.player, OrderKind::Volley) == OrderBar::NotHis); s.Give(OrderKind::Volley); CHECK(s.told.empty() && s.Hero().phase == Phase::Idle); }
    { Field s(Ground(), 1, General(), -1); Stands(s, {8, 0}); CHECK(!s.world.Orders() && s.world.WhyNot(s.player, OrderKind::Volley) == OrderBar::NotHis && s.world.OrdersGiven(s.player) == 0); s.Give(OrderKind::Volley); CHECK(s.told.empty()); }
    { Field s(Ground(), 1, General()); const FighterId foe = Stands(s, {8, 0}); s.world.Submit(foe, Orders(OrderKind::Volley)); s.Wait(40); CHECK(s.told.empty() && s.world.WhyNot(foe, OrderKind::Volley) == OrderBar::NotHis); }
    // Fewer men than an order asks for are enough, and whoever is left comes.
    { Field s(Ground(), 1, General(), 5, {"ally_kogo"}); Stands(s, {8, 0}); s.Give(OrderKind::Charge, {1, 0}); s.Wait(1); CHECK(s.came.size() == 1 && s.Mine().men.empty()); }
}

// Where nobody stands against him he orders nothing, and it costs him nothing: at a rest, in a shop, when a room has gone quiet. Whoever lies there and may still be called up is somebody.
void NobodyToOrderAgainst() {
    for (const OrderKind kind : kAll) {
        Field s(Ground(), 1, General()); CHECK(s.world.WhyNot(s.player, kind) == OrderBar::NoFoe); s.Give(kind, {1, 0}); CHECK(s.told.empty() && s.Mine().left == 5 && s.Hero().action.kind != CommandKind::Order);
        const FighterId foe = Stands(s, {8, 0}); CHECK(s.world.WhyNot(s.player, kind) == OrderBar::None);
        s.Go(Orders(kind, {1, 0})); s.Wait(10); CHECK(s.Hero().action.kind == CommandKind::Order); s.world.FindMutable(foe)->health = 0; s.Wait(40); CHECK(s.told.empty() && s.Mine().left == 5 && s.Mine().given == 0);      // the last one falls while he points
        const FighterId other = Stands(s, {8, 0}); s.world.FindMutable(other)->out = true; CHECK(s.world.WhyNot(s.player, kind) == OrderBar::NoFoe);                                                                         // whoever walks off is nobody
        const FighterId lies = Stands(s, {8, 0}); s.world.FindMutable(lies)->def.downTicks = 200; s.world.FindMutable(lies)->health = 0; s.Go(); CHECK(s.Of(lies).phase == Phase::Down && s.world.WhyNot(s.player, kind) == OrderBar::None);
        s.Wait(210); CHECK(s.Of(lies).phase == Phase::Dead && s.world.WhyNot(s.player, kind) == OrderBar::NoFoe);
    }
}

// The first ones on the list come; whoever has come back stands behind the others.
void TheListGoesRound() {
    Field s(Ground(), 1, General()); const FighterId foe = Stands(s, {8, 0}, 100000, 100000); (void)foe;
    const auto is = [&](std::vector<int> order) { std::vector<std::string> want; for (const int i : order) want.push_back(Nine()[static_cast<std::size_t>(i)]); return s.Mine().men == want; };
    s.Give(OrderKind::Volley, {1, 0}); CHECK(is({3, 4, 5, 6, 7, 8}) && s.Mine().sent.size() == 3 && s.Mine().sent[0].id == "ally_toothless");
    s.Wait(40); CHECK(is({3, 4, 5, 6, 7, 8, 0, 1, 2}) && s.Mine().kind == OrderKind::None && s.Mine().last == OrderKind::Volley);
    s.Give(OrderKind::Charge, {1, 0}); CHECK(is({5, 6, 7, 8, 0, 1, 2}) && s.Told(WorldEventKind::ManComes) == 2 && s.Told(WorldEventKind::ManComes, "ally_matsukichi") == 1);
    s.Wait(700); CHECK(s.Mine().kind == OrderKind::None && s.Mine().men.size() == 9 && s.Mine().fallen.empty());
    // Whoever falls is not on it any more, and his name is read out.
    s.Give(OrderKind::Shield, {1, 0}); s.Wait(30); const std::string gone = s.Mine().sent[0].id; s.world.Inflict(kNoFighter, s.Mine().sent[0].body, 1000, 0, "test"); s.Wait(400);
    CHECK(s.Mine().fallen == std::vector<std::string>{gone} && std::count(s.Mine().men.begin(), s.Mine().men.end(), gone) == 0 && s.Mine().men.size() == 8 && s.Told(WorldEventKind::AllyFell, gone) == 1 && s.Mine().left == 2);
}

// ---- A volley ---------------------------------------------------------------------------------------------------------------------------

// Fifty ticks after the press the nearest three in the fan get one ball each, and nobody else.
void TheFan() {
    Field s(Ground(), 1, General());
    const std::vector<FighterId> in{Stands(s, {4, 0}), Stands(s, {6, 3}), Stands(s, {7, -3})};
    const FighterId fourth = Stands(s, {9, 0}), aside = Stands(s, {1, 5}), behind = Stands(s, {-3, 0}), far = Stands(s, {17, 0});
    s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(49); for (const Fighter& f : s.world.Fighters()) CHECK(f.health == f.def.maxHealth);
    s.Go(); for (const FighterId id : in) CHECK(s.Of(id).health == 55 && s.Of(id).posture == 40 && s.Of(id).phase == Phase::Stagger);
    for (const FighterId id : {fourth, aside, behind, far}) CHECK(s.Of(id).health == 100);
    int shots = 0; for (const CombatEvent& e : s.world.Events()) shots += e.attacker == s.player && e.moveId == "move_player_order_volley" && e.damage == 45; CHECK(shots == 3 && s.Told(WorldEventKind::OrderWasted) == 0);
    s.Wait(100); for (const FighterId id : in) CHECK(s.Of(id).health == 55);
    // The fan is that of the order: he may walk away and turn round afterwards. Its half angle is 35 degrees, seen from a step and a half behind him.
    for (const auto& [y, hit] : {std::pair{5.0f, true}, std::pair{6.0f, false}, std::pair{-5.0f, true}, std::pair{-6.0f, false}}) { Field t(Ground(), 1, General()); const FighterId foe = Stands(t, {6, y}); t.Go(Orders(OrderKind::Volley, {1, 0})); t.Wait(20); t.Wait(30, Run(Vec2{0, -1})); CHECK((t.Of(foe).health < 100) == hit); }
    // Fewer men, fewer balls. Whoever hides cannot be aimed at.
    { Field t(Ground(), 1, General(), 5, {"ally_kogo", "ally_sahei"}); for (const float y : {-1.0f, 0.0f, 1.0f}) Stands(t, {5, y}); t.Go(Orders(OrderKind::Volley, {1, 0})); t.Wait(60); int hit = 0; for (FighterId id = 1; id < 4; ++id) hit += t.Of(id).health < 100; CHECK(hit == 2); }
    { Field t(Ground(), 1, General()); const FighterId foe = Stands(t, {5, 0}); t.world.FindMutable(foe)->unseen = true; t.Go(Orders(OrderKind::Volley, {1, 0})); t.Wait(60); CHECK(t.Of(foe).health == 100 && t.Told(WorldEventKind::OrderWasted, "volley") == 1); }
}

// It cuts short whatever has no armour, and a charge; a blow with armour goes on. Whoever has just got over a cut is no safer.
void WhatItStops() {
    for (const auto& [move, stops] : {std::pair{"cut", true}, std::pair{"run", true}, std::pair{"heavy", false}, std::pair{"seize", false}, std::pair{"sweep", false}}) for (const bool immune : {false, true}) {
        Field s(Ground(), 1, General(1000)); const FighterId foe = Stands(s, {5, 0});
        s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(31); Strikes(s, foe, move); s.Wait(18); if (immune) s.world.FindMutable(foe)->staggerImmune = 60;
        CHECK(s.Of(foe).phase == Phase::Startup); s.Go(); CHECK((s.Of(foe).phase == Phase::Stagger) == stops && s.Of(foe).health == 55);
    }
    // One who is running already as well.
    Field s(Ground(), 1, General(1000)); const FighterId foe = Stands(s, {9, 0}); s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(9); Strikes(s, foe, "run"); s.Wait(40); CHECK(s.Of(foe).phase == Phase::Active); s.Go(); CHECK(s.Of(foe).phase == Phase::Stagger); s.Wait(60); CHECK(s.Hero().health == 1000);
}

// Behind a stone, a cart or a bundle nobody is hit, and the order is wasted; a bundle that has taken two is gone.
void TheCoverHasIt() {
    { Field s(Ground(), 1, General()); const FighterId foe = Stands(s, {8, 0}); PropDef stone; stone.at = {6, 0}; stone.radius = 0.7f; stone.tag = "stone"; s.world.AddProp(stone);
      s.Go(Orders(OrderKind::Volley, {1, 0})); int stone_ = 0; for (int i = 0; i < 60; ++i) { s.Go(); for (const WorldEvent& e : s.world.WorldEvents()) stone_ += e.kind == WorldEventKind::PropHit && e.id == "stone"; } CHECK(s.Of(foe).health == 100 && stone_ == 1 && s.Told(WorldEventKind::OrderWasted, "volley") == 1 && s.Mine().left == 4); }
    { Field s(Ground(), 1, General()); const FighterId foe = s.Join(kBundles, {6, 0}); s.world.FindMutable(foe)->desiredVelocity = {}; const int before = s.Of(foe).coverHits; s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(50); CHECK(s.Of(foe).health == s.Of(foe).def.maxHealth && s.Of(foe).coverHits == before - 1 && s.Told(WorldEventKind::OrderWasted) == 1); }
    // What stands on his own side does not feel his balls, but for that they fly over it.
    { Field s(Ground(), 1, General()); const FighterId foe = Stands(s, {8, 0}); PropDef own; own.at = {4, 0}; own.radius = 0.7f; own.hits = 2; own.side = Team::Player; const PropId id = s.world.AddProp(own); s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(50); CHECK(s.Of(foe).health == 55 && s.world.FindProp(id) && s.world.FindProp(id)->hitsLeft == 2); }
    // One of two behind it, and it was not in vain.
    { Field s(Ground(), 1, General()); const FighterId foe = Stands(s, {8, 0}), open = Stands(s, {8, 3}); PropDef stone; stone.at = {6, 0}; stone.radius = 0.7f; s.world.AddProp(stone); s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(60); CHECK(s.Of(foe).health == 100 && s.Of(open).health == 55 && s.Told(WorldEventKind::OrderWasted) == 0); }
    { Field s(Ground(), 1, General()); Stands(s, {-8, 0}); s.Give(OrderKind::Volley, {1, 0}); s.Wait(40); CHECK(s.Told(WorldEventKind::OrderWasted, "volley") == 1); }
}

// What the boon of the second rank asks for.
void TheSecondRound() {
    FighterDef hero = General(); hero.orders.volley.again = 40; hero.orders.volley.againShare = 0.5f;
    Field s(Ground(), 1, hero); const FighterId foe = Stands(s, {6, 0}); s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(50); CHECK(s.Of(foe).health == 55 && s.Mine().kind == OrderKind::Volley); s.Wait(39); CHECK(s.Of(foe).health == 55); s.Go(); CHECK(s.Of(foe).health == 32.5f && s.Mine().kind == OrderKind::None); s.Wait(60); CHECK(s.Of(foe).health == 32.5f);
}

// ---- A charge ---------------------------------------------------------------------------------------------------------------------------

void TheyTakeHold() {
    Field s(Ground(), 1, General(100000)); const FighterId a = Stands(s, {5, 0.5f}, 10000, 100), b = Stands(s, {5, -0.5f}, 10000, 100), c = Stands(s, {9, 0}, 10000);
    s.Give(OrderKind::Charge, {1, 0}); CHECK(s.came.size() == 2 && s.Of(s.came[0]).position.x < -4 && s.Of(s.came[0]).team == Team::Player && s.Of(s.came[0]).def.maxHealth == 90 && s.Of(s.came[0]).coverHits == 0);
    CHECK(s.world.OrderOf(s.came[0])->whom != s.world.OrderOf(s.came[1])->whom || s.world.OrderOf(s.came[0])->whom == kNoFighter);
    int ticks = 0; while (ticks < 200 && (s.Mine().sent[0].busy == 0 || s.Mine().sent[1].busy == 0)) { s.Go(); ++ticks; } CHECK(ticks < 120);
    const auto held = [&](FighterId foe) { return s.Of(s.came[0]).holding == foe || s.Of(s.came[1]).holding == foe; }; CHECK(held(a) && held(b) && !held(c));
    // Three metres apart from where he stood, each away from the other.
    const Vec2 atA = s.Of(a).position, atB = s.Of(b).position; s.Wait(62); CHECK(Length(s.Of(a).position - atA) > 2.6f && Length(s.Of(a).position - atA) < 3.3f && Length(s.Of(b).position - atB) > 2.6f && Length(s.Of(a).position - s.Of(b).position) > 6);
    // The one who is held goes for the man, and has a place for himself.
    CHECK(ChooseTarget(s.world, a, s.player, {}) != s.player && ChooseTarget(s.world, c, s.player, {}) == s.player);
    // Ten of posture each second, for seven seconds, and no blow; then they let go and walk off, and nobody can touch them.
    // Seven seconds to the tick, from the one on which each of them took hold.
    const Tick first[] = {s.Mine().sent[0].first, s.Mine().sent[1].first}; const auto wentOff = [&](int man) { for (int i = 0; i < 500 && !s.Of(s.came[static_cast<std::size_t>(man)]).out; ++i) s.Go(); return s.world.Now() - first[man]; };
    { const int sooner = first[0] <= first[1] ? 0 : 1; const Tick one = wentOff(sooner), other = wentOff(1 - sooner); CHECK(one == 420 && other == 420); if (one != 420 || other != 420) std::printf("  held for %d and %d ticks\n", one, other); }
    s.Wait(100); CHECK(s.Of(a).posture == 70 && s.Of(b).posture == 70 && s.Of(a).health == 10000 && s.Mine().kind == OrderKind::None && s.Told(WorldEventKind::ManGoes) == 2 && s.Told(WorldEventKind::OrderWasted) == 0);
    for (const FighterId man : s.came) CHECK(s.Of(man).out && s.Of(man).holding == kNoFighter && !InFight(s.Of(man)) && ch2::StateOf(s, man) == "ally_goes" && s.Of(man).position.x < 0);
}

// They go for those at whom he points, not for those who stand behind him, and pick up nobody who cannot be held.
void WhomTheyTake() {
    Field s(Ground(), 1, General(100000)); const FighterId near = Stands(s, {-3, 0}), front = Stands(s, {7, 0}), boss = Stands(s, {4, 0}); s.world.FindMutable(boss)->boss = true;
    s.Give(OrderKind::Charge, {1, 0}); s.Wait(150); CHECK(s.world.OrderOf(s.came[0]) && s.Of(s.came[0]).holding == front && s.Of(s.came[1]).holding == near);
    // Against a boss alone they find nobody, and go again: wasted.
    Field t(Ground(), 1, General(100000)); const FighterId lord = Stands(t, {4, 0}); t.world.FindMutable(lord)->boss = true; t.Give(OrderKind::Charge, {1, 0}); t.Wait(100); CHECK(t.Mine().kind == OrderKind::None && t.Told(WorldEventKind::OrderWasted, "charge") == 1 && t.Mine().men.size() == 9);
    // AddBoss says who is one.
    CombatWorld w; const std::vector<FighterId> ids = AddBoss(w, Four().higaki, {0, 0}, {1, 0}); CHECK(ids.size() == 1 && w.Find(ids[0])->boss); CHECK(!w.Find(w.Add(Enemy4("enemy_monk").fighter, Team::Enemy, {3, 0}, {1, 0}))->boss);
    // The one whom he holds falls, and there is nobody else: he is done.
    Field u(Ground(), 1, General(100000)); const FighterId foe = Stands(u, {4, 0}); u.Give(OrderKind::Charge, {1, 0}); for (int i = 0; i < 200 && u.Mine().sent[0].busy == 0; ++i) u.Go(); u.world.Inflict(u.player, foe, 1000, 0, "test"); u.Wait(80); CHECK(u.Mine().kind == OrderKind::None && u.Mine().men.size() == 9);
    // There is somebody: he takes hold of that one, drags him off as well, and has what is left of his seven seconds for it and not more.
    Field v(Ground(), 1, General(100000)); const FighterId one = Stands(v, {4, 2}, 1000), two = Stands(v, {4, -2}, 1000), three = Stands(v, {8, 0}, 1000); v.Give(OrderKind::Charge, {1, 0});
    for (int i = 0; i < 200 && (v.Mine().sent[0].busy == 0 || v.Mine().sent[1].busy == 0); ++i) v.Go();
    const Tick began = v.Mine().sent[0].first; const FighterId man = v.came[0], his = v.Of(man).holding; CHECK(his == one || his == two); v.Wait(100); v.world.Inflict(v.player, his, 5000, 0, "test"); v.Go(); CHECK(v.Of(man).holding == kNoFighter && !v.Of(man).out);
    int waited = 0; while (waited < 200 && v.Of(man).holding == kNoFighter) { v.Go(); ++waited; } CHECK(waited < 150 && v.Of(man).holding == three); const Vec2 stood = v.Of(three).position; v.Wait(70); CHECK(Length(v.Of(three).position - stood) > 2.4f);
    while (!v.Of(man).out && v.world.Now() < began + 1000) v.Go(); CHECK(v.world.Now() - began >= 420 && v.world.Now() - began <= 421);
}

// What the two of them do to somebody and what they do not: he still walks, at two fifths of his pace; the blow at which he is goes on; and nobody runs after one for ever.
void HowTheyHoldHim() {
    {
        Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {5, 0}, 10000, 1000, false); s.Give(OrderKind::Charge, {1, 0}); for (int i = 0; i < 200 && s.Mine().sent[0].busy == 0; ++i) s.Go(); s.Wait(65);
        const auto walks = [&](int ticks) { const Vec2 from = s.Of(foe).position; for (int i = 0; i < ticks; ++i) { s.world.Submit(foe, Run(Normalized(s.Of(foe).position - s.Of(s.came[0]).position))); s.Go(); } return Length(s.Of(foe).position - from); };
        const float held = walks(30); CHECK(s.Of(s.came[0]).holding == foe && std::fabs(held - 30 * 4.0f * 0.4f / 60) < 0.12f); if (std::fabs(held - 0.8f) >= 0.12f) std::printf("  held he walks %.2f in half a second\n", static_cast<double>(held));
    }
    for (int begins = 0; begins < 60; begins += 7) {                                       // whenever he begins, and however little he can bear: the grip pulls at his posture once a second and cuts nothing short
        Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {5, 0}, 10000, 35); s.Give(OrderKind::Charge, {1, 0}); for (int i = 0; i < 200 && s.Mine().sent[0].busy == 0; ++i) s.Go(); s.Wait(70 + begins);
        s.world.FindMutable(foe)->def.moves[0].range = 0; Strikes(s, foe, "cut"); bool fell = false; for (int i = 0; i < 40; ++i) { s.Go(); fell |= s.Of(foe).phase == Phase::Active; CHECK(s.Of(foe).phase != Phase::Stagger); } CHECK(fell && s.Of(foe).posture > 0);
    }
    {   // He is always somewhere else. After five seconds they give it up, and it was for nothing.
        Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {9, 0}); s.Give(OrderKind::Charge, {1, 0}); const Tick since = s.world.Now(); int side = 1;
        for (int i = 0; i < 500 && s.Mine().kind == OrderKind::Charge; ++i) { s.Go(); for (const FighterId man : s.came) if (Length(s.Of(man).position - s.Of(foe).position) < 3) { side = -side; s.world.SetTransform(foe, {0, 12.0f * static_cast<float>(side)}, {1, 0}); } }
        const Tick lasted = s.world.Now() - since; CHECK(lasted >= 295 && lasted <= 305 && s.Told(WorldEventKind::OrderWasted, "charge") == 1 && s.Told(WorldEventKind::ManGoes) == 2 && s.Mine().men.size() == 9); if (lasted < 295 || lasted > 305) std::printf("  they ran after him for %d ticks\n", lasted);
    }
    {   // They are as strong as the order says, whoever they are.
        FighterDef hero = General(100000); hero.orders.man.health = 77; Field s(Ground(), 1, hero); Stands(s, {8, 0}); s.Give(OrderKind::Charge, {1, 0}); CHECK(s.came.size() == 2 && s.Of(s.came[0]).def.maxHealth == 77 && s.Of(s.came[0]).health == 77);
    }
}

// Whoever runs into one of them knocks him down, and only one with one run.
void ACharge() {
    for (const OrderKind kind : {OrderKind::Charge, OrderKind::Shield}) {
        Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {9, 0}, 1000, 100, false); s.Give(kind, {1, 0}); s.Wait(kind == OrderKind::Charge ? 30 : 90); Strikes(s, foe, "run");
        const int before = s.Told(WorldEventKind::AllyFell); s.Wait(140); CHECK(before == 0 && s.Told(WorldEventKind::AllyFell) == 1);
        if (kind == OrderKind::Shield) CHECK(s.Hero().health < 100000);          // the charge goes on: this was the wrong answer to it
    }
}

// Held against a rail or a wall, he is dragged back past the one who gave the order.
void OnTheBridge() {
    Field s(Ground(), 1, General(100000)); s.half = 2.0f; const FighterId a = Stands(s, {5, 1.6f}), b = Stands(s, {5, -1.6f});
    s.Give(OrderKind::Charge, {1, 0}); int since = 0; for (int i = 0; i < 200 && !since; ++i) { s.Go(); since = s.Mine().kind == OrderKind::Charge && s.Mine().sent[0].busy > 0 && s.Mine().sent[1].busy > 0; } CHECK(since);
    const Vec2 atA = s.Of(a).position, atB = s.Of(b).position; s.Wait(70); CHECK(atA.x - s.Of(a).position.x > 1.5f && atB.x - s.Of(b).position.x > 1.5f);
    // Two bundles side by side leave him no side to strike at. Once they are held they turn to those who hold them.
    int open = 0, held = 0, shut = 0, free = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) for (const bool order : {true, false}) {
        Field t(Ground(), seed, General(100000)); t.Join(kBundles, {6, 0.8f}); t.Join(kBundles, {6, -0.8f}); if (order) t.Give(OrderKind::Charge, {1, 0});
        for (int i = 0; i < 400; ++i) {
            t.Go(); if (order && (t.Mine().kind != OrderKind::Charge || t.Mine().sent[0].busy == 0 || t.Mine().sent[1].busy == 0)) continue;
            for (const FighterId id : {1, 2}) { const bool side = Dot(t.Of(id).facing, Normalized(t.Hero().position - t.Of(id).position)) < 0.5f; ++(order ? held : free); (order ? open : shut) += side; }
        }
    }
    std::printf("  two bundles side by side: the player stands at their side %d%% of the time while they are held, %d%% without the order\n", open * 100 / std::max(held, 1), shut * 100 / free); CHECK(held > 20 * 200 && open * 100 >= held * 50 && shut * 100 <= free * 10);
}

// ---- Bundles ------------------------------------------------------------------------------------------------------------------------------

void TheyShelterHim() {
    // Both in their place in a second, on either side of the way he looks, and they turn and walk with him.
    Field s(Ground(), 1, General(100000)); Stands(s, {15, 0}); s.Give(OrderKind::Shield, {1, 0}); s.Wait(75); CHECK(s.came.size() == 2 && s.Of(s.came[0]).coverHits == 2 && s.Mine().sent[0].busy > 0 && s.Mine().sent[1].busy > 0);
    const auto covered = [&](float degrees) { HazardDef ball; ball.lane = true; const float a = degrees * 0.0174533f; const Vec2 way = {std::cos(a), std::sin(a)}; const Vec2 look = s.Hero().facing, out{look.x * way.x - look.y * way.y, look.x * way.y + look.y * way.x}; ball.from = s.Hero().position + out * 10.0f; ball.to = s.Hero().position; ball.radius = 0.1f; ball.damage = 1; return !Endangers(s.world, ball, s.Hero().position, s.Hero().def.radius); };
    for (const float a : {-48.0f, -35.0f, -20.0f, 0.0f, 20.0f, 35.0f, 48.0f}) CHECK(covered(a)); for (const float a : {-60.0f, 60.0f, 90.0f, 180.0f}) CHECK(!covered(a));
    int out = 0; for (int i = 0; i < 120; ++i) { s.Go(Run(Vec2{0.8f, 0.6f})); out += !covered(0) || !covered(30) || !covered(-30); } CHECK(out <= 12); CHECK(ch2::StateOf(s, s.came[0]) == "ally_shield");
    s.Wait(200); CHECK(s.Mine().kind == OrderKind::None && s.Told(WorldEventKind::OrderWasted) == 0 && s.Mine().men.size() == 9);
}

// A blow from in front ends in the bundle: neither he nor the man feels it, and it takes one of the two that it withstands. What is left of both of them stops four.
void ABlowEndsThere() {
    for (const char* move : {"cut", "heavy", "sweep"}) {
        Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {2.6f, 0}, 1000); s.world.FindMutable(foe)->def.moves[0].range = s.world.FindMutable(foe)->def.moves[1].range = s.world.FindMutable(foe)->def.moves[4].range = 4;
        s.Give(OrderKind::Shield, {1, 0}); s.Wait(75); int hits = 0; std::vector<int> lost;
        for (int blow = 0; blow < 5 && s.Mine().kind == OrderKind::Shield; ++blow) { Strikes(s, foe, move); for (int i = 0; i < 52; ++i) { s.Go(); for (const WorldEvent& e : s.world.WorldEvents()) hits += e.kind == WorldEventKind::PropHit && e.id == "shield"; } lost.push_back(static_cast<int>(s.Hero().health)); }
        CHECK(hits == 4 && lost.size() >= 4 && lost[3] == 100000 && s.Told(WorldEventKind::AllyFell) == 0 && s.Told(WorldEventKind::ManGoes) == 2);        // the bundle is gone, and so is the man, unhurt
    }
    // From behind there is no bundle.
    Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {-1.8f, 0}, 1000); s.Give(OrderKind::Shield, {1, 0}); s.Wait(75); Strikes(s, foe, "cut"); s.Wait(60); CHECK(s.Hero().health == 100000 - 10);
}

// Behind his men he still parries and slips away himself: what he has turned aside is turned aside, with all that comes of it, and the bundle feels nothing of it. What he slips through
// goes on to those who stand before him; and what he has not answered ends there.
void HisOwnParry() {
    int parried = 0, slipped = 0, bundles = 0;
    for (int press = 0; press < 34; ++press) for (const bool dodges : {false, true}) {
        Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {2.6f, 0}, 1000); s.world.FindMutable(foe)->def.moves[0].range = 4;
        s.Give(OrderKind::Shield, {1, 0}); s.Wait(75); const auto left = [&] { return s.Of(s.came[0]).coverHits + s.Of(s.came[1]).coverHits; }; const int before = left(); CHECK(before == 4);
        Strikes(s, foe, "cut"); s.Wait(press); HitOutcome his = HitOutcome::Miss; const float whole = s.Of(foe).posture;
        for (int i = 0; i < 45; ++i) { s.Go(dodges ? (i == 0 ? Command{CommandKind::Dodge, {0, 1}, {}} : Command{}) : Command{CommandKind::Guard, {1, 0}, {}}); for (const CombatEvent& e : s.world.Events()) if (e.attacker == foe && e.target == s.player) his = e.outcome; }
        const bool slips = his == HitOutcome::PerfectDodge || his == HitOutcome::Dodged; CHECK(his == HitOutcome::Parried ? left() == before && s.Of(foe).posture > whole : slips || his == HitOutcome::Miss); CHECK(s.Hero().health == 100000 && s.Told(WorldEventKind::AllyFell) == 0);
        parried += his == HitOutcome::Parried; slipped += slips; bundles += !slips && left() < before;
    }
    CHECK(parried >= 8 && slipped >= 5 && bundles >= 15); if (parried < 8 || slipped < 5 || bundles < 15) std::printf("  behind his men: %d parried, %d slipped, %d ended in a bundle\n", parried, slipped, bundles);
}

// Whatever nobody can parry strikes them down at once, and then the order was for nothing.
void WhatTearsThemDown() {
    Field s(Ground(), 1, General(100000)); const FighterId foe = Stands(s, {2.4f, 0}, 1000); s.world.FindMutable(foe)->def.moves[3].arcDegrees = 160; s.Give(OrderKind::Shield, {1, 0}); s.Wait(75);
    Strikes(s, foe, "seize"); s.Wait(60); CHECK(s.Told(WorldEventKind::AllyFell) == 2 && s.Mine().kind == OrderKind::None && s.Told(WorldEventKind::OrderWasted, "shield") == 1 && s.Mine().fallen.size() == 2 && s.Mine().men.size() == 7);
    // A pot at their feet does the same. Fire only burns.
    for (const float posture : {30.0f, 0.0f}) { Field t(Ground(), 1, General(100000)); Stands(t, {15, 0}); t.Give(OrderKind::Shield, {1, 0}); t.Wait(75); HazardDef circle; circle.from = {1.5f, 0}; circle.radius = 2; circle.warn = 1; circle.active = 1; circle.damage = 4; circle.postureDamage = posture; t.world.AddHazard(circle); t.Wait(5); CHECK(t.Told(WorldEventKind::AllyFell) == (posture > 0 ? 2 : 0)); }
    // The lanes of a volley: one bundle in the way is gone, and he is not hit.
    Field u(Ground(), 1, General(100000)); Stands(u, {15, 0}); u.Give(OrderKind::Shield, {1, 0}); u.Wait(75); HazardDef lane; lane.lane = true; lane.from = {12, 0.6f}; lane.to = {-10, 0.6f}; lane.radius = 0.3f; lane.warn = 1; lane.active = 20; lane.damage = 22; lane.postureDamage = 34; lane.telegraph = Telegraph::Projectile; u.world.AddHazard(lane); u.Wait(30); CHECK(u.Hero().health == 100000 && u.Told(WorldEventKind::ManGoes) == 1 && u.Told(WorldEventKind::AllyFell) == 0);
}

// ---- Who comes back -----------------------------------------------------------------------------------------------------------------------

// With the boon that spares them the last blow sends a man back instead.
void TheySpareThem() {
    FighterDef hero = General(100000); hero.orders.spares = true; Field s(Ground(), 1, hero); const FighterId foe = Stands(s, {2.4f, 0}, 1000); s.world.FindMutable(foe)->def.moves[3].arcDegrees = 160; s.Give(OrderKind::Shield, {1, 0}); s.Wait(75);
    Strikes(s, foe, "seize"); s.Wait(60); CHECK(s.Told(WorldEventKind::AllyFell) == 0 && s.Told(WorldEventKind::ManRetires) == 2 && s.Told(WorldEventKind::ManGoes) == 0 && s.Mine().men.size() == 9 && s.Mine().fallen.empty() && s.Of(s.came[0]).out && s.Of(s.came[0]).health == 1);
}

// The engine brings nobody, or too late: the order does not last for ever, and nobody comes into the next one.
void NobodyBringsThem() {
    Field s(Ground(), 1, General()); s.late = true; Stands(s, {8, 0}); s.Give(OrderKind::Shield, {1, 0}); CHECK(s.world.AddOrdered(Enemy4("ally_kogo").fighter, 7, {}) == kNoFighter && s.world.AddOrdered(Enemy4("ally_kogo").fighter, -1, {}) == kNoFighter);
    s.Wait(200); CHECK(s.Mine().kind == OrderKind::None && s.Mine().men.size() == 9 && s.world.AddOrdered(Enemy4("ally_kogo").fighter, 0, {}) == kNoFighter && s.world.WhyNot(s.player, OrderKind::Charge) == OrderBar::None);
    // He dies: they go.
    Field t(Ground(), 1, General()); Stands(t, {8, 0}); t.Give(OrderKind::Shield, {1, 0}); t.Wait(60); t.world.Inflict(1, t.player, 1000, 0, "test"); t.Wait(3); CHECK(t.Mine().kind == OrderKind::None && t.Of(t.came[0]).out);
}

// The last part of Genkei puts everything away, his banner as well; the fourth sees to it that he has something to order.
void PutAwayAndReinforced() {
    Field s(Ground(), 1, General(100000), 1, {"ally_kogo"}); Stands(s, {8, 0}); s.world.Reinforce(s.player, 3, "ally_newcomer"); CHECK(s.Mine().left == 3 && s.Mine().men == (std::vector<std::string>{"ally_kogo", "ally_newcomer", "ally_newcomer"})); s.world.Reinforce(s.player, 2, "ally_newcomer"); CHECK(s.Mine().left == 3 && s.Mine().men.size() == 3);
    Command plant; plant.kind = CommandKind::Plant; s.Go(plant); s.Wait(30); CHECK(s.world.BannerOf(s.player)); s.Give(OrderKind::Shield, {1, 0}); s.Wait(60); const int given = s.Told(WorldEventKind::ManGoes);
    s.world.PutAway(s.player); CHECK(!s.world.BannerOf(s.player) && s.Mine().kind == OrderKind::None && s.world.WhyNot(s.player, OrderKind::Volley) != OrderBar::None); s.Wait(5);
    CHECK(given == 0 && s.Told(WorldEventKind::ManGoes) == 2 && s.Told(WorldEventKind::OrderWasted) == 0 && s.Mine().away && s.Mine().left == 2); s.Go(plant); s.Wait(40); CHECK(!s.world.BannerOf(s.player)); s.Give(OrderKind::Volley); CHECK(s.Told(WorldEventKind::OrderGiven) == 1);
    // In the middle of pointing.
    Field t(Ground(), 1, General()); Stands(t, {8, 0}); t.Go(Orders(OrderKind::Volley)); t.Wait(5); CHECK(t.Hero().phase == Phase::Startup); t.world.PutAway(t.player); CHECK(t.Hero().phase == Phase::Idle); t.Wait(40); CHECK(t.told.empty() && t.Hero().phase == Phase::Idle);
}

void WhichBeatsWhich() {
    for (const OrderKind mine : kAll) { int beats = 0, beaten = 0; for (const OrderKind his : kAll) { beats += Beats(mine, his); beaten += Beats(his, mine); CHECK(!(Beats(mine, his) && Beats(his, mine))); } CHECK(beats == 1 && beaten == 1); }
    CHECK(Beats(OrderKind::Shield, OrderKind::Volley) && Beats(OrderKind::Volley, OrderKind::Charge) && Beats(OrderKind::Charge, OrderKind::Shield) && !Beats(OrderKind::None, OrderKind::Volley) && !Beats(OrderKind::Volley, OrderKind::None));
}

}  // namespace

int main() {
    TheKit(); TwentyTicks(); ABlowBreaksIt(); WhoMayNot(); NobodyToOrderAgainst(); TheListGoesRound();
    TheFan(); WhatItStops(); TheCoverHasIt(); TheSecondRound();
    TheyTakeHold(); WhomTheyTake(); HowTheyHoldHim(); ACharge(); OnTheBridge();
    TheyShelterHim(); ABlowEndsThere(); HisOwnParry(); WhatTearsThemDown();
    TheySpareThem(); NobodyBringsThem(); PutAwayAndReinforced(); WhichBeatsWhich();
    return Report("orders");
}
