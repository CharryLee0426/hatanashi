// Room graph, clues, the end of a run and the content loader. test_run_graph_seeds.cpp plays the 10,000 seeds.
#include "Shipped.h"
#include <algorithm>
#include <map>
#include <set>
using namespace shipped;

namespace {
void Problem(const char* what) { ++g_checks; ++g_failures; std::printf("FAIL %s\n", what); }
const std::string kJizo = "clue_ch1_jizo_facing", kRope = "clue_ch1_well_rope", kNun = "clue_ch1_nun_hint", kWellOpen = "flag_ch1_well_open", kWell = "room_ch1_dry_well";

bool Same(const RunSummary& a, const RunSummary& b) { return a.chapterId == b.chapterId && a.killedBy == b.killedBy && a.depth == b.depth && a.victory == b.victory && a.foundClues == b.foundClues && a.activeTicks == b.activeTicks; }

void TestSeedsDiffer(const RunContent& content) {
    std::set<std::string> layouts;
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        Profile p; RunDirector d(content, p); d.Begin("ch1", seed);
        std::string layout;
        while (true) { const auto doors = d.Doors(); if (doors.empty()) break; for (const auto& x : doors) layout += x.roomId + x.rewardPreview; d.Enter(doors[0].roomId); for (const auto& s : d.Spawns()) layout += s; }
        layouts.insert(layout);
    }
    CHECK(layouts.size() > 195);
}

void TestDoorsAreAChoice(const RunContent& content) {
    int sameSchool = 0, all = 0;
    for (std::uint64_t seed = 0; seed < 2000; ++seed) {
        Profile p; RunDirector d(content, p); d.Begin("ch1", seed);
        for (auto doors = d.Doors(); !doors.empty(); doors = d.Doors()) {
            std::set<std::string> previews;
            for (const auto& x : doors) previews.insert(x.rewardPreview);
            if (doors[0].kind != RoomKind::Boss) { ++all; sameSchool += previews.size() == 1; CHECK(doors.size() >= 2); }
            d.Enter(doors[0].roomId);
        }
    }
    std::printf("depths where every door promises the same reward: %d of %d\n", sameSchool, all);
    CHECK(sameSchool * 100 < all);
}

// The way from the village to the fort, as the script stages it. Every room belongs to one stretch of it.
void TestPlacesFollowTheStory(const RunContent& content) {
    struct Stretch { const char* name; int from, to; std::set<std::string> rooms; };
    const Stretch way[] = {
        {"village", 1, 2, {"burnt_paddy", "village_gate", "threshing_floor", "burning_lane", "headman_yard", "sister_house"}},
        {"mountain road and bamboo", 3, 5, {"supply_road", "bamboo_path", "river_ford", "temple_ruin", "captive_cart", "roadside_shrine"}},
        {"fort in view", 6, 7, {"palisade", "quarry", "drill_ground", "peddler"}},
        {"gate", 8, 8, {"fort_gate", "fort_ditch", "charcoal_hut"}},
        {"Gonzo", 9, 9, {"gonzo_camp"}}};
    std::size_t placed = 0;
    for (const Stretch& s : way) for (const auto& name : s.rooms) {
        const RoomDef& room = Room(content, "room_ch1_" + name);
        const bool inside = room.depthMin >= s.from && room.depthMax <= s.to;
        if (!inside) std::printf("%s is not in the stretch '%s'\n", room.id.c_str(), s.name);
        CHECK(inside);
        ++placed;
    }
    CHECK(placed + 1 == content.chapters[0].rooms.size());        // all but the well, which is off the way
}

bool HasHiddenDoor(const RunDirector& d) { const auto doors = d.Doors(); return std::any_of(doors.begin(), doors.end(), [](const RoomChoice& x) { return x.kind == RoomKind::Hidden; }); }
bool Has(const std::vector<std::string>& list, const std::string& id) { return std::find(list.begin(), list.end(), id) != list.end(); }

// Walks forward until the room is entered. Every clue room has a door in every run.
bool WalkTo(RunDirector& d, const std::string& id) {
    for (auto doors = d.Doors(); !doors.empty(); doors = d.Doors()) {
        const auto wanted = std::find_if(doors.begin(), doors.end(), [&](const RoomChoice& x) { return x.roomId == id; });
        if (!d.Enter(wanted == doors.end() ? doors[0].roomId : id).ok) return false;
        if (wanted != doors.end()) return true;
    }
    return false;
}

void TestClueData(const RunContent& content) {
    CHECK(Room(content, "room_ch1_temple_ruin").clueFlags == std::vector<std::string>{kJizo} && Room(content, "room_ch1_sister_house").clueFlags == std::vector<std::string>{kRope});
    CHECK(content.chapters[0].hubClues == std::vector<std::string>{kNun} && Room(content, kWell).requiresFlag == kWellOpen);
    std::size_t clues = 0;
    for (const auto& r : content.chapters[0].rooms) if (r.kind != RoomKind::Hidden) clues += r.clueFlags.size();
    CHECK(clues == 2 && Room(content, kWell).clueFlags.size() == 3);

    // A clue the data promises from the hub must really be told there.
    JsonValue script;
    CHECK(ParseJson(ReadData("narrative/chapter1.json"), script).ok);
    int told = 0;
    if (const JsonValue* lines = script.Find("lines")) for (const auto& line : lines->array) if (Has(line.StrList("setsFlags"), kNun)) { ++told; CHECK(line.Str("scene", "") == "hub"); }
    CHECK(told > 0);
}

void TestClueRules(const RunContent& content) {
    // The flag alone decides about the door.
    const auto open = [&](const std::vector<std::string>& flags, int depth, bool visited = false) {
        Profile p; RunDirector d(content, p); d.Begin("ch1", 5);
        p.run.depth = depth;
        for (const auto& f : flags) p.SetFlag(f);
        if (visited) p.run.visitedRooms = {kWell};
        const auto doors = d.Doors();
        CHECK(doors.size() >= (HasHiddenDoor(d) ? 2u : 1u));      // never the only way on
        return HasHiddenDoor(d);
    };
    CHECK(!open({}, 4) && !open({kJizo, kRope, kNun}, 4) && open({kWellOpen}, 4) && open({kWellOpen}, 2) && open({kWellOpen}, 8));
    CHECK(!open({kWellOpen}, 1) && !open({kWellOpen}, 4, true));

    // Any two clues set the flag, one does not, and it does not matter which call notices.
    const std::vector<std::string> all{kJizo, kRope, kNun};
    for (std::size_t mask = 0; mask < 8; ++mask) for (const int how : {0, 1, 2}) {
        Profile p; RunDirector d(content, p);
        if (how == 2) d.Begin("ch1", 5);
        for (std::size_t i = 0; i < 3; ++i) if (mask & (std::size_t{1} << i)) p.SetFlag(all[i]);
        p.SetFlag("clue_other");
        if (how == 0) d.SyncClues(); else if (how == 1) d.Begin("ch1", 5); else d.Enter(d.Doors()[0].roomId);
        CHECK(p.HasFlag(kWellOpen) == (mask == 3 || mask == 5 || mask == 6 || mask == 7));
    }

    Profile p; RunDirector d(content, p);
    CHECK(!d.FindClue(kRope).ok);                                 // no run
    d.Begin("ch1", 5);
    CHECK(!d.FindClue(kRope).ok);                                 // no room yet
    CHECK(WalkTo(d, "room_ch1_sister_house"));
    CHECK(!d.FindClue(kJizo).ok && !d.FindClue(kNun).ok && !d.FindClue("").ok && p.run.foundClues.empty() && p.flags.empty());
    CHECK(d.FindClue(kRope).ok && d.FindClue(kRope).ok && p.run.foundClues == std::vector<std::string>{kRope} && p.flags == std::vector<std::string>{kRope});
    p.run.roomId = kWell;
    CHECK(!d.FindClue(kJizo).ok && !p.HasFlag(kJizo));            // the well lists the clues that open it, it does not hold them
}

void TestOneCluePerRunOpensTheWell(const RunContent& content) {
    int opened = 0;
    for (std::uint64_t seed = 0; seed < 300; ++seed) {
        Profile p; RunDirector d(content, p);
        const bool ropeFirst = seed % 2 == 0;
        for (const bool rope : {ropeFirst, !ropeFirst}) {
            CHECK(d.Begin("ch1", seed * 7 + rope).ok && !p.HasFlag(kWellOpen));
            CHECK(WalkTo(d, rope ? "room_ch1_sister_house" : "room_ch1_temple_ruin") && !HasHiddenDoor(d) && d.FindClue(rope ? kRope : kJizo).ok);
            CHECK(p.run.foundClues.size() == 1);
            if (p.HasFlag(kWellOpen) && p.run.depth >= 2) CHECK(HasHiddenDoor(d));
            d.Die("enemy_archer");
        }
        // From now on the well is open in every run, and death does not close it again.
        for (const std::uint64_t run : {1u, 2u}) {
            CHECK(p.HasFlag(kWellOpen) && d.Begin("ch1", seed + run).ok);
            while (p.run.depth < 2) d.Enter(d.Doors()[0].roomId);
            CHECK(HasHiddenDoor(d) && d.Enter(kWell).ok && !HasHiddenDoor(d) && p.HasFlag("flag_ch1_dry_well_found"));
            opened += p.run.roomId == kWell;
            d.Die("enemy_archer");
        }
    }
    CHECK(opened == 600);

    // One clue from a run and one from the hub. The talk happens between runs, so the hub calls SyncClues itself.
    Profile p; RunDirector d(content, p);
    d.Begin("ch1", 3); CHECK(WalkTo(d, "room_ch1_temple_ruin") && d.FindClue(kJizo).ok); d.Die("enemy_archer");
    p.SetFlag(kNun);
    CHECK(!p.HasFlag(kWellOpen));
    d.SyncClues();
    CHECK(p.HasFlag(kWellOpen) && !p.run.active);
}

// Depth windows so narrow that a random placement often fails: every clue room must still turn up in every run.
void TestTightClueWindows(const RunContent& shipped) {
    RunContent content = shipped;
    for (auto& r : content.chapters[0].rooms) {
        if (r.id == "room_ch1_sister_house") { r.depthMin = 1; r.depthMax = 2; }
        if (r.id == "room_ch1_headman_yard") { r.depthMin = 2; r.depthMax = 3; r.clueFlags = {"clue_extra"}; }
        if (r.id == "room_ch1_temple_ruin") { r.depthMin = 3; r.depthMax = 3; }
    }
    int complete = 0;
    for (std::uint64_t seed = 0; seed < 1000; ++seed) {
        Profile p; RunDirector d(content, p); d.Begin("ch1", seed);
        std::size_t clueRooms = 0;
        for (auto doors = d.Doors(); !doors.empty(); doors = d.Doors()) {
            std::size_t here = 0;
            for (const auto& x : doors) here += !Room(content, x.roomId).clueFlags.empty();
            clueRooms += here == 1;                     // two on one depth would force the player to give one up
            d.Enter(doors[0].roomId);
        }
        complete += clueRooms == 3;
    }
    CHECK(complete == 1000);
}

void TestRunEnds(const RunContent& content) {
    Profile p; RunDirector d(content, p);
    CHECK(!d.Enter("room_ch1_burnt_paddy").ok && d.Doors().empty() && d.Spawns().empty() && d.Offers().empty());
    CHECK(d.Die("nobody").chapterId.empty() && p.deaths == 0);
    CHECK(!d.Begin("ch9", 1).ok && p.runs == 0);
    CHECK(d.Begin("ch1", 1).ok && p.runs == 1 && p.times.size() == 1 && p.times[0].attempts == 1);
    CHECK(!d.Begin("ch1", 2).ok && p.run.seed == 1);
    CHECK(!d.Enter("room_ch1_gonzo_camp").ok && !d.Enter("room_ch1_dry_well").ok && p.run.depth == 0);
    CHECK(!d.DefeatBoss().victory && p.rank == Rank::Peasant && p.run.active);

    p.SetFlag("flag_story"); p.seenLines = {"line_a"};
    d.Enter(d.Doors()[0].roomId);
    p.run.foundClues = {kRope};
    p.run.activeTicks = 750;
    CHECK(p.run.visitedRooms == std::vector<std::string>{p.run.roomId} && p.lastRun.chapterId.empty());
    const RunSummary death = d.Die("enemy_archer");
    CHECK(death.killedBy == "enemy_archer" && death.chapterId == "ch1" && death.depth == 1 && !death.victory && death.foundClues.size() == 1 && death.activeTicks == 750);
    CHECK(Same(p.lastRun, death));
    CHECK(!p.run.active && p.run.roomId.empty() && p.run.boons.empty() && p.run.foundClues.empty() && p.run.visitedRooms.empty() && p.run.activeTicks == 0 && p.run.coins == 0 && p.deaths == 1);
    CHECK(p.rank == Rank::Peasant && p.flags == std::vector<std::string>{"flag_story"} && p.seenLines.size() == 1 && p.unlockedChapters == std::vector<std::string>{"ch1"});
    CHECK(d.Die("enemy_charger").killedBy.empty() && p.deaths == 1 && Same(p.lastRun, death));   // the second hit of the same frame changes nothing

    const auto win = [&] { CHECK(d.Begin("ch1", 7).ok); while (!d.Doors().empty()) d.Enter(d.Doors()[0].roomId); return d.DefeatBoss(); };
    const RunSummary won = win();
    CHECK(Same(p.lastRun, won));
    CHECK(won.victory && won.killedBy.empty() && won.depth == 9);
    CHECK(p.rank == Rank::Ashigaru && p.times[0].cleared && p.times[0].attempts == 2 && p.HasFlag("flag_ch1_cleared") && !p.run.active && p.deaths == 1);
    CHECK(!d.DefeatBoss().victory && Same(p.lastRun, won));
    p.rank = Rank::Hatamoto;
    CHECK(win().victory && p.rank == Rank::Hatamoto && p.times[0].attempts == 2);

    // Whether the spear was caught is told of the last fight that was won, not of any earlier one.
    CHECK(!p.HasFlag("flag_ch1_spear_caught"));
    const auto winWith = [&](bool caught) { CHECK(d.Begin("ch1", 7).ok); while (!d.Doors().empty()) d.Enter(d.Doors()[0].roomId); d.DefeatBoss(caught); return p.HasFlag("flag_ch1_spear_caught"); };
    CHECK(winWith(true) && winWith(true) && !winWith(false) && p.HasFlag("flag_ch1_cleared"));

    // A save that points at a chapter which was removed must not lock the player out.
    p.run.active = true; p.run.chapterId = "ch_gone";
    CHECK(d.Doors().empty() && d.Begin("ch1", 3).ok && p.run.chapterId == "ch1" && p.lastRun.victory);   // the last run is known until the next one ends
}

// A new game always begins in the paddy, whatever the seed. The same seed gives the same run, and nothing is changed by asking.
void TestFirstRoom(const RunContent& content) {
    int moved = 0;
    for (std::uint64_t seed = 0; seed < 2000; ++seed) {
        Profile p;
        const std::uint64_t found = SeedWithFirstRoom(content, p, "ch1", "room_ch1_burnt_paddy", seed);
        moved += found != seed;
        RunDirector d(content, p);
        CHECK(p.runs == 0 && !p.run.active && d.Begin("ch1", found).ok && d.Enter("room_ch1_burnt_paddy").ok);
        CHECK(found == SeedWithFirstRoom(content, Profile{}, "ch1", "room_ch1_burnt_paddy", seed));
    }
    CHECK(moved > 0);
    CHECK(SeedWithFirstRoom(content, Profile{}, "ch1", "room_ch1_nowhere", 5) == 5 && SeedWithFirstRoom(content, Profile{}, "ch9", "room_ch1_burnt_paddy", 5) == 5);
}

void TestChapterUnlock(const RunContent& shipped) {
    RunContent content = shipped;
    content.chapters.push_back(content.chapters[0]);
    content.chapters[1].id = "ch2"; content.chapters[1].startRank = Rank::Ashigaru; content.chapters[1].promotesTo = Rank::Samurai;
    Profile p; RunDirector d(content, p);
    CHECK(!d.Begin("ch2", 1).ok);
    d.Begin("ch1", 1); while (!d.Doors().empty()) d.Enter(d.Doors()[0].roomId); d.DefeatBoss();
    CHECK(p.unlockedChapters == (std::vector<std::string>{"ch1", "ch2"}));
    p.unlockedChapters = {"ch1"};                       // cleared before chapter 2 was released
    CHECK(d.Begin("ch2", 1).ok);
}

// Guards the promise that a seed gives the same run on every platform. Uses its own data so content edits do not break it.
void TestGolden() {
    JsonValue chapters, boons; RunContent content;
    CHECK(ParseJson(R"({"doorText":{"rest":"{health}","shop":"s","hidden":"h","promotion":"{rank}","rematch":"r","boon":"b","schoolBoon":"{school}","elite":"{reward}","rankNames":{"peasant":"1","ashigaru":"2","samurai":"3","hatamoto":"4","taisho":"5"}},
        "chapters":[{"id":"ch1","name":"x","bossId":"boss_x","startRank":"peasant","promotesTo":"ashigaru","roomsBeforeBoss":3,"rooms":[
        {"id":"room_a","name":"a","kind":"combat","depthMin":1,"depthMax":3,"threatBudget":5,"enemies":["enemy_archer","enemy_ashigaru_swarmer"]},
        {"id":"room_b","name":"b","kind":"combat","depthMin":1,"depthMax":3,"threatBudget":7,"enemies":["enemy_charger","enemy_spear_wall"]},
        {"id":"room_c","name":"c","kind":"rest","depthMin":1,"depthMax":3,"threatBudget":0},
        {"id":"room_z","name":"z","kind":"boss","depthMin":4,"depthMax":4,"threatBudget":0}]}]})", chapters).ok);
    CHECK(ParseJson(R"({"boons":[{"id":"boon_a","name":"a","school":"s","rarity":0,"minRank":"peasant","description":"d","behaviour":"a"},{"id":"boon_b","name":"b","school":"t","rarity":1,"minRank":"peasant","description":"d","behaviour":"b"},
        {"id":"boon_c","name":"c","school":"t","rarity":2,"minRank":"peasant","description":"d","behaviour":"c"},{"id":"boon_d","name":"d","school":"s","rarity":0,"minRank":"peasant","description":"d","behaviour":"d"}]})", boons).ok);
    CHECK(LoadRunContent(chapters, boons, {{{"enemy_ashigaru_swarmer", 1}, {"enemy_spear_wall", 2}, {"enemy_archer", 2}, {"enemy_charger", 3}}, {"a", "b", "c", "d"}}, content).ok);
    std::uint64_t h = 0xCBF29CE484222325ull;
    const auto mix = [&](const std::string& s) { for (const char c : s) h = (h ^ static_cast<unsigned char>(c)) * 0x100000001B3ull; };
    for (std::uint64_t seed = 0; seed < 50; ++seed) {
        Profile p; RunDirector d(content, p); d.Begin("ch1", seed);
        while (true) {
            const auto doors = d.Doors(); if (doors.empty()) break;
            for (const auto& x : doors) mix(x.roomId);
            d.Enter(doors[0].roomId);
            for (const auto& s : d.Spawns()) mix(s);
            for (const auto& o : d.Offers()) mix(o.id);
        }
    }
    if (h != 0xe97444888c53091cull) std::printf("golden 0x%llx\n", static_cast<unsigned long long>(h));
    CHECK(h == 0xe97444888c53091cull);
}

void TestDoorText(const RunContent& content) {
    std::set<std::string> texts;
    Profile p; RunDirector d(content, p);
    for (std::uint64_t seed = 0; seed < 50; ++seed) {
        p = {}; p.SetFlag(kWellOpen); d.Begin("ch1", seed);
        for (auto doors = d.Doors(); !doors.empty(); doors = d.Doors()) { for (const auto& x : doors) texts.insert(x.rewardPreview); d.Enter(doors[0].roomId); }
    }
    CHECK(texts == (std::set<std::string>{"歇脚：恢复 30 点生命", "行商：用文钱换一份恩赐", "？？？", "晋升：足轻", "镰影的恩赐", "竹枪的恩赐", "怨火的恩赐", "强敌·镰影的恩赐", "强敌·竹枪的恩赐", "强敌·怨火的恩赐"}));
    d.DefeatBoss(); d.Begin("ch1", 1);
    while (p.run.depth < 8) d.Enter(d.Doors()[0].roomId);
    CHECK(d.Doors()[0].rewardPreview == "再战");
    RunContent none = content; none.boons.clear();
    Profile q; RunDirector e(none, q); e.Begin("ch1", 1);
    CHECK(e.Doors()[0].rewardPreview == "恩赐");
}

void TestCatalog(const RunContent& shipped) {
    JsonValue chapters, boons;
    CHECK(ParseJson(ChapterText(), chapters).ok && ParseJson(BoonText(), boons).ok);
    RunCatalog full{shipped.threatCosts, {}};
    for (const auto& b : shipped.boons) full.behaviours.push_back(b.behaviour);
    const auto error = [&](const RunCatalog& catalog) { RunContent out; return LoadRunContent(chapters, boons, catalog, out).error; };
    CHECK(error(full).empty() && !error({}).empty() && full.threatCosts.size() == 4);
    for (std::size_t i = 0; i < full.threatCosts.size(); ++i) { RunCatalog less = full; less.threatCosts.erase(less.threatCosts.begin() + static_cast<std::ptrdiff_t>(i)); CHECK(error(less).find("unknown enemy " + full.threatCosts[i].first) != std::string::npos); }
    for (std::size_t i = 0; i < full.behaviours.size(); ++i) { RunCatalog less = full; less.behaviours.erase(less.behaviours.begin() + static_cast<std::ptrdiff_t>(i)); CHECK(error(less) == shipped.boons[i].id + ": the game does not implement behaviour " + full.behaviours[i]); }
    RunCatalog free = full; free.threatCosts[0].second = 0;
    CHECK(error(free).find("at least 1") != std::string::npos);

    // The costs of the enemy data decide what a room holds.
    RunContent dear = shipped;
    for (auto& [id, cost] : dear.threatCosts) if (id == "enemy_ashigaru_swarmer") cost = 3;
    const auto spawns = [](const RunContent& c) { Profile p; RunDirector d(c, p); d.Begin("ch1", 1); p.run.roomId = "room_ch1_burnt_paddy"; return d.Spawns().size(); };
    CHECK(spawns(shipped) == 3 && spawns(dear) == 1);
}

void TestBadContent(const RunContent& shipped) {
    const std::string goodChapters = ChapterText(), goodBoons = BoonText();
    const auto loads = [&](const std::string& chaptersText, const std::string& boonsText) {
        JsonValue c, b; RunContent out; out.chapters.resize(7);
        RunCatalog catalog{shipped.threatCosts, {}};
        for (const auto& boon : shipped.boons) catalog.behaviours.push_back(boon.behaviour);
        if (!ParseJson(chaptersText, c).ok || !ParseJson(boonsText, b).ok) { Problem("the edited text is not JSON"); return true; }
        const Result r = LoadRunContent(c, b, catalog, out);
        CHECK(r.ok ? out.chapters.size() == 1 : out.chapters.size() == 7 && !r.error.empty());
        return r.ok;
    };
    const auto edit = [](std::string text, const std::string& from, const std::string& to) { const auto at = text.find(from); CHECK(at != std::string::npos); return at == std::string::npos ? text : text.replace(at, from.size(), to); };
    CHECK(loads(goodChapters, goodBoons));
    const std::pair<const char*, const char*> badChapters[] = {
        {"\"kind\": \"combat\"", "\"kind\": \"fight\""}, {"\"threatBudget\": 3", "\"threatBudget\": 0"}, {"\"threatBudget\": 3", "\"threatBudget\": 3.5"}, {"\"threatBudget\": 3", "\"threatBudgets\": 3"},
        {"\"enemy_ashigaru_swarmer\"", "\"enemy_typo\""}, {"room_ch1_village_gate", "room_ch1_burnt_paddy"}, {"\"kind\": \"boss\"", "\"kind\": \"rest\""}, {"\"startRank\": \"peasant\"", "\"startRank\": \"shogun\""},
        {"\"roomsBeforeBoss\": 8", "\"roomsBeforeBoss\": 9"}, {"\"roomsBeforeBoss\": 8", "\"roomsBeforeBoss\": \"8\""}, {"\"clueFlags\": [\"clue_ch1_jizo_facing\"]", "\"clueFlags\": [\"clue_ch1_jizo\"]"},
        {"\"clueFlags\": [\"clue_ch1_jizo_facing\", ", "\"clueFlags\": ["}, {", \"requiresFlag\": \"flag_ch1_well_open\"", ""}, {"\"requiresFlag\": \"flag_ch1_well_open\"", "\"requiresFlag\": \"clue_ch1_well_rope\""},
        {"\"hubClues\": [\"clue_ch1_nun_hint\"],", ""}, {"\"hubClues\": [\"clue_ch1_nun_hint\"]", "\"hubClues\": [\"clue_ch1_nun\"]"}, {"\"hubClues\": [\"clue_ch1_nun_hint\"]", "\"hubClues\": [\"clue_ch1_nun_hint\", \"clue_ch1_well_rope\"]"},
        {"\"hubClues\": [\"clue_ch1_nun_hint\"]", "\"hubClues\": [\"clue_ch1_nun_hint\", \"clue_ch1_unused\"]"}, {"{health}", "30"}, {"{rank}", ""}, {"{school}", ""}, {"{reward}", ""}, {"\"rematch\": \"再战\",", ""}, {"\"samurai\": \"武士\", ", ""},
        {"\"doorText\"", "\"doorTexts\""}, {"\"depthMin\": 3, \"depthMax\": 5", "\"depthMin\": 6, \"depthMax\": 5"}};
    // Two of three clues told in the hub: the well could then never be opened by exploring alone.
    CHECK(!loads(edit(edit(goodChapters, ", \"clueFlags\": [\"clue_ch1_jizo_facing\"]", ""), "\"hubClues\": [", "\"hubClues\": [\"clue_ch1_jizo_facing\", "), goodBoons));
    for (const auto& [from, to] : badChapters) { const bool ok = loads(edit(goodChapters, from, to), goodBoons); if (ok) std::printf("accepted %s -> %s\n", from, to); CHECK(!ok); }
    const std::pair<const char*, const char*> badBoons[] = {
        {"\"id\": \"boon_backstab\"", "\"id\": \"boon_shadow_counter\""}, {"\"rarity\": 0", "\"rarity\": 4"}, {"\"requires\": [\"boon_afterimage\"]", "\"requires\": [\"boon_missing\"]"}, {"\"requires\": [\"boon_afterimage\"]", "\"requires\": [\"boon_shadow_stitch\"]"},
        {"\"stat\": \"move_speed\"", "\"stat\": \"speed\""}, {"\"mul\": 1.05", "\"mul\": 0"}, {"\"behaviour\": \"perfect_dodge_counter\"", "\"behaviour\": \"\""}, {"\"behaviour\": \"perfect_dodge_counter\"", "\"behaviour\": \"perfect_dodge_countre\""}};
    for (const auto& [from, to] : badBoons) { const bool ok = loads(goodChapters, edit(goodBoons, from, to)); if (ok) std::printf("accepted %s -> %s\n", from, to); CHECK(!ok); }
}
}  // namespace

int main() {
    const RunContent content = Content();
    TestSeedsDiffer(content);
    TestDoorsAreAChoice(content);
    TestPlacesFollowTheStory(content);
    TestClueData(content);
    TestClueRules(content);
    TestOneCluePerRunOpensTheWell(content);
    TestTightClueWindows(content);
    TestRunEnds(content);
    TestFirstRoom(content);
    TestChapterUnlock(content);
    TestGolden();
    TestDoorText(content);
    TestCatalog(content);
    TestBadContent(content);
    return Report("run_graph");
}
