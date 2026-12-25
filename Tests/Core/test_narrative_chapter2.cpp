// Checks the script of chapter 2 by playing through its history, together with the script of chapter 1, as the game loads them.
// Shards: 4
#include "Shipped2.h"
#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
using namespace shipped;

static const std::vector<std::string> kKillers{"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger", "enemy_archer", "enemy_musketeer", "enemy_shield_bearer", "enemy_bomber", "boss_gensai"};
static const std::string kCleared = "flag_ch2_cleared", kWarned = "flag_ch2_sugino_warned", kOrder = "flag_ch2_order_heard", kStood = "flag_ch2_stood_guard", kAllHouses = "flag_ch2_sugino_all";
static const std::string kRange = "room_ch2_range", kSugino = "room_ch2_sugino", kPlatform = "room_ch2_gun_platform";
constexpr int kBossDepth = 10, kMaxCharacters = 60, kFailures = 12;
static const std::set<std::string> kDuringTheFight{"room_enter", "veteran", "encounter_left", "encounter_door", "boss_phase"};      // nobody waits for a key here

// Section 5.1 of the design document. Rooms() below checks the run data against this table.
struct Place { std::string id; int depthMin, depthMax; bool fight; };
static const std::vector<Place> kRooms{
    {"room_ch2_march_road", 1, 1, true}, {"room_ch2_drill_yard", 1, 3, true}, {"room_ch2_lime_slope", 1, 3, true}, {"room_ch2_kiln_row", 2, 5, true},
    {"room_ch2_saltpeter_shed", 3, 6, true}, {"room_ch2_quartermaster", 3, 5, false}, {"room_ch2_cart_pass", 3, 6, true}, {"room_ch2_copy_house", 4, 5, true},
    {"room_ch2_powder_store", 3, 5, true}, {"room_ch2_bundle_trench", 5, 5, true}, {kRange, 6, 6, false}, {"room_ch2_stove_rest", 5, 6, false},
    {"room_ch2_night_ford", 7, 9, true}, {"room_ch2_cedar_pass", 7, 9, true}, {"room_ch2_sugino_gate", 7, 9, true}, {kSugino, 9, 9, false}, {kPlatform, 10, 10, true}};
// The beats of the story (section 5.6), and the flag that each of them writes. Until it is written, the room is the only door on its
// first floor (section 5.2), so nobody can get past it.
static const std::vector<std::pair<std::string, std::string>> kBeats{{"room_ch2_march_road", "flag_ch2_toothless"}, {"room_ch2_copy_house", "flag_ch2_pages_found"}, {kRange, kOrder}, {kSugino, kWarned}};
static const Place* FindPlace(const std::string& id) { for (const Place& r : kRooms) if (r.id == id) return &r; return nullptr; }

static int Characters(const std::string& text) {
    return static_cast<int>(std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}
static bool Has(const std::vector<std::string>& items, const std::string& item) { return std::find(items.begin(), items.end(), item) != items.end(); }
static bool StartsWith(const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; }
static bool Mentions(const LineDef& line, const char* word) { return line.speaker.find(word) != std::string::npos || line.text.find(word) != std::string::npos; }
static bool Expect(bool good, const std::string& what) {
    CHECK(good);
    if (!good && g_failures <= 40) std::printf("  %s\n", what.c_str());
    return good;
}

struct World {
    std::vector<LineDef> lines, chapter1, chapter2;          // all together as the game has them; each file by itself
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
};

static World LoadWorld() {
    World world;
    world.chapter1 = Script();
    Good(LoadLines(Parse(ReadData("narrative/chapter2.json")), world.chapter2));
    world.lines = world.chapter1;
    Good(LoadLines(Parse(ReadData("narrative/chapter2.json")), world.lines));       // no id of one is in the other
    const std::set<std::string> heads = World::Heads(world.chapter2);
    for (const LineDef& line : world.chapter2) {
        const bool counts = line.minChapterFails || line.minPhasesPassed, facts = Has(line.needsFlags, "fact_helping_hand") || Has(line.needsFlags, "fact_veteran_beaten");
        if (!heads.count(line.id)) CHECK(!counts && !facts && !line.phase);                   // only an opening asks what happened on the road
        if (counts) CHECK(line.scene == "hub" && line.chapter == "ch2");
        if (line.minPhasesPassed) CHECK(line.killedBy == "boss_gensai");
        if (heads.count(line.id) && line.scene == "boss_phase") CHECK(line.phase == 1 || line.phase == 2);
    }
    return world;
}

// The person who has to have been introduced, and by which flag. Whoever is not in the list is met where he stands.
static const std::vector<std::pair<std::string, std::string>> kIntroductions{
    {"寂舟", "flag_met_nun"}, {"与市", "flag_met_yoichi"}, {"嘉平", "flag_met_kahei"}, {"玄斋", "flag_ch2_met_gensai"}, {"豁牙", "flag_ch2_toothless"}};
// What people say only to somebody who has seen or told the other thing first. After the first talk of a return the player chooses
// whom to speak to, so an order of priorities is not enough.
static const std::vector<std::pair<std::string, std::string>> kFirst{
    {"line_hub_ch2_who_first_01", "line_hub_ch2_door_01"}, {"line_hub_ch2_gensai_toothless_01", "line_hub_ch2_door_01"}, {"line_hub_ch2_one_word_01", "line_hub_ch2_door_01"},
    {"line_hub_ch2_missing_dot_01", "line_hub_ch2_pages_01"}, {"line_ch2_room_road_06", "line_ch1_room_missing_tooth_01"}};

// Plays the scene calls the game makes.
struct Playthrough {
    const World& world;
    std::set<std::string>& reached;
    Profile profile{};
    RunSummary last{};
    std::string chapter = "ch1";
    std::set<std::string> heard{}, said{}, visited{};
    std::string history{};
    int characters = 0;
    bool veteranBeaten = false;                              // on this run, the man who knew him
    bool met = false, recognised = false, diedSinceMeeting = false, won = false;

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

    // Returns true when the scene opened with something new.
    bool Show(std::string_view scene, int phase = 0) { return Show(scene, last, phase); }
    bool Show(std::string_view scene, const RunSummary& before, int phase = 0) {
        const auto shown = SelectScene(Now(scene), profile, before, scene, phase);
        const bool fighting = kDuringTheFight.count(std::string(scene)) > 0;
        const auto holdsAfter = [&](const std::string& flag) {
            return profile.HasFlag(flag) || std::any_of(shown.begin(), shown.end(), [&](const LineDef* l) { return Has(l->setsFlags, flag); });
        };
        const bool cleared = profile.HasFlag(kCleared);
        for (const LineDef* line : shown) {
            const std::string where = line->id + " after" + history;
            const bool ofChapter2 = line->id.find("_ch2_") != std::string::npos;
            CHECK(line->scene == scene && (line->repeatable || !heard.count(line->id)));
            if (!line->repeatable) Expect(said.insert(line->speaker + line->text).second, "said twice: " + where);
            if (chapter == "ch2" && scene != "hub") Expect(ofChapter2, "a line of chapter 1 in chapter 2: " + where);
            if (chapter == "ch1") Expect(!ofChapter2 || scene == "hub", "a line of chapter 2 in chapter 1: " + where);
            if (ofChapter2) {
                characters += line->repeatable || fighting ? 0 : Characters(line->text);
                // In the shooting range Gensai is only a voice, and at the road 豁牙 introduces himself, there also before the fight.
                for (const auto& [speaker, flag] : kIntroductions) if (line->speaker == speaker && scene != "room" && scene != "room_enter" && scene != "encounter_left" && scene != "boss_defeat") Expect(holdsAfter(flag), "speaks before being introduced: " + where);
                if (cleared && scene != "hub" && scene != "boss_phase") Expect(Has(shown.front()->needsFlags, kCleared) || shown.front()->id == "line_ch2_gensai_defeat_01", "old line after the clear: " + where);
                if (cleared) Expect(line->killedBy.empty(), "treats a story as a real death: " + where);
                if (line->afterFight) Expect(FindPlace(profile.run.roomId) && FindPlace(profile.run.roomId)->fight, "talks about a beaten enemy where nobody fought: " + where);
                if (Mentions(*line, "葛叶大人")) Expect(cleared, "promoted too early: " + where);
            }
            for (const auto& [later, first] : kFirst) if (line->id == later) Expect(heard.count(first) > 0, "before " + first + ": " + where);
            heard.insert(line->id);
            reached.insert(line->id);
        }
        const bool fresh = !shown.empty() && !shown.front()->repeatable;
        std::vector<const LineDef*> kept;
        for (const LineDef* line : shown) kept.push_back(line);
        MarkSeen(kept, profile);
        return fresh;
    }
    void Begin(const std::string& id) {
        chapter = id;
        profile.run = {}; profile.run.active = true; profile.run.chapterId = id; ++profile.runs;
        auto time = std::find_if(profile.times.begin(), profile.times.end(), [&](const Profile::ChapterTime& t) { return t.id == id; });
        if (time == profile.times.end()) { profile.times.push_back({}); time = profile.times.end() - 1; time->id = id; }
        if (!time->cleared) ++time->attempts;                 // as RunDirector::Begin does
        profile.run.help = HelpingHand(Both(), profile, id);
        veteranBeaten = false;
        history += " | " + id;
        const bool fresh = Show("intro");
        if (profile.runs == 1) CHECK(fresh);
    }
    // With `falls` he dies in the fight, before anybody can say anything.
    void Enter(const std::string& id, int depth, bool falls = false) {
        profile.run.depth = depth;
        profile.run.roomId = id;
        history += " " + id.substr(9);
        Show("room_enter");
        if (falls) return;
        const std::string state = profile.HasFlag(kCleared) ? ", retold" : "";
        const bool first = visited.insert(id + state).second, spoken = Show("room");
        if (chapter == "ch2" && first && id != kPlatform) Expect(spoken, "silent on the first visit:" + history);
    }
    void MeetBoss() {
        Enter(kPlatform, kBossDepth);
        const std::string first = First("boss_intro"), where = first + " after" + history;
        const bool cleared = profile.HasFlag(kCleared);
        if (!cleared && !met) Expect(first == "line_ch2_gensai_wounds_01", "first meeting: " + where);      // the door has said that he is healed; then Gensai
        else if (!cleared && diedSinceMeeting && !recognised) { Expect(first == "line_ch2_gensai_again_01", "second meeting: " + where); recognised = true; }
        else if (!cleared && !recognised) Expect(!StartsWith(first, "line_ch2_gensai_bark_fourteen") && !StartsWith(first, "line_ch2_gensai_price"), "he cannot know the player yet: " + where);
        if (cleared) Expect(StartsWith(first, "line_ch2_retold_"), "a story is no real meeting: " + where);
        met = true;
        Show("boss_intro");
        Expect(profile.HasFlag("flag_ch2_met_gensai"), "met, but not noted:" + history);
        if (!cleared) Expect(heard.count("line_ch2_gensai_meet_06") > 0, "his wounds were bound, and Gensai has not spoken:" + history);
    }
    // He gets through so many of the phases.
    void Pass(int phases) {
        for (int phase = 1; phase <= phases; ++phase) {
            Show("boss_phase", phase);
            auto best = std::find_if(profile.bossPhasesPassed.begin(), profile.bossPhasesPassed.end(), [](const auto& b) { return b.first == "ch2"; });
            if (best == profile.bossPhasesPassed.end()) profile.bossPhasesPassed.emplace_back("ch2", phase); else best->second = std::max(best->second, phase);
        }
    }
    // Somebody in this room knows him. Only one of the kind that killed him may talk about that.
    void MeetVeteran(bool hisKiller) {
        RunSummary before = last;
        if (!hisKiller) before.killedBy.clear();
        const auto shown = SelectScene(Now("veteran"), profile, before, "veteran");
        if (!profile.HasFlag(kCleared)) Expect(!shown.empty(), "the veteran says nothing:" + history);
        for (const LineDef* line : shown) Expect(line->killedBy.empty() || hisKiller, line->id + " is said by somebody who did not do it:" + history);
        Show("veteran", before);
        veteranBeaten = hisKiller;
    }
    void Die(const std::string& killer) {
        last = {};
        last.chapterId = chapter; last.killedBy = killer; last.depth = profile.run.depth; last.help = profile.run.help; last.killerBeaten = veteranBeaten;
        profile.run = {};
        ++profile.deaths;
        diedSinceMeeting = diedSinceMeeting || met;
        history += " x" + killer;
    }
    void Win(Rank rank) {
        last = {};
        last.chapterId = chapter; last.depth = profile.run.depth; last.victory = true;
        profile.run = {};
        profile.SetFlag("flag_" + chapter + "_cleared");      // the code sets it before the scene is asked for
        for (auto& t : profile.times) if (t.id == chapter) t.cleared = true;
        profile.rank = std::max(profile.rank, rank);
        const std::string first = First("boss_defeat");
        if (chapter == "ch2") {
            if (!won) Expect(first == "line_ch2_gensai_defeat_01", "the first victory:" + history);
            else Expect(StartsWith(first, "line_ch2_retold_defeat"), "a later victory is told, not lived:" + history);
        }
        Show("boss_defeat");
        if (chapter == "ch2") { won = true; Expect(profile.HasFlag("flag_ch2_promoted"), "won without the promotion:" + history); }
        history += " won";
    }
    void TalkToEveryone() { while (Show("hub")) {} }
    // As the game does it once the first talk is over: everybody has only the talks that he holds himself.
    void TalkTo(const std::string& who) {
        for (const TalkHolder& holder : GroupByHolder(Now("hub"), "hub", "左吉", {"孩子"})) if (holder.who == who) {
            for (bool fresh = true; fresh;) {
                const auto shown = SelectScene(holder.lines, profile, last, "hub");
                fresh = !shown.empty() && !shown.front()->repeatable;
                if (!fresh) break;
                for (const LineDef* line : shown) {
                    for (const auto& [later, first] : kFirst) if (line->id == later) Expect(heard.count(first) > 0, "before " + first + ": " + line->id + " after" + history);
                    heard.insert(line->id);
                }
                MarkSeen(shown, profile);
            }
        }
    }
};

// Somebody who has been through chapter 1: some deaths there, and one talk or all of them after each.
static Playthrough After1(const World& world, std::set<std::string>& reached, int deaths, bool everything, bool childNamed) {
    static const std::vector<std::string> road{"room_ch1_village_gate", "room_ch1_sister_house", "room_ch1_headman_yard", "room_ch1_captive_cart", "room_ch1_temple_ruin", "room_ch1_quarry", "room_ch1_peddler", "room_ch1_charcoal_hut"};
    Playthrough play{world, reached};
    for (int run = 0; run <= deaths; ++run) {
        play.Begin("ch1");
        for (std::size_t d = 0; d < road.size(); ++d) play.Enter(road[d], static_cast<int>(d) + 1);
        if (childNamed && run == deaths) {
            for (const char* clue : {"clue_ch1_jizo_facing", "clue_ch1_well_rope"}) play.profile.SetFlag(clue);
            play.profile.SetFlag("flag_ch1_well_open");
            play.Enter("room_ch1_dry_well", 8);
        }
        play.Enter("room_ch1_gonzo_camp", 9);
        play.Show("boss_intro");
        if (run < deaths) play.Die("boss_gonzo"); else play.Win(Rank::Ashigaru);
        play.Show("hub");
        if (everything) play.TalkToEveryone();
    }
    play.profile.unlockedChapters = {"ch1", "ch2"};
    play.history = " (chapter 1 with " + std::to_string(deaths) + " deaths" + (everything ? ", all talks" : "") + (childNamed ? ", child named" : "") + ")";
    play.characters = 0;
    return play;
}

// One way through all the beats of the chapter; every other room is on the second.
static const std::vector<std::string> kPath{"room_ch2_march_road", "room_ch2_drill_yard", "room_ch2_kiln_row", "room_ch2_copy_house", "room_ch2_stove_rest", kRange, "room_ch2_night_ford", "room_ch2_sugino_gate", kSugino};
static const std::vector<std::string> kOther{"room_ch2_march_road", "room_ch2_lime_slope", "room_ch2_quartermaster", "room_ch2_powder_store", "room_ch2_bundle_trench", kRange, "room_ch2_cedar_pass", "room_ch2_night_ford", kSugino};

static void Walk(Playthrough& play, const std::vector<std::string>& path, int depth, bool falls = false) {
    play.Begin("ch2");
    for (int d = 1; d <= std::min(depth, kBossDepth - 1); ++d) play.Enter(path[static_cast<std::size_t>(d - 1)], d, falls && d == depth);
}

// Every one of the first twelve failures brings a new talk, whoever kills him and however much he talks. Ten is what the design asks for.
static void FirstFailures(const World& world, const Shard& shard) {
    std::vector<std::pair<std::string, std::function<std::string(int)>>> patterns;
    for (const auto& killer : kKillers) patterns.emplace_back(killer, [killer](int) { return killer; });
    patterns.emplace_back("in turn", [](int fail) { return kKillers[static_cast<std::size_t>(fail) % kKillers.size()]; });
    patterns.emplace_back("unknown killer", [](int) { return std::string("enemy_not_in_this_chapter"); });
    for (std::uint64_t seed = 1; seed <= 6; ++seed) patterns.emplace_back("random " + std::to_string(seed), [seed](int fail) { Rng rng(seed * 100 + static_cast<std::uint64_t>(fail)); return kKillers[rng.Below(8)]; });

    std::set<std::string> reached;
    int job = 0, histories = 0;
    for (const int before : {0, 2, 12}) for (const bool everythingBefore : {false, true}) for (const bool childNamed : {false, true}) {
        if (!shard.Owns(job++)) continue;
        const Playthrough start = After1(world, reached, before, everythingBefore, childNamed);
        for (const auto& [name, killerOf] : patterns) for (const int depth : {1, 5, 9}) for (const bool falls : {false, true}) for (const bool everything : {false, true}) {
            Playthrough play = start;
            for (int fail = 1; fail <= kFailures; ++fail) {
                const std::string killer = killerOf(fail);
                const bool toBoss = killer == "boss_gensai";
                Walk(play, fail % 2 ? kPath : kOther, toBoss ? kBossDepth : depth, falls && !toBoss);
                if (toBoss) { play.MeetBoss(); play.Pass(std::min(2, fail / 3)); }
                play.veteranBeaten = fail == 6;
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
    Playthrough stuck = After1(world, reached, 2, false, false);          // somebody who never gets past the first road
    for (int fail = 1; fail <= kFailures; ++fail) { Walk(stuck, kPath, 1, true); stuck.Die("enemy_charger"); stuck.TalkToEveryone(); }
    for (std::uint64_t seed = 1; seed <= 160; ++seed) {
        Rng rng(seed);
        Playthrough play = After1(world, reached, static_cast<int>(rng.Below(3)) * static_cast<int>(rng.Below(6)), rng.Below(2) == 0, rng.Below(2) == 0);
        const int runs = 5 + static_cast<int>(rng.Below(16));
        const std::uint32_t talks = rng.Below(3), skill = rng.Below(4);                       // skill 0 stays in the first rooms, 3 usually reaches the boss
        if (rng.Below(4) == 0) { play.Begin("ch1"); play.Die("enemy_archer"); play.TalkToEveryone(); }       // he has told chapter 1 to a child before he goes on
        for (int run = 0; run < runs; ++run) {
            const int depth = 1 + static_cast<int>(std::min(kBossDepth - 1u, (skill ? rng.Below(7) + skill * 2 : rng.Below(4))));
            play.Begin("ch2");
            std::set<std::string> used;
            for (int d = 1; d <= std::min(depth, kBossDepth - 1); ++d) {
                std::vector<const Place*> doors;
                for (const Place& r : kRooms) if (r.depthMin <= d && d <= r.depthMax && !used.count(r.id)) doors.push_back(&r);
                CHECK(!doors.empty());
                for (const auto& [id, flag] : kBeats) if (FindPlace(id)->depthMin == d && !play.profile.HasFlag(flag)) doors = {FindPlace(id)};
                const Place& room = *doors[rng.Below(static_cast<std::uint32_t>(doors.size()))];
                used.insert(room.id);
                play.Enter(room.id, d, room.fight && d == depth && depth < kBossDepth - 1 && rng.Below(2) == 0);
                if (room.fight && d >= 3 && rng.Below(3) == 0) play.MeetVeteran(StartsWith(play.last.killedBy, "enemy_") && rng.Below(2));
                // What the two encounters report. The well flags come from RunDirector::EncounterDone.
                if (room.id == kRange) { if (rng.Below(2)) play.profile.SetFlag(kStood); else play.Show("encounter_left"); }
                if (room.id == kSugino) {
                    const std::uint32_t doors_ = 3 + rng.Below(3);
                    for (std::uint32_t i = 0; i < doors_; ++i) play.Show("encounter_door");
                    if (doors_ == 5) play.profile.SetFlag(kAllHouses);
                }
            }
            const bool boss = depth >= kBossDepth - 1 && rng.Below(4) != 0;
            const bool wins = boss && rng.Below(4) == 0;
            if (boss) { play.MeetBoss(); play.Pass(wins ? 2 : static_cast<int>(rng.Below(3))); }
            if (wins) play.Win(Rank::Samurai);
            else play.Die(boss ? "boss_gensai" : kKillers[rng.Below(7)]);
            CHECK(!play.Next("hub").empty());
            for (std::uint32_t talk = 0; talks == 2 || talk <= talks; ++talk) if (!play.Show("hub")) break;
        }
    }
    std::size_t shown = 0;
    for (const LineDef& line : world.chapter2) {
        shown += reached.count(line.id);
        CHECK(reached.count(line.id) > 0);
        if (!reached.count(line.id)) std::printf("  never shown: %s\n", line.id.c_str());
    }
    std::printf("  %zu of %zu lines shown\n", shown, world.chapter2.size());
}

// Everything below Content/Data goes into the package.
static void OnlyDataIsShipped() {
    for (const auto& file : std::filesystem::recursive_directory_iterator(std::string(HATA_DATA_DIR) + "/narrative")) Expect(file.is_directory() || file.path().extension() == ".json", "would be packed: " + file.path().filename().string());
}

static void Text(const World& world) {
    static const std::set<std::string> people{"左吉", "豁牙", "瘦子", "柊木", "民夫", "硝土匠", "行商", "竹束手", "传令兵", "玄斋", "村人", "杉野名主", "孩子", "垒石头的孩子", "新来的孩子", "寂舟", "与市", "嘉平",
        "无旗兵", "枪足轻", "冲阵武者", "弓手", "铁炮足轻", "焙烙手"};
    int longest = 0, characters = 0;
    for (const LineDef& line : world.chapter2) {
        const int length = Characters(line.text);
        longest = std::max(longest, length);
        characters += length;
        CHECK(length <= kMaxCharacters);
        Expect(people.count(line.speaker) > 0, line.id + ": nobody knows " + line.speaker);
        CHECK(StartsWith(line.id, "line_ch2_") || StartsWith(line.id, "line_hub_ch2_"));
        CHECK(line.text.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789,.!?:;\"") == std::string::npos);
        // The spelling of 账, words of the old drafts, what only later chapters may tell, and what a person of the time would not say.
        for (const char* word : {"帐", "讨取", "无法格挡", "慧灯", "朔", "绯垣", "严景", "松风", "少年", "系统", "时间", "机会", "计划", "意义", "命运"}) Expect(!Mentions(line, word), line.id + " says " + word);
        for (const auto& id : line.roomIds) {
            const Place* room = FindPlace(id);
            Expect(room != nullptr, line.id + " names an unknown room " + id);
            if (room && line.afterFight) Expect(room->fight, line.id + " needs a fight in " + id);
            if (room) Expect(room->depthMax >= line.minDepth && room->depthMin <= line.maxDepth, line.id + " can never play in " + id);
        }
        if (!line.killedBy.empty()) CHECK(Has(kKillers, line.killedBy));
    }
    std::printf("  %d characters, longest line %d\n", characters, longest);
    CHECK(characters >= 6000 && characters <= 9000);

    // In the fighting he speaks in whole sentences of numbers. He never says 人, and he calls nobody by a name.
    for (const LineDef& line : world.chapter2) if (line.speaker == "玄斋") {
        for (const char* word : {"人", "左吉", "豁牙", "请"}) Expect(line.text.find(word) == std::string::npos, line.id + " is not how he speaks");
    }
}

static void Flags(const World& world) {
    std::set<std::string> set{kCleared, kStood, kAllHouses}, read, known;
    for (const LineDef& line : world.chapter1) known.insert(line.setsFlags.begin(), line.setsFlags.end());
    known.insert({"flag_ch1_cleared", "fact_last_victory", "fact_veteran_beaten", "fact_helping_hand"});
    known.insert("flag_ch4_first_order");                                                    // chapter 4: from there on 豁牙 does not know him any more
    for (const LineDef& line : world.chapter2) {
        for (const auto& flag : line.setsFlags) { Expect(StartsWith(flag, "flag_ch2_") && flag != kCleared && flag != kStood && flag != kAllHouses, line.id + " may not set " + flag); set.insert(flag); }
        for (const auto* flags : {&line.needsFlags, &line.blocksFlags}) read.insert(flags->begin(), flags->end());
    }
    for (const auto& flag : read) Expect(set.count(flag) || known.count(flag), flag + " is read and never written");
    for (const auto& flag : set) Expect(read.count(flag) > 0, flag + " is written and never read");

    // A line belongs to the time before the clear or to the story told afterwards, and only lines for the ferry may leave that open.
    for (const auto& id : World::Heads(world.chapter2)) {
        const LineDef& head = *World::Line(world.chapter2, id);
        const std::string& scene = head.scene;
        if (scene != "hub" && scene != "boss_defeat" && !(scene == "boss_phase" && head.repeatable)) Expect(Has(head.needsFlags, kCleared) != Has(head.blocksFlags, kCleared), id + " must belong to the time before the clear or to the replay");
        if (scene != "hub") Expect(head.chapter == "ch2", id + " can play in another chapter");
        if (!head.killedBy.empty()) Expect(Has(head.blocksFlags, kCleared), id + " reacts to a real death");
    }
}

// Section 5.6 of the design document: every beat in its room, and its flag written there.
static void Beats(const World& world) {
    std::set<std::string> reached;
    for (const bool everything : {false, true}) {
        Playthrough play = After1(world, reached, everything ? 5 : 0, everything, false);
        CHECK(play.First("intro") == "" || play.First("hub") != "");
        play.Begin("ch2");
        CHECK(play.heard.count("line_ch2_intro_first_01") && play.profile.HasFlag("flag_ch2_goal"));
        for (int d = 1; d < kBossDepth; ++d) {
            const std::string& id = kPath[static_cast<std::size_t>(d - 1)];
            for (const auto& [room, flag] : kBeats) if (room == id) CHECK(!play.profile.HasFlag(flag));
            play.Enter(id, d);
            for (const auto& [room, flag] : kBeats) if (room == id) CHECK(play.profile.HasFlag(flag));
        }
        play.MeetBoss();
        play.Win(Rank::Samurai);
        CHECK(play.heard.count("line_ch2_gensai_defeat_01"));
        // About 470 seconds of story in the first time through, at five characters a second.
        std::printf("  first time through: %d characters, %d seconds\n", play.characters, play.characters / 5);
        CHECK(play.characters / 5 <= 517);
        CHECK(play.First("hub") == "line_hub_ch2_struck_01");
    }
    // The defeat ends with the promotion, then the village that is struck out, and then he says nothing.
    const auto defeat = World::Talk(world.chapter2, "line_ch2_gensai_defeat_01");
    std::size_t promoted = 0, struck = 0;
    for (std::size_t i = 0; i < defeat.size(); ++i) {
        if (Has(defeat[i]->setsFlags, "flag_ch2_promoted")) promoted = i;
        if (Mentions(*defeat[i], "杉野村")) struck = i;
    }
    CHECK(promoted > 0 && struck > promoted && defeat.back()->speaker == "左吉" && defeat.back()->text == "……");

    // What the run code will ask for once the ferry shows a goal: section "story" of the file, as chapter 1 has it.
    const JsonValue json = Parse(ReadData("narrative/chapter2.json"));
    const JsonValue* story = json.Find("story");
    CHECK(story && story->Str("chapter", "") == "ch2" && story->Str("goalFlag", "") == "flag_ch2_goal" && !story->Str("setOut", "").empty() && !story->Str("setOutAgain", "").empty());
    if (story) for (const auto& id : story->StrList("fallenLines")) CHECK(World::Line(world.chapter2, id) != nullptr);
    // The first morning begins over black. The line that brings the picture is one of it, and everybody comes to that line.
    const LineDef* reveal = World::Line(world.chapter2, story ? story->Str("revealLine", "") : "");
    const LineDef* spoken = World::Line(world.chapter2, "line_ch2_intro_first_01");
    while (spoken && spoken != reveal) spoken = World::Line(world.chapter2, spoken->next);
    CHECK(reveal && spoken == reveal && reveal->minDeaths == 0 && reveal->needsFlags.empty());
}

static void Rooms(const World& world) {
    // Every room has a scene of its own, and another one for the story told afterwards.
    for (const Place& room : kRooms) for (const bool retold : {false, true}) {
        if (room.id == kPlatform) continue;
        const bool own = std::any_of(world.chapter2.begin(), world.chapter2.end(), [&](const LineDef& l) { return l.roomIds == std::vector<std::string>{room.id} && Has(l.needsFlags, kCleared) == retold && !Has(l.needsFlags, kWarned); });
        Expect(own, std::string(retold ? "no retold scene of its own: " : "no scene of its own: ") + room.id);
    }
    // The village is empty once it has been warned, and nobody who has left it speaks there.
    std::set<std::string> reached;
    Playthrough play = After1(world, reached, 1, true, true);
    Walk(play, kPath, 9); play.Die("enemy_archer"); play.TalkToEveryone();
    Walk(play, kPath, 7);
    for (const auto& [room, depth] : std::vector<std::pair<std::string, int>>{{"room_ch2_sugino_gate", 8}, {kSugino, 9}}) {
        play.profile.run.roomId = room; play.profile.run.depth = depth;
        const auto ids = play.Next("room");
        CHECK(!ids.empty());
        for (const auto& id : ids) CHECK(World::Line(world.chapter2, id)->speaker == "左吉");
        play.Show("room");
    }
    // The run data has the same rooms on the same depths.
    const JsonValue run = Parse(ReadData("run/chapter2.json"));
    const JsonValue* chapters = run.Find("chapters");
    CHECK(chapters && chapters->array.size() == 1);
    if (!chapters || chapters->array.empty()) return;
    const JsonValue* rooms = chapters->array[0].Find("rooms");
    CHECK(rooms != nullptr && chapters->array[0].Num("roomsBeforeBoss", 0) == kBossDepth - 1);
    std::set<std::string> found;
    if (rooms) for (const JsonValue& room : rooms->array) {
        const std::string id = room.Str("id", "");
        const Place* place = FindPlace(id);
        found.insert(id);
        if (Expect(place != nullptr, "the script does not know " + id)) Expect(place->depthMin == room.Num("depthMin", 0) && place->depthMax == room.Num("depthMax", 0), id + " has moved: look at the depths in the script");
    }
    for (const Place& room : kRooms) Expect(found.count(room.id) > 0, "not in the run data: " + room.id);
}

// Chapter 1 must sound the same with the second file loaded, before chapter 2 is open.
static void Chapter1StaysAsItIs(const World& world) {
    World alone = world;
    alone.lines = world.chapter1;
    alone.Sort();
    std::set<std::string> with, without;
    for (const int deaths : {0, 1, 4, 14}) for (const bool everything : {false, true}) for (const bool named : {false, true}) {
        Playthrough a = After1(world, with, deaths, everything, named), b = After1(alone, without, deaths, everything, named);
        CHECK(a.profile.seenLines == b.profile.seenLines && a.profile.flags == b.profile.flags);
    }
    CHECK(with == without);
}

static void NamedCases(const World& world) {
    std::set<std::string> reached;
    {   // Lost to Gensai, then to an archer: the next meeting is still the one in which he counts the steps of last time.
        Playthrough play = After1(world, reached, 0, false, false);
        Walk(play, kPath, 9); play.MeetBoss(); play.Die("boss_gensai"); play.Show("hub");
        CHECK(play.First("hub") != "");
        Walk(play, kOther, 3); play.Die("enemy_archer"); play.Show("hub");
        CHECK(play.heard.count("line_ch2_intro_after_gensai_01"));
        Walk(play, kPath, 9);
        CHECK(play.First("boss_intro") == "line_ch2_gensai_again_01");
        play.MeetBoss(); play.Die("boss_gensai"); play.TalkToEveryone();
        Walk(play, kPath, 9); play.MeetBoss();
        CHECK(play.heard.count("line_ch2_gensai_price_01"));
    }
    // The order for the night cannot wait: the next return and the next start are about it, whatever else there is to say.
    for (const int before : {0, 2, 12}) for (const bool everything : {false, true}) for (const bool named : {false, true}) {
        Playthrough play = After1(world, reached, before, everything, named);
        Walk(play, kPath, 6); play.Die("enemy_musketeer"); play.Show("hub");
        CHECK(play.profile.HasFlag(kOrder) && play.heard.count("line_hub_ch2_order_01"));
        play.Begin("ch2");
        CHECK(play.heard.count("line_ch2_intro_order_01"));
        // Three falls are counted out only to somebody who has cut the man down that often, and the first intro has no old mornings for a player who knows none.
        CHECK(before > 2 || !play.heard.count("line_ch2_room_road_06"));
        CHECK(!play.heard.count("line_ch2_room_road_06") || !play.heard.count("line_ch2_room_road_08"));
        if (before == 0) CHECK(!play.heard.count("line_ch2_intro_first_02") && !play.heard.count("line_ch2_intro_first_04"));
    }
    {   // 嘉平 has two of three planks done, and only then finds the rotten keel. Who hears of the keel before his 13th death needs a condition in chapter1.json.
        Playthrough play = After1(world, reached, 12, false, false);
        Walk(play, kPath, 3); play.Die("enemy_archer"); play.TalkToEveryone();
        const auto& seen = play.profile.seenLines;
        const auto planks = std::find(seen.begin(), seen.end(), "line_hub_kahei_plank_01"), keel = std::find(seen.begin(), seen.end(), "line_hub_ch2_boat_01");
        CHECK(planks != seen.end() && keel != seen.end() && planks < keel);
    }
    {   // After the first talk of a return he speaks to whom he likes, and everybody still knows only what he can know.
        std::vector<std::string> people{"寂舟", "与市", "嘉平", "孩子", "豁牙"};
        std::sort(people.begin(), people.end());
        do {
            Playthrough play = After1(world, reached, 5, false, false);
            for (int fail = 1; fail <= kFailures; ++fail) {
                Walk(play, fail == 4 || fail % 2 ? kPath : kOther, fail < 4 ? 1 : fail == 4 ? 6 : 9);      // the pages and the order on one evening
                if (fail >= 6 && fail % 3 == 0) play.MeetBoss();
                play.Die(fail >= 6 && fail % 3 == 0 ? "boss_gensai" : "enemy_bomber");
                play.Show("hub");
                for (const auto& who : people) play.TalkTo(who);
            }
            for (const char* id : {"line_hub_ch2_who_first_01", "line_hub_ch2_missing_dot_01", "line_hub_ch2_one_word_01"}) CHECK(play.heard.count(id));
        } while (std::next_permutation(people.begin(), people.end()));
    }
    {   // Won at the first try, and told again: who listens depends on whom he has met.
        for (const bool named : {false, true}) {
            Playthrough play = After1(world, reached, 0, true, named);
            Walk(play, kPath, 9); play.MeetBoss(); play.Win(Rank::Samurai); play.TalkToEveryone();
            CHECK(play.heard.count("line_hub_ch2_struck_01") && play.heard.count("line_hub_ch2_even_01"));
            play.Begin("ch2");
            CHECK(play.heard.count(named ? "line_ch2_retold_new_child_01" : "line_ch2_retold_unmet_01") && play.profile.HasFlag("flag_ch2_retelling"));
            Playthrough later = play;
            for (int d = 1; d < kBossDepth; ++d) later.Enter(kOther[static_cast<std::size_t>(d - 1)], d);
            later.MeetBoss(); later.Win(Rank::Samurai); later.TalkToEveryone();
            CHECK(later.heard.count("line_ch2_retold_defeat_01"));
            later.Begin("ch1");                               // and chapter 1 can still be told for the first time
            CHECK(!later.Next("hub").empty() && later.profile.HasFlag("flag_ch1_retelling"));
        }
    }
    {   // Chapter 1 has been told already: the same child asks how it went on.
        Playthrough play = After1(world, reached, 0, true, false);
        play.Begin("ch1"); play.Die("enemy_archer"); play.TalkToEveryone();
        CHECK(play.profile.HasFlag("flag_ch1_retelling"));
        Walk(play, kPath, 9); play.MeetBoss(); play.Win(Rank::Samurai); play.TalkToEveryone();
        play.Begin("ch2");
        CHECK(play.heard.count("line_ch2_retold_later_01"));
    }
    for (const auto& killer : kKillers) {                     // whoever kills him, somebody at the ferry has words about it
        Playthrough play = After1(world, reached, 5, true, false);
        for (int fail = 0; fail < 4; ++fail) { Walk(play, kPath, killer == "boss_gensai" ? 9 : 5); if (killer == "boss_gensai") play.MeetBoss(); play.Die(killer); play.TalkToEveryone(); }
        int own = 0;
        for (const LineDef& line : world.chapter2) own += line.killedBy == killer && play.heard.count(line.id) > 0;
        Expect(own > 0, "nobody at the ferry has a word about " + killer);
    }
    for (const auto& killer : kKillers) if (killer != "boss_gensai") {       // and he meets somebody who remembers him
        Expect(std::any_of(world.chapter2.begin(), world.chapter2.end(), [&](const LineDef& l) { return l.killedBy == killer && l.scene == "veteran"; }), "no veteran among " + killer);
    }
}

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    World world = LoadWorld();
    world.Sort();
    FirstFailures(world, shard);
    if (shard.Owns(0)) { OnlyDataIsShipped(); Text(world); Flags(world); Beats(world); Rooms(world); }
    if (shard.Owns(1)) { NamedCases(world); Chapter1StaysAsItIs(world); }
    if (shard.Owns(2)) EveryLineIsReachable(world);
    return Report("narrative_chapter2");
}
