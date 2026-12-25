// 未刨之桩 and the last phase of the twins. Whoever strikes into the empty beat is caught in the middle of his own blow and broken: that is how the fight
// teaches him to wait. A boon that takes the break away answered it for him: with 共业 or 劈木 beside it, 27 of 100 such fights were won, and 25 is the most
// that DESIGN.md 4.2 allows any pair. Since it does not work against a boss while he is striking, it changes nothing for him (3000 fights each: 8.7 and 10.8
// of 100, with it and without it). 借刃 pays for a short window, and most of all when something else strikes along: those two pairs are the best that a hand
// without patience can have (18 and 21 of 100), so they are asked for that same line. Other seeds than test_boss_twins, which goes through every boon alone.
// Shards: 4
#if __has_include("BotsTwins.h")
#include "BotsTwins.h"

int main(int argc, char** argv) {
    using namespace twins;
    const Shard shard(argc, argv);
    const int fights = argc > 3 ? std::max(1, std::atoi(argv[3])) : 400;
    const std::vector<std::string> beside[] = {{"boon_grudge_mark", "boon_shared_wound"}, {"boon_split_guard"}};
    int job = 0;
    for (const std::vector<std::string>& other : beside) {
        if (!shard.Owns(job++)) continue;
        int wins[2] = {0, 0};
        for (const int stake : {0, 1}) {
            Trial t; t.extra = other;
            if (stake) t.extra.push_back("boon_unplaned_stake");
            const Tally r = Fight(As(IntoTheEmpty(Reacts(PairParry()))), 300001, 300000 + fights, t);
            CHECK(r.fights == fights); wins[stake] = r.wins;
        }
        std::printf("  strikes into the empty beat, with %s: wins %d of %d fights, with 未刨之桩 as well %d\n", other.back().c_str(), wins[0], fights, wins[1]);
        CHECK(wins[1] <= fights / 4);
        CHECK(wins[1] <= wins[0] + fights / 20);
    }
    for (const std::vector<std::string>& pair : {std::vector<std::string>{"boon_rooted", "boon_moon_debt"}, {"boon_grudge_mark", "boon_shared_wound", "boon_moon_debt"}}) {
        if (!shard.Owns(job++)) continue;
        Trial t; t.extra = pair;
        const Tally r = Fight(As(IntoTheEmpty(Reacts(PairParry()))), 300001, 300000 + fights, t);
        std::printf("  strikes into the empty beat, with %s and 借刃: wins %d of %d fights\n", pair[pair.size() - 2].c_str(), r.wins, r.fights);
        CHECK(r.fights == fights && r.wins * 4 <= fights);
    }
    return Report("combat_boon_twins_ch3");
}
#else
#include "Check.h"
int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    std::printf("  the twins do not think yet: nobody to fight\n");
    return Report("combat_boon_twins_ch3");
}
#endif
