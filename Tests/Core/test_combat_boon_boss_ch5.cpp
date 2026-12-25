// The six boons of the general against 严景, each for certain and beside it whatever somebody has found on his way. Asked is what test_combat_boon_boss_ch4.cpp asks: no boon answers him in the
// player's place. Whoever has one habit against all that he does keeps losing with the boon that is made for that habit: the volley with 二列, the charge with 长鼓 and 惜兵, the bundles with
// 叠盾, no order at all with 独行. And the strongest pair and the strongest three that there are with one of the six (all pairs were measured, DESIGN.md 2.8) do not make the first meeting a
// matter of course. The limits are what was measured with 4000 fights and ten in a hundred more
// (measured again on 2026-12-25, when a wrong order became dearer and he began to come himself; where the older limit was lower it stays), three times the error of 300 fights: they notice a boon that breaks a rule of his, not one that helps a little. "test_combat_boon_boss_ch5 0 6 4000" measures.
// Shards: 7
#include "BoonsCh5.h"
#include "BotsGenkei.h"

using namespace genkei;
using baton::kSlowBuild;

namespace {

// He meets him for the first time and does not answer the orders at all: as long as there is a fourth part to come he presses for the bundles whenever his hands are free, until he has no order left.
struct Bundles {
    General man;
    Bundles(std::uint64_t seed) : man(FirstTime(), seed) {}
    Command operator()(Tower& s) {
        const Fighter& me = s.Hero(); int soonest = 1000;
        for (const Fighter& f : s.world.Fighters()) if (f.team != Team::Player && InFight(f) && Attacking(f)) if (const int eta = Eta(s, f); eta >= 0) soonest = std::min(soonest, eta);
        if (s.Part() < 3 && me.phase == Phase::Idle && soonest > 26 && s.world.WhyNot(s.player, OrderKind::Shield) == OrderBar::None) s.world.Submit(s.player, orders::Orders(OrderKind::Shield, Normalized(s.Lord().position - me.position)));
        return man(s);
    }
};

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int fights = argc > 3 ? std::max(1, std::atoi(argv[3])) : kSlowBuild ? 4 : 300;
    using Bag = std::vector<std::string>;
    struct Row { Habits who; Bag bag; int most; };                                          // most: of a hundred fights he wins no more
    const auto volley = AlwaysSame(OrderKind::Volley), charge = AlwaysSame(OrderKind::Charge), shield = AlwaysSame(OrderKind::Shield);
    const std::vector<Row> rows{
        {volley, {"boon_second_rank"}, 35}, {Reacts(volley), {"boon_second_rank"}, 24}, {volley, {"boon_second_rank", "boon_called_name"}, 35},
        {charge, {"boon_long_drum"}, 14}, {Reacts(charge), {"boon_long_drum"}, 15}, {charge, {"boon_long_drum", "boon_spare_men"}, 14},
        {shield, {"boon_double_shield"}, 45}, {Reacts(shield), {"boon_double_shield"}, 42}, {shield, {"boon_double_shield", "boon_spare_men"}, 45}, {Spends(OrderKind::Shield, OrderKind::Shield, OrderKind::Shield), {"boon_double_shield"}, 45},
        {SlowAnswers(), {"boon_walk_alone"}, 46}, {Reacts(SlowAnswers()), {"boon_walk_alone"}, 28}, {GivesNone(), {"boon_walk_alone"}, 51}, {IgnoresBanner(), {"boon_walk_alone"}, 13}, {MenBeforePole(), {"boon_walk_alone"}, 19}, {AlwaysPillar(), {"boon_walk_alone"}, 12},
        {FirstTime(), {"boon_called_name"}, 44}, {FirstTime(), {"boon_long_drum"}, 41}, {FirstTime(), {"boon_called_name", "boon_ferry_coin"}, 60}};
    int job = 0;
    for (const Row& row : rows) {
        if (!shard.Owns(job++)) continue;
        Trial trial; trial.extra = row.bag;
        const Tally t = Fight(As(row.who), 800000 + 1, 800000 + fights, trial);
        std::string bag; for (const std::string& id : row.bag) bag += (bag.empty() ? "" : " + ") + id.substr(5);
        std::printf("  %-32s %-30s with %-24s %5.1f%% of %d, may be %d\n", row.who.name, row.who.eyes.name, bag.c_str(), 100.0 * static_cast<double>(t.Rate()), t.fights, row.most); std::fflush(stdout);
        if (!kSlowBuild) CHECK(t.wins * 100 <= t.fights * row.most);
    }
    // The bundles whenever his hands are free. Three orders are what the door gives everybody (chapter5.json); whoever has saved more takes them with him as long as RunOrders.cpp lets him, and
    // six are a strong answer without any of these boons too. So with six it is asked that they add nothing to it.
    struct Early { int orders; Bag bag; int most; };
    const std::vector<Early> early{{3, {}, 52}, {3, {"boon_called_name"}, 55}, {3, {"boon_double_shield", "boon_spare_men", "boon_called_name"}, 58}, {6, {}, 68}, {6, {"boon_double_shield", "boon_spare_men"}, 67}};
    for (const Early& row : early) {
        if (!shard.Owns(job++)) continue;
        Trial trial; trial.extra = row.bag; trial.ordersLeft = row.orders;
        const Tally t = Fight([](std::uint64_t seed) { return Bundles(seed); }, 800000 + 1, 800000 + fights, trial);
        std::string bag; for (const std::string& id : row.bag) bag += (bag.empty() ? "" : " + ") + id.substr(5);
        std::printf("  first meeting, bundles whenever he can, %d orders, with %-40s %5.1f%% of %d, may be %d\n", row.orders, bag.c_str(), 100.0 * static_cast<double>(t.Rate()), t.fights, row.most); std::fflush(stdout);
        if (!kSlowBuild) CHECK(t.wins * 100 <= t.fights * row.most);
    }
    // The second round of 二列 is not for him: with it three volleys were the answer to all three of his orders (39 % became 74 %).
    if (shard.Owns(job++)) {
        Trial with; with.extra = {"boon_second_rank"}; int one = 0, other = 0; const int each = kSlowBuild ? 4 : 400;
        one = Fight(As(volley), 900000 + 1, 900000 + each, with).wins; other = Fight(As(volley), 900000 + 1, 900000 + each).wins;
        std::printf("  always the volley: %d of %d with the second round, %d without\n", one, each, other); if (!kSlowBuild) CHECK((one - other) * 100 <= each * 8);
    }
    return Report("combat_boon_boss_ch5");
}
