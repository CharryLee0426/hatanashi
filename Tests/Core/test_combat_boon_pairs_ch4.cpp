// Every two and every three boons of which one belongs to the hatamoto, in a crowd out of the first three chapters; he plants his banner, pulls it out and gives
// it up all the time. What is asked is what test_combat_boon_pairs.cpp asks: nothing goes on for ever, grows with time or multiplies without bound. The monk and
// the drummer are not in the crowd: their numbers are not in the game yet.
// Shards: 4
#include "Brawl.h"
#include "Chapter4.h"
using namespace brawl;

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int ticks = argc > 3 ? std::max(60, std::atoi(argv[3])) : 1500;
    FighterDef hero = HeroIn(Four().content, "ch4", Rank::Hatamoto);
    CHECK(hero.canPlant && hero.banner.hits > 0);
    hero.maxHealth = 1100.0f;
    hero.banner.fallCooldown = 60;                                                          // in this crowd it falls at once, and a scene is as long as two waits: he gets it back sooner
    const Together all = TryAll({Four().content, "ch4", hero, Kit(Rank::Hatamoto), {"enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_duelist",
        "enemy_ambusher", "enemy_archer", "enemy_bomber", "enemy_charger", "enemy_shield_bearer", "enemy_musketeer"}, false, "ch4", true}, shard, ticks);
    CHECK(all.quiet && all.most <= 64 && all.fires <= 24 && all.after <= 700);
    CHECK(all.biggest <= 9.0f && all.times <= 4.0 && all.grows <= 4.0);
    CHECK(all.planted >= 2);                                                                // or it would say nothing about these boons
    return Report("combat_boon_pairs_ch4");
}
