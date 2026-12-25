// Rules of LoadLines, SelectScene and MarkSeen, on small hand-made data.
#include "Check.h"
#include "Hata/Narrative.h"
using namespace hata;

static LineDef Line(const char* id, int priority = 0, const char* next = "") {
    LineDef line;
    line.id = id; line.speaker = "寂舟"; line.text = "渡口。"; line.scene = "hub"; line.priority = priority; line.next = next;
    return line;
}
static std::string Ids(const std::vector<const LineDef*>& shown) {
    std::string out;
    for (const LineDef* line : shown) out += (out.empty() ? "" : " ") + line->id;
    return out;
}
static std::string Pick(const std::vector<LineDef>& lines, const Profile& profile = {}, const RunSummary& last = {}, std::string_view scene = "hub") {
    return Ids(SelectScene(lines, profile, last, scene));
}
static Result Load(const std::string& text, std::vector<LineDef>& out) {
    JsonValue json;
    CHECK(ParseJson(text, json).ok);
    return LoadLines(json, out);
}
static std::string Wrap(const std::string& members) { return R"({"lines":[{"id":"line_a","speaker":"寂舟","text":"水","scene":"hub")" + members + "}]}"; }

static void Selection() {
    std::vector<LineDef> lines{Line("low", 1), Line("high", 5, "high2"), Line("high2", 99), Line("tie", 5)};
    CHECK(Pick(lines) == "high high2");                  // a continuation never opens a talk, whatever its priority
    CHECK(Pick(lines, {}, {}, "intro").empty());
    CHECK(Pick({}).empty());

    Profile profile;
    CHECK(Pick(lines, profile) == Pick(lines, profile));   // selecting does not use up a line
    std::string heard;
    for (int i = 0; i < 4; ++i) { const auto shown = SelectScene(lines, profile, {}, "hub"); heard += Ids(shown) + "|"; MarkSeen(shown, profile); }
    CHECK(heard == "high high2|tie|low||");
}

static void Conditions() {
    LineDef line = Line("x");
    line.needsFlags = {"flag_a"}; line.blocksFlags = {"flag_b"};
    Profile profile;
    CHECK(Pick({line}, profile).empty());
    profile.SetFlag("flag_a");
    CHECK(Pick({line}, profile) == "x");
    profile.SetFlag("flag_b");
    CHECK(Pick({line}, profile).empty());

    line = Line("x"); line.minDeaths = 2; line.maxDeaths = 3;
    for (int deaths = 0; deaths < 6; ++deaths) { Profile p; p.deaths = deaths; CHECK(Pick({line}, p).empty() == (deaths < 2 || deaths > 3)); }

    line = Line("x"); line.killedBy = "enemy_archer";
    RunSummary last;
    CHECK(Pick({line}, {}, last).empty());
    last.killedBy = "boss_gonzo";
    CHECK(Pick({line}, {}, last).empty());
    last.killedBy = "enemy_archer";
    CHECK(Pick({line}, {}, last) == "x");

    line = Line("x"); line.chapter = "ch1";
    CHECK(Pick({line}) == "x");                          // a new game is in chapter one
    last = {}; last.chapterId = "ch2";
    CHECK(Pick({line}, {}, last).empty());
    Profile running; running.run.active = true; running.run.chapterId = "ch1";
    CHECK(Pick({line}, running, last) == "x");           // the run being played wins over the last one
    Profile later; later.unlockedChapters = {"ch1", "ch2"};
    CHECK(Pick({line}, later).empty());

    line = Line("x"); line.needsFlags = {"clue_a"};
    last = {}; last.foundClues = {"clue_a"};
    CHECK(Pick({line}, {}, last) == "x");
    Profile finding; finding.run.foundClues = {"clue_a"};
    CHECK(Pick({line}, finding) == "x");
}

static void PlaceDepthAndRank() {
    LineDef line = Line("x");
    line.roomIds = {"room_well", "room_ford"};
    Profile profile;
    CHECK(Pick({line}, profile).empty());                // at the ferry there is no room
    profile.run.active = true;
    for (const char* room : {"room_ford", "room_well", "room_gate"}) { profile.run.roomId = room; CHECK(Pick({line}, profile).empty() == (profile.run.roomId == "room_gate")); }

    line = Line("x"); line.minDepth = 4; line.maxDepth = 6;
    for (int depth = 0; depth < 10; ++depth) {
        const bool inside = depth >= 4 && depth <= 6;
        RunSummary last; last.depth = depth;
        CHECK(Pick({line}, {}, last).empty() == !inside);   // at the ferry the run that just ended counts
        last.depth = 5; profile.run.depth = depth;
        CHECK(Pick({line}, profile, last).empty() == !inside);   // during a run only that run counts
    }

    line = Line("x"); line.minRank = Rank::Samurai;
    for (int rank = 0; rank < 5; ++rank) { Profile p; p.rank = static_cast<Rank>(rank); CHECK(Pick({line}, p).empty() == (rank < 2)); }

    line = Line("x"); line.needsFlags = {"fact_last_victory"};
    RunSummary last;
    CHECK(Pick({line}, {}, last).empty());
    last.victory = true;
    CHECK(Pick({line}, {}, last) == "x");
}

static void Links() {
    // Loops cannot be loaded, but a hand-built list must still end.
    CHECK(Pick({Line("a", 0, "b"), Line("b", 0, "a")}) == "a b");
    CHECK(Pick({Line("a", 0, "a")}) == "a");
    CHECK(Pick({Line("in", 0, "a"), Line("a", 9, "b"), Line("b", 9, "a")}) == "in a b");
    CHECK(Pick({Line("a", 0, "missing")}) == "a");
    CHECK(Pick({Line("b", 9), Line("a", 0, "b")}) == "a b");   // file order does not matter

    std::vector<LineDef> optional{Line("a", 0, "b"), Line("b", 0, "c"), Line("c")};
    optional[1].needsFlags = {"flag_a"};
    CHECK(Pick(optional) == "a c");
    Profile profile;
    profile.SetFlag("flag_a");
    CHECK(Pick(optional, profile) == "a b c");
    profile.seenLines = {"b"};
    CHECK(Pick(optional, profile) == "a c");             // a story line is not repeated inside another talk
}

// The talks of the ferry are handed out person by person. Two openings that go on in the same way must stay two openings.
static void Holders() {
    std::vector<LineDef> lines{Line("early", 9, "shared"), Line("late", 5, "shared"), Line("shared", 0, "shared2"), Line("shared2"), Line("other", 3), Line("alone"), Line("room")};
    for (const std::size_t i : {0u, 1u, 3u}) lines[i].speaker = "垒石头的孩子";
    lines[1].speaker = "新来的孩子";
    lines[2].speaker = lines[5].speaker = "左吉";
    lines[0].needsFlags = {"flag_early"}; lines[1].needsFlags = {"flag_late"};
    lines[6].scene = "room";
    const std::vector<TalkHolder> holders = GroupByHolder(lines, "hub", "左吉", {"孩子"});
    CHECK(holders.size() == 3 && holders[0].who == "孩子" && holders[1].who == "寂舟" && holders[2].who.empty());
    if (holders.size() != 3) return;
    const std::vector<LineDef>& child = holders[0].lines;
    CHECK(child.size() == 4 && holders[1].lines.size() == 1 && holders[2].lines.size() == 1);
    Profile profile;
    CHECK(Pick(child, profile).empty());                 // neither opening applies, so the shared part is not on offer either
    profile.SetFlag("flag_late");
    CHECK(Pick(child, profile) == "late shared shared2");
    profile.SetFlag("flag_early");
    CHECK(Pick(child, profile) == "early shared shared2");
    MarkSeen(SelectScene(child, profile, {}, "hub"), profile);
    CHECK(Pick(child, profile) == "late");               // what was heard in the other talk is not said again

    // The hero may begin. Then the talk belongs to whoever answers him, and a loop still ends.
    lines = {Line("ask", 0, "answer"), Line("answer"), Line("x", 0, "y"), Line("y", 0, "x")};
    lines[0].speaker = "左吉"; lines[1].speaker = "与市";
    const std::vector<TalkHolder> asked = GroupByHolder(lines, "hub", "左吉", {});
    CHECK(asked.size() == 2 && asked[0].who == "与市" && asked[0].lines.size() == 2 && asked[1].lines.size() == 2);
    CHECK(GroupByHolder({}, "hub", "左吉", {"孩子"}).empty());
}

static void Fallback() {
    std::vector<LineDef> lines{Line("story", 5), Line("bark1"), Line("bark2"), Line("archer")};
    for (std::size_t i = 1; i < 4; ++i) lines[i].repeatable = true;
    lines[3].killedBy = "enemy_archer";
    Profile profile;
    std::string heard;
    for (int i = 0; i < 7; ++i) { const auto shown = SelectScene(lines, profile, {}, "hub"); heard += Ids(shown) + " "; MarkSeen(shown, profile); }
    CHECK(heard == "story bark1 bark2 bark1 bark2 bark1 bark2 ");
    CHECK(profile.seenLines.size() == 3);                // repeating a bark does not grow the save
    RunSummary last; last.killedBy = "enemy_archer";
    CHECK(Pick(lines, profile, last) == "archer");
}

static void Marking() {
    LineDef line = Line("a");
    line.setsFlags = {"flag_a", "flag_b"};
    Profile profile;
    MarkSeen({&line, nullptr, &line}, profile);
    CHECK(profile.seenLines == std::vector<std::string>{"a"});
    CHECK(profile.flags.size() == 2 && profile.HasFlag("flag_b"));
}

// What chapter 2 asks: how often he failed in it, how far he got with the boss, and what only the engine knows.
static void ChapterConditions() {
    LineDef line = Line("x");
    line.chapter = "ch2"; line.minChapterFails = 2;
    Profile profile;
    RunSummary last;
    last.chapterId = "ch2";
    const auto attempts = [&](const char* chapter, int count) { profile.times.push_back({}); profile.times.back().id = chapter; profile.times.back().attempts = count; };
    CHECK(Pick({line}, profile, last).empty());
    attempts("ch1", 9);
    CHECK(Pick({line}, profile, last).empty());          // failures of another chapter do not count
    attempts("ch2", 1);
    CHECK(Pick({line}, profile, last).empty());
    profile.times[1].attempts = 2;
    CHECK(Pick({line}, profile, last) == "x");
    profile.run.active = true; profile.run.chapterId = "ch2";
    CHECK(Pick({line}, profile, last).empty());          // the run he is on is no failure yet
    profile.times[1].attempts = 3;
    CHECK(Pick({line}, profile, last) == "x");
    profile.run = {};
    profile.times[1].attempts = 2; profile.times[1].cleared = true;
    CHECK(Pick({line}, profile, last).empty());          // the last attempt was the victory
    line.chapter.clear();                                // without a chapter it is about the present one
    last.chapterId = "ch1";
    CHECK(Pick({line}, profile, last) == "x");

    line = Line("x"); line.chapter = "ch2"; line.minPhasesPassed = 2;
    last.chapterId = "ch2";
    profile.bossPhasesPassed = {{"ch1", 3}, {"ch2", 1}};
    CHECK(Pick({line}, profile, last).empty());
    profile.bossPhasesPassed[1].second = 2;
    CHECK(Pick({line}, profile, last) == "x");

    LineDef first = Line("first"), any = Line("any", -1), second = Line("second", 0, "more"), more = Line("more");
    for (LineDef* l : {&first, &any, &second, &more}) l->scene = "boss_phase";
    first.phase = 1; second.phase = 2;
    const std::vector<LineDef> phases{first, second, more, any};
    CHECK(Ids(SelectScene(phases, {}, {}, "boss_phase", 1)) == "first" && Ids(SelectScene(phases, {}, {}, "boss_phase", 2)) == "second more" && Ids(SelectScene(phases, {}, {}, "boss_phase", 3)) == "any");
    CHECK(Ids(SelectScene(phases, {}, {}, "boss_phase")) == "any" && SelectScene(phases, {}, {}, "hub", 1).empty());

    line = Line("x"); line.needsFlags = {"fact_veteran_beaten"};
    Profile now;
    last = {};
    CHECK(Pick({line}, now, last).empty());
    last.killerBeaten = true;
    CHECK(Pick({line}, now, last) == "x");
    line.needsFlags = {}; line.blocksFlags = {"fact_helping_hand"};
    LineDef helped = Line("helped", 1); helped.needsFlags = {"fact_helping_hand"};
    CHECK(Pick({line, helped}, now, last) == "x");
    last.help = 4;
    CHECK(Pick({line, helped}, now, last) == "helped");  // at the ferry it is about the run that has just ended
    now.run.active = true;
    CHECK(Pick({line, helped}, now, last) == "x");
    now.run.help = 8;
    CHECK(Pick({line, helped}, now, {}) == "helped");
}

static void Loading() {
    std::vector<LineDef> lines;
    CHECK(Load(Wrap(R"(,"needsFlags":["flag_a"],"blocksFlags":["fact_last_victory"],"setsFlags":["flag_b"],"killedBy":"boss_gonzo","chapter":"ch1","minDeaths":1,"maxDeaths":4,"priority":-2,"repeatable":true,"note":"雾")"
                    R"(,"roomIds":["room_a","room_b"],"minDepth":2,"maxDepth":7,"minRank":"hatamoto","afterFight":true)"), lines).ok);
    CHECK(lines.size() == 1 && lines[0].needsFlags[0] == "flag_a" && lines[0].blocksFlags[0] == "fact_last_victory" && lines[0].setsFlags[0] == "flag_b");
    CHECK(lines[0].killedBy == "boss_gonzo" && lines[0].chapter == "ch1" && lines[0].minDeaths == 1 && lines[0].maxDeaths == 4 && lines[0].priority == -2 && lines[0].repeatable);
    CHECK(lines[0].roomIds == std::vector<std::string>({"room_a", "room_b"}) && lines[0].minDepth == 2 && lines[0].maxDepth == 7 && lines[0].minRank == Rank::Hatamoto && lines[0].afterFight);
    CHECK(Load(R"({"lines":[{"id":"line_b","speaker":"与市","text":"押","scene":"hub","next":"line_a"}]})", lines).ok);
    CHECK(lines.size() == 2);                            // a second file adds to the list

    std::vector<LineDef> counted;
    CHECK(Load(R"({"lines":[{"id":"line_c","speaker":"玄斋","text":"零响。","scene":"boss_phase","phase":2,"minChapterFails":3,"minPhasesPassed":1,"needsFlags":["fact_helping_hand"],"blocksFlags":["fact_veteran_beaten"]}]})", counted).ok);
    CHECK(counted.size() == 1 && counted[0].phase == 2 && counted[0].minChapterFails == 3 && counted[0].minPhasesPassed == 1);
    for (const char* scene : {"room_enter", "encounter_left", "encounter_door", "veteran"}) CHECK(Load(R"({"lines":[{"id":"line_)" + std::string(scene) + R"(","speaker":"村人","text":"谁呀。","scene":")" + scene + "\"}]}", counted).ok);
    for (const std::string& bad : {
             std::string("[]"), std::string("{}"), std::string(R"({"lines":[1]})"), std::string(R"({"lines":[{"speaker":"a","text":"b","scene":"hub"}]})"),
             std::string(R"({"lines":[{"id":"line_z","speaker":"","text":"b","scene":"hub"}]})"), std::string(R"({"lines":[{"id":"line_z","speaker":"a","text":"b","scene":"shop"}]})"),
             Wrap(""),                                   // line_a is already loaded
             std::string(R"({"lines":[{"id":"p","speaker":"a","text":"b","scene":"hub","next":"q"},{"id":"q","speaker":"a","text":"b","scene":"hub","next":"p"}]})"),
             std::string(R"({"lines":[{"id":"p","speaker":"a","text":"b","scene":"room","next":"line_a"}]})")}) {
        const Result result = Load(bad, lines);
        CHECK(!result.ok && !result.error.empty() && lines.size() == 2);
    }
    for (const char* member : {R"(,"needFlags":["flag_a"])", R"(,"needsFlags":"flag_a")", R"(,"needsFlags":[""])", R"(,"setsFlags":[1])", R"(,"setsFlags":["fact_last_victory"])",
                               R"(,"needsFlags":["fact_last_depth_3"])", R"(,"blocksFlags":["fact_rank_samurai"])", R"(,"needsFlags":["room_a"])", R"(,"blocksFlags":["room_a"])",
                               R"(,"roomIds":[])", R"(,"roomIds":"room_a")", R"(,"roomIds":["well"])", R"(,"afterFight":true)", R"(,"afterFight":1,"roomIds":["room_a"])",
                               R"(,"minDepth":3,"maxDepth":2)", R"(,"minDepth":0.5)", R"(,"minRank":"shogun")", R"(,"minRank":2)", R"(,"minDeaths":1.5)",
                               R"(,"minDeaths":1e300)", R"(,"minDeaths":"1")", R"(,"minDeaths":3,"maxDeaths":2)", R"(,"repeatable":1)", R"(,"minChapterFails":0)", R"(,"minChapterFails":"2")", R"(,"minPhasesPassed":-1)", R"(,"minPhasesPassed":1.5)", R"(,"phase":0)",
                               R"(,"phase":1)", R"(,"setsFlags":["fact_helping_hand"])", R"(,"needsFlags":["fact_veteran_met"])", R"(,"next":"line_none")", R"(,"note":3)"}) {
        std::vector<LineDef> fresh;
        const Result result = Load(Wrap(member), fresh);
        CHECK(!result.ok && fresh.empty());
        if (result.ok) std::printf("  accepted: %s\n", member);
    }
}

int main() {
    Selection();
    Conditions();
    PlaceDepthAndRank();
    ChapterConditions();
    Links();
    Holders();
    Fallback();
    Marking();
    Loading();
    return Report("narrative");
}
