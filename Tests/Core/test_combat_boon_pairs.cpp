// Every two and every three boons together, in a crowd out of chapters 1 and 2 with pots, kegs, covers and volleys: nothing that one of them
// sets off in another goes on for ever, grows with time or multiplies without bound. How strong a build is in a real room is not measured
// here (test_combat_boon_worth.cpp); nobody in this crowd means anything by what he does.
// Shards: 8
#include "Brawl.h"
#include "Shipped2.h"
using namespace brawl;

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int ticks = argc > 3 ? std::max(60, std::atoi(argv[3])) : 1800;
    const Together all = TryAll({Both(), "ch2", HeroOf(Rank::Ashigaru, 1100.0f), Kit(Rank::Ashigaru), {"enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger",
        "enemy_archer", "enemy_musketeer", "enemy_bomber", "enemy_bomber", "enemy_shield_bearer", "enemy_charger"}}, shard, ticks);
    // Twice what was seen when this was written, or a little more: so far from the limits means that something has begun to feed itself.
    // The biggest blow is only what this crowd lets happen. All that can come together at once is 9.1 times the move (test_combat_boons_ch2.cpp).
    CHECK(all.quiet && all.most <= 64 && all.fires <= 24 && all.after <= 700);
    CHECK(all.biggest <= 9.0f && all.times <= 4.0 && all.grows <= 4.0);
    return Report("combat_boon_pairs");
}
