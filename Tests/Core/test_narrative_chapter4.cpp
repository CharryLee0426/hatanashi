// Checks the script of chapter 4 by playing through its history, together with the scripts of chapters 1 to 3, as the game loads them.
// RunDirector leads, as in the test of chapter 3. The rooms come from run/chapter4.json, or from its placeholder in Tests/Data/chapter4; as long
// as there is neither, the table of DESIGN.md 5.3 below counts. What the goals of the rooms and the banner of the field report is asked here too.
// Shards: 4
#include "Chapter3.h"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <set>
using namespace shipped;

static const std::string kCleared = "flag_ch4_cleared", kBoatFull = "flag_ch4_boat_full", kFirstOrder = "flag_ch4_first_order", kForgotten = "flag_ch4_forgotten";
static const std::string kCamp = "room_ch4_marching_camp", kTent = "room_ch4_name_tent", kKitchen = "room_ch4_field_kitchen", kMeeting = "room_ch4_night_meeting", kRedCamp = "room_ch4_red_camp", kFerry = "room_ch4_ferry", kField = "room_ch4_flag_field", kFence = "room_ch4_horse_fence";
static const std::string kHigaki = "boss_higaki";
constexpr int kBossDepth = 11, kMaxCharacters = 60, kFailures = 12;
// Nobody waits for a key here: a line stands for 0.9 seconds and 0.13 for each character, 5 at the most, so more than 31 characters are cut off.
static const std::set<std::string> kDuringTheFight{"room_enter", "veteran", "encounter_left", "encounter_door", "encounter_bell", "encounter_settled", "encounter_opened", "boss_phase",
    "encounter_order", "encounter_ordered", "encounter_boarded", "encounter_full", "encounter_fallen", "encounter_seized", "field_yours", "field_his", "field_fallen"};
constexpr int kMaxAside = 31;
// The beats of the story (DESIGN.md 5.6), and the last flag that each of them writes.
static const std::vector<std::pair<std::string, std::string>> kBeats{{kCamp, "flag_ch4_men"}, {kTent, "flag_ch4_red_names"}, {kMeeting, "flag_ch4_betrayed"}, {kFerry, kFirstOrder}};
// The nine, and what they are called when nobody has asked them yet. STORY.md, 第四章的名单.
static const std::vector<std::string> kNine{"豁牙", "弥平", "三郎太", "松吉", "长七", "源吉", "佐平", "小吾", "留吉"};

// DESIGN.md 5.3, one letter for each enemy. Only for as long as there is no file.
struct Place { const char* id; const char* kind; int from, to, budget; bool beat; std::vector<const char*> groups; };
static const std::vector<Place> kDesign{
    {"marching_camp", "story", 1, 1, 6, true, {"ssr", "ssrr"}}, {"red_ridge", "combat", 1, 3, 6, false, {"m", "mrr", "ms"}}, {"fallen_camp", "combat", 1, 4, 7, false, {"dss", "dsrr", "das"}},
    {"name_tent", "story", 3, 3, 7, true, {"msr", "css", "mc"}}, {"horse_fence", "combat", 2, 6, 8, false, {"cas", "cca", "caar"}}, {"sutler", "shop", 4, 4, 0, false, {}},
    {"dyke", "combat", 4, 8, 8, false, {"dca", "dcs", "cca"}}, {"field_kitchen", "rest", 5, 7, 0, false, {}}, {"night_meeting", "story", 6, 6, 9, true, {"pbgrr", "pbgs"}},
    {"bamboo_line", "elite", 7, 8, 11, false, {"pgbdr", "pggbs"}}, {"empty_village", "combat", 7, 10, 9, false, {"hgcr", "phhr", "pghs"}}, {"burnt_granary", "combat", 7, 10, 9, false, {"pmrr", "pmg", "pma"}},
    {"red_camp", "combat", 7, 10, 10, false, {"dmc", "dcc", "mcsr"}}, {"red_guard", "elite", 7, 10, 11, false, {"ccmr", "mmd", "cmdr"}}, {"ferry", "story", 9, 9, 10, true, {"gmsrr", "pgbsr"}}};
static const std::vector<const char*> kDesignDeck{"csr", "ass", "ma", "drrr", "dsa", "mcr", "msa", "cssr", "mgsr", "pdgr", "pcsr", "hgssr", "dms", "pmh", "pccr"};
static const std::map<char, const char*> kLetters{{'s', "enemy_spear_wall"}, {'r', "enemy_ashigaru_swarmer"}, {'c', "enemy_charger"}, {'a', "enemy_archer"}, {'g', "enemy_musketeer"}, {'b', "enemy_shield_bearer"}, {'p', "enemy_bomber"}, {'h', "enemy_ambusher"}, {'m', "enemy_monk"}, {'d', "enemy_drummer"}};

static std::string Groups(const std::vector<const char*>& groups) {
    std::string json;
    for (const char* group : groups) {
        json += json.empty() ? "[" : ", [";
        for (const char* c = group; *c; ++c) json += std::string(c == group ? "" : ", ") + "\"" + kLetters.at(*c) + "\"";
        json += "]";
    }
    return json;
}
static JsonValue FromDesign() {
    std::string json = R"({"chapters": [{"id": "ch4", "name": "赤旗", "bossId": "boss_higaki", "startRank": "hatamoto", "promotesTo": "taisho", "roomsBeforeBoss": 10, "halfDepth": 6, "budgets": [6, 7, 8, 8, 8, 8, 9, 9, 10, 10], "deck": [)" + Groups(kDesignDeck) + R"(], "rooms": [)";
    for (const Place& place : kDesign) {
        json += std::string(R"({"id": "room_ch4_)") + place.id + R"(", "name": "x", "kind": ")" + place.kind + R"(", "depthMin": )" + std::to_string(place.from) + R"(, "depthMax": )" + std::to_string(place.to) + R"(, "threatBudget": )" + std::to_string(place.budget);
        if (place.beat) json += R"(, "beat": true)";
        if (!place.groups.empty()) json += R"(, "ground": ["lane", "cover", "hide"], "groups": [)" + Groups(place.groups) + "]";
        json += "}, ";
    }
    return Parse(json + R"({"id": "room_ch4_flag_field", "name": "x", "kind": "boss", "depthMin": 11, "depthMax": 11, "threatBudget": 0}]}]})");
}
// A file of chapter 4: the real one, or its placeholder, or nothing.
static bool Fourth(const std::string& file, JsonValue& out) {
    for (const std::string& root : {std::string(HATA_DATA_DIR) + "/", std::string(HATA_TEST_DATA_DIR) + "/chapter4/"}) {
        std::ifstream in(root + file, std::ios::binary);
        if (!in.good()) continue;
        std::ostringstream text;
        text << in.rdbuf();
        out = Parse(text.str());
        return true;
    }
    return false;
}
static const RunContent& AllFour() {
    static const RunContent content = [] {
        RunCatalog catalog = Three().catalog;
        JsonValue file, run;
        const bool written = Fourth("run/chapter4.json", run);
        for (const char* name : {"enemies/chapter4.json", "enemies/allies.json"}) if (Fourth(name, file)) for (const JsonValue& one : file.Find("enemies")->array) { EnemyDef def; Good(LoadEnemy(one, def)); catalog.Add(def); }
        if (!written) for (const auto& [id, cost] : std::vector<std::pair<std::string, int>>{{"enemy_monk", 4}, {"enemy_drummer", 3}}) if (std::none_of(catalog.threatCosts.begin(), catalog.threatCosts.end(), [&](const auto& one) { return one.first == id; })) catalog.threatCosts.emplace_back(id, cost);
        std::vector<JsonValue> files;
        for (const char* name : {"boons_ashigaru", "boons_chapter2", "boons_peasant", "boons_samurai", "chapter1", "chapter2", "chapter3", "doors"}) files.push_back(Placeholder3("run/" + std::string(name) + ".json"));
        if (Fourth("run/boons_hatamoto.json", file)) files.push_back(file);
        files.push_back(written ? run : FromDesign());
        std::printf("  the rooms are those of %s\n", written ? "run/chapter4.json" : "DESIGN.md");
        RunContent out;
        Good(LoadRunContent(files, catalog, out));
        return out;
    }();
    return content;
}

static const ChapterDef& Chapter() { return AllFour().chapters.at(3); }
static const RoomDef* FindPlace(const std::string& id) { for (const RoomDef& r : Chapter().rooms) if (r.id == id) return &r; return nullptr; }
static bool Fights(const RoomDef& room) { return room.kind == RoomKind::Boss || room.threatBudget > 0; }
static const std::vector<std::string>& Enemies() {
    static const std::vector<std::string> ids = [] {
        std::vector<std::string> out;
        const auto add = [&](const std::vector<std::vector<std::string>>& groups) { for (const auto& group : groups) for (const auto& id : group) if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id); };
        for (const RoomDef& room : Chapter().rooms) add(room.groups);
        add(Chapter().deck);
        return out;
    }();
    return ids;
}
// Of these somebody can know him again: RunDirector lets his killer wait only in the plain fights.
static bool CanWait(const std::string& id) {
    const auto in = [&](const std::vector<std::vector<std::string>>& groups) { return std::any_of(groups.begin(), groups.end(), [&](const auto& group) { return std::find(group.begin(), group.end(), id) != group.end(); }); };
    return in(Chapter().deck) || std::any_of(Chapter().rooms.begin(), Chapter().rooms.end(), [&](const RoomDef& room) { return room.kind == RoomKind::Combat && in(room.groups); });
}
static const std::vector<std::string>& Killers() {
    static const std::vector<std::string> ids = [] { std::vector<std::string> out = Enemies(); out.push_back(kHigaki); return out; }();
    return ids;
}

static int Characters(const std::string& text) {
    return static_cast<int>(std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}
static bool Has(const std::vector<std::string>& items, const std::string& item) { return std::find(items.begin(), items.end(), item) != items.end(); }
static bool StartsWith(const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; }
static bool Says(const LineDef& line, const std::string& word) { return line.text.find(word) != std::string::npos; }
static bool OfChapter4(const std::string& id) { return StartsWith(id, "line_ch4_") || StartsWith(id, "line_hub_ch4_"); }
static bool Expect(bool good, const std::string& what) {
    CHECK(good);
    if (!good && g_failures <= 40) std::printf("  %s\n", what.c_str());
    return good;
}

struct World {
    std::vector<LineDef> lines, before, chapter4;            // all together as the game has them; chapters 1 to 3; this chapter by itself
    std::map<std::string, std::vector<LineDef>, std::less<>> byScene;        // `lines` sorted for speed: no talk goes on in another scene

    static const LineDef* Line(const std::vector<LineDef>& all, const std::string& id) { for (const LineDef& l : all) if (l.id == id) return &l; return nullptr; }
    static std::set<std::string> Heads(const std::vector<LineDef>& all) {
        std::set<std::string> heads;
        for (const LineDef& line : all) heads.insert(line.id);
        for (const LineDef& line : all) heads.erase(line.next);
        return heads;
    }
    static std::vector<const LineDef*> Talk(const std::vector<LineDef>& all, const std::string& head) {
        std::vector<const LineDef*> out;
        for (const LineDef* l = Line(all, head); l; l = l->next.empty() ? nullptr : Line(all, l->next)) out.push_back(l);
        return out;
    }
    void Sort() {
        byScene.clear();
        for (const LineDef& line : lines) byScene[line.scene].push_back(line);
    }
    bool Knows(const std::string& scene) const { return std::any_of(chapter4.begin(), chapter4.end(), [&](const LineDef& l) { return l.scene == scene; }); }
};

static World LoadWorld() {
    World world;
    world.before = Script();
    for (const char* file : {"narrative/chapter2.json", "narrative/chapter3.json"}) Good(LoadLines(Parse(ReadData(file)), world.before));
    Good(LoadLines(Parse(ReadData("narrative/chapter4.json")), world.chapter4));
    world.lines = world.before;
    Good(LoadLines(Parse(ReadData("narrative/chapter4.json")), world.lines));       // no id of one is in the others
    const std::set<std::string> heads = World::Heads(world.chapter4);
    for (const LineDef& line : world.chapter4) {
        const bool counts = line.minChapterFails || line.minPhasesPassed, facts = Has(line.needsFlags, "fact_helping_hand") || Has(line.needsFlags, "fact_veteran_beaten");
        if (!heads.count(line.id)) CHECK(!counts && !facts && !line.phase);                   // only an opening asks what happened on the road
        if (counts) CHECK((line.scene == "hub" || line.scene == "veteran") && line.chapter == "ch4");
        if (line.minPhasesPassed && !line.killedBy.empty()) CHECK(line.killedBy == kHigaki && line.minPhasesPassed <= 2);
        if (heads.count(line.id) && line.scene == "boss_phase") CHECK(line.phase == 1 || line.phase == 2 || (line.phase == 3 && line.repeatable));       // 3: he has fallen himself, and calls those of his men who were struck down
    }
    return world;
}

// The person who has to have been introduced, and by which flag. Whoever is not in the list is met where he stands.
static const std::vector<std::pair<std::string, std::string>> kIntroductions{
    {"寂舟", "flag_met_nun"}, {"与市", "flag_met_yoichi"}, {"嘉平", "flag_met_kahei"}, {"豁牙", "flag_ch2_toothless"}, {"新来的孩子", "flag_ch1_child_named"}};
// Whom nobody can speak of at the ferry before he has seen him.
static const std::vector<std::pair<std::string, std::string>> kNamed{
    {"茂八", "flag_ch4_red_names"}, {"木勺", "flag_ch4_red_names"}, {"绣", "flag_ch4_red_names"}, {"婆婆", "flag_ch4_red_names"}, {"栗子", "flag_ch4_met_higaki"}, {"勘太", "flag_ch4_met_higaki"}, {"麻雀", "flag_ch4_sparrow"}, {"断后", kFirstOrder},
    {"佐平", "flag_ch4_men"}, {"小吾", "flag_ch4_men"}, {"留吉", "flag_ch4_men"}, {"松吉", "flag_ch4_men"}, {"三郎太", "flag_ch4_men"}, {"塞子", kForgotten}, {"坛子", kForgotten}, {"采配", kCleared}, {"大将", kCleared}};
// What somebody says only after the other thing has been heard, whomever the player speaks to first at the ferry.
static const std::vector<std::pair<std::string, std::string>> kFirst{
    {"line_hub_ch4_jar_01", "line_hub_ch4_who_are_you_01"}, {"line_hub_ch4_jar_unheard_01", "line_hub_ch4_who_are_you_01"}, {"line_hub_ch4_password_after_01", "line_hub_ch4_who_are_you_01"}, {"line_hub_ch4_own_bowl_01", "line_hub_ch4_who_are_you_01"},
    {"line_ch4_room_tent_straight_01", "line_ch4_room_tent_07"}, {"line_ch4_room_tent_sorry_01", "line_ch4_room_tent_07"}, {"line_ch4_room_meeting_ash_01", "line_ch4_room_meeting_01"}, {"line_ch4_room_kitchen_four_01", "line_ch4_room_kitchen_01"},
    {"line_hub_ch4_threads_01", "line_ch4_room_tent_01"}, {"line_hub_ch4_soup_01", "line_ch4_room_tent_07"}, {"line_hub_ch4_bait_01", "line_ch4_room_meeting_01"}, {"line_hub_ch4_bait_01", "line_ch4_higaki_phase_1_01"}, {"line_hub_ch4_sparrow_01", "line_ch4_room_fence_02"}, {"line_ch4_higaki_robe_01", "line_ch4_higaki_again_01"},
    {"line_ch4_room_red_camp_uncle_01", "line_ch4_room_red_camp_01"}, {"line_ch4_room_fence_cat_01", "line_ch4_room_fence_01"}, {"line_ch4_room_village_stool_01", "line_ch4_room_village_01"}, {"line_ch4_room_dyke_cut_01", "line_ch4_room_dyke_01"},
    {"line_ch4_room_meeting_09", "line_ch4_room_meeting_08"}, {"line_ch4_enter_bamboo_02", "line_ch4_room_meeting_09"}, {"line_ch4_enter_red_camp_guns", "line_ch4_enter_meeting_02"}, {"line_ch4_room_red_camp_07", "line_ch4_room_tent_29"}};

// The other way round: what nobody says any more once the other thing has been heard. He has told 绯垣 to his face, and his arm has been bandaged.
static const std::vector<std::pair<std::string, std::string>> kNoMore{
    {"line_ch4_intro_betrayed_01", "line_ch4_higaki_meet_03"}, {"line_ch4_room_guard_04", "line_ch4_higaki_meet_03"}, {"line_ch4_room_guard_05", "line_ch4_higaki_meet_03"}, {"line_ch4_room_guard_07", "line_ch4_higaki_meet_02"},
    {"line_ch4_enter_bamboo_02", "line_ch4_higaki_meet_03"}, {"line_ch4_enter_red_camp_guns", "line_ch4_higaki_meet_03"},
    {"line_ch4_intro_white_01", "line_ch4_room_meeting_07"}, {"line_ch4_room_ferry_late_03", "line_ch4_room_kitchen_08"}};
// Whoever says one of these has met him before. In the first run through the chapter nobody has.
static bool SpeaksOfLastTime(const LineDef& line) { for (const char* word : {"上回", "又", "放倒过"}) if (line.text.find(word) != std::string::npos) return true; return false; }
// Of all that 豁牙 says in the chapters before, this alone does not show that he knows him.
static const std::set<std::string> kSaysToAnybody{"line_hub_ch2_bark_word"};

// How it goes at the ferry: he stays until all six are aboard, or he boards before them. None: the map lacks the points for it, and it is a plain fight.
enum class Boat { Full, First, None };

// Plays the scene calls the game makes.
struct Playthrough {
    const World& world;
    std::set<std::string>& reached;
    Profile profile{};
    RunSummary last{};
    std::string chapter = "ch1";
    std::set<std::string> heard{}, said{}, visited{};
    std::string history{};
    std::map<std::string, int> again{};                      // how often he has heard what is said more than once
    int characters = 0;
    bool well = false;                                       // the next goal of a room goes as well as it can
    Boat boat = Boat::Full;
    bool met = false, recognised = false, won = false;

    const std::vector<LineDef>& Now(std::string_view scene) const {
        static const std::vector<LineDef> none;
        const auto found = world.byScene.find(scene);
        return found == world.byScene.end() ? none : found->second;
    }
    std::vector<std::string> Next(std::string_view scene) const {
        std::vector<std::string> ids;
        for (const LineDef* line : SelectScene(Now(scene), profile, last, scene)) ids.push_back(line->id);
        return ids;
    }
    std::string First(std::string_view scene) const { const auto ids = Next(scene); return ids.empty() ? "" : ids.front(); }

    void Judge(const std::vector<const LineDef*>& shown, std::string_view scene) {
        const auto holdsAfter = [&](const std::string& flag) {
            return profile.HasFlag(flag) || std::any_of(shown.begin(), shown.end(), [&](const LineDef* l) { return Has(l->setsFlags, flag); });
        };
        const bool cleared = profile.HasFlag(kCleared), aside = kDuringTheFight.count(std::string(scene)) > 0;
        for (const LineDef* line : shown) {
            const std::string where = line->id + " after" + history;
            CHECK(line->scene == scene && (line->repeatable || !heard.count(line->id)));
            if (!line->repeatable && Characters(line->text) > 5 && line->id != "line_hub_ch4_who_are_you_08") Expect(said.insert(line->speaker + line->text).second, "said twice: " + where);
            if (chapter == "ch4" && scene != "hub") Expect(OfChapter4(line->id), "a line of another chapter in chapter 4: " + where);
            if (chapter != "ch4") Expect(!OfChapter4(line->id) || (scene == "hub" && visited.count(kCamp)), "a line of chapter 4 too early: " + where);
            if (OfChapter4(line->id)) {
                characters += line->repeatable || aside ? 0 : Characters(line->text);
                for (const auto& [speaker, flag] : kIntroductions) if (line->speaker == speaker && scene != "boss_defeat") Expect(holdsAfter(flag), "speaks before being introduced: " + where);
                if (scene == "hub") for (const auto& [word, flag] : kNamed) if (Says(*line, word)) Expect(holdsAfter(flag), "nobody at the ferry can know of " + word + ": " + where);
                if (cleared && scene != "hub" && scene != "boss_phase") Expect(Has(shown.front()->needsFlags, kCleared) || shown.front()->id == "line_ch4_higaki_defeat_01" || (shown.front()->repeatable && StartsWith(std::string(scene), "field_")), "old line after the clear: " + where);
                if (cleared) Expect(line->killedBy.empty(), "treats a story as a real death: " + where);
                if (line->afterFight) Expect(FindPlace(profile.run.roomId) && Fights(*FindPlace(profile.run.roomId)), "talks about a beaten enemy where nobody fought: " + where);
                // Since they stayed behind at the ferry 豁牙 does not know him, and before that he does.
                if (line->speaker == "豁牙" && !cleared && line->id != "line_hub_ch4_password_after_05") Expect(!Says(*line, "大人") || profile.HasFlag(kFirstOrder), "豁牙 has forgotten him too early: " + where);
            }
            for (const auto& [later, first] : kFirst) if (line->id == later) Expect(heard.count(first) > 0, "before " + first + ": " + where);
            for (const auto& [over, since] : kNoMore) if (line->id == over) Expect(!heard.count(since), "still said after " + since + ": " + where);
            if (line->speaker == "豁牙" && scene == "hub" && !OfChapter4(line->id) && !kSaysToAnybody.count(line->id)) Expect(!profile.HasFlag(kFirstOrder), "豁牙 knows him again: " + where);
            heard.insert(line->id);
            reached.insert(line->id);
            if (line->repeatable && OfChapter4(line->id)) ++again[line->id];
        }
    }
    // Returns true when the scene opened with something new.
    bool Show(std::string_view scene, int phase = 0) { return Show(scene, last, phase); }
    bool Show(std::string_view scene, const RunSummary& before, int phase = 0) {
        const auto shown = SelectScene(Now(scene), profile, before, scene, phase);
        Judge(shown, scene);
        const bool fresh = !shown.empty() && !shown.front()->repeatable;
        MarkSeen(shown, profile);
        return fresh;
    }
    // What is only said once the scenes of ARCHITECTURE.md 13 exist. When they do, somebody has to say something every time.
    void Aside(const std::string& scene) {
        if (!world.Knows(scene)) return;
        Expect(!First(scene).empty(), "nobody says anything at " + scene + ":" + history);
        Show(scene);
    }
    RunDirector Director() { RunDirector d(AllFour(), profile); d.SetBaseHealth(100.0f, HelpingHand(AllFour(), profile, chapter)); return d; }
    void Begin(const std::string& id, std::uint64_t seed = 1) {
        chapter = id;
        Good(Director().Begin(id, seed));
        history += " | " + id;
        Expect(!First("intro").empty(), "sets out without a word:" + history);
        Show("intro");
    }
    // Through a door that is open. With `falls` he dies in the fight, before anybody can say anything.
    void Go(const std::string& id, bool falls = false) {
        Expect(Director().Enter(id).ok, "no door to " + id + history);
        Arrive(falls);
    }
    // Into a room without asking for a door, so that a test can say where he goes. In this chapter it has to be one that the game could have led him to.
    void Enter(const std::string& id, int depth, bool falls = false) {
        const std::string left = profile.run.roomId;
        if (!left.empty() && !Has(profile.seenRooms, left)) profile.seenRooms.push_back(left);
        if (chapter == "ch4") {
            const RoomDef* room = FindPlace(id);
            if (!Expect(room && room->depthMin <= depth && depth <= room->depthMax, id + " is not at depth " + std::to_string(depth))) return;
            for (const auto& beat : profile.run.beats) Expect(FindPlace(beat)->depthMin != depth || beat == id, "walks past " + beat + ":" + history);
        }
        profile.run.depth = depth;
        profile.run.roomId = id;
        profile.run.veteran = -1;
        Arrive(falls);
    }
    void Arrive(bool falls) {
        const std::string id = profile.run.roomId;
        const RoomDef* room = chapter == "ch4" ? FindPlace(id) : nullptr;
        history += " " + id.substr(9);
        if (room && world.Knows("room_before")) Show("room_before");
        Show("room_enter");
        if (profile.run.veteran >= 0) MeetVeteran();
        if (id == kFerry) AtTheFerry(falls);
        if (falls) return;
        if (id == kRedCamp && well) Aside("encounter_seized");
        if (room) {
            Director().EncounterDone(well);
            if (id == kFerry && boat == Boat::Full) profile.SetFlag(kBoatFull);                  // RoomDef::encounter.wellFlag, once there is a file
            Director().FightWon();
        }
        const std::string state = profile.HasFlag(kCleared) ? ", retold" : "";
        const bool first = visited.insert(id + state).second, spoken = Show("room");
        if (room && first && id != kField) Expect(spoken, "silent on the first visit:" + history);
    }
    // ARCHITECTURE.md 13, `rearguard`: the order, the two who answer, the six who go aboard, and he after them or before.
    void AtTheFerry(bool falls) {
        if (boat == Boat::None) return;
        well = boat == Boat::Full;
        const bool cleared = profile.HasFlag(kCleared);
        Aside("encounter_order"); Aside("encounter_ordered");
        const int aboard = falls || !well ? static_cast<int>(profile.runs) % 6 : 6;
        for (int man = 0; man < aboard; ++man) { Aside("encounter_boarded"); if (man == 3) Aside("encounter_fallen"); }
        if (falls) return;
        if (well) { Aside("encounter_full"); Aside("encounter_fallen"); }
        else { Show("encounter_left"); if (!cleared) Expect(profile.HasFlag("flag_ch4_left_first") || profile.HasFlag(kFirstOrder), "he has left them, and nobody has noticed:" + history); }
    }
    void MeetBoss() {
        if (profile.run.roomId != kField) Enter(kField, kBossDepth);
        const std::string first = First("boss_intro"), where = first + " after" + history;
        const bool cleared = profile.HasFlag(kCleared);
        if (!cleared && !met) Expect(first == "line_ch4_higaki_meet_01", "first meeting: " + where);
        else if (!cleared && !recognised) { Expect(first == "line_ch4_higaki_again_01", "second meeting: " + where); recognised = true; }
        if (cleared) Expect(StartsWith(first, "line_ch4_retold_"), "a story is no real meeting: " + where);
        met = met || !cleared;
        Show("boss_intro");
        if (!cleared) Expect(profile.HasFlag("flag_ch4_met_higaki"), "met, but not noted:" + history);
        for (const char* scene : {"field_yours", "field_his", "field_yours"}) Aside(scene);
    }
    // He gets through so many of the phases.
    void Pass(int phases) {
        for (int phase = 1; phase <= phases; ++phase) {
            Expect(!SelectScene(Now("boss_phase"), profile, last, "boss_phase", phase).empty(), "nobody says anything between the phases:" + history);
            Show("boss_phase", phase);
            Director().PassBossPhase(phase - 1);
            if (phase == 1) for (const char* scene : {"field_his", "field_fallen", "field_yours"}) Aside(scene);
        }
    }
    // Somebody in this room knows him. Only one of the kind that killed him may talk about that.
    void MeetVeteran() {
        const std::string who = Director().Spawns().at(static_cast<std::size_t>(profile.run.veteran));
        RunSummary before = last;
        const bool hisKiller = before.killedBy == who;
        if (!hisKiller) before.killedBy.clear();
        const auto shown = SelectScene(Now("veteran"), profile, before, "veteran");
        if (!profile.HasFlag(kCleared)) Expect(!shown.empty(), "the veteran says nothing:" + history);
        for (const LineDef* line : shown) Expect(line->killedBy.empty() || hisKiller, line->id + " is said by somebody who did not do it:" + history);
        for (const LineDef* line : shown) if (SpeaksOfLastTime(*line)) Expect(ChapterFails(profile, "ch4") > 0, line->id + " greets a stranger as somebody he has met:" + history);
        Show("veteran", before);
    }
    // Empty: he gives up.
    void Die(const std::string& killer) {
        const int deaths = profile.deaths;
        last = Director().Die(killer);
        CHECK(profile.deaths == deaths + 1 && (last.killedBy == killer || StartsWith(killer, "boss_")));
        history += killer.empty() ? " gives up" : " x" + killer;
    }
    void Win() {
        last = Director().DefeatBoss();                        // the code sets the flag before the scene is asked for
        CHECK(last.victory && profile.HasFlag("flag_" + chapter + "_cleared"));
        Show("boss_phase", 3);                                   // only when one of his four was struck down
        const std::string first = First("boss_defeat");
        if (chapter == "ch4") {
            if (!won) Expect(first == "line_ch4_higaki_defeat_01", "the first victory:" + history);
            else Expect(StartsWith(first, "line_ch4_retold_defeat"), "a later victory is told, not lived:" + history);
        }
        Show("boss_defeat");
        if (chapter == "ch4") { won = true; Expect(profile.HasFlag("flag_ch4_promoted") && profile.rank == Rank::Taisho, "won without the promotion:" + history); }
        history += " won";
    }
    void TalkToEveryone() { while (Show("hub")) {} }
    // As the game does it once the first talk is over: everybody has only the talks that he holds himself.
    void TalkTo(const std::string& who) {
        for (const TalkHolder& holder : GroupByHolder(Now("hub"), "hub", "左吉", {"孩子"})) if (holder.who == who) {
            for (;;) {
                const auto shown = SelectScene(holder.lines, profile, last, "hub");
                if (shown.empty() || shown.front()->repeatable) break;
                Judge(shown, "hub");
                MarkSeen(shown, profile);
            }
        }
    }
};

// What he has behind him when he comes to the border.
struct Past { int deaths1 = 0, deaths2 = 0, deaths3 = 0; bool everything = false, childNamed = false, mound = false, rung = false; };

static Playthrough After3(const World& world, std::set<std::string>& reached, const Past& past) {
    static const std::vector<std::string> road1{"room_ch1_village_gate", "room_ch1_sister_house", "room_ch1_headman_yard", "room_ch1_captive_cart", "room_ch1_temple_ruin", "room_ch1_quarry", "room_ch1_peddler", "room_ch1_charcoal_hut"};
    static const std::vector<std::string> road2{"room_ch2_march_road", "room_ch2_drill_yard", "room_ch2_kiln_row", "room_ch2_copy_house", "room_ch2_stove_rest", "room_ch2_range", "room_ch2_night_ford", "room_ch2_sugino_gate", "room_ch2_sugino"};
    static const std::vector<std::string> road3{"room_ch3_castle_road", "room_ch3_dyers_yard", "room_ch3_old_field", "room_ch3_night_market", "room_ch3_tea_hut", "room_ch3_store_lane", "room_ch3_ledger_outer", "room_ch3_ledger_house", "room_ch3_inner_gate", "room_ch3_book_corridor"};
    Playthrough play{world, reached};
    const auto evening = [&] { play.Show("hub"); if (past.everything) play.TalkToEveryone(); };
    const auto walk = [&](const std::string& chapter, const std::vector<std::string>& road) { play.Begin(chapter); for (std::size_t d = 0; d < road.size(); ++d) play.Enter(road[d], static_cast<int>(d) + 1); };
    for (int run = 0; run <= past.deaths1; ++run) {
        walk("ch1", road1);
        if (past.childNamed && run == past.deaths1) {
            for (const char* clue : {"clue_ch1_jizo_facing", "clue_ch1_well_rope", "flag_ch1_well_open"}) play.profile.SetFlag(clue);
            play.Enter("room_ch1_dry_well", 8);
        }
        play.Enter("room_ch1_gonzo_camp", 9);
        play.Show("boss_intro");
        if (run < past.deaths1) play.Die("boss_gonzo"); else play.Win();
        evening();
    }
    for (int run = 0; run <= past.deaths2; ++run) {
        walk("ch2", road2);
        play.Enter("room_ch2_gun_platform", 10);
        play.Show("boss_intro");
        if (run < past.deaths2) play.Die("boss_gensai"); else play.Win();
        evening();
    }
    for (int run = 0; run <= past.deaths3; ++run) {
        walk("ch3", road3);
        if (!past.rung) play.profile.SetFlag("flag_ch3_bell_silent");
        if (past.mound && run == past.deaths3) {
            for (const char* clue : {"clue_ch3_blank_stakes", "clue_ch3_red_thread", "clue_ch3_marching_count", "flag_ch3_mound_open", "flag_ch3_nameless_mound_found"}) play.profile.SetFlag(clue);
            play.Enter("room_ch3_nameless_mound", 10);
        }
        play.Enter("room_ch3_ledger_court", 11);
        play.Show("boss_intro");
        if (run < past.deaths3) play.Die("boss_saku"); else play.Win();
        evening();
    }
    CHECK(play.profile.HasFlag("flag_ch3_promoted") && play.profile.rank == Rank::Hatamoto && play.profile.HasFlag("flag_ch3_mound_son") == past.mound && play.profile.HasFlag("flag_ch2_toothless"));
    if (past.childNamed && past.everything) CHECK(play.profile.HasFlag("flag_ch1_child_named"));
    play.history = " (" + std::to_string(past.deaths1) + "+" + std::to_string(past.deaths2) + "+" + std::to_string(past.deaths3) + " deaths before" + (past.everything ? ", all talks" : "") + (past.childNamed ? ", child named" : "") + (past.mound ? ", the mound" : "") + (past.rung ? ", the bell" : "") + ")";
    play.characters = 0;
    return play;
}

// Two ways through all the beats of the chapter, with every other room on one of them.
static const std::vector<std::string> kPath{kCamp, "room_ch4_red_ridge", kTent, "room_ch4_sutler", "room_ch4_dyke", kMeeting, "room_ch4_bamboo_line", "room_ch4_empty_village", kFerry, "room_ch4_red_guard"};
static const std::vector<std::string> kOther{kCamp, "room_ch4_fallen_camp", kTent, kFence, kKitchen, kMeeting, kRedCamp, "room_ch4_burnt_granary", kFerry, "room_ch4_empty_village"};

static void Walk(Playthrough& play, const std::vector<std::string>& path, int depth, bool falls = false) {
    play.Begin("ch4");
    for (int d = 1; d <= std::min(depth, kBossDepth - 1); ++d) {
        const std::string& room = path[static_cast<std::size_t>(d - 1)];
        play.Enter(room, d, falls && d == depth && Fights(*FindPlace(room)));
    }
}

// Every one of the first twelve failures brings a new talk, whoever kills him and however much he talks. Ten is what the design asks for.
static void FirstFailures(const World& world, const Shard& shard) {
    std::vector<std::pair<std::string, std::function<std::string(int)>>> patterns;
    for (const auto& killer : Killers()) patterns.emplace_back(killer, [killer](int) { return killer; });
    patterns.emplace_back("in turn", [](int fail) { return Killers()[static_cast<std::size_t>(fail) % Killers().size()]; });
    patterns.emplace_back("unknown killer", [](int) { return std::string("enemy_not_in_this_chapter"); });
    for (std::uint64_t seed = 1; seed <= 4; ++seed) patterns.emplace_back("random " + std::to_string(seed), [seed](int fail) { Rng rng(seed * 100 + static_cast<std::uint64_t>(fail)); return Killers()[rng.Below(static_cast<std::uint32_t>(Killers().size()))]; });

    std::set<std::string> reached;
    int job = 0, histories = 0;
    for (const auto& [deaths1, deaths2, deaths3] : std::vector<std::array<int, 3>>{{0, 0, 0}, {2, 1, 0}, {12, 6, 8}}) for (const bool everythingBefore : {false, true}) for (const bool other : {false, true}) {
        if (!shard.Owns(job++)) continue;
        const Playthrough start = After3(world, reached, {deaths1, deaths2, deaths3, everythingBefore, other, other, !other});
        for (const auto& [name, killerOf] : patterns) for (const int depth : {1, 5, 10}) for (const bool falls : {false, true}) for (const bool everything : {false, true}) {
            Playthrough play = start;
            play.boat = other ? Boat::Full : Boat::First;
            for (int fail = 1; fail <= kFailures; ++fail) {
                const std::string killer = killerOf(fail);
                const bool toBoss = killer == kHigaki;
                Walk(play, fail % 2 ? kPath : kOther, toBoss ? kBossDepth : depth, falls && !toBoss);
                if (toBoss) { play.MeetBoss(); play.Pass(std::min(2, fail / 3)); }
                play.profile.run.killerBeaten = fail == 6;
                play.Die(killer);
                // Without the counted talks a player who hears everything runs dry; that is what they are for.
                Expect(play.Show("hub"), "nothing new at failure " + std::to_string(fail) + ", " + name + ":" + play.history);
                if (everything) play.TalkToEveryone();
            }
            ++histories;
        }
    }
    std::printf("  %d histories of %d failures, each of which brings something new\n", histories, kFailures);
}

// Long random histories reach every line, by what the game itself can do.
static void EveryLineIsReachable(const World& world) {
    std::set<std::string> reached;
    for (const bool named : {false, true}) {                                                        // somebody who never gets past the first rooms
        Playthrough stuck = After3(world, reached, {2, 0, 0, false, named, false, true});
        for (int fail = 1; fail <= kFailures; ++fail) { Walk(stuck, kOther, 1 + fail % 2, true); stuck.Die("enemy_drummer"); stuck.TalkToEveryone(); }
    }
    int careers = 0;
    std::map<std::string, int> most;                         // what he hears again and again: the most often that anybody did, of those with at most 14 runs
    for (std::uint64_t seed = 1; seed <= 400; ++seed) {
        Rng rng(seed);
        Past past;
        past.deaths1 = static_cast<int>(rng.Below(3)) * static_cast<int>(rng.Below(4));
        past.deaths2 = static_cast<int>(rng.Below(3));
        past.deaths3 = static_cast<int>(rng.Below(3));
        past.everything = rng.Below(4) != 0;
        past.childNamed = rng.Below(2) == 0;
        past.mound = rng.Below(2) == 0;
        past.rung = rng.Below(2) == 0;
        Playthrough play = After3(world, reached, past);
        const int runs = 6 + static_cast<int>(rng.Below(18));
        const std::uint32_t talks = rng.Below(3), skill = rng.Below(4);                       // skill 0 stays in the first rooms, 3 usually reaches the boss
        for (const char* told : {"ch1", "ch2", "ch3"}) if (rng.Below(4) == 0) { play.Begin(told); play.Die("enemy_archer"); play.TalkToEveryone(); }       // he has told an old chapter to a child before he goes on
        int fails = 0;
        for (int run = 0; run < runs; ++run) {
            const int depth = 1 + static_cast<int>(std::min(kBossDepth - 1u, (skill ? rng.Below(8) + skill * 2 : rng.Below(4))));
            play.Begin("ch4", rng.Next());
            bool alive = true;
            while (alive && play.profile.run.roomId != kField) {
                const std::vector<RoomChoice> doors = play.Director().Doors();
                if (!Expect(!doors.empty(), "no way on:" + play.history)) break;
                const RoomDef& room = *FindPlace(doors[rng.Below(static_cast<std::uint32_t>(doors.size()))].roomId);
                if (room.kind == RoomKind::Boss) break;
                const bool deep = play.profile.run.depth + 1 >= depth && depth < kBossDepth;
                play.well = rng.Below(3) != 0;
                play.boat = rng.Below(20) == 0 ? Boat::None : rng.Below(2) ? Boat::Full : Boat::First;
                play.Go(room.id, deep && Fights(room));
                if (deep && Fights(room)) { const auto there = play.Director().Spawns(); play.Die(there.at(rng.Below(static_cast<std::uint32_t>(there.size())))); alive = false; }
                else if (rng.Below(60) == 0) { play.Die(""); alive = false; }                  // he gives up
            }
            bool wins = false;
            if (alive) {
                play.Go(kField);
                wins = rng.Below(6) == 0;
                play.MeetBoss(); play.Pass(wins ? 2 : static_cast<int>(rng.Below(3)));
                if (wins) play.Win(); else play.Die(kHigaki);
            }
            fails += !wins;
            const bool fresh = play.Show("hub");
            if (fails <= kFailures && !play.profile.HasFlag(kCleared)) Expect(fresh, "nothing new at failure " + std::to_string(fails) + ":" + play.history);
            CHECK(!play.Next("hub").empty());
            for (std::uint32_t talk = 0; talks == 2 || talk < talks; ++talk) if (!play.Show("hub")) break;
        }
        ++careers;
        if (runs <= 14) for (const auto& [id, times] : play.again) most[id] = std::max(most[id], times);
    }
    std::vector<std::pair<int, std::string>> often;
    for (const auto& [id, times] : most) often.emplace_back(times, id);
    std::sort(often.rbegin(), often.rend());
    for (std::size_t i = 0; i < often.size() && i < 6; ++i) std::printf("  heard up to %d times in at most 14 runs: %s\n", often[i].first, often[i].second.c_str());
    std::size_t shown = 0;
    for (const LineDef& line : world.chapter4) {
        shown += reached.count(line.id);
        CHECK(reached.count(line.id) > 0);
        if (!reached.count(line.id)) std::printf("  never shown: %s\n", line.id.c_str());
    }
    std::printf("  %d careers, %zu of %zu lines shown\n", careers, shown, world.chapter4.size());
}

static void Text(const World& world) {
    // Who may speak at all, and who in which room: STORY.md, 第四章：谁说话，站在哪儿. A person who stands nowhere would be a voice out of nothing.
    static const std::set<std::string> men{"无旗兵", "赤甲兵", "枪足轻", "冲阵武者", "弓手", "铁炮足轻", "竹束手", "焙烙手", "乱波", "薙刀僧", "鼓手"};
    static const std::map<std::string, std::set<std::string>> places{
        {kCamp, {"柊木", "豁牙"}}, {"room_ch4_red_ridge", {"薙刀僧"}}, {"room_ch4_fallen_camp", {"鼓手"}}, {kTent, {"绣旗的女人", "绯垣", "赤甲兵"}}, {kFence, {"冲阵武者"}}, {"room_ch4_sutler", {"行商"}}, {"room_ch4_dyke", {}},
        {kKitchen, {"豁牙", "瘦子", "源吉", "长七", "松吉", "佐平", "留吉", "小吾"}}, {kMeeting, {"绯垣", "竹束手"}}, {"room_ch4_bamboo_line", {"竹束手"}}, {"room_ch4_empty_village", {}}, {"room_ch4_burnt_granary", {"焙烙手"}},
        {kRedCamp, {"赤甲兵"}}, {"room_ch4_red_guard", {"鼓手"}}, {kFerry, {"豁牙", "瘦子", "长七", "三郎太", "松吉", "源吉", "佐平", "小吾", "留吉"}}, {kField, {"绯垣", "勘太", "兵六", "柊木"}}};
    static const std::map<std::string, std::set<std::string>> scenes{
        {"intro", {"严景", "孩子", "新来的孩子", "垒石头的孩子"}}, {"hub", {"寂舟", "与市", "嘉平", "豁牙", "孩子", "新来的孩子", "垒石头的孩子"}}, {"boss_intro", places.at(kField)}, {"boss_defeat", places.at(kField)}, {"boss_phase", places.at(kField)}, {"veteran", men}};
    int longest = 0, characters = 0, asides = 0;
    const std::set<std::string> heads = World::Heads(world.chapter4);
    for (const auto& head : heads) {
        const auto talk = World::Talk(world.chapter4, head);
        const LineDef& opening = *talk.front();
        const bool retold = Has(opening.needsFlags, kCleared), aside = kDuringTheFight.count(opening.scene) > 0;
        if (aside) Expect(talk.size() <= (opening.scene == "room_enter" || opening.scene == "encounter_order" ? 4u : 2u), head + " goes on for too long while they fight");
        for (const LineDef* line : talk) {
            const auto place = opening.roomIds.size() == 1 ? places.find(opening.roomIds[0]) : places.end();
            const auto scene = scenes.find(opening.scene);
            const bool here = (scene != scenes.end() && scene->second.count(line->speaker)) || (place != places.end() && place->second.count(line->speaker));
            Expect(line->speaker == "左吉" || here || (retold && line->speaker == "孩子"), line->id + ": nobody there is called " + line->speaker);
        }
    }
    for (const LineDef& line : world.chapter4) {
        const int length = Characters(line.text);
        longest = std::max(longest, length);
        characters += length;
        CHECK(length <= kMaxCharacters);
        if (kDuringTheFight.count(line.scene)) { asides = std::max(asides, length); Expect(length <= kMaxAside, line.id + " is longer than it stands on the screen"); }
        CHECK(OfChapter4(line.id));
        CHECK(line.text.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789,.!?:;\"") == std::string::npos);
        // The spelling of 账, words of the old drafts, and what a person of the time would not say. 孙七 is for the end of the story, 过去账 for chapter 5.
        for (const char* word : {"帐", "讨取", "无法格挡", "慧灯", "松风", "黑汐", "少年", "系统", "时间", "机会", "计划", "意义", "命运", "自由", "而是", "孙七"}) Expect(!Says(line, word), line.id + " says " + word);
        // STORY.md: 寂舟 offers him a seat, and this time he does not say it.
        Expect(!Says(line, "那正好"), line.id + " says 那正好");
        for (const auto& id : line.roomIds) {
            const RoomDef* room = FindPlace(id);
            Expect(room != nullptr, line.id + " names an unknown room " + id);
            if (room && line.afterFight) Expect(Fights(*room), line.id + " needs a fight in " + id);
            if (room) Expect(room->depthMax >= line.minDepth && room->depthMin <= line.maxDepth, line.id + " can never play in " + id);
        }
        if (!line.killedBy.empty()) Expect(Has(Enemies(), line.killedBy) || line.killedBy == Chapter().bossId, line.id + ": nobody is ever killed by " + line.killedBy);
        // Nothing tells whether he has planted a banner, so neither he nor whoever struck him down may say that he had. Others give advice about it.
        if (!line.killedBy.empty() && line.killedBy != kHigaki) for (const LineDef* said : World::Talk(world.chapter4, line.id)) {
            if (said->speaker != "左吉" && line.scene != "veteran") continue;
            for (const char* word : {"插", "守着旗", "旗杆不撒手"}) Expect(!Says(*said, word), said->id + " takes for granted that a banner stood there");
        }
        // Whoever boards, and whoever sees him leave, does not know how many are aboard: these lines are heard in the order in which they are new.
        if (line.scene == "encounter_boarded" || line.scene == "encounter_left") for (const char* count : {"两个", "三个", "四个", "五个", "六个", "俩", "仨", "头一个", "末一个"}) Expect(!Says(line, count), line.id + " counts, and it may be another one");
        // 绯垣 shouts. Only the one who has gone quiet speaks without.
        if (line.speaker == "严景") Expect(line.scene == "intro" && StartsWith(line.id, "line_ch4_intro_first_"), line.id + ": he is only a voice on the first morning");
    }
    std::printf("  %d characters, longest line %d, longest while they fight %d\n", characters, longest, asides);
    CHECK(characters >= 8000 && characters <= 10500);

    // The nine: each of them says something of his own, so that chapter 5 can call him by a name that somebody remembers.
    for (const auto& name : kNine) {
        const std::string speaker = name == "弥平" ? "瘦子" : name;
        const auto speaks = std::count_if(world.chapter4.begin(), world.chapter4.end(), [&](const LineDef& l) { return l.speaker == speaker; });
        const auto named = std::count_if(world.chapter4.begin(), world.chapter4.end(), [&](const LineDef& l) { return Says(l, name); });
        if (name != "三郎太") Expect(speaks >= 1, name + " never says a word");                   // he sleeps; what is remembered of him is how
        Expect(named >= 2, name + " is called by his name " + std::to_string(named) + " times");
    }
}

static void Flags(const World& world) {
    std::set<std::string> set{kCleared, kBoatFull}, read, known;
    for (const RoomDef& room : Chapter().rooms) if (!room.encounter.wellFlag.empty()) set.insert(room.encounter.wellFlag);
    for (const LineDef& line : world.before) known.insert(line.setsFlags.begin(), line.setsFlags.end());
    known.insert({"flag_ch1_cleared", "flag_ch2_cleared", "flag_ch3_cleared", "flag_ch3_bell_silent", "fact_last_victory", "fact_veteran_beaten", "fact_helping_hand"});
    for (const LineDef& line : world.chapter4) {
        for (const auto& flag : line.setsFlags) {
            Expect(StartsWith(flag, "flag_ch4_") && flag != kCleared && flag != kBoatFull, line.id + " may not set " + flag);
            set.insert(flag);
        }
        for (const auto* flags : {&line.needsFlags, &line.blocksFlags}) read.insert(flags->begin(), flags->end());
    }
    for (const auto& flag : read) Expect(set.count(flag) || known.count(flag), flag + " is read and never written");
    for (const auto& flag : set) Expect(read.count(flag) > 0, flag + " is written and never read");
    // DESIGN.md 5.6: these names are fixed, others read them.
    for (const char* flag : {"flag_ch4_goal", "flag_ch4_alin_in_keep", "flag_ch4_red_names", "flag_ch4_betrayed", "flag_ch4_first_order"}) Expect(set.count(flag) > 0, std::string("nobody writes ") + flag);

    // A line belongs to the time before the clear or to the story told afterwards, and only lines for the ferry may leave that open. Between the
    // phases and around the banner what he shouts is the same in both.
    for (const auto& id : World::Heads(world.chapter4)) {
        const LineDef& head = *World::Line(world.chapter4, id);
        const std::string& scene = head.scene;
        if (scene != "hub" && scene != "boss_defeat" && !head.repeatable) Expect(Has(head.needsFlags, kCleared) != Has(head.blocksFlags, kCleared), id + " must belong to the time before the clear or to the replay");
        if (scene != "hub") Expect(head.chapter == "ch4", id + " can play in another chapter");
        if (!head.killedBy.empty()) Expect(Has(head.blocksFlags, kCleared), id + " reacts to a real death");
        // 豁牙 knows him or he does not; no talk may leave open which.
        const auto talk = World::Talk(world.chapter4, id);
        const auto knows = [&](const std::vector<std::string>& flags) { return Has(flags, kFirstOrder) || Has(flags, kForgotten) || Has(flags, "flag_ch4_men") || Has(flags, "flag_ch4_names_called"); };
        if (scene != "boss_defeat" && !StartsWith(scene, "encounter_") && std::any_of(talk.begin(), talk.end(), [](const LineDef* l) { return l->speaker == "豁牙"; }))
            Expect(std::any_of(talk.begin(), talk.end(), [&](const LineDef* l) { return knows(l->needsFlags) || knows(l->blocksFlags) || knows(l->setsFlags); }), id + ": does 豁牙 know him?");
    }
}

// From the ferry on he is a stranger to 豁牙, whichever chapter is told: every older talk of the two has to be over by then. That stands in the files of
// chapters 2 and 3.
static void HeForgets(const World& world) {
    for (const auto& id : World::Heads(world.before)) {
        const LineDef& head = *World::Line(world.before, id);
        if (head.scene != "hub" || kSaysToAnybody.count(id)) continue;
        const auto talk = World::Talk(world.before, id);
        if (std::none_of(talk.begin(), talk.end(), [](const LineDef* l) { return l->speaker == "豁牙"; })) continue;
        const bool over = Has(head.blocksFlags, "flag_ch1_cleared") || Has(head.blocksFlags, "flag_ch2_cleared") || Has(head.blocksFlags, "flag_ch3_cleared");
        Expect(over || Has(head.blocksFlags, kFirstOrder), id + " can still be heard when he has forgotten him");
    }
}

// Section 5.6 of the design document: every beat in its room, and its flags written there.
static void Beats(const World& world) {
    std::set<std::string> reached;
    for (const bool everything : {false, true}) for (const bool other : {false, true}) {
        Playthrough play = After3(world, reached, {everything ? 5 : 0, everything ? 2 : 0, everything ? 3 : 0, everything, everything, everything, false});
        play.Begin("ch4");
        CHECK(play.heard.count("line_ch4_intro_first_01") && play.profile.HasFlag("flag_ch4_goal") && play.profile.HasFlag("flag_ch4_alin_in_keep"));
        const std::vector<std::string>& path = other ? kOther : kPath;
        for (int d = 1; d < kBossDepth; ++d) {
            const std::string& id = path[static_cast<std::size_t>(d - 1)];
            for (const auto& [room, flag] : kBeats) if (room == id) CHECK(!play.profile.HasFlag(flag));
            play.Enter(id, d);
            for (const auto& [room, flag] : kBeats) if (room == id) CHECK(play.profile.HasFlag(flag));
        }
        play.MeetBoss();
        play.Pass(2);
        play.Win();
        // At most 600 seconds of story in the first time through and a tenth more, at five characters a second.
        std::printf("  first time through: %d characters, %d seconds\n", play.characters, play.characters / 5);
        CHECK(play.characters / 5 <= 660);
        // DESIGN.md 5.6: that he does not know him any more is the first thing at the next return, whoever has won.
        CHECK(play.First("hub") == "line_hub_ch4_who_are_you_01");
        play.Show("hub");
        CHECK(play.First("hub") == "line_hub_ch4_your_seat_01");
    }
    // 阿铃: the lord says where she is, and does not threaten.
    const auto morning = World::Talk(world.chapter4, "line_ch4_intro_first_01");
    CHECK(std::any_of(morning.begin(), morning.end(), [](const LineDef* l) { return l->speaker == "严景" && l->text == "在我这儿，很安全。" && Has(l->setsFlags, "flag_ch4_alin_in_keep"); }));
    // In the tent the woman says whom he has struck down before she lets him hold the cloth; 绯垣 comes after the name is finished, and that line
    // stands before his first one, because the engine reads from it that he comes later.
    const auto tent = World::Talk(world.chapter4, "line_ch4_room_tent_01");
    std::size_t stitched = 0, comes = 0;
    for (std::size_t i = 0; i < tent.size(); ++i) { if (Has(tent[i]->setsFlags, "flag_ch4_red_names")) stitched = i; if (tent[i]->speaker == "绯垣" && !comes) comes = i; }
    CHECK(stitched > 0 && comes == stitched + 1 && tent[stitched]->speaker == "绣旗的女人");
    CHECK(std::any_of(tent.begin(), tent.end(), [](const LineDef* l) { return Says(*l, "打着旗来"); }));
    // How much is read there: 26 lines. Why Higaki has risen he says here, in one sentence, because everybody passes the tent; the rest of it is told in the red camp, and only to whoever comes there.
    CHECK(tent.size() <= 26);
    for (const char* words : {"他家里，还有谁？", "我。", "没了？几百号人，全得爬起来！", "我就是来收旗的。"}) Expect(std::any_of(tent.begin(), tent.end(), [&](const LineDef* l) { return l->text == words; }), std::string("nobody in the tent says ") + words);
    CHECK(std::any_of(tent.begin(), tent.end(), [](const LineDef* l) { return Says(*l, "茂八") && Says(*l, "姜"); }));
    const auto redCamp = World::Talk(world.chapter4, "line_ch4_room_red_camp_01");
    CHECK(FindPlace(kTent)->depthMin == FindPlace(kTent)->depthMax && std::any_of(tent.begin(), tent.end(), [](const LineDef* l) { return l->speaker == "绯垣" && Says(*l, "亲手埋的人") && Says(*l, "捅我") && Says(*l, "再没有一个站起来过"); }));
    for (const LineDef* line : redCamp) Expect(!Says(*line, "起来") && !Says(*line, "捅大人"), line->id + " tells or asks what he has heard in the tent already");
    for (const char* words : {"左手少根小指头", "后来不敢抱了"}) Expect(std::any_of(redCamp.begin(), redCamp.end(), [&](const LineDef* l) { return Says(*l, words); }), std::string("nobody in the red camp says ") + words);
    // After the fight in the temple he looks at his banner without a word. Only then he says what he wants, in one sentence, and that is not what his lord has sent him for.
    const auto temple = World::Talk(world.chapter4, "line_ch4_room_meeting_01");
    CHECK(temple.size() == 9 && temple[7]->text == "……" && temple[7]->speaker == "左吉" && Has(temple[7]->setsFlags, "flag_ch4_betrayed") && temple[8]->speaker == "左吉" && Says(*temple[8], "绯垣") && Characters(temple[8]->text) <= 15);
    for (const LineDef* line : temple) Expect(!Says(*line, "饵") && !Says(*line, "白旗"), line->id + " explains what he only sees");
    // The ferry: his order is the last word of the talk there, both when he has stayed and when he has left.
    for (const char* head : {"line_ch4_room_ferry_01", "line_ch4_room_ferry_late_01"}) {
        const auto ferry = World::Talk(world.chapter4, head);
        CHECK(!ferry.empty() && Has(ferry.back()->setsFlags, kFirstOrder) && ferry.back()->speaker == "左吉");
    }
    // The end: 绯垣 gives up baton and banner, is dead before 柊木 comes, and the name lacks one stroke when Sakichi stops his hand.
    const auto defeat = World::Talk(world.chapter4, "line_ch4_higaki_defeat_01");
    std::size_t keep = 0, last = 0, clerk = 0, missing = 0, promoted = 0;
    for (std::size_t i = 0; i < defeat.size(); ++i) {
        CHECK(defeat[i]->speaker != "严景");
        if (Says(*defeat[i], "上头的名字，一个也别丢")) keep = i;
        if (defeat[i]->speaker == "绯垣") last = i;
        if (defeat[i]->speaker == "柊木" && !clerk) clerk = i;
        if (Says(*defeat[i], "还差一横")) missing = i;
        if (Has(defeat[i]->setsFlags, "flag_ch4_promoted")) promoted = i;
    }
    CHECK(keep > 0 && last > keep && clerk > last && missing > clerk && promoted > missing && defeat.back()->speaker == "左吉");
    // What the promotion costs stands between the baton and the name.
    CHECK(std::any_of(defeat.begin() + static_cast<std::ptrdiff_t>(clerk), defeat.begin() + static_cast<std::ptrdiff_t>(missing), [](const LineDef* l) { return l->speaker == "左吉" && Says(*l, "豁牙") && Says(*l, "弥平"); }));

    // Section "story" of the file: what the engine has to know about the chapter.
    std::vector<ChapterStory> stories;
    Good(LoadChapterStory(Parse(ReadData("narrative/chapter4.json")), stories));
    CHECK(stories.size() == 1);
    if (stories.empty()) return;
    const ChapterStory& story = stories[0];
    CHECK(story.chapter == "ch4" && story.goalFlag == "flag_ch4_goal" && !story.goal.empty() && !story.setOut.empty() && !story.setOutAgain.empty());
    // What he wants turns in the temple, and nowhere else: after that night he looks for 绯垣 himself.
    CHECK(story.nextGoalFlag == "flag_ch4_betrayed" && Characters(story.nextGoal) <= 12 && story.nextGoal.find("绯垣") != std::string::npos && story.nextGoal.find("收") == std::string::npos);
    // The card names no place of which nobody has spoken; and the same words stand there after he has met him and lost.
    for (const RoomDef& room : Chapter().rooms) for (const std::string* goal : {&story.goal, &story.nextGoal})
        if (goal->find(room.name) != std::string::npos) Expect(std::any_of(world.chapter4.begin(), world.chapter4.end(), [&](const LineDef& l) { return Says(l, room.name.c_str()); }), "the goal speaks of " + room.name + ", and nobody else does");
    CHECK(story.nextGoal.find("见") == std::string::npos);
    for (const auto& [here, before] : {std::pair<std::string, bool>{kTent, true}, {kMeeting, false}}) {
        Playthrough play = After3(world, reached, {});
        CHECK(GoalNow(story, play.profile).empty());
        play.Begin("ch4");
        for (int d = 1; d < kBossDepth && !play.visited.count(here); ++d) { CHECK(GoalNow(story, play.profile) == story.goal); play.Enter(kPath[static_cast<std::size_t>(d - 1)], d); }
        CHECK(GoalNow(story, play.profile) == (before ? story.goal : story.nextGoal));
        play.Die("enemy_monk"); play.Begin("ch4");
        CHECK(GoalNow(story, play.profile) == (before ? story.goal : story.nextGoal));
        for (int d = 1; d < kBossDepth; ++d) play.Enter(kOther[static_cast<std::size_t>(d - 1)], d);
        play.MeetBoss(); play.Pass(2); play.Win();
        CHECK(GoalNow(story, play.profile).empty());
    }
    CHECK(story.clues.empty() && story.fallenLines.empty());
    CHECK(story.walkUp == std::vector<std::string>{"柊木"});
    CHECK(story.bossSpeakers == (std::vector<std::pair<std::string, int>>{{"绯垣", 0}}));
    // The first morning begins over black, and the lord is gone when the picture comes: he has no body in this chapter.
    std::size_t reveal = 0, voice = 0;
    for (std::size_t i = 0; i < morning.size(); ++i) { if (morning[i]->id == story.revealLine) reveal = i; if (morning[i]->speaker == "严景") voice = i; }
    CHECK(reveal == voice + 1 && morning[reveal]->minDeaths == 0 && morning[reveal]->needsFlags.empty());
}

static void Rooms(const World& world) {
    // Every room of the run has a scene of its own, and another one for the story told afterwards.
    CHECK(Chapter().rooms.size() == 16 && Chapter().roomsBeforeBoss == kBossDepth - 1 && Chapter().bossId == kHigaki);
    for (const RoomDef& room : Chapter().rooms) for (const bool retold : {false, true}) {
        if (room.id == kField) continue;
        const auto own = std::count_if(world.chapter4.begin(), world.chapter4.end(), [&](const LineDef& l) { return l.scene == "room" && !l.repeatable && l.roomIds == std::vector<std::string>{room.id} && Has(l.needsFlags, kCleared) == retold; });
        Expect(own >= 1, std::string(retold ? "no retold scene of its own: " : "no scene of its own: ") + room.id);
        if (!retold) Expect(own >= 2, room.id + " has nothing to say when he comes a second time");
    }
    for (const RoomDef& room : Chapter().rooms) Expect(room.beat == std::any_of(kBeats.begin(), kBeats.end(), [&](const auto& beat) { return beat.first == room.id; }), room.id + ": a beat for one of the two, and not for the other");
    // Whoever is called 赤甲兵 as a veteran wears red, and the nameless army has no colour: which rooms are whose stands in bodies/chapter4.json.
    for (const LineDef& line : world.chapter4) if (line.scene == "veteran" && !line.roomIds.empty()) {
        const bool red = line.speaker == "赤甲兵";
        const std::set<std::string> theirs{"room_ch4_marching_camp", "room_ch4_red_ridge", "room_ch4_name_tent", "room_ch4_horse_fence", "room_ch4_dyke", "room_ch4_red_camp", "room_ch4_red_guard", "room_ch4_flag_field"};
        for (const auto& id : line.roomIds) Expect(theirs.count(id) == (red ? 1u : 0u), line.id + ": the wrong army in " + id);
    }
    // Who knows him: whoever speaks of last time asks whether there was one, and wherever somebody can wait for him there are two words for a first visit.
    for (const LineDef& line : world.chapter4) if (line.scene == "veteran") Expect((line.minChapterFails > 0) == SpeaksOfLastTime(line), line.id + (line.minChapterFails ? " waits for a failure and does not speak of it" : " speaks of last time to a stranger"));
    for (const RoomDef& room : Chapter().rooms) if (room.kind == RoomKind::Combat)
        Expect(std::count_if(world.chapter4.begin(), world.chapter4.end(), [&](const LineDef& l) { return l.scene == "veteran" && l.repeatable && !l.minChapterFails && l.killedBy.empty() && Has(l.roomIds, room.id); }) >= 2, "whoever knows him in " + room.id + " has no word for a first visit");
    // He is of any kind of those who fight there, so what he says does not tell with what; only the lines of his killer do. And he waits until the others have spoken,
    // while the player runs: in the rooms where he can be, the others say one line as he comes in, and a short one where the banner can be won after a few seconds.
    for (const LineDef& line : world.chapter4) if (line.scene == "veteran" && line.killedBy.empty()) for (const char* word : {"枪", "刀", "箭", "弓", "鼓", "捅", "罐", "念"}) Expect(!Says(line, word), line.id + " can be said by somebody who has no such thing");
    // And whoever speaks to him when it is quiet has fought there, in every group of the room: a voice without a body is nobody.
    static const std::map<std::string, const char*> kFighters{{"薙刀僧", "enemy_monk"}, {"鼓手", "enemy_drummer"}, {"冲阵武者", "enemy_charger"}, {"竹束手", "enemy_shield_bearer"}, {"焙烙手", "enemy_bomber"},
        {"弓手", "enemy_archer"}, {"枪足轻", "enemy_spear_wall"}, {"铁炮足轻", "enemy_musketeer"}, {"乱波", "enemy_ambusher"}};
    int bodies = 0;
    for (const auto& head : World::Heads(world.chapter4)) {
        const auto talk = World::Talk(world.chapter4, head);
        if (talk[0]->scene != "room" || !talk[0]->afterFight) continue;
        for (const LineDef* line : talk) if (const auto who = kFighters.find(line->speaker); who != kFighters.end())
            for (const auto& id : talk[0]->roomIds) if (const RoomDef* room = FindPlace(id)) for (const auto& group : room->groups) { ++bodies; Expect(Has(group, who->second), line->id + ": " + line->speaker + " is not in every group of " + id); }
    }
    CHECK(bodies > 20);
    for (const auto& head : World::Heads(world.chapter4)) {
        const auto talk = World::Talk(world.chapter4, head);
        if (talk[0]->scene != "room_enter") continue;
        for (const auto& id : talk[0]->roomIds) if (const RoomDef* room = FindPlace(id); room && room->kind == RoomKind::Combat)
            Expect(talk.size() == 1 && (room->encounter.kind != EncounterKind::Seize || Characters(talk[0]->text) <= 18), head + " goes on for so long that whoever knows him is not heard");
    }
    // The rooms of today's map come after the temple anyhow. Whoever speaks of that night asks for it all the same: the map can change.
    for (const char* id : {"line_ch4_enter_bamboo_02", "line_ch4_enter_red_camp_guns"})
    {
        const LineDef* line = World::Line(world.chapter4, id);
        Expect(line && Has(line->needsFlags, "flag_ch4_betrayed") && Has(line->blocksFlags, "flag_ch4_met_higaki"), std::string(id) + " does not ask whether that night has been");
    }
    // What he says as he comes in is said by somebody who looks about, not read out to him: no question that the player is to answer, and nobody in it whom a group of this room lacks.
    for (const LineDef& line : world.chapter4) if (line.scene == "room_enter" && line.speaker == "左吉" && line.roomIds.size() == 1) {
        for (const char* word : {"还是外头", "还是拔旗", "往哪儿让", "靶子", "插"}) Expect(!Says(line, word), line.id + " reads out the lesson of the room");
        const RoomDef* room = FindPlace(line.roomIds[0]);
        for (const auto& [word, who] : std::vector<std::pair<const char*, const char*>>{{"抡刀", "enemy_monk"}, {"罐子", "enemy_bomber"}, {"鼓", "enemy_drummer"}, {"火绳", "enemy_musketeer"}, {"箭", "enemy_archer"}, {"灶后头", "enemy_ambusher"}})
            if (Says(line, word)) for (const auto& group : room->groups) Expect(Has(group, who), line.id + " speaks of " + who + ", who is not in every group of " + room->id);
    }
}

// Chapters 1 to 3 must sound the same with the fourth file loaded, before chapter 4 is open.
static void EarlierChaptersStayAsTheyAre(const World& world) {
    World alone = world;
    alone.lines = world.before;
    alone.Sort();
    std::set<std::string> with, without;
    for (const int deaths : {0, 1, 4, 14}) for (const bool everything : {false, true}) for (const bool other : {false, true}) {
        const Past past{deaths, deaths / 2, deaths / 2, everything, other, !other, other};
        Playthrough a = After3(world, with, past), b = After3(alone, without, past);
        CHECK(a.profile.seenLines == b.profile.seenLines && a.profile.flags == b.profile.flags);
    }
    CHECK(with == without);
}

static void NamedCases(const World& world) {
    std::set<std::string> reached;
    {   // Lost to 绯垣, then to somebody else: at the next meeting he still knows him, and so does Sakichi.
        Playthrough play = After3(world, reached, {});
        Walk(play, kPath, 10); play.MeetBoss(); play.Die(kHigaki); play.Show("hub");
        Walk(play, kOther, 3); play.Die("enemy_monk"); play.Show("hub");
        CHECK(play.heard.count("line_ch4_intro_after_higaki_01"));
        Walk(play, kPath, 10);
        CHECK(play.First("boss_intro") == "line_ch4_higaki_again_01");
        play.MeetBoss(); play.Die(kHigaki);
        for (const char* id : {"line_ch4_higaki_robe_01", "line_ch4_higaki_heads_01", "line_ch4_higaki_cloth_01"}) { Walk(play, kOther, 10); CHECK(play.First("boss_intro") == id); play.MeetBoss(); play.Die(kHigaki); }
        Walk(play, kPath, 10); CHECK(!play.Next("boss_intro").empty());                           // and then still a word
    }
    for (const Boat boat : {Boat::Full, Boat::First}) {      // The ferry, and what is left of it afterwards
        const bool full = boat == Boat::Full;
        Playthrough play = After3(world, reached, {0, 0, 0, true, false, false, false});
        play.boat = boat;
        Walk(play, kPath, 9);
        CHECK(play.heard.count("line_ch4_room_ferry_01") == (full ? 1u : 0u) && play.heard.count("line_ch4_room_ferry_late_01") == (full ? 0u : 1u));
        if (full) CHECK(play.heard.count("line_ch4_room_ferry_04") && !play.heard.count("line_ch4_room_ferry_05"));                // how many are across
        CHECK(play.profile.HasFlag("flag_ch4_jar") == full && play.profile.HasFlag(kBoatFull) == full && play.profile.HasFlag(kFirstOrder));
        play.Die("enemy_musketeer");
        CHECK(play.First("hub") == "line_hub_ch4_who_are_you_01");
        play.TalkToEveryone();
        CHECK(play.heard.count("line_hub_ch4_jar_01") == (full ? 1u : 0u) && play.heard.count("line_hub_ch4_jar_unheard_01") == (full ? 0u : 1u));
        CHECK(play.heard.count("line_hub_ch4_all_aboard_01") == (full ? 1u : 0u) && play.heard.count("line_hub_ch4_not_all_aboard_01") == (full ? 0u : 1u));
        // From now on he is a stranger to 豁牙, in the camp, at the stove and at the ferry; nobody asks again whether they know him.
        play.boat = Boat::Full;                              // and that this time all six get across takes nothing back
        Walk(play, kOther, 9);
        for (const char* id : {"line_ch4_intro_stranger_01", "line_ch4_room_camp_stranger_01", "line_ch4_room_kitchen_after_01", "line_ch4_room_ferry_again_01"}) Expect(play.heard.count(id) > 0, std::string("never heard: ") + id);
        play.Die("enemy_musketeer"); play.TalkToEveryone();
        CHECK(play.heard.count("line_hub_ch4_jar_01") + play.heard.count("line_hub_ch4_jar_unheard_01") == 1);
    }
    for (const bool kitchen : {false, true}) {               // Who has left first learns the name of the second man there, unless he has heard it at the stove
        Playthrough play = After3(world, reached, {});
        play.boat = Boat::First;
        Walk(play, kitchen ? kOther : kPath, 9);
        CHECK(play.heard.count("line_ch4_room_ferry_late_02") == (kitchen ? 1u : 0u) && play.heard.count("line_ch4_room_ferry_late_03") == (kitchen ? 0u : 1u));
        for (const char* id : {"line_ch4_room_ferry_late_02", "line_ch4_room_ferry_late_03"}) CHECK(Says(*World::Line(world.chapter4, id), "弥平"));
        // Leaves them a second time, and now one of them can still ask. The lie is told once, and only to whom it is one.
        play.Die("enemy_monk"); play.Show("hub");
        Walk(play, kitchen ? kOther : kPath, 9);
        CHECK(play.heard.count("line_ch4_room_ferry_again_left_02") == 1);
        play.Die("enemy_monk"); play.Show("hub"); play.boat = Boat::Full;
        Walk(play, kOther, 9);
        CHECK(play.heard.count("line_ch4_room_ferry_again_01") == 1);
    }
    {   // All six across this time: nobody lies
        Playthrough play = After3(world, reached, {});
        play.boat = Boat::First; Walk(play, kPath, 9); play.Die("enemy_monk"); play.Show("hub");
        play.boat = Boat::Full; Walk(play, kPath, 9);
        CHECK(!play.heard.count("line_ch4_room_ferry_again_left_01") && play.heard.count("line_ch4_room_ferry_again_01"));
    }
    for (const bool before : {false, true}) {                // The guard sends him to 绯垣, but not whoever comes from there
        Playthrough play = After3(world, reached, {});
        Walk(play, kOther, 10); if (before) { play.MeetBoss(); play.Die(kHigaki); } else play.Die("enemy_monk");
        play.Show("hub");
        play.Begin("ch4");
        for (int d = 1; d < kBossDepth; ++d) play.Enter(kPath[static_cast<std::size_t>(d - 1)], d);
        CHECK(play.heard.count("line_ch4_room_guard_05") == (before ? 0u : 1u) && play.heard.count("line_ch4_room_guard_09") == (before ? 1u : 0u));
    }
    {   // An old chapter told again after the ferry: 豁牙 has a word there, and it is not that of somebody who knows him
        Playthrough play = After3(world, reached, {3, 2, 2, false, false, true, false});
        Walk(play, kPath, 9); play.Die("enemy_monk"); play.TalkToEveryone();
        for (const char* told : {"ch2", "ch3"}) for (int time = 0; time < 12; ++time) { play.Begin(told); play.Die("enemy_archer"); play.Show("hub"); play.TalkToEveryone(); play.Show("hub"); }
        CHECK(play.heard.count("line_hub_ch4_bark_call_01") == 1);
    }
    {   // Who stayed, but fell, or gave up the run before the talk: the ferry is still before him, and 豁牙 still knows him.
        Playthrough play = After3(world, reached, {0, 0, 0, true, false, false, false});
        Walk(play, kPath, 9, true); play.Die("enemy_spear_wall"); play.TalkToEveryone();
        CHECK(!play.profile.HasFlag(kFirstOrder) && !play.heard.count("line_hub_ch4_who_are_you_01"));
        Walk(play, kPath, 9);
        CHECK(play.heard.count("line_ch4_room_ferry_01") && play.profile.HasFlag(kFirstOrder));
    }
    {   // A plain fight there, without the order: the talk still fits, and says no number.
        Playthrough play = After3(world, reached, {});
        play.boat = Boat::None;
        Walk(play, kPath, 9);
        CHECK(play.heard.count("line_ch4_room_ferry_05") && !play.heard.count("line_ch4_room_ferry_04") && play.profile.HasFlag(kFirstOrder));
        play.Die("enemy_monk"); play.Show("hub"); Walk(play, kPath, 9);
        CHECK(!play.heard.count("line_ch4_room_ferry_again_left_01") && play.heard.count("line_ch4_room_ferry_again_01"));       // he has never left anybody
    }
    for (const bool mound : {false, true}) for (const bool rung : {false, true}) {     // what chapter 3 has left behind
        Playthrough play = After3(world, reached, {5, 0, 0, true, false, mound, rung});
        Walk(play, kPath, 6); play.Die("enemy_bomber"); play.TalkToEveryone();
        CHECK(play.heard.count("line_hub_ch4_steady_roll_01") == (rung ? 0u : 1u) && play.heard.count("line_hub_ch4_broken_roll_01") == (rung ? 1u : 0u));
        CHECK(play.heard.count("line_hub_ch4_half_sentence_01") == 1);
        CHECK(play.heard.count("line_hub_ch4_stake_wood_01") == (mound ? 1u : 0u) && play.heard.count("line_hub_ch4_still_stop_01") == (mound ? 1u : 0u));
        if (world.Knows("room_before")) {                    // the bowl of water is spoken of only by who has seen it
            CHECK(play.heard.count("line_ch4_meeting_01") == 1);
            int bowl = 0;
            for (const LineDef* line : World::Talk(world.chapter4, "line_ch4_meeting_01")) {
                const bool of = Says(*line, "碗水") || Says(*line, "喊渴") || Says(*line, "独子") || Says(*line, "背到末一个");
                bowl += of;
                if (of || Has(line->needsFlags, "flag_ch3_mound_son")) Expect(play.heard.count(line->id) == (mound ? 1u : 0u), line->id + (mound ? " is kept from who has been below" : " speaks of what he has not seen"));
            }
            CHECK(bowl == 4);
        }
    }
    {   // After the first talk of a return he speaks to whom he likes, and everybody still knows only what he can know.
        std::vector<std::string> people{"寂舟", "与市", "嘉平", "孩子", "豁牙"};
        std::sort(people.begin(), people.end());
        do {
            Playthrough play = After3(world, reached, {3, 1, 1, true, true, true, false});
            for (int fail = 1; fail <= kFailures; ++fail) {
                const bool boss = fail >= 6 && fail % 3 == 0;
                Walk(play, fail % 2 ? kPath : kOther, fail < 4 ? 4 : 10);
                if (boss) play.MeetBoss();
                play.Die(boss ? kHigaki : "enemy_monk");
                play.Show("hub");
                for (const auto& who : people) play.TalkTo(who);
            }
            for (const char* id : {"line_hub_ch4_threads_01", "line_hub_ch4_jar_01", "line_hub_ch4_boat_01", "line_hub_ch4_looked_back_01", "line_hub_ch4_sparrow_01", "line_hub_ch4_string_01"}) Expect(play.heard.count(id) > 0, std::string("never heard: ") + id);
        } while (std::next_permutation(people.begin(), people.end()));
    }
    // Won at the first try, and told again: who listens depends on whom he has met and what he has told already.
    struct Listener { bool named, first, second, third; int deaths; const char* head; };
    for (const Listener& one : {Listener{false, false, false, false, 5, "line_ch4_retold_met_01"}, Listener{true, false, false, false, 0, "line_ch4_retold_new_child_01"}, Listener{false, true, false, false, 0, "line_ch4_retold_after_sickle_01"}, Listener{false, false, true, false, 0, "line_ch4_retold_after_spear_01"}, Listener{false, true, true, true, 0, "line_ch4_retold_later_01"}}) {
        Playthrough play = After3(world, reached, {one.deaths, 0, 0, true, one.named, false, false});
        for (const auto& [told, id] : {std::pair<bool, const char*>{one.first, "ch1"}, {one.second, "ch2"}, {one.third, "ch3"}}) if (told) { play.Begin(id); play.Die("enemy_archer"); play.TalkToEveryone(); }
        Walk(play, kPath, 10); play.MeetBoss(); play.Pass(2); play.Win(); play.TalkToEveryone();
        for (const char* id : {"line_hub_ch4_your_seat_01", "line_hub_ch4_horse_aboard_01", "line_hub_ch4_own_bowl_01"}) Expect(play.heard.count(id) > 0, std::string("never heard after the victory: ") + id);
        play.Begin("ch4");
        Expect(play.heard.count(one.head) > 0 && play.profile.HasFlag("flag_ch4_retelling"), std::string("told to somebody else than in ") + one.head + play.history);
        for (int d = 1; d < kBossDepth; ++d) play.Enter(kOther[static_cast<std::size_t>(d - 1)], d);
        play.MeetBoss(); play.Pass(2); play.Win(); play.TalkToEveryone();
        CHECK(play.heard.count("line_ch4_retold_defeat_01"));
    }
    for (const auto& killer : Killers()) {                    // whoever kills him, somebody at the ferry has words about it
        const bool boss = killer == kHigaki;
        Playthrough play = After3(world, reached, {5, 2, 1, true, false, true, false});
        for (int fail = 0; fail < 4; ++fail) { Walk(play, kPath, boss ? 10 : 5); if (boss) { play.MeetBoss(); play.Pass(std::min(fail, 2)); } play.Die(killer); play.TalkToEveryone(); }
        int own = 0, all = 0;
        for (const auto& head : World::Heads(world.chapter4)) {
            const LineDef& line = *World::Line(world.chapter4, head);
            if (line.scene != "hub" || line.killedBy != killer) continue;
            ++all; own += play.heard.count(head) > 0;
        }
        Expect(own > 0, "nobody at the ferry has a word about " + killer);
        if (boss) Expect(own == all && all == 7, killer + ": " + std::to_string(own) + " of " + std::to_string(all) + " talks about 绯垣");
        else Expect(std::any_of(world.chapter4.begin(), world.chapter4.end(), [&](const LineDef& l) { return l.killedBy == killer && l.scene == "veteran"; }) == CanWait(killer), "a veteran among " + killer + ", or none where there should be one");
        if (killer == "enemy_monk" || killer == "enemy_drummer") Expect(own == all && own >= 3, "too few words about the new " + killer);
    }
}

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    World world = LoadWorld();
    world.Sort();
    FirstFailures(world, shard);
    if (shard.Owns(0)) { Text(world); Flags(world); HeForgets(world); Beats(world); Rooms(world); }
    if (shard.Owns(1)) { NamedCases(world); EarlierChaptersStayAsTheyAre(world); }
    if (shard.Owns(2)) EveryLineIsReachable(world);
    return Report("narrative_chapter4");
}
