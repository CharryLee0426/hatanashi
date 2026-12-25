// Saves: exact round trip, resuming in the middle of a run, and rejecting anything damaged without touching the output.
#include "Shipped2.h"
#include <algorithm>
#include <limits>
using namespace shipped;

namespace {
void Problem(const char* what) { ++g_checks; ++g_failures; std::printf("FAIL %s\n", what); }

// Written by the version 1 code of round 1: one save in the middle of a run with all three clues, one in the hub.
constexpr const char* kVersion1InRun = R"~({"game":"hatanashi","version":1,"profile":{"rank":"peasant","deaths":1,"runs":2,"flags":["flag_met_yoichi","clue_ch1_nun_hint","flag_run_visited_room_ch1_sister_house","flag_run_visited_room_ch1_burning_lane","flag_run_visited_room_ch1_headman_yard","flag_run_visited_room_ch1_roadside_shrine","flag_run_visited_room_ch1_river_ford","flag_run_visited_room_ch1_temple_ruin","flag_run_reward_taken"],"seenLines":["line_hub_nun_water_01"],"unlockedChapters":["ch1"],"times":[{"chapter":"ch1","active":90.5,"idle":0,"hidden":0,"attempts":2,"cleared":false}],"run":{"seed":"0000000000000000","chapter":"ch1","room":"room_ch1_temple_ruin","depth":6,"health":100,"coins":57,"boons":["boon_borrowed_breath","boon_last_ember","boon_rooted","boon_grudge_mark","boon_afterimage"],"clues":["clue_ch1_dry_bucket","clue_ch1_torn_register","clue_ch1_red_bib"],"active":true}},"checksum":"63305f21c969beca"})~";
constexpr const char* kVersion1InHub = R"~({"game":"hatanashi","version":1,"profile":{"rank":"peasant","deaths":2,"runs":2,"flags":["flag_met_yoichi","clue_ch1_nun_hint"],"seenLines":["line_hub_nun_water_01"],"unlockedChapters":["ch1"],"times":[{"chapter":"ch1","active":90.5,"idle":0,"hidden":0,"attempts":2,"cleared":false}],"run":{"seed":"0000000000000000","chapter":"","room":"","depth":0,"health":100,"coins":0,"boons":[],"clues":[],"active":false}},"checksum":"ab9a9520ffd5e06f"})~";
// Written by the version 2 code at the end of chapter 1's development: one in the middle of a run after a death, one after the victory over Gonzo.
constexpr const char* kVersion2InRun = R"~({"game":"hatanashi","version":2,"profile":{"rank":"peasant","deaths":1,"runs":2,"flags":["flag_met_yoichi","clue_ch1_well_rope"],"seenLines":["line_hub_nun_water_01"],"unlockedChapters":["ch1"],"times":[{"chapter":"ch1","active":149.99999999999989,"idle":0,"hidden":0,"attempts":2,"cleared":false,"pendingActive":2.5,"pendingHidden":0}],"sinceInput":2.5,"run":{"seed":"0000000000000015","chapter":"ch1","room":"room_ch1_river_ford","depth":5,"health":71.5,"coins":57,"boons":["boon_split_guard","boon_ferry_coin","boon_backstab","boon_dust_veil"],"clues":["clue_ch1_well_rope"],"active":true,"visited":["room_ch1_threshing_floor","room_ch1_sister_house","room_ch1_bamboo_path","room_ch1_captive_cart","room_ch1_river_ford"],"rewardTaken":false,"activeTicks":9000,"pendingTicks":150},"lastRun":{"chapter":"ch1","killedBy":"enemy_charger","depth":2,"victory":false,"clues":[],"activeTicks":0}},"checksum":"e8cc6e5c0089f121"})~";
constexpr const char* kVersion2Cleared = R"~({"game":"hatanashi","version":2,"profile":{"rank":"ashigaru","deaths":1,"runs":2,"flags":["flag_met_yoichi","clue_ch1_well_rope","flag_ch1_cleared","flag_ch1_spear_caught"],"seenLines":["line_hub_nun_water_01"],"unlockedChapters":["ch1"],"times":[{"chapter":"ch1","active":152.49999999999989,"idle":0,"hidden":0,"attempts":2,"cleared":true,"pendingActive":0,"pendingHidden":0}],"sinceInput":2.5,"run":{"seed":"0000000000000000","chapter":"","room":"","depth":0,"health":100,"coins":0,"boons":[],"clues":[],"active":false,"visited":[],"rewardTaken":false,"activeTicks":0,"pendingTicks":0},"lastRun":{"chapter":"ch1","killedBy":"","depth":9,"victory":true,"clues":["clue_ch1_well_rope"],"activeTicks":9150}},"checksum":"29412e620fc03e9e"})~";

Profile Sample() {
    Profile p;
    p.rank = Rank::Samurai; p.deaths = 7; p.runs = 9;
    p.flags = {"flag_ch1_cleared", "clue_a"}; p.seenLines = {"line_左吉", "line_\"q\"\\\n\x01"}; p.unlockedChapters = {"ch1", "ch2"};
    p.times = {{"ch1", 1234.0 + 1.0 / 3.0, 0.1, 61.7, 4, true, 0.0, 0.0}, {"ch2", 0.0, 0.0, 0.0, 1, false, 12.5, 3.25}};
    p.sinceInputSeconds = 15.75;
    p.run.seed = 0xFEDCBA9876543210ull; p.run.chapterId = "ch2"; p.run.roomId = "room_x"; p.run.depth = 5; p.run.health = 33.3f; p.run.coins = 41;
    p.run.boons = {"boon_backstab", "boon_rooted"}; p.run.foundClues = {"clue_a"}; p.run.active = true;
    p.run.visitedRooms = {"room_y", "room_x"}; p.run.rewardTaken = true; p.run.activeTicks = 4321; p.run.pendingTicks = 948.25;
    p.lastRun.chapterId = "ch1"; p.lastRun.killedBy = "boss_权藏"; p.lastRun.depth = 9; p.lastRun.victory = true; p.lastRun.foundClues = {"clue_b", "clue_a"}; p.lastRun.activeTicks = 77;
    p.run.risk = "risk_veteran"; p.run.group = 4; p.run.veteran = 1; p.run.orders = 2; p.run.fallen = {"npc_a"}; p.run.startTaken = true; p.run.beats = {"room_x", "room_z"}; p.run.help = 8.0f;
    p.run.won = true; p.run.encounterWell = true; p.run.extraTaken = true; p.run.killerMet = true; p.run.killerBeaten = true;
    p.lastRun.killerBeaten = true; p.lastRun.help = 4.0f;
    p.metEnemies = {"enemy_a", "enemy_b"}; p.seenRooms = {"room_y"}; p.seenGroups = {"room_y/1", "ch2/14"}; p.roster = {"npc_b", "npc_c"}; p.bossPhasesPassed = {{"ch1", 3}, {"ch2", 1}};
    return p;
}
bool Equal(const Profile& a, const Profile& b) {
    if (a.times.size() != b.times.size()) return false;
    for (std::size_t i = 0; i < a.times.size(); ++i) { const auto &x = a.times[i], &y = b.times[i]; if (x.id != y.id || x.activeSeconds != y.activeSeconds || x.idleSeconds != y.idleSeconds || x.hiddenSeconds != y.hiddenSeconds || x.attempts != y.attempts || x.cleared != y.cleared || x.pendingActive != y.pendingActive || x.pendingHidden != y.pendingHidden) return false; }
    const RunState &r = a.run, &s = b.run;
    const RunSummary &l = a.lastRun, &m = b.lastRun;
    if (a.sinceInputSeconds != b.sinceInputSeconds || r.visitedRooms != s.visitedRooms || r.rewardTaken != s.rewardTaken || r.activeTicks != s.activeTicks || r.pendingTicks != s.pendingTicks) return false;
    if (l.chapterId != m.chapterId || l.killedBy != m.killedBy || l.depth != m.depth || l.victory != m.victory || l.foundClues != m.foundClues || l.activeTicks != m.activeTicks) return false;
    if (l.killerBeaten != m.killerBeaten || l.help != m.help || r.risk != s.risk || r.group != s.group || r.veteran != s.veteran || r.orders != s.orders || r.fallen != s.fallen || r.startTaken != s.startTaken || r.beats != s.beats || r.help != s.help) return false;
    if (r.won != s.won || r.encounterWell != s.encounterWell || r.extraTaken != s.extraTaken || r.killerMet != s.killerMet || r.killerBeaten != s.killerBeaten) return false;
    if (a.metEnemies != b.metEnemies || a.seenRooms != b.seenRooms || a.seenGroups != b.seenGroups || a.roster != b.roster || a.bossPhasesPassed != b.bossPhasesPassed) return false;
    return a.rank == b.rank && a.deaths == b.deaths && a.runs == b.runs && a.flags == b.flags && a.seenLines == b.seenLines && a.unlockedChapters == b.unlockedChapters
        && r.seed == s.seed && r.chapterId == s.chapterId && r.roomId == s.roomId && r.depth == s.depth && r.health == s.health && r.coins == s.coins && r.boons == s.boons && r.foundClues == s.foundClues && r.active == s.active;
}

// Loads into a profile that already holds something and requires that a failure leaves it as it was.
Result Load(const std::string& text) {
    static const Profile kept = [] { Profile p; p.deaths = 99; p.flags = {"flag_kept"}; p.run.active = true; p.run.chapterId = "ch1"; return p; }();
    static Profile out = kept;
    const Result r = LoadProfile(text, out);
    if (!r.ok && (!Equal(out, kept) || r.error.empty())) Problem("a failed load changed the output or gave no reason");
    if (r.ok) out = kept;
    return r;
}

// Independent copy of the documented checksum, so that an accidental format change fails here.
std::string Sign(const std::string& body) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (const char c : body) h = (h ^ static_cast<unsigned char>(c)) * 0x100000001B3ull;
    char hex[17]; std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(h));
    return body + ",\"checksum\":\"" + hex + "\"}";
}
std::string Body(const std::string& save) { return save.substr(0, save.rfind(",\"checksum\"")); }

void TestRoundTrip() {
    const Profile p = Sample();
    const std::string text = SaveProfile(p);
    Profile q;
    CHECK(LoadProfile(text, q).ok && Equal(p, q) && SaveProfile(q) == text);
    CHECK(text.find('\n') == std::string::npos && Sign(Body(text)) == text);
    Profile fresh, r = Sample();
    CHECK(LoadProfile(SaveProfile(fresh), r).ok && Equal(fresh, r));   // nothing of the old content is left over
    for (const std::uint64_t seed : {0ull, 1ull, (1ull << 53) + 1, ~0ull}) { Profile s; s.run.seed = seed; Profile t; CHECK(LoadProfile(SaveProfile(s), t).ok && t.run.seed == seed); }

    // Whatever is in memory, the file that is written can be read back.
    Profile odd = Sample();
    odd.run.health = std::numeric_limits<float>::quiet_NaN(); odd.deaths = -3; odd.run.coins = std::numeric_limits<int>::max(); odd.rank = static_cast<Rank>(200);
    odd.times[0].activeSeconds = std::numeric_limits<double>::infinity(); odd.times[0].idleSeconds = -1.0; odd.run.chapterId.clear();
    odd.run.activeTicks = std::numeric_limits<Tick>::max(); odd.run.pendingTicks = -1.0; odd.lastRun.depth = -1; odd.lastRun.activeTicks = -5; odd.sinceInputSeconds = 1e9; odd.times[1].pendingActive = std::numeric_limits<double>::quiet_NaN();
    odd.run.group = -7; odd.run.veteran = std::numeric_limits<int>::max(); odd.run.orders = -1; odd.run.help = std::numeric_limits<float>::infinity(); odd.lastRun.help = -2.0f; odd.bossPhasesPassed[0].second = -3;
    Profile back;
    CHECK(LoadProfile(SaveProfile(odd), back).ok && back.run.health == 0.0f && back.deaths == 0 && back.rank == Rank::Taisho && !back.run.active && back.run.group == -1 && back.run.orders == 0 && back.run.help == 0.0f && back.bossPhasesPassed[0].second == 0);
    odd = Sample(); odd.run.health = -4.0f;
    CHECK(LoadProfile(SaveProfile(odd), back).ok && back.run.health == 0.0f && back.run.active);
}

void TestDamage() {
    const std::string good = SaveProfile(Sample());
    CHECK(Load(good).ok);
    std::size_t accepted = 0, tried = 0;
    const auto reject = [&](const std::string& text) { ++tried; accepted += Load(text).ok; };
    for (std::size_t i = 0; i < good.size(); ++i) {
        std::string text = good;
        for (int bit = 0; bit < 8; ++bit) { text[i] = static_cast<char>(good[i] ^ (1 << bit)); reject(text); }
        for (const char c : {' ', '0', '9', '"', '\0', '\xFF'}) if (c != good[i]) { text[i] = c; reject(text); }
        reject(good.substr(0, i));
        reject(good.substr(0, i) + good.substr(i + 1));
        reject(good.substr(0, i) + ' ' + good.substr(i));
    }
    for (const std::string& text : {good + "\n", good + good, "\xEF\xBB\xBF" + good, std::string(), std::string("{}"), std::string(4096, '\0')}) reject(text);
    std::printf("damaged saves: %zu tried on %zu bytes, %zu accepted\n", tried, good.size(), accepted);
    CHECK(accepted == 0);
}

void TestSignedButWrong() {
    const std::string body = Body(SaveProfile(Sample()));
    const auto load = [&](const std::string& from, const std::string& to) {
        std::string text = body;
        const auto at = text.find(from);
        if (at == std::string::npos) { std::printf("missing %s\n", from.c_str()); Problem("the test looks for text that is not in the save"); return Result{}; }
        return Load(Sign(text.replace(at, from.size(), to)));
    };
    CHECK(load("\"version\":3", "\"version\":3").ok);
    CHECK(load("\"version\":3", "\"version\":4").error.find("newer") != std::string::npos);
    const std::pair<const char*, const char*> wrong[] = {
        {"\"version\":3", "\"version\":0"}, {"\"version\":3", "\"version\":-1"}, {"\"version\":3", "\"version\":2.5"}, {"\"version\":3", "\"version\":\"1\""}, {"\"version\":3", "\"version\":2e300"}, {"\"game\":\"hatanashi\"", "\"game\":\"other\""},
        {"\"rank\":\"samurai\"", "\"rank\":\"shogun\""}, {"\"rank\":\"samurai\"", "\"rank\":2"}, {"\"deaths\":7", "\"deaths\":-7"}, {"\"deaths\":7", "\"deaths\":7.5"}, {"\"deaths\":7", "\"deaths\":99999999999"}, {"\"deaths\":7", "\"deaths\":null"}, {"\"deaths\":7,", ""},
        {"\"flags\":[", "\"flags\":[1,"}, {"\"seed\":\"fedcba9876543210\"", "\"seed\":\"fedcba987654321\""}, {"\"seed\":\"fedcba9876543210\"", "\"seed\":\"fedcba987654321G\""}, {"\"seed\":\"fedcba9876543210\"", "\"seed\":\"\""}, {"\"seed\":\"fedcba9876543210\"", "\"seed\":5"},
        {"\"depth\":5", "\"depth\":-1"}, {"\"depth\":5", "\"depth\":true"}, {"\"health\":", "\"health\":-"}, {"\"health\":", "\"health\":9999999"}, {"\"coins\":41", "\"coins\":[]"}, {"\"active\":true,\"visited\"", "\"active\":1,\"visited\""},
        {"\"chapter\":\"ch2\",\"room\"", "\"chapter\":\"\",\"room\""}, {"\"attempts\":4", "\"attempts\":-4"}, {"\"idle\":", "\"idle\":-"}, {"\"cleared\":true", "\"cleared\":\"yes\""}, {"\"times\":[", "\"times\":[7,"}, {"\"run\":{", "\"run\":[{"},
        {"\"sinceInput\":15.75,", ""}, {"\"sinceInput\":15.75", "\"sinceInput\":60.5"}, {"\"pendingActive\":12.5", "\"pendingActive\":-1"}, {"\"visited\":[", "\"visited\":[3,"}, {"\"rewardTaken\":true", "\"rewardTaken\":1"},
        {"\"activeTicks\":4321", "\"activeTicks\":0.5"}, {"\"pendingTicks\":948.25", "\"pendingTicks\":null"}, {"\"victory\":true", "\"victory\":\"yes\""}, {"\"killedBy\":", "\"killer\":"}, {"\"lastRun\":{", "\"lastRuns\":{"},
        {"\"risk\":\"risk_veteran\"", "\"risk\":3"}, {"\"risk\":\"risk_veteran\",", ""}, {"\"group\":4", "\"group\":-2"}, {"\"group\":4", "\"group\":1.5"}, {"\"veteran\":1", "\"veteran\":null"}, {"\"beats\":[", "\"beats\":[1,"}, {"\"help\":8", "\"help\":-8"},
        {"\"orders\":2", "\"orders\":-2"}, {"\"fallen\":[", "\"fallen\":[{},"}, {"\"startTaken\":true", "\"startTaken\":1"}, {"\"won\":true", "\"won\":\"\""}, {"\"encounterWell\":true,", ""}, {"\"extraTaken\":true", "\"extraTaken\":0"},
        {"\"killerMet\":true,", ""}, {"\"killerBeaten\":true}", "\"killerBeaten\":2}"}, {"\"help\":4", "\"help\":\"4\""}, {"\"metEnemies\":[", "\"metEnemies\":[2,"}, {"\"seenRooms\":[", "\"seenRoom\":["}, {"\"seenGroups\":[", "\"seenGroups\":[null,"},
        {"\"roster\":[", "\"roster\":[false,"}, {"\"bossPhases\":[", "\"bossPhases\":[4,"}, {"\"passed\":3", "\"passed\":-3"}, {"\"passed\":3", "\"passes\":3"}};
    for (const auto& [from, to] : wrong) { const bool ok = load(from, to).ok; if (ok) std::printf("accepted %s -> %s\n", from, to); CHECK(!ok); }

    // With a valid checksum a changed byte may still be a legal save. It must then load fully, and never crash.
    std::size_t legal = 0;
    for (std::size_t i = 0; i < body.size(); ++i) for (const char c : {'0', '-', '"', '}', ',', '\x01'}) {
        std::string text = body; text[i] = c;
        Profile p;
        if (LoadProfile(Sign(text), p).ok) { ++legal; Profile q; if (!LoadProfile(SaveProfile(p), q).ok || !Equal(p, q)) Problem("a loaded save cannot be saved again"); }
        else if (!Equal(p, Profile{})) Problem("a failed load changed the output");
    }
    CHECK(legal > 0);
}

void TestVersion1() {
    const auto has = [](const std::vector<std::string>& list, const char* id) { return std::find(list.begin(), list.end(), id) != list.end(); };
    Profile p;
    const Result r = LoadProfile(kVersion1InRun, p);
    if (!r.ok) std::printf("version 1: %s\n", r.error.c_str());
    CHECK(r.ok && p.deaths == 1 && p.runs == 2 && p.times.size() == 1 && p.times[0].activeSeconds == 90.5 && p.times[0].attempts == 2 && p.seenLines.size() == 1);
    CHECK(p.run.active && p.run.roomId == "room_ch1_temple_ruin" && p.run.depth == 6 && p.run.coins == 57 && p.run.boons.size() == 5);
    // What belongs to the run moved out of the story flags. Clues are now kept for good, under the names the story uses.
    CHECK(p.run.visitedRooms == (std::vector<std::string>{"room_ch1_sister_house", "room_ch1_burning_lane", "room_ch1_headman_yard", "room_ch1_roadside_shrine", "room_ch1_river_ford", "room_ch1_temple_ruin"}) && p.run.rewardTaken);
    CHECK(p.flags == (std::vector<std::string>{"flag_met_yoichi", "clue_ch1_nun_hint", "clue_ch1_well_rope", "clue_ch1_jizo_facing"}) && p.run.foundClues == (std::vector<std::string>{"clue_ch1_well_rope", "clue_ch1_jizo_facing"}));
    CHECK(p.lastRun.chapterId.empty() && p.run.activeTicks == 0 && p.sinceInputSeconds == 0.0);

    // The run goes on, and the next save is one of today that says the same.
    const RunContent content = Content();
    RunDirector d(content, p);
    CHECK(d.Offers().empty() && !d.Doors().empty() && d.Enter(d.Doors()[0].roomId).ok && p.run.depth == 7 && has(p.flags, "flag_ch1_well_open"));
    Profile again;
    CHECK(SaveProfile(p).find("\"version\":3") != std::string::npos && LoadProfile(SaveProfile(p), again).ok && Equal(p, again));
    CHECK(d.Die("enemy_archer").foundClues.size() == 2);

    Profile hub;
    CHECK(LoadProfile(kVersion1InHub, hub).ok && !hub.run.active && hub.deaths == 2 && hub.flags == (std::vector<std::string>{"flag_met_yoichi", "clue_ch1_nun_hint"}));
    RunDirector e(content, hub);
    CHECK(e.Begin("ch1", 1).ok);

    // A clue that was stored as a flag gets its new name too, and the one that no longer exists is dropped.
    std::string flagged = Body(kVersion1InHub);
    flagged.insert(flagged.find("\"flag_met_yoichi\""), "\"clue_ch1_red_bib\",\"clue_ch1_torn_register\",");
    CHECK(LoadProfile(Sign(flagged), hub).ok && hub.flags == (std::vector<std::string>{"clue_ch1_jizo_facing", "flag_met_yoichi", "clue_ch1_nun_hint"}));

    // Old saves are checked as strictly as new ones.
    std::size_t accepted = 0;
    const std::string old = kVersion1InRun;
    for (std::size_t i = 0; i < old.size(); ++i) { std::string text = old; text[i] = static_cast<char>(text[i] ^ 1); accepted += Load(text).ok; }
    CHECK(accepted == 0);
    std::string text = Body(old);
    CHECK(!Load(Sign(text.replace(text.find("\"depth\":6"), 9, "\"depth\":-6"))).ok);
    text = Body(old);
    CHECK(!Load(Sign(text.replace(text.find("\"version\":1"), 11, "\"version\":2"))).ok);   // the new fields are required in a new save
}

// A save of chapter 1 from before chapter 2 existed. Everything that it holds is still there, and it goes on exactly where it stood.
void TestVersion2() {
    const RunContent content = Content();
    Profile p;
    Result r = LoadProfile(kVersion2InRun, p);
    if (!r.ok) std::printf("version 2: %s\n", r.error.c_str());
    CHECK(r.ok && p.rank == Rank::Peasant && p.deaths == 1 && p.runs == 2 && p.unlockedChapters == std::vector<std::string>{"ch1"} && p.sinceInputSeconds == 2.5);
    CHECK(p.flags == (std::vector<std::string>{"flag_met_yoichi", "clue_ch1_well_rope"}) && p.seenLines == std::vector<std::string>{"line_hub_nun_water_01"});
    CHECK(p.times.size() == 1 && p.times[0].attempts == 2 && p.times[0].activeSeconds > 149.9 && p.times[0].pendingActive == 2.5 && !p.times[0].cleared);
    CHECK(p.run.active && p.run.seed == 0x15 && p.run.roomId == "room_ch1_river_ford" && p.run.depth == 5 && p.run.health == 71.5f && p.run.coins == 57 && p.run.activeTicks == 9000 && p.run.pendingTicks == 150.0);
    CHECK(p.run.boons == (std::vector<std::string>{"boon_split_guard", "boon_ferry_coin", "boon_backstab", "boon_dust_veil"}) && p.run.visitedRooms.size() == 5 && p.run.foundClues == std::vector<std::string>{"clue_ch1_well_rope"} && !p.run.rewardTaken);
    CHECK(p.lastRun.killedBy == "enemy_charger" && p.lastRun.depth == 2 && !p.lastRun.victory);
    // What it never knew is empty, which changes nothing in chapter 1.
    CHECK(p.run.risk.empty() && p.run.group == -1 && p.run.veteran == -1 && p.run.beats.empty() && !p.run.won && !p.run.killerMet && p.run.help == 0.0f && p.metEnemies.empty() && p.seenRooms.empty() && p.seenGroups.empty() && p.bossPhasesPassed.empty() && p.roster.empty());
    // The same run without a save in between: both stand before the same doors, with the same enemies and rewards.
    Profile straight;
    RunDirector d(content, straight), e(content, p);
    straight.SetFlag("flag_met_yoichi"); straight.SetFlag("clue_ch1_well_rope");
    CHECK(d.Begin("ch1", 0x15).ok);
    for (const std::string& room : std::vector<std::string>(p.run.visitedRooms)) CHECK(d.Enter(room).ok);
    straight.run.boons = p.run.boons;
    CHECK(d.Spawns() == e.Spawns() && d.Group() == e.Group() && d.Doors().size() == e.Doors().size() && d.Offers().size() == e.Offers().size());
    for (std::size_t i = 0; i < d.Doors().size(); ++i) CHECK(d.Doors()[i].roomId == e.Doors()[i].roomId && d.Doors()[i].rewardPreview == e.Doors()[i].rewardPreview);
    for (std::size_t i = 0; i < d.Offers().size(); ++i) CHECK(d.Offers()[i].id == e.Offers()[i].id);
    while (!e.Doors().empty()) CHECK(e.Enter(e.Doors()[0].roomId).ok);
    CHECK(e.DefeatBoss().victory && p.rank == Rank::Ashigaru && p.lastRun.depth == 9);

    Profile cleared, again;
    CHECK(LoadProfile(kVersion2Cleared, cleared).ok && !cleared.run.active && cleared.rank == Rank::Ashigaru && cleared.times.at(0).cleared && cleared.HasFlag("flag_ch1_cleared") && cleared.HasFlag("flag_ch1_spear_caught") && cleared.lastRun.victory && cleared.lastRun.activeTicks == 9150);
    CHECK(SaveProfile(cleared).find("\"version\":3") != std::string::npos && LoadProfile(SaveProfile(cleared), again).ok && Equal(cleared, again) && RunDirector(content, again).Begin("ch1", 1).ok);
    // With chapter 2 beside it, whoever has cleared chapter 1 goes on there, and nothing of what he had is lost by it.
    cleared.unlockedChapters.push_back("ch2");
    RunDirector on(Both(), cleared);
    CHECK(on.Begin("ch2", 8).ok && on.StartOffers().size() == 3 && on.Doors().size() == 1 && on.Doors()[0].roomId == "room_ch2_march_road" && on.Enter("room_ch2_march_road").ok && on.Plan().enemies.size() + on.Plan().waves.size() > 0);
    CHECK(LoadProfile(SaveProfile(cleared), again).ok && Equal(cleared, again) && again.run.group == on.Group() && again.run.beats.size() == 4 && again.HasFlag("flag_ch1_spear_caught") && again.times[0].cleared);
    // As strict as before, and the members that came later are required in a save of today.
    std::size_t accepted = 0;
    const std::string old = kVersion2InRun;
    for (std::size_t i = 0; i < old.size(); ++i) { std::string text = old; text[i] = static_cast<char>(text[i] ^ 1); accepted += Load(text).ok; }
    CHECK(accepted == 0);
    std::string text = Body(old);
    CHECK(Load(Sign(text.replace(text.find("\"version\":2"), 11, "\"version\":3"))).error.find("is missing") != std::string::npos);
    text = Body(old);
    CHECK(!Load(Sign(text.replace(text.find("\"depth\":5"), 9, "\"depth\":-5"))).ok);
}

// Quitting between runs must not make the story forget who won the last one.
void TestLastRunSurvivesQuitting() {
    const RunContent content = Content();
    Profile p; RunDirector d(content, p);
    d.Begin("ch1", 5);
    while (p.run.depth < 4) d.Enter(d.Doors()[0].roomId);
    const RunSummary death = d.Die("enemy_charger");
    Profile q;
    CHECK(LoadProfile(SaveProfile(p), q).ok && q.lastRun.killedBy == "enemy_charger" && q.lastRun.depth == 4 && q.lastRun.chapterId == "ch1" && !q.lastRun.victory && death.depth == 4);
    RunDirector e(content, q);
    e.Begin("ch1", 6);
    CHECK(q.lastRun.killedBy == "enemy_charger");                 // still needed for the talk before the boss
    while (!e.Doors().empty()) e.Enter(e.Doors()[0].roomId);
    e.DefeatBoss();
    Profile r;
    CHECK(LoadProfile(SaveProfile(q), r).ok && r.lastRun.victory && r.lastRun.killedBy.empty() && r.lastRun.depth == 9);
}

// A later version may leave out a room that an old save stands in. The player loses that run, not his game.
void TestRoomIsGone() {
    const RunContent content = Content();
    for (const char* room : {"room_ch1_was_removed", ""}) {
        Profile p; RunDirector d(content, p);
        d.Begin("ch1", 5); d.Enter(d.Doors()[0].roomId);
        p.run.roomId = room;                                       // empty: the first door has not been chosen yet
        Profile q;
        CHECK(LoadProfile(SaveProfile(p), q).ok && q.run.active);
        RunDirector e(content, q);
        const bool gone = *room != '\0';
        CHECK(e.Begin("ch1", 6).ok == gone && q.run.seed == (gone ? 6u : 5u) && q.runs == (gone ? 2 : 1));
        CHECK(e.Enter(e.Doors()[0].roomId).ok);
    }
}

// The loader keeps the beats on the depths before the boss, but a save is only text. It may name any other room as a beat that he has
// not seen, because somebody has changed it or because the room was a beat once. Such a name means nothing: every depth has the doors
// that it has without it.
void TestNotABeat() {
    const RunContent& content = Both();
    const ChapterDef& chapter = content.chapters.at(1);
    const auto way = [&](Profile p, const std::vector<std::string>& extra) {
        RunDirector begun(content, p);
        CHECK(begun.Begin("ch2", 12).ok);
        p.run.beats.insert(p.run.beats.end(), extra.begin(), extra.end());
        Profile loaded;
        CHECK(LoadProfile(SaveProfile(p), loaded).ok && loaded.run.beats == p.run.beats);
        RunDirector director(content, loaded);
        std::string all;
        for (std::vector<RoomChoice> doors = director.Doors(); !doors.empty(); doors = director.Doors()) {
            for (const RoomChoice& door : doors) all += door.roomId + " " + door.rewardPreview + " " + door.risk + " " + std::to_string(door.group) + ", ";
            all += "\n";
            CHECK(director.Enter(doors[0].roomId).ok);
        }
        CHECK(loaded.run.depth == chapter.roomsBeforeBoss + 1);
        return all;
    };
    Profile fresh = Ashigaru(), knows = Ashigaru();
    std::vector<std::string> others{"room_ch1_gonzo_camp", "room_ch2_was_removed"};
    for (const RoomDef& room : chapter.rooms) (room.beat ? knows.seenRooms : others).push_back(room.id);
    const std::string first = way(fresh, {}), later = way(knows, {});
    CHECK(first != later && others.size() == 2 + chapter.rooms.size() - 4);
    for (const std::string& id : others) CHECK(way(fresh, {id}) == first && way(knows, {id}) == later);       // room_ch2_gun_platform is behind the last depth
    CHECK(way(fresh, others) == first && way(knows, others) == later);
}

// What the game keeps as flags is free text, so notes of a newer build do not make a save unreadable, and old saves simply lack them.
void TestNotesAreFlags() {
    Profile p = Sample();
    for (const char* note : {"flag_victory_due", "flag_promotion_due", "flag_lesson_dodge", "flag_ch1_spear_stuck"}) p.SetFlag(note);
    Profile q;
    CHECK(LoadProfile(SaveProfile(p), q).ok && Equal(p, q) && q.HasFlag("flag_lesson_dodge"));
    CHECK(LoadProfile(kVersion1InHub, q).ok && !q.HasFlag("flag_lesson_dodge") && !q.HasFlag("flag_victory_due"));
}

void TestResume() {
    const RunContent content = Content();
    int wells = 0;
    for (std::uint64_t seed = 0; seed < 300; ++seed) {
        // The same run twice: once straight through, once saved and reloaded after every action.
        Profile a, b; RunDirector straight(content, a), resumed(content, b);
        const auto reload = [&] { Profile fresh; if (!LoadProfile(SaveProfile(b), fresh).ok || !Equal(fresh, b)) Problem("round trip failed in the middle of a run"); b = fresh; };
        straight.Begin("ch1", seed); resumed.Begin("ch1", seed); reload();
        while (true) {
            const auto x = straight.Doors(), y = resumed.Doors();
            if (x.size() != y.size()) { Problem("doors differ after a reload"); break; }
            if (x.empty()) break;
            const std::size_t pick = x.back().kind == RoomKind::Hidden ? x.size() - 1 : seed % x.size();
            straight.Enter(x[pick].roomId); resumed.Enter(y[pick].roomId); reload();
            for (const auto& room : content.chapters[0].rooms) if (room.id == a.run.roomId && room.kind != RoomKind::Hidden) for (const auto& clue : room.clueFlags) { CHECK(straight.FindClue(clue).ok && resumed.FindClue(clue).ok); reload(); }
            if (straight.Spawns() != resumed.Spawns()) Problem("spawns differ after a reload");
            const auto offers = straight.Offers();
            if (!offers.empty() && straight.Take(offers[0].id).ok) { if (!resumed.Take(offers[0].id).ok) Problem("offers differ after a reload"); reload(); }
        }
        CHECK(Equal(a, b) && a.run.depth == 9);
        wells += a.HasFlag("flag_ch1_dry_well_found");
        straight.DefeatBoss(); resumed.DefeatBoss(); reload();
        CHECK(Equal(a, b) && b.rank == Rank::Ashigaru);
    }
    CHECK(wells > 0);                                             // some of the runs took the detour
}
}  // namespace

int main() {
    TestRoundTrip();
    TestDamage();
    TestSignedButWrong();
    TestVersion1();
    TestVersion2();
    TestLastRunSurvivesQuitting();
    TestRoomIsGone();
    TestNotABeat();
    TestNotesAreFlags();
    TestResume();
    return Report("run_save");
}
