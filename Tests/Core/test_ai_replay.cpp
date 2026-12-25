// The same seed must give the same fight on every compiler and platform, so the hash of one long replay is written down here.
#include "Bots.h"
#include "Hash.h"
using namespace room;

namespace {

// Changes with every change to the rules, the brains or the data of chapter 1. When that is intended, copy the new value from
// the output, and check it with another compiler or optimisation level first.
constexpr std::uint64_t kReplay = 0xef96bd5939ce6c04ull;

struct FightHash : Hash {
    using Hash::Add;
    void Add(const BrainMemory& m) { Add(m.nextThink); Add(m.step); Add(m.timer); Add(m.bossPhase); Add(m.lastPosition); Add(std::int32_t{m.chargeLanded}); for (const char c : m.mechanicState) Add(static_cast<std::int32_t>(c)); }
};
std::uint64_t Replay(std::uint64_t seed) {
    FightHash hash;
    const auto record = [&](Sim& s, const Bot& bot) {
        for (int i = 0; i < 60 * 60; ++i) {
            s.Step(bot(s));
            for (const Fighter& f : s.world.Fighters()) { hash.Add(f.position); hash.Add(f.facing); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina); hash.Add(static_cast<std::int32_t>(f.phase)); hash.Add(f.phaseTick); }
            for (const Projectile& p : s.world.Projectiles()) hash.Add(p.position);
            for (const Actor& a : s.enemies) hash.Add(a.memory);
            hash.Add(s.boss); hash.Add(s.tokens.InUse());
        }
    };
    Sim mob(seed, 2, HeroOf(Rank::Peasant, 5000)); mob.AddRing({kSwarmer, kSwarmer, kSpear, kCharger, kArcher, kArcher}, 6.0f);
    record(mob, PunishRecovery);
    Sim duel(seed, 2, HeroOf(Rank::Peasant, 5000), {-3, 0}); duel.AddGonzo({4, 0});
    record(duel, Lure);
    return hash.value;
}

}  // namespace

int main() {
    const std::uint64_t first = Replay(11);
    CHECK(first == Replay(11));
    CHECK(first != Replay(12));
    CHECK(first == kReplay);
    std::printf("  replay hash 0x%016llx\n", static_cast<unsigned long long>(first));
    return Report("ai_replay");
}
