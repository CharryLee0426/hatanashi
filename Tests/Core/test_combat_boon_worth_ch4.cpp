// What each boon of the hatamoto is worth on the way through chapter 4, and whether it is worth planting the banner at all for somebody who has none of them.
// The player is the program of BoonsCh4.h, in every way in which it can use the banner: a boon is judged by whoever makes the most of it, against himself without it
// and with his banner on his back: what only pays back what the planting costs him is worth nothing. "test_combat_boon_worth_ch4 0 1 2000" measures with 2000 players; the numbers in DESIGN.md 2.8 come from there. Nobody's feel is in them.
// Shards: 10
#include "BoonsCh4.h"

namespace {

using namespace flag;

struct Gain { double mean = 0, error = 0; };
double EachFight(const Trip& t) { CHECK(!t.endless); return t.lost / std::max(t.fights, 1); }
Gain Of(const std::vector<double>& all, double unit) {
    Gain g;
    for (const double x : all) g.mean += x / unit / static_cast<double>(all.size());
    for (const double x : all) g.error += (x / unit - g.mean) * (x / unit - g.mean);
    g.error = std::sqrt(g.error) / static_cast<double>(all.size());
    return g;
}
Trip Way(int k, const Fencer& who, const Cloth& cloth, const std::vector<std::string>& own) { return Walk(1000000u + static_cast<std::uint64_t>(k), who, cloth, own, nullptr, true); }
// In rooms: the health that the boon saves him in a fight, in what a room costs him without it, on the whole way. `without` is what he does with the banner when he has not got it.
Gain Worth(const std::string& id, const Fencer& who, const Cloth& cloth, const Cloth& without, int players) {
    std::vector<std::string> own = Boon(Fourfold(), id).requires_; own.push_back(id);
    std::vector<double> gains; double base = 0;
    for (int k = 0; k < players; ++k) { const double before = EachFight(Way(k, who, without, {})), after = EachFight(Way(k, who, cloth, own)); gains.push_back(before - after); base += before / players; }
    return Of(gains, base / Field4().roomsBeforeBoss);
}
// In health a fight: what the banner costs him who has no boon for it, less than nothing if it helps.
Gain Costs(const Fencer& who, const Cloth& cloth, int players, int& planted) {
    std::vector<double> costs;
    for (int k = 0; k < players; ++k) { const Trip with = Way(k, who, cloth, {}); planted += with.told.planted; costs.push_back(EachFight(with) - EachFight(Way(k, who, kNever, {}))); }
    return Of(costs, 1.0);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int players = argc > 3 ? std::max(2, std::atoi(argv[3])) : kSlowBuild ? 12 : 120;
    int job = 0;
    for (const BoonDef& boon : Fourfold().boons) {
        if (boon.fromChapterId != "ch4" || !shard.Owns(job++)) continue;
        std::vector<Cloth> ways;
        if (!ForTheBanner(boon.id)) ways.push_back(kNever);
        if (boon.id != "boon_no_banner") for (const Cloth& cloth : {Wary(kKeeps), Wary(kLeaves), Wary(kCarries)}) ways.push_back(cloth);
        Gain best;
        for (const Fencer& who : {kSteady, kMiddling}) for (const Cloth& cloth : ways) {
            const Gain g = Worth(boon.id, who, cloth, kNever, players), same = cloth.use == Use::Never ? g : Worth(boon.id, who, cloth, cloth, players);
            std::printf("  %-20s %-14s %-9s %-8s %+.2f +- %.2f rooms, against himself with the banner used like that and without the boon %+.2f +- %.2f\n", boon.id.c_str(), boon.name.c_str(), who.name, cloth.name, g.mean, g.error, same.mean, same.error); std::fflush(stdout);
            if (g.mean > best.mean || best.error <= 0) best = g;
        }
        if (kSlowBuild) continue;
        // For whoever can use it best. Three errors to either side: the bounds are those of DESIGN.md 2.8, the players are few.
        CHECK(best.mean > 0.1 && best.mean + 3 * best.error > 0.3);                     // the least of them, 饵旗 and 宽旗, are worth a third of a room and more against never planting
        CHECK(best.mean - 3 * best.error < 3.0);
        // 不举旗 is for whoever does not want the banner, and has to be worth taking for certain; and it is a common one, like 枪尖, which is where they end.
        if (boon.id == "boon_no_banner") CHECK(best.mean > 0.1 && best.mean - 3 * best.error < 1.5);
        if (boon.rarity == 0) CHECK(best.mean - 3 * best.error < 1.5);
    }
    for (const Fencer& who : {kSteady, kMiddling}) {
        if (!shard.Owns(job++)) continue;
        for (const Cloth& cloth : {kKeeps, Wary(kKeeps), kLeaves, Wary(kLeaves), Wary(kCarries)}) {
            int planted = 0;
            const Gain g = Costs(who, cloth, players, planted);
            std::printf("  without any boon: %-9s %-8s%-5s loses %+.2f +- %.2f a fight more than who never plants it, plants it %.1f times on the way\n", who.name, cloth.name, cloth.wary ? " wary" : "", g.mean, g.error, 1.0 * planted / players); std::fflush(stdout);
            if (kSlowBuild) continue;
            CHECK(planted > players && g.mean - 3 * g.error < 10.0);                        // it is no gift to use it badly, and no ruin either: a fight costs 30 to 40
            if (cloth.wary && cloth.use == Use::Leaves) CHECK(g.mean - 3 * g.error < 0.5);   // planted where it is of use and given up in time it costs nothing
        }
    }
    return Report("combat_boon_worth_ch4");
}
