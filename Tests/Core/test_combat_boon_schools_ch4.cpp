// The five schools that the doors of chapter 4 name, each alone through the chapter: he takes the boons of one school wherever he is offered one and goes through the
// doors that promise them. Each is in the hands of somebody who fights its way: 镰影 dodges; and whoever owns a boon of the banner uses it (WayOf in BoonsCh4.h). 旗印
// is walked twice, by somebody who plants it and by somebody who never does: he takes 不举旗 as soon as he is offered it, and whatever comes besides. At the end stands Higaki himself. Beside them walks somebody
// who takes whatever is of any use to him (随手拿): 旗印, the school of this rank, may not be slower than he is, nor than the slowest of the older four.
// DESIGN.md 8.5 wants the slowest within 1.2 times the fastest. In this chapter the older ones are further apart, and their numbers cannot be told for one chapter.
// So how far apart all are is held to what was measured (DESIGN.md 2.8), for every one of the four people.
// "test_combat_boon_schools_ch4 0 4 1000" measures the first of the four with 1000 players; so few as here have an error of a twentieth to a tenth.
// Shards: 4
#include "BoonsCh4Boss.h"

namespace {

using namespace flag;

constexpr float kEachRun = career::kPerRun;                                                // he errs less with every run, as in test_pacing.cpp
constexpr int kEnough = 60;

higaki::Habits Wiser(const Fencer& who, const Fencer& now, int met) {                      // as LearnedHigaki in Career4.h, with the eyes of this one
    higaki::Habits h = higaki::Meeting(met + 1);
    float overlooks = who.overlooks;
    for (int i = 0; i < met; ++i) overlooks *= 0.8f;
    h.eyes = {now.name, now.fastest, now.slowest, overlooks, std::max(3, 6 - met)};
    return h;
}
struct Mean { double sum = 0, squares = 0; int count = 0; void Add(double x) { sum += x; squares += x * x; ++count; } double At() const { return sum / count; } double Error() const { return std::sqrt(std::max(squares / count - At() * At(), 0.0) / count); } };
struct Way { Mean door, runs, had; };                                                      // until he stands before the boss for the first time, until he falls; how many boons of the school he has then

// The offers are a copy each time; what is chosen has to outlive it.
const BoonDef* Choose(const std::string& name, const std::vector<BoonDef>& offers, const std::vector<std::string>& boons, Rng& dice) {
    std::vector<BoonDef> left = Useful(offers, boons);
    const bool without = name == "不举旗", any = name == "随手拿";
    if (without) for (const BoonDef& b : offers) if (b.id == "boon_no_banner") return &b;
    std::erase_if(left, [&](const BoonDef& b) { return (name == "旗印" && b.id == "boon_no_banner") || (without && ForTheBanner(b.id)); });
    const BoonDef* best = moon::OfSchool(without || any ? "" : name, left, dice);
    if (!best) return nullptr;
    const auto same = std::find_if(offers.begin(), offers.end(), [&](const BoonDef& b) { return b.id == best->id; });
    return &*same;
}

Way Alone(const std::string& name, const Fencer& who, int players) {
    Way way;
    const std::string school = name == "不举旗" || name == "随手拿" ? "" : name;                               // he goes through whatever door there is
    for (int k = 0; k < players; ++k) {
        Rng rng(7000u + static_cast<std::uint64_t>(k));
        int run = 0, met = 0;
        float practice = 1.0f;
        for (bool cleared = false; run < kEnough && !cleared; ++run, practice *= kEachRun) {
            Fencer now = who;
            now.overlooks *= practice;
            now.shake = 2.0f + (who.shake - 2.0f) * practice;
            Profile profile = Hatamoto();
            const Trip trip = Walk(rng.Next(), now, WayOf, {}, [&](const std::vector<BoonDef>& offers, Rng& dice) { return Choose(name, offers, profile.run.boons, dice); }, false, school, &profile);
            if (!trip.atTheDoor) continue;
            if (met == 0) { way.door.Add(run + 1); way.had.Add(static_cast<double>(std::count_if(trip.boons.begin(), trip.boons.end(), [&](const std::string& id) { return Boon(Fourfold(), id).school == school; }))); }
            RunState own = profile.run;
            FighterDef hero = RunDirector(Fourfold(), profile).ApplyBoons(ch4::Bearer(Kit(Rank::Hatamoto).maxHealth));
            BoonEffects effects(Fourfold(), own);
            higaki::Meadow s(rng.Next(), hero);
            effects.EnterRoom(s.world, s.player);
            WithBanner bot(higaki::Soldier(Wiser(who, now, met++), rng.Next()), WayOf(own.boons).use != Use::Never, moon::Has(own.boons, "boon_fallen_fire"));
            for (int tick = 0; tick < 420 * 60 && !s.Down() && s.Hero().phase != Phase::Dead; ++tick) s.Step(bot(s));
            cleared = s.Down() && s.Hero().phase != Phase::Dead;
        }
        way.runs.Add(run);
        if (met == 0) way.door.Add(run);
    }
    return way;
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int players = argc > 3 ? std::max(2, std::atoi(argv[3])) : kSlowBuild ? 4 : 80;
    const std::array<Fencer, 4> people{kMiddling, kSteady, Waiting(kMiddling), kShaky};
    // Measured, and a twentieth more: the slowest by the fastest to the door and past him.
    struct Most { double door, runs; };
    constexpr std::array<Most, 4> most{{{1.60, 1.60}, {1.46, 1.48}, {1.95, 1.64}, {1.78, 1.48}}};
    for (int job = 0; job < 4; ++job) {
        if (!shard.Owns(job)) continue;
        const Fencer& who = people[static_cast<std::size_t>(job)];
        const int walkers = argc > 3 || job < 3 ? players : players / 3;                    // the weakest needs fifty runs to get past them
        struct Spread {
            Mean best, worst, old, flag, luck;
            void Add(const Mean& m, int school) { if (!best.count || m.At() < best.At()) best = m; if (!worst.count || m.At() > worst.At()) worst = m; if (school < 4 && (!old.count || m.At() > old.At())) old = m; if (school == 4) flag = m; if (school == 6) luck = m; }
            static bool Within(const Mean& slow, const Mean& fast, double times) { return slow.At() <= times * fast.At() + 3 * std::hypot(slow.Error(), times * fast.Error()); }
        } door, runs;
        int school = 0;
        for (const char* name : {"镰影", "竹枪", "怨火", "月刃", "旗印", "不举旗", "随手拿"}) {
            const bool sickle = std::string_view(name) == "镰影";
            const Way way = Alone(name, sickle ? Dodging(who) : who, walkers);
            std::printf("  %-8s%-8s %-8s before the boss after %5.2f +- %.2f runs with %.1f of its boons, past him after %5.2f +- %.2f\n", who.name, sickle ? " dodging" : who.waits ? " waiting" : "", name, way.door.At(), way.door.Error(), way.had.count ? way.had.At() : 0.0, way.runs.At(), way.runs.Error());
            std::fflush(stdout);
            door.Add(way.door, school); runs.Add(way.runs, school); ++school;
        }
        std::printf("  %s: the slowest takes %.2f times as long to the door, %.2f times as long past him; 旗印 %.2f and %.2f times as long as the slowest of the older four\n", who.name, door.worst.At() / door.best.At(), runs.worst.At() / runs.best.At(), door.flag.At() / door.old.At(), runs.flag.At() / runs.old.At());
        const Most& m = most[static_cast<std::size_t>(job)];
        if (!kSlowBuild) CHECK(Spread::Within(door.worst, door.best, m.door) && Spread::Within(runs.worst, runs.best, m.runs));
        if (!kSlowBuild) CHECK(Spread::Within(door.flag, door.old, 1.0) && Spread::Within(runs.flag, runs.old, 1.0) && Spread::Within(runs.flag, runs.luck, 1.0));
    }
    return Report("combat_boon_schools_ch4");
}
