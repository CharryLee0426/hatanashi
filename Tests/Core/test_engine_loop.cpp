// Drives the core the way AHataArena does: Step(false), with bodies that belong to somebody else and come back through
// SetTransform; up to four steps in one frame; pauses; and walls that hold or push the player.
// Shards: 3
#include "Bots.h"
#include "Hash.h"
using namespace room;

namespace {

void Add(Hash& hash, const Sim& s) {
    for (const Fighter& f : s.world.Fighters()) { hash.Add(f.position); hash.Add(f.facing); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina); hash.Add(static_cast<std::int32_t>(f.phase)); hash.Add(f.phaseTick); hash.Add(f.moveScale); }
    for (const Projectile& p : s.world.Projectiles()) hash.Add(p.position);
    for (const CombatEvent& e : s.world.Events()) { hash.Add(e.moveId); hash.Add(e.damage); }
}
std::vector<std::string> EveryBoon() { std::vector<std::string> ids; for (const BoonDef& b : Content().boons) ids.push_back(b.id); return ids; }

// Unreal keeps a body in centimetres and doubles and its heading as an angle in degrees. A body stops at walls and slides along
// other bodies; nobody is pushed. While it moves, the core is told nothing.
struct Bodies {
    struct Body { double x, y; };
    std::vector<Body> bodies;
    double pushX = 0, pushY = 0;                                 // cm per step by which something shoves the player

    static Vec2 Metres(const Body& b) { return {static_cast<float>(b.x / 100.0), static_cast<float>(b.y / 100.0)}; }
    static Vec2 Heading(Vec2 facing) {
        const float yaw = static_cast<float>(std::atan2(static_cast<double>(facing.y), static_cast<double>(facing.x)) * 57.29577951308232);
        return {static_cast<float>(std::cos(yaw * 0.017453292519943295)), static_cast<float>(std::sin(yaw * 0.017453292519943295))};
    }
    void Move(const Sim& s) {
        for (std::size_t i = bodies.size(); i < s.world.Fighters().size(); ++i) { const Vec2 at = s.world.Fighters()[i].position; bodies.push_back({at.x * 100.0, at.y * 100.0}); }   // helpers walked in
        for (const Fighter& f : s.world.Fighters()) {
            Body& b = bodies[static_cast<std::size_t>(f.id)];
            const Body before = b;
            b.x += static_cast<double>(f.desiredVelocity.x) * 100.0 / 60.0; b.y += static_cast<double>(f.desiredVelocity.y) * 100.0 / 60.0;
            if (f.id == s.player) { b.x += pushX; b.y += pushY; }
            if (f.id == s.bossId && s.SpearStuckAt(Metres(b))) { b = before; continue; }
            for (const Fighter& other : s.world.Fighters()) {
                if (other.id == f.id || !Sim::Bump(f, other)) continue;
                const Body& o = bodies[static_cast<std::size_t>(other.id)];
                const double x = b.x - o.x, y = b.y - o.y, gap = std::sqrt(x * x + y * y), least = 100.0 * static_cast<double>(f.def.radius + other.def.radius);
                if (gap < least && gap > 1e-6) { b.x = o.x + x / gap * least; b.y = o.y + y / gap * least; }
            }
            const double out = std::sqrt(b.x * b.x + b.y * b.y), most = 100.0 * static_cast<double>(s.edge - f.def.radius);
            if (out > most) { b.x *= most / out; b.y *= most / out; }
        }
    }
    void HandBack(Sim& s) const { for (std::size_t i = 0; i < bodies.size(); ++i) { const FighterId id = static_cast<FighterId>(i); s.world.SetTransform(id, Metres(bodies[i]), Heading(s.world.Find(id)->facing)); } }
};

struct Scene { const char* name; std::vector<std::string> ids; Bot answer; float least; };
const Scene kScenes[] = {
    {"3 swarmers", {kSwarmer, kSwarmer, kSwarmer}, PunishRecovery, 0.9f}, {"2 spear walls", {kSpear, kSpear}, TakeFlank, 0.9f}, {"1 charger", {kCharger}, Sidestep, 0.9f},
    {"2 archers", {kArcher, kArcher}, CloseBetweenShots, 0.9f}, {"gonzo", {}, Lure, 0.7f}};
void Open(Sim& s, const Scene& scene) { if (scene.ids.empty()) s.AddGonzo({4, 0}); else s.AddRing(scene.ids, 6); }
bool Over(const Sim& s) { return Living(s) == 0 || s.Hero().phase == Phase::Dead; }

// ---- Step(false) is Step(true) with somebody else's legs --------------------------------------------------------------------

// The same arithmetic outside the core gives the same fight to the last bit, with all 26 boons at work.
void SameFight() {
    for (const Scene& scene : kScenes) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        std::uint64_t hashes[2];
        for (const bool outside : {false, true}) {
            Hash hash;
            RunState run; run.active = true; run.health = 90; run.boons = EveryBoon();
            BoonEffects boons(Content(), run);
            Sim s(seed, 2, HeroOf(Rank::Peasant), {-3, 0}); Open(s, scene);
            boons.EnterRoom(s.world, s.player);
            if (outside) s.mover = [](Sim& sim) {
                const Vec2 from = sim.bossId != kNoFighter ? sim.Gonzo().position : Vec2{};
                for (std::size_t i = 0; i < sim.world.Fighters().size(); ++i) { const Fighter& f = sim.world.Fighters()[i]; sim.world.SetTransform(f.id, f.position + f.desiredVelocity * kFixedDt, f.facing); }
                if (sim.bossId != kNoFighter && sim.SpearStuckAt(sim.Gonzo().position)) sim.world.SetTransform(sim.bossId, from, sim.Gonzo().facing);
                sim.Collide();
            };
            for (int i = 0; i < 40 * 60; ++i) { s.Step(i % 400 < 60 ? DodgeAndPunish(s) : scene.answer(s)); Add(hash, s); }
            hashes[outside] = hash.value;
        }
        CHECK(hashes[0] == hashes[1]);
    }
}

// ---- Frames ------------------------------------------------------------------------------------------------------------------

struct Pace { const char* name; int stepsPerFrame; bool perStep; };   // perStep: the bodies move, and the core learns of it, on every step

// The player decides once per frame and the engine passes the same command to each of its steps. Whatever the frame rate, the
// advice in the hints works and no single button does. In the last case the bodies move only once per frame, so for up to
// three steps the core works with old positions.
void AnyFrameRate(const Shard& shard) {
    constexpr int kSeeds = 60;
    const Pace paces[] = {{"60 frames", 1, true}, {"30 frames", 2, true}, {"15 frames", 4, true}, {"30 frames, moved once per frame", 2, false}, {"15 frames, moved once per frame", 4, false}};
    int job = 0;
    for (const Scene& scene : kScenes) for (const Pace& pace : paces) {
        if (!shard.Owns(job++)) continue;
        const auto play = [&](const Bot& bot, Rank rank) {
            Score score;
            for (std::uint64_t seed = 1; seed <= kSeeds; ++seed) {
                Sim s(seed, 2, HeroOf(rank), {-3, 0}); Open(s, scene);
                Bodies bodies;
                s.mover = [&](Sim& sim) { bodies.Move(sim); if (pace.perStep) bodies.HandBack(sim); };
                int tick = 0;
                while (tick < 180 * 60 && !Over(s)) {
                    const Command held = bot(s);
                    for (int step = 0; step < pace.stepsPerFrame && !Over(s); ++step, ++tick) s.Step(held);
                    if (!pace.perStep) bodies.HandBack(s);
                }
                for (const Fighter& f : s.world.Fighters()) CHECK(std::isfinite(f.position.x) && std::isfinite(f.position.y) && Length(f.position) < s.edge);
                Count(score, s, Living(s) == 0, tick, 0);
            }
            Average(score);
            return score;
        };
        const Score answer = play(scene.answer, Rank::Peasant);
        std::printf("%s, %s\n", scene.name, pace.name); Show("answers what it sees", answer);
        const bool slow = pace.stepsPerFrame == 4 && pace.perStep;                      // he sees every blow up to 4 steps late, and Gonzo makes him pay for that
        CHECK(static_cast<float>(answer.wins) >= (slow && scene.ids.empty() ? 0.3f : scene.least) * kSeeds);
        for (const Named& n : OneThing()) if (n.rank == Rank::Peasant && n.name.substr(0, 5) == "only ") {
            const Score s = play(n.bot, n.rank);
            if (s.flawless * 3 > kSeeds) Show(n.name, s);
            CHECK(s.flawless * 3 <= kSeeds);
        }
    }
}

// What the engine may count on when it passes input to the core.
void InputRules() {
    const auto fresh = [] { return Sim(1, 2, HeroOf(Rank::Peasant)); };
    const auto cuts = [](Sim& s, int steps, const std::function<Command(int)>& input) { int n = 0; for (int i = 0; i < steps; ++i) { s.Step(input(i)); n += Starts(s.Hero()); } return n; };
    // One press is one swing, whether it is passed on the first of four steps or on all of them.
    { Sim s = fresh(); CHECK(cuts(s, 60, [](int i) { return i == 0 ? Cut({1, 0}, kSickle) : Command{}; }) == 1); }
    { Sim s = fresh(); CHECK(cuts(s, 60, [](int i) { return i < 4 ? Cut({1, 0}, kSickle) : Command{}; }) == 1); }
    // A press during a swing waits for nine steps, so a slow frame does not swallow it.
    { Sim s = fresh(); CHECK(cuts(s, 60, [](int i) { return i == 0 || i == 8 ? Cut({1, 0}, kSickle) : Command{}; }) == 2); }
    // Walking goes on for up to nine steps after the last Move. A neutral stick must therefore be passed on as a Move of zero.
    { Sim s = fresh(); s.Step(Run({1, 0})); for (int i = 0; i < 20; ++i) s.Step({}); const float slid = s.Hero().position.x; CHECK(slid > 0.5f && slid < 0.9f); }
    { Sim s = fresh(); s.Step(Run({1, 0})); for (int i = 0; i < 20; ++i) s.Step(Run({})); CHECK(s.Hero().position.x < 0.15f); }
    // A guard stays up until it is released, however many steps pass without a word.
    { Sim s = fresh(); s.Step(Guard({1, 0})); for (int i = 0; i < 200; ++i) s.Step({}); CHECK(s.Hero().phase == Phase::Guard); s.Step(Lower()); s.Step({}); CHECK(s.Hero().phase == Phase::Idle); }
}

// Events are those of the latest step. A frame with four steps has to collect them after each, or it loses blows.
void EventsPerStep() {
    int all = 0, lastOnly = 0;
    Sim s(3, 2, HeroOf(Rank::Peasant, 1000)); s.AddRing({kSwarmer, kSwarmer, kSwarmer}, 6);
    for (int i = 0; i < 40 * 60; ++i) { s.Step(Mash(s)); const int n = static_cast<int>(s.world.Events().size()); all += n; if (i % 4 == 3) lastOnly += n; }
    CHECK(all > 10 && lastOnly < all);
}

// ---- Pauses ------------------------------------------------------------------------------------------------------------------

// No step, no change: neither time nor a body handed back again moves anything on. A fight with pauses is the same fight.
void Pauses() {
    for (const Scene& scene : kScenes) {
        std::uint64_t hashes[2];
        for (const bool paused : {false, true}) {
            Hash hash;
            RunState run; run.active = true; run.health = 90; run.boons = EveryBoon();
            BoonEffects boons(Content(), run);
            Sim s(9, 2, HeroOf(Rank::Peasant), {-3, 0}); Open(s, scene);
            boons.EnterRoom(s.world, s.player);
            Rng menu(77);
            for (int i = 0; i < 30 * 60; ++i) {
                if (paused && menu.Below(40) == 0) for (int frame = 0; frame < 30; ++frame) for (std::size_t f = 0; f < s.world.Fighters().size(); ++f) { const Fighter& still = s.world.Fighters()[f]; s.world.SetTransform(still.id, still.position, still.facing); }
                s.Step(scene.answer(s)); Add(hash, s);
            }
            hashes[paused] = hash.value;
        }
        CHECK(hashes[0] == hashes[1]);
    }
}

// ---- Walls -------------------------------------------------------------------------------------------------------------------

struct Walled {
    RunState run; BoonEffects boons{Content(), run}; Sim s; Bodies bodies;
    Walled(std::vector<std::string> owned, Vec2 hero, Rank rank = Rank::Ashigaru) : s(1, 2, HeroOf(rank), hero) {
        run.active = true; run.boons = std::move(owned);
        s.mover = [this](Sim& sim) { bodies.Move(sim); bodies.HandBack(sim); };
    }
    Walled(const Walled&) = delete;
    void Enter() { boons.EnterRoom(s.world, s.player); }
    void Run(int steps, const Command& c) { for (int i = 0; i < steps; ++i) s.Step(c); }
};

void Walls() {
    const float inside = 11.0f - HeroOf(Rank::Ashigaru).radius;
    {   // Running and dodging into a wall: he stays inside, keeps his footing and pays the usual price.
        Walled w({}, {10, 0}); w.Enter();
        w.Run(60, Run({1, 0})); CHECK(std::fabs(w.s.Hero().position.x - inside) < 0.01f && w.s.Hero().phase == Phase::Idle);
        w.s.Step(Dodge({1, 0})); CHECK(w.s.Hero().phase == Phase::Dodge && w.s.Hero().stamina == 78.0f);
        w.Run(30, {}); CHECK(w.s.Hero().phase == Phase::Idle && std::fabs(w.s.Hero().position.x - inside) < 0.01f);
    }
    {   // The brace advance charges for metres walked: none against a wall, and none when something shoves him along.
        Walled w({"boon_brace_advance"}, {10.65f, 0}); w.Enter();
        w.s.Step({CommandKind::Brace, {1, 0}, {}}); w.Run(10, {}); const float before = w.s.Hero().stamina;
        w.Run(60, Run({1, 0})); CHECK(w.s.Hero().phase == Phase::Brace && w.s.Hero().stamina >= before);
        w.bodies.pushX = -3; w.Run(60, Run({})); CHECK(w.s.Hero().position.x < 9.5f && w.s.Hero().phase == Phase::Brace && w.s.Hero().stamina >= before);
        w.bodies.pushX = 0; const float x = w.s.Hero().position.x, stamina = w.s.Hero().stamina;
        w.Run(60, Run({-1, 0})); const float walked = x - w.s.Hero().position.x; CHECK(walked > 1 && w.s.Hero().stamina < stamina - 3 * walked);
    }
    for (const bool shoved : {false, true}) {   // Standing ground: being shoved is not moving, walking is.
        Walled w({"boon_rooted"}, {0, 0}); w.s.AddEnemy(kSwarmer, {1.3f, 0}); w.Enter();
        if (shoved) w.bodies.pushY = 0.5;
        for (int i = 0; i < 60; ++i) w.s.Step(shoved ? Run({}) : Run({0, 0.1f}));
        const auto hit = [&](Sim& s) { for (int i = 0; i < 600; ++i) { s.Step(shoved ? Run({}) : Run({0, i % 2 ? 0.1f : -0.1f})); for (const CombatEvent& e : s.world.Events()) if (e.target == s.player) return s.Hero().phase == Phase::Stagger; } CHECK(false); return false; };
        CHECK(hit(w.s) == !shoved);
    }
    {   // The dust veil looks at the way his body took, through an enemy or, held by a wall, not.
        Walled w({"boon_dust_veil"}, {0, 0}); w.s.AddEnemy(kSpear, {1.2f, 0}); w.Enter();
        w.s.Step(Dodge({1, 0})); w.Run(30, {}); CHECK(w.s.world.Find(1)->moveScale < 1.0f && w.s.Hero().position.x > w.s.world.Find(1)->position.x);
        Walled v({"boon_dust_veil"}, {10.5f, 0}); v.s.AddEnemy(kSpear, {9.0f, 0}); v.Enter();
        v.s.Step(Dodge({1, 0})); v.Run(30, {}); CHECK(v.s.world.Find(1)->moveScale == 1.0f);
    }
    {   // A wall that closes in on him while he is attacked and cannot give way: he is never left inside it, and nothing breaks.
        Walled w(EveryBoon(), {9, 0}, Rank::Peasant); w.s.AddRing({kSwarmer, kSpear, kCharger, kArcher}, 3); w.Enter();
        for (int i = 0; i < 60 * 60 && !Over(w.s); ++i) {
            w.s.edge = std::max(4.0f, 11.0f - static_cast<float>(i) * 0.005f);
            w.s.Step(TakeFlank(w.s));
            for (const Fighter& f : w.s.world.Fighters()) CHECK(Length(f.position) < w.s.edge && std::isfinite(f.facing.x) && std::fabs(Length(f.facing) - 1.0f) < 1e-3f);
        }
        CHECK(Over(w.s));
    }
}

// Gonzo's spear sticks when his own body, moved by somebody else, meets the palisade.
void SpearSticks() {
    int stuck = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s(seed, 2, HeroOf(Rank::Peasant, 1000), {-3, 0}); s.AddGonzo({4, 0});
        Bodies bodies; s.mover = [&](Sim& sim) { bodies.Move(sim); bodies.HandBack(sim); };
        bool was = false;
        for (int i = 0; i < 60 * 60 && !was; ++i) { s.Step(Lure(s)); was = s.Is("spear_stuck"); }
        stuck += was;
    }
    std::printf("the spear sticks within a minute in %d of 20 fights\n", stuck);
    CHECK(stuck >= 18);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (shard.Owns(0)) { SameFight(); InputRules(); EventsPerStep(); }
    if (shard.Owns(1)) { Pauses(); Walls(); SpearSticks(); }
    AnyFrameRate(shard);
    return Report("engine_loop");
}
