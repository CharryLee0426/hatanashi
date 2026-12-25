// The names and the words of chapter 5, ARCHITECTURE.md 14.1 and 14.2, that belong to no fight: the scenes of the orders and of the ending with their conditions, what the loaders refuse,
// and that nothing of all this is there for somebody who plays chapters 1 to 4.
#include "../../Source/HataCore/Private/CombatShared.h"
#include "Chapter5.h"
using namespace shipped;

namespace {

using Talk = OrderTalk;
std::vector<LineDef> Lines(const std::string& lines) { std::vector<LineDef> out; Good(LoadLines(Parse(R"({"version":1,"lines":[)" + lines + "]}"), out)); return out; }
std::string Refused(const std::string& line) { std::vector<LineDef> out; const Result r = LoadLines(Parse(R"({"version":1,"lines":[)" + line + "]}"), out); return r.ok ? std::string() : r.error; }
std::string First(const std::vector<LineDef>& lines, const Profile& p, std::string_view scene, const Talk& talk) { const auto shown = SelectScene(lines, p, p.lastRun, scene, talk); return shown.empty() ? std::string() : shown[0]->id; }
bool Contains(const std::string& text, const std::string& word) { const bool good = text.find(word) != std::string::npos; if (!good) std::printf("  wanted '%s', got '%s'\n", word.c_str(), text.c_str()); return good; }

void WhoIsCalled() {
    const std::string s = R"("speaker":"左吉","text":"来！","scene":)";
    const std::vector<LineDef> lines = Lines(R"({"id":"line_ch5_a",)" + s + R"("order_given","order":"volley","priority":9,"repeatable":true},{"id":"line_ch5_b",)" + s + R"("order_given","man":"ally_kogo","priority":8,"repeatable":true},{"id":"line_ch5_c",)" + s
        + R"("order_given","priority":1,"repeatable":true},{"id":"line_ch5_d",)" + s + R"("order_answer","man":"ally_yahei","repeatable":true},{"id":"line_ch5_e",)" + s + R"("hub","man":"ally_yahei","minFalls":2,"maxFalls":3})");
    Profile p = Taisho();
    CHECK(First(lines, p, "order_given", {OrderKind::Volley, {"ally_yahei", "ally_kogo"}}) == "line_ch5_a" && First(lines, p, "order_given", {OrderKind::Charge, {"ally_yahei", "ally_kogo"}}) == "line_ch5_b" && First(lines, p, "order_given", {OrderKind::Charge, {"ally_yahei"}}) == "line_ch5_c");
    CHECK(First(lines, p, "order_answer", {OrderKind::Shield, {"ally_yahei"}}) == "line_ch5_d" && First(lines, p, "order_answer", {OrderKind::Shield, {"ally_kogo"}}).empty());
    // Whoever asks without saying which order it was gets only those lines that fit every one of them.
    const auto plain = SelectScene(lines, p, p.lastRun, "order_given"); CHECK(!plain.empty() && plain[0]->id == "line_ch5_c");
    // Outside of an order it is the falls that count, over all runs.
    for (const auto& [falls, said] : {std::pair{0, false}, std::pair{1, false}, std::pair{2, true}, std::pair{3, true}, std::pair{4, false}}) { p.falls = {{"ally_kogo", 3}, {"ally_yahei", falls}}; CHECK(SelectScene(lines, p, p.lastRun, "hub").empty() != said); }
    // During a fight nobody waits for a key, so nobody can write in it. In the ending somebody does.
    const auto write = [](const std::string& scene, const char* more = "") { return Refused(R"({"id":"line_ch5_a","speaker":"左吉","text":"来！","write":"write_ch3_kuzunoha_sakichi","scene":")" + scene + "\"" + more + "}"); };
    for (const char* scene : {"order_given", "order_wasted", "order_none", "order_fallen", "boss_reads", "boss_asks"}) CHECK(Contains(write(scene), "nobody can write"));
    CHECK(Contains(write("order_answer", R"(,"man":"ally_kogo")"), "nobody can write"));
    for (const char* scene : {"ending_names", "ending_stroke", "ending_river", "ending_home", "ending_ship"}) CHECK(write(scene).empty());
}

void WhatIsRefused() {
    const std::string s = R"({"id":"line_ch5_a","speaker":"左吉","text":"来！","scene":)";
    CHECK(Contains(Refused(s + R"("order_given","order":"retreat"})"), "order") && Contains(Refused(s + R"("hub","order":"volley"})"), "outside the order_ scenes") && Contains(Refused(s + R"("order_given","man":"enemy_monk"})"), "man"));
    CHECK(Contains(Refused(s + R"("order_answer"})"), "it needs man") && Contains(Refused(s + R"("hub","minFalls":1})"), "need man") && Contains(Refused(s + R"("hub","maxFalls":1})"), "need man"));
    CHECK(Contains(Refused(s + R"("hub","man":"ally_kogo","minFalls":3,"maxFalls":2})"), "above") && Contains(Refused(s + R"("hub","man":"ally_kogo","minFalls":0})"), "minFalls") && Contains(Refused(s + R"("ending_dinner"})"), "scene"));
    CHECK(Refused(s + R"("ending_ship"})").empty() && Refused(s + R"("order_fallen","man":"ally_kogo","maxFalls":1})").empty());
}

// Every scene has at least one line in the placeholders, so whoever builds the engine side finds something to play, and each of the steps of the ending ends.
void EveryScenePlays() {
    Profile p = Taisho(); p.SetFlag("flag_ch3_mound_son"); p.falls = {{"ally_toothless", 1}}; const Talk talk{OrderKind::Volley, {"ally_toothless"}}; RunSummary now; now.chapterId = "ch5";          // the engine says so of the run that is on
    for (const char* scene : {"order_given", "order_answer", "order_wasted", "order_none", "order_fallen"}) CHECK(!SelectScene(Five().lines, p, now, scene, talk).empty());
    for (const char* scene : {"boss_intro", "boss_reads", "boss_asks", "ending_names", "ending_stroke", "ending_home", "ending_ship"}) CHECK(!SelectScene(Five().lines, p, now, scene).empty());
    CHECK(SelectScene(Five().lines, p, now, "ending_river").empty()); p.SetFlag("flag_name_whole"); CHECK(!SelectScene(Five().lines, p, now, "ending_river").empty());
    for (int phase = 1; phase <= 4; ++phase) CHECK(!SelectScene(Five().lines, p, now, "boss_phase", phase).empty());
    CHECK(Five().stories.size() == 1);
}

// Nobody of chapters 1 to 4 has any of it: no order, no reading, no list, no spear that is caught, no attendant, and the save of a hatamoto does not know that there is more.
void NothingBefore() {
    for (const char* id : {"ch1", "ch2", "ch3", "ch4"}) for (const Rank rank : {Rank::Peasant, Rank::Ashigaru, Rank::Samurai, Rank::Hatamoto, Rank::Taisho}) { const FighterDef hero = HeroIn(Five().content, id, rank); CHECK(!hero.canOrder); }
    for (const EnemyDef& enemy : Data().enemies) for (const MoveDef& move : enemy.fighter.moves) CHECK(move.muster.lies == 0 && move.caughtBy.empty());
    CHECK(combat_detail::FindMove(Enemy4("enemy_monk").fighter, "move_monk_muster") < 0 && combat_detail::FindMove(Monk5().fighter, "move_monk_muster") >= 0 && LaterFor(Five().content, Five().later, "enemy_monk", "ch3") == nullptr);
    for (const char* id : {"move_player_order_volley", "move_player_order_charge", "move_player_order_shield"}) { const int at = combat_detail::FindMove(HeroIn(Five().content, "ch5", Rank::Taisho), id); CHECK(at >= 0 && HeroIn(Five().content, "ch5", Rank::Taisho).moves[static_cast<std::size_t>(at)].damage == 0); }
    // Without its file the game is the game of four chapters, and Higaki's victor has nowhere to go but back.
    Profile p = Taisho(); CHECK(ChapterInProgress(Four().content, p).empty() && ChapterInProgress(Five().content, p) == "ch5"); RunDirector d(Four().content, p); CHECK(!d.Begin("ch5", 1).ok && d.Begin("ch4", 1).ok);
}

}  // namespace

int main() {
    WhoIsCalled();
    WhatIsRefused();
    EveryScenePlays();
    NothingBefore();
    return Report("ch5_interfaces");
}
