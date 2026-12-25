// The range teaches to count, and shows no lights for it (DESIGN.md 5.7 and 7.5): so what can be heard and seen there has to be enough. The player here
// knows no tick. He hears the matches, the shot and the three calls, sees the lines go thick, and feels time as well as a person does. What he learns while
// he stands guard has to bring him to his place at Gensai's. That says that the signs are enough; whether a person takes them in, it does not say.
// Shards: 5
#include "Chapter2.h"
using namespace gensai;

namespace {

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_EAR_SLOW 1
#endif
#endif
#if defined(HATA_EAR_SLOW) || defined(__SANITIZE_ADDRESS__)
constexpr int kListeners = 6;
constexpr bool kFewFights = true;
#else
constexpr int kListeners = 200;
constexpr bool kFewFights = false;
#endif

const RoomDef& Range() { return RoomIn(Both(), 1, "room_ch2_range"); }
const std::vector<PointDef>& RangeMarks() { return career::PlaceOf("room_ch2_range").points; }

struct Strip { Vec2 from, to; float half; };
Strip LaneFrom(int end) {
    const std::vector<PointDef>& marks = RangeMarks();
    const PointDef& near = marks[static_cast<std::size_t>(end)];
    for (const PointDef& far : marks) if (far.id == "lane" && far.order == near.order + 1) return {near.at, far.at, near.radius > 0 ? near.radius : 2.0f};
    CHECK(false);
    return {};
}
bool Within(const Strip& lane, Vec2 at, float body) { const Vec2 way = Normalized(lane.to - lane.from); return std::fabs(Dot(at - lane.from, Side(way))) < lane.half + body; }

// He walks to his post from the door and stands the guard. `moves`: a lit lane drives him out of it, as the lesson of the lanes tells him, but not out of his circle.
struct Guard {
    bool well = false, left = false;
    int inFire = 0;                                             // volleys that went over him
    Ear ear;
    std::vector<float> misses;                                  // by how many ticks he was wrong about a shot, counting from the third call before it
};
Guard StandGuard(std::uint64_t seed, const Eyes& eyes, bool moves, Vec2 enters) {
    Guard out;
    out.ear = Ear(eyes, seed * 31 + 7);
    CombatWorld world;
    const FighterId id = world.Add(HeroOf(Rank::Ashigaru, 110), Team::Player, enters, {1, 0});
    EncounterDirector director;
    const EncounterDef& def = Range().encounter;
    director.Start(def, RangeMarks(), Range().groups[0], Both().threatCosts, seed);
    Vec2 post;
    for (const PointDef& p : RangeMarks()) if (p.id == "stand") post = p.at;
    Rng rng(seed * 97 + 5);
    std::vector<Strip> lit;
    Tick thick = -1, sees = 0, expects = -1;
    for (Tick now = 0; now < 60 * 60 && director.State().running; ++now) {
        const Fighter& me = *world.Find(id);
        Command go;
        const Vec2 home = post - me.position;
        if (Length(home) > def.radius - 0.6f) go = Run(home);
        else if (moves && now >= sees && std::any_of(lit.begin(), lit.end(), [&](const Strip& lane) { return Within(lane, me.position, me.def.radius); })) {
            float least = 1e9f;
            Vec2 best = me.position;
            for (int ring = 1; ring <= 12; ++ring) for (int i = 0; i < 16; ++i) {
                const Vec2 at = me.position + Vec2{static_cast<float>(std::cos(i * 0.392699081)), static_cast<float>(std::sin(i * 0.392699081))} * (0.5f * static_cast<float>(ring));
                if (Length(at - post) > def.radius - 0.4f || std::any_of(lit.begin(), lit.end(), [&](const Strip& lane) { return Within(lane, at, me.def.radius + 0.05f); })) continue;
                if (Length(at - me.position) < least) { least = Length(at - me.position); best = at; }
            }
            go = Run(best - me.position);
        }
        world.Submit(id, go);
        world.Step(true);
        bool lights = false, fires = false;
        for (const EncounterEvent& e : director.Step(world, id)) {
            if (e.kind == EncounterEvent::Kind::Ignite) { if (!lights) lit.clear(); lights = true; lit.push_back(LaneFrom(e.point)); }
            if (e.kind == EncounterEvent::Kind::Volley) fires = true;
            if (e.kind == EncounterEvent::Kind::Count) { out.ear.Hear(0, kCueCall1 + e.count, now); if (e.count == 2) expects = now + eyes.slowest + 1; }
            if (e.kind == EncounterEvent::Kind::Left) out.left = true;
            if (e.kind == EncounterEvent::Kind::Done) out.well = e.well;
        }
        if (lights) { out.ear.Hear(0, kCueLit, now); thick = now + def.round.ignite - 18; sees = now + eyes.fastest + static_cast<Tick>(rng.Below(static_cast<std::uint32_t>(eyes.slowest - eyes.fastest + 1))); }
        if (now == thick) out.ear.Hear(0, kCueThick, now);        // the lines are painted thick over the last 18 ticks: HataFxGround.cpp
        if (fires) {
            out.inFire += std::any_of(lit.begin(), lit.end(), [&](const Strip& lane) { return Within(lane, world.Find(id)->position, 0); });
            lit.clear();
            out.ear.Hear(0, kCueShot, now);
        }
        if (now == expects && out.ear.Learnt()) {                 // the shot that he waits for comes after the matches: 148 ticks from the third call
            const Tick comes = now - eyes.slowest - 1 + def.round.count + def.round.ignite;
            out.misses.push_back(std::fabs(static_cast<float>(now + out.ear.Until(0, kCueShot, now) - comes)));
        }
    }
    return out;
}
Vec2 Doorway(int i) { return career::PlaceOf("room_ch2_range").start + Vec2{0.4f * static_cast<float>(i % 3), 0.7f * static_cast<float>(i % 5) - 1.4f}; }

// Three calls, and the lines on the ground: after two rounds he knows when the next shot falls, to a third of a second.
void Learns() {
    float worst = 0, sum = 0;
    int shots = 0, close = 0;
    for (int i = 1; i <= kListeners; ++i) {
        const Guard one = StandGuard(static_cast<std::uint64_t>(i), kHuman, false, Doorway(i));
        CHECK(one.well && !one.left && one.ear.Learnt() && one.misses.size() >= 2);
        const VolleyRound& round = Range().encounter.round;
        const Tick real[] = {round.ignite - 18, 18, round.volley + round.smoke, round.count, round.count, round.count};
        for (int cue = 0; cue < kCues; ++cue) CHECK(std::fabs(one.ear.Gap(cue) - static_cast<float>(real[cue])) <= 0.09f * static_cast<float>(real[cue]) + 3.0f);
        for (const float miss : one.misses) { ++shots; sum += miss; worst = std::max(worst, miss); close += miss <= 20; }
    }
    std::printf("  he waits for the next shot from the third call, 148 ticks before it: %.1f ticks off, at worst %.0f; within 20 ticks %d of %d\n", sum / static_cast<float>(shots), worst, close, shots);
    CHECK(close * 100 >= 95 * shots);
}

// A lit lane chases him, and that must not cost him the guard: whatever lanes are lit, somewhere in his circle none of them goes over him, and he gets there in time.
void KeepsHisPost() {
    int fire = 0, volleys = 0;
    for (int i = 1; i <= kListeners; ++i) for (const Eyes& eyes : {kSharp, kHuman}) {
        const Guard one = StandGuard(static_cast<std::uint64_t>(i), eyes, true, Doorway(i));
        CHECK(one.well && !one.left);
        fire += one.inFire; volleys += 4;
    }
    std::printf("  who steps out of the lit lanes and stays in his circle: %d of %d volleys went over him\n", fire, volleys);
    CHECK(fire == 0);
}

// Now the platform. He counts with what he has learnt at the range, or without having learnt anything, or he is somebody who can read the clock.
// Whoever does not count at all, and only gets out of the lit lanes, wins as well and loses little: he waits for the big gun. What he does not get is the volley
// that Gensai takes himself, so he needs far longer. That is the measure of whether somebody counts, and the ear has to meet it.
void Fights(int what) {
    Habits habits = CoverCount();
    habits.eyes = kHuman;
    const int fights = kFewFights ? 12 : 200;
    Tally t;
    if (what == 0) {
        Habits blind = habits;
        blind.name = "does not count";
        blind.counts = blind.ambush = false;
        const Tally clock = Fight(As(habits), 1, fights), none = Fight(As(blind), 1, fights);
        const auto counts = [&](const Tally& one) { return one.wins > 0 && one.won / static_cast<float>(one.wins) <= 1.3f * clock.won / static_cast<float>(clock.wins); };
        Show("does not count, reads the lanes", none);
        t = Fight([&](std::uint64_t seed) { return Soldier(habits, seed, StandGuard(seed + 5000, kHuman, true, Doorway(static_cast<int>(seed % 15))).ear); }, 1, fights);
        Show("counts by ear, as learnt at the range", t);
        if (!kFewFights) CHECK(t.Rate() >= 0.8f && t.lost / static_cast<float>(t.fights) <= 45 && t.late > fights / 2);       // DESIGN.md 4.5 asks as much of the player who knows every tick
        if (!kFewFights) CHECK(counts(t) && !counts(none));
        CHECK(t.endless == 0);
        return;
    }
    habits.byEar = what == 1;                                                                   // with an ear that has never heard a round: he learns it in the fight
    t = what == 1 ? Fight([&](std::uint64_t seed) { return Soldier(habits, seed, Ear(kHuman, seed)); }, 1, fights) : Fight(As(habits), 1, fights);
    Show(what == 1 ? "by ear, and was never at the range" : "reads the clock", t);
    CHECK(t.endless == 0);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (shard.Owns(0)) Learns();
    if (shard.Owns(1)) KeepsHisPost();
    for (int i = 0; i < 3; ++i) if (shard.Owns(2 + i)) Fights(i);
    return Report("ch2_by_ear");
}
