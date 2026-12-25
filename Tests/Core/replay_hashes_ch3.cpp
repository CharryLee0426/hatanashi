// The same as replay_hashes.cpp for chapter 3: careers from the first run on until the chapter is cleared, with their fights, doors, boons and the
// saves they leave; the twins tick by tick against whoever comes the first time and against a hatamoto who has come back; and the two rooms with a
// goal of their own, the bell and the nameless mound, tick by tick. Tools/QA/compare_replays.py --chapter 3 builds it.
//   replay_hashes_ch3 <first seed> <number of seeds>
#include "BoonsCh3.h"
#include "BotsTwins.h"
#include "Hash.h"
#include <deque>
using namespace room;

namespace {

struct Everything : Hash {
    using Hash::Add;
    void Add(const CombatWorld& w) {
        for (const Fighter& f : w.Fighters()) {
            Add(f.def.id); Add(static_cast<std::int32_t>(f.team)); Add(f.position); Add(f.facing); Add(f.desiredVelocity); Add(f.health); Add(f.posture); Add(f.stamina);
            Add(static_cast<std::int32_t>(f.phase)); Add(f.phaseTick); Add(f.hitstop); Add(f.moveIndex); Add(f.staggerImmune); Add(std::int32_t{f.out}); Add(std::int32_t{f.unseen}); Add(f.slowTicks); Add(f.holdTicks); Add(f.coverHits);
        }
        for (const Projectile& p : w.Projectiles()) { Add(p.id); Add(p.position); Add(p.velocity); }
        for (const CombatEvent& e : w.Events()) { Add(static_cast<std::int32_t>(e.outcome)); Add(e.attacker); Add(e.target); Add(e.moveId); Add(e.damage); }
        for (const Hazard& h : w.Hazards()) { Add(h.age); Add(h.def.from); Add(h.def.to); }
        for (const Prop& p : w.Props()) { Add(p.def.tag); Add(p.position); Add(p.hitsLeft); Add(p.worn); }
        Add(static_cast<std::int32_t>(w.WorldEvents().size()));
    }
    void Add(const std::vector<std::string>& list) { Add(static_cast<std::int32_t>(list.size())); for (const std::string& id : list) Add(id); }
    void Add(double x) { Add(static_cast<float>(x)); }
};

struct { int runs = 0, atTheDoor = 0, cleared = 0, twins = 0, lastPhase = 0, bells = 0, silent = 0, seated = 0, mounds = 0, done = 0; } seen;       // told on stderr: whether the seeds reach what they are there for

constexpr Tick kTwinsTooLong = 7 * 60 * 60, kGoalTooLong = 150 * 60;

// What the save gives back, and not its text: a later version may write more than an older one knows.
void AddSave(Everything& saves, const Profile& profile) {
    Profile kept;
    CHECK(LoadProfile(SaveProfile(profile), kept).ok);
    saves.Add(kept.deaths); saves.Add(kept.runs); saves.Add(static_cast<std::int32_t>(kept.rank)); saves.Add(kept.run.coins); saves.Add(kept.run.health); saves.Add(kept.run.roomId); saves.Add(kept.run.depth); saves.Add(kept.run.paces);
    saves.Add(kept.run.risk); saves.Add(kept.run.group); saves.Add(kept.lastRun.killedBy); saves.Add(std::int32_t{kept.lastRun.victory});
    for (const auto* list : {&kept.flags, &kept.seenLines, &kept.unlockedChapters, &kept.metEnemies, &kept.seenRooms, &kept.seenGroups, &kept.run.boons, &kept.run.foundClues, &kept.run.visitedRooms}) saves.Add(*list);
    for (const auto& [chapter, phases] : kept.bossPhasesPassed) { saves.Add(chapter); saves.Add(phases); }
    for (const Profile::ChapterTime& t : kept.times) { saves.Add(t.id); saves.Add(t.attempts); saves.Add(std::int32_t{t.cleared}); saves.Add(t.activeSeconds); }
}

// Five runs at most. The clue at the ferry comes with the second, so from then on the mound is open to some of them.
std::pair<std::uint64_t, std::uint64_t> Careers(std::uint64_t seed) {
    Everything hash, saves;
    Profile profile = Samurai();
    Rng dice(seed * 104729 + 71);
    const moon::Fencer skill = seed % 3 == 0 ? moon::kSteady : seed % 3 == 1 ? moon::Waiting(moon::kMiddling) : moon::kShaky;
    const std::string school = seed % 2 ? "" : "月刃";
    const moon::Choice choose = [&](const std::vector<BoonDef>& offers, Rng& rng) { return moon::OfSchool(school, offers, rng); };
    for (int run = 1; run <= 5; ++run) {
        if (run == 2) { profile.SetFlag("clue_ch3_marching_count"); profile.SetFlag("clue_ch3_red_thread"); }
        const moon::Trip trip = moon::Walk(dice.Next(), skill, {}, choose, seed % 4 != 3 && run > 1, school, &profile);
        hash.Add(trip.rooms); hash.Add(trip.fights); hash.Add(trip.parried); hash.Add(trip.lost); hash.Add(trip.health); hash.Add(trip.killer); hash.Add(trip.boons);
        RunDirector director(Three().content, profile);
        director.SetBaseHealth(Kit(Rank::Samurai).maxHealth);
        AddSave(saves, profile);
        ++seen.runs; seen.atTheDoor += trip.atTheDoor;
        bool won = false;
        if (trip.atTheDoor) {
            twins::Court s(dice.Next(), director.ApplyBoons(twins::Hero()));
            s.world.FindMutable(s.player)->health = profile.run.health;
            BoonEffects effects(Three().content, profile.run);
            effects.EnterRoom(s.world, s.player);
            twins::Soldier bot(twins::Reacts(twins::PairParry()), dice.Next());
            int passed = 0;
            for (Tick tick = 0; tick < kTwinsTooLong && !s.Down() && s.Hero().phase != Phase::Dead; ++tick) { s.Step(bot(s)); while (passed < s.Stage()) director.PassBossPhase(passed++); }
            won = s.Down() && s.Hero().phase != Phase::Dead;
            hash.Add(s.world);
            hash.Add(std::int32_t{won});
        }
        const RunSummary last = won ? director.DefeatBoss() : director.Die(trip.atTheDoor ? "boss_nozomi" : trip.killer);
        hash.Add(last.killedBy); hash.Add(last.depth); hash.Add(last.foundClues);
        AddSave(saves, profile);
        seen.cleared += won;
        if (won) break;
    }
    return {hash.value, saves.value};
}

std::uint64_t Twins(std::uint64_t seed, bool hatamoto) {
    Everything hash;
    FighterDef hero = hatamoto ? HeroIn(Three().content, "ch3", Rank::Hatamoto) : twins::Hero();
    hash.Add(hero.maxHealth); hash.Add(static_cast<std::int32_t>(hero.moves.size())); hash.Add(hero.parryWindow);
    hero.maxHealth += static_cast<float>(seed % 3) * 200.0f;                                    // or few would see the last phase
    twins::Court s(seed * 31 + 5, hero);
    twins::Soldier bot(hatamoto ? twins::Reacts(twins::PairParry()) : twins::FirstTime(), seed * 7 + 3);
    for (Tick tick = 0; tick < 150 * 60 && !s.Down() && s.Hero().phase != Phase::Dead; ++tick) { s.Step(bot(s)); hash.Add(s.world); }
    ++seen.twins; seen.lastPhase += s.Stage() == 2;
    return hash.value;
}

// The outer gallery with its bell, or the nameless mound: the engine's part of it is played here, and the man with the sword of BotsCh3.h fights.
// In the mound he goes behind the stake of whoever he has chosen and strikes when that one comes there.
std::uint64_t Goal(std::uint64_t seed, bool mound) {
    Everything hash;
    using Kind = EncounterEvent::Kind;
    const RoomDef& room = RoomIn(Three().content, 2, mound ? "room_ch3_nameless_mound" : "room_ch3_ledger_outer");
    ch3::Plan place = mound ? ch3::Plan() : ch3::PlanOf(room.id);
    if (mound) {
        place.edge = seed % 2 ? 32.0f : 11.5f; place.start = {seed % 2 ? -29.0f : -8.5f, 0}; place.spawns = career::Ring(10);
        if (seed % 2) place.points.push_back({"pace", 0, {-29, 0}, {1, 0}, 0.6f});               // the slope: 37 steps before anybody comes
        place.points.push_back({"stand", 0, {-3, 0}, {1, 0}, 1.5f});
        for (int i = 0; i < 7; ++i) { const float at = 0.5f + 0.9f * static_cast<float>(i); place.points.push_back({"stake", i, Vec2{std::cos(at), std::sin(at)} * 5.6f, {-1, 0}, 0.15f}); }
    } else place.points.push_back({"bell", 0, {3, 7.5f}, {0, -1}, 1.0f});
    ch3::Field s(place, seed * 131 + 9, ch3::Hero(mound ? 4000.0f : 260.0f), 2);
    EncounterDirector director;
    const std::vector<std::string>& group = room.groups[seed % room.groups.size()];
    director.Start(room.encounter, place.points, group, Three().content.threatCosts, seed * 17 + 1);
    CHECK(director.State().running);
    if (!ReplacesPlan(room.encounter.kind)) for (const std::string& id : group) s.Enter(id);
    seen.mounds += mound;
    ch3::Swordsman man(seed * 7 + 11, {}, {});
    std::set<FighterId> sits;
    bool walks = mound && seed % 2;
    const auto join = [&](const std::string& id, int point) {
        EnemyDef def = ch3::Foe(id);
        if (point >= 0) director.Shape(def.fighter);
        const Vec2 at = place.spawns[(static_cast<std::size_t>(point + 1) * 3 + s.enemies.size()) % place.spawns.size()];
        s.enemies.push_back({s.world.Add(def.fighter, Team::Enemy, at, s.Hero().position - at), def, {}});
        if (point >= 0) director.Joined(s.world, s.enemies.back().id, point);
    };
    const auto lead = [&]() -> Command {
        for (const Fighter& f : s.world.Fighters()) {
            const int point = f.team == Team::Enemy && InFight(f) ? director.PointOf(f.id) : -1;
            if (point < 0) continue;
            const Vec2 stake = place.points[static_cast<std::size_t>(point)].at;
            const Vec2 spot = f.def.id == kArcher ? f.position + Normalized(f.position - stake) * 2.5f : stake * 1.15f;        // an archer hops back, so he is driven there
            if (Length(f.position - stake) < room.encounter.radius) return Assault(s, f, Kit(Rank::Samurai).heavy);
            if (Length(s.Hero().position - spot) > 0.5f) return Run(spot - s.Hero().position);
            break;
        }
        return man(s);
    };
    const auto stops = [&]() -> Command {                                                        // every other one goes for the man who runs, and for nobody else
        for (const Fighter& f : s.world.Fighters()) if (seed % 2 && f.team == Team::Enemy && InFight(f) && director.Leads(f.id)) return Assault(s, f, Kit(Rank::Samurai).light);
        return man(s);
    };
    for (Tick tick = 0; tick < kGoalTooLong && s.Hero().phase != Phase::Dead; ++tick) {
        s.tokens.SetCapacity(AttackersAllowed(s.world, director.Calms() ? -1 : 0));
        s.world.Submit(s.player, walks ? Run({1, 0}) : mound ? lead() : stops());
        for (Actor& a : s.enemies) if (!sits.count(a.id)) s.world.Submit(a.id, director.Leads(a.id) ? director.Lead(s.world, a.id) : ThinkEnemy(a.def, a.memory, s.world, a.id, s.player, s.tokens, s.rng));
        s.world.Step(true);
        s.Collide();
        for (const EncounterEvent& e : director.Step(s.world, s.player)) {
            hash.Add(static_cast<std::int32_t>(e.kind)); hash.Add(e.point); hash.Add(e.count); hash.Add(e.who); hash.Add(std::int32_t{e.well}); hash.Add(e.enemies);
            if (e.kind == Kind::Opened) { walks = false; s.world.SetTransform(s.player, place.points[static_cast<std::size_t>(e.point)].at, {1, 0}); }
            seen.bells += e.kind == Kind::Bell; seen.silent += !mound && e.well; seen.seated += e.kind == Kind::Settled; seen.done += mound && e.kind == Kind::Done;
            if (e.kind == Kind::Settled) { CHECK(s.world.SitDown(e.who)); sits.insert(e.who); }
            if (e.kind == Kind::Comes || e.kind == Kind::Wave) for (const std::string& id : e.enemies) join(id, e.kind == Kind::Comes ? e.point : -1);
        }
        hash.Add(s.world);
        hash.Add(director.State().progress); hash.Add(director.State().reached); hash.Add(director.State().left);
        if (!director.State().running && std::none_of(s.world.Fighters().begin(), s.world.Fighters().end(), [](const Fighter& f) { return f.team == Team::Enemy && InFight(f); })) break;
    }
    return hash.value;
}

}  // namespace

int main(int argc, char** argv) {
    const std::uint64_t first = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1, count = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 1;
    const auto show = [](std::uint64_t value) { return static_cast<unsigned long long>(value); };
    for (std::uint64_t seed = first; seed < first + count; ++seed) {
        const auto [careers, saves] = Careers(seed);
        std::printf("%llu careers=%016llx saves=%016llx twins=%016llx hatamoto=%016llx bell=%016llx mound=%016llx\n", show(seed), show(careers), show(saves), show(Twins(seed, false)), show(Twins(seed, true)), show(Goal(seed, false)), show(Goal(seed, true)));
    }
    std::fprintf(stderr, "%d runs, %d at the door of the twins, %d cleared; %d fights with the twins, %d into the last phase; the bell rung %d and silent %d times; %d mounds, %d sat down, %d over\n",
        seen.runs, seen.atTheDoor, seen.cleared, seen.twins, seen.lastPhase, seen.bells, seen.silent, seen.mounds, seen.seated, seen.done);
    return g_failures ? 1 : 0;
}
