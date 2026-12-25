// The same as replay_hashes.cpp for chapter 4: whole careers, from the first run on until Higaki has fallen, with their doors, groups, fights, boons and the saves
// they leave; the three rooms with a goal of their own, the banner that is held, the small banner that is taken and the ferry, tick by tick with everybody's
// brain and both of his hands; and Higaki tick by tick, against whoever meets him for the first time and against whoever knows him.
// Tools/QA/compare_replays.py --chapter 4 builds it.
//   replay_hashes_ch4 <first seed> <number of seeds>
#include "Career4.h"
#include "Hash.h"
using namespace room;

namespace {

struct Everything : Hash {
    using Hash::Add;
    void Add(double x) { Add(static_cast<float>(x)); }
    void Add(const std::vector<std::string>& list) { Add(static_cast<std::int32_t>(list.size())); for (const std::string& id : list) Add(id); }
    void Add(const CombatWorld& w) {
        for (const Fighter& f : w.Fighters()) {
            Add(f.def.id); Add(f.name); Add(static_cast<std::int32_t>(f.team)); Add(f.position); Add(f.facing); Add(f.desiredVelocity); Add(f.health); Add(f.posture); Add(f.stamina);
            Add(static_cast<std::int32_t>(f.phase)); Add(f.phaseTick); Add(f.hitstop); Add(f.moveIndex); Add(f.staggerImmune); Add(std::int32_t{f.out}); Add(std::int32_t{f.unseen}); Add(f.slowTicks); Add(f.holdTicks); Add(f.coverHits);
            Add(std::int32_t{f.seated}); Add(f.holding); Add(f.plant.wait); Add(f.plant.held); Add(f.gains.staminaRegen); Add(f.gains.guardShare); Add(f.gains.postureShare); Add(std::string(w.Seated(f.id)));
        }
        for (const Projectile& p : w.Projectiles()) { Add(p.id); Add(p.position); Add(p.velocity); }
        for (const CombatEvent& e : w.Events()) { Add(static_cast<std::int32_t>(e.outcome)); Add(e.attacker); Add(e.target); Add(e.moveId); Add(e.damage); }
        for (const WorldEvent& e : w.WorldEvents()) { Add(static_cast<std::int32_t>(e.kind)); Add(e.who); Add(e.thing); Add(e.id); Add(e.at); }
        for (const Hazard& h : w.Hazards()) { Add(h.age); Add(h.def.from); Add(h.def.to); }
        for (const Prop& p : w.Props()) { Add(p.def.tag); Add(p.position); Add(p.hitsLeft); Add(p.worn); Add(std::int32_t{p.given}); }
        if (const FieldState* field = w.Field()) { Add(static_cast<std::int32_t>(field->owner)); Add(field->progress); Add(field->at); Add(field->circle); Add(static_cast<std::int32_t>(field->men.size())); }
    }
};

struct { int runs = 0, atTheDoor = 0, cleared = 0, held = 0, seized = 0, full = 0, rooms = 0, felled = 0, meetings = 0, lastPhase = 0; } seen;       // told on stderr: whether the seeds reach what they are there for

// What the save gives back, and not its text: a later version may write more than an older one knows.
void AddSave(Everything& saves, const Profile& profile) {
    Profile kept;
    CHECK(LoadProfile(SaveProfile(profile), kept).ok);
    saves.Add(kept.deaths); saves.Add(kept.runs); saves.Add(static_cast<std::int32_t>(kept.rank)); saves.Add(kept.run.coins); saves.Add(kept.run.health); saves.Add(kept.run.roomId); saves.Add(kept.run.depth); saves.Add(kept.run.paces);
    saves.Add(kept.run.risk); saves.Add(kept.run.group); saves.Add(kept.run.help); saves.Add(kept.run.orders); saves.Add(kept.lastRun.killedBy); saves.Add(std::int32_t{kept.lastRun.victory}); saves.Add(std::int32_t{kept.lastRun.killerBeaten});
    for (const auto* list : {&kept.flags, &kept.seenLines, &kept.unlockedChapters, &kept.metEnemies, &kept.seenRooms, &kept.seenGroups, &kept.roster, &kept.run.boons, &kept.run.foundClues, &kept.run.visitedRooms, &kept.run.beats, &kept.run.fallen}) saves.Add(*list);
    for (const auto& [chapter, phases] : kept.bossPhasesPassed) { saves.Add(chapter); saves.Add(phases); }
    for (const Profile::ChapterTime& t : kept.times) { saves.Add(t.id); saves.Add(t.attempts); saves.Add(std::int32_t{t.cleared}); saves.Add(t.activeSeconds); }
}

// Six runs at most. The time that a person would have needed goes into the record as well, as the engine puts it there, so that the save has one.
std::pair<std::uint64_t, std::uint64_t> Careers(std::uint64_t seed) {
    Everything hash, saves;
    career4::Career career(seed % 3 == 0 ? career4::kCareful : seed % 3 == 1 ? career4::kAverage : career4::kWeakest, seed * 104729 + 71);
    for (int run = 1; run <= 6; ++run) {
        const career4::RunLog log = career.PlayRun();
        for (const career4::Visit& v : log.visits) {
            hash.Add(v.room); hash.Add(v.risk); hash.Add(v.depth); hash.Add(v.group); hash.Add(v.enemies); hash.Add(std::int32_t{v.veteran}); hash.Add(v.health); hash.Add(v.full);
            hash.Add(v.fight.ticks); hash.Add(v.fight.lost); hash.Add(std::int32_t{v.fight.won}); hash.Add(std::int32_t{v.fight.well}); hash.Add(v.fight.boarded); hash.Add(v.fight.fallen); hash.Add(v.fight.killer);
            for (const auto& [who, health] : v.fight.hurt) { hash.Add(who); hash.Add(health); }
            seen.atTheDoor += v.kind == RoomKind::Boss;
        }
        hash.Add(log.boons); hash.Add(log.killer); hash.Add(log.help); hash.Add(log.seconds);
        PlayClock().Tick(career.profile, ChapterInProgress(career4::All(), career.profile), 30.0, true, false);
        AddSave(saves, career.profile);
        ++seen.runs; seen.cleared += log.cleared;
        if (log.cleared) break;
    }
    return {hash.value, saves.value};
}

// Looks at the whole room before each of his decisions, that is after every step.
template <class Hands> struct Watched {
    Hands hands;
    Everything& hash;
    Command operator()(room::Sim& s) { hash.Add(s.world); return hands(s); }
};

std::uint64_t Goal(std::uint64_t seed, const std::string& id) {
    Everything hash;
    const RoomDef& room = RoomOf4(id);
    const int groups = static_cast<int>(room.groups.size()), group = static_cast<int>(seed % static_cast<std::uint64_t>(groups));
    FightPlan plan;
    plan.enemies = room.groups[static_cast<std::size_t>(group)];
    career::Past past;
    past.runs = static_cast<int>(seed % 4);
    const career4::Kind& kind = seed % 5 == 0 ? career4::kWeakest : seed % 2 ? career4::kAverage : career4::kCareful;
    career4::Goal goal;
    const FighterDef hero = ch4::Bearer(seed % 3 ? 130.0f : 400.0f);                            // or few would see the end of the ferry
    using Person = ch4::WithBanner<career4::Retainer>;
    Watched<Person> hands{Person(career4::Retainer(kind, career4::Practised(kind.same.hands, past.runs), past, seed * 7 + 11, {}, nullptr, seed % 4 != 1, &goal), career4::HabitIn(room, seed % 4 != 1)), hash};
    const career4::Fought fight = career4::FightRoom(career4::PlaceOf(id), &room, plan, plan.enemies, hero, nullptr, hands, seed * 131 + 9, kind.ferry, &goal);
    hash.Add(fight.ticks); hash.Add(fight.lost); hash.Add(std::int32_t{fight.well}); hash.Add(fight.boarded); hash.Add(fight.fallen); hash.Add(std::int32_t{fight.left}); hash.Add(std::int32_t{fight.ordered}); hash.Add(fight.killer);
    ++seen.rooms;
    (id == "room_ch4_marching_camp" ? seen.held : id == "room_ch4_red_camp" ? seen.seized : seen.full) += fight.well;
    return hash.value;
}

std::uint64_t Higaki(std::uint64_t seed, bool first) {
    Everything hash;
    FighterDef hero = higaki::Hero(130.0f + static_cast<float>(seed % 3) * 200.0f);              // or few would see the last phase
    hash.Add(static_cast<std::int32_t>(hero.moves.size())); hash.Add(hero.parryWindow); hash.Add(hero.banner.radius);
    higaki::Meadow s(seed * 31 + 5, hero);
    higaki::Soldier bot(first ? higaki::Meeting(1 + static_cast<int>(seed % 3)) : higaki::Reacts(higaki::BannerSeize()), seed * 7 + 3);
    for (Tick tick = 0; tick < 200 * 60 && !s.Down() && s.Hero().phase != Phase::Dead; ++tick) { s.Step(bot(s)); hash.Add(s.world); }
    ++seen.meetings; seen.felled += s.Down(); seen.lastPhase += s.boss.bossPhase == 2;
    return hash.value;
}

}  // namespace

int main(int argc, char** argv) {
    const std::uint64_t first = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1, count = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 1;
    const auto show = [](std::uint64_t value) { return static_cast<unsigned long long>(value); };
    for (std::uint64_t seed = first; seed < first + count; ++seed) {
        const auto [careers, saves] = Careers(seed);
        std::printf("%llu careers=%016llx saves=%016llx hold=%016llx seize=%016llx ferry=%016llx higaki=%016llx first=%016llx\n", show(seed), show(careers), show(saves),
            show(Goal(seed, "room_ch4_marching_camp")), show(Goal(seed, "room_ch4_red_camp")), show(Goal(seed, "room_ch4_ferry")), show(Higaki(seed, false)), show(Higaki(seed, true)));
    }
    std::fprintf(stderr, "%d runs, %d at Higaki's door, %d cleared; %d rooms with a goal: %d banners held, %d taken, %d boats full; %d fights with Higaki, %d into the last phase, %d won\n",
        seen.runs, seen.atTheDoor, seen.cleared, seen.rooms, seen.held, seen.seized, seen.full, seen.meetings, seen.lastPhase, seen.felled);
    return g_failures ? 1 : 0;
}
