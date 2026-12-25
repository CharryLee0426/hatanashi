// Checks the script of chapter 5 and of the ending by playing through its history, together with the scripts of chapters 1 to 4, as the game loads them.
// RunDirector leads, as in the test of chapter 4. The rooms come from run/chapter5.json, or from its placeholder in Tests/Data/chapter5; as long as
// there is neither, the table of DESIGN.md 5.4 below counts. The lists of STORY.md 10 and 11 are held against the script, and so are the lines that
// wait in Docs/chapter5.pending.md for conditions that Narrative.h does not have yet.
// Shards: 4
#include "Chapter4.h"
#include <functional>
#include <map>
#include <set>
using namespace shipped;

static const std::string kDone = "flag_ch5_cleared", kWhole = "flag_name_whole", kEnded = "flag_game_ended", kNineAboard = "flag_ch4_boat_full", kSon = "flag_ch3_mound_son";
static const std::string kArmies = "room_ch5_two_armies", kRuin = "room_ch5_ledger_ruin", kPages = "room_ch5_torn_pages", kKeep = "room_ch5_tenshu", kHome = "room_ch5_home";
static const std::string kLord = "boss_genkei";
constexpr int kLastDepth = 10, kLongestLine = 60, kLongestAside = 31, kFailuresTold = 12, kPhases = 4;
static const std::set<std::string> kSaidWhileFighting{"room_enter", "veteran", "boss_phase", "order_none", "boss_reads", "boss_asks", "order_given", "order_answer", "order_wasted", "order_fallen", "boss_orders", "boss_listens"};
static const std::vector<std::string> kEndingScenes{"ending_names", "ending_stroke", "ending_river", "ending_home", "ending_ship"};      // ARCHITECTURE.md 14.1, EndingStep
static const std::vector<std::pair<std::string, std::string>> kPlaces5{{kArmies, "flag_ch5_one_banner"}, {kRuin, "flag_ch5_alin_trace"}, {kPages, "flag_ch5_pages_seen"}};
// The list as it stands: what each of them is called, and by which id.
static const std::vector<std::pair<std::string, std::string>> kRoster{{"ally_toothless", "豁牙"}, {"ally_yahei", "弥平"}, {"ally_saburota", "三郎太"}, {"ally_matsukichi", "松吉"}, {"ally_choshichi", "长七"}, {"ally_genkichi", "源吉"}, {"ally_sahei", "佐平"}, {"ally_tomekichi", "留吉"}, {"ally_kogo", "小吾"}};

// DESIGN.md 5.4, one letter for each enemy. Only for as long as there is no file.
struct Site { const char* id; const char* kind; int from, to, budget; bool beat; std::vector<const char*> groups; };
static const std::vector<Site> kPlan{
    {"two_armies", "story", 1, 1, 8, true, {"aasrr", "pgbr"}}, {"shut_town", "combat", 1, 3, 8, false, {"thsrr", "ttha", "hhts"}}, {"bridge_assault", "combat", 1, 4, 9, false, {"pbcr", "ggbbr", "pgba"}},
    {"castle_gate", "combat", 2, 5, 9, false, {"dssa", "cdsr", "cssa"}}, {"wounded_store", "rest", 4, 5, 0, false, {}}, {"stone_steps", "combat", 3, 7, 9, false, {"mssr", "mrrrrr", "msar"}},
    {"drum_tower", "elite", 5, 6, 12, false, {"mdkrr", "dkks"}}, {"armoury", "shop", 6, 8, 0, false, {}}, {"ledger_ruin", "story", 7, 7, 9, true, {"mhsr", "mhhr"}},
    {"inner_bailey", "combat", 5, 9, 10, false, {"ggbbrr", "kggsr", "pgbk"}}, {"stair_hall", "combat", 6, 9, 10, false, {"pssbr", "ppbs", "pbbar"}}, {"guard_floor", "combat", 7, 9, 11, false, {"kktgr", "ktmr", "pkkt"}},
    {"torn_pages", "story", 9, 9, 11, true, {"mkth", "mhhk"}}};
static const std::vector<const char*> kPlanDeck{"tssrr", "hass", "ktsr", "pbba", "dsarr", "mgsr", "msc", "dcsr", "pgsrr", "hhks", "mdsr", "kgssr", "pcbs", "ppbs", "kdas", "mktr", "mcgr", "pktg", "kkhs", "mkar"};
static const std::map<char, const char*> kWho{{'s', "enemy_spear_wall"}, {'r', "enemy_ashigaru_swarmer"}, {'c', "enemy_charger"}, {'a', "enemy_archer"}, {'g', "enemy_musketeer"}, {'b', "enemy_shield_bearer"},
    {'p', "enemy_bomber"}, {'h', "enemy_ambusher"}, {'t', "enemy_grappler"}, {'k', "enemy_duelist"}, {'m', "enemy_monk"}, {'d', "enemy_drummer"}};

static std::string GroupList(const std::vector<const char*>& groups) {
    std::string json;
    for (const char* group : groups) {
        json += json.empty() ? "[" : ", [";
        for (const char* c = group; *c; ++c) json += std::string(c == group ? "" : ", ") + "\"" + kWho.at(*c) + "\"";
        json += "]";
    }
    return json;
}
static JsonValue Planned() {
    std::string json = R"({"chapters": [{"id": "ch5", "name": "过去账", "bossId": "boss_genkei", "startRank": "taisho", "roomsBeforeBoss": 9, "halfDepth": 4, "budgets": [8, 8, 9, 9, 9, 10, 10, 10, 11], "deck": [)" + GroupList(kPlanDeck) + R"(], "rooms": [)";
    for (const Site& site : kPlan) {
        json += std::string(R"({"id": "room_ch5_)") + site.id + R"(", "name": "x", "kind": ")" + site.kind + R"(", "depthMin": )" + std::to_string(site.from) + R"(, "depthMax": )" + std::to_string(site.to) + R"(, "threatBudget": )" + std::to_string(site.budget);
        if (site.beat) json += R"(, "beat": true)";
        if (!site.groups.empty()) json += R"(, "ground": ["lane", "cover", "hide"], "groups": [)" + GroupList(site.groups) + "]";
        json += "}, ";
    }
    return Parse(json + R"({"id": "room_ch5_tenshu", "name": "x", "kind": "boss", "depthMin": 10, "depthMax": 10, "threatBudget": 0}]}]})");
}
// A file of chapter 5: the real one, or its placeholder, or nothing.
static bool Fifth(const std::string& file, JsonValue& out) {
    for (const std::string& root : {std::string(HATA_DATA_DIR) + "/", std::string(HATA_TEST_DATA_DIR) + "/chapter5/"}) {
        std::ifstream in(root + file, std::ios::binary);
        if (!in.good()) continue;
        std::ostringstream text;
        text << in.rdbuf();
        out = Parse(text.str());
        return true;
    }
    return false;
}
static const RunContent& AllFive() {
    static const RunContent content = [] {
        RunCatalog catalog = Four().catalog;
        JsonValue file, run;
        const bool written = Fifth("run/chapter5.json", run);
        if (Fifth("enemies/chapter5.json", file)) for (const JsonValue& one : file.Find("enemies")->array) { EnemyDef def; Good(LoadEnemy(one, def)); catalog.Add(def); }
        std::vector<JsonValue> files;
        for (const char* name : {"boons_ashigaru", "boons_chapter2", "boons_hatamoto", "boons_peasant", "boons_samurai", "chapter1", "chapter2", "chapter3", "chapter4", "doors"}) files.push_back(Placeholder4("run/" + std::string(name) + ".json"));
        if (Fifth("run/boons_taisho.json", file)) files.push_back(file);
        files.push_back(written ? run : Planned());
        std::printf("  the rooms are those of %s\n", written ? "run/chapter5.json" : "DESIGN.md");
        RunContent out;
        Good(LoadRunContent(files, catalog, out));
        return out;
    }();
    return content;
}

static const ChapterDef& Last() { return AllFive().chapters.at(4); }
static const RoomDef* Site5(const std::string& id) { for (const RoomDef& r : Last().rooms) if (r.id == id) return &r; return nullptr; }
static bool IsFought(const RoomDef& room) { return room.kind == RoomKind::Boss || room.threatBudget > 0; }
static const std::vector<std::string>& Foes() {
    static const std::vector<std::string> ids = [] {
        std::vector<std::string> out;
        const auto add = [&](const std::vector<std::vector<std::string>>& groups) { for (const auto& group : groups) for (const auto& id : group) if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id); };
        for (const RoomDef& room : Last().rooms) add(room.groups);
        add(Last().deck);
        return out;
    }();
    return ids;
}
static bool Within(const std::vector<std::string>& items, const std::string& item) { return std::find(items.begin(), items.end(), item) != items.end(); }
static bool Begins(const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; }
static int Signs(const std::string& text) { return static_cast<int>(std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; })); }
// Without the marks: 长七 never says more than three.
static int Spoken(std::string text) {
    for (const char* mark : {"。", "，", "！", "？", "…", "、", "：", "“", "”"}) for (std::size_t at; (at = text.find(mark)) != std::string::npos;) text.erase(at, std::string(mark).size());
    return Signs(text);
}
static bool Hold(bool good, const std::string& what) {
    CHECK(good);
    if (!good && g_failures <= 40) std::printf("  %s\n", what.c_str());
    return good;
}
static bool OfFive(const std::string& id) { return Begins(id, "line_ch5_") || Begins(id, "line_hub_ch5_") || Begins(id, "line_end_"); }
static bool Contains(const std::string& text, const std::string& word) { return text.find(word) != std::string::npos; }
// The openings of chapters 1 to 4 when they are told again after the end: this file has them, because only here is somebody left who can listen.
static bool ToldElsewhere(const std::string& id) { return Begins(id, "line_ch5_told_"); }
// The way of the children on the bank: they say a thing, and say it again.
static bool SaysItTwice(std::string text) {
    for (const char* mark : {"。", "？", "！", "，"}) for (std::size_t at; (at = text.find(mark)) != std::string::npos;) text.replace(at, std::string(mark).size(), "|");
    std::istringstream in(text);
    std::string before;
    for (std::string part; std::getline(in, part, '|'); before = part) if (!part.empty() && part == before) return true;
    return false;
}

struct Script5 {
    std::vector<LineDef> before, own, lines;                                     // chapters 1 to 4; this chapter and the ending; all together
    std::map<std::string, std::vector<LineDef>, std::less<>> byScene;            // `lines` by scene, for speed: no talk goes on in another scene
    std::map<std::string, std::string> links;

    const LineDef* Line(const std::string& id) const { for (const LineDef& l : own) if (l.id == id) return &l; return nullptr; }
    std::set<std::string> Heads() const {
        std::set<std::string> heads;
        for (const LineDef& line : own) heads.insert(line.id);
        for (const LineDef& line : own) heads.erase(line.next);
        return heads;
    }
    std::vector<const LineDef*> Talk(const std::string& head) const {
        std::vector<const LineDef*> out;
        for (const LineDef* l = Line(head); l; l = l->next.empty() ? nullptr : Line(l->next)) out.push_back(l);
        return out;
    }
    void Sort() { byScene.clear(); for (const LineDef& line : lines) byScene[line.scene].push_back(line); }
};
static Script5 LoadScript() {
    Script5 script;
    script.before = Script();
    for (const char* file : {"narrative/chapter2.json", "narrative/chapter3.json", "narrative/chapter4.json"}) Good(LoadLines(Parse(ReadData(file)), script.before));
    const JsonValue file = Parse(ReadData("narrative/chapter5.json"));
    Good(LoadLines(file, script.own));
    script.lines = script.before;
    Good(LoadLines(file, script.lines));
    // What the nine men say, once it has come over from Docs/chapter5.pending.md: these lives have no list and give no orders. TheNine reads it from the file itself.
    // Nor does an attendant ever listen to them (boss_listens), and what 严景 orders has an `order` as well: test_ch5_story.cpp plays both.
    std::set<std::string> theirs;
    for (const JsonValue& line : file.Find("lines")->array) if (line.Find("man") || line.Find("order") || theirs.count(line.Str("id", ""))) { theirs.insert(line.Str("id", "")); theirs.insert(line.Str("next", "")); }
    script.own.erase(std::remove_if(script.own.begin(), script.own.end(), [&](const LineDef& line) { return theirs.count(line.id) > 0 || (Begins(line.scene, "order_") && line.scene != "order_none") || line.scene == "boss_listens"; }), script.own.end());
    script.Sort();
    return script;
}

// Whom he has to have met first. Whoever is not in the list is met where he stands.
static const std::vector<std::pair<std::string, std::string>> kMetBy{{"与市", "flag_met_yoichi"}, {"嘉平", "flag_met_kahei"}, {"寂舟", "flag_met_nun"}, {"抱兔子的人", "flag_met_yoichi"}};
// What nobody can speak of at the ferry before it has happened.
static const std::vector<std::pair<std::string, std::string>> kKnownBy{
    {"燕子", "flag_ch5_swallow"}, {"口令", "flag_ch5_password"}, {"四十天", "flag_ch5_forty_days"}, {"庄四郎", "flag_ch5_met_genkei"}, {"脸对脸", "flag_ch5_met_genkei"}, {"黑旗", "flag_ch5_met_genkei"}, {"又四郎", "flag_ch5_met_genkei"}};

struct Life {
    const Script5& script;
    std::set<std::string>& reached;
    Profile profile{};
    RunSummary last{};
    std::string chapter = "ch1", history{};
    std::set<std::string> heard{}, said{}, visited{};
    int characters = 0;
    bool won = false;

    const std::vector<LineDef>& Now(std::string_view scene) const {
        static const std::vector<LineDef> none;
        const auto found = script.byScene.find(scene);
        return found == script.byScene.end() ? none : found->second;
    }
    std::vector<const LineDef*> Next(std::string_view scene, int phase = 0) const { return SelectScene(Now(scene), profile, last, scene, phase); }
    std::string First(std::string_view scene) const { const auto shown = Next(scene); return shown.empty() ? "" : shown.front()->id; }

    void Judge(const std::vector<const LineDef*>& shown, std::string_view scene) {
        const auto holdsAfter = [&](const std::string& flag) { return profile.HasFlag(flag) || std::any_of(shown.begin(), shown.end(), [&](const LineDef* l) { return Within(l->setsFlags, flag); }); };
        const bool done = profile.HasFlag(kDone), aside = kSaidWhileFighting.count(std::string(scene)) > 0;
        for (const LineDef* line : shown) {
            const std::string where = line->id + " after" + history;
            CHECK(line->scene == scene && (line->repeatable || !heard.count(line->id)));
            if (OfFive(line->id)) {
                // The shorter the shout, the more often somebody says the same. Nothing longer may come twice in one life.
                if (!line->repeatable && Signs(line->text) > 7) Hold(said.insert(line->speaker + line->text).second, "said twice: " + where);
                characters += line->repeatable || aside ? 0 : Signs(line->text);
                for (const auto& [speaker, flag] : kMetBy) if (line->speaker == speaker) Hold(holdsAfter(flag), "speaks before being introduced: " + where);
                if (scene == "hub") for (const auto& [word, flag] : kKnownBy) if (Contains(line->text, word)) Hold(holdsAfter(flag), "nobody at the ferry can know of " + word + ": " + where);
                if (scene == "hub") Hold(done == profile.HasFlag(kEnded), "somebody is at the ferry between the victory and the end: " + where);
                if (line->afterFight) Hold(Site5(profile.run.roomId) && IsFought(*Site5(profile.run.roomId)), "talks about a beaten enemy where nobody fought: " + where);
                if (done) Hold(line->killedBy.empty(), "treats a story as a real death: " + where);
                if (Begins(line->id, "line_end_")) Hold(done, "the ending before the victory: " + where);
                if (chapter != "ch5") Hold(ToldElsewhere(line->id) ? profile.HasFlag(kEnded) : scene == "hub" && profile.HasFlag("flag_ch5_goal"), "a line of chapter 5 too early: " + where);
            } else if (chapter == "ch5" && scene != "hub") Hold(false, "a line of another chapter in chapter 5: " + where);
            heard.insert(line->id);
            reached.insert(line->id);
        }
    }
    bool Show(std::string_view scene, const RunSummary& before, int phase = 0) {
        const auto shown = SelectScene(Now(scene), profile, before, scene, phase);
        Judge(shown, scene);
        const bool fresh = !shown.empty() && !shown.front()->repeatable;
        MarkSeen(shown, profile);
        return fresh;
    }
    bool Show(std::string_view scene, int phase = 0) { return Show(scene, last, phase); }
    void Always(const std::string& scene, int phase = 0) { Hold(!Next(scene, phase).empty(), "nobody says anything at " + scene + ":" + history); Show(scene, phase); }

    RunDirector Director() { return RunDirector(AllFive(), profile); }
    const ChapterDef& Told() const { for (const ChapterDef& one : AllFive().chapters) if (one.id == chapter) return one; std::abort(); }
    void Begin(const std::string& id, std::uint64_t seed = 1) {
        chapter = id;
        Good(Director().Begin(id, seed));
        history += " | " + id;
        Always("intro");
    }
    void Enter(const std::string& id, int depth, bool falls = false) {
        if (const std::string left = profile.run.roomId; !left.empty() && !Within(profile.seenRooms, left)) profile.seenRooms.push_back(left);
        profile.run.depth = depth;
        profile.run.roomId = id;
        profile.run.veteran = -1;
        history += " " + id.substr(9);
        Arrive(falls);
    }
    void Arrive(bool falls) {
        const RoomDef* room = chapter == "ch5" ? Site5(profile.run.roomId) : nullptr;
        if (room) Show("room_before");
        Show("room_enter");
        if (room && profile.run.veteran >= 0) MeetVeteran();
        if (falls) return;
        if (chapter == "ch4" && profile.run.roomId == "room_ch4_ferry" && well) profile.SetFlag(kNineAboard);
        Director().EncounterDone(well);
        Director().FightWon();
        const bool first = visited.insert(profile.run.roomId + (profile.HasFlag(kDone) ? ", retold" : "")).second, spoken = Show("room");
        if (room && first && room->id != kKeep) Hold(spoken, "silent on the first visit:" + history);
    }
    bool well = true;                                         // all six across, when he comes to the ferry of chapter 4
    // The beats at their depth, and between them the rooms that fit there, a different one each time.
    void Road(int variation, int depth = 99, bool falls = false) {
        const ChapterDef& told = Told();
        for (int d = 1; d <= std::min(depth, told.roomsBeforeBoss); ++d) {
            std::vector<const RoomDef*> here;
            const RoomDef* beat = nullptr;
            for (const RoomDef& room : told.rooms) if (room.depthMin <= d && d <= room.depthMax && room.kind != RoomKind::Boss && room.kind != RoomKind::Hidden && !Within(profile.run.visitedRooms, room.id)) { here.push_back(&room); if (room.beat) beat = &room; }
            const RoomDef* room = beat ? beat : here.empty() ? nullptr : here[static_cast<std::size_t>(variation + d) % here.size()];
            if (!room) continue;
            Enter(room->id, d, falls && d == depth && IsFought(*room));
        }
    }
    void MeetVeteran() {
        const std::string who = Director().Spawns().at(static_cast<std::size_t>(profile.run.veteran));
        RunSummary before = last;
        if (before.killedBy != who) before.killedBy.clear();
        const auto shown = SelectScene(Now("veteran"), profile, before, "veteran");
        if (!profile.HasFlag(kDone)) Hold(!shown.empty(), "the veteran says nothing:" + history);
        for (const LineDef* line : shown) Hold(line->killedBy.empty() || before.killedBy == who, line->id + " is said by somebody who did not do it:" + history);
        Show("veteran", before);
    }
    void MeetBoss() {
        const ChapterDef& told = Told();
        for (const RoomDef& room : told.rooms) if (room.kind == RoomKind::Boss && profile.run.roomId != room.id) { profile.run.depth = room.depthMin; profile.run.roomId = room.id; profile.run.veteran = -1; }
        history += " boss";
        if (chapter == "ch5") {
            const bool met = profile.HasFlag("flag_ch5_met_genkei"), fell = profile.HasFlag("flag_ch5_fell_to_genkei"), knows = profile.HasFlag("flag_ch5_genkei_knows"), done = profile.HasFlag(kDone);
            const std::string first = First("boss_intro");
            if (done) Hold(Begins(first, "line_ch5_retold_"), "a story is no real meeting: " + first);
            else if (!met) Hold(first == "line_ch5_genkei_meet_01", "first meeting: " + first + history);
            else if (fell && !knows) Hold(first == "line_ch5_genkei_again_01", "second meeting: " + first + history);
        }
        Always("boss_intro");
        if (chapter == "ch5" && !profile.HasFlag(kDone)) Hold(profile.HasFlag("flag_ch5_met_genkei"), "met, but not noted");
    }
    void Pass(int phases) {
        for (int phase = 1; phase <= phases; ++phase) {
            if (phase == 2) Always("boss_reads");
            Always("boss_phase", phase);
            Director().PassBossPhase(phase - 1);
        }
        if (phases == kPhases) { if (profile.HasFlag(kSon)) Always("boss_asks"); else Hold(Next("boss_asks").empty(), "asks about a stake that he has never seen:" + history); }
    }
    void Die(const std::string& killer) { last = Director().Die(killer); history += killer.empty() ? " gives up" : " x" + killer; }
    void Win() {
        const bool first = !profile.HasFlag("flag_" + chapter + "_cleared");
        last = Director().DefeatBoss();
        CHECK(last.victory && profile.HasFlag("flag_" + chapter + "_cleared"));
        Show("boss_defeat");
        history += " won";
        if (chapter != "ch5") return;
        if (first) TheEnd();
        if (!first) Hold(!heard.count("line_ch5_retold_defeat_01") || Within(profile.flags, "flag_ch5_retold_defeat"), "the victory is told, not lived:" + history);
        won = true;
    }
    // The step that is kept in the save, where the core knows it (Profile::ending): its scene is the one that is told here, and no run begins before the last is over.
    template <class P, class D> static void StepOver(const P& p, D director, const std::string& scene) {
        if constexpr (requires { director.EndingDone(p.ending); }) { Hold(EndingScene(p.ending) == scene, "the core is at another step than " + scene); CHECK(director.EndingDone(p.ending)); }
    }
    // ARCHITECTURE.md 14.1: one step, one scene, one talk; and then the code notes that it is over.
    void TheEnd() {
        for (const std::string& scene : kEndingScenes) {
            if (scene == "ending_home") { profile.run.roomId = kHome; Always("room_enter"); }
            Always(scene);
            Hold(Next(scene).empty(), "two talks in one step of the ending: " + scene);
            if (scene == "ending_stroke") Hold(Next("ending_river").empty(), "the boat before his own name is whole:" + history);
            StepOver(profile, Director(), scene);
            if (scene == "ending_stroke") profile.SetFlag(kWhole);
        }
        profile.SetFlag(kEnded);
    }
    void TalkToEveryone() { for (int talk = 0; talk < 400 && Show("hub"); ++talk) {} }
};

// What lies behind him when he sets out for the keep.
struct Behind { int deaths = 0; bool everything = false, childNamed = false, mound = false, nine = true; int road = 0; };

static Life After4(const Script5& script, std::set<std::string>& reached, const Behind& behind) {
    Life life{script, reached};
    const char* lords[] = {"boss_gonzo", "boss_gensai", "boss_saku", "boss_higaki"};
    life.well = behind.nine;
    for (int c = 0; c < 4; ++c) {
        const std::string id = "ch" + std::to_string(c + 1);
        const int deaths = c == 0 ? behind.deaths : behind.deaths / 2;
        for (int run = 0; run <= deaths; ++run) {
            life.Begin(id);
            life.Road(behind.road + run);
            if (c == 0 && behind.childNamed && run == deaths) {
                for (const char* clue : {"clue_ch1_jizo_facing", "clue_ch1_well_rope", "flag_ch1_well_open"}) life.profile.SetFlag(clue);
                life.Enter("room_ch1_dry_well", 8);
            }
            if (c == 2 && behind.mound && run == deaths) {
                for (const char* clue : {"clue_ch3_blank_stakes", "clue_ch3_red_thread", "clue_ch3_marching_count", "flag_ch3_mound_open", "flag_ch3_nameless_mound_found"}) life.profile.SetFlag(clue);
                life.Enter("room_ch3_nameless_mound", 10);
            }
            life.MeetBoss();
            if (run < deaths) life.Die(lords[c]); else life.Win();
            life.Show("hub");
            if (behind.everything) life.TalkToEveryone();
        }
    }
    CHECK(life.profile.rank == Rank::Taisho && life.profile.HasFlag("flag_ch4_cleared") && life.profile.HasFlag(kSon) == behind.mound && life.profile.HasFlag(kNineAboard) == behind.nine);
    life.history = " (" + std::to_string(behind.deaths) + " deaths before" + (behind.everything ? ", all talks" : "") + (behind.childNamed ? ", child named" : "") + (behind.mound ? ", the mound" : "") + (behind.nine ? "" : ", seven men") + ")";
    life.characters = 0;
    return life;
}

// Every one of the first twelve failures brings a new talk, whoever kills him and however much he talks. Ten is what the design asks for.
static void EveryFailure(const Script5& script, const Shard& shard) {
    std::vector<std::string> killers = Foes();
    killers.push_back(kLord);
    std::vector<std::pair<std::string, std::function<std::string(int)>>> patterns;
    for (const auto& killer : killers) patterns.emplace_back(killer, [killer](int) { return killer; });
    patterns.emplace_back("in turn", [&killers](int fail) { return killers[static_cast<std::size_t>(fail) % killers.size()]; });
    patterns.emplace_back("unknown killer", [](int) { return std::string("enemy_not_in_this_chapter"); });
    std::set<std::string> reached;
    int job = 0, histories = 0;
    for (const int deaths : {0, 3, 12}) for (const bool everythingBefore : {false, true}) for (const bool other : {false, true}) {
        if (!shard.Owns(job++)) continue;
        const Life start = After4(script, reached, {deaths, everythingBefore, other, other, !other, other ? 1 : 0});
        for (const auto& [name, killerOf] : patterns) for (const int depth : {1, 4, 9}) for (const bool everything : {false, true}) {
            Life life = start;
            for (int fail = 1; fail <= kFailuresTold; ++fail) {
                const std::string killer = killerOf(fail);
                const bool toBoss = killer == kLord;
                life.Begin("ch5");
                life.Road(fail, toBoss ? 99 : depth, !toBoss);
                if (toBoss) { life.MeetBoss(); life.Pass(std::min(kPhases, fail / 2)); }
                life.Die(killer);
                Hold(life.Show("hub"), "nothing new at failure " + std::to_string(fail) + ", " + name + ":" + life.history);
                if (everything) life.TalkToEveryone();
            }
            ++histories;
        }
    }
    std::printf("  %d histories of %d failures, each of which brings something new\n", histories, kFailuresTold);
}

// Long random histories reach every line, by what the game itself can do.
static void EveryLineIsHeard(const Script5& script) {
    std::set<std::string> reached;
    for (std::uint64_t seed = 1; seed <= 240; ++seed) {
        Rng rng(seed);
        Behind behind;
        behind.deaths = static_cast<int>(rng.Below(3)) * static_cast<int>(rng.Below(4));
        behind.everything = rng.Below(4) != 0;
        behind.childNamed = rng.Below(2) == 0;
        behind.mound = rng.Below(2) == 0;
        behind.nine = rng.Below(2) == 0;
        behind.road = static_cast<int>(rng.Below(6));
        Life life = After4(script, reached, behind);
        const int runs = 8 + static_cast<int>(rng.Below(20));
        const std::uint32_t skill = rng.Below(4);                                                    // 0 stays in the first rooms, 3 usually reaches the lord
        for (int run = 0; run < runs; ++run) {
            life.Begin("ch5", rng.Next());
            const int depth = 1 + static_cast<int>(rng.Below(skill ? 6 + skill * 3 : 4));
            bool alive = true;
            while (alive && life.profile.run.depth < Last().roomsBeforeBoss) {
                const std::vector<RoomChoice> doors = life.Director().Doors();
                if (!Hold(!doors.empty(), "no way on:" + life.history)) break;
                const std::string id = doors[rng.Below(static_cast<std::uint32_t>(doors.size()))].roomId;
                const bool falls = life.profile.run.depth + 1 >= depth && IsFought(*Site5(id));
                Good(life.Director().Enter(id));
                life.history += " " + id.substr(9);
                life.Arrive(falls);
                if (falls) { const auto there = life.Director().Spawns(); life.Die(there.at(rng.Below(static_cast<std::uint32_t>(there.size())))); alive = false; }
                else if (rng.Below(12) == 0) life.Always("order_none");
            }
            if (alive) {
                life.MeetBoss();
                const bool wins = rng.Below(5) == 0;
                life.Pass(wins ? kPhases : static_cast<int>(rng.Below(5)));
                if (wins) life.Win(); else life.Die(kLord);
            }
            life.Show("hub");
            if (rng.Below(3) != 0) life.TalkToEveryone();
            CHECK(!life.Next("hub").empty());
            if (life.profile.HasFlag(kEnded) && rng.Below(3) == 0) {                                 // he tells one of the others in between
                life.Begin("ch" + std::to_string(1 + rng.Below(4)), rng.Next());
                life.Die("");
                life.Show("hub");
            }
        }
    }
    std::size_t shown = 0;
    for (const LineDef& line : script.own) { shown += reached.count(line.id); Hold(reached.count(line.id) > 0, "never shown: " + line.id); }
    std::printf("  %zu of %zu lines shown\n", shown, script.own.size());
}

// ---- What is written ---------------------------------------------------------------------------------------------------------

// The spelling of 账, words of the old drafts, and what a person of the time would not say.
static void Wording(const std::string& id, const std::string& text, bool aside) {
    Hold(Signs(text) <= (aside ? kLongestAside : kLongestLine), id + " is longer than it stands on the screen");
    Hold(text.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789,.!?:;\"'()") == std::string::npos, id + " has signs that are not Chinese");
    for (const char* word : {"帐", "讨取", "无法格挡", "慧灯", "松风", "黑汐", "少年", "系统", "时间", "战略", "战术", "目标", "任务", "敌人", "机会", "计划", "意义", "命运", "自由", "而是", "灵魂", "亡魂", "慈悲", "战争", "和平", "执念", "解脱", "救赎", "明白了"}) Hold(!Contains(text, word), id + " says " + word);
}

static void Text(const Script5& script) {
    // Who may speak at all, and who in which room: STORY.md, 第五章：谁说话，站在哪儿. A person who stands nowhere would be a voice out of nothing.
    static const std::set<std::string> men{"无旗兵", "枪足轻", "冲阵武者", "弓手", "铁炮足轻", "焙烙手", "城下剑客", "乱波", "捕手", "薙刀僧", "鼓手"};
    static const std::map<std::string, std::set<std::string>> places{
        {kArmies, {"柊木", "勘太", "豁牙", "弥平", "三郎太", "松吉", "长七", "源吉", "佐平", "留吉", "小吾", "无旗兵"}}, {"room_ch5_shut_town", {"门里的人", "城下的孩子", "阿常"}}, {"room_ch5_bridge_assault", {"竹束手", "勘太"}},
        {"room_ch5_castle_gate", {"门吏", "枪足轻"}}, {"room_ch5_wounded_store", {"勘太", "断了胳膊的兵", "蒙着眼的兵", "发烧的兵"}}, {"room_ch5_stone_steps", {"薙刀僧"}}, {"room_ch5_drum_tower", {"鼓手"}}, {"room_ch5_armoury", {"行商"}},
        {kRuin, {"勘太"}}, {"room_ch5_inner_bailey", {"勘太"}}, {"room_ch5_stair_hall", {"焙烙手"}}, {"room_ch5_guard_floor", {"城下剑客"}}, {kPages, {"柊木"}}, {kHome, {"作兵卫", "阿铃"}}};
    static const std::map<std::string, std::set<std::string>> scenes{
        {"intro", {"豁牙", "勘太", "孩子", "搬来的孩子"}}, {"hub", {"寂舟", "与市", "嘉平", "豁牙", "新来的孩子", "搬来的孩子", "垒石头的孩子", "阿铃"}}, {"boss_intro", {"严景", "阿铃"}}, {"boss_defeat", {"严景", "阿铃"}}, {"boss_phase", {"严景"}}, {"boss_reads", {"严景"}}, {"boss_asks", {"严景"}},
        {"veteran", men}, {"ending_names", {"阿铃", "勘太", "严景", "豁牙", "孙七", "柊木"}}, {"ending_stroke", {"阿铃"}}, {"ending_river", {"寂舟", "孙七", "与市", "抱兔子的人", "阿豆", "寅太", "嘉平", "长七"}}, {"ending_home", {"阿铃"}}, {"ending_ship", {"阿铃"}}};
    int characters = 0;
    for (const auto& head : script.Heads()) {
        const auto talk = script.Talk(head);
        const LineDef& opening = *talk.front();
        const bool retold = Within(opening.needsFlags, kDone) || Within(opening.needsFlags, kEnded);
        if (kSaidWhileFighting.count(opening.scene)) Hold(talk.size() <= (opening.scene == "room_enter" ? 4u : 2u), head + " goes on for too long while they fight");
        for (const LineDef* line : talk) {
            const auto place = opening.roomIds.size() == 1 ? places.find(opening.roomIds[0]) : places.end();
            const auto scene = scenes.find(opening.scene);
            const bool here = (scene != scenes.end() && scene->second.count(line->speaker)) || (place != places.end() && place->second.count(line->speaker));
            Hold(line->speaker == "左吉" || here || (retold && line->speaker == "孩子"), line->id + ": nobody there is called " + line->speaker);
        }
    }
    for (const LineDef& line : script.own) {
        characters += Signs(line.text);
        CHECK(OfFive(line.id));
        Wording(line.id, line.text, kSaidWhileFighting.count(line.scene) > 0);
        if (line.speaker == "长七") Hold(Spoken(line.text) <= 3, line.id + ": he never says more than three characters");
        // The child who listens after the end is alive, and nobody may take him for the one who has crossed.
        if (line.speaker == "搬来的孩子" || line.speaker == "孩子") Hold(!SaysItTwice(line.text), line.id + ": only the children on the bank say everything twice");
        // A later try is a later try of this chapter. How often he fell on the way here says nothing about it.
        if (!Within(line.needsFlags, kEnded)) Hold(line.minDeaths == 0, line.id + " counts the deaths of all chapters");
        // Her two bowls are with her in the keep. Nobody sees them anywhere else.
        if (Within(line.roomIds, kRuin) && Contains(line.text, "碗")) Hold(Contains(line.text, "带走"), line.id + " has seen her bowls");
        // It is not decided whether the last of the three thousand came back, so the lord never says that all of them did.
        if (line.speaker == "严景") for (const char* word : {"都站起来", "都起得来", "都回来", "都回得来", "全回来", "全站起来"}) Hold(!Contains(line.text, word), line.id + ": all of them? " + word);
        for (const auto& id : line.roomIds) {
            const RoomDef* room = Site5(id);
            Hold(room != nullptr || id == kHome, line.id + " names an unknown room " + id);
            if (room && line.afterFight) Hold(IsFought(*room), line.id + " needs a fight in " + id);
        }
        if (!line.killedBy.empty()) Hold(Within(Foes(), line.killedBy) || line.killedBy == kLord, line.id + ": nobody is ever killed by " + line.killedBy);
        // 孙七 is found out at the end, and nobody has the name before: 严景 is the only one who knows it.
        if (Contains(line.text, "孙七") || line.speaker == "孙七") Hold(Begins(line.id, "line_end_"), line.id + " gives his name away");
        // Whoever fights the lord may not be told how many of his men are still up, and nobody knows it: they fall by the rules.
        if (line.scene == "room" && line.afterFight) for (const auto& man : kRoster) Hold(line.speaker != man.second, line.id + ": he may have fallen in the fight before");
    }
    // Said for the third time, and the last. STORY.md 8, step 7.
    std::vector<std::string> just;
    for (const LineDef& line : script.own) if (Contains(line.text, "那正好")) just.push_back(line.id);
    CHECK(just.size() == 1 && script.Line(just[0])->speaker == "左吉" && script.Line(just[0])->scene == "ending_river");
    std::printf("  %d characters\n", characters);
    CHECK(characters >= 8000 && characters <= 11000);
}

static void Flags(const Script5& script) {
    std::set<std::string> set, read, known{"flag_ch1_cleared", "flag_ch2_cleared", "flag_ch3_cleared", "flag_ch4_cleared", kDone, kEnded, kNineAboard, kWhole, "fact_last_victory", "fact_veteran_beaten"};
    for (const LineDef& line : script.before) known.insert(line.setsFlags.begin(), line.setsFlags.end());
    for (const LineDef& line : script.own) {
        for (const auto& flag : line.setsFlags) {
            // The one flag of another chapter: whoever has never found the well hears her name called at the boat.
            // And whoever tells an earlier chapter again after the end notes it in the words of that chapter, or its own openings, with listeners who have crossed, would follow.
            Hold((Begins(flag, "flag_ch5_") && flag != kDone) || (flag == "flag_ch1_child_named" && line.scene == "ending_river" && line.speaker == "阿豆") || (ToldElsewhere(line.id) && known.count(flag)), line.id + " may not set " + flag);
            if (Begins(flag, "flag_ch5_")) set.insert(flag);
        }
        for (const auto* flags : {&line.needsFlags, &line.blocksFlags}) read.insert(flags->begin(), flags->end());
    }
    for (const auto& flag : read) Hold(set.count(flag) || known.count(flag), flag + " is read and never written");
    for (const auto& flag : set) Hold(read.count(flag) > 0, flag + " is written and never read");
    for (const char* flag : {"flag_ch5_goal", "flag_ch5_one_banner", "flag_ch5_alin_trace", "flag_ch5_pages_seen"}) Hold(set.count(flag) > 0, std::string("nobody writes ") + flag);
    for (const auto& id : script.Heads()) {
        const LineDef& head = *script.Line(id);
        const bool ending = Begins(head.scene, "ending_") || head.roomIds == std::vector<std::string>{kHome};
        if (ToldElsewhere(id)) { Hold(head.scene == "intro" && Within(head.needsFlags, kEnded) && Within(head.needsFlags, "flag_" + head.chapter + "_cleared"), id + ": before the end there are others to listen"); continue; }
        if (head.scene != "hub") Hold(head.chapter == "ch5", id + " can play in another chapter");
        if (head.scene == "hub") Hold(Within(head.blocksFlags, kDone) != (Within(head.needsFlags, kEnded) || Within(head.needsFlags, "flag_ch5_new_child")), id + ": is it before the clear or after the end?");
        else if (!ending && head.scene != "boss_defeat" && !head.repeatable) Hold(Within(head.needsFlags, kDone) != Within(head.blocksFlags, kDone), id + " must belong to the time before the clear or to the replay");
        // After the end the dead are gone: only the living are at the river.
        if (head.scene == "hub" && !Within(head.blocksFlags, kDone)) for (const LineDef* line : script.Talk(id)) Hold(line->speaker == "左吉" || line->speaker == "阿铃" || line->speaker == "搬来的孩子", line->id + ": " + line->speaker + " has crossed the river");
        if (head.scene == "hub" && Within(head.blocksFlags, kDone)) for (const LineDef* line : script.Talk(id)) Hold(line->speaker != "搬来的孩子", line->id + ": he has not moved in yet");
    }
}

// DESIGN.md 5.6 and STORY.md 8: every beat in its room, and the nine steps of the ending in the order that STORY.md 10 gives, whatever he has seen before.
static std::size_t At(const std::vector<const LineDef*>& talk, const std::string& speaker, const std::string& words) {
    for (std::size_t i = 0; i < talk.size(); ++i) if (talk[i]->speaker == speaker && Contains(talk[i]->text, words)) return i + 1;
    return 0;
}
static void Beats(const Script5& script) {
    std::set<std::string> reached;
    for (int kind = 0; kind < 16; ++kind) {
        const Behind behind{kind & 1 ? 4 : 0, (kind & 1) != 0, (kind & 2) != 0, (kind & 4) != 0, (kind & 8) != 0, kind % 5};
        Life life = After4(script, reached, behind);
        life.Begin("ch5");
        CHECK(life.heard.count("line_ch5_intro_first_01") && life.profile.HasFlag("flag_ch5_goal"));
        for (const auto& [room, flag] : kPlaces5) CHECK(!life.profile.HasFlag(flag));
        life.Road(kind);
        for (const auto& [room, flag] : kPlaces5) Hold(life.visited.count(room) && life.profile.HasFlag(flag), "no beat in " + room);
        // Before anybody fights, everybody on the list has said what he is called, or somebody has said it for him.
        for (const auto& [id, name] : kRoster) {
            const bool there = behind.nine || (name != "留吉" && name != "小吾");
            bool called = false, speaks = false;
            for (const LineDef* line : script.Talk("line_ch5_two_armies_01")) if (life.heard.count(line->id)) { called = called || Contains(line->text, name); speaks = speaks || line->speaker == name; }
            Hold(called && speaks == there, name + ": called " + std::to_string(called) + ", speaks " + std::to_string(speaks));
        }
        life.MeetBoss();
        life.Pass(kPhases);
        const int story = life.characters;
        const bool named = life.profile.HasFlag("flag_ch1_child_named");
        life.last = life.Director().DefeatBoss();
        const auto won = life.Next("boss_defeat");
        CHECK(!won.empty() && won.front()->id == "line_ch5_genkei_defeat_01");
        const std::size_t asks = At(won, "严景", "真的不回来了"), yes = At(won, "左吉", "让他们走");
        CHECK(asks && yes > asks);
        life.Show("boss_defeat");
        std::vector<std::vector<const LineDef*>> steps;
        for (const std::string& scene : kEndingScenes) {
            if (scene == "ending_river") { CHECK(life.Next(scene).empty()); life.profile.SetFlag(kWhole); }                    // the code does, when the stroke is written
            if (scene == "ending_home") { life.profile.run.roomId = kHome; life.Always("room_enter"); }
            steps.push_back(life.Next(scene));
            life.Always(scene);
        }
        const bool yoichi = life.profile.HasFlag("flag_met_yoichi"), kahei = life.profile.HasFlag("flag_met_kahei");
        const auto& names = steps[0]; const auto& stroke = steps[1]; const auto& river = steps[2]; const auto& home = steps[3]; const auto& ship = steps[4];
        std::vector<std::string> writes;
        for (const auto& step : steps) for (const LineDef* line : step) if (!line->write.empty()) writes.push_back(line->write);
        std::vector<std::string> wanted{"write_ch5_names", "write_ch5_genkei", "write_ch5_last_stroke"};
        if (yoichi) wanted.insert(wanted.begin() + 1, "write_ch5_yoichi");
        CHECK(writes == wanted);
        // She reads and he writes, from his own village on; the men lay their spears down; he hears his name and answers; the lord's own comes last, as large as the others.
        const std::size_t village = At(names, "阿铃", "从咱们村"), first = At(names, "勘太", "把枪放下了"), which = At(names, "左吉", "他叫什么"), sun = At(names, "严景", "孙七"), calls = At(names, "左吉", "孙七！"), answers = At(names, "豁牙", "哎！"), himself = At(names, "孙七", "坛子");
        const std::size_t living = At(names, "柊木", "杉野村"), field = At(names, "柊木", "河合原"), son = At(names, "严景", "我儿子"), read = At(names, "阿铃", "……"), covered = At(names, "左吉", "给他盖上"), large = At(names, "左吉", "跟别人一样大");
        CHECK(village && first > village && which > first && sun == which + 1 && calls > sun && answers == calls + 1 && himself > answers && living > himself && field > living && son > field && read && covered > son && large > covered && names[large - 1]->write == "write_ch5_genkei" && large == names.size());
        CHECK((At(names, "左吉", "没赶上船的") > 0) == !behind.nine && (At(names, "勘太", "最小的那个") > 0) == behind.nine);
        CHECK((At(names, "左吉", "舀碗水来") > 0) == behind.mound && (At(names, "左吉", "与市") > 0) == yoichi);
        // A page that has lost a stroke is written anew, and one that has lost none is glued in; and the dot that she owes everybody is paid, STORY.md 11.
        const std::size_t glued = At(names, "左吉", "粘回去"), rubbed = At(names, "阿铃", "少一点"), whole = At(names, "阿铃", "一点也没少"), dots = At(names, "阿铃", "一人欠一点");
        CHECK(village && glued == village + 1 && rubbed == glued + 1 && whole == field + 1 && dots > living && dots < field);
        // 庄四郎 knows it himself, in a first try as well; and the child on the bank has a name before the boat leaves.
        CHECK(At(names, "勘太", "庄四郎") && At(names, "左吉", "他自己知道了") == At(names, "勘太", "庄四郎") + 1 && (At(names, "严景", "寅太") > 0) == named && (At(names, "左吉", "非说两遍") > 0) == named);
        // Her name for the page that nobody has read stays between the two of them.
        CHECK(std::none_of(names.begin(), names.end(), [](const LineDef* l) { return Contains(l->text, "他儿子叫") || Contains(l->text, "他叫作"); }));
        const std::size_t sealed = At(stroke, "阿铃", "封严"), called = At(stroke, "阿铃", "葛叶左吉");
        CHECK(sealed && called == sealed + 1 && stroke[sealed - 1]->write == "write_ch5_last_stroke" && stroke[called]->speaker == "左吉" && stroke[called]->text == "哎。" && At(stroke, "阿铃", "回家"));
        // The full boat: only whom he has met is called, and the last word is hers.
        const std::size_t seven = At(river, "寂舟", "孙七"), told = At(river, "寂舟", "先上船"), seat = At(river, "左吉", "空着一个位子"), full = At(river, "寂舟", "写满了"), last = At(river, "寂舟", "不送你回去了"), just = At(river, "左吉", "那正好");
        CHECK(seven && told > seven && seat > told && full > seat && last > full && just == last + 1 && river.size() == just + 1 && river.back()->speaker == "寂舟");
        CHECK((At(river, "寂舟", "与市") > 0) == yoichi && (At(river, "左吉", "骰子") > 0) == yoichi && (At(river, "寂舟", "嘉平") > 0) == kahei);
        for (const LineDef* line : river) if (line->speaker == "与市") Hold(Spoken(line->text) == 0, "与市 sees his name and says nothing");
        CHECK((At(river, "寂舟", "阿豆") > 0) != named && (At(river, "阿豆", "哎！") > 0) != named && (At(river, "寂舟", "寅太") > 0) == named && (At(river, "寅太", "哎！") > 0) == named && (At(river, "寅太", "石头") > 0) == named && life.profile.HasFlag("flag_ch1_child_named"));
        // Nobody goes on board without being called: half a name moves no boat.
        for (const LineDef* line : river) if (line->speaker != "寂舟" && line->speaker != "左吉" && line->speaker != "抱兔子的人" && line->speaker != "长七") Hold(At(river, "寂舟", line->speaker) > 0, line->id + ": nobody has called " + line->speaker);
        CHECK(At(home, "左吉", "掉了一半") == 1 && home.size() > 1 && home[1]->text == "够吃。" && home.back()->text == "没少。" && home.back()->speaker == "阿铃");
        CHECK(ship.back()->speaker == "左吉" && ship.back()->text == "回家做饭。");
        // The most that is told for the first time in one go, at five characters a second. DESIGN.md 5.6: 960 seconds with the ending, a tenth more at the most.
        if (kind == 0 || kind == 15) std::printf("  first time through: %d characters before the victory, %d with the ending, %d seconds\n", story, life.characters, life.characters / 5);
        CHECK(life.characters / 5 <= 1056);
    }

    std::vector<ChapterStory> stories;
    Good(LoadChapterStory(Parse(ReadData("narrative/chapter5.json")), stories));
    CHECK(stories.size() == 1);
    if (stories.empty()) return;
    const ChapterStory& story = stories[0];
    CHECK(story.chapter == "ch5" && story.goalFlag == "flag_ch5_goal" && !story.goal.empty() && !story.setOut.empty() && !story.setOutAgain.empty() && story.walkUp == (std::vector<std::string>{"勘太", "柊木"}));
    CHECK(story.bossSpeakers == (std::vector<std::pair<std::string, int>>{{"严景", 0}}));
    // It begins over black with the voice of somebody who has laid a mat over him, and the picture comes with the banner.
    const auto morning = script.Talk("line_ch5_intro_first_01");
    std::size_t reveal = 0, voice = 0;
    for (std::size_t i = 0; i < morning.size(); ++i) { if (morning[i]->id == story.revealLine) reveal = i; if (morning[i]->speaker == "豁牙") voice = i; }
    CHECK(reveal == voice + 1 && morning[reveal]->speaker == "勘太");
}

// Architecture 12.4: what he writes in the end. The engine reads the files of story/ one after the other into one book; the four characters of his name are those of
// chapter 3, but for the last, whose lowest stroke now closes.
static void Strokes5(const Script5& script) {
    StrokeBook book;
    if (!Good(LoadStrokes(Parse(ReadData("story/strokes.json")), book))) return;
    const StrokeBook before = book;
    if (!Good(LoadStrokes(Parse(ReadData("story/strokes_chapter5.json")), book))) return;
    const std::map<std::string, std::size_t> counts{{"孙", 6}, {"七", 2}, {"与", 3}, {"市", 5}, {"严", 7}, {"景", 12}, {"𠮷", 6}};
    CHECK(book.characters.size() == before.characters.size() + counts.size());
    for (const StrokeChar& old : before.characters) CHECK(book.Character(old.character) != nullptr);
    for (std::size_t c = before.characters.size(); c < book.characters.size(); ++c) {
        const StrokeChar& one = book.characters[c];
        Hold(counts.count(one.character) && counts.at(one.character) == one.strokes.size(), one.character + " has " + std::to_string(one.strokes.size()) + " strokes");
        float left = 1.0f, right = 0.0f, top = 1.0f, bottom = 0.0f;
        for (const auto& stroke : one.strokes) for (const InkPoint& p : stroke) { left = std::min(left, p.at.x); right = std::max(right, p.at.x); top = std::min(top, p.at.y); bottom = std::max(bottom, p.at.y); }
        Hold(left >= 0.05f && right <= 0.95f && top >= 0.05f && bottom <= 0.95f && right - left > 0.7f && bottom - top > 0.7f, one.character + " leaves its square, or is too small in it");
        for (std::size_t i = 0; i < one.strokes.size(); ++i) { const Vec2 a = one.strokes[i][0].at, b = one.strokes[i][1].at; Hold(b.x > a.x || b.y > a.y, one.character + ", stroke " + std::to_string(i + 1) + " runs backwards"); }
    }
    const StrokeChar *open = book.Character("吉"), *shut = book.Character("𠮷");
    CHECK(open && shut && open->strokes.size() == 6 && shut->strokes.size() == 6);
    if (open && shut && open->strokes.size() == 6 && shut->strokes.size() == 6) {
        for (int s = 0; s < 5; ++s) for (std::size_t p = 0; p < open->strokes[s].size(); ++p) CHECK(open->strokes[s].size() == shut->strokes[s].size() && open->strokes[s][p].at.x == shut->strokes[s][p].at.x && open->strokes[s][p].at.y == shut->strokes[s][p].at.y);
        CHECK(shut->strokes[5].back().at.x >= shut->strokes[4].back().at.x - 0.03f && open->strokes[5].back().at.x < open->strokes[4].back().at.x - 0.08f);
    }
    std::set<std::string> asked;
    for (const LineDef& line : script.own) if (!line.write.empty()) { asked.insert(line.write); Hold(book.Writing(line.write) != nullptr, line.id + " asks for " + line.write); }
    CHECK(book.writings.size() == before.writings.size() + asked.size());
    // Nobody can be asked to write while they fight.
    for (const std::string scene : {"order_none", "boss_reads", "boss_asks"}) {
        std::vector<LineDef> lines;
        const Result r = LoadLines(Parse(R"({"lines": [{"id": "line_test", "speaker": "左吉", "text": "写。", "write": "write_test", "scene": ")" + scene + R"("}]})"), lines);
        Hold(!r.ok && Contains(r.error, "the fight goes on"), scene + " would wait for a key");
    }
    std::set<std::string> speakers;
    for (const LineDef& line : script.own) speakers.insert(line.speaker);
    for (const std::string& id : asked) if (const WritingDef* writing = book.Writing(id)) {
        for (std::size_t i = 0; i < writing->said.size(); ++i) {
            const WritingDef::Said& said = writing->said[i];
            Hold(speakers.count(said.speaker) && Signs(said.text) <= 20 && (!i || said.after >= writing->said[i - 1].after + 3), id + ": " + said.text);
            Wording(id, said.text, true);
        }
        WritingHand hand;
        hand.Start(book, *writing);
        int ticks = 0;
        while (!hand.Done() && ticks < 60 * 40) { hand.Step(hand.Wanted()); ++ticks; }
        Hold(hand.Done(), id + " takes more than 40 seconds");
    }
    if (const WritingDef* last = book.Writing("write_ch5_last_stroke")) CHECK(last->text == "葛叶左𠮷" && last->given == 27 && last->said.empty());
}

static void Rooms(const Script5& script) {
    CHECK(Last().rooms.size() == 14 && Last().roomsBeforeBoss == kLastDepth - 1 && Last().bossId == kLord);
    for (const RoomDef& room : Last().rooms) {
        if (room.id != kKeep) for (const bool retold : {false, true}) {
            const auto own = std::count_if(script.own.begin(), script.own.end(), [&](const LineDef& l) { return (l.scene == "room" || l.scene == "room_before") && !l.repeatable && l.roomIds == std::vector<std::string>{room.id} && Within(l.needsFlags, kDone) == retold && script.Heads().count(l.id); });
            Hold(own >= (retold ? 1 : 2), room.id + (retold ? ": nothing when it is told again" : ": nothing for a second time"));
            // Where there is a fight he says at the door, once, what he sees there for the first time.
            const auto door = std::count_if(script.own.begin(), script.own.end(), [&](const LineDef& l) { return l.scene == "room_enter" && !l.repeatable && l.roomIds == std::vector<std::string>{room.id} && !Within(l.needsFlags, kDone) && script.Heads().count(l.id); });
            Hold(retold || !IsFought(room) || door >= 1, room.id + ": nothing at the first sight of it");
        }
        const bool beat = std::any_of(kPlaces5.begin(), kPlaces5.end(), [&](const auto& one) { return one.first == room.id; });
        Hold(room.beat == beat, room.id + ": a beat for one of the two, and not for the other");
    }
    // His sword is still while one question is asked and answered: DESIGN.md 4.4. So long a line stands on the screen, by ReadingTime of the engine: 0.9 s and 0.13 s for every
    // sign, 1.5 s at the least. The five seconds are asks_ticks.
    for (const auto& id : script.Heads()) if (script.Line(id)->scene == "boss_asks") {
        float seconds = 0.0f;
        for (const LineDef* line : script.Talk(id)) seconds += std::max(1.5f, 0.9f + 0.13f * static_cast<float>(Signs(line->text)));
        Hold(script.Talk(id).size() == 2 && script.Talk(id).back()->speaker == "严景" && seconds <= 5.0f, id + ": no answer before the sword moves again, " + std::to_string(seconds) + " s");
    }
    // Between two of his parts he says two sentences at the most, and 12 kinds of enemy have a word for who they have struck down before; whoever carries a bundle has none.
    for (const auto& id : script.Heads()) if (const LineDef& head = *script.Line(id); head.scene == "boss_phase") CHECK(head.phase >= 1 && head.phase <= kPhases && script.Talk(id).size() <= 2);
    for (const std::string& foe : Foes()) {
        const auto of = [&](const char* scene) { return std::count_if(script.own.begin(), script.own.end(), [&](const LineDef& l) { return l.scene == scene && l.killedBy == foe; }); };
        Hold(of("hub") >= 1, "nothing at the ferry about " + foe);
        Hold(foe == "enemy_shield_bearer" || of("veteran") >= 1, foe + " does not know him again");
    }
}

// Chapters 1 to 4 must sound the same with the fifth file loaded, before chapter 5 is open.
static void EarlierChapters(const Script5& script) {
    Script5 alone = script;
    alone.lines = script.before;
    alone.Sort();
    std::set<std::string> with, without;
    for (const int deaths : {0, 3, 9}) for (const bool everything : {false, true}) for (const bool other : {false, true}) {
        const Behind behind{deaths, everything, other, !other, other, other ? 2 : 0};
        const Life a = After4(script, with, behind), b = After4(alone, without, behind);
        CHECK(a.profile.seenLines == b.profile.seenLines && a.profile.flags == b.profile.flags);
    }
    CHECK(with == without);
}

static void Cases(const Script5& script) {
    std::set<std::string> reached;
    {   // Loses to 严景, then to somebody else: he is glad to see him again, and after that there is always something else to say.
        Life life = After4(script, reached, {});
        life.Begin("ch5"); life.Road(0); life.MeetBoss(); life.Die(kLord); life.Show("hub");
        life.Begin("ch5"); CHECK(life.heard.count("line_ch5_intro_after_genkei_01")); life.Road(1, 3, true); life.Die("enemy_monk"); life.Show("hub");
        for (const char* first : {"line_ch5_genkei_again_01", "line_ch5_genkei_cover_01", "line_ch5_genkei_forty_01", "line_ch5_genkei_saku_01", "line_ch5_genkei_letter_01", "line_ch5_genkei_trace_01"}) {
            life.Begin("ch5"); life.Road(3);                                   // 3 passes the guard floor, where he hears of the forty days
            life.profile.SetFlag("flag_ch5_forty_days");
            Hold(life.First("boss_intro") == first, life.First("boss_intro") + " instead of " + first);
            life.MeetBoss(); life.Die(kLord); life.Show("hub");
        }
        life.Begin("ch5"); life.Road(0); CHECK(!life.Next("boss_intro").empty());
    }
    for (const bool spoken : {false, true}) {                                  // The man with half an ear learns his name only from him who has it from 严景
        Life life = After4(script, reached, {});
        life.Begin("ch5"); life.Road(0);
        if (spoken) { life.MeetBoss(); life.Die(kLord); } else life.Die("enemy_monk");
        life.Show("hub"); life.Begin("ch5"); life.Road(1, 1);
        CHECK(life.heard.count("line_ch5_room_armies_told_01") == (spoken ? 1u : 0u) && life.heard.count("line_ch5_room_armies_ear_01") == (spoken ? 0u : 1u));
    }
    for (const bool everything : {false, true}) {                               // Whoever has fallen often on the way here still sees the keep for the first time
        Life life = After4(script, reached, {12, everything, true, true, true, 0});
        life.Begin("ch5");
        for (int d = 1; d <= kLastDepth - 1; ++d) for (const RoomDef& room : Last().rooms) if (room.kind != RoomKind::Boss && room.depthMin <= d && d <= room.depthMax) life.Enter(room.id, d);       // every room, and most of them twice
        life.MeetBoss();
        for (const LineDef& line : script.own) if (line.minChapterFails > 0) Hold(!life.heard.count(line.id), line.id + " in the first try");
    }
    for (const bool stairs : {false, true}) for (const bool saw : {false, true}) {     // Into the keep past its gate, or by a way on which he never came to it: only then somebody has to say where he is, and once
        const std::string there = stairs ? "room_ch5_stair_hall" : "room_ch5_guard_floor", then = stairs ? "room_ch5_guard_floor" : "room_ch5_stair_hall";
        const std::string says = stairs ? "line_ch5_enter_stairs_" : "line_ch5_enter_guard_", next = stairs ? "line_ch5_enter_guard_01" : "line_ch5_enter_stairs_01";
        Life life = After4(script, reached, {});
        life.Begin("ch5"); life.Enter(kArmies, 1); life.Enter(kRuin, 4);
        if (saw) life.Enter("room_ch5_inner_bailey", 5);
        life.profile.run.roomId = there;
        CHECK(life.First("room_enter") == says + (saw ? "01" : "keep_01"));
        life.Enter(there, 6);
        life.profile.run.roomId = then;
        CHECK(life.First("room_enter") == next);
    }
    {   // After the end the other chapters are told as well, once each to the child who has moved in, and nobody who has crossed opens one.
        for (const std::string first : {"ch1", "ch2", "ch3", "ch4"}) for (const bool named : {false, true}) for (const bool toldBefore : {false, true}) {
            Life life = After4(script, reached, {2, true, named, false, true, 0});
            if (toldBefore) for (const char* id : {"ch1", "ch3"}) { life.Begin(id); life.Die(""); }
            life.Begin("ch5"); life.Road(0); life.MeetBoss(); life.Pass(kPhases); life.Win();
            std::vector<std::string> order{first, first};                                    // whichever he tells first, he tells twice before any other
            for (const char* id : {"ch3", "ch1", "ch4", "ch2"}) if (id != first) order.insert(order.end(), {id, id});
            for (const std::string& id : order) {
                const bool again = life.heard.count("line_ch5_told_" + id + "_01") > 0;
                life.chapter = id;
                Good(life.Director().Begin(id, 7));
                const auto opening = life.Next("intro");
                CHECK(!opening.empty() && (opening.front()->id == "line_ch5_told_" + id + "_01") == !again);
                for (const LineDef* line : opening) Hold(line->speaker == "左吉" || line->speaker == "搬来的孩子" || line->speaker == "孩子", line->id + " is told to somebody who has crossed");
                life.Show("intro");
                life.Die("");
            }
        }
    }
    {   // After the end: the child is a living one, the chapter is told to him, and nobody dead speaks out of this file.
        Life life = After4(script, reached, {2, true, true, true, true, 0});
        life.Begin("ch5"); life.Road(0); life.MeetBoss(); life.Pass(kPhases); life.Win();
        CHECK(life.First("hub") == "line_hub_ch5_lamp_oil_01");
        life.TalkToEveryone();
        CHECK(life.heard.count("line_hub_ch5_moved_in_01") && life.heard.count("line_hub_ch5_dice_left_01") && life.heard.count("line_hub_ch5_sparrow_left_01"));
        for (int time = 0; time < 4; ++time) { life.Begin("ch5"); life.Road(time); life.MeetBoss(); life.Pass(kPhases); if (time % 2) life.Win(); else life.Die(kLord); life.TalkToEveryone(); }
        CHECK(life.heard.count("line_ch5_retold_first_01") && life.heard.count("line_ch5_retold_defeat_01") && life.heard.count("line_hub_ch5_and_then_01"));
    }
}

// ---- What waits, and what STORY.md says ----------------------------------------------------------------------------------------

static std::string Document(const char* name) {
    std::ifstream in(std::string(HATA_DATA_DIR) + "/../../Docs/" + name, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}
// The lines with `order`, `man`, `minFalls` and `maxFalls`: in Docs/chapter5.pending.md until LineDef has them, in the narrative file from then on.
static void TheNine(const Script5& script) {
    const std::string waiting = Document("chapter5.pending.md");
    std::vector<JsonValue> all = Parse(ReadData("narrative/chapter5.json")).Find("lines")->array;
    if (const std::size_t from = waiting.find("```json\n"); from != std::string::npos) {
        std::string block = waiting.substr(from + 8, waiting.find("\n```", from) - from - 8);
        const JsonValue lines = Parse("{\"lines\": [" + block + "]}");
        for (const JsonValue& line : lines.Find("lines")->array) all.push_back(line);
    }
    std::map<std::string, const JsonValue*> byId;
    std::set<std::string> later;
    for (const JsonValue& line : all) { Hold(byId.emplace(line.Str("id", ""), &line).second, line.Str("id", "") + " is there twice"); if (const std::string next = line.Str("next", ""); !next.empty()) later.insert(next); }
    const auto number = [](const JsonValue& line, const char* key, int otherwise) { const JsonValue* v = line.Find(key); return v ? static_cast<int>(v->number) : otherwise; };
    int waits = 0;
    for (const JsonValue& line : all) {
        const std::string id = line.Str("id", ""), next = line.Str("next", ""), man = line.Str("man", "");
        if (script.Line(id)) continue;
        ++waits;
        Hold(OfFive(id) && !line.Str("speaker", "").empty(), id + ": whose line is it?");
        Wording(id, line.Str("text", ""), line.Str("scene", "") != "hub");
        if (!next.empty()) Hold(byId.count(next) && byId.at(next)->Str("scene", "") == line.Str("scene", ""), id + " goes on nowhere");
        if (!man.empty()) Hold(std::any_of(kRoster.begin(), kRoster.end(), [&](const auto& one) { return one.first == man; }), id + ": nobody is called " + man);
        if (line.Str("speaker", "") == "长七") Hold(Spoken(line.Str("text", "")) <= 3, id + ": he never says more than three characters");
    }
    const auto flagged = [](const JsonValue& line, const char* key, const char* flag) {
        const JsonValue* list = line.Find(key);
        return list && std::any_of(list->array.begin(), list->array.end(), [&](const JsonValue& one) { return one.string == flag; });
    };
    // jar: he has said at the ferry of chapter 4 what the stopper is for, and has been heard.
    const auto find = [&](const char* scene, const std::string& man, const std::string& order, int falls, bool jar = false) {
        std::vector<const JsonValue*> out;
        for (const JsonValue& line : all) if (!flagged(line, jar ? "blocksFlags" : "needsFlags", "flag_ch4_jar") && line.Str("scene", "") == scene && line.Str("man", "") == man && (order.empty() || line.Str("order", "") == order) && !later.count(line.Str("id", "")) && number(line, "minFalls", 0) <= falls && falls <= number(line, "maxFalls", 1 << 20)) out.push_back(&line);
        return out;
    };
    const auto length = [&](const JsonValue* line) { int n = 0; for (; line; line = line->Str("next", "").empty() ? nullptr : byId.at(line->Str("next", ""))) n += Signs(line->Str("text", "")); return n; };
    for (const auto& [man, name] : kRoster) {
        for (const char* order : {"volley", "charge", "shield"}) {              // three orders, and each has his name in it
            const auto calls = find("order_given", man, order, 0);
            Hold(!calls.empty() && calls[0]->Str("speaker", "") == "左吉" && Contains(calls[0]->Str("text", ""), name), std::string("nobody calls ") + name + " for " + order);
        }
        for (int falls = 0; falls <= 9; ++falls) Hold(!find("order_answer", man, "", falls).empty() && find("order_answer", man, "", falls)[0]->Str("speaker", "") == name, name + " does not answer after " + std::to_string(falls) + " falls");
        for (int falls = 1; falls <= 9; ++falls) Hold(!find("order_fallen", man, "", falls).empty(), name + " falls for the " + std::to_string(falls) + "th time without a word");
        // At the ferry he forgets a little more each time, and the talk gets shorter.
        for (const bool jar : {false, true}) {
            std::vector<const JsonValue*> talks;
            for (const int falls : {1, 3, 6}) if (const auto now = find("hub", man, "", falls, jar); Hold(now.size() == 1, name + " has " + std::to_string(now.size()) + " talks after " + std::to_string(falls) + " falls")) talks.push_back(now[0]);
            for (std::size_t i = 1; i < talks.size(); ++i) Hold(length(talks[i]) < length(talks[i - 1]), talks[i]->Str("id", "") + " is no shorter than the one before");
            for (const JsonValue* talk : talks) {
                Hold(talk->Str("speaker", "") == name, talk->Str("id", "") + ": he speaks for himself");
                for (const JsonValue* line = talk; line; line = line->Str("next", "").empty() ? nullptr : byId.at(line->Str("next", ""))) if (!jar) Hold(!Contains(line->Str("text", ""), "坛"), line->Str("id", "") + ": he shouted it across the water, and nobody heard it");
            }
        }
    }
    std::printf("  %d lines of the nine men\n", waits);
    CHECK(waits > 0);
}

// The lists of STORY.md name lines by their ids, and the table of the open questions has the words that would come in their place. Both rot quietly.
static void TheDocument(const Script5& script) {
    const std::string story = Document("STORY.md"), waiting = Document("chapter5.pending.md");
    CHECK(!story.empty());
    int named = 0;
    for (const char* prefix : {"`line_ch5_", "`line_hub_ch5_", "`line_end_"}) for (std::size_t at = 0; (at = story.find(prefix, at)) != std::string::npos; ++at) {
        const std::string id = story.substr(at + 1, story.find('`', at + 1) - at - 1);
        ++named;
        if (id.back() == '*') { Hold(std::any_of(script.own.begin(), script.own.end(), [&](const LineDef& l) { return Begins(l.id, id.substr(0, id.size() - 1).c_str()); }), "STORY.md speaks of " + id); continue; }
        Hold(script.Line(id) || Contains(waiting, "\"" + id + "\""), "STORY.md speaks of " + id + ", and there is no such line");
    }
    // One row: | id | the words now | the answer | the words then |. Ids of other chapters are looked up in their files.
    const std::string head = "| 编号 | 现在 | 定了什么 | 换成 |";
    const std::size_t table = story.find(head);
    CHECK(table != std::string::npos);
    if (table == std::string::npos) return;
    std::istringstream rows(story.substr(table));
    std::set<std::string> answers;
    int changes = 0;
    for (std::string row; std::getline(rows, row) && Begins(row, "|");) {
        if (!Contains(row, "| `line_")) continue;
        std::vector<std::string> cells;
        std::istringstream split(row);
        for (std::string cell; std::getline(split, cell, '|');) { while (!cell.empty() && cell.front() == ' ') cell.erase(cell.begin()); while (!cell.empty() && cell.back() == ' ') cell.pop_back(); cells.push_back(cell); }
        if (!Hold(cells.size() >= 5, "a row without its four columns: " + row)) continue;
        const std::string id = cells[1].substr(1, cells[1].size() - 2);
        const LineDef* line = nullptr;
        for (const LineDef& one : script.lines) if (one.id == id) line = &one;
        if (Hold(line != nullptr, "the table names " + id + ", and there is no such line")) Hold(cells[2] == line->speaker + "：" + line->text, id + " reads otherwise now: " + line->speaker + "：" + line->text);
        if (cells[4] != "（删掉）") { const std::size_t from = cells[4].find("："); Hold(from != std::string::npos, id + ": who says it?"); if (from != std::string::npos) Wording(id + " in the table", cells[4].substr(from + std::string("：").size()), line && kSaidWhileFighting.count(line->scene) > 0); }
        answers.insert(cells[3]);
        ++changes;
    }
    std::printf("  STORY.md names %d lines, and has %d lines ready for %zu answers\n", named, changes, answers.size());
    CHECK(answers.size() == 6 && changes >= 12);
    // Until the owner has answered, nobody in the game says more than he knows.
    for (const LineDef& line : script.own) {
        for (const char* word : {"没过河", "没有过河", "过了河的", "十年前就过", "不用再走回来", "叫得回来", "叫不回来", "上回他来", "头一回来"}) Hold(!Contains(line.text, word), line.id + " answers a question that is not answered: " + word);
        if (Contains(line.text, "不回来")) Hold(line.id == "line_ch5_genkei_defeat_04", line.id + ": only he asks that");
    }
}

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const Script5 script = LoadScript();
    if (g_failures) return Report("narrative_chapter5");
    EveryFailure(script, shard);
    if (shard.Owns(0)) { Text(script); Strokes5(script); Flags(script); Rooms(script); TheNine(script); TheDocument(script); }
    if (shard.Owns(1)) Beats(script);
    if (shard.Owns(2)) EveryLineIsHeard(script);
    if (shard.Owns(3)) { Cases(script); EarlierChapters(script); }
    return Report("narrative_chapter5");
}
