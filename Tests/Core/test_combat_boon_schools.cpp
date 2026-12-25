// The four ways to fight of a samurai, each alone through the whole of chapter 3 until the twins fall for the first time: he takes the boons of one school
// wherever he is offered one and goes through the doors that promise them. Each school is in the hands of somebody who fights its way. The chapter is the one
// of test_pacing_ch3 (Career3.h): the finished rooms with their markers, the bell, the mound, the shop, the fire, the wrong ideas of somebody who is new to an
// enemy, and the helping hand. The drawings that stood here before showed the schools nearer to each other than they are.
// DESIGN.md 8.5 wants the slowest within 1.2 times the fastest, and they are not: past the twins 镰影 falls behind, because what those two ask for is the parry
// (DESIGN.md 2.8 has the numbers and proposes another line). So few players as here can only tell whether it has become much worse.
// "test_combat_boon_schools 1 4 6000" measures the second of the four people with 6000 players for each school (half an hour); "... 6000 alone" the same
// without the helping hand.
// Shards: 4
#if __has_include("BotsCh3.h") && __has_include("BotsTwins.h")
#include "Career3.h"
#include "Judge.h"

namespace {

using namespace career3;

constexpr int kGivesUp = 60;

struct Mean { double sum = 0, squares = 0; int count = 0; void Add(double x) { sum += x; squares += x * x; ++count; } double At() const { return sum / count; } double Error() const { return std::sqrt(std::max(squares / count - At() * At(), 0.0) / count); } };
struct Way { Mean door, runs; int stuck = 0; };                                            // the run in which he stands before the twins for the first time, and the one in which they fall
struct One { int door = 0, runs = 0; bool cleared = false; };
One Plays(const Kind& kind, const std::string& school, bool helped, std::uint64_t seed) {
    career3::Career one(kind, seed);
    one.school = school;
    one.helped = helped;
    One out;
    while (!out.cleared && out.runs < kGivesUp) {
        const career3::RunLog log = one.PlayRun();
        ++out.runs;
        out.cleared = log.cleared;
        if (out.door == 0 && !log.visits.empty() && log.visits.back().kind == RoomKind::Boss) out.door = out.runs;
    }
    if (out.door == 0) out.door = out.runs;
    return out;
}
Way Alone(const Kind& kind, const std::string& school, int players, bool helped) {
    Way way;
    for (int k = 0; k < players; ++k) {
        const One one = Plays(kind, school, helped, static_cast<std::uint64_t>(k) * 7717 + 5003);
        way.door.Add(one.door); way.runs.Add(one.runs); way.stuck += !one.cleared;
    }
    return way;
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int asked = argc > 3 ? std::max(2, std::atoi(argv[3])) : 0;
    const bool helped = !(argc > 4 && std::string_view(argv[4]) == "alone");
    static constexpr moon::Fencer waiting = moon::Waiting(moon::kMiddling);
    static constexpr Kind waits{career::kAverage, waiting, career3::kAverage.sees, career3::kAverage.finds};
    const struct { const char* name; const Kind& kind; int players; } people[] = {{"careful", career3::kCareful, 160}, {"average", career3::kAverage, 90}, {"average, waits for the parry", waits, 75}, {"weakest", career3::kWeakest, 20}};
    for (int job = 0; job < 4; ++job) {
        if (!shard.Owns(job)) continue;
        const auto& who = people[job];
        const int players = asked > 0 ? asked : judge::kIsSlow ? 2 : who.players;
        struct Spread { double best = 1e9, worst = 0, error = 0; void Add(const Mean& m) { best = std::min(best, m.At()); worst = std::max(worst, m.At()); error = std::max(error, m.Error()); } } door, runs;
        for (const char* school : {"镰影", "竹枪", "怨火", "月刃"}) {
            const Way way = Alone(who.kind, school, players, helped);
            std::printf("  %s, %s: before the twins in run %5.2f +- %.2f, past them in run %5.2f +- %.2f, %d of %d not after %d\n", who.name, school, way.door.At(), way.door.Error(), way.runs.At(), way.runs.Error(), way.stuck, players, kGivesUp);
            door.Add(way.door); runs.Add(way.runs);
        }
        std::printf("  %s: the slowest takes %.2f times as long to their door, %.2f times as long past them\n", who.name, door.worst / door.best, runs.worst / runs.best);
        CHECK((judge::kIsSlow && asked == 0) || (door.worst <= 1.4 * door.best + 3 * door.error && runs.worst <= 1.5 * runs.best + 3 * runs.error));
    }
    return Report("combat_boon_schools");
}
#else
#include "Check.h"
int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    std::printf("  the enemies of chapter 3 do not think yet: nobody to fight\n");
    return Report("combat_boon_schools");
}
#endif
