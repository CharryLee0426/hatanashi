// Prints one line of hashes for every seed: whole fights, whole runs of chapter 1 and the saves they leave. It is no test by itself:
// Tools/QA/compare_replays.py builds it once with the sources and data of an older commit and once with the present ones, and compares.
//   replay_hashes <first seed> <number of seeds>
#include "Chapter.h"
#include "Hash.h"
#include <memory>
using namespace chapter;

namespace {

struct Everything : Hash {
    using Hash::Add;
    void Add(const BrainMemory& m) { Add(m.nextThink); Add(m.step); Add(m.timer); Add(m.bossPhase); Add(m.lastPosition); Add(std::int32_t{m.chargeLanded}); Add(m.mechanicState); }
    void Add(const Sim& s) {
        for (const Fighter& f : s.world.Fighters()) {
            Add(f.def.id); Add(static_cast<std::int32_t>(f.team)); Add(f.position); Add(f.facing); Add(f.desiredVelocity); Add(f.health); Add(f.posture); Add(f.stamina);
            Add(static_cast<std::int32_t>(f.phase)); Add(f.phaseTick); Add(f.hitstop); Add(f.moveIndex); Add(f.staggerImmune);
        }
        for (const Projectile& p : s.world.Projectiles()) { Add(p.id); Add(p.position); Add(p.velocity); }
        for (const CombatEvent& e : s.world.Events()) { Add(static_cast<std::int32_t>(e.outcome)); Add(e.attacker); Add(e.target); Add(e.moveId); Add(e.damage); }
        for (const Actor& a : s.enemies) Add(a.memory);
        Add(s.boss); Add(s.tokens.InUse());
    }
};

// Half a minute against every enemy of the chapter at once, or against Gonzo, by somebody who knows what he does.
std::uint64_t Fight(std::uint64_t seed, bool boss) {
    Everything hash;
    Sim s(seed, 2, HeroOf(seed % 5 < 2 ? Rank::Peasant : Rank::Ashigaru, 5000), {-3, 0});
    if (boss) s.AddGonzo({4, 0});
    else s.AddRing({kSwarmer, kSwarmer, kSpear, kCharger, kArcher, kArcher}, 6.0f);
    Hand hand(seed % 2 ? kLate : kPerfect, seed * 31, {}, true, kStyles[seed / 3 % 4]);
    for (int i = 0; i < 30 * 60; ++i) { s.Step(hand(s)); hash.Add(s); }
    return hash.value;
}

// The same by somebody who presses whatever comes to hand, with the moves of each kit in turn: this also parries, chains and wastes breath.
std::uint64_t Mash(std::uint64_t seed) {
    Everything hash;
    const KitDef& kit = Data().kits[seed % 3];                                                  // the three that chapter 1 had
    Rng rng(seed * 977);
    Sim s(seed, 2, HeroOf(kit.rank, 5000), {-3, 0});
    if (seed % 2) s.AddGonzo({4, 0});
    s.AddRing({kSwarmer, kSpear, kCharger, kArcher}, 5.0f);
    const std::string* const moves[] = {&kit.light, &kit.light, &kit.thrust, &kit.heavy};
    Command held;
    for (int i = 0; i < 30 * 60; ++i) {
        if (i % 7 == 0) {
            const Vec2 way{rng.Unit() * 2 - 1, rng.Unit() * 2 - 1};
            const Fighter* near = Nearest(s);
            const Vec2 at = near && rng.Below(4) ? near->position - s.Hero().position : way;
            const std::uint32_t what = rng.Below(10);
            held = what < 4 ? Cut(at, *moves[rng.Below(4)]) : what < 6 ? Guard(at) : what < 7 ? Dodge(way) : what < 8 ? Command{CommandKind::Brace, at, {}} : what < 9 ? Lower() : Run(way);
        }
        s.Step(held);
        hash.Add(s);
    }
    return hash.value;
}

// Everything the director says on one walk through the chapter, without fights.
std::uint64_t Graph(std::uint64_t seed) {
    Everything hash;
    Profile profile;
    RunDirector director(Content(), profile);
    Rng choice(seed * 7);
    for (int run = 0; run < 2; ++run) {
        CHECK(director.Begin("ch1", choice.Next()).ok);
        for (;;) {
            const std::vector<RoomChoice> doors = director.Doors();
            for (const RoomChoice& door : doors) { hash.Add(door.roomId); hash.Add(static_cast<std::int32_t>(door.kind)); hash.Add(door.rewardPreview); }
            if (doors.empty()) break;
            CHECK(director.Enter(doors[choice.Below(static_cast<std::uint32_t>(doors.size()))].roomId).ok);
            for (const std::string& id : director.Spawns()) hash.Add(id);
            for (const std::string& clue : Room(Content(), profile.run.roomId).clueFlags) if (Room(Content(), profile.run.roomId).kind != RoomKind::Hidden) CHECK(director.FindClue(clue).ok);
            const std::vector<BoonDef> offers = director.Offers();
            for (const BoonDef& boon : offers) { hash.Add(boon.id); hash.Add(director.Price(boon)); }
            if (!offers.empty() && director.Price(offers[0]) <= profile.run.coins) CHECK(director.Take(offers[choice.Below(static_cast<std::uint32_t>(offers.size()))].id).ok || profile.run.coins < 200);
            const FighterDef hero = director.ApplyBoons(HeroOf(profile.rank));
            hash.Add(hero.maxHealth); hash.Add(hero.maxStamina); hash.Add(hero.moveSpeed); hash.Add(hero.dodgeIFrames); hash.Add(hero.parryWindow);
            for (const MoveDef& move : hero.moves) { hash.Add(move.damage); hash.Add(move.postureDamage); }
        }
        if (run == 0) director.Die("enemy_archer"); else director.DefeatBoss(seed % 2 == 0);
        director.SyncClues();
    }
    return hash.value;
}

// What a save of chapter 1 gives back. Not the text of it: that names its version, and a later version writes more than an older one knows.
std::uint64_t Kept(const Profile& profile) {
    Everything hash;
    Profile p;
    CHECK(LoadProfile(SaveProfile(profile), p).ok);
    const auto all = [&](const std::vector<std::string>& list) { hash.Add(static_cast<std::int32_t>(list.size())); for (const std::string& s : list) hash.Add(s); };
    const auto seconds = [&](double v) { hash.Add(static_cast<std::int32_t>(v)); hash.Add(static_cast<float>(v - std::floor(v))); };
    hash.Add(static_cast<std::int32_t>(p.rank)); hash.Add(p.deaths); hash.Add(p.runs); all(p.flags); all(p.seenLines); all(p.unlockedChapters); seconds(p.sinceInputSeconds);
    for (const Profile::ChapterTime& t : p.times) { hash.Add(t.id); hash.Add(t.attempts); hash.Add(std::int32_t{t.cleared}); for (const double v : {t.activeSeconds, t.idleSeconds, t.hiddenSeconds, t.pendingActive, t.pendingHidden}) seconds(v); }
    hash.Add(std::to_string(p.run.seed)); hash.Add(p.run.chapterId); hash.Add(p.run.roomId); hash.Add(p.run.depth); hash.Add(p.run.health); hash.Add(p.run.coins); hash.Add(std::int32_t{p.run.active}); hash.Add(std::int32_t{p.run.rewardTaken}); hash.Add(p.run.activeTicks); seconds(p.run.pendingTicks);
    all(p.run.boons); all(p.run.foundClues); all(p.run.visitedRooms);
    hash.Add(p.lastRun.chapterId); hash.Add(p.lastRun.killedBy); hash.Add(p.lastRun.depth); hash.Add(std::int32_t{p.lastRun.victory}); hash.Add(p.lastRun.activeTicks); all(p.lastRun.foundClues);
    return hash.value;
}

// Two runs in a row by one player who owns two boons from the start, so that every boon has its turn. Every step of every fight counts.
std::pair<std::uint64_t, std::uint64_t> Runs(std::uint64_t seed) {
    Everything hash, saves;
    const Skill& skill = seed % 3 == 0 ? kPerfect : seed % 3 == 1 ? kLate : kMiddling;
    const Style style = kStyles[seed % 4];
    std::unique_ptr<Hand> hand;
    Player* self = nullptr;
    Rng rng(seed * 131);
    Player player(skill, seed, style, [&](Sim& s) {
        if (s.world.Now() == 0) hand = std::make_unique<Hand>(skill, rng.Next(), self->profile.run.boons, seed % 2 == 0, style);
        hash.Add(s);
        return (*hand)(s);
    });
    self = &player;
    if (seed % 5 >= 3) player.profile.rank = Rank::Ashigaru;
    const std::size_t boons = Content().boons.size();
    for (int run = 0; run < 2; ++run) {
        const std::vector<std::string> own{Content().boons[(seed * 2 + static_cast<std::size_t>(run)) % boons].id, Content().boons[(seed * 7 + 5) % boons].id};
        const RunLog log = player.PlayRun(own[0] == own[1] ? std::vector<std::string>{own[0]} : own);
        for (const Visit& visit : log.visits) { hash.Add(visit.room); hash.Add(visit.depth); hash.Add(visit.fight.ticks); hash.Add(visit.fight.lost); }
        for (const std::string& boon : log.boons) hash.Add(boon);
        hash.Add(log.lines); hash.Add(log.characters); hash.Add(log.killer);
        saves.Add(std::to_string(Kept(player.profile)));
    }
    return {hash.value, saves.value};
}

}  // namespace

int main(int argc, char** argv) {
    const std::uint64_t first = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1, count = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 1;
    for (std::uint64_t seed = first; seed < first + count; ++seed) {
        const auto [runs, saves] = Runs(seed);
        std::printf("%llu mob=%016llx gonzo=%016llx mash=%016llx doors=%016llx runs=%016llx saves=%016llx\n", static_cast<unsigned long long>(seed), static_cast<unsigned long long>(Fight(seed, false)), static_cast<unsigned long long>(Fight(seed, true)),
            static_cast<unsigned long long>(Mash(seed)), static_cast<unsigned long long>(Graph(seed)), static_cast<unsigned long long>(runs), static_cast<unsigned long long>(saves));
    }
    return g_failures ? 1 : 0;
}
