// What each boon of the samurai is worth on the way through chapter 3, and whether the four ways to fight that he can build are worth the same.
// The player is the program of BoonsCh3.h, once as somebody who builds his fight on the parry and once as somebody who parries when it comes to that.
// "test_combat_boon_worth_ch3 0 1 2000" measures with 2000 players; the numbers in DESIGN.md 2.8 come from there.
// Shards: 12
#if __has_include("BotsCh3.h")
#include "BoonsCh3.h"

namespace {

using namespace moon;

struct Gain { double mean = 0, error = 0; };
// In rooms: the health that the boon saves him on the whole way, in what a room costs him without it. Whoever saves nothing as long as he is well is
// judged by how much farther he gets.
Gain Worth(const std::string& id, const Fencer& who, int players) {
    const bool last = id == "boon_red_edge";
    std::vector<std::string> own = Boon(All(), id).requires_;
    own.push_back(id);
    std::vector<double> gains;
    double base = 0;
    for (int k = 0; k < players; ++k) {
        const std::uint64_t seed = 1000000u + static_cast<std::uint64_t>(k);
        const Trip without = Walk(seed, who, {}, nullptr, !last), with = Walk(seed, who, own, nullptr, !last);
        CHECK(!without.endless && !with.endless);
        gains.push_back(last ? with.rooms - without.rooms : without.lost / std::max(without.fights, 1) - with.lost / std::max(with.fights, 1));
        base += without.lost / std::max(without.fights, 1) / players;
    }
    const double room = last ? 1.0 : base / Castle().roomsBeforeBoss;                       // a boon that saves one room's cost in each of them is worth all of them
    Gain g;
    for (const double x : gains) g.mean += x / room / players;
    for (const double x : gains) g.error += (x / room - g.mean) * (x / room - g.mean);
    g.error = std::sqrt(g.error) / players;
    return g;
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int players = argc > 3 ? std::max(2, std::atoi(argv[3])) : 150;
    int job = 0;
    for (const BoonDef& boon : All().boons) {
        if (boon.fromChapterId != "ch3" || !shard.Owns(job++)) continue;
        Gain best;
        for (const Fencer& who : {Waiting(kSteady), Waiting(kMiddling), kMiddling}) {
            const Gain g = Worth(boon.id, who, players);
            std::printf("  %-20s %-10s %-9s%-8s %+.2f +- %.2f rooms\n", boon.id.c_str(), boon.name.c_str(), who.name, who.waits ? " waiting" : "", g.mean, g.error);
            if (g.mean > best.mean || best.error <= 0) best = g;
        }
        // For whoever can use it best. Three errors to either side: the bounds are those of DESIGN.md 2.8, the players are few.
        CHECK(best.mean + 3 * best.error > 0.04);
        CHECK(best.mean - 3 * best.error < 3.0);
    }
    return Report("combat_boon_worth_ch3");
}
#else
#include "Check.h"
int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    std::printf("  the enemies of chapter 3 do not think yet: nobody to fight\n");
    return Report("combat_boon_worth_ch3");
}
#endif
