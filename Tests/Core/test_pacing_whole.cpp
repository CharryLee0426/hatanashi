// From a new game to the fall of the twins: three chapters, one save after the other's, and nobody lets himself be helped. The save is written and read again
// after every run, as the game does it. What is asked: does anybody get stuck, how many runs does it take, and does the climb go on without a step that is
// too high. Players and rooms are the models of Chapter.h, Chapter2.h and Career3.h; a program is no person, and what they call a fight in chapter 1 has no walls.
// "test_pacing_whole 0 1 200" plays 200 careers of each kind and prints where they die.
// Shards: 6
#include "Career3.h"
#include "Chapter.h"
#include "Judge.h"

namespace {

using namespace judge;
using namespace hata;
using career3::Kind;

constexpr int kGivesUp = 60;                                          // runs in one chapter

struct Way { int runs = 0; double minutes = 0; bool cleared = false; std::map<std::string, int> deaths, rooms; };
struct Told { std::array<Way, 3> chapters; Rank rank = Rank::Peasant; int fights4 = 0, known4 = 0; bool saves = true, mound = false; };

// What the game does between two runs.
bool SavedAndLoaded(Profile& profile) {
    const std::string text = SaveProfile(profile);
    Profile again;
    if (!LoadProfile(text, again).ok || SaveProfile(again) != text) return false;
    profile = again;
    return true;
}

Told Whole(const Kind& kind, std::uint64_t seed) {
    Told told;
    Rng rng(seed);
    Profile profile;
    {
        Way& way = told.chapters[0];
        const chapter::Style style = chapter::kStyles[rng.Below(4)];
        // Chapter 1 was measured with levels of its own, and its player answers with fewer means: the same ticks to react would make him another man. He holds on to
        // this one, so what he learns shows in the next run.
        chapter::Skill skill = &kind == &career3::kCareful ? chapter::kLate : &kind == &career3::kAverage ? chapter::kMiddling : chapter::kWeak;
        chapter::Player one(skill, rng.Next(), style);
        while (!way.cleared && way.runs < kGivesUp) {
            const chapter::RunLog log = one.PlayRun();
            ++way.runs; way.cleared = log.cleared;
            way.minutes += log.fightTicks / 3600.0 * career::kHuman;
            if (!log.cleared) { ++way.deaths[log.killer]; ++way.rooms[log.visits.back().room]; }
            skill.overlooks *= career::kPerRun;
            told.saves = told.saves && SavedAndLoaded(one.profile);
        }
        profile = one.profile;
        if (!way.cleared) return told;
    }
    const auto after = [&](const auto& log, Way& way) {
        ++way.runs; way.cleared = log.cleared; way.minutes += log.seconds / 60;
        if (!log.cleared) { ++way.deaths[log.killer]; ++way.rooms[log.visits.back().room]; }
    };
    {
        Way& way = told.chapters[1];
        career::Career one(kind.level, rng.Next());
        one.profile = profile; one.helped = false;
        while (!way.cleared && way.runs < kGivesUp) { after(one.PlayRun(), way); told.saves = told.saves && SavedAndLoaded(one.profile); }
        profile = one.profile;
        if (!way.cleared) return told;
    }
    Way& way = told.chapters[2];
    career3::Career one(kind, rng.Next());
    one.profile = profile; one.helped = false;
    for (const std::string& id : profile.metEnemies) one.Knows(id);
    while (!way.cleared && way.runs < kGivesUp) {
        const career3::RunLog log = one.PlayRun();
        after(log, way);
        told.mound = told.mound || log.moundDone;
        if (way.runs == 4) for (const career3::Visit& v : log.visits) if (v.fight.came && v.kind != RoomKind::Boss) { ++told.fights4; told.known4 += v.known; }
        told.saves = told.saves && SavedAndLoaded(one.profile);
    }
    told.rank = one.profile.rank;
    return told;
}

void Careers(const Kind& kind, int players, int from) {
    std::array<int, 3> stuck{}, came{}, longest{};
    std::array<double, 3> runs{}, minutes{};
    std::array<std::map<std::string, int>, 3> deaths, rooms;
    int fights = 0, known = 0, mounds = 0, broken = 0, promoted = 0;
    for (int k = 0; k < players; ++k) {
        const Told told = Whole(kind, static_cast<std::uint64_t>(from + k) * 9176 + 3);
        broken += !told.saves; fights += told.fights4; known += told.known4; mounds += told.mound; promoted += told.rank == Rank::Hatamoto;
        for (std::size_t c = 0; c < 3; ++c) {
            const Way& way = told.chapters[c];
            if (way.runs == 0) continue;
            ++came[c]; stuck[c] += !way.cleared; runs[c] += way.runs; minutes[c] += way.minutes; longest[c] = std::max(longest[c], way.runs);
            for (const auto& [who, n] : way.deaths) deaths[c][who] += n;
            for (const auto& [where, n] : way.rooms) rooms[c][where] += n;
        }
    }
    std::printf("== %s: %d careers from a new game, %d through all three chapters, %d did the mound; in the fourth run through chapter 3 %.1f%% known\n", kind.level.name, players, promoted, mounds, Share(known, fights));
    for (std::size_t c = 0; c < 3; ++c) if (came[c] > 0) {
        std::printf("  chapter %zu: %.1f runs (at most %d), %.0f minutes%s, %d of %d stuck after %d runs\n", c + 1, runs[c] / came[c], longest[c], minutes[c] / came[c], c == 0 ? " of fights alone" : "", stuck[c], came[c], kGivesUp);
        for (const auto* table : {&deaths[c], &rooms[c]}) {
            std::vector<std::pair<int, std::string>> order;
            int all = 0;
            for (const auto& [name, n] : *table) { order.push_back({-n, name}); all += n; }
            std::sort(order.begin(), order.end());
            std::printf("   ");
            for (std::size_t i = 0; i < order.size() && i < 9; ++i) std::printf(" %s %.0f%%", order[i].second.substr(order[i].second.find('_') + 1).c_str(), Share(-order[i].first, all));
            std::printf("\n");
        }
    }
    CHECK(broken == 0);
    if (kIsSlow) return;
    // Without the helping hand the weakest does not get through chapter 1 every time: test_chapter says of the same hand that it never beats Gonzo with what it
    // finds in one run, and 112 of 200 were still there after sixty. Whoever does get through has to come to the end.
    CHECK(std::string_view(kind.level.name) == career3::kWeakest.level.name ? came[1] > 0 && promoted == came[1] : stuck[0] == 0 && promoted == players);
    CHECK(stuck[1] == 0 && stuck[2] == 0);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int asked = argc > 3 ? std::max(1, std::atoi(argv[3])) : 0;
    if (asked > 0) { if (shard.Owns(0)) Careers(career3::kAverage, asked, 1); if (shard.Owns(1)) Careers(career3::kWeakest, asked, 1); if (shard.Owns(2)) Careers(career3::kCareful, asked, 1); return Report("pacing_whole"); }
    for (int part = 0; part < 4; ++part) if (shard.Owns(part)) Careers(career3::kAverage, kIsSlow ? 1 : 50, 1 + 50 * part);
    if (shard.Owns(4)) Careers(career3::kCareful, kIsSlow ? 1 : 40, 1);
    if (shard.Owns(5)) Careers(career3::kWeakest, kIsSlow ? 1 : 12, 1);
    return Report("pacing_whole");
}
