// What the story of chapter 5 needs from the rules: whoever has gone is not at the ferry any more (`gone`), and what 严景 calls out while he fights (boss_orders, boss_listens).
// The words are those of the game. As long as they wait in Docs/chapter5.pending.md they are read from there, and from the narrative file once somebody has moved them.
#include <fstream>
#include <set>
#include <sstream>
#include "Chapter5.h"
using namespace shipped;

namespace {

std::string Block(const std::string& text, const std::string& opening) {
    const std::size_t from = text.find(opening);
    return from == std::string::npos ? "" : text.substr(from + opening.size(), text.find("\n```", from + opening.size()) - from - opening.size());
}
const std::string& Pending() {
    static const std::string all = [] { std::ifstream in(std::string(HATA_DATA_DIR) + "/../../Docs/chapter5.pending.md", std::ios::binary); std::ostringstream text; text << in.rdbuf(); return text.str(); }();
    return all;
}
struct Told { std::vector<LineDef> lines; std::vector<ChapterStory> stories; };
// The five chapters with what waits, before anybody has gone.
const Told& AllFive() {
    static const Told told = [] {
        Told t;
        for (const char* chapter : {"1", "2", "3", "4", "5"}) {
            const JsonValue file = Parse(ReadData(std::string("narrative/chapter") + chapter + ".json"));
            Good(LoadLines(file, t.lines)); Good(LoadChapterStory(file, t.stories));
        }
        if (const std::string lines = Block(Pending(), "```json\n"); !lines.empty()) Good(LoadLines(Parse("{\"lines\": [" + lines + "]}"), t.lines));
        if (t.stories.back().gone.empty()) {
            const std::string gone = Block(Pending(), "```\n\"gone\": ");
            CHECK(!gone.empty());
            std::vector<ChapterStory> one;
            Good(LoadChapterStory(Parse("{\"story\": {\"chapter\": \"ch5\", \"setOut\": \"a\", \"setOutAgain\": \"b\", \"gone\": " + gone + "}}"), one));
            t.stories.back().gone = one.at(0).gone;
        }
        return t;
    }();
    return told;
}
const std::vector<std::string>& TheGone() { return AllFive().stories.back().gone.at(0).second; }
bool Among(const std::vector<std::string>& all, const std::string& one) { return std::find(all.begin(), all.end(), one) != all.end(); }

// Somebody who has seen all there is to see: every flag that a line can set or ask for, so that nothing but the list keeps a talk back.
Profile Everything(const std::vector<LineDef>& lines, bool ended) {
    Profile p = Taisho();
    for (const LineDef& line : lines) for (const auto* flags : {&line.needsFlags, &line.setsFlags}) for (const std::string& flag : *flags) if (flag.rfind("fact_", 0) != 0 && flag != "flag_game_ended") p.SetFlag(flag);
    p.deaths = 40;
    if (ended) for (const char* flag : {"flag_boat_left", "flag_game_ended"}) p.SetFlag(flag);
    return p;
}
// He sits at the ferry until nothing new is said there. Returns who has spoken, talk by talk.
std::vector<std::vector<std::string>> Evenings(const std::vector<LineDef>& lines, Profile p, const char* scene = "hub") {
    std::vector<std::vector<std::string>> all;
    for (int i = 0; i < 2000; ++i) {
        const auto shown = SelectScene(lines, p, p.lastRun, scene);
        if (shown.empty() || (shown[0]->repeatable && Among(p.seenLines, shown[0]->id))) break;
        std::vector<std::string>& who = all.emplace_back();
        for (const LineDef* line : shown) who.push_back(line->speaker);
        MarkSeen(shown, p);
    }
    return all;
}
int With(const std::vector<std::vector<std::string>>& talks, const std::vector<std::string>& who) { int n = 0; for (const auto& talk : talks) n += std::any_of(talk.begin(), talk.end(), [&](const std::string& one) { return Among(who, one); }); return n; }

void NobodyIsLeftAtTheFerry() {
    const Told& told = AllFive();
    std::vector<LineDef> lines = told.lines;
    LeaveOutTheGone(lines, told.stories);
    CHECK(told.stories.back().gone.size() == 1 && told.stories.back().gone[0].first == "flag_boat_left" && TheGone().size() >= 9);
    int without = 0, with = 0, before = 0, living = 0;
    for (const char* chapter : {"ch1", "ch2", "ch3", "ch4", "ch5"}) {
        // Each chapter again after the end, and all that nobody has ever listened to.
        Profile after = Everything(told.lines, true), now = Everything(told.lines, false);
        after.lastRun.chapterId = now.lastRun.chapterId = chapter;
        const auto old = Evenings(told.lines, after), kept = Evenings(lines, after);
        without += With(old, TheGone()); with += With(kept, TheGone());
        living += static_cast<int>(kept.size()) - With(kept, TheGone());
        CHECK(!kept.empty() && With(kept, {"搬来的孩子", "阿铃"}) > 0);
        CHECK(static_cast<int>(old.size()) - With(old, TheGone()) == static_cast<int>(kept.size()));      // of the living, nobody has lost a talk
        // As long as the game goes on nothing is different.
        CHECK(Evenings(told.lines, now) == Evenings(lines, now));
        before += With(Evenings(lines, now), TheGone());
    }
    std::printf("  after the end: %d talks with somebody who has gone if nobody asks, %d with the list, %d of the living; before it %d\n", without, with, living, before);
    CHECK(without > 50 && with == 0 && before > 100);
    // The rooms of an old chapter are as they were, and so is the way he sets out.
    std::set<std::string> scenes;
    for (std::size_t i = 0; i < lines.size(); ++i) { scenes.insert(lines[i].scene); if (lines[i].scene != "hub") CHECK(lines[i].blocksFlags == told.lines[i].blocksFlags); }
    CHECK(scenes.count("room") && scenes.count("intro"));
    CHECK(With(Evenings(lines, [&] { Profile p = Everything(told.lines, true); p.lastRun = {}; p.lastRun.chapterId = "ch1"; return p; }(), "intro"), {"寂舟", "与市", "嘉平", "豁牙", "搬来的孩子"}) > 0);
    // The figures: nobody has gone before, all of them after. "孩子" is the place of the two who are dead, and what either of them may say there.
    const Profile now = Everything(told.lines, false), after = Everything(told.lines, true);
    for (const std::string& who : TheGone()) CHECK(!IsGone(told.stories, now, who) && IsGone(told.stories, after, who));
    for (const char* who : {"左吉", "阿铃", "搬来的孩子", ""}) CHECK(!IsGone(told.stories, after, who));
    // Twice is once.
    std::vector<LineDef> again = lines;
    LeaveOutTheGone(again, told.stories);
    for (std::size_t i = 0; i < lines.size(); ++i) CHECK(again[i].blocksFlags == lines[i].blocksFlags);
}

// Two children, one of them dead, and the ferry has a place for "孩子" since chapter 1: whoever sits there has the body of the dead one (bodies/chapter1.json). STORY.md section 10 wants nobody
// there after the end, and the living child on the step of the temple. So he is asked for under his whole name, and the old place stays empty whichever chapter is told again.
void TwoChildren() {
    const Told& told = AllFive();
    std::vector<LineDef> lines = told.lines;
    LeaveOutTheGone(lines, told.stories);
    const std::string kOld = "孩子", kNew = "搬来的孩子";
    const auto place = [](const std::vector<TalkHolder>& all, const std::string& who) { for (const TalkHolder& h : all) if (h.who == who) return h.lines; return std::vector<LineDef>{}; };
    for (const std::vector<std::string>& known : {std::vector<std::string>{kOld, kNew}, std::vector<std::string>{kNew, kOld}}) {
        const std::vector<TalkHolder> holders = GroupByHolder(lines, "hub", "左吉", known);
        const std::vector<LineDef> old = place(holders, kOld), own = place(holders, kNew);
        CHECK(!old.empty() && !own.empty());
        for (const LineDef& line : old) CHECK(line.speaker != kNew);
        for (const LineDef& line : own) CHECK(line.speaker == kNew || line.speaker == "左吉" || line.speaker == "阿铃");
        int lost = 0;
        for (const bool named : {false, true}) for (const char* chapter : {"ch1", "ch2", "ch3", "ch4", "ch5"}) for (const bool won : {false, true}) {
            // He has told every chapter, one of the two children has sat with him, and the last thing that he told is this one.
            Profile p = Taisho();
            for (const char* flag : {"flag_met_child", "flag_ch1_retelling", "flag_ch2_retelling", "flag_ch3_retelling", "flag_ch4_retelling"}) p.SetFlag(flag);
            if (named) p.SetFlag("flag_ch1_child_named");
            p.deaths = 9; p.lastRun.chapterId = chapter; p.lastRun.victory = won; p.lastRun.depth = 5;
            CHECK(Evenings(own, p).empty() && SelectScene(own, p, p.lastRun, "hub").empty());                                    // before the end nobody has moved in
            const int before = static_cast<int>(Evenings(old, p).size());
            for (const char* flag : {"flag_ch5_cleared", "flag_ch5_retelling", "flag_boat_left", "flag_game_ended"}) p.SetFlag(flag);
            CHECK(IsGone(told.stories, p, kOld) && !IsGone(told.stories, p, kNew));
            CHECK(SelectScene(old, p, p.lastRun, "hub").empty() && Evenings(old, p).empty());
            const auto his = Evenings(own, p);
            CHECK(his.size() >= 3 && With(his, {kNew}) == static_cast<int>(his.size()));
            lost += before > 0;
        }
        CHECK(lost > 5);                                                          // before the end somebody did speak there, so the emptiness is the work of the list
    }
}

// The ending as it is played: on the bank they stand and speak and go on board; from the moment at which the boat has left nobody of them is there any more, not even while the two at home
// and then on the bank are still to be seen, and after a save in between as well.
void TheBoatHasLeft() {
    const Told& told = AllFive();
    std::vector<LineDef> lines = told.lines;
    LeaveOutTheGone(lines, told.stories);
    Profile p = Everything(told.lines, false);
    p.lastRun.chapterId = "ch5"; p.lastRun.victory = true; p.ending = EndingStep::Names;
    for (const EndingStep step : {EndingStep::Names, EndingStep::Stroke, EndingStep::River, EndingStep::Home, EndingStep::Ship}) {
        const bool left = step == EndingStep::Home || step == EndingStep::Ship;
        Profile back;
        CHECK(LoadProfile(SaveProfile(p), back).ok && back.ending == step && back.HasFlag("flag_boat_left") == left);
        for (const std::string& who : TheGone()) CHECK(IsGone(told.stories, back, who) == left);
        CHECK(!IsGone(told.stories, back, "搬来的孩子") && (With(Evenings(lines, back), TheGone()) == 0) == left);
        p = back;
        CHECK(RunDirector(Five().content, p).EndingDone(step));
    }
    CHECK(p.HasFlag("flag_boat_left") && p.HasFlag("flag_game_ended") && With(Evenings(lines, p), TheGone()) == 0);
}

LineDef Says(const char* id, const char* speaker, int priority, const char* next = "", const char* scene = "hub") { LineDef l; l.id = id; l.speaker = speaker; l.text = "……"; l.scene = scene; l.priority = priority; l.next = next; return l; }

void FirstWhoThenWhom() {
    std::vector<ChapterStory> stories(2);
    stories[0].chapter = "ch1"; stories[1].chapter = "ch2";
    stories[1].gone = {{"flag_over", {"新来的孩子", "寂舟"}}, {"flag_other", {"与市"}}};
    // The two children share a place, and the dead one has the more urgent words.
    std::vector<LineDef> lines{Says("dead", "新来的孩子", 90), Says("alive", "搬来的孩子", 10), Says("late_1", "左吉", 80, "late_2"), Says("late_2", "左吉", 0, "late_3"), Says("late_3", "寂舟", 0), Says("both_1", "阿铃", 70, "both_3"), Says("both_2", "与市", 60, "both_3"), Says("both_3", "左吉", 0),
        Says("elsewhere", "寂舟", 99, "", "room"), Says("aside", "寂舟", 99, "", "intro")};
    LeaveOutTheGone(lines, stories);
    Profile p;
    const auto next = [&](const char* scene = "hub") { const auto shown = SelectScene(lines, p, {}, scene); return shown.empty() ? std::string() : shown[0]->id; };
    const auto holder = [&](const std::string& who) { for (const TalkHolder& h : GroupByHolder(lines, "hub", "左吉", {"孩子"})) if (h.who == who) { const auto shown = SelectScene(h.lines, p, {}, "hub"); return shown.empty() ? std::string("-") : shown[0]->id; } return std::string("nobody"); };
    CHECK(next() == "dead" && holder("孩子") == "dead" && holder("寂舟") == "late_1" && holder("与市") == "both_2");
    p.SetFlag("flag_over");
    CHECK(holder("孩子") == "alive" && holder("寂舟") == "-" && next() == "both_1");              // he would have opened his mouth with the last line only: that talk is gone as well
    CHECK(next("room") == "elsewhere" && next("intro") == "aside");
    p.seenLines = {"both_1", "both_3"};
    CHECK(next() == "both_2");                                                                         // each flag has its own people
    p.SetFlag("flag_other");
    CHECK(next() == "alive" && holder("阿铃") == "-");
    // What two talks share does not close the talk of the living.
    p = {}; p.SetFlag("flag_over"); p.SetFlag("flag_other");
    const auto shown = SelectScene(lines, p, {}, "hub");
    CHECK(shown.size() == 2 && shown[0]->id == "both_1" && shown[1]->id == "both_3");
    // A talk with a condition of its own, and one in which two people speak who go at different times: whichever goes first takes it along.
    std::vector<LineDef> more{Says("own", "寂舟", 50), Says("two_1", "与市", 40, "two_2"), Says("two_2", "寂舟", 0)};
    more[0].blocksFlags = {"flag_ch1_cleared"};
    LeaveOutTheGone(more, stories);
    for (const char* flag : {"flag_over", "flag_other", ""}) {
        Profile one; if (*flag) one.SetFlag(flag);
        const auto first = SelectScene(more, one, {}, "hub");
        CHECK(std::string_view(flag) == "flag_over" ? first.empty() : first.size() == 1 && first[0]->id == "own");
        MarkSeen(first, one);
        CHECK(SelectScene(more, one, {}, "hub").size() == (*flag ? 0u : 2u));
    }
    // The longest name that fits is his place, in whatever order they are told; one that nobody has takes nothing away.
    for (const auto& known : {std::vector<std::string>{"孩子", "搬来的孩子", ""}, std::vector<std::string>{"", "搬来的孩子", "孩子"}, std::vector<std::string>{"孩子", "来的孩子", "搬来的孩子", "刚搬来的孩子"}}) {
        std::vector<std::string> who;
        for (const TalkHolder& h : GroupByHolder({Says("dead", "垒石头的孩子", 1), Says("alive", "搬来的孩子", 1)}, "hub", "左吉", known)) who.push_back(h.who);
        CHECK(who == (std::vector<std::string>{"孩子", "搬来的孩子"}));
    }
    CHECK(IsGone(stories, p, "寂舟") && IsGone(stories, p, "与市") && !IsGone(stories, p, "孩子") && !IsGone({}, p, "寂舟"));
}

void WrongLists() {
    const auto reads = [](const std::string& gone) { std::vector<ChapterStory> out; const bool ok = LoadChapterStory(Parse("{\"story\": {\"chapter\": \"ch9\", \"setOut\": \"a\", \"setOutAgain\": \"b\", \"gone\": " + gone + "}}"), out).ok; CHECK(ok == !out.empty()); return ok; };
    CHECK(reads(R"({"flag_a": ["寂舟"]})") && reads(R"({"flag_a": ["寂舟", "与市"], "flag_b": ["嘉平"]})"));
    for (const char* wrong : {"{}", "[]", "\"flag_a\"", R"({"flag_a": []})", R"({"flag_a": "寂舟"})", R"({"flag_a": [""]})", R"({"flag_a": [1]})", R"({"game_ended": ["寂舟"]})", R"({"flag_a": ["寂舟"], "fact_b": ["与市"]})"}) CHECK(!reads(wrong));
}

// What he calls out, word by word: in full the first time, then the last word of it. And his men, when the player calls them by name.
void HisVoice() {
    const std::vector<LineDef>& lines = AllFive().lines;
    Profile p = Taisho();
    p.lastRun = {}; p.run.active = true; p.run.chapterId = "ch5"; p.run.roomId = "room_ch5_tenshu"; p.run.depth = 10;
    const auto says = [&](const char* scene, OrderKind order) {
        const auto shown = SelectScene(lines, p, p.lastRun, scene, OrderTalk{order, {}});
        MarkSeen(shown, p);
        std::string all;
        for (const LineDef* line : shown) all += line->speaker + ":" + line->text;
        return all;
    };
    CHECK(says("boss_orders", OrderKind::Charge) == "严景:前列，上。" && says("boss_orders", OrderKind::Volley) == "严景:前列，放。" && says("boss_orders", OrderKind::Shield) == "严景:次列，挡。");
    for (int again = 0; again < 3; ++again) CHECK(says("boss_orders", OrderKind::Volley) == "严景:放。" && says("boss_orders", OrderKind::Shield) == "严景:挡。" && says("boss_orders", OrderKind::Charge) == "严景:上。");
    CHECK(says("boss_orders", OrderKind::None).empty() && SelectScene(lines, p, p.lastRun, "boss_orders").empty());
    CHECK(says("boss_listens", OrderKind::None) == "左吉:又四郎！" && says("boss_listens", OrderKind::None) == "左吉:仁助！" && says("boss_listens", OrderKind::None) == "左吉:又四郎！");
    // Whatever he has ordered, and nobody has done.
    CHECK(says("boss_listens", OrderKind::Shield) == "左吉:仁助！严景:……别回头。" && says("boss_listens", OrderKind::Volley) == "左吉:又四郎！严景:……别回头。" && says("boss_listens", OrderKind::Charge) == "左吉:仁助！严景:……别回头。");
    CHECK(says("boss_listens", OrderKind::None) == "左吉:又四郎！");
}
void WhereAnOrderMayStand() {
    const auto loads = [](const char* scene, const char* more) { std::vector<LineDef> out; return LoadLines(Parse(std::string("{\"lines\": [{\"id\": \"line_a\", \"speaker\": \"严景\", \"text\": \"放。\", \"scene\": \"") + scene + "\"" + more + "}]}"), out).ok; };
    for (const char* scene : {"boss_orders", "boss_listens", "order_given", "order_wasted"}) CHECK(loads(scene, "") && loads(scene, R"(, "order": "volley")") && loads(scene, R"(, "order": "charge")") && loads(scene, R"(, "order": "shield")"));
    CHECK(loads("boss_listens", R"(, "order": "any")"));
    for (const char* scene : {"boss_orders", "order_given", "order_wasted", "hub"}) CHECK(!loads(scene, R"(, "order": "any")"));
    for (const char* scene : {"boss_reads", "boss_asks", "boss_phase", "boss_intro", "hub", "room"}) CHECK(loads(scene, "") && !loads(scene, R"(, "order": "volley")"));
    CHECK(!loads("boss_orders", R"(, "order": "none")") && !loads("boss_order", ""));
    for (const char* scene : {"boss_orders", "boss_listens"}) CHECK(!loads(scene, R"(, "write": "write_a")"));         // the fight goes on
}

}  // namespace

int main() {
    NobodyIsLeftAtTheFerry();
    TwoChildren();
    TheBoatHasLeft();
    FirstWhoThenWhom();
    WrongLists();
    HisVoice();
    WhereAnOrderMayStand();
    return Report("ch5_story");
}
