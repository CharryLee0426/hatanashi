// Checks the shipped chapter 1 script by playing through its history, not only by reading the file.
// Shards: 4
#include "Shipped.h"
#include <algorithm>
#include <functional>
#include <iterator>
#include <map>
#include <set>
using namespace shipped;

static const std::vector<std::string> kKillers{"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger", "enemy_archer", "boss_gonzo"};
static const std::string kJizo = "clue_ch1_jizo_facing", kRope = "clue_ch1_well_rope", kNun = "clue_ch1_nun_hint";
static const std::string kTemple = "room_ch1_temple_ruin", kHouse = "room_ch1_sister_house", kWell = "room_ch1_dry_well", kCamp = "room_ch1_gonzo_camp";
static const std::vector<std::string> kClues{kJizo, kRope, kNun};
static const std::string kCleared = "flag_ch1_cleared", kWellOpen = "flag_ch1_well_open", kCaught = "flag_ch1_spear_caught";
static const std::vector<std::string> kLastWords{"line_ch1_gonzo_defeat_01", "line_ch1_gonzo_defeat_open_01"};     // his spear was caught by a post in this fight, or not
constexpr int kBossDepth = 9;
constexpr int kMaxCharacters = 60;

static int Characters(const std::string& text) {
    return static_cast<int>(std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}
static bool Has(const std::vector<std::string>& items, const std::string& item) { return std::find(items.begin(), items.end(), item) != items.end(); }
static bool Mentions(const LineDef& line, const char* name) { return line.speaker.find(name) != std::string::npos || line.text.find(name) != std::string::npos; }
static bool Expect(bool good, const std::string& what) {
    CHECK(good);
    if (!good && g_failures <= 40) std::printf("  %s\n", what.c_str());
    return good;
}

struct Place { std::string id; RoomKind kind = RoomKind::Combat; int depthMin = 0, depthMax = 0; bool fight = false; std::vector<std::string> clues; };

// The script and the real room list.
struct World {
    std::vector<LineDef> lines;
    std::vector<Place> rooms;
    std::set<std::string> heads;                             // lines that open a conversation

    const Place* Find(const std::string& id) const { for (const Place& r : rooms) if (r.id == id) return &r; return nullptr; }
    const LineDef* Line(const std::string& id) const { for (const LineDef& l : lines) if (l.id == id) return &l; return nullptr; }
    std::vector<const LineDef*> Talk(const std::string& head) const {
        std::vector<const LineDef*> out;
        for (const LineDef* l = Line(head); l; l = l->next.empty() ? nullptr : Line(l->next)) out.push_back(l);
        return out;
    }
};

static World LoadWorld() {
    World world;
    world.lines = Script();
    for (const LineDef& line : world.lines) world.heads.insert(line.id);
    for (const LineDef& line : world.lines) world.heads.erase(line.next);
    const ChapterDef& chapter = Content().chapters.at(0);
    CHECK(chapter.id == "ch1" && chapter.roomsBeforeBoss == kBossDepth - 1 && chapter.rooms.size() > 10);
    for (const RoomDef& r : chapter.rooms) world.rooms.push_back({r.id, r.kind, r.depthMin, r.depthMax, r.kind != RoomKind::Boss && !r.enemies.empty(), r.clueFlags});
    return world;
}

// Who has to have been introduced, and by which flag. "孩子" is whichever child listens to the story after the clear.
static const std::vector<std::pair<std::string, std::string>> kIntroductions{
    {"寂舟", "flag_met_nun"}, {"与市", "flag_met_yoichi"}, {"嘉平", "flag_met_kahei"}, {"垒石头的孩子", "flag_met_child"},
    {"新来的孩子", "flag_ch1_met_new_child"}, {"孩子", "flag_ch1_retelling"}};

// Plays the scene calls the game makes and checks the order of the story on every line that is shown.
struct Playthrough {
    const World& world;
    std::set<std::string>& reached;
    Profile profile{};
    RunSummary last{};
    std::set<std::string> heard{}, said{}, visited{};
    std::string history{};                                   // printed with a failure
    bool met = false, recognised = false, diedSinceMeeting = false;

    // Returns true when the scene opened with a story line.
    bool Show(std::string_view scene) {
        const auto shown = SelectScene(world.lines, profile, last, scene);
        const auto holdsAfter = [&](const std::string& flag) {
            return profile.HasFlag(flag) || std::any_of(shown.begin(), shown.end(), [&](const LineDef* l) { return Has(l->setsFlags, flag); });
        };
        const bool cleared = profile.HasFlag(kCleared);
        if (scene == "boss_intro" && !cleared) Meeting(shown);
        for (const LineDef* line : shown) {
            const std::string where = line->id + " after" + history;
            CHECK(line->scene == scene);
            CHECK(line->repeatable || !heard.count(line->id));
            // Two talks may share a sentence only when nobody can hear both.
            if (!line->repeatable) Expect(said.insert(line->speaker + line->text).second, "said twice: " + where);
            for (const auto& [speaker, flag] : kIntroductions) if (line->speaker == speaker) Expect(holdsAfter(flag), "speaks before being introduced: " + where);
            if (Mentions(*line, "阿豆")) Expect(profile.HasFlag("flag_met_child") && holdsAfter("flag_ch1_child_named"), "named before the meeting: " + where);
            if (Mentions(*line, "权藏")) Expect(cleared || scene == "boss_defeat", "uses his name before he gives it: " + where);
            if (line->afterFight) { const Place* room = world.Find(profile.run.roomId); Expect(room && room->fight, "talks about a beaten enemy where nobody fought: " + where); }
            if (cleared) {
                const LineDef& head = *shown.front();
                Expect(line->killedBy.empty(), "treats a story as a real death: " + where);
                Expect(scene == "hub" || Has(head.needsFlags, kCleared) || Has(kLastWords, head.id), "old line after the clear: " + where);
            }
            heard.insert(line->id);
            reached.insert(line->id);
        }
        MarkSeen(shown, profile);
        SyncClues();
        return !shown.empty() && !shown.front()->repeatable;
    }
    // He must know the player from the second meeting on, and not a moment earlier.
    void Meeting(const std::vector<const LineDef*>& shown) {
        const std::string first = shown.empty() ? "" : shown.front()->id, where = first + " after" + history;
        if (!met) Expect(first == "line_ch1_gonzo_meet_01", "first meeting: " + where);
        else if (!recognised && diedSinceMeeting) { Expect(first == "line_ch1_gonzo_recognise_01", "second meeting: " + where); recognised = true; }
        else if (!recognised) for (const LineDef* line : shown) Expect(line->speaker == "左吉", "he cannot know the player yet: " + where);
        if (!met) Expect(profile.HasFlag("flag_ch1_pillar_hint"), "reached the boss without the pillar hint:" + history);
        met = true;
    }

    // Stand-ins for RunDirector, following section 8 of the architecture document: clues are kept for good, any two open the well.
    void SyncClues() {
        if (std::count_if(kClues.begin(), kClues.end(), [&](const std::string& clue) { return profile.HasFlag(clue); }) >= 2) profile.SetFlag(kWellOpen);
    }
    void FindClue(const std::string& clue) {
        if (!Has(profile.run.foundClues, clue)) profile.run.foundClues.push_back(clue);
        profile.SetFlag(clue);
        SyncClues();
    }
    void Begin() {
        profile.run = {}; profile.run.active = true; profile.run.chapterId = "ch1"; ++profile.runs;
        history += " |";
        Show("intro");
    }
    void Enter(const std::string& id, int depth, bool search) {
        profile.run.depth = depth;
        profile.run.roomId = id;
        history += " " + id.substr(9) + (search ? "+" : "");
        // The first visit to a room has something to say, and so has the first one after the clear, when the run is a story he tells.
        const Place* room = world.Find(id);
        const bool firstVisit = visited.insert(id + (profile.HasFlag(kCleared) ? ", retold" : "")).second, spoken = Show("room");
        if (firstVisit && room && room->kind != RoomKind::Boss) Expect(spoken, "silent on the first visit:" + history);
        if (search && (id == kTemple || id == kHouse)) { FindClue(id == kTemple ? kJizo : kRope); Show("room"); }
    }
    bool VisitWell() {
        const Place* well = world.Find(kWell);
        if (!well || !profile.HasFlag(kWellOpen) || profile.run.depth < well->depthMin || profile.run.depth > well->depthMax) return false;
        Enter(kWell, profile.run.depth, false);
        return true;
    }
    void MeetBoss() { Enter(kCamp, kBossDepth, false); Show("boss_intro"); }
    void Die(const std::string& killer) {
        last = {};
        last.chapterId = "ch1"; last.killedBy = killer; last.depth = profile.run.depth; last.foundClues = profile.run.foundClues;
        profile.run = {};
        ++profile.deaths;
        diedSinceMeeting = diedSinceMeeting || met;
        history += " x" + killer;
    }
    void Win(bool sceneFirst = false, bool caught = false) {
        if (caught) profile.SetFlag(kCaught); else profile.ClearFlag(kCaught);
        const bool toldBefore = heard.count("line_ch1_gonzo_defeat_02") > 0;
        if (sceneFirst) Show("boss_defeat");
        last = {};
        last.chapterId = "ch1"; last.depth = profile.run.depth; last.victory = true; last.foundClues = profile.run.foundClues;
        profile.run = {};
        profile.SetFlag(kCleared);
        profile.rank = Rank::Ashigaru;
        if (!sceneFirst) CHECK(Show("boss_defeat") || profile.deaths + profile.runs > 1);
        Expect(heard.count(kLastWords[0]) + heard.count(kLastWords[1]) == 1, "his last words come once:" + history);
        if (!toldBefore) Expect(heard.count(kLastWords[caught ? 0 : 1]) == 1, "his first sentence does not fit the fight:" + history);
        history += " won";
    }
    void TalkToEveryone() { while (Show("hub")) {} }
};

// One fixed way through the chapter that passes both clue rooms and the cart.
static const std::vector<std::string> kPath{"room_ch1_village_gate", kHouse, "room_ch1_headman_yard", "room_ch1_captive_cart", kTemple, "room_ch1_peddler", "room_ch1_quarry", "room_ch1_charcoal_hut"};

static void WalkPath(Playthrough& play, int depth, bool search, bool well) {
    play.Begin();
    for (int d = 1; d <= std::min(depth, kBossDepth - 1); ++d) play.Enter(kPath[static_cast<std::size_t>(d - 1)], d, search);
    if (well) play.VisitWell();
}

// Twelve deaths must each bring a new talk, whether the player hears one talk per visit or everything on offer.
static void TwelveDeaths(const World& world, bool hearEverything) {
    std::vector<std::pair<std::string, std::function<std::string(int death)>>> patterns;
    for (const auto& killer : kKillers) patterns.emplace_back(killer, [killer](int) { return killer; });
    patterns.emplace_back("in turn", [](int death) { return kKillers[static_cast<std::size_t>(death) % kKillers.size()]; });
    patterns.emplace_back("unknown killer", [](int) { return std::string("enemy_not_in_this_chapter"); });
    for (std::uint64_t seed = 1; seed <= 12; ++seed) patterns.emplace_back("random " + std::to_string(seed), [seed](int death) { Rng rng(seed * 100 + static_cast<std::uint64_t>(death)); return kKillers[rng.Below(5)]; });

    std::set<std::string> reached;
    for (const auto& [name, killerOf] : patterns) {
        for (const int depth : {1, 5, 8}) {
            for (const int winAfter : {-1, 0, 4}) {               // -1: Gonzo is never beaten
                for (const bool childNamed : {false, true}) {
                    Playthrough play{world, reached};
                    for (int death = 0; death <= 12; ++death) {
                        if (death > 0) {
                            const std::string killer = killerOf(death);
                            const bool toBoss = killer == "boss_gonzo";
                            const bool finds = childNamed && !play.profile.HasFlag("flag_ch1_well_tag");
                            WalkPath(play, toBoss ? kBossDepth : finds ? std::max(depth, 5) : depth, finds, finds);
                            if (toBoss) play.MeetBoss();
                            play.Die(killer);
                            Expect(play.Show("hub"), "nothing new at death " + std::to_string(death) + ", " + name + ", child named " + std::to_string(childNamed) + ":" + play.history);
                            if (hearEverything) play.TalkToEveryone();
                        }
                        if (death == winAfter) {
                            WalkPath(play, kBossDepth, childNamed, childNamed);
                            play.MeetBoss();
                            play.Win();
                            CHECK(play.Show("hub"));
                            if (hearEverything) play.TalkToEveryone();
                        }
                    }
                }
            }
        }
    }
}

// Every history of three runs built from the choices that matter to the order of the story: how the run ends, which clues are
// found, whether the well is visited, and whether the player talks to one person or to everyone afterwards.
constexpr int kPlans = 4 * 3 * 2;
static void PlayPlan(Playthrough& play, int plan) {
    const int ending = plan % 4, clues = plan / 4 % 3;
    play.Begin();
    const int depth = ending == 0 ? 2 : ending == 1 ? 5 : kBossDepth - 1;
    for (int d = 1; d <= depth; ++d) {
        const std::string& id = kPath[static_cast<std::size_t>(d - 1)];
        play.Enter(id, d, clues == 2 || (clues == 1 && id == kHouse));
    }
    if (clues == 2) play.VisitWell();
    if (ending >= 2) play.MeetBoss();
    const bool replay = play.profile.HasFlag(kCleared);
    if (ending == 3) play.Win(); else play.Die(ending == 2 ? "boss_gonzo" : "enemy_archer");
    const bool fresh = play.Show("hub");
    if (ending != 3 || !replay) Expect(fresh, "nothing new at the ferry:" + play.history);   // winning the same story again may be quiet
    if (plan / 12) play.TalkToEveryone();
}
static void EveryShortHistory(const World& world, int firstPlan, int step) {
    std::set<std::string> reached;
    int histories = 0;
    for (int a = firstPlan; a < kPlans; a += step) {
        Playthrough one{world, reached};
        PlayPlan(one, a);
        for (int b = 0; b < kPlans; ++b) {
            Playthrough two = one;
            PlayPlan(two, b);
            for (int c = 0; c < kPlans; ++c) { Playthrough three = two; PlayPlan(three, c); ++histories; }
        }
    }
    std::printf("  %d histories of three runs\n", histories);
}

// Long random histories through the real room list must between them reach every line, using only what the game itself can do.
static void EveryLineIsReachable(const World& world) {
    std::set<std::string> reached;
    for (std::uint64_t seed = 1; seed <= 400; ++seed) {
        Rng rng(seed);
        Playthrough play{world, reached};
        const int runs = 6 + static_cast<int>(rng.Below(20));
        const std::uint32_t talks = rng.Below(3), skill = rng.Below(4), luck = 1 + rng.Below(4);   // skill 0 loses early, 3 usually reaches the boss
        for (int run = 0; run < runs; ++run) {
            play.Begin();
            const int depth = 1 + static_cast<int>(std::min(kBossDepth - 1u, rng.Below(6) + skill * 2));
            std::set<std::string> used;
            for (int d = 1; d <= std::min(depth, kBossDepth - 1); ++d) {
                std::vector<const Place*> doors;
                for (const Place& r : world.rooms) if (r.kind != RoomKind::Hidden && r.kind != RoomKind::Boss && r.depthMin <= d && d <= r.depthMax && (r.kind == RoomKind::Combat || !used.count(r.id))) doors.push_back(&r);
                CHECK(!doors.empty());
                const Place& room = *doors[rng.Below(static_cast<std::uint32_t>(doors.size()))];
                used.insert(room.id);
                play.Enter(room.id, d, rng.Below(4) < luck);
                if (!used.count(kWell) && rng.Below(4) == 0 && play.VisitWell()) used.insert(kWell);
            }
            const bool boss = depth >= kBossDepth - 1 && rng.Below(3) != 0;
            if (boss) play.MeetBoss();
            if (boss && rng.Below(4) == 0) play.Show("boss_intro");       // a save reloaded in the boss room asks again
            if (boss && rng.Below(4) == 0) play.Win(rng.Below(2) == 0, rng.Below(2) == 0);
            else play.Die(boss ? "boss_gonzo" : kKillers[rng.Below(4)]);
            CHECK(!SelectScene(world.lines, play.profile, play.last, "hub").empty());
            for (std::uint32_t talk = 0; talks == 2 || talk <= talks; ++talk) if (!play.Show("hub")) break;
        }
    }
    for (const LineDef& line : world.lines) Expect(reached.count(line.id) > 0, "never shown: " + line.id);
    std::printf("  %zu of %zu lines shown\n", reached.size(), world.lines.size());
}

static void TextAndFlags(const World& world) {
    std::set<std::string> known{kJizo, kRope, kWellOpen, kCleared, kCaught, "flag_ch2_boat"};   // set by the run code, or by chapter 2
    for (const LineDef& line : world.lines) known.insert(line.setsFlags.begin(), line.setsFlags.end());
    int longest = 0;
    for (const LineDef& line : world.lines) {
        CHECK(line.id.rfind("line_", 0) == 0);
        const int length = Characters(line.text);
        longest = std::max(longest, length);
        CHECK(length <= kMaxCharacters);
        CHECK(line.text.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz,.!?") == std::string::npos);
        // Names given up in the second round, the traditional spelling of 账, and a word that means "to beg for" in Chinese.
        for (const char* word : {"慧灯", "赤堀", "宗严", "帐", "讨取"}) Expect(!Mentions(line, word), line.id + " still says " + word);
        if (line.killedBy.size()) CHECK(Has(kKillers, line.killedBy));
        for (const auto& id : line.roomIds) Expect(world.Find(id) != nullptr, line.id + " names an unknown room " + id);
        if (line.afterFight) for (const auto& id : line.roomIds) { const Place* room = world.Find(id); Expect(room && room->fight, line.id + " needs a fight in " + id); }
        for (const auto* flags : {&line.needsFlags, &line.blocksFlags}) for (const auto& flag : *flags) Expect(flag.rfind("fact_", 0) == 0 || known.count(flag), line.id + " uses unknown flag " + flag);
        for (const auto& flag : line.setsFlags) Expect((flag.rfind("flag_", 0) == 0 && flag != kWellOpen && flag != kCleared && flag != kCaught) || flag == kNun, line.id + " may not set " + flag);
    }
    std::printf("  longest line: %d characters\n", longest);
}

// Proof for every history, not only the ones played here: flags are only ever added, and only by the lines found below.
static void OrderFollowsFromFlags(const World& world) {
    const auto setters = [&](const std::string& flag) {
        std::set<std::string> out;
        for (const auto& head : world.heads) for (const LineDef* line : world.Talk(head)) if (Has(line->setsFlags, flag)) out.insert(head);
        return out;
    };
    using Ids = std::set<std::string>;
    CHECK(setters("flag_met_child") == Ids({"line_hub_child_first_01", "line_hub_child_first_well_01", "line_ch1_retold_meet_01"}));
    CHECK(setters("flag_ch1_child_named") == Ids({"line_hub_child_named_01"}));
    CHECK(setters("flag_ch1_gonzo_knows") == Ids({"line_ch1_gonzo_recognise_01"}));
    CHECK(setters("flag_ch1_gonzo_asked") == Ids({"line_ch1_gonzo_worth_01"}));
    CHECK(setters("flag_ch1_met_gonzo") == Ids({"line_ch1_gonzo_meet_01"}));
    // Only a run that starts after the meeting sets this, and a run in the boss room ends with a death or with the clear.
    CHECK(setters("flag_ch1_fell_to_gonzo") == Ids({"line_ch1_intro_again_01", "line_ch1_intro_after_gonzo_01"}));
    for (const LineDef& line : world.lines) if (Has(line.setsFlags, "flag_ch1_fell_to_gonzo")) CHECK(line.scene == "intro" && Has(line.needsFlags, "flag_ch1_met_gonzo"));

    for (const auto& id : world.heads) {
        const LineDef& head = *world.Line(id);
        const auto needs = [&](const char* flag) { return Has(head.needsFlags, flag); };
        const bool inRun = head.scene == "intro" || head.scene == "room" || head.scene == "boss_intro" || head.scene == "boss_defeat";
        const bool first = id == "line_ch1_intro_first_01" || Has(kLastWords, id);
        if (inRun && !first) Expect(needs(kCleared.c_str()) != Has(head.blocksFlags, kCleared), id + " must belong to the time before the clear or to the replay");
        if (!head.killedBy.empty()) Expect(Has(head.blocksFlags, kCleared), id + " reacts to a real death");
        if (head.scene == "room" && head.roomIds.empty()) Expect(needs(kWellOpen.c_str()), id + " could play in any room");
        // The run code alone counts clues. A line may ask for one clue, or for the door it opened.
        Expect(std::count_if(kClues.begin(), kClues.end(), [&](const std::string& clue) { return needs(clue.c_str()); }) <= 1, id + " counts clues");
        for (const LineDef* line : world.Talk(id)) {
            if (Mentions(*line, "阿豆")) Expect(id == "line_hub_child_named_01" ? needs("flag_met_child") : needs("flag_ch1_child_named"), id + " can name the child too early");
            if (line->speaker == "鬼面" && id != "line_ch1_gonzo_meet_01" && !Has(kLastWords, id)) {
                Expect(id == "line_ch1_gonzo_recognise_01" ? needs("flag_ch1_fell_to_gonzo") : needs("flag_ch1_gonzo_knows") || needs("flag_ch1_gonzo_asked"), id + " can greet a stranger as an old enemy");
            }
        }
    }
    // Section 8 fixes where the two room clues are. This binds as soon as the run data uses these ids.
    for (const Place& room : world.rooms) {
        if (room.kind == RoomKind::Hidden) continue;
        if (Has(room.clues, kJizo)) CHECK(room.id == kTemple);
        if (Has(room.clues, kRope)) CHECK(room.id == kHouse);
    }
}

// The goal has to be clear within a minute, at a slow reading speed of four characters a second.
static void Opening(const World& world) {
    int characters = 0;
    std::string all;
    for (const LineDef* line : SelectScene(world.lines, {}, {}, "intro")) { characters += Characters(line->text); all += line->text; }
    CHECK(characters > 0 && characters / 4 <= 45);
    CHECK(all.find("阿铃") != std::string::npos && all.find("鬼砦") != std::string::npos && all.find("接你回家") != std::string::npos);
    std::printf("  opening: %d characters, %d seconds at 4 characters a second\n", characters, characters / 4);
}

static std::string Next(const Playthrough& play, std::string_view scene) {
    const auto shown = SelectScene(play.world.lines, play.profile, play.last, scene);
    return shown.empty() ? "" : shown.front()->id;
}

static void NamedCases(const World& world) {
    std::set<std::string> reached;
    {   // Lost to Gonzo, then to an archer: at the next meeting he is still surprised, and only then bored.
        Playthrough play{world, reached};
        WalkPath(play, 8, false, false); play.MeetBoss(); play.Die("boss_gonzo"); play.Show("hub");
        WalkPath(play, 5, false, false); play.Die("enemy_archer"); play.Show("hub");
        WalkPath(play, 8, false, false);
        CHECK(Next(play, "boss_intro") == "line_ch1_gonzo_recognise_01");
        play.MeetBoss(); play.Die("boss_gonzo"); play.TalkToEveryone();
        CHECK(play.heard.count("line_hub_gonzo_doorstep_01"));
    }
    {   // Everything in the first run: the well, then a win without a single death, then the replay.
        Playthrough play{world, reached};
        WalkPath(play, 8, true, true); play.MeetBoss(); play.Win();
        CHECK(play.profile.HasFlag("flag_ch1_well_tag") && play.profile.HasFlag("flag_ch1_promoted"));
        CHECK(Next(play, "hub") == "line_hub_gonzo_crossed_01");
        play.Show("hub");
        CHECK(!play.heard.count("line_hub_gonzo_crossed_02") && play.heard.count("line_hub_gonzo_crossed_03"));   // he has never been here
        CHECK(Next(play, "hub") == "line_hub_child_first_well_01"); play.Show("hub");
        CHECK(Next(play, "hub") == "line_hub_child_named_01"); play.TalkToEveryone();
        CHECK(play.profile.HasFlag("flag_name_begun") && play.profile.HasFlag("flag_brace_lesson"));
        play.Begin();
        CHECK(play.heard.count("line_ch1_retold_new_child_01"));
    }
    {   // The replay finds the child by itself when nobody has met her, and the well can still be found.
        Playthrough play{world, reached};
        WalkPath(play, 8, false, false); play.MeetBoss(); play.Win(); play.Show("hub");
        WalkPath(play, 5, true, true); play.Die("enemy_archer");
        CHECK(play.heard.count("line_ch1_retold_meet_01") && play.heard.count("line_ch1_retold_well_bottom_01"));
        play.TalkToEveryone();
        CHECK(play.profile.HasFlag("flag_ch1_child_named"));
    }
    {   // The nun's hint and one room clue are enough too, and the next run starts by putting them together.
        Playthrough play{world, reached};
        for (int death = 1; death <= 3; ++death) { play.Begin(); play.Enter(death == 1 ? kHouse : kPath[0], 1, true); play.Die("enemy_archer"); play.TalkToEveryone(); }
        CHECK(play.profile.HasFlag(kNun) && play.profile.HasFlag(kWellOpen));
        CHECK(Next(play, "intro") == "line_ch1_intro_well_01");
    }
    {   // One clue per run is enough, and the ferry talks about each.
        Playthrough play{world, reached};
        play.Begin(); play.Enter(kHouse, 1, true); play.Die("enemy_archer"); play.TalkToEveryone();
        play.Begin(); play.Enter(kPath[0], 1, false); play.Die("enemy_archer"); play.TalkToEveryone();
        CHECK(play.heard.count("line_hub_clue_rope_01") && !play.profile.HasFlag(kWellOpen));
        play.Begin(); play.Enter(kTemple, 4, true);
        CHECK(play.profile.HasFlag(kWellOpen) && play.heard.count("line_ch1_clue_jizo_01") && play.heard.count("line_ch1_clue_jizo_04"));   // the second clue explains the door at once
        CHECK(play.VisitWell() && play.heard.count("line_ch1_well_bottom_01"));
        play.Die("enemy_archer"); play.TalkToEveryone();
        CHECK(play.profile.HasFlag("flag_ch1_child_named"));
    }
    // Every room has a scene of its own, and another one for the story told afterwards. Playthrough::Enter checks that they are heard.
    for (const Place& room : world.rooms) for (const bool retold : {false, true}) {
        if (room.kind == RoomKind::Boss) continue;
        const bool own = std::any_of(world.lines.begin(), world.lines.end(), [&](const LineDef& l) { return l.roomIds == std::vector<std::string>{room.id} && Has(l.needsFlags, kCleared) == retold; });
        Expect(own, std::string(retold ? "no retold scene of its own: " : "no scene of its own: ") + room.id);
    }
    for (const auto& killer : kKillers) {
        Playthrough play{world, reached};
        for (int death = 0; death < 2; ++death) { WalkPath(play, 5, false, false); play.Die(killer); play.TalkToEveryone(); }
        CHECK(std::any_of(world.lines.begin(), world.lines.end(), [&](const LineDef& l) { return l.killedBy == killer && play.heard.count(l.id); }));
        CHECK(std::none_of(world.lines.begin(), world.lines.end(), [&](const LineDef& l) { return !l.killedBy.empty() && l.killedBy != killer && play.heard.count(l.id); }));
    }
    // How far he got: the village, the hill and the fort gate have different things to hear.
    std::map<int, std::set<std::string>> byDepth;
    for (const int depth : {1, 7, kBossDepth}) {
        Playthrough play{world, reached};
        for (int death = 1; death <= 7; ++death) { WalkPath(play, depth, false, false); if (depth == kBossDepth) play.MeetBoss(); play.Die("enemy_archer"); play.TalkToEveryone(); }
        byDepth[depth] = play.heard;
    }
    CHECK(byDepth[1].count("line_hub_far_gate_01") && !byDepth[7].count("line_hub_far_gate_01"));
    CHECK(byDepth[7].count("line_hub_far_hill_01") && !byDepth[1].count("line_hub_far_hill_01") && !byDepth[kBossDepth].count("line_hub_far_hill_01"));
    CHECK(byDepth[kBossDepth].count("line_hub_far_sparrow_01") && !byDepth[7].count("line_hub_far_sparrow_01"));
}

// The game asks person by person, so the order of the story must hold in the lists of the holders too, not only in the whole script.
static void PersonByPerson(const World& world) {
    const std::vector<TalkHolder> holders = GroupByHolder(world.lines, "hub", "左吉", {"孩子"});
    std::set<std::string> people, grouped;
    for (const TalkHolder& holder : holders) {
        people.insert(holder.who);
        std::set<std::string> ids, follows;
        for (const LineDef& line : holder.lines) { Expect(ids.insert(line.id).second, line.id + " is twice in the talks of " + holder.who); follows.insert(line.next); grouped.insert(line.id); }
        for (const LineDef& line : holder.lines) Expect(follows.count(line.id) > 0 || world.heads.count(line.id) > 0, line.id + " opens a talk only in the list of " + holder.who);
    }
    CHECK(people == std::set<std::string>({"寂舟", "与市", "嘉平", "孩子", ""}));       // nobody: what he murmurs to himself
    for (const LineDef& line : world.lines) Expect((line.scene == "hub") == (grouped.count(line.id) > 0), line.id + " is held by nobody");

    // A player who talks to everybody after every death: the clue to the well at the third one, the child after it.
    for (const bool alsoRooms : {false, true}) {
        std::set<std::string> reached;
        Playthrough play{world, reached};
        for (int death = 1; death <= 6; ++death) {
            WalkPath(play, alsoRooms ? 2 : 1, false, false);
            play.Die("enemy_archer");
            CHECK(play.Show("hub"));                     // the first talk begins by itself
            for (bool more = true; more;) {
                more = false;
                for (const TalkHolder& holder : holders) {
                    const auto shown = SelectScene(holder.lines, play.profile, play.last, "hub");
                    if (shown.empty() || shown.front()->repeatable) continue;
                    Expect(world.heads.count(shown.front()->id) > 0, "starts in the middle: " + shown.front()->id);
                    for (const LineDef* line : shown) play.heard.insert(line->id);
                    MarkSeen(shown, play.profile);
                    more = true;
                }
            }
            CHECK(play.profile.HasFlag(kNun) == (death >= 3));
            CHECK((play.heard.count("line_hub_child_first_01") > 0) == (death >= 4));
            CHECK(play.profile.HasFlag("flag_met_child") == (death >= 4));
        }
    }
}

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const World world = LoadWorld();
    if (shard.Owns(0)) { TextAndFlags(world); OrderFollowsFromFlags(world); Opening(world); NamedCases(world); PersonByPerson(world); EveryLineIsReachable(world); }
    if (shard.Owns(1)) TwelveDeaths(world, false);
    if (shard.Owns(2)) TwelveDeaths(world, true);
    EveryShortHistory(world, shard.index, shard.count);
    return Report("narrative_chapter1");
}
