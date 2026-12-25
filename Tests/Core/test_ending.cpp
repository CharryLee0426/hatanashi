// The end of the game and its record, DESIGN.md 1.6 and 5.6, ARCHITECTURE.md 14.2. Whoever has beaten the last man stands before five steps, each of which waits in the save until it has
// been played to its end. The record of the first clear, over all five chapters, is closed once, by the last of them, and nothing that comes afterwards changes a figure of it.
#include "Chapter5.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
using namespace shipped;

namespace {

const RunContent& All() { return Five().content; }
constexpr EndingStep kAll[] = {EndingStep::Names, EndingStep::Stroke, EndingStep::River, EndingStep::Home, EndingStep::Ship};
const Profile::ChapterTime& TimeOf(const Profile& p, std::string_view id) { for (const auto& t : p.times) if (t.id == id) return t; std::printf("  no time of %.*s\n", static_cast<int>(id.size()), id.data()); std::abort(); }
bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
Profile Again(const Profile& p) { Profile back; const Result r = LoadProfile(SaveProfile(p), back); CHECK(r.ok && SaveProfile(back) == SaveProfile(p)); return back; }

// Stands before the boss of this chapter and beats him, or not. The rooms before are another test's.
void ToTheBoss(RunDirector& d, Profile& p, std::size_t chapter) {
    const ChapterDef& c = All().chapters[chapter]; p.run.beats.clear(); p.run.depth = c.roomsBeforeBoss; p.run.roomId = c.rooms[0].id;
    const std::vector<RoomChoice> doors = d.Doors(); const auto boss = std::find_if(doors.begin(), doors.end(), [](const RoomChoice& door) { return door.kind == RoomKind::Boss; }); CHECK(boss != doors.end() && d.Enter(boss->roomId).ok);
}
void Win(RunDirector& d, Profile& p, std::size_t chapter, std::uint64_t seed) { CHECK(d.Begin(All().chapters[chapter].id, seed).ok); ToTheBoss(d, p, chapter); CHECK(d.DefeatBoss().victory); }

// The save with one word of it changed, and the documented checksum over it: what the loader says to that, or nothing if it takes it.
std::string Forged(std::string save, const std::string& from, const std::string& to) {
    save.resize(save.rfind(",\"checksum\"")); const std::size_t at = save.rfind(from); CHECK(at != std::string::npos); if (at == std::string::npos) return "not there"; save.replace(at, from.size(), to);
    std::uint64_t hash = 14695981039346656037ull; for (const char c : save) { hash ^= static_cast<unsigned char>(c); hash *= 1099511628211ull; }
    char hex[17]; std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(hash));
    Profile out; const Result r = LoadProfile(save + ",\"checksum\":\"" + hex + "\"}", out); return r.ok ? std::string() : r.error;
}

// ---- The steps -----------------------------------------------------------------------------------------------------------------------------------

void FiveSteps() {
    Profile p = Taisho(); auto d = std::make_unique<RunDirector>(All(), p);
    CHECK(!EndingOpen(p) && EndingScene(p.ending).empty() && EndingRoom(All(), p).empty() && !d->EndingDone(EndingStep::Names) && !d->EndingDone(EndingStep::None) && p.ending == EndingStep::None);
    Win(*d, p, 4, 3);
    // No promotion, the flag of the chapter, and the ending instead of the record.
    CHECK(p.rank == Rank::Taisho && p.HasFlag("flag_ch5_cleared") && p.lastRun.victory && p.lastRun.chapterId == "ch5" && !p.run.active && p.ending == EndingStep::Names && !TimeOf(p, "ch5").cleared);
    CHECK(!p.HasFlag("flag_name_whole") && !p.HasFlag("flag_game_ended"));
    const std::pair<const char*, const char*> where[] = {{"ending_names", "room_ch5_tenshu"}, {"ending_stroke", "room_ch5_tenshu"}, {"ending_river", ""}, {"ending_home", "room_ch5_home"}, {"ending_ship", ""}};
    for (std::size_t i = 0; i < 5; ++i) {
        // He leaves the game in the middle of it, twice, and finds the same step at the same place with the same words.
        for (int times = 0; times < 2; ++times) { p = Again(p); d = std::make_unique<RunDirector>(All(), p); }
        CHECK(p.ending == kAll[i] && EndingOpen(p) && EndingScene(p.ending) == where[i].first && EndingRoom(All(), p) == where[i].second);
        CHECK(!SelectScene(Five().lines, p, p.lastRun, EndingScene(p.ending)).empty());
        // Meanwhile no chapter begins, whichever he asks for: the river is not left before the end.
        for (const ChapterDef& chapter : All().chapters) { const Result r = d->Begin(chapter.id, 1); CHECK(!r.ok && r.error.find("ending") != std::string::npos && !p.run.active); }
        // Only the open step ends, and it ends once.
        for (const EndingStep other : kAll) if (other != kAll[i]) CHECK(!d->EndingDone(other) && p.ending == kAll[i]);
        CHECK(!TimeOf(p, "ch5").cleared && !p.HasFlag("flag_game_ended") && ChapterInProgress(All(), p) == "ch5" && !FirstClear(All(), p).complete && !FirstClear(All(), p).ended);
        CHECK(p.HasFlag("flag_name_whole") == (i > 1));
        CHECK(d->EndingDone(kAll[i]) && !d->EndingDone(kAll[i]));
        CHECK(p.HasFlag("flag_name_whole") == (i >= 1));
    }
    CHECK(p.ending == EndingStep::Told && !EndingOpen(p) && p.HasFlag("flag_game_ended") && TimeOf(p, "ch5").cleared && EndingScene(p.ending).empty() && EndingRoom(All(), p).empty() && ChapterInProgress(All(), p).empty());
    p = Again(p); d = std::make_unique<RunDirector>(All(), p); CHECK(p.ending == EndingStep::Told);
    for (const EndingStep step : kAll) CHECK(!d->EndingDone(step));
    // Afterwards he stands at the ferry and tells any of the five again, the last one too, and its end is not played a second time.
    for (std::size_t i = 0; i < 5; ++i) { CHECK(ChapterOpen(All(), p, All().chapters[i].id)); if (i) Win(*d, p, i, 10 + i); else { CHECK(d->Begin("ch1", 4).ok); d->Die("enemy_swarmer"); } CHECK(p.ending == EndingStep::Told && p.rank == Rank::Taisho && !EndingOpen(p)); }
    CHECK(Forged(SaveProfile(p), "\"told\"", "\"told\"").empty() && Forged(SaveProfile(p), "\"told\"", "\"tolt\"").find("ending") != std::string::npos && Forged(SaveProfile(p), "\"told\"", "7").find("ending") != std::string::npos);
}

// The other chapters end as they always did: promotion, record, and no ending.
void OnlyTheLastChapter() {
    for (std::size_t i = 1; i < 4; ++i) {
        Profile p = Taisho(); for (auto& t : p.times) if (t.id == All().chapters[i].id) t.cleared = false; std::erase(p.flags, "flag_" + All().chapters[i].id + "_cleared");
        RunDirector d(All(), p); Win(d, p, i, 2); CHECK(p.ending == EndingStep::None && TimeOf(p, All().chapters[i].id).cleared);
    }
    // While the end is open he counts as beaten: whole again for whoever tells it, and the run that was won is no failure.
    Profile p = Taisho(); RunDirector d(All(), p); CHECK(d.Begin("ch5", 1).ok); d.Die("boss_genkei"); CHECK(d.Begin("ch5", 2).ok); d.Die("boss_genkei"); p.bossPhasesPassed = {{"ch5", 3}};
    CHECK(BossFor(p, Five().genkei, "ch5").fighter.maxHealth < 960 && ChapterFails(p, "ch5") == 2);
    Win(d, p, 4, 3); CHECK(ChapterFails(p, "ch5") == 2 && TimeOf(p, "ch5").attempts == 3 && BossFor(p, Five().genkei, "ch5").fighter.maxHealth == 960);
    for (const EndingStep step : kAll) CHECK(d.EndingDone(step));
    CHECK(ChapterFails(p, "ch5") == 2 && HelpingHand(All(), p, "ch5") == 0);
}

// ---- The record ------------------------------------------------------------------------------------------------------------------------------------

// Somebody plays the whole game by the clock of the engine: a step of a sixtieth, a key now and then. What he should have is counted beside it, by hand.
struct Player {
    Profile p; std::map<std::string, double> played, hidden, idle; std::map<std::string, int> tries, fails; std::unique_ptr<RunDirector> d;
    Player() { p = Profile{}; d = std::make_unique<RunDirector>(All(), p); }
    std::string At() const { return p.run.active ? p.run.chapterId : ChapterInProgress(All(), p); }
    void Play(double seconds, bool inHidden = false) { const std::string at = At(); for (double done = 0; done < seconds - 1e-9; done += 0.5) PlayClock().Tick(p, at, 0.5, true, inHidden); if (!at.empty() && !Closed(at)) (inHidden ? hidden : played)[at] += seconds; }
    void Away(double seconds) { const std::string at = At(); for (double done = 0; done < seconds - 1e-9; done += 0.5) PlayClock().Tick(p, at, 0.5, false, false); PlayClock().Tick(p, at, 0.0, true, false); if (!at.empty() && !Closed(at)) idle[at] += seconds; }      // longer than a minute
    void Sit(double seconds) { const std::string at = At(); for (double done = 0; done < seconds - 1e-9; done += 0.5) PlayClock().Tick(p, at, 0.5, false, false); if (!at.empty() && !Closed(at)) played[at] += seconds; }                                        // shorter: he reads or listens
    bool Closed(const std::string& id) const { for (const auto& t : p.times) if (t.id == id) return t.cleared; return false; }
    void Reload() { p = Again(p); d = std::make_unique<RunDirector>(All(), p); }
    void Try(std::size_t chapter, bool win) {
        const std::string id = All().chapters[chapter].id; if (!Closed(id)) { ++tries[id]; fails[id] += !win; }
        CHECK(d->Begin(id, static_cast<std::uint64_t>(tries[id]) * 7 + chapter).ok); Play(30 + static_cast<double>(chapter)); Reload(); ToTheBoss(*d, p, chapter); Play(12);
        if (win) CHECK(d->DefeatBoss().victory); else d->Die(All().chapters[chapter].bossId);
    }
    void Check(const char* when) {
        const ClearRecord r = FirstClear(All(), p); double sum = 0; int lost = 0; CHECK(r.chapters.size() == 5);
        for (const ClearRecord::Chapter& c : r.chapters) {
            const bool good = Near(c.seconds, played[c.id]) && Near(c.hiddenSeconds, hidden[c.id]) && Near(c.idleSeconds, idle[c.id]) && c.attempts == tries[c.id] && c.fails == fails[c.id]; CHECK(good); sum += played[c.id]; lost += fails[c.id];
            if (!good) std::printf("  %s, %s: %.1f played (%.1f), %.1f hidden (%.1f), %.1f away (%.1f), %d tries (%d), %d failures (%d)\n", when, c.id.c_str(), c.seconds, played[c.id], c.hiddenSeconds, hidden[c.id], c.idleSeconds, idle[c.id], c.attempts, tries[c.id], c.fails, fails[c.id]);
        }
        CHECK(Near(r.seconds, sum) && r.fails == lost);
    }
};

// Tools/QA/read_record.py reads the same out of the save as FirstClear does: Tests/Data/record has two saves and what it has to say to them. `test_ending <folder>` writes them anew.
std::filesystem::path kNew;
void SameAsTheFile(const std::string& name, const Profile& p) {
    if (!kNew.empty()) { std::ofstream(kNew / (name + ".json"), std::ios::binary) << SaveProfile(p); std::ofstream(kNew / (name + ".record"), std::ios::binary) << RecordText(FirstClear(All(), p)) << "\n"; return; }
    const std::filesystem::path folder = std::filesystem::path(HATA_TEST_DATA_DIR) / "record";
    const auto read = [&](const std::string& file) { std::ifstream in(folder / file, std::ios::binary); std::stringstream all; all << in.rdbuf(); return all.str(); };
    Profile kept; const Result r = LoadProfile(read(name + ".json"), kept); CHECK(r.ok); if (!r.ok) std::printf("  %s: %s\n", name.c_str(), r.error.c_str());
    CHECK(!read(name + ".record").empty() && RecordText(FirstClear(All(), kept)) + "\n" == read(name + ".record"));
}

void TheWholeGame() {
    Player one;
    for (std::size_t chapter = 0; chapter < 5; ++chapter) {
        const std::string id = All().chapters[chapter].id;
        one.Play(10); one.Check("at the ferry");                                               // the hub counts for the chapter that is to come
        CHECK(one.At() == id);
        one.Try(chapter, false); one.Play(5); one.Away(200); one.Play(1);                       // he fails, and goes to make tea
        CHECK(one.d->Begin(id, 99).ok); ++one.tries[id]; ++one.fails[id]; one.Play(20); one.Play(40, true); one.Reload(); one.d->Die("enemy_swarmer");           // down a hidden way and dead
        if (chapter > 0) { one.Try(chapter - 1, true); one.Play(3); }                           // the chapter before, told again: neither of the two gets any of it but the ferry
        one.Try(chapter, true); one.Check("a chapter is won");
        CHECK(!FirstClear(All(), one.p).complete);
        if (chapter < 4) CHECK(one.Closed(id));
    }
    // The ending is play. Every step takes its time, he goes away in one of them, and leaves the game in all.
    CHECK(EndingOpen(one.p) && one.At() == "ch5");
    for (const EndingStep step : kAll) {
        one.Play(20); if (step == EndingStep::River) { one.Away(600); one.Play(1); }
        one.Reload(); if (step != EndingStep::Ship) one.Play(2); else one.Sit(25);               // the last line he only listens to
        if (step == EndingStep::Ship) break; one.Check("in the ending"); CHECK(one.d->EndingDone(step));
    }
    SameAsTheFile("in_the_ending", one.p);
    CHECK(!FirstClear(All(), one.p).complete && one.d->EndingDone(EndingStep::Ship));
    SameAsTheFile("whole_game", one.p);
    one.Check("the record is closed");
    const ClearRecord closed = FirstClear(All(), one.p); CHECK(closed.complete && closed.ended && !closed.byProgram && closed.fails == 10 && closed.seconds > 0);
    const std::string text = RecordText(closed); JsonValue json; CHECK(ParseJson(text, json).ok && text.find('\n') == std::string::npos);
    CHECK(json.Find("complete")->boolean && !json.Find("byProgram")->boolean && json.Find("chapters")->array.size() == 5 && Near(json.Find("seconds")->number, std::round(closed.seconds * 10) / 10) && json.Find("fails")->number == 10 && json.Find("chapters")->array[4].Str("id", "") == "ch5");
    // Whatever he does afterwards, not one figure of it moves: at the ferry, telling the chapters again, failing, winning, away, and in a hidden room.
    for (int round = 0; round < 2; ++round) for (std::size_t chapter = 0; chapter < 5; ++chapter) { one.Play(7); one.Try(chapter, round == 1); one.Away(90); one.Play(9, true); one.Reload(); CHECK(RecordText(FirstClear(All(), one.p)) == text && one.p.ending == EndingStep::Told); }
}

// What must not pass for a clear.
void NoRecordWithoutTheEnd() {
    Profile p = Taisho(); const auto complete = [&] { return FirstClear(All(), p).complete; };
    CHECK(!complete()); p.ending = EndingStep::Told; CHECK(!complete());                           // nobody has been in chapter 5
    Profile::ChapterTime& t = p.times.emplace_back(); t.id = "ch5"; t.cleared = true; CHECK(complete()); p.times[1].cleared = false; CHECK(!complete()); p.times[1].cleared = true;
    p.ending = EndingStep::Ship; CHECK(!complete()); p.ending = EndingStep::Told;
    // A record that is closed stays closed, even if a save says that there is a step left.
    { Profile q = p; q.ending = EndingStep::Ship; q.lastRun.chapterId = "ch5"; q.times.back().activeSeconds = 50; q.times.back().pendingActive = 9; RunDirector d(All(), q); CHECK(d.EndingDone(EndingStep::Ship) && q.times.back().activeSeconds == 50); }
    p.SetFlag("flag_played_by_program"); CHECK(complete() && FirstClear(All(), p).byProgram && RecordText(FirstClear(All(), p)).find("\"byProgram\":true") != std::string::npos);
    // Without a fifth chapter there is no end, and so no record of the whole game: four chapters won are not the game.
    Profile four = Taisho(); CHECK(!FirstClear(Four().content, four).complete && !FirstClear(Four().content, four).ended && FirstClear(Four().content, four).chapters.size() == 4);
    CHECK(!FirstClear(RunContent{}, p).complete);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) kNew = argv[1];
    FiveSteps();
    OnlyTheLastChapter();
    TheWholeGame();
    NoRecordWithoutTheEnd();
    return Report("ending");
}
