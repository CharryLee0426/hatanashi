// The parts of the interface for chapter 2 that already do something: things and dangerous ground that can be put down and listed,
// shelter in a lane, harm between two steps, a slower move, changing sides, who counts as an enemy, beats, the rhythm of gunners, attack
// tokens, encounters that can be read, the ground of a group, the run log and data in many files.
#include "Room.h"
#include "Hata/RunLog.h"
#include "../../Source/HataCore/Private/AiShared.h"
using namespace room;

namespace {

void ThingsAndGround() {
    CombatWorld world;
    const FighterId hero = world.Add(HeroOf(Rank::Peasant), Team::Player, {}, {1, 0});
    PropDef bundle;
    bundle.at = {2.0f, 0.0f};
    bundle.hits = 3;
    bundle.tag = "bundle";
    PropDef rack = bundle;
    rack.kind = PropKind::Rack;
    rack.posture = 40.0f;
    HazardDef lane;
    lane.lane = true;
    lane.from = {0.0f, -10.0f};
    lane.to = {0.0f, 10.0f};
    lane.radius = 2.0f;
    lane.warn = 60;
    lane.active = 20;
    const PropId first = world.AddProp(bundle), second = world.AddProp(rack);
    const HazardId fire = world.AddHazard(lane);
    CHECK(first != second && world.Props().size() == 2 && world.Hazards().size() == 1 && world.Hazards()[0].id == fire);
    CHECK(world.FindProp(first) && world.FindProp(first)->hitsLeft == 3 && world.FindProp(first)->position.x == 2.0f && world.FindProp(second)->def.kind == PropKind::Rack);
    world.Step(true);
    CHECK(world.Find(hero)->health == 100.0f && world.WorldEvents().empty());
    CHECK(world.RemoveProp(first) && !world.RemoveProp(first) && !world.FindProp(first) && world.FindProp(second));
    CHECK(world.RemoveHazard(fire) && !world.RemoveHazard(fire) && world.Hazards().empty());

    CHECK(Covers(lane, {1.9f, 0.0f}, 0.4f) && Covers(lane, {2.3f, 9.0f}, 0.4f) && !Covers(lane, {2.5f, 0.0f}, 0.4f) && !Covers(lane, {0.0f, 10.5f}, 0.4f));
    HazardDef circle;
    circle.from = {3.0f, 3.0f};
    circle.radius = 2.3f;
    CHECK(Covers(circle, {3.0f, 5.6f}, 0.35f) && !Covers(circle, {3.0f, 5.7f}, 0.35f));

    CHECK(world.Points().empty());
    world.SetPoints({{"lane", 0, {0.0f, -10.0f}, {0.0f, 1.0f}, 2.0f}, {"rack", 1, {4.0f, -10.0f}}});
    CHECK(world.Points().size() == 2 && world.Points()[0].id == "lane" && world.Points()[1].order == 1);
}

// Whoever stands behind a cover, seen from where the lane is fired, is safe; beside it, before it and in a circle he is not.
void Shelter() {
    CombatWorld world;
    HazardDef lane;
    lane.lane = true;
    lane.from = {0.0f, -10.0f};
    lane.to = {0.0f, 10.0f};
    lane.radius = 2.0f;
    const float body = 0.35f;
    const Vec2 behind{0.3f, 2.0f}, before{0.3f, -2.0f}, beside{1.4f, 2.0f};
    CHECK(Endangers(world, lane, behind, body) && Endangers(world, lane, before, body) && !Endangers(world, lane, {2.5f, 0.0f}, body));
    PropDef stone;
    stone.radius = 0.7f;
    const PropId id = world.AddProp(stone);
    CHECK(!Endangers(world, lane, behind, body) && !Endangers(world, lane, {0.3f, 9.0f}, body) && Endangers(world, lane, before, body) && Endangers(world, lane, beside, body));
    CHECK(Covers(lane, behind, body));                       // the shape itself knows nothing of what stands in it
    std::swap(lane.from, lane.to);                           // fired from the other end
    CHECK(Endangers(world, lane, behind, body) && !Endangers(world, lane, before, body));
    HazardDef circle;
    circle.from = {0.0f, -2.0f};
    circle.radius = 4.5f;
    CHECK(Endangers(world, circle, behind, body));
    CHECK(world.RemoveProp(id) && Endangers(world, lane, before, body));
    stone.kind = PropKind::Rack;                             // nothing but a Cover gives shelter
    world.AddProp(stone);
    CHECK(Endangers(world, lane, before, body));
    stone.kind = PropKind::Cover;
    stone.at = {0.3f, 11.0f};                                // behind the gunners
    world.AddProp(stone);
    CHECK(Endangers(world, lane, before, body));
}

// What a brain does to its own body between two steps is read once, together with what the next step brings.
void HarmBetweenSteps() {
    CombatWorld world;
    const FighterId hero = world.Add(HeroOf(Rank::Peasant), Team::Player, {}, {1, 0});
    FighterDef big;
    big.id = "enemy_big";
    big.maxHealth = 100.0f;
    big.brokenTicks = 50;
    big.maxPosture = 80.0f;
    const FighterId foe = world.Add(big, Team::Enemy, {6, 0}, {-1, 0});
    world.Step(true);
    CHECK(world.Events().empty());
    CHECK(world.Inflict(foe, foe, 60.0f, 0.0f, "misfire") == HitOutcome::Hit);
    world.Break(foe, foe, 240, "misfire");
    CHECK(world.Find(foe)->health == 40.0f && world.Find(foe)->phase == Phase::Broken && world.Find(foe)->posture == 80.0f);
    world.Step(true);
    CHECK(world.Events().size() == 2 && world.Events()[0].outcome == HitOutcome::Hit && world.Events()[0].damage == 60.0f && world.Events()[0].tick == world.Now());
    CHECK(world.Events()[1].outcome == HitOutcome::PostureBroken && world.Events()[1].moveId == "misfire" && world.Events()[1].attacker == foe && world.Events()[1].tick == world.Now());
    int broken = 1;
    for (; broken < 1000 && world.Find(foe)->phase == Phase::Broken; ++broken) { world.Step(true); CHECK(world.Events().empty()); }
    CHECK(broken == 240 && world.Find(foe)->posture == 0.0f);
    // The ordinary break keeps the length of the def, also after a longer one.
    world.Inflict(hero, foe, 0.0f, 500.0f, "test");
    for (broken = 0; broken < 1000 && world.Find(foe)->phase == Phase::Broken; ++broken) world.Step(true);
    CHECK(broken == 50);
    // Not for the dead, not for those who have left, and no break of no length.
    world.Break(foe, foe, 0, "test");
    CHECK(world.Find(foe)->phase != Phase::Broken);
    world.FindMutable(foe)->out = true;
    world.Break(foe, foe, 60, "test");
    CHECK(world.Find(foe)->phase != Phase::Broken);
    world.FindMutable(foe)->out = false;
    world.Inflict(hero, foe, 1000.0f, 0.0f, "test");
    world.Break(foe, foe, 60, "test");
    CHECK(world.Find(foe)->phase == Phase::Dead);
}

void SlowerMove() {
    // The tick on which the blow falls: the first one after the startup.
    const auto lands = [](float slow) {
        CombatWorld world;
        FighterDef foe;
        foe.id = "enemy_slow";
        MoveDef cut;
        cut.id = "move_cut";
        cut.startup = 44;
        cut.tracking = 30;
        cut.range = 3.0f;
        cut.damage = 5.0f;
        foe.moves.push_back(cut);
        const FighterId man = world.Add(foe, Team::Enemy, {2, 0}, {-1, 0});
        world.Add(HeroOf(Rank::Peasant), Team::Player, {}, {1, 0});
        Command strike;
        strike.kind = CommandKind::Attack;
        strike.moveId = "move_cut";
        strike.direction = {-1, 0};
        strike.slow = slow;
        world.Submit(man, strike);
        for (int tick = 1; tick < 1000; ++tick) {
            world.Step(true);
            if (!world.Events().empty()) return tick;
        }
        return -1;
    };
    const int usual = lands(1.0f);
    CHECK(usual > 0 && lands(1.25f) == usual + 11 && lands(0.5f) == usual && lands(-3.0f) == usual && lands(std::nanf("")) == usual && lands(100.0f) == usual + 44 * 3);
}

// What the brains of chapter 2 share: aiming at a pace of their own, and leaving a swing on the spot.
void BrainHelpers() {
    const Vec2 quarter = ai_detail::TurnTowards({1, 0}, {0, 5}, 45.0f), whole = ai_detail::TurnTowards({1, 0}, {0, 5}, 90.0f), right = ai_detail::TurnTowards({1, 0}, {0, -1}, 30.0f);
    CHECK(std::fabs(quarter.x - 0.70711f) < 1e-4f && std::fabs(quarter.y - 0.70711f) < 1e-4f && whole.y == 1.0f && right.y < 0.0f && std::fabs(right.x - 0.86603f) < 1e-4f);
    CHECK(ai_detail::TurnTowards({1, 0}, {}, 30.0f).x == 1.0f);          // nowhere to turn to

    CombatWorld world;
    const FighterId hero = world.Add(HeroOf(Rank::Peasant), Team::Player, {}, {1, 0});
    const FighterId man = world.Add(Enemy(kSwarmer).fighter, Team::Enemy, {1.2f, 0}, {-1, 0});
    Command cut;
    cut.kind = CommandKind::Attack;
    cut.moveId = Enemy(kSwarmer).fighter.moves[0].id;
    cut.direction = {-1, 0};
    world.Submit(man, cut);
    world.Step(true);
    CHECK(world.Find(man)->phase == Phase::Startup);
    ai_detail::EndSwing(world, man);
    CHECK(world.Find(man)->phase == Phase::Idle && world.Find(man)->moveIndex == -1);
    for (int i = 0; i < 90; ++i) world.Step(true);
    CHECK(world.Find(hero)->health == 100.0f);
    world.Break(hero, man, 30, "test");
    ai_detail::EndSwing(world, man);
    CHECK(world.Find(man)->phase == Phase::Broken);          // no way out of anything but a swing
}

// The numbers of the things that a marker names.
void Things() {
    std::vector<PropDef> props;
    CHECK(Good(LoadProps(Parse(ReadData("combat/props.json")), props)));
    const auto keg = std::find_if(props.begin(), props.end(), [](const PropDef& p) { return p.tag == "keg"; });
    CHECK(keg != props.end() && keg->kind == PropKind::Keg && keg->hits == 1 && keg->blast.radius == 3.0f && keg->blast.fuse >= 45 && keg->damage > 0.0f);
    const auto refuses = [](const std::string& item, const std::string& words) {
        std::vector<PropDef> out(1);
        const Result r = LoadProps(Parse(R"({"props":[)" + item + "]}"), out);
        const bool good = !r.ok && r.error.find(words) != std::string::npos && out.size() == 1;
        CHECK(good);
        if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
    };
    refuses("3", "props[0]: must be an object");
    refuses(R"({"kind":"cover"})", "props[0].tag:");
    refuses(R"({"tag":"x","kind":"wall"})", "props[0].kind: must be cover, pot, banner, rack, stake or keg");
    refuses(R"({"tag":"x","kind":"cover","hit":3})", "props[0].hit: is not known here");
    refuses(R"({"tag":"x","kind":"cover","hits":1.5})", "props[0].hits: must be a whole number");
    refuses(R"({"tag":"x","kind":"keg"})", "props[0].blast: belongs to a keg and a pot");
    refuses(R"({"tag":"x","kind":"rack","blast":{"radius":2}})", "props[0].blast: belongs to a keg and a pot");
    refuses(R"({"tag":"x","kind":"cover"},{"tag":"x","kind":"rack"})", "props[1].tag: is there twice");
    CHECK(!LoadProps(Parse("{}"), props).ok && !props.empty());
}

void Sides() {
    Sim sim(3, 2, HeroOf(Rank::Peasant), {});
    sim.AddEnemy(kSwarmer, {1.4f, 0.0f});
    const FighterId man = sim.enemies[0].id;
    for (int i = 0; i < 600 && sim.world.Find(man)->phase != Phase::Startup; ++i) sim.Step({});
    CHECK(sim.world.Find(man)->phase == Phase::Startup);
    // He changes sides in the middle of a blow: it does not land, and the player's own do not hurt him any more.
    sim.world.SetTeam(man, Team::Player);
    CHECK(sim.world.Find(man)->team == Team::Player && sim.world.Find(man)->phase != Phase::Startup);
    Command cut;
    cut.kind = CommandKind::Attack;
    cut.moveId = Kit(Rank::Peasant).light;
    cut.direction = {1, 0};
    for (int i = 0; i < 120; ++i) { sim.world.Submit(sim.player, i == 0 ? cut : Command{}); sim.world.Step(true); }
    CHECK(sim.world.Find(man)->health == sim.world.Find(man)->def.maxHealth && sim.Hero().health == 100.0f);

    const FighterId foe = sim.world.Add(Enemy(kSpear).fighter, Team::Enemy, {5, 0}, {-1, 0}), other = sim.world.Add(Enemy(kSpear).fighter, Team::Enemy, {7, 0}, {-1, 0});
    CHECK(ChooseTarget(sim.world, foe, sim.player, {}) == sim.player);
    CHECK(ChooseTarget(sim.world, man, sim.player, {}) == foe && ChooseTarget(sim.world, man, sim.player, {foe}) == other);
    Fighter& fallen = *sim.world.FindMutable(foe);
    CHECK(InFight(fallen));
    fallen.phase = Phase::Down;
    CHECK(!InFight(fallen) && ChooseTarget(sim.world, man, sim.player, {}) == other);
    fallen.phase = Phase::Idle;
    fallen.out = true;
    CHECK(!InFight(fallen));
}

void BeatsAndTokens() {
    const BeatClock none, drum{100, 120};
    CHECK(none.Count(500) == -1 && none.Next(500) == 0);
    CHECK(drum.Count(99) == -1 && drum.Next(99) == 100 && drum.Count(100) == 0 && drum.Next(100) == 220 && drum.Count(219) == 0 && drum.Count(220) == 1);
    const CombatWorld empty;
    CHECK(AttackersAllowed(empty, 0) == 2 && AttackersAllowed(empty, 1) == 3 && AttackersAllowed(empty, 9) == 4 && AttackersAllowed(empty, -9) >= 1);
    AttackTokens tokens(2);
    const MoveDef move;
    CHECK(tokens.TryAcquire(1, 0, 100) && tokens.TryAcquire(2, 0, 100, move, 30) && !tokens.TryAcquire(3, 0, 100));
    tokens.SetCapacity(3);
    CHECK(tokens.TryAcquire(3, 1, 100) && tokens.InUse() == 3);
    tokens.SetCapacity(1);                                   // nobody loses what he holds
    CHECK(tokens.InUse() == 3 && !tokens.TryAcquire(4, 1, 100));
    MechanicDef twice;
    twice.name = "spear_stuck";
    CHECK(!RegisterMechanic(twice) && FindMechanic("spear_stuck") && !FindMechanic("nothing"));
    const MechanicDef* before = FindMechanic("volley_count");
    twice.name = "test_only";
    CHECK(RegisterMechanic(twice) && FindMechanic("test_only") && FindMechanic("volley_count") == before);
}

// DESIGN.md 4.1: a round of 330 ticks, and lanes that always leave a safe one beside each that is fired down.
void Gunners() {
    const VolleyRound round{78, 20, 22, 70};
    CHECK(round.Length() == 330 && round.Fires(78) && !round.Fires(77) && !round.Fires(79));
    CHECK(round.Counts(119) == -1 && round.Counts(120) == 0 && round.Counts(121) == -1 && round.Counts(190) == 1 && round.Counts(260) == 2 && round.Counts(329) == -1);
    int fired = 0, counts = 0;
    for (Tick tick = 0; tick < 1320; ++tick) { fired += round.Fires(tick % round.Length()); counts += round.Counts(tick % round.Length()) >= 0; }
    CHECK(fired == 4 && counts == 12 && VolleyRound().Counts(0) == -1);
    Rng rng(9), again(9);
    std::set<std::vector<int>> three, two;
    for (int i = 0; i < 400; ++i) {
        for (const int count : {3, 2}) {
            const std::vector<int> lanes = VolleyLanes(count, rng);
            CHECK(static_cast<int>(lanes.size()) == count && lanes == VolleyLanes(count, again));
            const auto safe = [&](int lane) { return lane >= 0 && lane < 5 && std::find(lanes.begin(), lanes.end(), lane) == lanes.end(); };
            for (const int lane : lanes) CHECK(lane >= 0 && lane < 5 && (safe(lane - 1) || safe(lane + 1)));
            (count == 3 ? three : two).insert(lanes);
        }
    }
    CHECK(three.size() == 3 && two.size() == 8);
}

void Encounters() {
    const auto read = [](const std::string& text, EncounterDef& out) { return LoadEncounter(Parse(text), out); };
    EncounterDef def;
    CHECK(read(R"({"kind":"warn","need":3,"of":5,"ticks":5400,"every":1200,"wellFlag":"flag_ch2_sugino_warned"})", def).ok);
    CHECK(def.kind == EncounterKind::Warn && def.need == 3 && def.of == 5 && def.ticks == 5400 && def.every == 1200 && def.wellFlag == "flag_ch2_sugino_warned");
    const struct { const char *text, *words; } bad[] = {
        {R"({"ticks":3})", "kind: is missing"}, {R"({"kind":"guard"})", "encounter.kind:"}, {R"({"kind":"warn","need":6,"of":5})", "need: must not be more than of"},
        {R"({"kind":"warn","tick":5})", "tick: is not known here"}, {R"({"kind":"warn","ticks":1.5})", "ticks: must be a whole number"},
        {R"({"kind":"warn","wellFlag":"done"})", "wellFlag: must name a flag_"}, {R"({"kind":"warn","radius":51})", "radius:"}, {"[]", "must be an object"}};
    for (const auto& [text, words] : bad) {
        EncounterDef kept;
        const Result r = read(text, kept);
        CHECK(!r.ok && r.error.find(words) != std::string::npos && kept.kind == EncounterKind::None);
        if (r.ok || r.error.find(words) == std::string::npos) std::printf("  expected '%s', got '%s'\n", words, r.error.c_str());
    }
    // Every number that a kind reads must be there, and none that it does not read.
    const struct { const char* kind; const char* all; } kinds[] = {
        {"stand_guard", R"("ticks":1320,"radius":3,"round":{"ignite":78,"volley":20,"smoke":22,"count":70})"}, {"warn", R"("need":3,"of":5,"ticks":900,"every":120)"},
        {"bell", R"("ticks":720,"budget":4)"}, {"seize", R"("ticks":90,"radius":2)"}, {"rearguard", R"("need":6,"every":240,"radius":3,"waveEvery":300,"budget":2)"}, {"settle", ""}};
    for (const auto& [kind, all] : kinds) {
        const JsonValue full = Parse(R"({"kind":")" + std::string(kind) + "\"" + (*all ? "," : "") + all + "}");
        EncounterDef out;
        CHECK(LoadEncounter(full, out).ok);
        for (const auto& [key, value] : full.object) {
            if (key == "kind") continue;
            JsonValue less = full, zero = full;
            std::erase_if(less.object, [&, name = key](const auto& member) { return member.first == name; });
            for (auto& [name, number] : zero.object) if (name == key) { number = JsonValue{}; number.kind = JsonValue::Kind::Number; }
            CHECK(LoadEncounter(less, out).error.find(key + ": a " + kind + " needs it, above 0") != std::string::npos && !LoadEncounter(zero, out).ok);
        }
        JsonValue more = full;
        const std::string foreign = std::string(kind) == "bell" ? "radius" : "budget";
        if (std::string(kind) != "rearguard") {
            more.object.push_back({foreign, Parse("4")});
            CHECK(LoadEncounter(more, out).error.find(foreign + ": means nothing to a " + kind) != std::string::npos);
        }
    }
    EncounterDef guard;
    CHECK(read(R"({"kind":"stand_guard","ticks":1320,"radius":3,"round":{"ignite":78,"volley":20,"smoke":22,"count":70}})", guard).ok && guard.round.Length() == 330);
    CHECK(read(R"({"kind":"stand_guard","ticks":1300,"radius":3,"round":{"ignite":78,"volley":20,"smoke":22,"count":70}})", guard).error.find("whole rounds of 330") != std::string::npos);
    CHECK(read(R"({"kind":"stand_guard","ticks":1320,"radius":3,"round":{"ignite":78,"volley":20,"count":70}})", guard).error.find("round: needs ignite") != std::string::npos);
    CHECK(read(R"({"kind":"stand_guard","ticks":1320,"radius":3,"round":{"ignit":78}})", guard).error.find("round: ignit is not known here") != std::string::npos);

    EncounterDirector director;
    director.Start(def, {{"door", 0, {1, 1}, {1, 0}, 1.0f}}, {kSwarmer}, Catalog().threatCosts, 5);
    director.Press(0, true);
    CHECK(director.State().running && director.Step(CombatWorld(), 0).empty());           // nobody is there who could knock; test_run_encounter.cpp has the rest
}

void RunLogLines() {
    Profile profile;
    RunLogger log;
    log.Enter(profile, false);
    CHECK(!log.Open() && log.Leave("quit").empty());         // there is no run
    profile.runs = 2;
    profile.run.active = true;
    profile.run.chapterId = "ch2";
    profile.run.roomId = "room_ch2_kiln_row";
    profile.run.depth = 4;
    profile.run.group = 1;
    profile.run.risk = "risk_three";
    log.Enter(profile, false);
    for (int i = 0; i < 125; ++i) log.Add(RoomTime::Fight, 0.1);
    log.Add(RoomTime::Talk, 3.04);
    log.Add(RoomTime::Walk, 61.0);                           // a machine that slept
    log.Add(RoomTime::Load, 75.0);                           // and one that is slow
    log.Add(RoomTime::Choose, -1.0);
    for (const float health : {100.0f, 76.0f, 96.0f, 86.0f}) log.Health(health);
    CHECK(log.Open());
    // 34 on the way, and the 86 that the last blow took: after it nobody asks for his health any more.
    CHECK(log.Leave("death", "enemy_musketeer") ==
        R"({"chapter":"ch2","run":2,"depth":4,"room":"room_ch2_kiln_row","group":1,"risk":"risk_three","fight":12.5,"talk":3,"choose":0,"walk":0,"load":75,"healthLost":120,"end":"death","killedBy":"enemy_musketeer"})");
    CHECK(!log.Open() && log.Leave("quit").empty());
    profile.run.group = -1;
    profile.run.risk.clear();
    log.Enter(profile, true);
    log.Health(50.0f);                                       // what he lost before belongs to the record before
    const JsonValue line = Parse(log.Leave("quit"));
    CHECK(line.Num("healthLost", -1.0) == 0.0 && line.Num("group", 0.0) == -1.0 && line.Str("end", "") == "quit" && line.Find("resumed") && line.Find("resumed")->boolean);

    // The boss is down and the talk over him goes on. However that ends, the room was won, and nothing more was lost in it.
    for (const char* end : {"boss", "quit", "death"}) {
        log.Enter(profile, false);
        log.Settle("boss");
        log.Settle("gave_up");                               // the first word counts
        log.Health(50.0f);
        log.Add(RoomTime::Talk, 12.0);
        const JsonValue won = Parse(log.Leave(end, "enemy_x"));
        CHECK(won.Str("end", "") == "boss" && won.Num("talk", 0.0) == 12.0 && won.Str("killedBy", "?").empty() && won.Num("healthLost", -1.0) == 0.0);
    }
    log.Enter(profile, false);
    CHECK(Parse(log.Leave("door")).Str("end", "") == "door");           // nothing of it is left for the next room
    log.Settle("boss");
    CHECK(!log.Open());
}

// What a group needs of the ground, and what the run says before W2 has filled it.
void GroundOfGroups() {
    RunCatalog catalog = Catalog();
    CHECK(catalog.needsGround == (std::vector<std::pair<std::string, std::string>>{{kCharger, "lane"}}) && Content().needsGround == catalog.needsGround);
    JsonValue chapter = Parse(ChapterText());
    for (auto& [name, list] : chapter.object) {
        if (name != "chapters") continue;
        for (auto& [key, value] : list.array.at(0).object) {
            if (key != "rooms") continue;
            for (JsonValue& room : value.array) {
                if (room.Str("id", "") != "room_ch1_supply_road") continue;
                std::erase_if(room.object, [](const auto& member) { return member.first == "enemies"; });
                room.object.push_back({"groups", Parse(R"([["enemy_ashigaru_swarmer"],["enemy_charger"]])")});
            }
        }
    }
    RunContent content;
    const Result bare = LoadRunContent(chapter, Parse(BoonText()), catalog, content);
    CHECK(!bare.ok && bare.error.find("enemy_charger in group 2 needs the ground lane") != std::string::npos);
    if (bare.ok || bare.error.find("needs the ground") == std::string::npos) std::printf("  %s\n", bare.error.c_str());

    Profile profile;
    RunDirector director(Content(), profile);
    CHECK(director.Group() == -1 && director.FightWon() == 0.0f && HelpingHand(Content(), profile, "ch1") == 0.0f);
    CHECK(director.Begin("ch1", 5).ok);
    for (const RoomChoice& door : director.Doors()) CHECK(door.group == -1);
}

// The old way with two files and the new one with many give the same content, in whatever order the files come.
void ManyFiles() {
    std::vector<JsonValue> files;
    for (const char* name : {"doors", "chapter1", "boons_peasant", "boons_ashigaru"}) files.push_back(Parse(ReadData("run/" + std::string(name) + ".json")));
    const auto names = [](const RunContent& c) { std::string all; for (const BoonDef& b : c.boons) all += b.id + " "; return all; };
    RunContent content;
    CHECK(LoadRunContent(files, Catalog(), content).ok && names(content) == names(Content()) && content.boons.size() == Content().boons.size());
    CHECK(content.doorText.rankDecisions.size() == 5 && content.doorText.rankDecisions[1].find("{brace}") != std::string::npos && content.doorText.rankDecisions[2].find("{guard}") != std::string::npos);
    CHECK(content.chapters.at(0).firstRoom == "room_ch1_burnt_paddy" && Room(content, "room_ch1_gonzo_camp").posts == 10);
    RunContent two;
    CHECK(LoadRunContent(Parse(ChapterText()), Parse(BoonText()), Catalog(), two).ok && names(two) == names(content));
    const auto refuses = [](const std::vector<JsonValue>& list, const std::string& words) {
        RunContent out;
        const Result r = LoadRunContent(list, Catalog(), out);
        const bool good = !r.ok && r.error.find(words) != std::string::npos && out.chapters.empty();
        CHECK(good);
        if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
    };
    std::vector<JsonValue> twice = files;
    twice.push_back(files[0]);
    refuses(twice, "doorText");
    twice.back() = files[1];
    refuses(twice, "duplicate id");
    twice.back() = files[2];
    refuses(twice, "duplicate id");
    refuses({files[1], files[2], files[3]}, "doorText");
    refuses({files[0], files[2], files[3]}, "chapters");
}

}  // namespace

int main() {
    ThingsAndGround();
    Shelter();
    HarmBetweenSteps();
    SlowerMove();
    BrainHelpers();
    Things();
    Sides();
    BeatsAndTokens();
    Gunners();
    Encounters();
    GroundOfGroups();
    RunLogLines();
    ManyFiles();
    return Report("test_ch2_interfaces");
}
