// The rules of chapter 2's run one by one: what the loader refuses, and what a thousand careers would only show by chance. DESIGN.md 1.4 and 5.1.
#include "Shipped2.h"
#include <map>
#include <set>
using namespace shipped;

namespace {

bool In(const std::vector<std::string>& list, const std::string& id) { return std::find(list.begin(), list.end(), id) != list.end(); }
std::string Text2() { return ReadData("run/chapter2.json"); }
std::string With(std::string text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    if (at == std::string::npos) { std::printf("  '%s' is not in run/chapter2.json\n", from.c_str()); CHECK(false); return text; }
    return text.replace(at, from.size(), to);
}
void Refused(const std::string& text, const std::string& words) {
    const JsonValue json = Parse(text);
    RunContent out;
    const Result r = LoadBoth(out, &json);
    const bool good = !r.ok && r.error.find(words) != std::string::npos && out.chapters.empty();
    CHECK(good);
    if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
}
void Refuses(const std::string& from, const std::string& to, const std::string& words) { Refused(With(Text2(), from, to), words); }
RunContent Changed(const std::string& text) { RunContent out; const JsonValue json = Parse(text); Good(LoadBoth(out, &json)); return out; }

void Loader() {
    const std::string budgets = "[5, 6, 7, 7, 8, 7, 8, 8, 8]", first = "\"deck\": [\n";
    Refuses(budgets, "[5, 6, 7]", "ch2: budgets must be 9 whole numbers");
    Refuses(budgets, "[5, 6, 7, 7, 8, 7, 8, 8, 0]", "ch2: budgets must be 9 whole numbers");
    Refuses(budgets, "[5, 6, 7, 7, 8, 7, 8, 8, 1.5]", "ch2: budgets must be 9 whole numbers");
    Refuses(budgets, "7", "ch2: budgets must be 9 whole numbers");
    Refuses("\"halfDepth\": 6", "\"halfDepth\": 9", "halfDepth must be a whole number from 1 to 8");
    Refuses("\"hardHeal\": 25", "\"hardHeal\": 0", "hardHeal must be a whole number from 1 to 1000");
    for (const auto& [text, words] : std::map<std::string, std::string>{{"", "ch2: has a hardHeal, but doorText has no \"hard\""}, {"\"hard\": \"{reward}\",", "doorText: hard must contain {health}"}, {"\"hard\": \"{health}\",", "doorText: hard must contain {reward}"}}) {
        std::string doors = ReadData("run/doors.json");
        const std::size_t at = doors.find("\"hard\"");
        doors = doors.substr(0, at) + text + doors.substr(doors.find('\n', at));
        RunContent out;
        const Result r = LoadRunContent({Parse(doors), Parse(ReadData("run/chapter1.json")), Parse(Text2()), Parse(ReadData("run/boons_peasant.json"))}, Catalog2(), out);
        CHECK(!r.ok && r.error.find(words) != std::string::npos);
    }
    Refuses(first, first + "[\"enemy_ghost\"],", "ch2 deck 1: unknown enemy enemy_ghost");
    Refuses(first, first + "[\"enemy_ashigaru_swarmer\"],", "ch2 deck 1: costs 1 and fits no room by ground and budget");
    Refuses(first, first + "[\"enemy_charger\", \"enemy_charger\", \"enemy_charger\"],", "ch2 deck 1: costs 9 and fits no room by ground and budget");
    Refuses(first, first + "[],", "deck must hold non-empty lists of enemies");
    Refuses("[\"enemy_charger\"]", "[\"enemy_charger\", \"enemy_charger\"]", "room_ch2_march_road: group 1 costs 6, more than the threatBudget");
    Refuses("\"threatBudget\": 6, \"ground\": [\"lane\", \"cover\"]", "\"threatBudget\": 6, \"ground\": [\"lane\"]", "room_ch2_lime_slope: enemy_musketeer in group 1 needs the ground cover");
    Refuses("\"ground\": [\"lane\"]", "\"ground\": [\"mud\"]", "ground must be lane, cover or hide, not mud");
    Refuses("\"id\": \"risk_three\"", "\"id\": \"risk_rain\"", "risks: the game does not know risk_rain");
    Refuses("\"id\": \"risk_three\"", "\"id\": \"risk_veteran\"", "risks: risk_veteran is there twice");
    Refuses("\"text\": \"三人齐上\"", "\"text\": \"\"", "risks: text must be a non-empty string");
    Refuses("\"kind\": \"combat\"", "\"beat\": true, \"kind\": \"combat\"", "room_ch2_drill_yard: only a story room can be a beat");
    Refuses("\"depthMin\": 4, \"depthMax\": 5", "\"depthMin\": 1, \"depthMax\": 5", "another beat begins at depth 1 already");
    Refuses("\"depthMin\": 9, \"depthMax\": 9, \"threatBudget\": 8, \"ground\": [\"cover\"], \"beat\": true", "\"depthMin\": 0, \"depthMax\": 9, \"threatBudget\": 8, \"ground\": [\"cover\"], \"beat\": true", "a beat must begin at a depth from 1 to 9");
    Refuses("\"beat\": true", "\"beat\": true, \"requiresFlag\": \"flag_x\"", "a beat comes to everybody");
    // The shop could only be where the copy house stands while nobody has seen that.
    Refuses("\"heals\": 200, \"healsText\": \"先养好伤\"", "\"heals\": 200", "room_ch2_gun_platform: healsText must be a non-empty string");
    Refuses("\"heals\": 200, ", "", "room_ch2_gun_platform: heals must be a whole number from 1 to 999");
    Refuses("\"heals\": 200, ", "\"heals\": 0, ", "room_ch2_gun_platform: heals must be a whole number from 1 to 999");
    Refuses("\"beat\": true", "\"beat\": true, \"heals\": 5, \"healsText\": \"x\"", "only a boss room heals him before he goes in");
    Refuses("\"kind\": \"shop\", \"depthMin\": 3, \"depthMax\": 5", "\"kind\": \"shop\", \"depthMin\": 4, \"depthMax\": 4", "room_ch2_quartermaster finds no place beside the beats");
    std::string text = Text2();
    const std::size_t range = text.find("\"room_ch2_range\""), groups = text.find("\"groups\"", range), encounter = text.find("\"encounter\"", range);
    Refused(text.substr(0, groups) + "\"enemies\": [\"enemy_musketeer\"], " + text.substr(encounter), "room_ch2_range: needs groups: somebody has to come");
}

// Goes to a depth by the first door each time and reports what stood there on the way.
template <typename F> void Walk(RunDirector& director, Profile& profile, int depth, F&& at) {
    while (profile.run.depth < depth) {
        const auto doors = director.Doors();
        at(profile.run.depth + 1, doors);
        if (!Good(director.Enter(doors.at(profile.run.depth % 2 ? doors.size() - 1 : 0).roomId))) return;
        director.FightWon();
    }
}

// A beat that is only there to be told: it comes back to those who play a chapter again that they have finished, as one door among others.
void ToldBeats() {
    std::string text = Text2();
    const std::size_t at = text.find("\"room_ch2_copy_house\""), budget = text.find("\"threatBudget\": 6", at), end = text.find("]]}", at);
    text = text.substr(0, budget) + "\"threatBudget\": 0, \"beat\": true}" + text.substr(end + 3);
    const RunContent content = Changed(text);
    int before = 0, after = 0, alone = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed) {
        Profile profile = Ashigaru();
        RunDirector director(content, profile);
        const auto count = [&](int& times) { return [&](int, const std::vector<RoomChoice>& doors) { for (const RoomChoice& d : doors) if (d.roomId == "room_ch2_copy_house") { ++times; alone += doors.size() == 1; } }; };
        int first = 0;
        CHECK(director.Begin("ch2", seed).ok);
        Walk(director, profile, 5, count(first));
        CHECK(first == 1 && In(profile.seenRooms, "room_ch2_copy_house"));
        (void)director.Die("enemy_charger");
        CHECK(director.Begin("ch2", seed + 1000).ok);
        Walk(director, profile, 9, count(before));
        (void)director.Enter("room_ch2_gun_platform");
        CHECK(director.DefeatBoss().victory);
        CHECK(director.Begin("ch2", seed + 2000).ok);
        Walk(director, profile, 6, count(after));
    }
    CHECK(before == 0 && after == 200 && alone == 200);           // alone only the first time
}

// Falling in a room is not the same as having seen it.
void DiesInABeat() {
    Profile profile = Ashigaru();
    RunDirector director(Both(), profile);
    for (int run = 0; run < 3; ++run) {
        CHECK(director.Begin("ch2", 40 + static_cast<std::uint64_t>(run)).ok && director.Doors().size() == 1 && director.Doors()[0].roomId == "room_ch2_march_road");
        CHECK(director.Enter("room_ch2_march_road").ok && director.FightWon() == 0.0f);
        (void)director.Die("enemy_charger");
        CHECK(profile.seenRooms.empty());
    }
    CHECK(director.Begin("ch2", 50).ok && director.Enter("room_ch2_march_road").ok && director.Enter(director.Doors()[0].roomId).ok && In(profile.seenRooms, "room_ch2_march_road"));
    (void)director.Die("");
    CHECK(director.Begin("ch2", 51).ok && director.Doors().size() > 1);
}

void Fails() {
    Profile profile = Ashigaru();
    RunDirector director(Both(), profile);
    CHECK(ChapterFails(profile, "ch1") == 0 && ChapterFails(profile, "ch2") == 0 && HelpingHand(Both(), profile, "ch2") == 0.0f);
    const std::vector<float> expected{0, 0, 0, 4, 8, 12, 16, 20, 24, 24, 24};
    for (std::size_t failed = 1; failed <= expected.size(); ++failed) {
        director.SetBaseHealth(110, HelpingHand(Both(), profile, "ch2"));
        CHECK(director.Begin("ch2", failed).ok && ChapterFails(profile, "ch2") == static_cast<int>(failed) - 1);       // the run he is on is no failure yet
        const float help = HelpingHand(Both(), profile, "ch2");
        (void)director.Die("");
        CHECK(ChapterFails(profile, "ch2") == static_cast<int>(failed) && ChapterFails(profile, "ch1") == 0);
        CHECK(profile.lastRun.help == help && HelpingHand(Both(), profile, "ch2") == expected[failed - 1]);
    }
    CHECK(HelpingHand(Both(), profile, "ch1") == 0.0f && HelpingHand(Both(), profile, "ch9") == 0.0f);
    // The switch in the settings is off: the engine passes no help, and the run has none.
    director.SetBaseHealth(110);
    CHECK(director.Begin("ch2", 99).ok && profile.run.health == 110.0f && profile.run.help == 0.0f);
}

// However often he falls in the first chapter, he begins with the health of his rank, whether chapter 2 is loaded beside it or not.
void NoHelpInTheFirstChapter() {
    for (const RunContent* content : {&Both(), &Content()}) {
        Profile profile;
        RunDirector director(*content, profile);
        for (int failed = 0; failed < 12; ++failed) {
            CHECK(ChapterFails(profile, "ch1") == failed && HelpingHand(*content, profile, "ch1") == 0.0f);
            director.SetBaseHealth(100, HelpingHand(*content, profile, "ch1"));
            CHECK(director.Begin("ch1", static_cast<std::uint64_t>(failed)).ok && profile.run.health == 100.0f && profile.run.help == 0.0f && director.BaseHealth() == 100.0f);
            (void)director.Die("");
        }
    }
}

// The cap of a rest and of the health for a won risk is the health he begins with, with the help in it.
void BaseHealth() {
    Profile profile = Ashigaru();
    RunDirector director(Both(), profile);
    director.SetBaseHealth(110);
    CHECK(director.Begin("ch2", 3).ok && profile.run.health == 110.0f);
    Walk(director, profile, 7, [](int, const auto&) {});
    int rests = 0;
    for (std::uint64_t seed = 1; seed <= 60; ++seed) {
        Profile p = Ashigaru();
        p.seenRooms = {"room_ch2_march_road", "room_ch2_copy_house", "room_ch2_range", "room_ch2_sugino"};
        p.metEnemies = {"enemy_musketeer", "enemy_shield_bearer", "enemy_bomber"};
        RunDirector d(Both(), p);
        const float help = seed % 2 ? 0.0f : 8.0f;
        d.SetBaseHealth(110, help);
        CHECK(d.Begin("ch2", seed).ok);
        while (p.run.depth < 9) {
            const auto doors = d.Doors();
            const auto rest = std::find_if(doors.begin(), doors.end(), [](const RoomChoice& c) { return c.kind == RoomKind::Rest; });
            p.run.health = seed % 3 ? 95.0f : 40.0f;
            CHECK(d.Enter(rest != doors.end() ? rest->roomId : doors[0].roomId).ok);
            if (rest == doors.end()) continue;
            ++rests;
            CHECK(p.run.health == (seed % 3 ? std::min(125.0f, 110.0f + help) : 70.0f));
        }
    }
    CHECK(rests == 60);
}

// Before Gensai he rests until dawn, and the door says so. Nobody loses health by it, and the boss of chapter 1 is met as he was.
void HealsBeforeTheBoss() {
    const auto arrive = [](std::string_view chapter, Profile& profile, float health, const std::vector<std::string>& boons, float help) {
        RunDirector director(Both(), profile);
        director.SetBaseHealth(110, help);
        CHECK(director.Begin(chapter, 11).ok);
        profile.run.boons = boons;
        Walk(director, profile, chapter == "ch1" ? 8 : 9, [](int, const auto&) {});
        profile.run.health = health;
        const std::vector<RoomChoice> doors = director.Doors();
        CHECK(doors.size() == 1 && doors[0].kind == RoomKind::Boss && director.Enter(doors[0].roomId).ok);
        return std::pair(doors[0].rewardPreview, profile.run.health);
    };
    for (const float health : {1.0f, 37.0f, 110.0f}) { Profile profile = Ashigaru(); CHECK(arrive("ch2", profile, health, {}, 0) == std::pair(std::string("晋升：武士·先养好伤"), 110.0f)); }
    { Profile profile = Ashigaru(); CHECK(arrive("ch2", profile, 20, {"boon_jizo_bib"}, 8).second == 138.0f); }                     // with what a boon and the helping hand add
    { Profile profile = Ashigaru(); CHECK(arrive("ch2", profile, 150, {}, 0).second == 150.0f); }                                   // never less than before
    { Profile profile = Ashigaru(); profile.rank = Rank::Samurai; CHECK(arrive("ch2", profile, 20, {}, 0) == std::pair(std::string("再战·先养好伤"), 110.0f)); }
    { Profile profile; CHECK(arrive("ch1", profile, 20, {}, 0) == std::pair(std::string("晋升：足轻"), 20.0f)); }
}

void StartBoons() {
    Profile peasant;
    RunDirector first(Both(), peasant);
    CHECK(first.Begin("ch1", 5).ok && first.StartOffers().empty() && !first.TakeStart("boon_split_guard").ok);        // chapter 1 has no such choice
    Profile profile = Ashigaru();
    RunDirector director(Both(), profile);
    CHECK(director.StartOffers().empty() && !director.TakeStart("").ok);                                              // there is no run
    CHECK(director.Begin("ch2", 5).ok);
    const auto offers = director.StartOffers();
    CHECK(offers.size() == 3 && director.StartOffers()[2].id == offers[2].id && !director.TakeStart("boon_nothing").ok);
    for (const BoonDef& b : offers) CHECK(b.description == BoonText(Both(), profile, b));
    Profile again;
    CHECK(LoadProfile(SaveProfile(profile), again).ok && RunDirector(Both(), again).StartOffers().size() == 3 && RunDirector(Both(), again).StartOffers()[0].id == offers[0].id);
    CHECK(director.TakeStart(offers[1].id).ok && profile.run.boons == std::vector<std::string>{offers[1].id} && director.StartOffers().empty());
    CHECK(LoadProfile(SaveProfile(profile), again).ok && RunDirector(Both(), again).StartOffers().empty());
    (void)director.Die("");
    CHECK(director.Begin("ch2", 6).ok && director.StartOffers().size() == 3 && director.Enter("room_ch2_march_road").ok && director.StartOffers().empty());     // too late
}

// The door names only schools that have something for this rank.
void Schools() {
    std::vector<JsonValue> files;
    for (const char* name : {"boons_ashigaru", "boons_peasant", "chapter1", "chapter2", "doors"}) files.push_back(Parse(ReadData("run/" + std::string(name) + ".json")));
    files.push_back(Parse(R"({"boons": [{"id": "boon_test_later", "name": "后来的", "school": "later", "rarity": 0, "minRank": "samurai", "description": "x", "behaviour": ")" + Both().boons[0].behaviour + "\"}]}"));
    RunContent content;
    Good(LoadRunContent(files, Catalog2(), content));
    int ashigaru = 0, samurai = 0;
    for (const Rank rank : {Rank::Ashigaru, Rank::Samurai}) for (std::uint64_t seed = 1; seed <= 300; ++seed) {
        Profile profile = Ashigaru();
        profile.rank = rank;
        RunDirector director(content, profile);
        CHECK(director.Begin("ch2", seed).ok);
        Walk(director, profile, 5, [&](int, const auto& doors) { for (const RoomChoice& d : doors) if (d.rewardPreview.find("later") != std::string::npos) ++(rank == Rank::Ashigaru ? ashigaru : samurai); });
    }
    CHECK(ashigaru == 0 && samurai > 0);
}

// Health for a won risk or elite room comes once, whatever is saved and loaded in between, and the choice behind both is richer. The door says how much.
void WonRisks() {
    std::map<bool, std::pair<int, int>> rare;                     // risk or not: boons shown, and how many of them are above the plain ones
    int heals = 0, elites = 0;
    const std::string promise = "·打赢恢复 25 点生命";
    for (std::uint64_t seed = 1; seed <= 600; ++seed) {
        Profile profile = Ashigaru();
        profile.seenRooms = {"room_ch2_march_road", "room_ch2_copy_house", "room_ch2_range", "room_ch2_sugino"};
        profile.metEnemies = {"enemy_musketeer", "enemy_shield_bearer", "enemy_bomber"};
        RunDirector director(Both(), profile);
        director.SetBaseHealth(110);
        CHECK(director.Begin("ch2", seed).ok);
        while (profile.run.depth < 9) {
            const auto doors = director.Doors();
            const auto risky = std::find_if(doors.begin(), doors.end(), [](const RoomChoice& c) { return !c.risk.empty(); });
            const auto plain = std::find_if(doors.begin(), doors.end(), [](const RoomChoice& c) { return c.kind == RoomKind::Combat; }), elite = std::find_if(doors.begin(), doors.end(), [](const RoomChoice& c) { return c.kind == RoomKind::Elite; });
            for (const RoomChoice& d : doors) {
                const std::size_t said = d.rewardPreview.find(promise);
                CHECK((said != std::string::npos) == (d.kind == RoomKind::Elite || !d.risk.empty()) && (said == std::string::npos || (said > 0 && said + promise.size() == d.rewardPreview.size())));
            }
            if (elite != doors.end() && seed % 3 == 0) {          // 强敌: the same, also without a risk on the door
                const std::string says = elite->rewardPreview, id = elite->roomId;
                CHECK(says.find("强敌·") == 0 && director.Enter(id).ok);
                profile.run.health = 104.0f - static_cast<float>(seed % 2) * 60.0f;
                CHECK(director.FightWon() == (seed % 2 ? 25.0f : 6.0f) && director.FightWon() == 0.0f);
                ++elites;
                continue;
            }
            const bool risk = risky != doors.end();
            const RoomChoice door = risk ? *risky : *plain;
            CHECK(director.Enter(door.roomId).ok);
            if (door.kind != RoomKind::Combat || profile.run.depth < 3) continue;
            for (const BoonDef& b : director.Offers()) { ++rare[risk].first; rare[risk].second += b.rarity > 0; }
            if (!risk) { CHECK(director.FightWon() == 0.0f); continue; }
            profile.run.health = seed % 2 ? 60.0f : 104.0f;
            CHECK(director.FightWon() == (seed % 2 ? 25.0f : 6.0f));
            ++heals;
            Profile again;
            CHECK(LoadProfile(SaveProfile(profile), again).ok && RunDirector(Both(), again).FightWon() == 0.0f);
        }
    }
    const double with = 1.0 * rare[true].second / rare[true].first, without = 1.0 * rare[false].second / rare[false].first;
    std::printf("  above plain: %.0f%% of the boons after a risk, %.0f%% after another fight; %d risks won\n", 100 * with, 100 * without, heals);
    CHECK(heals > 500 && elites > 50 && with > without * 1.5);
    Profile none;
    CHECK(RunDirector(Both(), none).FightWon() == 0.0f && none.metEnemies.empty() && RunDirector(Both(), none).Plan().enemies.empty());
}

// Seven bodies on the screen are the most: the others of a big group come when nearly all have fallen.
void BigGroup() {
    const std::string eight = "[\"enemy_ashigaru_swarmer\"" + [] { std::string more; for (int i = 0; i < 7; ++i) more += ", \"enemy_ashigaru_swarmer\""; return more; }() + "]";
    std::string text = Text2();
    const std::size_t at = text.find("\"groups\": [", text.find("\"room_ch2_sugino\"")) + 11, end = text.find("]]", at) + 1;
    const RunContent content = Changed(text.substr(0, at) + eight + text.substr(end));
    Profile profile = Ashigaru();
    RunDirector director(content, profile);
    CHECK(director.Begin("ch2", 4).ok);
    Walk(director, profile, 9, [](int, const auto&) {});
    const FightPlan plan = director.Plan();
    CHECK(profile.run.roomId == "room_ch2_sugino" && director.Spawns().size() == 8 && plan.enemies.size() == 6 && plan.waves.size() == 1 && plan.waves[0].enemies.size() == 2 && plan.waves[0].whenLeft == 1);
}

// Chapter 1 loaded beside chapter 2 is the one it was: no risk, no veteran, no group, and nothing is taken away because he has not met it.
void FirstChapterUntouched() {
    for (std::uint64_t seed = 1; seed <= 200; ++seed) {
        Profile alone, beside;
        alone.lastRun.killedBy = beside.lastRun.killedBy = "enemy_charger";
        RunDirector a(Content(), alone), b(Both(), beside);
        CHECK(a.Begin("ch1", seed).ok && b.Begin("ch1", seed).ok);
        while (alone.run.depth < 9) {
            const auto x = a.Doors(), y = b.Doors();
            CHECK(x.size() == y.size() && !x.empty());
            for (std::size_t i = 0; i < x.size(); ++i) CHECK(x[i].roomId == y[i].roomId && x[i].rewardPreview == y[i].rewardPreview && y[i].risk.empty() && y[i].group == -1);
            CHECK(a.Enter(x[0].roomId).ok && b.Enter(x[0].roomId).ok && a.Spawns() == b.Spawns() && b.Plan().veteran == -1 && b.Plan().waves.empty() && b.FightWon() == 0.0f);
            const auto p = a.Offers(), q = b.Offers();
            CHECK(p.size() == q.size());
            for (std::size_t i = 0; i < p.size(); ++i) CHECK(p[i].id == q[i].id && q[i].description == Boon(Both(), q[i].id).description);
        }
    }
}

}  // namespace

int main() {
    Loader();
    ToldBeats();
    DiesInABeat();
    Fails();
    NoHelpInTheFirstChapter();
    BaseHealth();
    HealsBeforeTheBoss();
    StartBoons();
    Schools();
    WonRisks();
    BigGroup();
    FirstChapterUntouched();
    return Report("run_chapter2_rules");
}
