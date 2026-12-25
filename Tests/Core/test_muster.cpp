// 点卯, DESIGN.md 3.2 and ARCHITECTURE.md 14.2: who lies there and who is dead, whom the list calls and with how much, what breaks the reading, and what it does to everything that counts the
// dead: the volley, whom a brain goes for, boons. Then the brain of the monk who has it, and the monk of chapter 4, who has not.
#include "BotsOrders.h"
#include "Chapter5.h"
using namespace orders;

namespace {

career::Place Wide() { career::Place place; place.edge = 20.0f; place.start = {0, 0}; place.spawns = career::Ring(place.edge); return place; }
const career::Place& Ground() { static const career::Place place = Wide(); return place; }
const MoveDef& List() { return MoveNamed(Monk5().fighter, "move_monk_muster"); }

// The rule by itself: nobody thinks. The hero is far away and does nothing.
struct Yard {
    CombatWorld world;
    std::vector<WorldEvent> told;
    std::vector<CombatEvent> blows;
    FighterId hero;
    Yard() { FighterDef h; h.id = "player"; h.maxHealth = 1000; h.maxPosture = 1000; MoveDef m; m.id = "poke"; m.startup = 1; m.active = 1; m.recovery = 1; m.range = 3; m.damage = 1; m.postureDamage = 10; h.moves.push_back(m); hero = world.Add(h, Team::Player, {-15, 0}, {1, 0}); }
    FighterId Monk(Vec2 at = {}) { return world.Add(Monk5().fighter, Team::Enemy, at, {-1, 0}); }
    FighterId Man(Vec2 at, const FighterDef& def) { return world.Add(def, Team::Enemy, at, {-1, 0}); }
    FighterId Man(Vec2 at) { return Man(at, Enemy(kSwarmer).fighter); }
    Fighter& Of(FighterId id) { return *world.FindMutable(id); }
    void Step(int ticks = 1) { for (int i = 0; i < ticks; ++i) { world.Step(true); for (const WorldEvent& e : world.WorldEvents()) told.push_back(e); for (const CombatEvent& e : world.Events()) blows.push_back(e); } }
    void Kill(FighterId id) { Of(id).health = 0.0f; Step(); }
    void Read(FighterId monk) { world.Submit(monk, {CommandKind::Attack, {1, 0}, "move_monk_muster"}); }
    int Told(WorldEventKind kind) const { return static_cast<int>(std::count_if(told.begin(), told.end(), [&](const WorldEvent& e) { return e.kind == kind; })); }
    // From behind the monk: the hero stands there and pokes with ten points of posture.
    void Poke(FighterId whom) { world.SetTransform(hero, Of(whom).position + Vec2{1.5f, 0}, {-1, 0}); world.Submit(hero, {CommandKind::Attack, {-1, 0}, "poke"}); }
};

void HeLiesThere() {
    const MusterDef& muster = List().muster;
    CHECK(muster.lies == 300 && muster.share == 0.4f && muster.breaks == 20 && List().startup == 90 && List().range == 8 && !List().touches);
    {
        Yard y; y.Monk(); const FighterId man = y.Man({3, 0}); y.Step();
        CHECK(y.world.Lies(man).empty());
        y.Kill(man);
        CHECK(y.Of(man).phase == Phase::Down && y.world.Lies(man) == "man_lies" && y.Told(WorldEventKind::WentDown) == 1);
        y.Step(298); CHECK(y.Of(man).phase == Phase::Down && StillCounts(y.Of(man)) && !InFight(y.Of(man)) && y.Told(WorldEventKind::Expired) == 0);      // the step on which he fell is the first
        y.Step(1); CHECK(y.Of(man).phase == Phase::Dead && y.world.Lies(man).empty() && y.Told(WorldEventKind::Raised) == 0 && !StillCounts(y.Of(man)));
        CHECK(y.Told(WorldEventKind::Expired) == 1 && y.told.back().kind == WorldEventKind::Expired && y.told.back().who == man && y.told.back().id == kSwarmer); y.Step(50); CHECK(y.Told(WorldEventKind::Expired) == 1);
    }
    // Whoever gets his list later than his body reads it all the same: what somebody can do is asked on every step, and not when he comes in.
    {
        Yard y; const FighterId monk = y.world.Add(Enemy4("enemy_monk").fighter, Team::Enemy, {}, {-1, 0}), man = y.Man({3, 0}); y.Step(); y.Of(monk).def = Monk5().fighter; y.Step(); y.Kill(man); CHECK(y.world.Lies(man) == "man_lies"); y.Read(monk); y.Step(91); CHECK(y.world.Lies(man) == "man_answers");
    }
    // Where nobody reads, or where the monk is the one of chapter 4, whoever falls is dead.
    { Yard y; const FighterId man = y.Man({3, 0}); y.Step(); y.Kill(man); CHECK(y.Of(man).phase == Phase::Dead && y.told.empty()); }
    { Yard y; y.world.Add(Enemy4("enemy_monk").fighter, Team::Enemy, {}, {1, 0}); const FighterId man = y.Man({3, 0}); y.Step(); y.Kill(man); CHECK(y.Of(man).phase == Phase::Dead && y.told.empty()); }
    // He himself is dead when he falls, a second monk too, and a boss; and nobody on the other side lies there.
    {
        Yard y; y.Monk(); const FighterId other = y.Monk({2, 2}), boss = y.Man({4, 0}); y.Of(boss).boss = true; y.Step();
        for (const FighterId id : {other, boss, y.hero}) { y.Kill(id); CHECK(y.Of(id).phase == Phase::Dead); }
    }
    // By a blow as well as by anything else that takes his health.
    { Yard y; y.Monk({-10, 0}); const FighterId man = y.Man({3, 0}); y.Of(man).health = 1; y.Step(); y.Poke(man); y.Step(3); CHECK(y.Of(man).phase == Phase::Down && y.Told(WorldEventKind::WentDown) == 1 && y.blows.back().outcome == HitOutcome::Killed); }
}

void HisNameIsRead() {
    Yard y; const FighterId monk = y.Monk(), first = y.Man({3, 0}), last = y.Man({4, 0}), far = y.Man({8.5f, 0}); y.Step();
    y.Kill(first); y.Step(5); y.Kill(last); y.Step(5); y.Kill(far);
    CHECK(y.world.LastFallen(Team::Enemy, {}, 8) == &y.Of(last) && y.world.LastFallen(Team::Enemy, {}, 9) == &y.Of(far) && !y.world.LastFallen(Team::Player, {}, 99));
    y.Read(monk); y.Step(90);
    CHECK(y.Told(WorldEventKind::Named) == 0);
    y.Step(1);
    CHECK(y.Told(WorldEventKind::Named) == 1 && y.told.back().who == last && y.world.Lies(last) == "man_answers" && y.world.Lies(first) == "man_lies" && y.world.Lies(far) == "man_lies");
    CHECK(y.world.LastFallen(Team::Enemy, {}, 8) == &y.Of(first) && !y.world.Answer(last, 1.0f) && y.Told(WorldEventKind::Named) == 1);        // whoever is getting up is not called again
    // Nobody can touch him while he gets up, and he is not dead of old age either.
    y.Poke(last); y.Step(CombatWorld::kAnswerTicks - 1);
    CHECK(y.Of(last).phase == Phase::Down && y.Of(last).health == 0 && y.Told(WorldEventKind::Raised) == 0 && y.blows.empty());
    y.Step(1);
    CHECK(y.Of(last).phase == Phase::Idle && y.Told(WorldEventKind::Raised) == 1 && std::fabs(y.Of(last).health - 0.4f * y.Of(last).def.maxHealth) < 1e-3f && y.Of(last).posture == 0);
    // Once: when he falls again he is dead, and he is not in the list of those who can be called.
    y.Step(5); y.Kill(last);
    CHECK(y.Of(last).phase == Phase::Dead && !y.world.Answer(last, 0.4f) && y.Told(WorldEventKind::Expired) == 0);        // he has not lain there this time
    // The one before him is the next.
    y.Read(monk); y.Step(91); CHECK(y.world.Lies(first) == "man_answers");
    // And also when the blow falls on the very tick on which he stands up again: then he does not lie there a second time for as long as somebody could have called him.
    {
        Yard y2; y2.Monk({-10, 0}); const FighterId man = y2.Man({3, 0}); y2.Step(); y2.Kill(man); CHECK(y2.world.Answer(man, 0.01f)); y2.Of(y2.hero).def.moves[0].active = 6; y2.Step(CombatWorld::kAnswerTicks - 4); y2.Poke(man); y2.Step(5);
        CHECK(y2.Told(WorldEventKind::Raised) == 1 && y2.Of(man).phase == Phase::Dead && !y2.blows.empty() && y2.world.Lies(man).empty()); if (y2.Of(man).phase != Phase::Dead) std::printf("  phase %d\n", static_cast<int>(y2.Of(man).phase));
    }
    // One reading calls one man, also when a blow holds the reader fast on that very tick.
    Yard z; const FighterId reader = z.Monk(), one = z.Man({3, 0}), two = z.Man({4, 0}); z.Step(); z.Kill(one); z.Kill(two); z.Read(reader); z.Step(91); CHECK(z.Told(WorldEventKind::Named) == 1);
    z.Of(reader).phaseTick = 0; z.Of(reader).phase = Phase::Active; z.Of(reader).hitstop = 6; z.Step(4); CHECK(z.Of(reader).phase == Phase::Active && z.Of(reader).phaseTick == 0 && z.Told(WorldEventKind::Named) == 1 && z.world.Lies(one) == "man_lies");
}

// Half his posture breaks him, two small blows do, one does not; and what he has taken before counts for nothing. While a drum is in his ears no blow does, but a broken posture does.
void WhatBreaksIt() {
    const auto read = [](int pokes, bool drum, float before = 0.0f) {
        Yard y; const FighterId monk = y.Monk(), man = y.Man({5, 0}); y.Of(monk).posture = before; y.Step(); y.Kill(man);
        y.Of(monk).def.postureRegenPerSecond = 0;
        y.Read(monk); y.Step(2);
        for (int i = 0; i < pokes; ++i) { y.Poke(monk); for (int t = 0; t < 10; ++t) { y.Of(monk).drummed = drum; y.Step(); } }
        for (int t = 0; t < 90; ++t) { y.Of(monk).drummed = drum; y.Step(); }
        return y.Told(WorldEventKind::Named) == 1;
    };
    CHECK(read(0, false) && read(1, false) && !read(2, false) && read(1, false, 50.0f));
    CHECK(read(2, true) && read(4, true) && !read(4, true, 105.0f));
    {   // What he has taken while he read the first time does not count when he reads the second, and a drum that has stopped carries nobody.
        Yard y; const FighterId monk = y.Monk(), one = y.Man({5, 0}), two = y.Man({5, 1}); y.Of(monk).def.postureRegenPerSecond = 0; y.Step(); y.Kill(one);
        const auto reads = [&](int pokes) { const int before = y.Told(WorldEventKind::Named); y.Read(monk); y.Step(2); for (int i = 0; i < pokes; ++i) { y.Poke(monk); y.Step(10); } y.Step(90); const bool named = y.Told(WorldEventKind::Named) > before; y.Step(60); return named; };
        CHECK(reads(1)); y.Kill(two); CHECK(reads(1));
        const FighterId three = y.Man({5, 2}); y.Step(); y.Kill(three); y.Of(monk).posture = 0; y.Read(monk); y.Step(2); y.Of(monk).drummed = true; y.Step(1); y.Poke(monk); y.Step(10); y.Poke(monk); y.Step(90); CHECK(y.world.Lies(three) == "man_lies" && y.Told(WorldEventKind::Named) == 2);
    }
    // The volley is made for him, and nothing helps against it but the drum.
    for (const bool drum : {false, true}) {
        Field s(Ground(), 1, General(100000)); s.enemies.push_back({s.world.Add(Monk5().fighter, Team::Enemy, {6, 0}, {-1, 0}), Monk5(), {}}); const FighterId monk = s.enemies.back().id;
        s.enemies.clear();                                                                // nobody thinks for him
        s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(24);
        s.world.Submit(monk, {CommandKind::Attack, {-1, 0}, "move_monk_muster"});
        for (int i = 0; i < 60; ++i) { s.world.FindMutable(monk)->drummed = drum; s.Go(); }
        CHECK((s.Of(monk).phase == Phase::Startup) == drum);
    }
    // So fast that he who gives the order the moment the clappers begin, and a third of a second late, is still in time: 50 ticks from the press to the balls.
    CHECK(List().startup >= 25 + 50 + 10);
}

// When he falls whoever lies there is dead, on the same step, and who was getting up too. Which of the two falls first on one and the same tick changes nothing.
void WhenHeFalls() {
    {
        Yard y; const FighterId monk = y.Monk(), lies = y.Man({3, 0}), rises = y.Man({4, 0}); y.Step(); y.Kill(lies); y.Step(3); y.Kill(rises);
        y.Read(monk); y.Step(100); CHECK(y.world.Lies(rises) == "man_answers" && y.world.Lies(lies) == "man_lies");
        y.Kill(monk);
        CHECK(y.Of(monk).phase == Phase::Dead && y.Of(lies).phase == Phase::Dead && y.Of(rises).phase == Phase::Dead && y.Told(WorldEventKind::Raised) == 0 && y.Told(WorldEventKind::Expired) == 2);
        for (const WorldEvent& e : y.told) if (e.kind == WorldEventKind::Expired) CHECK(e.who != monk);
    }
    {   // Who lies there by his own def dies as in the chapters before: his phase says so and no event does, with a monk or without.
        for (const bool monk : {true, false}) {
            Yard y; FighterDef def = Enemy(kSwarmer).fighter; def.downTicks = 50; if (monk) y.Monk(); const FighterId man = y.Man({3, 0}, def); y.Step(); y.Kill(man); CHECK(y.Of(man).phase == Phase::Down && y.Told(WorldEventKind::WentDown) == 1);
            y.Step(60); CHECK(y.Of(man).phase == Phase::Dead && y.Told(WorldEventKind::Expired) == 0);
        }
    }
    {   // With two of them it takes both.
        Yard y; const FighterId one = y.Monk(), two = y.Monk({0, 3}), man = y.Man({3, 0}); y.Step(); y.Kill(man); y.Kill(one); CHECK(y.world.Lies(man) == "man_lies"); y.Kill(two); CHECK(y.Of(man).phase == Phase::Dead);
    }
    for (const bool monkFirst : {false, true}) {
        Yard y; FighterId monk = kNoFighter, man = kNoFighter;
        if (monkFirst) { monk = y.Monk(); man = y.Man({3, 0}); } else { man = y.Man({3, 0}); monk = y.Monk(); }
        y.Step(); y.Of(monk).health = y.Of(man).health = 0; y.Step();
        CHECK(y.Of(monk).phase == Phase::Dead && y.Of(man).phase == Phase::Dead);
    }
    // Whoever has left the fight for good reads nothing.
    { Yard y; const FighterId monk = y.Monk(), man = y.Man({3, 0}); y.Step(); y.Of(monk).out = true; y.Step(); y.Kill(man); CHECK(y.Of(man).phase == Phase::Dead); }
}

// No shot, no brain and no second reward goes to somebody who lies there; but he counts as one who stands in the room until he is dead, so nobody comes in his place and no door opens. That
// is over at the latest when the monk falls (WhenHeFalls), so nobody has to wait for the dead at the end of a fight.
void WhatCountsHim() {
    {
        Field s(Ground(), 1, General(100000)); s.world.Add(Monk5().fighter, Team::Enemy, {4, 12}, {-1, 0});
        const FighterId man = s.world.Add(Enemy(kSwarmer).fighter, Team::Enemy, {5, 0}, {-1, 0}); s.Wait(2);
        s.world.FindMutable(man)->health = 0; s.Go(); CHECK(s.world.Lies(man) == "man_lies");
        s.Go(Orders(OrderKind::Volley, {1, 0})); s.Wait(70); CHECK(s.Told(WorldEventKind::OrderWasted) == 1 && s.world.Lies(man) == "man_lies");
        CHECK(Living(s) == 2);
        CHECK(ChooseTarget(s.world, s.player, s.player, {}, kNoFighter) != man);
    }
    // A boon pays for him once, however often he falls: he is worth no more because a monk is there.
    {
        RunContent content = Five().content;
        BoonDef heals; heals.id = "boon_heals"; heals.mods.push_back({ModStat::HealOnKill, 5, 1}); content.boons.push_back(heals);
        RunState run; run.boons = {"boon_heals"};
        BoonEffects boons(content, run);
        CombatWorld world;
        FighterDef hero; hero.id = "player"; hero.maxHealth = 100;
        MoveDef cut; cut.id = "cut"; cut.startup = 1; cut.active = 1; cut.recovery = 1; cut.range = 2.5f; cut.damage = 10; hero.moves.push_back(cut);
        const FighterId me = world.Add(hero, Team::Player, {}, {1, 0}), monk = world.Add(Monk5().fighter, Team::Enemy, {7, 0}, {-1, 0}), man = world.Add(Enemy(kSwarmer).fighter, Team::Enemy, {1.5f, 0}, {-1, 0});
        world.SetHooks(&boons); boons.EnterRoom(world, me); world.Step(true);
        world.FindMutable(me)->health = 50;
        const auto fell = [&] { world.FindMutable(man)->health = 1; world.Submit(me, {CommandKind::Attack, {1, 0}, "cut"}); for (int i = 0; i < 12; ++i) world.Step(true); };
        fell(); CHECK(world.Lies(man) == "man_lies" && world.Find(me)->health == 55);
        world.Submit(monk, {CommandKind::Attack, {-1, 0}, "move_monk_muster"});
        for (int i = 0; i < 150; ++i) world.Step(true);
        CHECK(world.Find(man)->phase == Phase::Idle);
        world.SetTransform(man, {1.5f, 0}, {-1, 0}); fell(); CHECK(world.Find(man)->phase == Phase::Dead && world.Find(me)->health == 55);
    }
}

// ---- The brain ----------------------------------------------------------------------------------------------------------------------------------

struct Temple : Field {
    FighterId monk = kNoFighter;
    std::vector<std::string> states;
    Temple(std::uint64_t seed, Vec2 at, const EnemyDef& def = Monk5()) : Field(Ground(), seed, General(1000000), -1) { enemies.push_back({world.Add(def.fighter, Team::Enemy, at, Vec2{} - at), def, {}}); monk = enemies.back().id; }
    void Pass(int ticks, const Command& hero = {}) {
        for (int i = 0; i < ticks; ++i) { Go(hero); const std::string& now = enemies[0].memory.mechanicState; if (states.empty() || states.back() != now) states.push_back(now); for (const WorldEvent& e : world.WorldEvents()) all.push_back(e); }
    }
    std::vector<WorldEvent> all;
    int Of2(WorldEventKind kind) const { return static_cast<int>(std::count_if(all.begin(), all.end(), [&](const WorldEvent& e) { return e.kind == kind; })); }
    bool Was(const char* state) const { return career::Has(states, state); }
    FighterId Post(Vec2 at) { FighterDef def = Enemy(kSwarmer).fighter; return world.Add(def, Team::Enemy, at, {-1, 0}); }
    void Fell(FighterId id) { world.FindMutable(id)->health = 0; Pass(1); }
};

void HeReadsWhenSomebodyLies() {
    int read = 0, raised = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Temple t(seed, {9, 0}); const FighterId man = t.Post({7, 2});
        t.Pass(60); CHECK(!t.Was("monk_muster"));                                         // nobody lies there, so he reads nothing
        t.Fell(man); t.Pass(29); CHECK(!t.Was("monk_muster"));                           // he looks round first
        t.Pass(271);
        read += t.Was("monk_muster"); raised += t.Of2(WorldEventKind::Raised) == 1 && t.Was("monk_named");
    }
    CHECK(read >= 18 && raised >= 18);
    // The one of chapter 4 stands in the same yard and does nothing of the kind.
    { Temple t(1, {9, 0}, Enemy4("enemy_monk")); const FighterId man = t.Post({7, 2}); t.Pass(60); t.Fell(man); t.Pass(300); CHECK(!t.Was("monk_muster") && t.all.empty()); }
    // Who stands at his chest keeps him from it. That is the answer to him without any order.
    int close = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Temple t(seed, {4, 0}); const FighterId man = t.Post({5, 3}); t.Fell(man);
        for (int i = 0; i < 300; ++i) { t.Pass(1); t.world.SetTransform(t.player, t.Of(t.monk).position + Vec2{-1.0f, 0}, {1, 0}); }
        close += t.Was("monk_muster");
    }
    CHECK(close <= 2);
    // He does not begin what he cannot bring to its end, and between two readings he fights.
    {
        Temple t(3, {9, 0}); const FighterId man = t.Post({7, 2}); t.world.FindMutable(man)->health = 0;
        t.world.FindMutable(t.monk)->def.moves.back().muster.lies = 100; t.Pass(100); CHECK(!t.Was("monk_muster"));
    }
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Temple t(seed, {9, 0}); std::vector<FighterId> men; for (int i = 0; i < 4; ++i) men.push_back(t.Post({7, 2.0f + static_cast<float>(i)}));
        t.Pass(10); for (const FighterId id : men) t.world.FindMutable(id)->health = 0;
        std::vector<Tick> named;
        for (int i = 0; i < 700; ++i) { t.Pass(1); for (const WorldEvent& e : t.world.WorldEvents()) if (e.kind == WorldEventKind::Named) named.push_back(t.world.Now()); }
        CHECK(!named.empty() && named.size() <= 2);
        if (named.size() == 2) CHECK(named[1] - named[0] >= 240);
    }
}

// The conditions one by one. He cannot walk and the player is far away, so nothing else keeps him from it.
void WhenHeDoesNot() {
    struct Quiet : Temple {
        FighterId man;
        Quiet() : Temple(4, {9, 0}) { world.FindMutable(monk)->def.moveSpeed = 0; world.SetTransform(player, {-15, 0}, {1, 0}); man = Post({7, 2}); Pass(5); Fell(man); }
        bool Reads() { return enemies[0].memory.mechanicState == "monk_muster"; }
    };
    // In time: from the beginning of the reading to the name it takes him ninety ticks, and a quarter of a second must be left. One tick later he lets it be.
    for (const auto& [after, reads] : {std::pair{185, true}, std::pair{193, true}, std::pair{200, false}, std::pair{250, false}}) { Quiet t; t.enemies[0].memory.beat.every = t.Of(t.man).fellOn + after; t.Pass(299 - 5); CHECK(t.Was("monk_muster") == reads && (t.Of2(WorldEventKind::Named) == 1) == reads); }
    {   // While the drum calls him to strike he does not take the list out, and as soon as that is over he does.
        Quiet t; const Tick until = t.world.Now() + 120; bool early = false; for (int i = 0; i < 115; ++i) { t.tokens.Call(t.monk, until); t.Pass(1); early |= t.Reads(); } CHECK(!early); t.tokens.Call(t.monk, 0); t.Pass(20); CHECK(t.Was("monk_muster"));
    }
    {   // Nor where a pot is about to go off.
        Quiet t; HazardDef pot; pot.from = t.Of(t.monk).position; pot.radius = 1; pot.warn = 100; pot.active = 1; pot.harms = Harms::Enemies; t.world.AddHazard(pot); t.Pass(99); CHECK(!t.Was("monk_muster")); t.Pass(20); CHECK(t.Was("monk_muster"));
    }
    {   // Nor with the player at his chest, on any tick on which he is free.
        Quiet t; bool read = false; for (int i = 0; i < 150; ++i) { t.world.SetTransform(t.player, t.Of(t.monk).position + Vec2{-1, 0}, {1, 0}); t.Pass(1); read |= t.Reads(); } CHECK(!read);
    }
    // The drum that is in his ears, with his own brain: a blow that would break the reading does not.
    for (const bool drum : {false, true}) {
        Quiet t; while (!t.Reads()) t.Pass(1); t.Pass(30);
        const auto on = [&](int ticks) { for (int i = 0; i < ticks; ++i) { if (drum) t.tokens.Drum(t.world.Now() + 10, 99, t.Of(t.monk).position, 5); t.Pass(1); } };
        on(2); HazardDef blow; blow.from = t.Of(t.monk).position; blow.radius = 0.6f; blow.active = 1; blow.damage = 1; blow.postureDamage = 25; blow.cause = "blow"; t.world.AddHazard(blow); on(80); CHECK((t.Of2(WorldEventKind::Named) == 1) == drum);
    }
}

}  // namespace

int main() {
    HeLiesThere();
    HisNameIsRead();
    WhatBreaksIt();
    WhenHeFalls();
    WhatCountsHim();
    HeReadsWhenSomebodyLies();
    WhenHeDoesNot();
    return Report("muster");
}
