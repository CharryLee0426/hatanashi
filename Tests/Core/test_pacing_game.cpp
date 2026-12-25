// The whole game with one save: from the fall of the night before the harvest to the last stroke, five chapters one after another. Nobody touches the save in between; it is written and read
// again after every run and after every step of the ending, as the game does it. What is asked: does everybody come to the end, and how many hours is it. test_pacing_whole has chapters 1 to 3
// with nobody who helps; here the hand lies on his shoulder as it does in the game. Every chapter is played by its own program (Chapter.h, Chapter2.h, Career3.h, Career4.h, Career5.h), who
// brings along whom he has met. The hours are a model: a person's time is the program's with the numbers of DESIGN.md 1.2, and nobody has timed one yet. 严景 is a coin until Career5.h has
// him, and the boons of the taisho are missing.
// "test_pacing_game 0 1 200" plays 200 careers of the average player.
// Shards: 6
#include "Career5.h"
#include "Chapter.h"
#include "Judge.h"

namespace {

using namespace judge;
using namespace hata;

constexpr int kLoses = 60;                                            // so many runs in one chapter, and he gives up
constexpr double kStoryOfOne = 200;                                   // seconds of chapter 1 that are told once, DESIGN.md 1.1

struct Kind { const career5::Kind& last; const chapter::Skill& first; };
constexpr int kChapters = 5;
struct Way { int runs = 0; double minutes = 0; bool cleared = false; };
struct Told { std::array<Way, kChapters> chapters; bool saves = true, ended = false; double minutes = 0; Profile profile; };

bool SavedAndLoaded(Profile& profile) {
    const std::string text = SaveProfile(profile);
    Profile again;
    if (!LoadProfile(text, again).ok || SaveProfile(again) != text) return false;
    profile = again;
    return true;
}

Told Game(const Kind& kind, std::uint64_t seed) {
    Told told;
    Rng rng(seed);
    Profile profile;
    // Plays one chapter to its end with somebody who has PlayRun and a profile.
    const auto chapter = [&](std::size_t index, auto& one, auto&& seconds) {
        Way& way = told.chapters[index];
        while (!way.cleared && way.runs < kLoses) {
            const auto log = one.PlayRun();
            ++way.runs; way.cleared = log.cleared; way.minutes += seconds(log) / 60;
            told.saves = SavedAndLoaded(one.profile) && told.saves;
        }
        profile = one.profile; told.minutes += way.minutes;
        return way.cleared;
    };
    const auto itself = [](const auto& log) { return log.seconds; };
    {
        chapter::Player one(kind.first, rng.Next(), chapter::kStyles[rng.Below(4)]);
        std::set<std::string> been;
        // Its log counts the ticks of its fights; the way between them is the same as in the others.
        const auto seconds = [&](const chapter::RunLog& log) {
            double all = log.fightTicks / 60.0 * career::kHuman + (told.chapters[0].runs > 1 ? career::kAtTheFerry : kStoryOfOne);
            for (const chapter::Visit& v : log.visits) all += career::kLoading + career::kAroundRoom + (been.insert(v.room).second ? career::kNewRoom : 0);
            return all;
        };
        if (!chapter(0, one, seconds)) return told;
    }
    const career4::Kind& fourth = kind.last.same;
    {
        career::Career one(fourth.same.level, rng.Next());
        one.profile = profile;
        if (!chapter(1, one, itself)) return told;
    }
    {
        career3::Career one(fourth.same, rng.Next());
        one.profile = profile;
        for (const std::string& id : profile.metEnemies) one.Knows(id);
        if (!chapter(2, one, itself)) return told;
    }
    {
        career4::Career one(fourth, rng.Next());
        one.profile = profile;
        if (!chapter(3, one, itself)) return told;
    }
    {
        career5::Career one(kind.last, rng.Next());
        one.profile = profile;
        for (const std::string& id : profile.metEnemies) one.Knows(id);
        if (!chapter(4, one, itself)) return told;
    }
    // What is left is told, not played, and he may switch off after every part of it.
    int steps = 0;
    while (EndingOpen(profile) && steps < 9) {
        RunDirector director(career5::Five().content, profile);
        CHECK(director.EndingDone(profile.ending)); ++steps;
        told.saves = SavedAndLoaded(profile) && told.saves;
    }
    told.ended = steps == 5 && profile.ending == EndingStep::Told && profile.rank == Rank::Taisho;
    told.profile = profile;
    return told;
}

void Games(const Kind& kind, int players, int from, bool asked) {
    std::array<double, kChapters> runs{}, minutes{};
    std::array<int, kChapters> came{}, stuck{};
    std::vector<double> whole;
    int broken = 0;
    for (int k = 0; k < players; ++k) {
        const Told told = Game(kind, static_cast<std::uint64_t>(from + k) * 9176 + 3);
        broken += !told.saves;
        for (std::size_t c = 0; c < kChapters; ++c) if (const Way& way = told.chapters[c]; way.runs) { ++came[c]; stuck[c] += !way.cleared; runs[c] += way.runs; minutes[c] += way.minutes; }
        if (!told.chapters[4].cleared) continue;
        CHECK(told.ended);
        whole.push_back(told.minutes);
        // The record says how often he has set out in each chapter, and that is what he has done.
        const ClearRecord record = FirstClear(career5::Five().content, told.profile);
        CHECK(record.ended && record.complete && record.chapters.size() == kChapters);
        for (std::size_t c = 0; c < std::min(record.chapters.size(), told.chapters.size()); ++c) CHECK(record.chapters[c].attempts == told.chapters[c].runs && record.chapters[c].fails == told.chapters[c].runs - 1);
    }
    std::sort(whole.begin(), whole.end());
    double sum = 0, spread = 0;
    for (const double m : whole) sum += m;
    const double mean = whole.empty() ? 0 : sum / static_cast<double>(whole.size());
    for (const double m : whole) spread += (m - mean) * (m - mean);
    const double error = whole.empty() ? 0 : std::sqrt(spread) / static_cast<double>(whole.size());
    const auto at = [&](double share) { return whole.empty() ? 0.0 : whole[static_cast<std::size_t>(share * static_cast<double>(whole.size() - 1))]; };
    std::printf("== %s: %d games, %zu to the last stroke; %.0f minutes +-%.0f, %.1f hours, half under %.0f, eight of ten between %.0f and %.0f\n", kind.last.same.same.level.name, players, whole.size(), mean, error, mean / 60, at(0.5), at(0.1), at(0.9));
    for (std::size_t c = 0; c < kChapters; ++c) if (came[c]) std::printf("  chapter %zu: %.1f runs, %.0f minutes, %d of %d stuck after %d runs\n", c + 1, runs[c] / came[c], minutes[c] / came[c], stuck[c], came[c], kLoses);
    CHECK(broken == 0);
    if (kIsSlow || !asked) return;
    CHECK(static_cast<int>(whole.size()) == players);
    Judge b;
    b.Mean("minutes of the whole game", mean, error, 270, 330);           // DESIGN.md 1.5
    std::printf("%s", b.text.c_str());
    CHECK(b.broken.empty());
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const Kind average{career5::kAverage, chapter::kMiddling}, careful{career5::kCareful, chapter::kLate}, weakest{career5::kWeakest, chapter::kWeak};
    const int asked = argc > 3 ? std::max(1, std::atoi(argv[3])) : 0;
    if (asked > 0) { if (shard.Owns(0)) Games(average, asked, 1, true); if (shard.Owns(1)) Games(careful, asked, 1, false); if (shard.Owns(2)) Games(weakest, asked, 1, false); return Report("pacing_game"); }
    for (int part = 0; part < 4; ++part) if (shard.Owns(part)) Games(average, kIsSlow ? 1 : 40, 1 + 40 * part, true);
    if (shard.Owns(4)) Games(careful, kIsSlow ? 1 : 40, 1, false);
    if (shard.Owns(5)) Games(weakest, kIsSlow ? 1 : 10, 1, false);
    return Report("pacing_game");
}
