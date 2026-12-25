// Every two and every three boons of which one belongs to the samurai, in a crowd out of all three chapters; he parries much. What is asked is what
// test_combat_boon_pairs.cpp asks: nothing goes on for ever, grows with time or multiplies without bound.
// Shards: 4
#include "Brawl.h"
using namespace brawl;

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int ticks = argc > 3 ? std::max(60, std::atoi(argv[3])) : 1500;
    FighterDef hero = HeroIn(Three().content, "ch3", Rank::Samurai);
    hero.maxHealth = 1100.0f;
    const Together all = TryAll({Three().content, "ch3", hero, Kit(Rank::Samurai), {"enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_duelist", "enemy_ambusher",
        "enemy_grappler", "enemy_archer", "enemy_bomber", "enemy_charger", "enemy_shield_bearer", "enemy_musketeer"}, true, "ch3"}, shard, ticks);
    CHECK(all.quiet && all.most <= 64 && all.fires <= 24 && all.after <= 700);
    CHECK(all.biggest <= 9.0f && all.times <= 4.0 && all.grows <= 4.0);
    CHECK(all.parries >= 3);                                                                // or it would say nothing about these boons
    return Report("combat_boon_pairs_ch3");
}
