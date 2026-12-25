#pragma once
// A simulated room for the shipped chapter 1 enemies. It stands in for the engine: it moves the bodies, keeps them apart and
// stops them at walls. test_ai_room.cpp checks the room itself, because every other result rests on it.
#include "Precise.h"
#include "Shipped.h"
#include <algorithm>
#include <functional>
#include <set>

namespace room {
using namespace hata;
using namespace shipped;

inline FighterDef HeroOf(Rank rank, float health = 100.0f) { FighterDef hero = ApplyKit(Data().player, Kit(rank)); hero.maxHealth = health; return hero; }

inline const std::string kSwarmer = "enemy_ashigaru_swarmer", kSpear = "enemy_spear_wall", kCharger = "enemy_charger", kArcher = "enemy_archer";

// ---- The room, standing in for the engine ----------------------------------------------------------------------------

struct Post { Vec2 at; float radius; };
struct Actor { FighterId id; EnemyDef def; BrainMemory memory; };

struct Sim {
    CombatWorld world;
    AttackTokens tokens;
    Rng rng;
    float edge = 11.0f;
    std::vector<Post> posts;
    std::vector<Actor> enemies;
    BossDef bossDef;
    BrainMemory boss;
    FighterId player = kNoFighter, bossId = kNoFighter;
    std::string lastState;
    int summons = 0;
    Vec2 heroBefore;                                            // where the hero was when the brains decided
    std::function<void(Sim&)> mover;                            // moves the bodies in place of the core and of this room, if set
    std::function<Command(Sim&, Actor&)> thinker;               // asks the brains in place of ThinkEnemy, if set: where somebody goes for another one than the player

    Sim(std::uint64_t seed, int capacity, const FighterDef& hero, Vec2 at = {}) : tokens(capacity), rng(seed) { player = world.Add(hero, Team::Player, at, {1, 0}); }
    void AddEnemy(const std::string& id, Vec2 at) { const EnemyDef& def = Enemy(id); enemies.push_back({world.Add(def.fighter, Team::Enemy, at, Hero().position - at), def, {}}); }
    void AddRing(const std::vector<std::string>& ids, float distance) {
        const Vec2 around[] = {{1, 0}, {0.5f, 0.866f}, {-0.5f, 0.866f}, {-1, 0}, {-0.5f, -0.866f}, {0.5f, -0.866f}};
        const std::uint32_t turn = rng.Below(6);
        for (std::size_t i = 0; i < ids.size(); ++i) AddEnemy(ids[i], around[(i + turn) % 6] * (distance + rng.Unit()));
    }
    void AddGonzo(Vec2 at) { bossDef = Data().gonzo; bossId = world.Add(bossDef.fighter, Team::Enemy, at, {-1, 0}); }

    const Fighter& Hero() const { return *world.Find(player); }
    const Fighter& Gonzo() const { return *world.Find(bossId); }
    bool Is(const char* state) const { return boss.mechanicState == state; }

    // The order the engine uses: brains read the world, commands go in, the rules step, the capsules collide.
    void Step(const Command& hero) {
        heroBefore = Hero().position;
        world.Submit(player, hero);
        for (Actor& a : enemies) world.Submit(a.id, thinker ? thinker(*this, a) : ThinkEnemy(a.def, a.memory, world, a.id, player, tokens, rng));
        if (bossId != kNoFighter) {
            world.Submit(bossId, ThinkBoss(bossDef, boss, world, bossId, player, rng));
            if (boss.mechanicState == "call_ashigaru" && lastState != "call_ashigaru") {
                ++summons;
                for (int i = 0; i < bossDef.summon.count; ++i) AddEnemy(bossDef.summon.enemyId, {i % 2 == 0 ? edge - 1.0f : 1.0f - edge, static_cast<float>(i / 2)});
            }
            lastState = boss.mechanicState;
        }
        if (mover) { world.Step(false); mover(*this); return; }
        const Vec2 from = bossId != kNoFighter ? Gonzo().position : Vec2{};
        world.Step(true);
        if (bossId != kNoFighter && SpearStuckAt(Gonzo().position)) world.SetTransform(bossId, from, Gonzo().facing);
        Collide();
    }
    // While Gonzo charges, the tip of his spear stops him at anything solid.
    bool SpearStuckAt(Vec2 at) const {
        const Fighter& g = Gonzo();
        if (boss.mechanicState != "charge" || g.phase != Phase::Active) return false;
        const Vec2 tip = at + g.facing * g.def.moves[static_cast<std::size_t>(g.moveIndex)].range;
        return Length(tip) > edge || std::any_of(posts.begin(), posts.end(), [&](const Post& post) { return Length(tip - post.at) < post.radius; });
    }
    // Bodies keep each other apart, but a dodge goes through them: otherwise nobody could get behind anybody.
    static bool Bump(const Fighter& a, const Fighter& b) { return a.phase != Phase::Dead && b.phase != Phase::Dead && a.phase != Phase::Dodge && b.phase != Phase::Dodge; }
    void Collide() {
        const std::size_t count = world.Fighters().size();
        const auto place = [&](const Fighter& f, Vec2 at) { world.SetTransform(f.id, at, f.facing); };
        for (std::size_t i = 0; i < count; ++i) for (std::size_t j = i + 1; j < count; ++j) {
            const Fighter& a = world.Fighters()[i], &b = world.Fighters()[j];
            if (!Bump(a, b)) continue;
            const Vec2 gap = b.position - a.position;
            const float overlap = a.def.radius + b.def.radius - Length(gap);
            if (overlap <= 0) continue;
            const Vec2 push = Normalized(gap) * (overlap * 0.5f);
            place(a, a.position - push); place(b, b.position + push);
        }
        for (std::size_t i = 0; i < count; ++i) {
            const Fighter& f = world.Fighters()[i];
            for (const Post& post : posts) if (Length(f.position - post.at) < post.radius + f.def.radius) place(f, post.at + Normalized(f.position - post.at) * (post.radius + f.def.radius));
            if (Length(f.position) > edge - f.def.radius) place(f, Normalized(f.position) * (edge - f.def.radius));
        }
    }
};

inline const MoveDef* MoveOf(const Fighter& f) { return f.moveIndex >= 0 ? &f.def.moves[static_cast<std::size_t>(f.moveIndex)] : nullptr; }
inline const MoveDef& MoveNamed(const FighterDef& def, const std::string& id) {
    for (const MoveDef& m : def.moves) if (m.id == id) return m;
    std::printf("  no move %s\n", id.c_str()); CHECK(false);
    static const MoveDef none; return none;
}
inline bool Harmful(const MoveDef& m) { return m.damage > 0 || m.postureDamage > 0; }
inline bool Attacking(const Fighter& f) { const MoveDef* m = MoveOf(f); return m && Harmful(*m) && (f.phase == Phase::Startup || f.phase == Phase::Active); }
inline bool Starts(const Fighter& f) { return Attacking(f) && f.phase == Phase::Startup && f.phaseTick == 0; }
inline bool Open(const Fighter& f) { return f.phase == Phase::Recovery || f.phase == Phase::Stagger || f.phase == Phase::Broken; }
inline int Living(const Sim& s) { int n = 0; for (const Fighter& f : s.world.Fighters()) n += f.team == Team::Enemy && f.phase != Phase::Dead; return n; }

}  // namespace room
