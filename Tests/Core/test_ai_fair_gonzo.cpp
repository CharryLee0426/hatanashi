// Nobody may win by doing one thing, second half: every phase of Gonzo's fight, each from the health at which it begins to
// the health at which the next one does, begun from 3 to 10 m.
// Shards: 6
#include "Bots.h"
using namespace room;

namespace {

constexpr int kSeeds = 60;

void Gonzo(int phase, float distance) {
    const auto play = [&](const Bot& bot, Rank rank = Rank::Peasant) { return PlayPhase(phase, bot, kSeeds, 180, rank, distance); };
    const Score lure = play(Lure), open = play(FightInTheOpen);
    std::printf("gonzo, phase %d from %.0f m\n", phase + 1, static_cast<double>(distance)); Show("answers what it sees, at the palisade", lure); Show("answers what it sees, in the open", open);
    CHECK(lure.wins >= kSeeds * 9 / 10 && lure.lost < 35);
    for (const Named& n : OneThing()) {
        const Score s = play(n.bot, n.rank);
        // One phase is a third of his health, so whoever pays more than 35 for each of them does not live to the end. A few lucky runs are fine.
        const bool fails = s.flawless * 20 <= kSeeds && (s.wins * 5 <= kSeeds || (s.unhurt == 0 && s.lost > 35 && s.lost > 1.8f * lure.lost));
        CHECK(fails);
        if (!fails) Show(n.name, s);
        if (n.name == "only guard") CHECK(s.unhurt == 0 && s.deaths == kSeeds);
    }
    // Even perfect timing does not help whoever only knows how to dodge.
    const Score dodge = play(DodgeWell);
    Show("dodges perfectly, but only dodges", dodge);
    CHECK(dodge.unhurt * 20 <= kSeeds && dodge.lost > 1.8f * lure.lost);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    for (int job = 0; job < 24; ++job) if (shard.Owns(job)) Gonzo(job % 3, static_cast<float>(3 + job / 3));
    return Report("ai_fair_gonzo");
}
