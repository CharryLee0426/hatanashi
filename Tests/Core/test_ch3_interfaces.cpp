// The rules that were made for chapter 3 before anybody fills them (ARCHITECTURE.md 12.2, 12.3): the longer parry window from chapter 3 on, a
// window for this one guard, a swing with an arc of its own, a shot that flies back, sitting down, hiding, a member of a boss who leaves, a last
// chapter without a promotion, a sign over a door, and what a bell and a settle read.
#include "Room.h"
#include "Chapter3.h"
using namespace room;

namespace {

Command Do(CommandKind kind, Vec2 direction, const std::string& move = {}) { Command c; c.kind = kind; c.direction = direction; c.moveId = move; return c; }
JsonValue& In3(JsonValue& json, const std::string& key) { for (auto& [name, value] : json.object) if (name == key) return value; return json.object.emplace_back(key, JsonValue{}).second; }
void Refused(const Result& r, const std::string& words) {
    const bool good = !r.ok && r.error.find(words) != std::string::npos;
    CHECK(good);
    if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
}
FighterDef Striker(int startup = 40) {
    FighterDef def;
    def.id = "enemy_test";
    def.maxHealth = 200.0f;
    def.maxPosture = 1000.0f;
    def.postureRegenPerSecond = 0.0f;
    MoveDef cut;
    cut.id = "move_test_cut";
    cut.startup = startup;
    cut.active = 3;
    cut.recovery = 40;
    cut.range = 2.0f;
    cut.arcDegrees = 80.0f;
    cut.damage = 10.0f;
    cut.postureDamage = 18.0f;
    def.moves.push_back(cut);
    return def;
}

// What the boons of the samurai will do through the hooks, each in its plainest form.
struct Hooks : CombatHooks {
    int asked = 0;
    Tick window = 0;                                                 // above 0: what a guard gets instead of its own
    float arc = 0.0f, turn = 0.0f;                                   // above 0: of every swing; the share with which a parried shot goes back
    ProjectileId turned = 0;
    int shots = 0;                                                   // contacts that a shot has made
    void OnGuard(CombatWorld&, const Fighter& self, Tick& open) override { ++asked; CHECK(self.phase == Phase::Guard && open == self.def.parryWindow); if (window) open = window; }
    void OnStart(CombatWorld&, const Fighter& self, Action& action) override { if (self.team == Team::Player) action.arcDegrees = arc; }
    void OnContact(CombatWorld&, Contact&) override {}
    void AfterStep(CombatWorld& world, const std::vector<Contact>& contacts) override {
        for (const Contact& c : contacts) {
            shots += c.shot >= 0;
            if (turn > 0.0f && c.shot >= 0 && c.outcome == HitOutcome::Parried) turned = world.TurnShot(c.shot, c.target, turn);
        }
    }
};

// ---- The window ------------------------------------------------------------------------------------------------------------------------

// He raises his guard so many ticks before the blow lands.
HitOutcome Guarded(const FighterDef& hero, Tick before, Hooks* hooks = nullptr) {
    CombatWorld world;
    world.SetHooks(hooks);
    const FighterId me = world.Add(hero, Team::Player, {1.5f, 0}, {-1, 0}), foe = world.Add(Striker(), Team::Enemy, {}, {1, 0});
    world.Submit(foe, Do(CommandKind::Attack, {1, 0}, "move_test_cut"));
    for (Tick tick = 0; tick < 80; ++tick) {
        if (tick == 40 - before) world.Submit(me, Do(CommandKind::Guard, {-1, 0}));
        world.Step(true);
        for (const CombatEvent& e : world.Events()) if (e.target == me) return e.outcome;
    }
    return HitOutcome::Killed;                                       // nothing came
}
int WindowOf(const FighterDef& hero, Hooks* hooks = nullptr) { int ticks = 0; for (Tick before = 0; before <= 30; ++before) ticks += Guarded(hero, before, hooks) == HitOutcome::Parried; return ticks; }

void LaterWindow() {
    const RunContent& content = Three().content;
    CHECK(content.chapters.size() >= 3 && ReachedChapter(content, "ch3", "ch3") && !ReachedChapter(content, "ch2", "ch3") && !ReachedChapter(content, "ch1", "ch3") && ReachedChapter(content, "ch3", "ch2"));
    CHECK(ReachedChapter(content, "ch1", "") && ReachedChapter(content, "", "") && !ReachedChapter(content, "", "ch1") && !ReachedChapter(content, "ch3", "ch9") && !ReachedChapter(content, "ch9", "ch1"));
    CHECK(!ReachedChapter(Both(), "ch2", "ch3"));                     // as long as chapter 3 is not there

    // DESIGN.md 2.4: 11 ticks from chapter 3 on, for whoever comes back to chapters 1 and 2 still 9.
    for (const Rank rank : {Rank::Samurai, Rank::Hatamoto}) {
        const KitDef& kit = *KitFor(Data().kits, rank);
        CHECK(kit.parryWindow == 9 && kit.later.fromChapterId == "ch3" && kit.later.parryWindow == 11);
        CHECK(HeroIn(content, "ch1", rank).parryWindow == 9 && HeroIn(content, "ch2", rank).parryWindow == 9 && HeroIn(content, "ch3", rank).parryWindow == 11 && ApplyKit(Data().player, kit).parryWindow == 9);
        CHECK(WindowOf(HeroIn(content, "ch2", rank)) == 9 && WindowOf(HeroIn(content, "ch3", rank)) == 11);
    }
    for (const Rank rank : {Rank::Peasant, Rank::Ashigaru}) CHECK(Kit(rank).later.fromChapterId.empty() && ApplyKit(Data().player, Kit(rank), true).parryWindow == 0);
    // DESIGN.md 2.1: the hatamoto fights as the samurai does, with ten more health. His own kit begins with chapter 4, where the banner comes with it.
    const KitDef& kept = *KitFor(Data().kits, Rank::Hatamoto);
    CHECK(kept.rank == Rank::Hatamoto && KitHealth(Kit(Rank::Samurai), Rank::Samurai) == 120.0f && KitHealth(kept, Rank::Hatamoto) == 130.0f && KitHealth(kept, Rank::Taisho) == 140.0f && KitHealth(*KitFor(Data().kits, Rank::Peasant), Rank::Peasant) == 0.0f);
    const FighterDef samurai = HeroIn(content, "ch3", Rank::Samurai), hatamoto = HeroIn(content, "ch3", Rank::Hatamoto);
    CHECK(samurai.maxHealth == 120.0f && hatamoto.maxHealth == 130.0f && hatamoto.moves.size() == samurai.moves.size() && hatamoto.parryMove == samurai.parryMove && hatamoto.canBrace && ApplyKit(Data().player, kept).maxHealth == 130.0f && !hatamoto.canPlant);
    const auto higher = [](const std::string& text, std::size_t rank = 2) {
        std::vector<KitDef> out;
        JsonValue json = Parse(ReadData("combat/player_moves.json"));
        In3(json, "kits").array.pop_back();                                              // three kits, and the last of them speaks for the ranks above it
        In3(json, "kits").array.at(rank).object.push_back({"higher", Parse(text)});
        return LoadKits(json, Data().player, out);
    };
    CHECK(higher(R"([{"rank":"hatamoto","maxHealth":130},{"rank":"taisho","maxHealth":140}])").ok);
    Refused(higher("[]"), "kits[2].higher: must be a non-empty array");
    Refused(higher("[3]"), "kits[2].higher[0]: must be an object");
    Refused(higher(R"([{"rank":"ronin","maxHealth":130}])"), "kits[2].higher[0].rank: must be peasant");
    Refused(higher(R"([{"rank":"samurai","maxHealth":130}])"), "must be above the rank of the kit, and go up");
    Refused(higher(R"([{"rank":"taisho","maxHealth":140},{"rank":"hatamoto","maxHealth":130}])"), "kits[2].higher[1].rank: must be above the rank of the kit, and go up");
    Refused(higher(R"([{"rank":"hatamoto"}])"), "kits[2].higher[0].maxHealth: is all that a higher rank gives");
    Refused(higher(R"([{"rank":"hatamoto","maxHealth":130,"canPlant":true}])"), "kits[2].higher[0].canPlant: is not known here");
    Refused(higher(R"([{"rank":"samurai","maxHealth":130}])", 1), "kits[2].rank: the kit before says already what this rank gives");

    // What a typing mistake there is answered with.
    const auto kits = [](const std::string& later, std::size_t rank = 2) {
        std::vector<KitDef> out;
        JsonValue json = Parse(ReadData("combat/player_moves.json"));
        In3(In3(json, "kits").array.at(rank), "later") = Parse(later);
        return LoadKits(json, Data().player, out);
    };
    CHECK(kits(R"({"fromChapterId":"ch3","parryWindow":11})").ok);
    Refused(kits(R"({"fromChapterId":"ch3","parryWindow":9})"), "later.parryWindow: must be longer than that of the chapters before");
    Refused(kits(R"({"fromChapterId":"ch3","parryWindow":11})", 1), "later.parryWindow: belongs to a rank that has learned to parry");
    Refused(kits(R"({"fromChapterId":"ch3","parryWindo":11})"), "later.parryWindo");
    Refused(kits(R"({"parryWindow":11})"), "later.fromChapterId");
    Refused(kits("3"), "later");
}

void WindowOfThisGuard() {
    const FighterDef hero = HeroIn(Three().content, "ch3", Rank::Samurai);
    for (const Tick window : {6, 11, 15}) { Hooks hooks; hooks.window = window; CHECK(WindowOf(hero, &hooks) == window && hooks.asked > 0); }
    {   // Shorter than nothing is nothing: he blocks.
        Hooks hooks;
        hooks.window = -3;
        CHECK(WindowOf(hero, &hooks) == 0 && Guarded(hero, 5, &hooks) == HitOutcome::Blocked);
    }
    {   // Who has never learned it is not asked, and neither is a guard that comes too soon after the last one.
        Hooks hooks;
        CHECK(WindowOf(HeroOf(Rank::Ashigaru), &hooks) == 0 && hooks.asked == 0);
        CombatWorld world;
        world.SetHooks(&hooks);
        hooks.window = 15;
        const FighterId me = world.Add(hero, Team::Player, {}, {1, 0});
        world.Submit(me, Do(CommandKind::Guard, {1, 0}));
        world.Step(true);
        CHECK(hooks.asked == 1 && world.Find(me)->parryTicks == 15 && world.Find(me)->def.parryWindow == 11);
        world.Submit(me, Do(CommandKind::ReleaseGuard, {}));
        int up = 1;                                                  // a tap gives the whole window, of this length and not of the usual one
        for (; up < 100 && world.Find(me)->phase == Phase::Guard; ++up) world.Step(true);
        CHECK(up == 16);
        world.Submit(me, Do(CommandKind::Guard, {1, 0}));
        for (int i = 0; i < 3; ++i) world.Step(true);
        CHECK(world.Find(me)->phase == Phase::Guard && hooks.asked == 1 && world.Find(me)->phaseTick >= world.Find(me)->parryTicks);
        world.SetHooks(nullptr);
    }
}

// ---- A swing with an arc of its own ----------------------------------------------------------------------------------------------------

void WiderSwing() {
    const std::string heavy = Kit(Rank::Samurai).heavy;              // 130 degrees
    const auto met = [&](float arc, float degrees) {
        Hooks hooks;
        hooks.arc = arc;
        CombatWorld world;
        world.SetHooks(&hooks);
        const FighterId me = world.Add(HeroOf(Rank::Samurai), Team::Player, {}, {1, 0});
        const float turn = degrees * 3.14159265f / 180.0f;
        const FighterId foe = world.Add(Striker(), Team::Enemy, Vec2{std::cos(turn), std::sin(turn)} * 1.9f, {-1, 0});
        PropDef keg;                                                 // things are swept with the same arc
        keg.kind = PropKind::Rack;
        keg.at = Vec2{std::cos(turn), -std::sin(turn)} * 1.9f;
        keg.radius = 0.3f;
        keg.posture = 1000.0f;
        const PropId rack = world.AddProp(keg);
        world.Submit(me, Do(CommandKind::Attack, {1, 0}, heavy));
        for (int i = 0; i < 40; ++i) world.Step(false);
        const bool struck = world.Find(foe)->health < world.Find(foe)->def.maxHealth, swept = world.FindProp(rack)->worn > 0.0f;
        CHECK(struck == swept);
        world.SetHooks(nullptr);
        return struck;
    };
    CHECK(met(0.0f, 60.0f) && !met(0.0f, 95.0f) && met(220.0f, 95.0f) && !met(220.0f, 130.0f) && !met(60.0f, 60.0f) && met(360.0f, 179.0f));
}

// ---- A shot that goes back -------------------------------------------------------------------------------------------------------------

void ShotsGoBack() {
    const auto shoot = [](float share, bool ball, bool parries) {
        struct Out { float lost = 0; int turned = 0; bool killedBy = false; std::string move; } out;
        Hooks hooks;
        hooks.turn = share;
        CombatWorld world;
        world.SetHooks(&hooks);
        FighterDef archer = Enemy(kArcher).fighter;
        archer.moves[0].blockOnly = ball;
        archer.postureRegenPerSecond = 0.0f;
        archer.maxPosture = 1000.0f;
        const FighterId me = world.Add(HeroIn(Three().content, "ch3", Rank::Samurai), Team::Player, {}, {1, 0}), foe = world.Add(archer, Team::Enemy, {8, 0}, {-1, 0});
        const std::string shot = archer.moves[0].id;
        world.Submit(foe, Do(CommandKind::Attack, {-1, 0}, shot));
        for (int tick = 0; tick < 400; ++tick) {
            for (const Projectile& p : world.Projectiles()) if (parries && p.owner == foe && Length(p.position) < 2.0f && world.Find(me)->phase == Phase::Idle) world.Submit(me, Do(CommandKind::Guard, {1, 0}));
            world.Step(false);
            for (const CombatEvent& e : world.Events()) if (e.target == foe && e.damage > 0.0f) { out.lost += e.damage; out.killedBy = e.attacker == me; out.move = e.moveId; }
        }
        CHECK(hooks.shots >= 1);
        out.turned = hooks.turned > 0;
        world.SetHooks(nullptr);
        CHECK(out.move.empty() || out.move == shot);
        return out;
    };
    const float whole = Enemy(kArcher).fighter.moves[0].damage;
    CHECK(whole > 0.0f && Enemy(kArcher).fighter.moves[0].projectileSpeed > 0.0f);
    const auto back = shoot(0.6f, false, true);
    CHECK(back.turned == 1 && std::fabs(back.lost - whole * 0.6f) < 1e-3f && back.killedBy);
    CHECK(shoot(0.0f, false, true).lost == 0.0f && shoot(0.6f, false, false).lost == 0.0f);          // no boon; not parried
    const auto ball = shoot(0.6f, true, true);
    CHECK(ball.turned == 0 && ball.lost == 0.0f);                                                    // DESIGN.md 2.8: a ball does not count

    CombatWorld world;                                                                                // a number that names no shot
    const FighterId me = world.Add(HeroOf(Rank::Samurai), Team::Player, {}, {1, 0});
    CHECK(world.TurnShot(0, me, 0.6f) == 0 && world.TurnShot(77, me, 0.6f) == 0 && world.TurnShot(1, 99, 0.6f) == 0);
}

// ---- Sitting down, hiding --------------------------------------------------------------------------------------------------------------

void SittingDown() {
    CombatWorld world;
    const FighterId me = world.Add(HeroOf(Rank::Samurai), Team::Player, {}, {1, 0});
    FighterDef old = Striker(20);
    old.downTicks = 240;
    const FighterId foe = world.Add(old, Team::Enemy, {1.5f, 0}, {-1, 0}), other = world.Add(old, Team::Enemy, {-6, 0}, {1, 0});
    world.FindMutable(foe)->undying = true;
    world.Submit(foe, Do(CommandKind::Attack, {-1, 0}, "move_test_cut"));
    for (int i = 0; i < 10; ++i) world.Step(false);
    CHECK(world.Find(foe)->phase == Phase::Startup);
    CHECK(world.SitDown(foe) && !world.SitDown(foe));
    for (int i = 0; i < 60; ++i) { world.Submit(foe, Do(CommandKind::Attack, {-1, 0}, "move_test_cut")); world.Step(false); }
    const Fighter& sits = *world.Find(foe);
    CHECK(sits.out && sits.health > 0.0f && sits.phase != Phase::Dead && !sits.undying && !InFight(sits) && world.Find(me)->health == world.Find(me)->def.maxHealth);
    CHECK(ChooseTarget(world, me, kNoFighter, {}) == other || InFight(*world.Find(other)));
    world.Submit(me, Do(CommandKind::Attack, {1, 0}, Kit(Rank::Samurai).heavy));                     // and nobody strikes him any more
    const float health = sits.health;
    for (int i = 0; i < 60; ++i) world.Step(false);
    CHECK(world.Find(foe)->health == health);

    // Somebody who lies on the ground sits up with a spark of life; the dead stay dead.
    world.FindMutable(other)->undying = true;
    world.Inflict(me, other, 1000.0f, 0.0f, "test");
    world.Step(false);
    CHECK(world.Find(other)->phase == Phase::Down && world.SitDown(other) && world.Find(other)->health >= 1.0f && world.Find(other)->phase == Phase::Idle);
    for (int i = 0; i < 300; ++i) world.Step(false);
    CHECK(world.Find(other)->out && world.Find(other)->phase == Phase::Idle);
    const FighterId third = world.Add(Striker(), Team::Enemy, {5, 5}, {1, 0});
    world.Inflict(me, third, 1000.0f, 0.0f, "test");
    CHECK(world.Find(third)->phase == Phase::Dead && !world.SitDown(third) && !world.SitDown(99));

    // Whom he held is free.
    CombatWorld held;
    const FighterId hero = held.Add(HeroOf(Rank::Samurai, 500.0f), Team::Player, {}, {1, 0});
    const EnemyDef& grappler = Enemy3("enemy_grappler");
    const FighterId hook = held.Add(grappler.fighter, Team::Enemy, {2, 0}, {-1, 0});
    held.Submit(hook, Do(CommandKind::Attack, {-1, 0}, "move_grappler_hook"));
    for (int i = 0; i < 80 && held.Find(hero)->phase != Phase::Held; ++i) held.Step(false);
    CHECK(held.Find(hero)->phase == Phase::Held && held.SitDown(hook));
    for (int i = 0; i < 3; ++i) held.Step(false);
    CHECK(held.Find(hero)->phase != Phase::Held);
}
void Hiding() {
    CombatWorld world;
    const FighterId me = world.Add(HeroOf(Rank::Samurai), Team::Player, {}, {1, 0}), foe = world.Add(Striker(), Team::Enemy, {1.5f, 0}, {-1, 0});
    CHECK(!world.Find(foe)->unseen);
    world.FindMutable(foe)->unseen = true;
    world.Submit(me, Do(CommandKind::Attack, {1, 0}, Kit(Rank::Samurai).light));
    for (int i = 0; i < 30; ++i) world.Step(false);
    CHECK(world.Find(foe)->health < world.Find(foe)->def.maxHealth && world.Find(foe)->unseen);       // it is the business of his brain when he comes out
}

// ---- Two who are one boss --------------------------------------------------------------------------------------------------------------

void OneLeaves() {
    const BossDef& def = Three().twins;
    CHECK(def.members.size() == 2 && def.members[1].leavesIn == 3 && def.members[1].leaveState == "nozomi_falls" && def.members[0].leavesIn == 0 && def.displayName == def.members[1].displayName);
    CombatWorld world;
    Rng rng(4);
    const FighterId me = world.Add(HeroOf(Rank::Samurai, 100000.0f), Team::Player, {-6, 0}, {1, 0});
    const std::vector<FighterId> ids = AddBoss(world, def, {4, 0}, {-1, 0});
    std::vector<BrainMemory> minds(2);
    const auto step = [&] { for (std::size_t i = 0; i < 2; ++i) world.Submit(ids[i], ThinkBoss(def, minds[i], world, ids[i], me, rng)); world.Step(true); };
    for (int i = 0; i < 30; ++i) step();
    CHECK(BossName(def, world) == def.displayName && BossBody(def, world)->id == ids[0]);
    world.Inflict(me, ids[0], def.fighter.maxHealth * 0.5f, 0.0f, "test");
    for (int i = 0; i < 30; ++i) step();
    CHECK(minds[1].bossPhase == 1 && !world.Find(ids[1])->out && BossName(def, world) == def.displayName);
    world.Inflict(me, ids[1], def.fighter.maxHealth * 0.25f, 0.0f, "test");
    // The blow that ends the phase is on her, and everybody stands still while the two talk: whoever is still held by it would not fall before they are done.
    world.FindMutable(ids[1])->hitstop = world.FindMutable(ids[1])->pushTicks = 9;
    for (std::size_t i = 0; i < 2; ++i) world.Submit(ids[i], ThinkBoss(def, minds[i], world, ids[i], me, rng));
    CHECK(world.Find(ids[1])->out && world.Find(ids[1])->hitstop == 0 && world.Find(ids[1])->pushTicks == 0);
    int killed = 0;
    for (int i = 0; i < 200; ++i) { step(); for (const CombatEvent& e : world.Events()) killed += e.outcome == HitOutcome::Killed; }
    CHECK(minds[0].bossPhase == 2 && world.Find(ids[1])->out && world.Find(ids[1])->phase == Phase::Dead && minds[1].mechanicState == "nozomi_falls" && killed == 0);
    CHECK(BossName(def, world).empty() && BossBody(def, world) && BossBody(def, world)->id == ids[0] && !world.Find(ids[0])->out);
    // The other one goes on with the whole bar, and what the one who has left would still suffer counts no more.
    const float left = world.Find(ids[0])->health;
    world.Inflict(me, ids[1], 50.0f, 0.0f, "test");
    for (int i = 0; i < 3; ++i) step();
    CHECK(world.Find(ids[0])->health == left && left > 0.0f);
    world.Inflict(me, ids[0], 1000.0f, 0.0f, "test");
    for (int i = 0; i < 5; ++i) { step(); for (const CombatEvent& e : world.Events()) killed += e.outcome == HitOutcome::Killed; }
    CHECK(killed == 1 && world.Find(ids[0])->phase == Phase::Dead && !BossBody(def, world) && BossName(def, world).empty() && minds[1].mechanicState == "nozomi_falls");

    CHECK(BossName(Data().gonzo, CombatWorld()).empty());
    CombatWorld alone;
    AddBoss(alone, Data().gonzo, {}, {1, 0});
    CHECK(BossName(Data().gonzo, alone) == Data().gonzo.displayName);

    const auto load = [](const std::string& saku, const std::string& nozomi) {
        const std::string text = R"({"id":"boss_x","displayName":"望","title":"双月","counterHint":"弹","maxHealth":660,"maxPosture":260,"moves":[{"id":"move_twin_cut","role":"strike","startup":40,"active":4,"recovery":50,"range":2.1,"arcDegrees":90,"damage":10,"postureDamage":18},{"id":"move_twin_fill","role":"special","startup":34,"active":5,"recovery":44,"range":1.2,"arcDegrees":60,"damage":16,"postureDamage":28}],
            "members":[{"id":"boss_a","displayName":"朔","beside":[0,1])" + saku + R"(},{"id":"boss_b","displayName":"望","beside":[0,-1])" + nozomi + R"(}],"phases":[{"healthBelow":1,"mechanic":"twin_even","moves":["move_twin_cut","move_twin_fill"]},{"healthBelow":0.3,"mechanic":"twin_even","moves":["move_twin_cut","move_twin_fill"]}]})";
        BossDef out;
        return LoadBoss(Parse(text), out);
    };
    const std::string goes = R"(,"leavesIn":2,"leaveState":"falls")";
    CHECK(load("", goes).ok && load("", "").ok);
    Refused(load(goes, goes), "one of them must stay to the end");
    Refused(load("", R"(,"leavesIn":3,"leaveState":"falls")"), "leavesIn: there are only 2 phases");
    Refused(load("", R"(,"leavesIn":1,"leaveState":"falls")"), "leavesIn: must be the number of a phase after the first");
    Refused(load("", R"(,"leavesIn":2)"), "leaveState: goes with leavesIn");
    Refused(load("", R"(,"leaveState":"falls")"), "leaveState: goes with leavesIn");
}

// ---- The run ---------------------------------------------------------------------------------------------------------------------------

void LastChapterAndSigns() {
    const auto load = [](const auto& change, RunContent& out) {
        JsonValue json = Placeholder3("run/chapter3.json");
        change(In3(json, "chapters").array.at(0));
        return LoadThree(Three().catalog, json, out);
    };
    // Nothing above him: he keeps the rank that he has, and no door promises another.
    RunContent last;
    CHECK(load([](JsonValue& chapter) { std::erase_if(chapter.object, [](const auto& member) { return member.first == "promotesTo"; }); }, last).ok);
    CHECK(last.chapters.at(2).promotesTo == Rank::Samurai && Three().content.chapters.at(2).promotesTo == Rank::Hatamoto);
    for (const RunContent* content : {const_cast<const RunContent*>(&last), &Three().content}) {
        Profile profile = Samurai();
        RunDirector director(*content, profile);
        director.SetBaseHealth(120.0f);
        CHECK(director.Begin("ch3", 3).ok);
        for (int i = 0; i < content->chapters[2].roomsBeforeBoss; ++i) CHECK(director.Enter(director.Doors().front().roomId).ok);
        const std::vector<RoomChoice> doors = director.Doors();
        const auto boss = std::find_if(doors.begin(), doors.end(), [](const RoomChoice& door) { return door.kind == RoomKind::Boss; });
        CHECK(boss != doors.end());
        if (boss == doors.end()) return;
        CHECK((boss->rewardPreview.find("旗本") != std::string::npos) == (content != &last));
        CHECK(director.Enter(boss->roomId).ok);
        director.DefeatBoss();
        CHECK(profile.rank == (content == &last ? Rank::Samurai : Rank::Hatamoto) && profile.HasFlag("flag_ch3_cleared"));
    }
    RunContent bad;
    Refused(load([](JsonValue& chapter) { In3(chapter, "promotesTo").string = "daimyo"; }, bad), "promotesTo");
    Refused(load([](JsonValue& chapter) { JsonValue empty; empty.kind = JsonValue::Kind::String; In3(In3(chapter, "rooms").array.at(0), "sign") = empty; }, bad), "sign");
}

// ---- Encounters ------------------------------------------------------------------------------------------------------------------------

void BellAndSettle() {
    const auto read = [](const std::string& text, EncounterDef& out) { return LoadEncounter(Parse(text), out); };
    EncounterDef bell, settle;
    CHECK(read(R"({"kind":"bell","ticks":720,"budget":4,"runner":"enemy_ashigaru_swarmer"})", bell).ok && bell.runner == kSwarmer && bell.ticks == 720 && bell.budget == 4);
    CHECK(read(R"({"kind":"bell","ticks":720,"budget":4})", bell).ok && bell.runner.empty());
    CHECK(read(R"({"kind":"settle"})", settle).ok);                  // the numbers of DESIGN.md, section 6
    CHECK(settle.need == 6 && settle.atOnce == 3 && settle.ticks == 240 && settle.radius == 1.5f && settle.pace == 0.85f && settle.steps == 37 && settle.calm == 3);
    CHECK(read(R"({"kind":"settle","need":4,"atOnce":2,"ticks":200,"radius":2,"pace":0.5,"steps":12,"calm":2})", settle).ok && settle.need == 4 && settle.atOnce == 2 && settle.ticks == 200 && settle.radius == 2.0f && settle.pace == 0.5f && settle.steps == 12 && settle.calm == 2);
    // What is said when the bell rings, when one sits down and when the ground gives way; and a bell that was never rung is remembered.
    std::vector<LineDef> lines;
    CHECK(LoadLines(Parse(R"({"lines":[{"id":"line_a","speaker":"左吉","text":"响了。","scene":"encounter_bell"},{"id":"line_b","speaker":"旧兵","text":"坐会儿。","scene":"encounter_settled","repeatable":true},
        {"id":"line_c","speaker":"左吉","text":"三十七。","scene":"encounter_opened"}]})"), lines).ok);
    const Profile profile = Samurai();
    const std::pair<const char*, const char*> scenes[] = {{"encounter_bell", "line_a"}, {"encounter_settled", "line_b"}, {"encounter_opened", "line_c"}};
    for (const auto& [scene, id] : scenes) { const auto told = SelectScene(lines, profile, {}, scene); CHECK(told.size() == 1 && told[0]->id == id); }
    CHECK(RoomIn(Three().content, 2, "room_ch3_ledger_outer").encounter.wellFlag == "flag_ch3_bell_silent");
    EncounterDef out;
    Refused(read(R"({"kind":"bell","ticks":720,"budget":4,"runner":"boss_gonzo"})", out), "runner: must name an enemy_");
    Refused(read(R"({"kind":"seize","ticks":90,"radius":2,"runner":"enemy_archer"})", out), "runner: means nothing to a seize");
    Refused(read(R"({"kind":"bell","ticks":720,"budget":4,"steps":37})", out), "steps: means nothing to a bell");
    Refused(read(R"({"kind":"settle","pace":1.5})", out), "pace: must be a share");
    Refused(read(R"({"kind":"settle","need":0})", out), "need: must be above 0");
    Refused(read(R"({"kind":"settle","atOnce":7})", out), "atOnce: must not be more than 6");
    Refused(read(R"({"kind":"settle","budget":4})", out), "budget: means nothing to a settle");

    CHECK(!ReplacesPlan(EncounterKind::None) && !ReplacesPlan(EncounterKind::Bell) && !ReplacesPlan(EncounterKind::Seize) && ReplacesPlan(EncounterKind::StandGuard) && ReplacesPlan(EncounterKind::Warn) && ReplacesPlan(EncounterKind::Settle));
    EncounterDirector director;
    director.Start(settle, {{"pace", 0, {}, {1, 0}, 1.0f}, {"stake", 0, {3, 0}, {1, 0}, 1.0f}, {"stake", 1, {5, 0}, {1, 0}, 1.0f}}, {kSwarmer, kSwarmer}, Three().catalog.threatCosts, 5);
    CombatWorld world;
    const FighterId man = world.Add(Enemy(kSwarmer).fighter, Team::Enemy, {}, {1, 0});
    CHECK(director.PointOf(man) == -1 && director.PointOf(kNoFighter) == -1);
    director.Joined(world, man, 2);
    CHECK(director.PointOf(man) == 2 && director.PointOf(man + 1) == -1);
    const std::vector<EncounterEvent> events = director.Step(world, 0);
    CHECK(director.State().running || events.empty());               // until W2 fills it, the room is an ordinary fight
}

// Every room that has one, as the run gives it to the engine.
void RoomsThatAskForMore() {
    const RoomDef &outer = RoomIn(Three().content, 2, "room_ch3_ledger_outer"), &mound = RoomIn(Three().content, 2, "room_ch3_nameless_mound");
    CHECK(outer.encounter.kind == EncounterKind::Bell && mound.encounter.kind == EncounterKind::Settle && mound.kind == RoomKind::Hidden);
    CHECK(mound.sign == "三十七步" && mound.name == "无名冢" && outer.sign.empty());
    for (const auto& group : mound.groups) CHECK(static_cast<int>(group.size()) == mound.encounter.need);           // one for each stake
}

}  // namespace

int main() {
    LaterWindow();
    WindowOfThisGuard();
    WiderSwing();
    ShotsGoBack();
    SittingDown();
    Hiding();
    OneLeaves();
    LastChapterAndSigns();
    BellAndSettle();
    RoomsThatAskForMore();
    return Report("ch3_interfaces");
}
