// The files of chapter 2 as they are shipped: what a typing mistake in one of them is answered with, that chapter 1 uses nothing of what was built for
// chapter 2, whose time runs when, and the "story" block of the text files.
//
// With the paths of files it tries only those, enemies and bosses, and says what is wrong with them:
//   out/tests/test_ch2_files Content/Data/enemies/chapter2.json
#include "Room.h"
#include "Shipped2.h"
#include <map>
using namespace room;

namespace {

JsonValue& Member(JsonValue& json, const std::string& key) {
    for (auto& [name, value] : json.object) if (name == key) return value;
    return json.object.emplace_back(key, JsonValue{}).second;
}
void Drop(JsonValue& json, const std::string& key) { std::erase_if(json.object, [&](const auto& member) { return member.first == key; }); }
JsonValue Number(double n) { JsonValue v; v.kind = JsonValue::Kind::Number; v.number = n; return v; }

const std::vector<JsonValue>& Listed(const char* file, const char* list) {
    static std::map<std::string, JsonValue> read;
    return read.try_emplace(file, Parse(ReadData(file))).first->second.Find(list)->array;
}
JsonValue Raw(const char* file, const char* list, std::string_view id) {
    for (const JsonValue& one : Listed(file, list)) if (one.Str("id", "") == id) return one;
    std::printf("  no %s in %s\n", std::string(id).c_str(), file); std::abort();
}

// Nothing that was built for chapter 2 is set in chapter 1, so chapter 1 cannot change with the code that reads it.
void ChapterOneUsesNoneOfIt() {
    for (const EnemyDef& def : Data().enemies) {
        CHECK(def.tuning.empty() && def.fighter.guardPostureScale == 1.0f && def.fighter.cover.hits == 0 && def.fighter.counter.from == 0 && def.fighter.downTicks == 0);
        for (const MoveDef& m : def.fighter.moves) CHECK(!m.blockOnly && m.blockScale == 1.0f && !m.unbroken && !m.harmsAll && m.innerRadius == 0.0f && m.push == 0.0f && m.hold == 0 && m.slow == 0 && !m.keepsGuard && m.blast.radius == 0.0f && m.breaks == 0);
    }
    CHECK(Data().gonzo.summon.state == "call_ashigaru" && Data().gonzo.tuning.empty() && !Data().gonzo.counterHint.empty() && Data().gonzo.members.empty());
}

// What a typing mistake in such a file is answered with.
template <class Def> void Refuses(Result (*load)(const JsonValue&, Def&), const JsonValue& json, const std::string& words) {
    Def def;
    const Result r = load(json, def);
    const bool good = !r.ok && r.error.find(words) != std::string::npos;
    CHECK(good);
    if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
}
void Refusals() {
    static constexpr const char* const kIds[] = {"enemy_shield_bearer", "enemy_musketeer", "enemy_bomber"};
    const auto enemy = [](std::size_t which, const auto& change) { JsonValue json = Raw("enemies/chapter2.json", "enemies", kIds[which]); change(json); return json; };
    const auto move = [](JsonValue& json, std::size_t which) -> JsonValue& { return Member(json, "moves").array.at(which); };
    Refuses(LoadEnemy, enemy(1, [](JsonValue& j) { Member(Member(j, "tuning"), "aim_tick") = Number(3); }), "tuning: nothing reads 'aim_tick'");
    Refuses(LoadEnemy, enemy(1, [](JsonValue& j) { Member(Member(j, "tuning"), "aim_ticks") = JsonValue{}; }), "tuning.aim_ticks: must be a number");
    Refuses(LoadEnemy, enemy(1, [](JsonValue& j) { Member(j, "moves").array.pop_back(); }), "a musketeer needs the move move_musketeer_butt");
    Refuses(LoadEnemy, enemy(2, [&](JsonValue& j) { Drop(Member(move(j, 0), "blast"), "radius"); }), "blast.radius: must be a number above 0");
    Refuses(LoadEnemy, enemy(2, [&](JsonValue& j) { Member(Member(move(j, 0), "blast"), "fuze") = Number(3); }), "blast.fuze: is not known here");
    Refuses(LoadEnemy, enemy(0, [&](JsonValue& j) { Member(move(j, 0), "guardOpen") = Number(41); }), "guardOpen: must not be longer than recovery");
    Refuses(LoadEnemy, enemy(0, [&](JsonValue& j) { Member(move(j, 0), "innerRadius") = Number(1.2); }), "innerRadius: must be smaller than range");
    Refuses(LoadEnemy, enemy(0, [](JsonValue& j) { Drop(Member(j, "cover"), "hits"); }), "cover.hits: needs a radius above 0 and at least 1 hit");

    // A name that nobody reads is a typing mistake, whether it stands in the fighter, in a move or in a phase.
    Refuses(LoadEnemy, enemy(0, [](JsonValue& j) { Member(j, "guardPostureScal") = Number(0.3); }), "guardPostureScal: is not known here");
    Refuses(LoadEnemy, enemy(1, [&](JsonValue& j) { Member(move(j, 0), "blockonly") = Number(1); }), "moves[0].blockonly: is not known here");
    Refuses(LoadEnemy, enemy(1, [&](JsonValue& j) { Member(move(j, 2), "role") = Number(1); }), "moves[2].role: is not known here");
    Refuses(LoadEnemy, enemy(1, [](JsonValue& j) { Member(j, "ground").string = "lanes"; }), "ground: must be lane, cover or hide");
    Refuses(LoadEnemy, enemy(0, [&](JsonValue& j) { Member(move(j, 0), "breaks") = Number(0.5); }), "moves[0].breaks: must be a whole number");

    const auto boss = [](const auto& change) { JsonValue json = Raw("bosses/chapter2.json", "bosses", "boss_gensai"); change(json); return json; };
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(Member(j, "tuning"), "ignite") = Number(3); }), "tuning: nothing reads 'ignite'");
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(Member(j, "phases").array.at(2), "moves").array.pop_back(); }), "'cannon_misfire' needs the move move_gensai_cannon in this phase");
    Refuses(LoadBoss, boss([](JsonValue& j) { Drop(Member(j, "summon"), "state"); }), "summon: no move has the role 'call'");
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(j, "members") = Number(2); }), "members:");
    Refuses(LoadBoss, boss([](JsonValue& j) { Drop(j, "counterHint"); }), "counterHint:");
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(j, "threatCost") = Number(3); }), "threatCost: is not known here");
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(Member(j, "moves").array.at(0), "harmAll") = Number(1); }), "moves[0].harmAll: is not known here");
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(Member(j, "phases").array.at(0), "temp") = Number(1); }), "phases[0].temp: is not known here");
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(Member(j, "summon"), "counts") = Number(1); }), "summon.counts: is not known here");
    Refuses(LoadBoss, boss([](JsonValue& j) { Member(Member(j, "phases").array.at(0), "mechanic").string = "volley"; }), "'volley' is not implemented");
}

// Chapter 2 opens when chapter 1 has been cleared, and the time at the ferry is its own from then on. A save file in which the group is not written goes on
// with the same enemies.
void WhoseTime() {
    const RunContent& content = shipped::Both();
    Profile profile;
    RunDirector director(content, profile);
    CHECK(ChapterOpen(content, profile, "ch1") && !ChapterOpen(content, profile, "ch2") && !ChapterOpen(content, profile, "ch9"));
    CHECK(ChapterInProgress(content, profile) == "ch1" && !director.Begin("ch2", 1).ok);
    profile = shipped::Ashigaru();
    CHECK(ChapterOpen(content, profile, "ch2") && ChapterInProgress(content, profile) == "ch2");
    PlayClock clock;
    for (int i = 0; i < 2; ++i) clock.Tick(profile, ChapterInProgress(content, profile), 1.0, true, false);
    CHECK(profile.times.size() == 2 && profile.times[1].id == "ch2" && profile.times[1].activeSeconds > 0.0 && profile.times[0].activeSeconds == 0.0);
    int fights = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        director.SetBaseHealth(110.0f);
        CHECK(director.Begin("ch2", seed).ok);
        if (const auto start = director.StartOffers(); !start.empty()) CHECK(director.TakeStart(start.front().id).ok);
        for (int step = 0; step < 6; ++step) {
            const std::vector<RoomChoice> doors = director.Doors();
            CHECK(!doors.empty() && director.Enter(doors[seed % doors.size()].roomId).ok);
            Profile loaded = profile;
            loaded.run.group = -1;
            CHECK(RunDirector(content, loaded).Group() == profile.run.group && RunDirector(content, loaded).Spawns() == director.Spawns());
            fights += profile.run.group >= 0;
        }
        director.Die("enemy_musketeer");
    }
    CHECK(fights > 100);
}

void Stories() {
    std::vector<ChapterStory> stories;
    for (const char* file : {"narrative/chapter1.json", "narrative/chapter2.json"}) Good(LoadChapterStory(Parse(ReadData(file)), stories));
    CHECK(stories.size() == 2 && stories[1].chapter == "ch2" && stories[1].bossSpeakers == (std::vector<std::pair<std::string, int>>{{"玄斋", 0}}));
    const ChapterStory& one = stories[0];
    CHECK(one.unmaskLine == "line_ch1_gonzo_defeat_06" && one.walkUp.size() == 2 && one.clues.size() == 3 && one.leaves.size() == 1 && one.goalFlag == "flag_ch1_goal" && one.revealLine.empty());
    const auto refuses = [](const std::string& text, const std::string& words) {
        std::vector<ChapterStory> out;
        const Result r = LoadChapterStory(Parse(R"({"story":)" + text + "}"), out);
        const bool good = !r.ok && r.error.find(words) != std::string::npos && out.empty();
        CHECK(good);
        if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
    };
    const std::string base = R"("chapter":"ch3","setOut":"走","setOutAgain":"再走")";
    refuses("3", "must be an object");
    refuses(R"({"chapter":"ch3"})", "setOut and setOutAgain are required");
    refuses("{" + base + R"(,"goal":"找人"})", "only go together");
    const std::string goal = base + R"(,"goalFlag":"flag_x","goal":"找人")";
    refuses("{" + goal + R"(,"nextGoal":"回家"})", "nextGoal and nextGoalFlag only go together");
    refuses("{" + goal + R"(,"nextGoalFlag":"flag_y"})", "nextGoal and nextGoalFlag only go together");
    refuses("{" + goal + R"(,"nextGoalFlag":"flag_y","nextGoal":3})", "'nextGoal' has the wrong type or value");
    refuses("{" + goal + R"(,"nextGoalFlag":"y","nextGoal":"回家"})", "'nextGoalFlag' has the wrong type or value");
    refuses("{" + goal + R"(,"nextGoalFlag":"flag_x","nextGoal":"回家"})", "has a flag of its own");
    refuses("{" + base + R"(,"nextGoalFlag":"flag_y","nextGoal":"回家"})", "follows a goal");
    refuses("{" + base + R"(,"walksUp":["柊木"]})", "unknown member 'walksUp'");
    refuses("{" + base + R"(,"revealLine":3})", "'revealLine' has the wrong type or value");
    refuses("{" + base + R"(,"turnLine":3})", "'turnLine' has the wrong type or value");
    refuses("{" + base + R"(,"darkLine":["line_a"]})", "'darkLine' has the wrong type or value");
    refuses("{" + base + R"(,"fleeLines":"line_a"})", "'fleeLines' has the wrong type or value");
    refuses("{" + base + R"(,"bossSpeakers":{"玄斋":-1}})", "'bossSpeakers' has the wrong type or value");
    refuses("{" + base + R"(,"clues":{"clue_x":{"see":"看"}}})", "'clues' has the wrong type or value");
    std::vector<ChapterStory> twice;
    CHECK(LoadChapterStory(Parse(R"({"story":{)" + base + "}}"), twice).ok && !LoadChapterStory(Parse(R"({"story":{)" + base + "}}"), twice).ok && twice.size() == 1);
    CHECK(LoadChapterStory(Parse(R"({"lines":[]})"), twice).ok && twice.size() == 1);

    // What he wants: nothing before the story has told it, then the first, then the other one, and nothing when it is done. The second flag alone says nothing.
    std::vector<ChapterStory> told;
    Good(LoadChapterStory(Parse(R"({"story":{)" + goal + R"(,"nextGoalFlag":"flag_y","nextGoal":"回家"}})"), told));
    Good(LoadChapterStory(Parse(R"({"story":{"chapter":"ch4","setOut":"走","setOutAgain":"再走","goalFlag":"flag_x","goal":"找人"}})"), told));
    CHECK(told[0].nextGoalFlag == "flag_y" && told[0].nextGoal == "回家" && told[1].nextGoalFlag.empty());
    const auto now = [&told](std::size_t which, const std::vector<std::string>& flags) { Profile profile; for (const auto& flag : flags) profile.SetFlag(flag); return GoalNow(told[which], profile); };
    CHECK(now(0, {}).empty() && now(0, {"flag_x"}) == "找人" && now(0, {"flag_y"}).empty());
    CHECK(now(0, {"flag_x", "flag_y"}) == "回家" && now(0, {"flag_x", "flag_ch4_cleared"}) == "找人");
    CHECK(now(0, {"flag_x", "flag_ch3_cleared"}).empty() && now(0, {"flag_x", "flag_y", "flag_ch3_cleared"}).empty());
    CHECK(now(1, {"flag_x", "flag_y"}) == "找人");
    CHECK(GoalNow(ChapterStory{}, Profile{}).empty());
}

int Try(const char* path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    JsonValue json;
    const Result parsed = in.good() ? ParseJson(text.str(), json) : Result::Fail("cannot be read");
    int bad = parsed.ok ? 0 : 1;
    if (!parsed.ok) std::printf("%s: %s\n", path, parsed.error.c_str());
    const auto each = [&](const char* list, const auto& load) {
        const JsonValue* found = json.Find(list);
        if (!found) return;
        for (const JsonValue& one : found->array) {
            const Result r = load(one);
            bad += r.ok ? 0 : 1;
            std::printf("%s: %s\n", one.Str("id", "without an id").c_str(), r.ok ? "good" : r.error.c_str());
        }
    };
    each("enemies", [](const JsonValue& one) { EnemyDef def; return LoadEnemy(one, def); });
    each("bosses", [](const JsonValue& one) { BossDef def; return LoadBoss(one, def); });
    return bad;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) {
        int bad = 0;
        for (int i = 1; i < argc; ++i) bad += Try(argv[i]);
        return bad ? 1 : 0;
    }
    ChapterOneUsesNoneOfIt();
    Refusals();
    WhoseTime();
    Stories();
    return Report("ch2_files");
}
