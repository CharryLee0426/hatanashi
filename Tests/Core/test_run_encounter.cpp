// Standing guard on the range and waking the village, holding the bell and leading the men of the mound to their stakes, step by step.
// DESIGN.md 5.7 and 6, ARCHITECTURE.md 12.3.
#include "Chapter3.h"
#include <map>
#include <set>
using namespace shipped;

namespace {

using Kind = EncounterEvent::Kind;
constexpr Tick kRound = 330, kGuard = 1320, kTorches = 900;

FighterDef Plain(const char* id) { FighterDef d; d.id = id; d.maxHealth = 100; d.moves.resize(1); d.moves[0].id = "move_cut"; d.moves[0].startup = 5; d.moves[0].active = 1; d.moves[0].recovery = 5; return d; }

// The markers of a map come in any order. Five lanes with two ends each, 12 metres from the post.
std::vector<PointDef> RangePoints() {
    std::vector<PointDef> points;
    for (int i = 9; i >= 0; --i) points.push_back({"lane", i, {i % 2 ? 12.0f : -12.0f, 4.0f + static_cast<float>(i / 2)}});
    points.insert(points.begin() + 4, {"stand", 0, {0, 0}});
    return points;
}
std::vector<PointDef> VillagePoints(int doors = 5, int stacks = 3) {
    std::vector<PointDef> points;
    for (int i = stacks - 1; i >= 0; --i) points.push_back({"stack", i, {static_cast<float>(i), -9}});
    for (int i = 0; i < doors; ++i) points.push_back({"door", i, {static_cast<float>(4 * i), 6}});
    return points;
}
const EncounterDef& Def(const char* room) { return RoomIn(Both(), 1, room).encounter; }

struct Scene {
    CombatWorld world;
    EncounterDirector director;
    std::vector<PointDef> points;
    Tick now = 0;                         // steps so far
    std::vector<std::pair<Tick, EncounterEvent>> log;
    std::vector<FighterId> men;
    bool admit = true;                    // the engine puts the men of a wave into the world at once
    Vec2 way{30, 0};                      // where they come in

    Scene(const EncounterDef& def, std::vector<PointDef> at, const std::vector<std::string>& group, std::uint64_t seed = 7) : points(std::move(at)) {
        world.Add(Plain("player"), Team::Player, {0, 0}, {1, 0});
        director.Start(def, points, group, Both().threatCosts, seed);
    }
    Scene(const Scene&) = delete;
    Fighter& Me() { return *world.FindMutable(0); }
    void Step(Tick ticks = 1) {
        for (; ticks > 0; --ticks) {
            for (const FighterId id : men) if (director.Leads(id)) world.Submit(id, director.Lead(world, id));
            world.Step(true);
            ++now;
            for (EncounterEvent& event : director.Step(world, 0)) {
                if (event.kind == Kind::Comes && admit) Join(event.enemies.at(0), event.point);
                if (event.kind == Kind::Settled) CHECK(world.SitDown(event.who));
                if (event.kind == Kind::Wave && admit) for (const std::string& id : event.enemies) men.push_back(world.Add(Plain(id.c_str()), Team::Enemy, {30, static_cast<float>(men.size())}, {-1, 0}));
                log.emplace_back(now, std::move(event));
            }
        }
    }
    FighterId Join(const std::string& id, int point) {
        FighterDef def = Plain(id.c_str());
        director.Shape(def);
        men.push_back(world.Add(def, Team::Enemy, way + Vec2{0, static_cast<float>(men.size())}, {-1, 0}));
        director.Joined(world, men.back(), point);
        return men.back();
    }
    // What has been reported since the log was this long.
    std::vector<Kind> Since(std::size_t from) const { std::vector<Kind> kinds; for (std::size_t i = from; i < log.size(); ++i) kinds.push_back(log[i].second.kind); return kinds; }
    void Fell(std::size_t count) { for (const FighterId id : men) if (count && world.Find(id)->phase != Phase::Dead) { world.FindMutable(id)->phase = Phase::Dead; --count; } }
    int Point(const char* id, int order) const { for (std::size_t i = 0; i < points.size(); ++i) if (points[i].id == id && points[i].order == order) return static_cast<int>(i); return -1; }
    int Count(Kind kind) const { return static_cast<int>(std::count_if(log.begin(), log.end(), [&](const auto& e) { return e.second.kind == kind; })); }
    std::vector<Tick> When(Kind kind) const { std::vector<Tick> t; for (const auto& [tick, event] : log) if (event.kind == kind) t.push_back(tick); return t; }
    void Knock(int door) { director.Press(Point("door", door), true); Step(30); director.Press(Point("door", door), false); }
};

const std::vector<std::string> kFive{"enemy_musketeer", "enemy_shield_bearer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer"};

void GuardToTheEnd() {
    Scene s(Def("room_ch2_range"), RangePoints(), kFive, 21);
    CHECK(s.director.State().running && s.director.State().left == kGuard && s.log.empty());
    s.Step(kGuard - 1);
    CHECK(s.director.State().running && s.director.State().left == 1 && s.director.State().progress > 0.99f && s.Count(Kind::Done) == 0);
    s.Step();
    CHECK(s.log.back().first == kGuard && s.log.back().second.kind == Kind::Done && s.log.back().second.well && !s.director.State().running && s.director.State().left == 0);
    CHECK(s.Count(Kind::Wave) == 0 && s.Count(Kind::Left) == 0 && s.Count(Kind::Ignite) == 12 && s.Count(Kind::Volley) == 12 && s.Count(Kind::Count) == 12);
    CHECK(s.Me().health == 100.0f && s.world.Hazards().empty() && s.world.Projectiles().empty());       // smoke and sound, no more
    // The rhythm is the one of Gensai's first phase, and so are the lanes.
    Rng lanes(21);
    for (int round = 0; round < 4; ++round) {
        const Tick from = round * kRound + 1;                                                           // the first step is tick 0 of the round
        std::set<int> lit, fired, expected;
        std::vector<int> counts;
        for (const int lane : VolleyLanes(3, lanes)) expected.insert(s.Point("lane", 2 * lane));
        for (const auto& [tick, e] : s.log) {
            if (e.kind == Kind::Ignite && tick == from) lit.insert(e.point);
            if (e.kind == Kind::Volley && tick == from + 78) fired.insert(e.point);
            if (e.kind == Kind::Count && tick == from + 120 + 70 * e.count) counts.push_back(e.count);
        }
        CHECK(expected.size() == 3 && !expected.count(-1) && lit == expected && fired == expected && counts == (std::vector<int>{0, 1, 2}));
    }
    s.Step(200);
    CHECK(s.log.back().first == kGuard);                          // nothing more after the end
}

void GuardGrace() {
    // He may take his time on the way, but not for ever.
    Scene late(Def("room_ch2_range"), RangePoints(), kFive);
    late.Me().position = {8, 0};
    late.Step(1200);
    CHECK(late.log.empty() && late.director.State().running && late.director.State().left == kGuard);
    late.Me().position = {3, 0};                                  // the edge belongs to the circle
    late.Step(kGuard);
    CHECK(late.Count(Kind::Left) == 0 && late.log.back().second.kind == Kind::Done && late.log.back().second.well && late.now == 1200 + kGuard);

    Scene never(Def("room_ch2_range"), RangePoints(), kFive);
    never.Me().position = {3.01f, 0};
    never.Step(1201);
    CHECK(never.log.size() == 2 && never.log[0].first == 1201 && never.log[0].second.kind == Kind::Left && never.log[0].second.point == never.Point("stand", 0));
    CHECK(never.log[1].second.kind == Kind::Wave && never.log[1].second.enemies == kFive);
}

void GuardLeft() {
    Scene s(Def("room_ch2_range"), RangePoints(), kFive);
    s.Step(500);
    s.Me().position = {0, 3.2f};
    s.Step();
    const std::size_t before = s.log.size();
    CHECK(s.log[before - 2].second.kind == Kind::Left && s.log[before - 1].second.kind == Kind::Wave && s.log[before - 1].second.enemies == kFive && s.men.size() == 5);
    CHECK(s.director.State().running && s.director.State().left == 0 && s.director.State().progress == 0.0f);
    s.Me().position = {0, 0};                                     // going back does not undo it
    s.Step(2000);
    CHECK(s.log.size() == before && s.director.State().running);
    s.Fell(4);
    s.Step(100);
    CHECK(s.log.size() == before);
    Fighter& lying = *s.world.FindMutable(s.men.back());         // he lies there for a while, but he is not dead
    lying.def.downTicks = 1000;
    lying.phase = Phase::Down;
    lying.phaseTick = 0;
    s.Step(10);
    CHECK(s.log.size() == before);
    s.Fell(1);
    s.Step();
    CHECK(s.log.size() == before + 1 && s.log.back().second.kind == Kind::Done && !s.log.back().second.well && !s.director.State().running);

    // Never more than six; who sits down has left the fight as well.
    std::vector<std::string> many(8, "enemy_ashigaru_swarmer");
    Scene big(Def("room_ch2_range"), RangePoints(), many);
    big.Step(10);
    big.Me().position = {9, 9};
    big.Step();
    CHECK(big.men.size() == 6);
    big.Fell(4);
    big.Step(50);
    CHECK(big.men.size() == 6);
    big.world.FindMutable(big.men.back())->out = true;
    big.Step();
    CHECK(big.men.size() == 8 && big.Count(Kind::Wave) == 2);
    big.Fell(8);
    big.world.FindMutable(big.men[5])->phase = Phase::Idle;       // the one who sits is alive
    big.Step();
    CHECK(big.log.back().second.kind == Kind::Done && !big.log.back().second.well);
}

// The engine could not bring them in. That must never keep him in the room.
void LostOnTheWay() {
    Scene s(Def("room_ch2_range"), RangePoints(), kFive);
    s.admit = false;
    s.Step(5);
    s.Me().position = {9, 9};
    s.Step(600);
    CHECK(s.director.State().running && s.Count(Kind::Done) == 0);
    s.Step(3);
    CHECK(!s.director.State().running && s.Count(Kind::Done) == 1 && !s.log.back().second.well);

    Scene village(Def("room_ch2_sugino"), VillagePoints(), kFive);
    village.admit = false;
    for (int door = 0; door < 3; ++door) village.Knock(door);
    village.Step(kTorches + 2 * 600 + 10);
    CHECK(!village.director.State().running && village.Count(Kind::Wave) == 2 && !village.log.back().second.well);
}

void WarnAll() {
    const std::vector<std::string> group{"enemy_bomber", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer"};
    CHECK(RoomIn(Both(), 1, "room_ch2_sugino").groups[0] == group);
    Scene s(Def("room_ch2_sugino"), VillagePoints(), group);
    CHECK(s.director.State().running && s.director.State().left == kTorches && s.director.Open(s.Point("door", 0)) && !s.director.Open(s.Point("stack", 0)) && !s.director.Open(-1) && !s.director.Open(99));
    for (int door = 0; door < 5; ++door) {
        s.Knock(door);
        CHECK(s.log.back().first == 30 * (door + 1) && s.log.back().second.kind == Kind::Knocked && s.log.back().second.point == s.Point("door", door) && s.director.State().reached == door + 1 && !s.director.Open(s.Point("door", door)));
    }
    s.director.Press(s.Point("door", 2), true);                   // a door opens once
    s.Step(100);
    CHECK(s.Count(Kind::Knocked) == 5 && s.director.State().progress == 0.0f);
    s.Step(kTorches - 1 - s.now);
    CHECK(s.Count(Kind::Wave) == 0 && s.director.State().left == 1);
    s.Step();                                                     // the column comes even though everybody is warned
    CHECK(s.When(Kind::Wave) == std::vector<Tick>{kTorches} && s.men.size() == 4 && s.director.State().left == 0);
    s.Step(120 * 5);
    CHECK(s.When(Kind::Lit) == (std::vector<Tick>{kTorches + 120, kTorches + 240, kTorches + 360}));          // there are three stacks and no more
    int next = 0;
    for (const auto& [tick, e] : s.log) if (e.kind == Kind::Lit) CHECK(e.point == s.Point("stack", next++));
    s.Fell(2);
    s.Step(5);
    CHECK(s.men.size() == 4);
    s.Fell(1);
    s.Step();
    CHECK(s.men.size() == 6 && s.Count(Kind::Done) == 0);
    std::vector<std::string> came;
    for (const FighterId id : s.men) came.push_back(s.world.Find(id)->def.id);
    CHECK(came == group);
    s.Fell(6);
    s.Step();
    CHECK(s.log.back().second.kind == Kind::Done && s.log.back().second.well && !s.director.State().running);
}

void WarnSome() {
    // Three of five are enough to go on, but not enough for the whole village.
    Scene three(Def("room_ch2_sugino"), VillagePoints(), {"enemy_bomber", "enemy_charger"});
    for (int door = 0; door < 3; ++door) three.Knock(door);
    three.Step(kTorches);
    CHECK(three.men.size() == 2 && three.director.State().running);
    three.Fell(2);
    three.Step();
    CHECK(three.log.back().second.kind == Kind::Done && !three.log.back().second.well);
    // Nobody is left, but too few doors are open: he can still knock, and only then is it over.
    Scene two(Def("room_ch2_sugino"), VillagePoints(), {"enemy_bomber"});
    two.Knock(4);
    two.Knock(3);
    two.Step(kTorches);
    two.Fell(1);
    two.Step(1000);
    CHECK(two.director.State().running && two.Count(Kind::Done) == 0 && two.Count(Kind::Lit) == 0);           // nobody is there to light them
    two.Knock(0);
    CHECK(two.log.back().second.kind == Kind::Done && !two.log.back().second.well);
    // The torches light the stacks while he is still knocking, and he can knock during the fight.
    Scene busy(Def("room_ch2_sugino"), VillagePoints(), {"enemy_bomber"});
    busy.Step(kTorches + 130);
    CHECK(busy.Count(Kind::Lit) == 1);
    for (int door = 0; door < 5; ++door) busy.Knock(door);
    busy.Fell(1);
    busy.Step();
    CHECK(busy.log.back().second.kind == Kind::Done && busy.log.back().second.well);
}

void WarnInterrupted() {
    Scene s(Def("room_ch2_sugino"), VillagePoints(), {"enemy_bomber"});
    const int door = s.Point("door", 0), other = s.Point("door", 1);
    s.director.Press(door, true); s.Step(29); s.director.Press(door, false); s.Step();
    CHECK(s.Count(Kind::Knocked) == 0 && s.director.State().progress == 0.0f);
    s.director.Press(door, true); s.Step(20); s.director.Press(other, true); s.Step(29);
    CHECK(s.Count(Kind::Knocked) == 0);                           // two doors, and half a second at neither
    s.Step();
    CHECK(s.Count(Kind::Knocked) == 1 && s.log.back().second.point == other);
    // A blow, a dodge, a guard and an attack start it again; walking on the spot does not.
    for (const Phase phase : {Phase::Stagger, Phase::Dodge, Phase::Guard, Phase::Startup, Phase::Held}) {
        s.director.Press(door, true);
        s.Step(20);
        CHECK(s.director.State().progress > 0.6f && s.director.State().progress < 0.7f);
        s.Me().phase = phase;
        (void)s.director.Step(s.world, 0);
        CHECK(s.director.State().progress == 0.0f);
        s.Me().phase = Phase::Idle;
        s.Step(15);
        CHECK(s.Count(Kind::Knocked) == 1);
        s.director.Press(door, false);
        s.Step();
    }
    s.director.Press(door, true);
    s.Step(10);
    s.Me().phase = Phase::Dead;                                   // nothing happens to somebody who is dead
    const std::size_t before = s.log.size();
    s.Step(2000);
    CHECK(s.log.size() == before);
}

void MapsWithoutPoints() {
    Scene noStand(Def("room_ch2_range"), {{"lane", 0, {0, 0}}}, kFive), noDoor(Def("room_ch2_sugino"), VillagePoints(0), kFive);
    for (Scene* s : {&noStand, &noDoor}) { CHECK(!s->director.State().running && s->director.State().left == 0); s->Step(1500); CHECK(s->log.empty()); }
    // No lanes: he hears the count and sees no smoke. That is a poor room, not one that stops.
    Scene noLane(Def("room_ch2_range"), {{"stand", 0, {0, 0}}}, kFive);
    noLane.Step(kGuard);
    CHECK(noLane.Count(Kind::Count) == 12 && noLane.Count(Kind::Volley) == 0 && noLane.log.back().second.well);
    Scene fewDoors(Def("room_ch2_sugino"), VillagePoints(2, 0), {"enemy_bomber"});
    fewDoors.Knock(0);
    fewDoors.Knock(1);
    fewDoors.Step(kTorches + 300);
    fewDoors.Fell(1);
    fewDoors.Step();
    CHECK(fewDoors.Count(Kind::Lit) == 0 && fewDoors.log.back().second.kind == Kind::Done && fewDoors.log.back().second.well);
}

// The map has a door more than the data asks for. As many as the data names are the whole village, whether he opens the last one or not.
void MoreDoorsThanNamed() {
    for (int opened = 3; opened <= 7; ++opened) {
        Scene s(Def("room_ch2_sugino"), VillagePoints(7), {"enemy_bomber"});
        for (int door = 6; door > 6 - opened; --door) s.Knock(door);
        CHECK(s.Count(Kind::Knocked) == opened && s.director.State().reached == opened);
        s.Step(kTorches);
        s.Fell(1);
        s.Step();
        CHECK(s.log.back().second.kind == Kind::Done && s.log.back().second.well == (opened >= 5));
    }
}

// A map that lacks what the kind needs, or a rearguard for whom nobody stays behind: whoever starts it gets an ordinary fight.
void NothingToPlay() {
    for (const char* text : {R"({"kind":"seize","ticks":300,"radius":2.5})", R"({"kind":"rearguard","need":6,"every":120,"radius":3,"waveEvery":600,"budget":5,"wellFlag":"flag_x"})"}) {
        EncounterDef def;
        Good(LoadEncounter(Parse(text), def));
        Scene s(def, {{"bell", 0, {0, 0}}, {"lane", 0, {0, 0}}, {"boat", 0, {0, 0}}, {"door", 0, {0, 0}}, {"stand", 0, {0, 0}}}, kFive);
        CHECK(!s.director.State().running && !s.director.Open(3));
        s.director.Press(3, true);
        s.Step(3000);
        CHECK(s.log.empty());
    }
}

// ---- The bell ---------------------------------------------------------------------------------------------------------------------------

constexpr Tick kBell = 720;
const EncounterDef& Bell() { return RoomIn(Three().content, 2, "room_ch3_ledger_outer").encounter; }
const std::vector<std::string>& Guards() { return RoomIn(Three().content, 2, "room_ch3_ledger_outer").groups[1]; }       // 乱弓剑
int CostOf(const std::string& id) { for (const auto& [name, cost] : Three().content.threatCosts) if (name == id) return cost; return 0; }
struct BellScene : Scene {
    explicit BellScene(float distance, const EncounterDef& def = Bell(), std::vector<std::string> group = Guards(), std::uint64_t seed = 7) : Scene(def, {{"hide", 0, {0, 9}}, {"bell", 0, {0, 0}, {1, 0}, 1.0f}}, {}, seed) {
        director.Start(def, points, group, Three().content.threatCosts, seed);          // with the prices of chapter 3
        way = {distance, 0};
        Me().position = {0, -20};
    }
    Fighter& Runner() { return *world.FindMutable(men.at(0)); }
};

void BellStopped() {
    BellScene s(20);
    CHECK(s.director.State().running && s.director.State().left == kBell && s.log.empty() && !ReplacesPlan(EncounterKind::Bell));
    s.Step();
    CHECK(s.log.size() == 1 && s.log[0].second.kind == Kind::Comes && s.log[0].second.point == s.Point("bell", 0) && s.log[0].second.enemies == std::vector<std::string>{"enemy_ashigaru_swarmer"});
    CHECK(s.director.State().left == kBell - 1 && s.men.size() == 1 && s.director.PointOf(s.men[0]) == s.Point("bell", 0));
    CHECK(s.director.Leads(s.men[0]) && !s.director.Leads(0) && !s.director.Leads(kNoFighter) && !s.Runner().undying && s.Runner().def.downTicks == 0 && s.Runner().def.moveSpeed == Plain("x").moveSpeed);
    s.Step(299);
    CHECK(s.log.size() == 1 && s.director.State().left == kBell - 300 && std::fabs(s.director.State().progress - 300.0f / kBell) < 1e-5f && !s.director.Calms());
    const float left = Length(s.Runner().position);
    CHECK(left > 9 && left < 15);                                  // on his way, and as far as the clock says
    s.world.Inflict(0, s.men[0], 40, 0, "test");                   // a blow that he survives does not stop him for good
    s.Step(60);
    CHECK(s.log.size() == 1 && s.director.Leads(s.men[0]));
    s.world.Inflict(0, s.men[0], 60, 0, "test");
    s.Step();
    CHECK(s.log.size() == 2 && s.log.back().second.kind == Kind::Done && s.log.back().second.well && !s.director.State().running && s.director.State().left == 0 && !s.director.Leads(s.men[0]));
    s.Step(kBell);
    CHECK(s.log.size() == 2);                                      // and nobody rings it later
}

// Whatever the way is, he is there shortly before the time is over, never strikes, and rings it himself.
void BellRung() {
    for (const float distance : {6.0f, 12.0f, 20.0f, 28.0f, 45.0f}) {
        BellScene s(distance);
        s.Step();
        Tick stood = 0;
        while (s.director.State().running && s.now < 2 * kBell) {
            const Command lead = s.director.Lead(s.world, s.men[0]);
            CHECK(lead.kind == CommandKind::Move && Length(lead.direction) <= 1.001f);
            stood += Length(s.Runner().desiredVelocity) < 0.1f;
            s.Step();
        }
        CHECK(s.now > kBell - 90 && s.now < kBell && s.director.State().left == 0 && s.Runner().health == s.Runner().def.maxHealth);
        CHECK(distance > 40 || stood > 60);                        // he has time to look round on the way; that is when he is easiest to catch
        const std::vector<Kind> end = s.Since(s.log.size() - 3);
        CHECK(end == (std::vector<Kind>{Kind::Bell, Kind::Wave, Kind::Done}) && s.log.size() == 4 && s.log[1].first == s.log[3].first);
        CHECK(s.log[1].second.who == s.men[0] && s.log[1].second.point == s.Point("bell", 0) && !s.log[3].second.well);
        int cost = 0;
        for (const std::string& id : s.log[2].second.enemies) { cost += CostOf(id); CHECK(std::find(Guards().begin(), Guards().end(), id) != Guards().end()); }
        CHECK(cost >= 1 && cost <= Bell().budget && s.log[2].second.enemies == s.director.Called());
        CHECK(!s.director.Leads(s.men[0]));                        // from here on he fights like anybody else
        s.Step(kBell);
        CHECK(s.log.size() == 4);
    }
    // Too far for him, and stuck behind a wall: the time rings it, and nobody stands there. Who has been held up on the way runs all the more.
    BellScene far(80), stuck(20), late(20);
    far.Step(kBell);
    for (Tick t = 0; t < kBell; ++t) { stuck.Step(); stuck.Runner().position = {7, 0}; }
    for (Scene* s : {static_cast<Scene*>(&far), static_cast<Scene*>(&stuck)}) CHECK(s->Since(1) == (std::vector<Kind>{Kind::Bell, Kind::Wave, Kind::Done}) && s->log[1].first == kBell && s->log[1].second.who == kNoFighter && !s->log[3].second.well);
    for (Tick t = 0; t < 300; ++t) { late.Step(); late.Runner().position = {20, 0}; }
    late.Step(kBell - 301);
    CHECK(late.log.size() == 4 && late.log[1].second.who == late.men[0]);
}

void BellTwoBlows() {
    // Two at once fell him once.
    BellScene two(20);
    two.Step(100);
    two.world.Inflict(0, two.men[0], 60, 0, "test");
    two.world.Inflict(0, two.men[0], 60, 0, "test");
    two.Step(5);
    CHECK(two.Count(Kind::Done) == 1 && two.log.back().second.well);
    // On the tick on which he reaches it, and on the very last one: the blow counts and not the bell.
    BellScene hand(20), last(20);
    hand.Step(400);
    hand.Runner().position = {1.2f, 0};
    hand.world.Inflict(0, hand.men[0], 200, 0, "test");
    hand.Step();
    CHECK(hand.Since(1) == std::vector<Kind>{Kind::Done} && hand.log.back().second.well);
    for (Tick t = 1; t < kBell; ++t) { last.Step(); last.Runner().position = {9, 0}; }
    CHECK(last.log.size() == 1 && last.director.State().left == 1);
    last.world.Inflict(0, last.men[0], 200, 0, "test");
    last.Step();
    CHECK(last.log.back().first == kBell && last.log.back().second.well && last.Count(Kind::Bell) == 0);
    // A life that has been drained by something else than a blow is over as well.
    BellScene drained(20);
    drained.Step(10);
    drained.Runner().health = 0;
    CHECK(drained.director.Step(drained.world, 0).at(0).well);
    // Beside the bell, but staggered: he cannot ring it before he is up. Only when the time is over it rings all the same.
    BellScene reels(20), held(20);
    for (BellScene* s : {&reels, &held}) { s->Step(200); s->Runner().position = {1.0f, 0}; s->world.Inflict(0, s->men[0], 1, 0, "test", 30); }
    reels.Step(20);
    CHECK(reels.Runner().phase == Phase::Stagger && reels.log.size() == 1);
    reels.Step(20);
    CHECK(reels.log.size() == 4 && reels.log[1].second.who == reels.men[0]);
    while (held.now < kBell) { held.Runner().phase = Phase::Stagger; held.Runner().phaseTick = 0; held.Step(); }
    CHECK(held.log[1].first == kBell && held.log[1].second.who == held.men[0]);
}

void BellNobodyComes() {
    BellScene s(20);
    s.admit = false;                                               // the engine could not bring him in
    s.Step(599);
    CHECK(s.director.State().running && s.log.size() == 1);
    s.Step();
    CHECK(s.log.size() == 2 && s.log.back().second.kind == Kind::Done && s.log.back().second.well);
    const FighterId late = s.Join("enemy_ashigaru_swarmer", s.Point("bell", 0));
    CHECK(!s.director.Leads(late));                                // and if he does come now, he is an enemy like any other
    // He comes in late, and still in time.
    BellScene slow(20);
    slow.admit = false;
    slow.Step(300);
    slow.Join("enemy_ashigaru_swarmer", slow.Point("bell", 0));
    CHECK(slow.director.Leads(slow.men[0]));
    slow.Step(419);
    CHECK(slow.log.size() == 4 && slow.log[1].second.who == slow.men[0] && slow.log[1].first > 620);
}

void BellAsWritten() {
    EncounterDef any;
    Good(LoadEncounter(Parse(R"({"kind":"bell","ticks":300,"budget":6})"), any));
    BellScene cheapest(5, any);
    cheapest.Step();
    CHECK(cheapest.log.at(0).second.enemies == std::vector<std::string>{"enemy_ashigaru_swarmer"});                      // nobody costs less
    cheapest.Step(299);
    CHECK(!cheapest.director.State().running && cheapest.Count(Kind::Bell) == 1);
    BellScene nowhere(20, Bell());
    nowhere.director.Start(Bell(), {{"stand", 0, {0, 0}}}, Guards(), Three().content.threatCosts, 3);
    CHECK(!nowhere.director.State().running && nowhere.director.Called().empty());                                      // a map without a bell: a fight like any other
    nowhere.Step(kBell);
    CHECK(nowhere.log.empty());
    // The same seed calls the same men, another one others; and never for more than was written. Whoever is too dear does not come.
    std::set<std::vector<std::string>> drawn;
    for (std::uint64_t seed = 1; seed <= 60; ++seed) for (const auto& group : RoomIn(Three().content, 2, "room_ch3_ledger_outer").groups) {
        const BellScene one(20, Bell(), group, seed), again(20, Bell(), group, seed);
        int cost = 0, cheapest = CostOf(group[0]);
        for (const std::string& id : one.director.Called()) cost += CostOf(id);
        for (const std::string& id : group) cheapest = std::min(cheapest, CostOf(id));
        CHECK(one.director.Called() == again.director.Called() && cost <= Bell().budget && Bell().budget - cost < cheapest);        // as many as there is money for
        drawn.insert(one.director.Called());
    }
    CHECK(drawn.size() >= 5);
    EncounterDef poor = Bell();
    poor.budget = 1;
    CHECK(BellScene(20, poor, {"enemy_duelist"}).director.Called() == std::vector<std::string>{"enemy_ashigaru_swarmer"});
    // Those who stand there from the beginning have nothing to do with it.
    BellScene busy(20);
    const FighterId guard = busy.world.Add(Plain("enemy_duelist"), Team::Enemy, {4, 4}, {1, 0});
    busy.Step(50);
    CHECK(!busy.director.Leads(guard) && busy.director.PointOf(guard) == -1);
    busy.world.FindMutable(guard)->phase = Phase::Dead;
    busy.Step(50);
    CHECK(busy.log.size() == 1 && busy.director.State().running);
}

// One of his comrades stands in his way: he bends his way round him, and is there in time all the same.
void BellRoundHisComrades() {
    for (const float beside : {0.3f, -0.6f}) {
        BellScene s(20);
        s.world.Add(Plain("enemy_duelist"), Team::Enemy, {10, beside}, {1, 0});
        s.Step();
        float nearest = 100.0f;
        while (s.director.State().running) { s.Step(); nearest = std::min(nearest, Length(s.Runner().position - Vec2{10, beside})); }
        CHECK(nearest > std::fabs(beside) + 0.15f);                // nothing in this test keeps their bodies apart: straight on he would pass at `beside`
        CHECK(s.now < kBell && s.log.size() == 4 && s.log[1].second.who == s.men[0]);
    }
}

// The flag of the bell says how the last time went, and it is taken back as soon as he comes there again: he may hear the bell and not live to the end
// of that fight. The village that was warned once stays warned.
void BellFlagIsOfTheLastTime() {
    const auto visit = [](Profile& profile, const char* chapter, const std::string& room) {
        for (std::uint64_t seed = 1; seed < 100; ++seed) {
            profile.run = {};
            RunDirector director(Three().content, profile);
            Good(director.Begin(chapter, seed));
            for (std::vector<RoomChoice> doors = director.Doors(); !doors.empty(); doors = director.Doors()) {
                const auto to = std::find_if(doors.begin(), doors.end(), [&](const RoomChoice& door) { return door.roomId == room; });
                const RoomChoice& door = to != doors.end() ? *to : doors[(seed + static_cast<std::uint64_t>(profile.run.depth)) % doors.size()];
                Good(director.Enter(door.roomId));
                if (door.roomId == room) return;
            }
        }
        CHECK(false);
    };
    const auto over = [](Profile& profile, bool well) { RunDirector(Three().content, profile).EncounterDone(well); CHECK(profile.run.encounterWell == well); };
    Profile profile = Samurai();
    for (const char* id : {"enemy_duelist", "enemy_ambusher", "enemy_grappler"}) profile.metEnemies.push_back(id);              // so that every room has a door: after this one another
    const auto silent = [&] { return profile.HasFlag("flag_ch3_bell_silent"); };
    visit(profile, "ch3", "room_ch3_ledger_outer");
    over(profile, true);
    CHECK(silent());
    const std::vector<RoomChoice> next = RunDirector(Three().content, profile).Doors();
    const auto elsewhere = std::find_if(next.begin(), next.end(), [](const RoomChoice& door) { return door.roomId != "room_ch3_ledger_outer"; });
    CHECK(elsewhere != next.end() && RunDirector(Three().content, profile).Enter(elsewhere->roomId).ok);
    CHECK(silent());                                               // it holds for the rest of this run, and until he comes there again
    visit(profile, "ch3", "room_ch3_ledger_outer");
    CHECK(!silent());                                              // whatever happens now
    over(profile, false);
    CHECK(!silent());
    visit(profile, "ch3", "room_ch3_ledger_outer");
    over(profile, true);
    CHECK(silent());
    visit(profile, "ch2", "room_ch2_sugino");
    over(profile, true);
    visit(profile, "ch2", "room_ch2_sugino");
    over(profile, false);
    CHECK(profile.HasFlag("flag_ch2_sugino_all") && silent());
}

// ---- The mound --------------------------------------------------------------------------------------------------------------------------

const EncounterDef& Settle() { return RoomIn(Three().content, 2, "room_ch3_nameless_mound").encounter; }
const std::vector<std::string>& Six() { return RoomIn(Three().content, 2, "room_ch3_nameless_mound").groups[0]; }
Vec2 StakeAt(int order) { return {static_cast<float>(order) * 6.0f - 12.0f, 10}; }
// The slope runs along the x axis, far from the mound.
std::vector<PointDef> MoundPoints(bool slope, int stakes = 7) {
    std::vector<PointDef> points;
    for (int i = stakes - 1; i >= 0; --i) points.push_back({"stake", i, StakeAt(i)});
    points.insert(points.begin() + stakes / 2, {"stand", 0, {0, 0}});
    if (slope) points.push_back({"pace", 0, {-60, 0}, {1, 0}, 1.0f});
    return points;
}
struct MoundScene : Scene {
    explicit MoundScene(bool slope = false, const EncounterDef& def = Settle(), const std::vector<std::string>& group = Six(), int stakes = 7) : Scene(def, MoundPoints(slope, stakes), group) { if (slope) Me().position = {-61.5f, 0}; }
    Fighter& Man(std::size_t n) { return *world.FindMutable(men.at(n)); }
    void Walk(Vec2 to) { while (Length(to - Me().position) > 0.05f) { Me().position = Me().position + Normalized(to - Me().position) * 0.05f; Step(); } }
    std::vector<int> Counts(std::size_t from = 0) const { std::vector<int> all; for (std::size_t i = from; i < log.size(); ++i) if (log[i].second.kind == Kind::Paced) all.push_back(log[i].second.count); return all; }
};
std::vector<int> UpTo(int last) { std::vector<int> all; for (int i = 1; i <= last; ++i) all.push_back(i); return all; }

void ThirtySevenSteps() {
    MoundScene s(true);
    CHECK(s.director.State().running && s.director.State().left == 0 && ReplacesPlan(EncounterKind::Settle));
    s.Step(500);
    CHECK(s.log.empty() && s.director.State().running);            // nobody comes to the slope, and nothing hurries him
    s.Walk({-60 + 0.65f * 20 + 0.1f, 0});
    CHECK(s.Counts() == UpTo(20) && s.log.size() == 20 && std::fabs(s.director.State().progress - 20.0f / 37) < 1e-5f);
    s.Walk({-60 + 0.65f * 15, 0});                                 // some steps back and forth: none counts twice
    s.Walk({-60 + 0.65f * 20 + 0.1f, 1});
    CHECK(s.log.size() == 20);
    s.Walk({-60 + 0.65f * 37 - 0.1f, 1});
    CHECK(s.Counts() == UpTo(36) && s.men.empty());
    s.Walk({-60 + 0.65f * 37 + 0.1f, 1});
    CHECK(s.Counts() == UpTo(37) && s.log.back().second.kind == Kind::Opened && s.log.back().second.point == s.Point("stand", 0) && s.log.size() == 38);
    CHECK(s.director.State().running && s.men.empty());
    s.Step(20);                                                    // the picture goes black
    CHECK(s.men.empty());
    s.Me().position = {0, 0};
    s.Step();
    CHECK(s.men.size() == 3 && s.Since(38) == (std::vector<Kind>{Kind::Comes, Kind::Comes, Kind::Comes}) && s.director.State().progress == 0.0f);
    s.Walk({0, 5});
    CHECK(s.log.size() == 41);                                     // it does not begin again
    // The engine leaves him where he is: the men come all the same, or he would stand there for ever.
    MoundScene left(true);
    left.Walk({-35, 0});
    CHECK(left.log.back().second.kind == Kind::Opened);
    left.Step(150);
    CHECK(left.men.empty());
    left.Step(30);
    CHECK(left.men.size() == 3);
}

void WrongWay() {
    // Away from the stone in every direction, 15 degrees apart: only the ones within 30 degrees count, and whoever strays is told once.
    const float turns[][2] = {{1, 0}, {0.9659f, 0.2588f}, {0.7071f, 0.7071f}, {0.2588f, 0.9659f}, {-0.2588f, 0.9659f}, {-0.7071f, 0.7071f}, {-1, 0}, {-0.7071f, -0.7071f}, {0.5f, -0.8660f}, {0.9659f, -0.2588f}};
    for (const auto& turn : turns) {
        MoundScene s(true);
        s.Walk({-60, 0});
        s.Walk(Vec2{-60, 0} + Vec2{turn[0], turn[1]} * 26.0f);
        if (turn[0] > 0.9f) { CHECK(s.Counts() == UpTo(37) && s.Count(Kind::Opened) == 1); continue; }
        const std::size_t told = s.log.size();
        CHECK(told <= 2 && s.Counts().back() == 0 && s.men.empty());
        s.Walk({-36, 14});
        s.Walk({-36, 0});                                          // the right place, but not from the stone
        CHECK(s.log.size() == told && s.director.State().running);
        s.Walk({-60, 0});
        s.Walk({-35, 0});
        CHECK(s.Counts(told) == UpTo(37) && s.Count(Kind::Opened) == 1);
    }
    // Who has come far and then turns off begins anew, and one who goes back to the stone by himself as well. Both are told so.
    MoundScene s(true);
    s.Walk({-60, 0});
    s.Walk({-60 + 0.65f * 30 + 0.1f, 0});
    s.Walk({-60 + 0.65f * 30, 9});
    CHECK(s.Counts().size() == 30 && s.director.State().progress > 0.5f);
    s.Walk({-60 + 0.65f * 30, 13});
    CHECK(s.Counts().back() == 0 && s.Counts().size() == 31 && s.director.State().progress == 0.0f);
    s.Walk({-60, 0});
    s.Walk({-55, 0});
    CHECK(s.Counts(31) == UpTo(7));
    s.Walk({-60, 0});
    CHECK(s.Counts(38) == std::vector<int>{0} && s.log.back().second.point == s.Point("pace", 0) && s.director.State().progress == 0.0f);
    s.Step(100);
    s.Walk({-60.5f, 0.5f});
    CHECK(s.Counts().size() == 39);                                // once, and not for as long as he stands there
    s.Walk({-55, 0});
    CHECK(s.Counts(39) == UpTo(7));
    CHECK(s.Me().health == 100.0f);
    // Past the stone on the right or the left of it, close enough to touch it: that is no wrong way.
    for (const float side : {0.9f, -0.9f}) {
        MoundScene past(true);
        past.Me().position = {-64, side};
        past.Walk({-35, side});
        CHECK(past.Counts() == UpTo(37) && past.Count(Kind::Opened) == 1);
    }
    // He never goes to the stone: nothing is counted, and nothing is said.
    MoundScene beside(true);
    beside.Me().position = {-60, 4};
    beside.Walk({-34, 4});
    CHECK(beside.log.empty());
}

void SixMenSixStakes() {
    MoundScene s;
    s.Step();
    CHECK(s.Since(0) == (std::vector<Kind>{Kind::Comes, Kind::Comes, Kind::Comes}));                                     // no slope on this map: he is there already
    for (int n = 0; n < 3; ++n) CHECK(s.log[static_cast<std::size_t>(n)].second.point == s.Point("stake", n) && s.log[static_cast<std::size_t>(n)].second.enemies == std::vector<std::string>{Six()[static_cast<std::size_t>(n)]} && s.director.PointOf(s.men[static_cast<std::size_t>(n)]) == s.Point("stake", n));
    for (int n = 0; n < 6; ++n) {
        CHECK(static_cast<int>(s.men.size()) == std::min(6, n + 3) && s.director.State().reached == n && s.director.Calms() == (n >= 3) && s.director.State().running);
        s.Man(static_cast<std::size_t>(n)).position = StakeAt(n) + Vec2{1, 1};
        s.Step(30);
        CHECK(s.Count(Kind::Settled) == n);                        // being there is not enough
        s.world.Inflict(0, s.men[static_cast<std::size_t>(n)], 1, 0, "test", 22);
        CHECK(s.Man(static_cast<std::size_t>(n)).phase == Phase::Stagger);
        s.Step();
        CHECK(s.Count(Kind::Settled) == n + 1 && s.Man(static_cast<std::size_t>(n)).out && s.Man(static_cast<std::size_t>(n)).phase == Phase::Idle);
        for (const auto& [tick, e] : s.log) if (e.kind == Kind::Settled && tick == s.now) CHECK(e.who == s.men[static_cast<std::size_t>(n)] && e.point == s.Point("stake", n));
        if (n < 3) CHECK(s.log.back().second.kind == Kind::Comes && s.log.back().second.point == s.Point("stake", n + 3) && s.log.back().second.enemies[0] == Six()[static_cast<std::size_t>(n + 3)]);
    }
    CHECK(s.log.back().second.kind == Kind::Done && s.log.back().second.well && !s.director.State().running && s.director.State().progress == 1.0f && s.director.State().reached == 6);
    const std::size_t all = s.log.size();
    s.Step(2000);
    CHECK(s.log.size() == all && s.Count(Kind::Comes) == 6);       // the seventh stake belongs to nobody
    for (const FighterId id : s.men) CHECK(s.world.Find(id)->out && s.world.Find(id)->health > 0);
}

void SlowerAndUndying() {
    MoundScene s;
    FighterDef plain = Three().catalog.threatCosts.empty() ? FighterDef{} : Enemy("enemy_archer").fighter;
    plain.moves[0].cancelFrom = 20;                                // this archer has neither a string nor a shot that follows anybody
    plain.moves[0].tracking = 18;
    FighterDef old = plain;
    s.director.Shape(old);
    CHECK(old.downTicks == 240 && std::fabs(old.moveSpeed - plain.moveSpeed * 0.85f) < 1e-4f && plain.turnDegreesPerSecond > 0 && std::fabs(old.turnDegreesPerSecond - plain.turnDegreesPerSecond * 0.85f) < 1e-3f && old.maxHealth == plain.maxHealth && old.dodgeTicks == static_cast<Tick>(plain.dodgeTicks / 0.85f + 0.5f) && old.moves.size() == plain.moves.size());
    const auto longer = [](Tick ticks) { return static_cast<Tick>(static_cast<float>(ticks) / 0.85f + 0.5f); };
    CHECK(old.moves[0].cancelFrom == 24 && old.moves[0].tracking == 21);
    for (std::size_t i = 0; i < old.moves.size(); ++i) {
        const MoveDef &a = plain.moves[i], &b = old.moves[i];
        CHECK(b.tracking == longer(a.tracking) && b.cancelFrom == longer(a.cancelFrom));      // he follows with his eyes, and goes on, that much later too
        CHECK(b.startup == static_cast<Tick>(static_cast<float>(a.startup) / 0.85f + 0.5f) && b.active >= a.active && b.recovery > a.recovery && b.damage == a.damage && b.range == a.range && b.lunge == a.lunge && (a.cancelFrom > 0) == (b.cancelFrom > 0));
    }
    // Struck down where he does not belong: he lies for 240 ticks, stands up with 0.6 of his health, as often as you like, and nothing is reported.
    s.Step();
    const std::size_t before = s.log.size();
    for (int again = 0; again < 4; ++again) {
        s.Man(1).position = StakeAt(1) + Vec2{1.6f, 0};
        s.world.Inflict(0, s.men[1], 500, 0, "test");
        CHECK(s.Man(1).phase == Phase::Down);
        s.Step(239);
        CHECK(s.Man(1).phase == Phase::Down && s.log.size() == before && s.director.State().running);
        s.Step(2);
        CHECK(s.Man(1).phase == Phase::Idle && std::fabs(s.Man(1).health - 60) < 0.01f && s.log.size() == before);
    }
    // The stake of another man is no place for him; on the edge of his own circle he sits down.
    s.Man(1).position = StakeAt(0);
    s.world.Inflict(0, s.men[1], 500, 0, "test");
    s.Step(300);
    CHECK(s.log.size() == before && s.Man(1).phase == Phase::Idle);
    s.Man(1).position = StakeAt(1) + Vec2{0, 1.5f};
    s.world.Inflict(0, s.men[1], 500, 0, "test");
    s.Step();
    CHECK(s.log.size() == before + 2 && s.log[before].second.kind == Kind::Settled && s.log[before].second.who == s.men[1] && s.Man(1).out && s.Man(1).health >= 1);
    // Broken, and sent sprawling into his circle while he lies there.
    s.Man(0).position = StakeAt(0);
    s.world.Inflict(0, s.men[0], 0, 1000, "test");
    CHECK(s.Man(0).phase == Phase::Broken);
    s.Man(2).position = StakeAt(2) + Vec2{2, 0};
    s.world.Inflict(0, s.men[2], 500, 0, "test");
    s.Step();
    CHECK(s.director.State().reached == 2 && s.Man(2).phase == Phase::Down);
    s.Man(2).position = StakeAt(2) + Vec2{1, 0};
    s.Step();
    CHECK(s.director.State().reached == 3 && s.director.Calms());
}

void ThreeAtOnce() {
    MoundScene s;
    s.Step();
    const std::size_t before = s.log.size();
    for (int n = 0; n < 3; ++n) { s.Man(static_cast<std::size_t>(n)).position = StakeAt(n); s.world.Inflict(0, s.men[static_cast<std::size_t>(n)], n ? 500.0f : 1.0f, 0, "test", 22); }
    s.Step();
    CHECK(s.Since(before) == (std::vector<Kind>{Kind::Settled, Kind::Settled, Kind::Settled, Kind::Comes, Kind::Comes, Kind::Comes}) && s.men.size() == 6 && s.director.State().reached == 3 && s.director.Calms());
    for (int n = 3; n < 6; ++n) { s.Man(static_cast<std::size_t>(n)).position = StakeAt(n); s.world.Inflict(0, s.men[static_cast<std::size_t>(n)], 500, 0, "test"); }
    const std::size_t half = s.log.size();
    s.Step();
    CHECK(s.Since(half) == (std::vector<Kind>{Kind::Settled, Kind::Settled, Kind::Settled, Kind::Done}) && s.log.back().second.well);
}

void SomebodyIsMissing() {
    // The engine could not bring one of them in: he is not waited for, and the room ends without him.
    MoundScene s;
    s.admit = false;
    s.Step();
    s.admit = true;
    s.Join(Six()[0], s.Point("stake", 0));
    s.Join(Six()[1], s.Point("stake", 1));
    s.Step(600);
    CHECK(s.men.size() == 2 && s.director.State().running);
    s.Step(2);
    CHECK(s.men.size() == 3 && s.log.back().second.point == s.Point("stake", 3));                                       // the next one comes in his place
    // He comes after all. As long as he is needed he counts.
    s.Join(Six()[2], s.Point("stake", 2));
    const int order[] = {0, 1, 3, 2, 4, 5};
    for (const int n : order) {
        for (std::size_t i = 0; i < s.men.size(); ++i) if (s.director.PointOf(s.men[i]) == s.Point("stake", n)) { s.Man(i).position = StakeAt(n); s.world.Inflict(0, s.men[i], 500, 0, "test"); }
        s.Step();
    }
    CHECK(s.men.size() == 6 && s.log.back().second.kind == Kind::Done && s.log.back().second.well);

    // Nobody comes at all, and one who is dead for good.
    MoundScene nobody;
    nobody.admit = false;
    nobody.Step(2 * 600 + 5);
    CHECK(!nobody.director.State().running && nobody.Count(Kind::Comes) == 6 && !nobody.log.back().second.well);
    MoundScene dead;
    dead.Step();
    dead.Man(0).undying = false;
    dead.world.Inflict(0, dead.men[0], 500, 0, "test");
    dead.Step(250);
    CHECK(dead.Man(0).phase == Phase::Dead && dead.men.size() == 4 && dead.director.State().running);
    for (std::size_t n = 1; n < 6; ++n) { dead.Man(n).position = StakeAt(static_cast<int>(n)); dead.world.Inflict(0, dead.men[n], 500, 0, "test"); dead.Step(); }
    CHECK(!dead.director.State().running && dead.log.back().second.kind == Kind::Done && !dead.log.back().second.well && dead.director.State().reached == 5);
}

// One who has been replaced and comes in after all must not be undying: with the last one who sits, the room is over.
void OneTooMany() {
    EncounterDef four = Settle();
    four.need = 4;
    MoundScene s(false, four);
    s.admit = false;
    s.Step();
    s.admit = true;
    s.Join(Six()[0], s.Point("stake", 0));
    s.Join(Six()[1], s.Point("stake", 1));
    s.Step(605);
    CHECK(s.men.size() == 3);
    const auto seat = [&](int n) { for (std::size_t i = 0; i < s.men.size(); ++i) if (s.director.PointOf(s.men[i]) == s.Point("stake", n)) { s.Man(i).position = StakeAt(n); s.world.Inflict(0, s.men[i], 500, 0, "test"); } s.Step(); };
    seat(0);
    CHECK(s.men.size() == 4);
    const FighterId late = s.Join(Six()[2], s.Point("stake", 2));
    CHECK(!s.world.Find(late)->undying && s.world.Find(s.men[2])->undying);
    seat(1); seat(3); seat(4);
    CHECK(s.log.back().second.kind == Kind::Done && s.log.back().second.well && s.men.size() == 5 && !s.world.Find(late)->out);
    s.world.Inflict(0, late, 500, 0, "test");
    s.Step(300);
    CHECK(s.world.Find(late)->phase == Phase::Dead);
}

void MoundsOfOtherSizes() {
    MoundScene poor(false, Settle(), Six(), 5), empty(false, Settle(), {});
    for (Scene* s : {static_cast<Scene*>(&poor), static_cast<Scene*>(&empty)}) { CHECK(!s->director.State().running); s->Step(1000); CHECK(s->log.empty()); }
    FighterDef def = Plain("enemy_archer");
    poor.director.Shape(def);
    CHECK(def.downTicks == 0 && def.moveSpeed == Plain("enemy_archer").moveSpeed);                                      // an ordinary fight: they die like others
    // Fewer men than it asks for: when all of them sit, it is over, and well.
    MoundScene two(false, Settle(), {"enemy_archer", "enemy_spear_wall"});
    two.Step();
    CHECK(two.men.size() == 2);
    for (std::size_t n = 0; n < 2; ++n) { two.Man(n).position = StakeAt(static_cast<int>(n)); two.world.Inflict(0, two.men[n], 500, 0, "test"); }
    two.Step();
    CHECK(two.log.back().second.kind == Kind::Done && two.log.back().second.well);
}

// He closes the game in the middle of it: the room begins anew, and nothing of the goal is in the save. What has been finished stays finished.
void SavedInBetween() {
    const RunContent& content = Three().content;
    for (const char* id : {"room_ch3_ledger_outer", "room_ch3_nameless_mound"}) {
        const RoomDef& room = RoomIn(content, 2, id);
        const bool bell = room.encounter.kind == EncounterKind::Bell;
        Profile profile = Samurai();
        profile.SetFlag("flag_ch3_mound_open");
        RunDirector before(content, profile);
        before.SetBaseHealth(120.0f);
        Good(before.Begin("ch3", 5));
        profile.run.roomId = id;                                   // as if he had come through that door
        profile.run.depth = 6;
        profile.run.group = 0;
        const std::vector<std::string> group = before.Spawns();
        const auto play = [&](Scene& s, int steps) { s.Step(steps); };
        const auto start = [&](Scene& s) { s.director.Start(room.encounter, s.points, group, content.threatCosts, profile.run.seed); };
        std::string saved = SaveProfile(profile);
        BellScene bellOnce(20), bellAgain(20);
        MoundScene moundOnce, moundAgain;
        Scene &once = bell ? static_cast<Scene&>(bellOnce) : moundOnce, &again = bell ? static_cast<Scene&>(bellAgain) : moundAgain;
        start(once);
        play(once, 300);
        CHECK(SaveProfile(profile) == saved && once.director.State().running);
        Profile loaded;
        Good(LoadProfile(saved, loaded));
        CHECK(loaded.run.roomId == id && !loaded.run.encounterWell && !loaded.HasFlag("flag_ch3_bell_silent"));
        RunDirector after(content, loaded);
        CHECK(after.Spawns() == group);
        start(again);
        play(again, 300);
        CHECK(again.director.State().left == once.director.State().left && again.log.size() == once.log.size() && again.director.Called() == once.director.Called());
        after.EncounterDone(true);
        CHECK(loaded.run.encounterWell && loaded.HasFlag("flag_ch3_bell_silent") == bell);
        Profile kept;
        Good(LoadProfile(SaveProfile(loaded), kept));
        CHECK(kept.run.encounterWell && kept.HasFlag("flag_ch3_bell_silent") == bell);
        Profile rung;
        Good(LoadProfile(saved, rung));
        RunDirector loud(content, rung);
        loud.EncounterDone(false);
        CHECK(!rung.run.encounterWell && !rung.HasFlag("flag_ch3_bell_silent"));
    }
}

// The same seed gives the same guard, another one another; and starting again forgets everything.
void Deterministic() {
    const auto played = [](std::uint64_t seed) { Scene s(Def("room_ch2_range"), RangePoints(), kFive, seed); s.Step(kGuard); std::vector<int> points; for (const auto& [tick, e] : s.log) points.push_back(e.point); return points; };
    CHECK(played(3) == played(3) && played(3) != played(4));
    Scene s(Def("room_ch2_sugino"), VillagePoints(), {"enemy_bomber"});
    s.Knock(0);
    s.Step(kTorches);
    s.director.Start(Def("room_ch2_range"), RangePoints(), kFive, Both().threatCosts, 1);
    s.log.clear();
    s.now = 0;
    s.Step(kGuard);
    CHECK(s.log.back().first == kGuard && s.log.back().second.well && s.Count(Kind::Knocked) == 0 && s.Count(Kind::Lit) == 0);
}

}  // namespace

int main() {
    GuardToTheEnd();
    GuardGrace();
    GuardLeft();
    LostOnTheWay();
    WarnAll();
    WarnSome();
    WarnInterrupted();
    MapsWithoutPoints();
    MoreDoorsThanNamed();
    NothingToPlay();
    BellStopped();
    BellRung();
    BellTwoBlows();
    BellNobodyComes();
    BellAsWritten();
    BellRoundHisComrades();
    BellFlagIsOfTheLastTime();
    ThirtySevenSteps();
    WrongWay();
    SixMenSixStakes();
    SlowerAndUndying();
    ThreeAtOnce();
    SomebodyIsMissing();
    OneTooMany();
    MoundsOfOtherSizes();
    SavedInBetween();
    Deterministic();
    return Report("run_encounter");
}
