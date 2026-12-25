// Every two and every three boons of which one belongs to the general, in a crowd out of the first three chapters. He gives an order every two seconds, never runs out
// of them, and plants his banner between them. What is asked is what test_combat_boon_pairs.cpp asks: nothing goes on for ever, grows with time or multiplies without bound.
// Shards: 2
#include "Brawl.h"
#include "BotsOrders.h"
#include "Chapter5.h"
using namespace brawl;

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int ticks = argc > 3 ? std::max(60, std::atoi(argv[3])) : 900;
    FighterDef hero = HeroIn(Five().content, "ch5", Rank::Taisho);
    CHECK(hero.canOrder && hero.canPlant);
    hero.maxHealth = 1100.0f;
    hero.banner.fallCooldown = 60;                                                          // as in chapter 4
    for (MoveDef& move : hero.moves) for (const std::string* id : {&hero.orders.volleyMove, &hero.orders.chargeMove, &hero.orders.shieldMove}) if (move.id == *id) move.startup = 2;       // nobody gets through twenty ticks unhurt here
    Stage stage{Five().content, "ch5", hero, Kit(Rank::Taisho), {"enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_duelist",
        "enemy_ambusher", "enemy_archer", "enemy_bomber", "enemy_charger", "enemy_shield_bearer", "enemy_musketeer"}, false, "ch5", true};
    for (const std::string& id : orders::Nine()) stage.men.push_back(Enemy4(id).fighter);
    const Together all = TryAll(stage, shard, ticks);
    CHECK(all.quiet && all.most <= 64 && all.fires <= 24 && all.after <= 1200);
    CHECK(all.biggest <= 9.0f && all.times <= 4.0 && all.grows <= 4.0);
    CHECK(all.given >= 2 && all.planted >= 1);                                              // or it would say nothing about these boons
    return Report("combat_boon_pairs_ch5");
}
