// Checks the script of chapter 3 by playing through its history, together with the scripts of chapters 1 and 2, as the game loads them; and
// the characters that he writes in it (Content/Data/story/strokes.json). RunDirector leads: which rooms there are, which doors are open and what is
// remembered of a run comes from the run data, never from a list in here. Until that is written, the placeholder in Tests/Data/chapter3 counts.
// Shards: 4
#include "Chapter3.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
using namespace shipped;

static const std::string kCleared = "flag_ch3_cleared", kMoundOpen = "flag_ch3_mound_open", kMoundFound = "flag_ch3_nameless_mound_found";
static const std::string kRoad = "room_ch3_castle_road", kField = "room_ch3_old_field", kSlope = "room_ch3_red_thread_slope", kOuter = "room_ch3_ledger_outer", kHouse = "room_ch3_ledger_house", kLane = "room_ch3_store_lane", kMound = "room_ch3_nameless_mound", kCourt = "room_ch3_ledger_court";
static const std::vector<std::string> kClues{"clue_ch3_blank_stakes", "clue_ch3_red_thread", "clue_ch3_marching_count"};
constexpr int kBossDepth = 11, kMaxCharacters = 60, kFailures = 12;
static const std::set<std::string> kDuringTheFight{"room_enter", "veteran", "encounter_left", "encounter_door", "encounter_bell", "encounter_settled", "encounter_opened", "boss_phase"};      // nobody waits for a key here
// The beats of the story (DESIGN.md 5.6), and the last flag that each of them writes.
static const std::vector<std::pair<std::string, std::string>> kBeats{{kRoad, "flag_ch3_hunted"}, {kHouse, "flag_ch3_found_out"}};

static const ChapterDef& Chapter() { return Three().content.chapters.at(2); }
static const RoomDef* FindPlace(const std::string& id) { for (const RoomDef& r : Chapter().rooms) if (r.id == id) return &r; return nullptr; }
static bool Fights(const RoomDef& room) { return room.kind == RoomKind::Boss || room.threatBudget > 0; }
// Everybody who can strike him down in this chapter: whoever is in its groups, and the bodies of the boss.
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
static const std::vector<std::string>& Bodies() {
    static const std::vector<std::string> ids = [] { std::vector<std::string> out; for (const BossMember& one : Three().twins.members) out.push_back(one.fighter.id); return out; }();
    return ids;
}
static const std::vector<std::string>& Killers() {
    static const std::vector<std::string> ids = [] { std::vector<std::string> out = Enemies(); out.insert(out.end(), Bodies().begin(), Bodies().end()); return out; }();
    return ids;
}

static int Characters(const std::string& text) {
    return static_cast<int>(std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}
static bool Has(const std::vector<std::string>& items, const std::string& item) { return std::find(items.begin(), items.end(), item) != items.end(); }
static bool StartsWith(const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; }
static bool Mentions(const LineDef& line, const char* word) { return line.speaker.find(word) != std::string::npos || line.text.find(word) != std::string::npos; }
static bool OfChapter3(const std::string& id) { return StartsWith(id, "line_ch3_") || StartsWith(id, "line_hub_ch3_"); }
static bool Expect(bool good, const std::string& what) {
    CHECK(good);
    if (!good && g_failures <= 40) std::printf("  %s\n", what.c_str());
    return good;
}

struct World {
    std::vector<LineDef> lines, before, chapter3;            // all together as the game has them; chapters 1 and 2; this chapter by itself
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
    world.before = Script();
    Good(LoadLines(Parse(ReadData("narrative/chapter2.json")), world.before));
    Good(LoadLines(Parse(ReadData("narrative/chapter3.json")), world.chapter3));
    world.lines = world.before;
    Good(LoadLines(Parse(ReadData("narrative/chapter3.json")), world.lines));       // no id of one is in the others
    const std::set<std::string> heads = World::Heads(world.chapter3);
    for (const LineDef& line : world.chapter3) {
        const bool counts = line.minChapterFails || line.minPhasesPassed, facts = Has(line.needsFlags, "fact_helping_hand") || Has(line.needsFlags, "fact_veteran_beaten");
        if (!heads.count(line.id)) CHECK(!counts && !facts && !line.phase);                   // only an opening asks what happened on the road
        if (counts) CHECK(line.scene == "hub" && line.chapter == "ch3");
        if (line.minPhasesPassed) CHECK(line.killedBy == Chapter().bossId && line.minPhasesPassed <= 2);
        if (heads.count(line.id) && line.scene == "boss_phase") CHECK(line.phase == 1 || line.phase == 2);
    }
    return world;
}

// The person who has to have been introduced, and by which flag. Whoever is not in the list is met where he stands.
static const std::vector<std::pair<std::string, std::string>> kIntroductions{
    {"寂舟", "flag_met_nun"}, {"与市", "flag_met_yoichi"}, {"嘉平", "flag_met_kahei"}, {"豁牙", "flag_ch2_toothless"}, {"新来的孩子", "flag_ch1_child_named"}, {"朔", "flag_ch3_met_twins"}, {"望", "flag_ch3_met_twins"}};
// What somebody says only after the other thing has been heard, whomever the player speaks to first at the ferry.
static const std::vector<std::pair<std::string, std::string>> kFirst{
    {"line_hub_ch3_tread_softly_01", "line_hub_ch3_hum_01"}, {"line_hub_ch3_four_words_01", "line_ch3_room_alin_01"}, {"line_hub_ch3_sit_down_01", "line_ch3_room_alin_01"}, {"line_ch3_room_tea_persimmon_01", "line_ch3_room_tea_told_01"}, {"line_hub_ch3_persimmon_01", "line_ch3_room_tea_persimmon_01"},
    {"line_hub_ch3_lamps_01", "line_hub_yoichi_sasahara_01"}, {"line_ch3_room_lantern_again_01", "line_ch3_room_lantern_01"}, {"line_ch3_room_alin_far_01", "line_ch3_room_alin_01"},
    {"line_ch3_room_alin_four_01", "line_ch3_room_alin_far_01"}, {"line_ch3_room_alin_space_01", "line_ch3_room_alin_far_01"}, {"line_hub_ch3_called_01", "line_ch3_room_alin_far_01"}, {"line_ch3_room_tags_again_01", "line_ch3_room_tags_01"}, {"line_ch3_room_mound_again_01", "line_ch3_room_mound_01"}, {"line_ch3_twins_born_01", "line_ch3_twins_again_01"}};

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
        const bool cleared = profile.HasFlag(kCleared);
        for (const LineDef* line : shown) {
            const std::string where = line->id + " after" + history;
            CHECK(line->scene == scene && (line->repeatable || !heard.count(line->id)));
            if (!line->repeatable && Characters(line->text) > 3) Expect(said.insert(line->speaker + line->text).second, "said twice: " + where);
            if (chapter == "ch3" && scene != "hub") Expect(OfChapter3(line->id), "a line of another chapter in chapter 3: " + where);
            if (chapter != "ch3") Expect(!OfChapter3(line->id) || (scene == "hub" && visited.count(kRoad)), "a line of chapter 3 too early: " + where);
            if (OfChapter3(line->id)) {
                characters += line->repeatable || kDuringTheFight.count(std::string(scene)) ? 0 : Characters(line->text);
                for (const auto& [speaker, flag] : kIntroductions) if (line->speaker == speaker && scene != "boss_defeat") Expect(holdsAfter(flag), "speaks before being introduced: " + where);
                if (cleared && scene != "hub" && scene != "boss_phase") Expect(Has(shown.front()->needsFlags, kCleared) || shown.front()->id == "line_ch3_twins_defeat_01" || (shown.front()->repeatable && profile.run.roomId == kMound), "old line after the clear: " + where);
                if (cleared) Expect(line->killedBy.empty(), "treats a story as a real death: " + where);
                if (line->afterFight) Expect(FindPlace(profile.run.roomId) && Fights(*FindPlace(profile.run.roomId)), "talks about a beaten enemy where nobody fought: " + where);
                if (Mentions(*line, "旗本大人")) Expect(cleared, "promoted too early: " + where);
            }
            for (const auto& [later, first] : kFirst) if (line->id == later) Expect(heard.count(first) > 0, "before " + first + ": " + where);
            heard.insert(line->id);
            reached.insert(line->id);
            if (line->repeatable && OfChapter3(line->id)) ++again[line->id];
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
    RunDirector Director() { RunDirector d(Three().content, profile); d.SetBaseHealth(100.0f, HelpingHand(Three().content, profile, chapter)); return d; }
    void Begin(const std::string& id, std::uint64_t seed = 1) {
        chapter = id;
        Good(Director().Begin(id, seed));
        history += " | " + id;
        Expect(!First("intro").empty(), "sets out without a word:" + history);
        Show("intro");
    }
    // Through a door that is open. With `falls` he dies in the fight, before anybody can say anything. With `looks` he picks up what there is to find.
    void Go(const std::string& id, bool falls = false, bool looks = false) {
        Expect(Director().Enter(id).ok, "no door to " + id + history);
        Arrive(falls, looks);
    }
    // Into a room without asking for a door, so that a test can say where he goes. In this chapter it has to be one that the game could have led him to.
    void Enter(const std::string& id, int depth, bool falls = false, bool looks = false) {
        const std::string left = profile.run.roomId;
        if (!left.empty() && !Has(profile.seenRooms, left)) profile.seenRooms.push_back(left);
        if (chapter == "ch3") {
            const RoomDef* room = FindPlace(id);
            if (!Expect(room && room->depthMin <= depth && depth <= room->depthMax, id + " is not at depth " + std::to_string(depth))) return;
            Expect(!room->beat || Fights(*room) || profile.HasFlag(kCleared) || !Has(profile.seenRooms, id), id + " does not come a second time:" + history);
            for (const auto& beat : profile.run.beats) Expect(room->kind == RoomKind::Hidden || FindPlace(beat)->depthMin != depth || beat == id, "walks past " + beat + ":" + history);
            if (id == kMound) { CHECK(profile.HasFlag(kMoundOpen)); profile.SetFlag(kMoundFound); }
        }
        profile.run.depth = depth;
        profile.run.roomId = id;
        profile.run.veteran = -1;
        Arrive(falls, looks);
    }
    void Arrive(bool falls, bool looks) {
        const std::string id = profile.run.roomId;
        const RoomDef* room = chapter == "ch3" ? FindPlace(id) : nullptr;
        history += " " + id.substr(9);
        Show("room_enter");
        if (profile.run.veteran >= 0) MeetVeteran();
        if (falls) return;
        if (room && room->encounter.kind == EncounterKind::Bell && !well) Show("encounter_bell");
        if (room && room->encounter.kind == EncounterKind::Settle) { well = true; Show("encounter_opened"); for (int man = 0; man < 6; ++man) Show("encounter_settled"); }
        if (room) { Director().EncounterDone(well); Director().FightWon(); }
        const std::string state = profile.HasFlag(kCleared) ? ", retold" : "";
        const bool first = visited.insert(id + state).second, spoken = Show("room");
        if (room && first && id != kCourt) Expect(spoken, "silent on the first visit:" + history);
        const std::string clue = id == kField ? kClues[0] : id == kSlope ? kClues[1] : "";
        if (looks && !clue.empty() && !profile.HasFlag(clue)) {
            CHECK(Has(room->clueFlags, clue));
            Good(Director().FindClue(clue));
            Expect(Show("room"), "found something, and says nothing:" + history);
        }
    }
    void MeetBoss() {
        if (profile.run.roomId != kCourt) Enter(kCourt, kBossDepth);
        const std::string first = First("boss_intro"), where = first + " after" + history;
        const bool cleared = profile.HasFlag(kCleared);
        if (!cleared && !met) Expect(first == "line_ch3_twins_meet_01", "first meeting: " + where);
        else if (!cleared && !recognised) { Expect(first == "line_ch3_twins_again_01", "second meeting: " + where); recognised = true; }
        if (cleared) Expect(StartsWith(first, "line_ch3_retold_"), "a story is no real meeting: " + where);
        met = met || !cleared;
        Show("boss_intro");
        if (!cleared) Expect(profile.HasFlag("flag_ch3_met_twins"), "met, but not noted:" + history);
    }
    // He gets through so many of the phases.
    void Pass(int phases) {
        for (int phase = 1; phase <= phases; ++phase) {
            Expect(!SelectScene(Now("boss_phase"), profile, last, "boss_phase", phase).empty(), "nobody says anything between the phases:" + history);
            Show("boss_phase", phase);
            Director().PassBossPhase(phase - 1);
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
        Show("veteran", before);
    }
    // By the one who strikes, as the engine names him: one of the boss's bodies, not the boss. Empty: he gives up.
    void Die(const std::string& killer) {
        const int deaths = profile.deaths;
        last = Director().Die(killer);
        CHECK(profile.deaths == deaths + 1);
        CHECK(last.killedBy == (Has(Bodies(), killer) ? Three().twins.fighter.id : killer));
        history += killer.empty() ? " gives up" : " x" + killer;
    }
    void Win() {
        last = Director().DefeatBoss();                        // the code sets the flag before the scene is asked for
        CHECK(last.victory && profile.HasFlag("flag_" + chapter + "_cleared"));
        const std::string first = First("boss_defeat");
        if (chapter == "ch3") {
            if (!won) Expect(first == "line_ch3_twins_defeat_01", "the first victory:" + history);
            else Expect(StartsWith(first, "line_ch3_retold_defeat"), "a later victory is told, not lived:" + history);
        }
        Show("boss_defeat");
        if (chapter == "ch3") { won = true; Expect(profile.HasFlag("flag_ch3_promoted") && profile.rank == Rank::Hatamoto, "won without the promotion:" + history); }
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

// What he has behind him when he comes to the town.
struct Past { int deaths1 = 0, deaths2 = 0; bool everything = false, childNamed = false, otsune = true, everyHouse = false; };

static Playthrough After2(const World& world, std::set<std::string>& reached, const Past& past) {
    static const std::vector<std::string> road1{"room_ch1_village_gate", "room_ch1_sister_house", "room_ch1_headman_yard", "room_ch1_captive_cart", "room_ch1_temple_ruin", "room_ch1_quarry", "room_ch1_peddler", "room_ch1_charcoal_hut"};
    static const std::vector<std::string> road2{"room_ch2_march_road", "room_ch2_drill_yard", "room_ch2_kiln_row", "room_ch2_copy_house", "room_ch2_stove_rest", "room_ch2_range", "room_ch2_night_ford", "room_ch2_sugino_gate", "room_ch2_sugino"};
    Playthrough play{world, reached};
    const auto evening = [&] { play.Show("hub"); if (past.everything) play.TalkToEveryone(); };
    for (int run = 0; run <= past.deaths1; ++run) {
        play.Begin("ch1");
        for (std::size_t d = 0; d < road1.size(); ++d) play.Enter(past.otsune || d != 3 ? road1[d] : "room_ch1_bamboo_path", static_cast<int>(d) + 1);
        if (past.childNamed && run == past.deaths1) {
            for (const char* clue : {"clue_ch1_jizo_facing", "clue_ch1_well_rope"}) play.profile.SetFlag(clue);
            play.profile.SetFlag("flag_ch1_well_open");
            play.Enter("room_ch1_dry_well", 8);
        }
        play.Enter("room_ch1_gonzo_camp", 9);
        play.Show("boss_intro");
        if (run < past.deaths1) play.Die("boss_gonzo"); else play.Win();
        evening();
    }
    for (int run = 0; run <= past.deaths2; ++run) {
        play.Begin("ch2");
        for (std::size_t d = 0; d < road2.size(); ++d) play.Enter(road2[d], static_cast<int>(d) + 1);
        if (past.everyHouse) for (const char* flag : {"flag_ch2_sugino_all", "flag_ch2_stood_guard"}) play.profile.SetFlag(flag);
        play.Enter("room_ch2_gun_platform", 10);
        play.Show("boss_intro");
        if (run < past.deaths2) play.Die("boss_gensai"); else play.Win();
        evening();
    }
    CHECK(play.profile.HasFlag("flag_ch1_met_otsune") == past.otsune && play.profile.HasFlag("flag_ch2_promoted"));
    if (past.childNamed && past.everything) CHECK(play.profile.HasFlag("flag_ch1_child_named"));
    play.history = " (" + std::to_string(past.deaths1) + "+" + std::to_string(past.deaths2) + " deaths before" + (past.everything ? ", all talks" : "") + (past.childNamed ? ", child named" : "") + (past.otsune ? "" : ", without Otsune") + (past.everyHouse ? ", every house" : "") + ")";
    play.characters = 0;
    return play;
}

// Two ways through all the beats of the chapter, with every other room on one of them.
static const std::vector<std::string> kPath{kRoad, "room_ch3_dyers_yard", kField, "room_ch3_night_market", "room_ch3_tea_hut", kLane, kOuter, kHouse, "room_ch3_inner_gate", "room_ch3_book_corridor"};
static const std::vector<std::string> kOther{kRoad, "room_ch3_town_bridge", kSlope, "room_ch3_rice_store", "room_ch3_duel_crossing", "room_ch3_tea_hut", "room_ch3_execution_ground", kHouse, kLane, kOuter};

// The ledger house is behind him once he has walked out of it: from then on there is another room at its depth.
static void Walk(Playthrough& play, const std::vector<std::string>& path, int depth, bool falls = false, bool looks = false) {
    play.Begin("ch3");
    for (int d = 1; d <= std::min(depth, kBossDepth - 1); ++d) {
        std::string room = path[static_cast<std::size_t>(d - 1)];
        if (room == kHouse && !Has(play.profile.run.beats, kHouse) && !play.profile.HasFlag(kCleared)) room = "room_ch3_inner_gate";
        play.Enter(room, d, falls && d == depth && Fights(*FindPlace(room)), looks);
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
    for (const auto& [deaths1, deaths2] : std::vector<std::pair<int, int>>{{0, 0}, {2, 1}, {12, 6}}) for (const bool everythingBefore : {false, true}) for (const bool other : {false, true}) {
        if (!shard.Owns(job++)) continue;
        const Playthrough start = After2(world, reached, {deaths1, deaths2, everythingBefore, other, !other, other});
        for (const auto& [name, killerOf] : patterns) for (const int depth : {1, 5, 9}) for (const bool falls : {false, true}) for (const bool everything : {false, true}) {
            Playthrough play = start;
            for (int fail = 1; fail <= kFailures; ++fail) {
                const std::string killer = killerOf(fail);
                const bool toBoss = Has(Bodies(), killer);
                Walk(play, fail % 2 ? kPath : kOther, toBoss ? kBossDepth : depth, falls && !toBoss, fail > 6);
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
    Playthrough stuck = After2(world, reached, {2, 0, false, false, true, false});          // somebody who never gets past the first road
    for (int fail = 1; fail <= kFailures; ++fail) { Walk(stuck, kPath, 1, true); stuck.Die("enemy_duelist"); stuck.TalkToEveryone(); }
    Playthrough lost = After2(world, reached, {2, 0, true, false, true, false});             // and one who falls in the mound again and again
    for (int fail = 1; fail <= 6; ++fail) {
        Walk(lost, kOther, 3, false, true);
        if (lost.profile.HasFlag(kMoundOpen)) lost.Enter(kMound, 4, true);
        lost.Die("enemy_ashigaru_swarmer"); lost.TalkToEveryone();
    }
    Playthrough lucky = After2(world, reached, {5, 0, true, false, true, false});            // and one who wins at once, with one of the clues, and hears the second only then
    Walk(lucky, kPath, 10, false, true); lucky.MeetBoss(); lucky.Pass(2); lucky.Win(); lucky.TalkToEveryone();
    for (int run = 0; run < 2; ++run) { Walk(lucky, kPath, 1, true); lucky.Die("enemy_duelist"); }
    int careers = 0, afterTheHouse = 0, underTheWindow = 0;
    std::map<std::string, int> most;                         // what he hears again and again: the most often that anybody did, of those with at most 14 runs
    for (std::uint64_t seed = 1; seed <= 400; ++seed) {
        Rng rng(seed);
        Past past;
        past.deaths1 = static_cast<int>(rng.Below(3)) * static_cast<int>(rng.Below(4));
        past.deaths2 = static_cast<int>(rng.Below(4));
        past.everything = rng.Below(4) != 0;
        past.childNamed = rng.Below(2) == 0;
        past.otsune = rng.Below(3) != 0;
        past.everyHouse = rng.Below(2) == 0;
        Playthrough play = After2(world, reached, past);
        const int runs = 6 + static_cast<int>(rng.Below(18));
        const std::uint32_t talks = rng.Below(3), skill = rng.Below(4);                       // skill 0 stays in the first rooms, 3 usually reaches the boss
        for (const char* told : {"ch1", "ch2"}) if (rng.Below(4) == 0) { play.Begin(told); play.Die("enemy_archer"); play.TalkToEveryone(); }       // he has told an old chapter to a child before he goes on
        int fails = 0, since = 0;
        for (int run = 0; run < runs; ++run) {
            const int depth = 1 + static_cast<int>(std::min(kBossDepth - 1u, (skill ? rng.Below(8) + skill * 2 : rng.Below(4))));
            // The well of chapter 1 can still be found between two runs, after he has met Otsune here.
            if (rng.Below(12) == 0 && past.otsune && !play.profile.HasFlag("flag_ch1_child_named")) { play.profile.SetFlag("flag_ch1_child_named"); }
            since += play.profile.HasFlag("flag_ch3_met_alin") && !play.profile.HasFlag(kCleared);
            play.Begin("ch3", rng.Next());
            bool alive = true;
            while (alive && play.profile.run.roomId != kCourt) {
                const std::vector<RoomChoice> doors = play.Director().Doors();
                if (!Expect(!doors.empty(), "no way on:" + play.history)) break;
                const RoomDef& room = *FindPlace(doors[rng.Below(static_cast<std::uint32_t>(doors.size()))].roomId);
                if (room.kind == RoomKind::Boss) break;
                const bool deep = play.profile.run.depth + (room.kind != RoomKind::Hidden) >= depth && depth < kBossDepth;
                play.well = rng.Below(3) != 0;
                play.Go(room.id, deep && Fights(room), rng.Below(2) == 0);
                if (deep && Fights(room)) { const auto there = play.Director().Spawns(); play.Die(there.at(rng.Below(static_cast<std::uint32_t>(there.size())))); alive = false; }
                else if (rng.Below(room.id == kHouse ? 12 : 60) == 0) { play.Die(""); alive = false; }                  // he gives up
            }
            bool wins = false;
            if (alive) {
                play.Go(kCourt);
                wins = rng.Below(6) == 0;
                play.MeetBoss(); play.Pass(wins ? 2 : static_cast<int>(rng.Below(3)));
                if (wins) play.Win(); else play.Die(Bodies()[rng.Below(static_cast<std::uint32_t>(Bodies().size()))]);
            }
            fails += !wins;
            const bool fresh = play.Show("hub");
            if (fails <= kFailures && !play.profile.HasFlag(kCleared)) Expect(fresh, "nothing new at failure " + std::to_string(fails) + ":" + play.history);
            CHECK(!play.Next("hub").empty());
            for (std::uint32_t talk = 0; talks == 2 || talk < talks; ++talk) if (!play.Show("hub")) break;
            play.Director().SyncClues();
        }
        ++careers;
        if (since >= 3) { ++afterTheHouse; underTheWindow += play.heard.count("line_ch3_room_alin_far_01") > 0; }
        if (runs <= 14) for (const auto& [id, times] : play.again) most[id] = std::max(most[id], times);
    }
    // The talk under her window is the only one that he has with her after the first: whoever comes that way a few times has to have it.
    std::printf("  %d careers; %d of %d who had three runs or more after the ledger house have spoken with her again\n", careers, underTheWindow, afterTheHouse);
    CHECK(afterTheHouse > 50 && underTheWindow * 10 >= afterTheHouse * 6);
    std::vector<std::pair<int, std::string>> often;
    for (const auto& [id, times] : most) often.emplace_back(times, id);
    std::sort(often.rbegin(), often.rend());
    for (std::size_t i = 0; i < often.size() && i < 6; ++i) std::printf("  heard up to %d times in at most 14 runs: %s\n", often[i].first, often[i].second.c_str());
    std::size_t shown = 0;
    for (const LineDef& line : world.chapter3) {
        shown += reached.count(line.id);
        CHECK(reached.count(line.id) > 0);
        if (!reached.count(line.id)) std::printf("  never shown: %s\n", line.id.c_str());
    }
    std::printf("  %zu of %zu lines shown\n", shown, world.chapter3.size());
}

static void Text(const World& world) {
    static const std::set<std::string> people{"左吉", "阿铃", "寂舟", "与市", "嘉平", "豁牙", "孩子", "垒石头的孩子", "新来的孩子", "朔", "望", "严景", "柊木", "阿常", "行商",
        "门吏", "城下的孩子", "灯贩", "更夫", "旧兵", "无旗兵", "枪足轻", "冲阵武者", "弓手", "铁炮足轻", "竹束手", "焙烙手", "城下剑客", "乱波", "捕手"};
    int longest = 0, characters = 0;
    for (const LineDef& line : world.chapter3) {
        const int length = Characters(line.text);
        longest = std::max(longest, length);
        characters += length;
        CHECK(length <= kMaxCharacters);
        Expect(people.count(line.speaker) > 0, line.id + ": nobody knows " + line.speaker);
        CHECK(OfChapter3(line.id));
        CHECK(line.text.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789,.!?:;\"") == std::string::npos);
        // The spelling of 账, words of the old drafts, what only later chapters may tell, and what a person of the time would not say.
        for (const char* word : {"帐", "讨取", "无法格挡", "慧灯", "绯垣", "赤旗", "松风", "黑汐", "少年", "系统", "时间", "机会", "计划", "意义", "命运", "自由", "而是"}) Expect(!Mentions(line, word), line.id + " says " + word);
        for (const auto& id : line.roomIds) {
            const RoomDef* room = FindPlace(id);
            Expect(room != nullptr, line.id + " names an unknown room " + id);
            if (room && line.afterFight) Expect(Fights(*room), line.id + " needs a fight in " + id);
            if (room) Expect(room->depthMax >= line.minDepth && room->depthMin <= line.maxDepth, line.id + " can never play in " + id);
        }
        // What RunSummary::killedBy can hold: Die has made one of the bodies into the boss.
        if (!line.killedBy.empty()) Expect(Has(Enemies(), line.killedBy) || line.killedBy == Chapter().bossId, line.id + ": nobody is ever killed by " + line.killedBy);
    }
    std::printf("  %d characters, longest line %d\n", characters, longest);
    CHECK(characters >= 8000 && characters <= 10500);

    // Nobody but Sakichi says the name of 朔 before she has said it herself, and neither does he.
    for (const LineDef& line : world.chapter3) if (line.scene != "boss_defeat" && !Has(line.needsFlags, kCleared) && line.speaker != "朔") {
        const auto heads = World::Heads(world.chapter3);
        for (const auto& head : heads) if (const auto talk = World::Talk(world.chapter3, head); std::any_of(talk.begin(), talk.end(), [&](const LineDef* l) { return l->id == line.id; }))
            Expect(line.text.find("朔") == std::string::npos || Has(World::Line(world.chapter3, head)->needsFlags, kCleared), line.id + " knows the name of 朔 too early");
    }
    // What a person of whom nobody has told yet is called stays out of the talks: 国主 is all that is known of 严景 before he comes himself.
    for (const LineDef& line : world.chapter3) if (line.scene != "boss_defeat") Expect(line.text.find("严景") == std::string::npos, line.id + " names 严景");
}

static void Flags(const World& world) {
    std::set<std::string> set{kCleared, kMoundOpen, kMoundFound}, read, known;
    for (const RoomDef& room : Chapter().rooms) if (!room.encounter.wellFlag.empty()) set.insert(room.encounter.wellFlag);
    for (const LineDef& line : world.before) known.insert(line.setsFlags.begin(), line.setsFlags.end());
    known.insert({"flag_ch1_cleared", "flag_ch2_cleared", "flag_ch2_sugino_all", "flag_ch2_stood_guard", "fact_last_victory", "fact_veteran_beaten", "fact_helping_hand"});
    known.insert("flag_ch4_first_order");                                                    // chapter 4: from there on 豁牙 does not know him any more
    for (const auto& clue : kClues) if (clue != "clue_ch3_marching_count") set.insert(clue);                                    // the markers in the two rooms
    for (const LineDef& line : world.chapter3) {
        for (const auto& flag : line.setsFlags) {
            Expect((StartsWith(flag, "flag_ch3_") && flag != kCleared && flag != kMoundOpen && flag != kMoundFound) || flag == "clue_ch3_marching_count", line.id + " may not set " + flag);
            set.insert(flag);
        }
        for (const auto* flags : {&line.needsFlags, &line.blocksFlags}) read.insert(flags->begin(), flags->end());
    }
    for (const auto& flag : read) Expect(set.count(flag) || known.count(flag), flag + " is read and never written");
    for (const auto& flag : set) Expect(read.count(flag) > 0, flag + " is written and never read");
    // Architecture 12.1: these names are fixed, others read them.
    for (const char* flag : {"flag_ch3_goal", "flag_ch3_hunted", "flag_ch3_met_alin", "flag_ch3_true_ledger", "flag_ch3_found_out", "flag_ch3_mound_son"}) Expect(set.count(flag) > 0, std::string("nobody writes ") + flag);

    // A line belongs to the time before the clear or to the story told afterwards, and only lines for the ferry may leave that open.
    for (const auto& id : World::Heads(world.chapter3)) {
        const LineDef& head = *World::Line(world.chapter3, id);
        const std::string& scene = head.scene;
        if (scene != "hub" && scene != "boss_defeat" && !head.repeatable) Expect(Has(head.needsFlags, kCleared) != Has(head.blocksFlags, kCleared), id + " must belong to the time before the clear or to the replay");
        if (scene != "hub") Expect(head.chapter == "ch3", id + " can play in another chapter");
        if (!head.killedBy.empty()) Expect(Has(head.blocksFlags, kCleared), id + " reacts to a real death");
    }
}

// Section 5.6 of the design document: every beat in its room, and its flags written there.
static void Beats(const World& world) {
    std::set<std::string> reached;
    for (const bool everything : {false, true}) {
        Playthrough play = After2(world, reached, {everything ? 5 : 0, everything ? 2 : 0, everything, everything, true, everything});
        play.Begin("ch3");
        CHECK(play.heard.count("line_ch3_intro_first_01") && play.profile.HasFlag("flag_ch3_goal"));
        for (int d = 1; d < kBossDepth; ++d) {
            const std::string& id = kPath[static_cast<std::size_t>(d - 1)];
            for (const auto& [room, flag] : kBeats) if (room == id) CHECK(!play.profile.HasFlag(flag));
            play.Enter(id, d);
            for (const auto& [room, flag] : kBeats) if (room == id) CHECK(play.profile.HasFlag(flag));
        }
        CHECK(play.profile.HasFlag("flag_ch3_met_alin") && play.profile.HasFlag("flag_ch3_true_ledger"));
        play.MeetBoss();
        play.Pass(2);
        play.Win();
        // At most 600 seconds of story in the first time through and a tenth more, at five characters a second.
        std::printf("  first time through: %d characters, %d seconds\n", play.characters, play.characters / 5);
        CHECK(play.characters / 5 <= 660);
        CHECK(play.First("hub") == "line_hub_ch3_two_came_01");
    }
    // The defeat: 望 is dead and says nothing. 朔 gets her name written, 严景 comes after that, then the promotion, and Sakichi has the last word.
    const auto defeat = World::Talk(world.chapter3, "line_ch3_twins_defeat_01");
    std::size_t written = 0, lord = 0, promoted = 0, last = 0;
    for (std::size_t i = 0; i < defeat.size(); ++i) {
        CHECK(defeat[i]->speaker != "望");
        if (defeat[i]->write == "write_ch3_saku") written = i;
        if (defeat[i]->speaker == "严景" && !lord) lord = i;
        if (Has(defeat[i]->setsFlags, "flag_ch3_promoted")) promoted = i;
        if (defeat[i]->speaker == "朔") last = i;
    }
    CHECK(written > 0 && last > written && lord > last && promoted > lord && defeat.back()->speaker == "左吉");
    // Found out only at the very end of the talk in the ledger house, and he writes before the bell rings.
    const auto house = World::Talk(world.chapter3, "line_ch3_room_alin_01");
    CHECK(Has(house.back()->setsFlags, "flag_ch3_found_out") && house.back()->speaker == "阿铃");
    CHECK(std::count_if(house.begin(), house.end(), [](const LineDef* l) { return l->write == "write_ch3_kuzunoha_sakichi"; }) == 1 && house.back()->write.empty());

    // Section "story" of the file: what the engine has to know about the chapter.
    std::vector<ChapterStory> stories;
    Good(LoadChapterStory(Parse(ReadData("narrative/chapter3.json")), stories));
    CHECK(stories.size() == 1);
    if (stories.empty()) return;
    const ChapterStory& story = stories[0];
    CHECK(story.chapter == "ch3" && story.goalFlag == "flag_ch3_goal" && !story.goal.empty() && !story.setOut.empty() && !story.setOutAgain.empty());
    CHECK(story.clues.size() == kClues.size());
    for (const ClueWords& words : story.clues) CHECK(Has(kClues, words.clue) && !words.found.empty() && words.look.empty() == (words.clue == "clue_ch3_marching_count"));
    CHECK(story.walkUp == (std::vector<std::string>{"严景", "柊木"}));
    CHECK(story.bossSpeakers == (std::vector<std::pair<std::string, int>>{{"朔", 0}, {"望", 1}}));
    for (const auto& id : story.fallenLines) CHECK(World::Line(world.chapter3, id) != nullptr);
    // The first morning begins over black. The line that brings the picture is one of it, and everybody comes to that line.
    const LineDef* reveal = World::Line(world.chapter3, story.revealLine);
    const LineDef* spoken = World::Line(world.chapter3, "line_ch3_intro_first_01");
    while (spoken && spoken != reveal) spoken = World::Line(world.chapter3, spoken->next);
    CHECK(reveal && spoken == reveal && reveal->minDeaths == 0 && reveal->needsFlags.empty());
    // She turns round in the middle of the talk in the ledger house, after she has spoken with her back to him, and blows the lamp out at its end.
    const LineDef* const turns = World::Line(world.chapter3, story.turnLine);
    const LineDef* const dark = World::Line(world.chapter3, story.darkLine);
    CHECK(turns && dark && turns->speaker == "阿铃" && dark->speaker == "阿铃" && dark->next.empty());
    bool before = false, after = false;
    for (const LineDef* line = World::Line(world.chapter3, "line_ch3_room_alin_01"); line && !after; line = World::Line(world.chapter3, line->next)) {
        before |= line->speaker == "阿铃" && line != turns && !line->next.empty();
        if (line == turns) after = before;
    }
    CHECK(after);
    // The child in the road has nothing more to say once he has run.
    CHECK(story.fleeLines.size() == 1);
    for (const auto& id : story.fleeLines) {
        const LineDef* const runs = World::Line(world.chapter3, id);
        CHECK(runs && runs->scene == "room" && runs->speaker == "城下的孩子");
        for (const LineDef* line = runs ? World::Line(world.chapter3, runs->next) : nullptr; line; line = World::Line(world.chapter3, line->next)) CHECK(line->speaker != runs->speaker);
    }
}

static void Rooms(const World& world) {
    // Every room of the run has a scene of its own, and another one for the story told afterwards.
    CHECK(Chapter().rooms.size() == 17 && Chapter().roomsBeforeBoss == kBossDepth - 1);
    for (const RoomDef& room : Chapter().rooms) for (const bool retold : {false, true}) {
        if (room.id == kCourt) continue;
        const bool own = std::any_of(world.chapter3.begin(), world.chapter3.end(), [&](const LineDef& l) { return l.scene == "room" && !l.repeatable && l.roomIds == std::vector<std::string>{room.id} && Has(l.needsFlags, kCleared) == retold; });
        Expect(own, std::string(retold ? "no retold scene of its own: " : "no scene of its own: ") + room.id);
    }
    // The beats of the story are the beats of the run.
    for (const RoomDef& room : Chapter().rooms) Expect(room.beat == std::any_of(kBeats.begin(), kBeats.end(), [&](const auto& beat) { return beat.first == room.id; }), room.id + ": a beat for one of the two, and not for the other");
}

// Chapters 1 and 2 must sound the same with the third file loaded, before chapter 3 is open.
static void EarlierChaptersStayAsTheyAre(const World& world) {
    World alone = world;
    alone.lines = world.before;
    alone.Sort();
    std::set<std::string> with, without;
    for (const int deaths : {0, 1, 4, 14}) for (const bool everything : {false, true}) for (const bool other : {false, true}) {
        const Past past{deaths, deaths / 2, everything, other, !other, other};
        Playthrough a = After2(world, with, past), b = After2(alone, without, past);
        CHECK(a.profile.seenLines == b.profile.seenLines && a.profile.flags == b.profile.flags);
    }
    CHECK(with == without);
}

// Architecture 12.4: the characters that he writes.
static void Strokes(const World& world) {
    StrokeBook book;
    if (!Good(LoadStrokes(Parse(ReadData("story/strokes.json")), book))) return;
    const std::map<std::string, std::size_t> counts{{"葛", 12}, {"叶", 5}, {"左", 5}, {"吉", 6}, {"朔", 10}};
    CHECK(book.characters.size() == counts.size());
    for (const StrokeChar& one : book.characters) {
        Expect(counts.count(one.character) && counts.at(one.character) == one.strokes.size(), one.character + " has " + std::to_string(one.strokes.size()) + " strokes");
        float left = 1.0f, right = 0.0f, top = 1.0f, bottom = 0.0f;
        for (const auto& stroke : one.strokes) for (const InkPoint& p : stroke) { left = std::min(left, p.at.x); right = std::max(right, p.at.x); top = std::min(top, p.at.y); bottom = std::max(bottom, p.at.y); }
        Expect(left >= 0.05f && right <= 0.95f && top >= 0.05f && bottom <= 0.95f, one.character + " leaves its square");
        Expect(right - left > 0.7f && bottom - top > 0.7f, one.character + " is too small in its square");
        // A brush begins at the left or at the top; only a hook or a turn ever goes back, and never from the first point on.
        for (std::size_t i = 0; i < one.strokes.size(); ++i) { const Vec2 a = one.strokes[i][0].at, b = one.strokes[i][1].at; Expect(b.x > a.x || b.y > a.y, one.character + ", stroke " + std::to_string(i + 1) + " runs backwards"); }
    }
    // His last stroke of 吉 is too short: 寂舟 sees it after chapter 3, and in chapter 4 it is what is left of his name.
    if (const StrokeChar* kichi = book.Character("吉"); kichi && kichi->strokes.size() == 6) CHECK(kichi->strokes[5].back().at.x < kichi->strokes[4].back().at.x - 0.08f);

    std::set<std::string> asked;
    for (const LineDef& line : world.chapter3) if (!line.write.empty()) { asked.insert(line.write); Expect(book.Writing(line.write) != nullptr, line.id + " asks for " + line.write); }
    CHECK(asked == (std::set<std::string>{"write_ch3_kuzunoha_sakichi", "write_ch3_saku"}) && book.writings.size() == asked.size());
    std::set<std::string> speakers;
    for (const LineDef& line : world.chapter3) speakers.insert(line.speaker);
    for (const WritingDef& writing : book.writings) {
        CHECK(asked.count(writing.id) && writing.given == 0 && !writing.said.empty());
        for (std::size_t i = 0; i < writing.said.size(); ++i) {
            const WritingDef::Said& said = writing.said[i];
            CHECK(speakers.count(said.speaker) && Characters(said.text) <= 20);
            if (i) Expect(said.after >= writing.said[i - 1].after + 3, writing.id + ": " + said.text + " treads on the line before it");
        }
        // Somebody who pushes where he is told to: how long he writes.
        WritingHand hand;
        hand.Start(book, writing);
        int ticks = 0; std::size_t heard = 0;
        while (!hand.Done() && ticks < 60 * 120) { heard += hand.Step(hand.Wanted()).size(); ++ticks; }
        std::printf("  %s: %zu pulls, %d seconds\n", writing.id.c_str(), hand.Legs().size(), ticks / 60);
        CHECK(hand.Done() && heard == writing.said.size());
        CHECK(ticks <= 60 * 40);
    }
    if (const WritingDef* saku = book.Writing("write_ch3_saku")) CHECK(saku->text == "朔" && saku->hand == "朔");
    if (const WritingDef* name = book.Writing("write_ch3_kuzunoha_sakichi")) CHECK(name->text == "葛叶左吉" && name->hand.empty());
}

static void NamedCases(const World& world) {
    std::set<std::string> reached;
    {   // Lost to the twins, then to an archer: at the next meeting they still know him.
        Playthrough play = After2(world, reached, {});
        Walk(play, kPath, 10); play.MeetBoss(); play.Die("boss_saku"); play.Show("hub");
        Walk(play, kOther, 3); play.Die("enemy_archer"); play.Show("hub");
        CHECK(play.heard.count("line_ch3_intro_after_twins_01"));
        Walk(play, kPath, 10);
        CHECK(play.First("boss_intro") == "line_ch3_twins_again_01");
        play.MeetBoss(); play.Die("boss_nozomi"); play.TalkToEveryone();
        Walk(play, kPath, 10); play.MeetBoss();
        CHECK(play.heard.count("line_ch3_twins_born_01"));
    }
    {   // 与市 hums from the first return on, whoever has struck him down, and with one thing found on the slope that opens the mound.
        for (const auto& killer : Killers()) {
            Playthrough play = After2(world, reached, {0, 0, true, false, true, false});
            Walk(play, kPath, 4, false, true); play.Die(killer);
            CHECK(play.First("hub") == "line_hub_ch3_hum_01");
            play.Show("hub");
            CHECK(play.profile.HasFlag("clue_ch3_marching_count") && play.profile.HasFlag(kClues[0]) && !play.profile.HasFlag(kMoundOpen));
            play.Begin("ch3");
            CHECK(play.profile.HasFlag(kMoundOpen) && play.heard.count("line_ch3_intro_mound_01"));
            CHECK(play.heard.count("line_ch3_intro_mound_02") && play.heard.count("line_ch3_intro_mound_04") && !play.heard.count("line_ch3_intro_mound_03"));      // he names what he has seen, and nothing else
            for (int d = 1; d < 4; ++d) play.Enter(kOther[static_cast<std::size_t>(d - 1)], d);
            play.Enter(kMound, 4);
            CHECK(play.profile.HasFlag("flag_ch3_mound_son"));
            play.Die("enemy_archer"); play.TalkToEveryone();
            CHECK(play.heard.count("line_hub_ch3_son_01"));
        }
    }
    {   // He has fallen among the men of the mound: 寂舟 knows what they want, and as long as he has not found it out they ask for it.
        Playthrough play = After2(world, reached, {0, 0, true, false, true, false});
        play.Begin("ch3");
        play.Enter(kRoad, 1); play.Enter(kField, 2, false, true); play.Enter(kSlope, 3, false, true);
        play.Enter(kMound, 4, true); play.Die("enemy_spear_wall"); play.TalkToEveryone();
        CHECK(play.heard.count("line_hub_ch3_let_them_01") && !play.heard.count("line_hub_ch3_son_01") && !play.heard.count("line_hub_ch3_not_gone_01"));
    }
    {   // Both things found on one run: he says at the second where they point, and does not say it again when he sets out.
        Playthrough play = After2(world, reached, {});
        play.Begin("ch3");
        play.Enter(kRoad, 1); play.Enter(kField, 2, false, true); play.Enter(kSlope, 3, false, true);
        CHECK(play.heard.count("line_ch3_clue_thread_05") && !play.heard.count("line_ch3_clue_stakes_05"));
        play.Die("enemy_archer"); play.TalkToEveryone(); play.Begin("ch3");
        CHECK(!play.heard.count("line_ch3_intro_mound_01"));
    }
    // Otsune: she hears of her child once, whenever he learns it, and nobody pretends to know her who has never met her.
    for (const bool named : {false, true}) for (const bool otsune : {false, true}) {
        Playthrough play = After2(world, reached, {0, 0, true, named, otsune, false});
        for (int fail = 1; fail <= 3; ++fail) { Walk(play, kPath, 5); play.Die("enemy_ambusher"); play.TalkToEveryone(); }
        CHECK(play.profile.HasFlag("flag_ch3_told_otsune") == (named && otsune) && play.profile.HasFlag("flag_ch3_otsune_mended") == otsune);
        CHECK(play.heard.count("line_ch3_room_tea_alone_01") == (otsune ? 0u : 1u) && play.heard.count("line_hub_ch3_persimmon_01") == (named && otsune ? 1u : 0u));
        if (otsune && !named) {                               // the well of chapter 1 is found only now
            play.profile.SetFlag("flag_ch1_child_named");
            Walk(play, kPath, 5);
            CHECK(play.heard.count("line_ch3_room_tea_late_01") && play.profile.HasFlag("flag_ch3_told_otsune"));
        }
    }
    {   // The child in the road: he runs once, and stands there once more.
        Playthrough play = After2(world, reached, {});
        Walk(play, kPath, 1); CHECK(play.heard.count("line_ch3_room_road_08") && play.profile.HasFlag("flag_ch3_hunted") && !play.profile.HasFlag("flag_ch3_child_spoke"));
        play.Die("enemy_duelist"); play.TalkToEveryone();
        Walk(play, kPath, 1); CHECK(play.profile.HasFlag("flag_ch3_child_spoke"));
    }
    {   // After the first talk of a return he speaks to whom he likes, and everybody still knows only what he can know.
        std::vector<std::string> people{"寂舟", "与市", "嘉平", "孩子", "豁牙"};
        std::sort(people.begin(), people.end());
        do {
            Playthrough play = After2(world, reached, {3, 1, true, true, true, true});
            for (int fail = 1; fail <= kFailures; ++fail) {
                const bool boss = fail >= 6 && fail % 3 == 0;
                Walk(play, fail % 2 ? kPath : kOther, fail < 4 ? 4 : 10, false, fail > 3);
                if (boss) play.MeetBoss();
                play.Die(boss ? Bodies()[static_cast<std::size_t>(fail / 3) % 2] : "enemy_grappler");
                play.Show("hub");
                for (const auto& who : people) play.TalkTo(who);
            }
            for (const char* id : {"line_hub_ch3_tread_softly_01", "line_hub_ch3_four_words_01", "line_hub_ch3_sit_down_01", "line_hub_ch3_boat_01", "line_hub_ch3_lamps_01"}) Expect(play.heard.count(id) > 0, std::string("never heard: ") + id);
        } while (std::next_permutation(people.begin(), people.end()));
    }
    // Won at the first try, and told again: who listens depends on whom he has met and what he has told already.
    struct Listener { bool named, first, second; const char* head; };
    for (const Listener& one : {Listener{false, false, false, "line_ch3_retold_met_01"}, Listener{true, false, false, "line_ch3_retold_new_child_01"}, Listener{false, true, false, "line_ch3_retold_skipped_01"}, Listener{false, false, true, "line_ch3_retold_later_01"}}) {
        Playthrough play = After2(world, reached, {one.head == std::string("line_ch3_retold_met_01") ? 5 : 0, 0, true, one.named, true, false});
        if (one.first) { play.Begin("ch1"); play.Die("enemy_archer"); play.TalkToEveryone(); }
        if (one.second) { play.Begin("ch2"); play.Die("enemy_archer"); play.TalkToEveryone(); }
        Walk(play, kPath, 10); play.MeetBoss(); play.Pass(2); play.Win(); play.TalkToEveryone();
        for (const char* id : {"line_hub_ch3_two_came_01", "line_hub_ch3_long_line_01", "line_hub_ch3_banner_01", "line_hub_ch3_same_pot_01"}) Expect(play.heard.count(id) > 0, std::string("never heard after the victory: ") + id);
        play.Begin("ch3");
        Expect(play.heard.count(one.head) > 0 && play.profile.HasFlag("flag_ch3_retelling"), std::string("told to somebody else than in ") + one.head + play.history);
        for (int d = 1; d < kBossDepth; ++d) play.Enter(kOther[static_cast<std::size_t>(d - 1)], d);
        play.MeetBoss(); play.Pass(2); play.Win(); play.TalkToEveryone();
        CHECK(play.heard.count("line_ch3_retold_defeat_01"));
    }
    {   // And somebody who has never met a child at all.
        Playthrough play = After2(world, reached, {});
        if (!play.profile.HasFlag("flag_met_child")) {
            Walk(play, kPath, 10); play.MeetBoss(); play.Pass(2); play.Win();
            play.Begin("ch3");
            CHECK(play.heard.count("line_ch3_retold_unmet_01"));
        }
    }
    for (const auto& killer : Killers()) {                    // whoever kills him, somebody at the ferry has words about it
        const bool twins = Has(Bodies(), killer);
        Playthrough play = After2(world, reached, {5, 2, true, false, true, false});
        for (int fail = 0; fail < 4; ++fail) { Walk(play, kPath, twins ? 10 : 5); if (twins) { play.MeetBoss(); play.Pass(std::min(fail, 2)); } play.Die(killer); play.TalkToEveryone(); }
        int own = 0, all = 0;
        for (const auto& head : World::Heads(world.chapter3)) {
            const LineDef& line = *World::Line(world.chapter3, head);
            if (line.scene != "hub" || line.killedBy != (twins ? Chapter().bossId : killer)) continue;
            ++all; own += play.heard.count(head) > 0;
        }
        Expect(own > 0, "nobody at the ferry has a word about " + killer);
        if (twins) Expect(own == all && all == 8, killer + ": " + std::to_string(own) + " of " + std::to_string(all) + " talks about the twins");
        else Expect(std::any_of(world.chapter3.begin(), world.chapter3.end(), [&](const LineDef& l) { return l.killedBy == killer && l.scene == "veteran"; }), "no veteran among " + killer);
        if (Has({"enemy_duelist", "enemy_ambusher", "enemy_grappler"}, killer)) Expect(own == all && own >= 3, "too few words about the new " + killer);
    }
    {   // Alin is met in her room once. Afterwards the light in her window is where he can speak with her, as long as it burns.
        Playthrough play = After2(world, reached, {});
        Walk(play, kPath, 9); play.Die("enemy_duelist"); play.TalkToEveryone();
        CHECK(play.heard.count("line_ch3_room_alin_01") && !play.heard.count("line_ch3_room_alin_far_01") && !play.heard.count("line_hub_ch3_called_01"));
        play.Begin("ch3"); play.Enter(kRoad, 1); play.Enter(kOuter, 9);
        CHECK(play.heard.count("line_ch3_room_window_dark_01") && !play.heard.count("line_ch3_room_alin_far_01"));
        play.Die("enemy_duelist"); play.TalkToEveryone();
        Walk(play, kPath, 7);
        CHECK(play.profile.HasFlag("flag_ch3_alin_guessed"));
        play.Die("enemy_duelist"); play.TalkToEveryone();
        CHECK(play.heard.count("line_hub_ch3_called_01"));
        Walk(play, kPath, 7); play.Die("enemy_duelist");
        CHECK(play.heard.count("line_ch3_room_alin_four_01"));
    }
    {   // Who gives up while he still stands in her room has not left it: he comes in again, and she does not begin from the beginning.
        Playthrough play = After2(world, reached, {});
        Walk(play, kPath, 8); play.Die(""); play.TalkToEveryone();
        Walk(play, kPath, 8);
        CHECK(play.profile.run.roomId == kHouse && play.again.count("line_ch3_room_alin_bark_bowls") + play.again.count("line_ch3_room_alin_bark_pages") == 1);
    }
    for (const bool rung : {false, true}) {                   // the bell: he hears it, or the watchman says that he has slept
        Playthrough play = After2(world, reached, {});
        play.well = !rung;
        Walk(play, kPath, 7); play.Die("enemy_duelist"); play.TalkToEveryone();
        CHECK(play.heard.count("line_ch3_bell_rung_01") == (rung ? 1u : 0u));
        for (int run = 0; run < 3; ++run) { Walk(play, kPath, 6); play.Die("enemy_duelist"); }
        CHECK(play.heard.count("line_ch3_room_lane_silent_01") == (rung ? 0u : 1u));
    }
}

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    World world = LoadWorld();
    world.Sort();
    FirstFailures(world, shard);
    if (shard.Owns(0)) { Text(world); Flags(world); Beats(world); Rooms(world); Strokes(world); }
    if (shard.Owns(1)) { NamedCases(world); EarlierChaptersStayAsTheyAre(world); }
    if (shard.Owns(2)) EveryLineIsReachable(world);
    return Report("narrative_chapter3");
}
