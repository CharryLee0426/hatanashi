// The same as replay_hashes.cpp for chapter 2: whole careers from the first run on until the chapter is cleared, with the saves they leave, and
// Gensai tick by tick against whoever comes the first time and against somebody who parries. Tools/QA/compare_replays.py --chapter 2 builds it.
//   replay_hashes_ch2 <first seed> <number of seeds>
#include "Chapter2.h"
#include "Hash.h"
using namespace career;

namespace {

struct Everything : Hash {
    using Hash::Add;
    void Add(const CombatWorld& w) {
        for (const Fighter& f : w.Fighters()) {
            Add(f.def.id); Add(static_cast<std::int32_t>(f.team)); Add(f.position); Add(f.facing); Add(f.desiredVelocity); Add(f.health); Add(f.posture); Add(f.stamina);
            Add(static_cast<std::int32_t>(f.phase)); Add(f.phaseTick); Add(f.hitstop); Add(f.moveIndex); Add(f.staggerImmune); Add(std::int32_t{f.out}); Add(f.slowTicks); Add(f.coverHits);
        }
        for (const Projectile& p : w.Projectiles()) { Add(p.id); Add(p.position); Add(p.velocity); }
        for (const CombatEvent& e : w.Events()) { Add(static_cast<std::int32_t>(e.outcome)); Add(e.attacker); Add(e.target); Add(e.moveId); Add(e.damage); }
        for (const Hazard& h : w.Hazards()) { Add(h.age); Add(h.def.from); Add(h.def.to); }
        for (const Prop& p : w.Props()) { Add(p.def.tag); Add(p.def.at); Add(p.hitsLeft); Add(p.worn); }
        Add(static_cast<std::int32_t>(w.WorldEvents().size()));
    }
};

std::pair<std::uint64_t, std::uint64_t> Careers(std::uint64_t seed) {
    Everything hash, saves;
    Career one(seed % 3 == 0 ? kCareful : seed % 3 == 1 ? kAverage : kWeakest, seed * 104729 + 71);
    for (int run = 0; run < 6; ++run) {
        const RunLog log = one.PlayRun();
        for (const Visit& v : log.visits) {
            hash.Add(v.room); hash.Add(v.risk); hash.Add(v.group); hash.Add(v.health); hash.Add(v.fight.ticks); hash.Add(v.fight.calm); hash.Add(v.fight.lost); hash.Add(v.fight.bossLeft); hash.Add(v.fight.killer);
            for (const std::string& enemy : v.enemies) hash.Add(enemy);
        }
        for (const std::string& boon : log.boons) hash.Add(boon);
        hash.Add(static_cast<float>(log.seconds));
        // What the save gives back, and not its text: a later version may write more than an older one knows.
        Profile kept;
        CHECK(LoadProfile(SaveProfile(one.profile), kept).ok);
        saves.Add(kept.deaths); saves.Add(kept.runs); saves.Add(static_cast<std::int32_t>(kept.rank)); saves.Add(kept.run.coins); saves.Add(kept.run.health); saves.Add(kept.run.roomId); saves.Add(kept.lastRun.killedBy);
        for (const auto* list : {&kept.flags, &kept.seenLines, &kept.unlockedChapters, &kept.metEnemies, &kept.run.boons, &kept.run.foundClues, &kept.run.visitedRooms}) { saves.Add(static_cast<std::int32_t>(list->size())); for (const std::string& id : *list) saves.Add(id); }
        for (const Profile::ChapterTime& t : kept.times) { saves.Add(t.id); saves.Add(t.attempts); saves.Add(std::int32_t{t.cleared}); saves.Add(static_cast<float>(t.activeSeconds)); }
        if (log.cleared) break;
    }
    return {hash.value, saves.value};
}

// Two minutes at most. `parries`: a samurai who comes back with both, the spear that the soldier knows and his own blade, and raises his guard
// whenever he feels like it.
std::uint64_t Gensai(std::uint64_t seed, bool parries) {
    Everything hash;
    FighterDef hero = HeroOf(parries ? Rank::Samurai : Rank::Ashigaru, 400);
    if (parries) for (const MoveDef& move : HeroOf(Rank::Ashigaru).moves) if (std::none_of(hero.moves.begin(), hero.moves.end(), [&](const MoveDef& own) { return own.id == move.id; })) hero.moves.push_back(move);
    gensai::Platform s(seed * 31 + 5, hero);
    gensai::Habits habits = gensai::FirstTime();
    habits.eyes = {"x", 15, 30, 0.1f};
    gensai::Soldier bot(habits, seed * 7 + 3);
    Rng rng(seed * 13);
    const std::string blade = Kit(Rank::Samurai).light;
    for (int tick = 0; tick < 120 * 60 && s.Boss().phase != Phase::Dead && s.Hero().phase != Phase::Dead; ++tick) {
        Command command = bot(s);
        if (parries && rng.Below(6) == 0) command = rng.Below(2) ? Guard(s.Boss().position - s.Hero().position) : Lower();
        if (parries && command.moveId == Kit(Rank::Ashigaru).light && rng.Below(2)) command.moveId = blade;
        s.Step(command);
        hash.Add(s.world);
    }
    return hash.value;
}

}  // namespace

int main(int argc, char** argv) {
    const std::uint64_t first = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1, count = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 1;
    for (std::uint64_t seed = first; seed < first + count; ++seed) {
        const auto [careers, saves] = Careers(seed);
        std::printf("%llu careers=%016llx saves=%016llx gensai=%016llx samurai=%016llx\n", static_cast<unsigned long long>(seed), static_cast<unsigned long long>(careers), static_cast<unsigned long long>(saves),
            static_cast<unsigned long long>(Gensai(seed, false)), static_cast<unsigned long long>(Gensai(seed, true)));
    }
    return g_failures ? 1 : 0;
}
