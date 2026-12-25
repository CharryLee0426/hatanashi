// Each of the six schools alone through chapter 5, and 独行 for whoever does not want to give orders: how many runs it takes until he stands before the last door, and until he has beaten 严景
// himself. He takes what his school offers and goes through the doors that promise it; what else he takes is luck. Everybody gives the order that fits, as often as he thinks of it, but one: 独行
// never gives one before the last door, not even as long as he has not found the boon yet. So it is a way of playing and not only a boon. DESIGN.md 2.8 has the measured numbers.
// And the seven ways of playing that DESIGN.md 2.8 names: each has its boons from the first room on, and whatever he finds besides; how many of them come through in one run.
// "test_combat_boon_schools_ch5 0 5 1000" walks with 1000 players. Nobody's feel is in it.
// Shards: 5
#include "BoonsCh5.h"

namespace {

using namespace baton;

constexpr int kEnough = 60;
struct Mean { double sum = 0, squares = 0; int count = 0; void Add(double x) { sum += x; squares += x * x; ++count; } double At() const { return count ? sum / count : 0; } double Error() const { return count > 1 ? std::sqrt(std::max(0.0, squares / count - At() * At()) / (count - 1)) : 0; } };
struct Course { Mean door, runs, had; int first = 0, met = 0, alone = 0, went = 0; };          // first: of those who meet 严景 for the first time, how many beat him; alone: of the runs that came to the door, how many had 独行

// 不举旗 is not for whoever plants, and 独行 not for whoever gives orders.
const BoonDef* Choose(const std::string& name, const std::vector<BoonDef>& offers, Rng& dice) {
    const bool alone = name == "独行", never = name == "不下令";
    if (alone) for (const BoonDef& b : offers) if (b.id == "boon_walk_alone") return &b;
    std::vector<const BoonDef*> own, any;
    for (const BoonDef& b : offers) { const bool order = Given(b.id), useless = order && (never || (b.id == "boon_walk_alone") != alone); if (useless || (name == "旗印" && b.id == "boon_no_banner")) continue; any.push_back(&b); if (b.school == name) own.push_back(&b); }
    const auto& from = own.empty() ? any : own;
    return from.empty() ? (offers.empty() ? nullptr : &offers[dice.Below(static_cast<std::uint32_t>(offers.size()))]) : from[dice.Below(static_cast<std::uint32_t>(from.size()))];
}

Course Alone(const std::string& name, const Kind& kind, int players) {
    Course course;
    for (int k = 0; k < players; ++k) {
        Rng rng(7000u + static_cast<std::uint64_t>(k)); Past past; Profile profile = Taisho(k % 4 != 0); int met = 0, run = 0; bool cleared = false;
        while (!cleared && run < kEnough) {
            const bool alone = name == "独行" || name == "不下令";
            const Man man{kind, alone ? kNever : kFits, name == "镰影", alone ? "军配" : name, 1.0f - (1.0f - kind.thinks) * std::pow(0.8f, static_cast<float>(past.runs))};
            const Trip t = Walk(rng.Next(), man, past, {}, [&](const std::vector<BoonDef>& offers, const Ids&, Rng& dice) { return Choose(name, offers, dice); }, false, profile, true, met, {}, &past);
            ++run; ++past.runs; CHECK(!t.endless || kSlowBuild);
            if (t.atTheDoor) {
                if (met == 0) { course.door.Add(run); course.first += t.cleared; ++course.met; }
                ++met; ++course.went; course.alone += career::Has(t.boons, "boon_walk_alone"); course.had.Add(static_cast<double>(std::count_if(t.boons.begin(), t.boons.end(), [&](const std::string& id) { return Boon(Five().content, id).school == (alone ? "军配" : name); })));
            }
            cleared = t.cleared;
        }
        course.runs.Add(run); if (met == 0) course.door.Add(run);
    }
    return course;
}

// Who has these from the start. It is a run by somebody in the middle of the chapter who knows 严景 a little: how many out of a hundred come through.
struct Road { const char* name; Ids own; bool dodges = false, alone = false; };
const std::vector<Road>& Roads() {
    static const std::vector<Road> roads{{"绕背", {"boon_backstab", "boon_dust_veil"}, true}, {"贴掩体借火", {"boon_cover_breath", "boon_return_fire"}}, {"架枪烧群", {"boon_brace_powder", "boon_corpse_fire"}}, {"弹刀", {"boon_clean_edge", "boon_answering_cut"}},
        {"守旗", {"boon_wide_cloth", "boon_deep_pole"}}, {"弃旗游走", {"boon_bait_cloth", "boon_fallen_fire"}}, {"独行", {"boon_walk_alone"}, false, true}};
    return roads;
}
struct Through { int runs = 0, doors = 0, won = 0; };
Through Take(const Road& road, const Kind& kind, int players) {
    static const Past past = Midway(); Through sum;
    for (int k = 0; k < players; ++k) {
        Profile profile = Taisho(k % 4 != 0);
        const auto any = [&](const std::vector<BoonDef>& offers, const Ids&, Rng& dice) -> const BoonDef* { std::vector<const BoonDef*> fit; for (const BoonDef& b : offers) if (!(Given(b.id) && (b.id == "boon_walk_alone") != road.alone) && !(b.id == "boon_no_banner" && !road.alone)) fit.push_back(&b); return fit.empty() ? nullptr : fit[dice.Below(static_cast<std::uint32_t>(fit.size()))]; };
        const Trip t = Walk(90000u + static_cast<std::uint64_t>(k), {kind, road.alone ? kNever : kFits, road.dodges, ""}, past, road.own, any, false, profile, true, 1);
        CHECK(!t.endless || kSlowBuild); ++sum.runs; sum.doors += t.atTheDoor; sum.won += t.cleared;
    }
    return sum;
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int players = argc > 3 ? std::max(2, std::atoi(argv[3])) : kSlowBuild ? 2 : 60;
    // Measured with 1000 players, and a twentieth more: the slowest of the six schools by the fastest, to the door and past him; 军配 by the slowest of the older five, 独行 by the same.
    // The design wants 1.2 for the first two. Among the older five it is not kept either, because of 怨火: DESIGN.md 2.8 says so with the numbers.
    struct Most { double door, runs, baton, alone; };
    constexpr std::array<Most, 3> most{{{1.21, 1.28, 1.06, 1.23}, {1.29, 1.38, 1.06, 1.59}, {1.38, 1.37, 1.06, 1.69}}};
    const std::array<const Kind*, 3> people{&career5::kCareful, &career5::kAverage, &career5::kWeakest};
    for (int job = 0; job < 3; ++job) {
        if (!shard.Owns(job)) continue;
        const Kind& kind = *people[static_cast<std::size_t>(job)]; const int walkers = job == 2 && argc <= 3 ? std::max(2, players / 4) : players;
        Mean best[2], worst[2], old, own, alone;
        for (const char* name : {"镰影", "竹枪", "怨火", "月刃", "旗印", "军配", "独行", "不下令"}) {
            const Course c = Alone(name, kind, walkers); const std::string_view school = name;
            std::printf("  %-8s %-8s before the last door after %5.2f +- %.2f runs with %.1f of its boons, past him after %5.2f +- %.2f; the first time %.0f%%", kind.same.same.level.name, name, c.door.At(), c.door.Error(), c.had.At(), c.runs.At(), c.runs.Error(), 100.0 * c.first / std::max(c.met, 1));
            if (school == "不下令") { std::printf("\n"); std::fflush(stdout); continue; }          // the one who has never heard of 独行: only to compare
            if (school == "独行") { std::printf("; had the boon in %.0f%%\n", 100.0 * c.alone / std::max(c.went, 1)); std::fflush(stdout); alone = c.runs; continue; }   // a way and no school
            std::printf("\n"); std::fflush(stdout);
            const Mean* two[] = {&c.door, &c.runs};
            for (int i = 0; i < 2; ++i) { if (!best[i].count || two[i]->At() < best[i].At()) best[i] = *two[i]; if (!worst[i].count || two[i]->At() > worst[i].At()) worst[i] = *two[i]; }
            if (school == "军配") own = c.runs; else if (!old.count || c.runs.At() > old.At()) old = c.runs;
        }
        std::printf("  %s: the slowest school takes %.2f times as long as the fastest to the door, %.2f times as long past him; 军配 %.2f and 独行 %.2f times as long as the slowest of the older five\n", kind.same.same.level.name, worst[0].At() / best[0].At(), worst[1].At() / best[1].At(), own.At() / old.At(), alone.At() / old.At());
        if (kSlowBuild) continue;
        const Most& m = most[static_cast<std::size_t>(job)];
        const auto within = [](const Mean& slow, const Mean& fast, double times) { return slow.At() <= times * fast.At() + 3 * std::hypot(slow.Error(), times * fast.Error()); };
        CHECK(within(worst[0], best[0], m.door) && within(worst[1], best[1], m.runs) && within(own, old, m.baton) && within(alone, old, m.alone));
    }
    for (int job = 3; job < 5; ++job) {
        if (!shard.Owns(job)) continue;
        const Kind& kind = *people[static_cast<std::size_t>(job - 3)]; const int runs = argc > 3 ? players : kSlowBuild ? 2 : 200; double most = 0, least = 100;
        for (const Road& road : Roads()) {
            const Through t = Take(road, kind, runs); const double won = 100.0 * t.won / t.runs; most = std::max(most, won); least = std::min(least, won);
            std::printf("  %-8s %-16s stands before the last door in %.1f%%, comes through in %.1f%% of %d runs\n", kind.same.same.level.name, road.name, 100.0 * t.doors / t.runs, won, t.runs); std::fflush(stdout);
        }
        std::printf("  %s: %.1f points between the first and the last of the seven\n", kind.same.same.level.name, most - least);
        if (!kSlowBuild) CHECK(most - least <= 15 + 3 * 100 * std::sqrt(0.5 / runs));
    }
    return Report("combat_boon_schools_ch5");
}
