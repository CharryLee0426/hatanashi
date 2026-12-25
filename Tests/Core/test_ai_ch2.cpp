// The three enemies of chapter 2 in the simulated room: what each of them does and never does, that the right answer of DESIGN.md 3.3 beats him
// while the wrong ones and the ways of chapter 1 do not, and how every group of the chapter plays out.
// Shards: 16
//
// The programs that fight here notice a change after 15 to 25 ticks and know one idea. They say nothing about how it feels to play against them.
#include "BotsCh2.h"
#include "Hash.h"
#include "Shipped2.h"
#include "../../Source/HataCore/Private/AiShared.h"
using namespace ch2;

namespace {

constexpr float kTough = 1.0e6f;
const Bot kNobody = [](Sim&) { return Command{}; };

Sim Yard(std::uint64_t seed, Vec2 hero = {}, int capacity = 2, float health = kTough) { return Sim(seed, capacity, HeroOf(Rank::Ashigaru, health), hero); }
const Fighter& Of(const Sim& s, FighterId id) { return *s.world.Find(id); }
Fighter& Change(Sim& s, FighterId id) { return *s.world.FindMutable(id); }
BrainMemory& Mind(Sim& s, FighterId id) { for (Actor& a : s.enemies) if (a.id == id) return a.memory; std::abort(); }
bool Does(const Fighter& f, const std::string& move) { const MoveDef* m = MoveOf(f); return m && m->id == move; }
bool Begins(const Fighter& f, const std::string& move) { return Does(f, move) && f.phase == Phase::Startup && f.phaseTick == 0; }
bool Leaves(const Fighter& f) { return Does(f, "move_musketeer_shot") && f.phase == Phase::Active && f.phaseTick == 0; }      // the ball leaves
bool Blow(const CombatWorld& world, FighterId target, const std::string& move) { return std::any_of(world.Events().begin(), world.Events().end(), [&](const CombatEvent& e) { return e.target == target && e.moveId == move && e.damage > 0; }); }
struct Group { std::string name; std::vector<std::string> ids; float budget; };      // budget: seconds that a program should need, DESIGN.md 1.2
std::vector<Group> AllGroups();
void Scatter(Sim& s, const std::vector<std::string>& ids, std::uint64_t seed, bool cluttered);
// Steps until something is true; -1 when it does not come true in time.
template <class Until> int Steps(Sim& s, const Bot& hero, int most, Until until) {
    for (int i = 1; i <= most; ++i) { StepRoom(s, hero(s)); if (until()) return i; }
    return -1;
}
// As if this man had just fired.
void Empty(Sim& s, FighterId gunner) { Mind(s, gunner).count = 3; }

// ---- What is true of all three -----------------------------------------------------------------------------------------------------------

void NobodyThere() {
    for (const std::string& id : {kBearer, kGunner, kBomber}) {
        const EnemyDef& def = Foe(id);
        for (const FighterId target : {kNoFighter, 99, 0, 1}) {                     // nobody, nobody any more, himself, a comrade
            CombatWorld w; AttackTokens tokens(2); Rng rng(5); BrainMemory memory;
            const FighterId self = w.Add(def.fighter, Team::Enemy, {}, {1, 0}); w.Add(def.fighter, Team::Enemy, {1, 0}, {1, 0});
            for (int i = 0; i < 400; ++i) {
                const Command c = ThinkEnemy(def, memory, w, self, target, tokens, rng);
                CHECK(c.kind != CommandKind::Attack && tokens.InUse() == 0 && memory.mechanicState.empty());
                w.Submit(self, c); w.Step(true);
            }
            CHECK(Length(w.Find(self)->position) == 0 && w.Find(self)->phase == Phase::Idle);
        }
        // The hero dies, or he does, at any moment: the turn is given back, nothing is shown any more and nobody strikes the dead.
        for (const bool heroDies : {true, false}) for (int when = 40; when < 640; when += 37) {
            Sim s = Yard(7, {}, 1);
            const FighterId self = Join(s, id, {id == kBearer ? 2.0f : 7.5f, 0});
            for (int i = 0; i < when; ++i) StepRoom(s, {});
            Fighter& dies = Change(s, heroDies ? s.player : self);
            dies.health = 0; dies.phase = Phase::Dead; dies.moveIndex = -1;
            for (int i = 0; i < 120; ++i) { StepRoom(s, {}); CHECK(!Starts(Of(s, self)) || i == 0); }
            CHECK(s.tokens.InUse() == 0 && (StateOf(s, self).empty() || (heroDies && StateOf(s, self).substr(0, 14) == "musketeer_load")));      // nobody left to shoot at, he still loads
        }
    }
}

// No more of them strike than may, every blow is announced long enough and fixed in time, and none begins out of reach.
void Rules() {
    const std::vector<std::vector<std::string>> groups = {{kBearer, kGunner}, {kGunner, kGunner, kBearer, kBearer}, {kBomber, kGunner, kBearer, kSwarmer}, {kBomber, kBomber, kSwarmer}};
    std::set<std::string> seen;
    for (const auto& ids : groups) for (std::uint64_t seed = 1; seed <= 12; ++seed) for (const int capacity : {1, 2, 3}) {
        Sim s = Yard(seed, {}, capacity);
        s.AddRing({}, 0);
        for (std::size_t i = 0; i < ids.size(); ++i) Join(s, ids[i], {i % 2 == 0 ? 8.0f : -7.0f, static_cast<float>(i) * 2.0f - 3.0f});
        for (const Actor& a : s.enemies) Change(s, a.id).def.maxHealth = Change(s, a.id).health = kTough;
        const Bot hero = With({})(seed);
        std::vector<Vec2> facing(8);
        for (int i = 0; i < 1500; ++i) {
            StepRoom(s, hero(s));
            CHECK(s.tokens.InUse() <= capacity);
            int striking = 0;
            for (const Actor& a : s.enemies) {
                const Fighter& f = Of(s, a.id);
                const MoveDef* m = MoveOf(f);
                striking += Attacking(f);
                if (Starts(f)) {
                    seen.insert(m->id);
                    CHECK(f.action.startup >= (m->telegraph == Telegraph::Normal ? 18 : m->telegraph == Telegraph::Projectile ? 20 : 30));
                    if (!Throws(*m)) CHECK(Length(s.heroBefore - f.position) <= m->range + m->lunge + s.Hero().def.radius);
                }
                const bool fixed = Attacking(f) && f.phaseTick > 0 && (f.phase == Phase::Active || f.action.startup - f.phaseTick < 10 || Does(f, "move_musketeer_shot"));
                if (fixed) CHECK(Dot(f.facing, facing[static_cast<std::size_t>(f.id)]) > 0.9999f);
                facing[static_cast<std::size_t>(f.id)] = f.facing;
            }
            CHECK(striking <= capacity);
        }
    }
    for (const char* move : {"move_shield_press", "move_shield_jab", "move_musketeer_shot", "move_musketeer_butt", "move_bomber_throw", "move_bomber_drop"}) CHECK(seen.count(move) == 1);
}

// One button, pressed for ever, holds none of them in place.
void NobodyIsHeldInPlace() {
    for (const std::string& id : {kBearer, kGunner, kBomber}) for (const std::string& button : {Kit(Rank::Ashigaru).light, Kit(Rank::Ashigaru).thrust, Kit(Rank::Ashigaru).heavy}) {
        int longest = 0;
        for (std::uint64_t seed = 1; seed <= 5; ++seed) {
            Sim s = Yard(seed);
            const FighterId self = Join(s, id, {2, 0});
            Change(s, self).def.maxHealth = kTough;
            const Bot press = Press(button);
            for (int i = 0, last = 0; i < 40 * 60; ++i) {
                Change(s, self).health = kTough;
                StepRoom(s, press(s));
                const Fighter& f = Of(s, self);
                if (Starts(f) || f.phase == Phase::Broken || (id == kBomber && f.phase == Phase::Idle && Length(f.desiredVelocity) > 1.0f)) last = i;
                longest = std::max(longest, i - last);
            }
        }
        CHECK(longest < 6 * 60);
        if (longest >= 6 * 60) std::printf("  %s, %s: %.1f s without an attack\n", id.c_str(), button.c_str(), longest / 60.0);
    }
}

// Whoever is struck while he aims, weighs the pot or swings has loosed nothing, and his turn is free on the next tick.
void StruckBeforeLoosing() {
    for (const std::string& id : {kGunner, kBomber}) for (const bool swings : {false, true}) {
        Sim s = Yard(3, {}, 1);
        const FighterId self = Join(s, id, {8, 0});
        CHECK(Steps(s, kNobody, 900, [&] { return swings ? Of(s, self).phase == Phase::Startup : !StateOf(s, self).empty(); }) > 0 && s.tokens.Holds(self));
        Fighter& f = Change(s, self);
        f.phase = Phase::Stagger; f.phaseTick = 0; f.moveIndex = -1;
        StepRoom(s, {});
        CHECK(!s.tokens.Holds(self) && StateOf(s, self).empty() && s.world.Projectiles().empty() && s.world.Hazards().empty());
    }
}

// Whoever stands where something is about to go off gets out of there, whatever he is doing, as long as he can walk at all.
void OutOfTheFire() {
    for (const std::string& id : {kBearer, kGunner, kBomber}) for (int when = 60; when < 900; when += 60) {
        Sim s = Yard(static_cast<std::uint64_t>(when), {});
        const FighterId self = Join(s, id, {id == kBearer ? 3.0f : 8.0f, 0});
        for (int i = 0; i < when; ++i) StepRoom(s, {});
        if (Of(s, self).phase != Phase::Idle && Of(s, self).phase != Phase::Guard) continue;
        HazardDef fire;
        fire.from = Of(s, self).position + Vec2{0.4f, 0.3f}; fire.radius = 1.5f; fire.warn = 75; fire.active = 1; fire.damage = 5; fire.cause = "test_fire";
        s.world.AddHazard(fire);
        if (id == kGunner && when % 120 == 0) Empty(s, self);                       // he would like to load: that has to wait
        bool burnt = false;
        for (int i = 0; i < 80; ++i) { StepRoom(s, {}); burnt = burnt || Blow(s.world, self, "test_fire"); }
        CHECK(!burnt);
        if (burnt) std::printf("  %s burns, from tick %d\n", id.c_str(), when);
    }
}

// Of the bearer the bundle counts as well: a blast that reaches only that one breaks him. In his hands and set down, he takes it out of there.
void TakesTheBundleOutOfTheFire() {
    for (const bool planted : {false, true}) for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {-6, 0});
        const FighterId gunner = Join(s, kGunner, {6, 0}), bearer = Join(s, kBearer, {1, 0});
        CHECK(Steps(s, kNobody, 900, [&] { Empty(s, gunner); return planted ? Does(Of(s, bearer), "move_shield_plant") && Of(s, bearer).phase == Phase::Active : s.world.Now() > 30 && Of(s, bearer).phase == Phase::Guard; }) > 0);
        const auto bundle = [&] { for (const Prop& p : s.world.Props()) if (p.def.carrier == bearer) return p.position; return Vec2{99, 99}; };
        PropDef pot;
        pot.kind = PropKind::Pot; pot.blast = {2.3f, 0, 65, 5.0f}; pot.damage = 20; pot.postureDamage = 40; pot.tag = "move_bomber_throw";
        pot.at = Of(s, bearer).position + Of(s, bearer).facing * 3.1f;
        CHECK(Length(Of(s, bearer).position - pot.at) > 2.3f + 0.4f && Length(bundle() - pot.at) < 2.3f + 0.7f);       // he stands outside, the bundle does not
        s.world.AddProp(pot);
        for (int i = 0; i < 80; ++i) { StepRoom(s, {}); CHECK(Of(s, bearer).phase != Phase::Broken); }
        CHECK(Of(s, bearer).coverHits > 0 && s.world.Hazards().empty());
    }
}

void SameSeedSameFight() {
    const auto fight = [](std::uint64_t seed) {
        Sim s = Yard(seed, {-6, 0}, 2, 110);
        for (const std::string& id : {kGunner, kBomber, kBearer, kGunner, kSwarmer}) Join(s, id, {6, static_cast<float>(s.enemies.size()) * 2 - 4});
        const Bot hero = With({})(seed);
        Hash hash;
        for (int i = 0; i < 1800; ++i) {
            StepRoom(s, hero(s));
            for (const Fighter& f : s.world.Fighters()) { hash.Add(f.position); hash.Add(f.health); hash.Add(f.posture); hash.Add(static_cast<std::int32_t>(f.phase)); }
            for (const Actor& a : s.enemies) hash.Add(a.memory.mechanicState);
        }
        return hash.value;
    };
    CHECK(fight(4) == fight(4) && fight(4) != fight(5));
}

// Numbers that nobody would write must not hang or kill the game.
void AbsurdNumbers() {
    for (const std::string& id : {kBearer, kGunner, kBomber}) for (const float number : {0.0f, 1.0e6f}) {
        Sim s = Yard(2);
        Join(s, id, {3, 0});
        for (auto& [name, value] : s.enemies[0].def.tuning) value = number;
        s.enemies[0].def.thinkInterval = 0;
        s.enemies[0].def.preferredRange = number;
        for (int i = 0; i < 900; ++i) StepRoom(s, {});
        CHECK(std::isfinite(Of(s, 1).position.x) && std::isfinite(Of(s, 1).facing.x) && s.tokens.InUse() <= 2);
    }
}

// ---- 竹束手 ------------------------------------------------------------------------------------------------------------------------------

float Beside(const Sim& s, FighterId bearer, FighterId gunner) {                    // metres from the line gunner - hero
    const Vec2 from = Of(s, gunner).position;
    return std::fabs(Dot(Of(s, bearer).position - from, Side(Normalized(s.Hero().position - from))));
}
bool Between(const Sim& s, FighterId bearer, FighterId gunner) {
    const Vec2 from = Of(s, gunner).position, to = s.Hero().position - from;
    const float along = Dot(Of(s, bearer).position - from, Normalized(to));
    return along > 0 && along < Length(to) && Beside(s, bearer, gunner) < 0.5f;
}

// Beside the line while the gun is loaded, in it while the gun is empty. So he does not catch the balls that are meant for the hero.
void StandsBesideAndSteps() {
    int shots = 0, caught = 0, calls = 0, covered = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed, {-3, 0});
        const FighterId gunner = Join(s, kGunner, {7, 1}), bearer = Join(s, kBearer, {2, seed % 2 ? 1.0f : -2.0f});
        int hits = 6;
        for (int i = 0; i < 40 * 60; ++i) {
            StepRoom(s, {});
            const Fighter& gun = Of(s, gunner), &man = Of(s, bearer);
            CHECK(man.coverHits <= hits);
            if (i > 600 && man.coverHits < hits) ++caught;
            hits = man.coverHits;
            if (i <= 600) continue;                                                 // he has to get there first
            shots += Leaves(gun);
            if (StateOf(s, gunner) == "musketeer_load_2" && gun.phaseTick % 10 == 0) { ++calls; covered += Between(s, bearer, gunner); }
            CHECK(!(gun.phase == Phase::Startup && Does(gun, "move_musketeer_shot")) || !Does(man, "move_shield_press") || man.phase != Phase::Startup || man.phaseTick > 0);
        }
    }
    CHECK(shots >= 50 && caught * 20 <= shots && covered * 10 >= calls * 8);
    std::printf("  bearer: %d shots, %d into his bundle; in the line for %d of %d looks during the second call\n", shots, caught, covered, calls);
}

void BehindTheBundle() {
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {-4, 0});
        const FighterId gunner = Join(s, kGunner, {8, 0}), bearer = Join(s, kBearer, {5, 2});
        const Bot hero = With({ShieldIdea::AfterHisBlow})(seed);
        Tick pressed = -10000, planted = -10000;
        for (int i = 0; i < 60 * 60; ++i) {
            const Vec2 before = Of(s, bearer).position;
            const float distance = Length(s.Hero().position - before);
            const std::string loading = StateOf(s, gunner);
            Change(s, bearer).health = 68; Change(s, gunner).health = 45; Change(s, bearer).posture = 0; Change(s, bearer).coverHits = 6;
            StepRoom(s, hero(s));
            const Fighter& f = Of(s, bearer);
            if (i > 2 && (f.phase == Phase::Idle || f.phase == Phase::Guard)) CHECK(f.phase == Phase::Guard || Mind(s, bearer).step == 1 || Mind(s, bearer).nextThink > 0);
            if (f.phase == Phase::Guard) CHECK(Length(f.position - before) <= 2.2f / 60.0f + 0.3f);         // no faster than behind the bundle; the rest is somebody who pushes
            if (Begins(f, "move_shield_press")) { CHECK(s.world.Now() - pressed >= 240 && distance >= 1.85f && distance <= 4.5f); pressed = s.world.Now(); }
            if (Begins(f, "move_shield_plant")) {
                CHECK(s.world.Now() - planted >= 600 && distance > 3.9f && Between(s, bearer, gunner) && loading.substr(0, 14) == "musketeer_load");
                planted = s.world.Now();
            }
        }
        CHECK(pressed > 0);
    }
}

// The bundle on the ground covers whoever stands behind it, and only from there: he does not turn with it, and lifting it takes a moment.
void SetsItDown() {
    const auto plant = [](Sim& s) {
        const FighterId gunner = Join(s, kGunner, {6, 0}), bearer = Join(s, kBearer, {1, 0});
        Empty(s, gunner);
        CHECK(Steps(s, kNobody, 60, [&] { return Begins(Of(s, bearer), "move_shield_plant"); }) > 0);
        StepRoom(s, {});
        CHECK(StateOf(s, bearer) == "bundle_plant");
        return bearer;
    };
    {   // Nobody disturbs him: he stands there until the gun is loaded again, and then he has it in hand on the same tick.
        Sim s = Yard(1, {-5, 0});
        const FighterId bearer = plant(s);
        const Vec2 at = Of(s, bearer).position;
        const int stood = Steps(s, kNobody, 400, [&] { return !Does(Of(s, bearer), "move_shield_plant"); });
        CHECK(stood > 120 && stood < 215 && Length(Of(s, bearer).position - at) < 0.05f && Of(s, bearer).phase == Phase::Guard && StateOf(s, bearer).empty());
    }
    {   // The hero comes round him: for more than a third of a second there is nothing between them, and a light blow lands.
        Sim s = Yard(1, {-5, 0});
        const FighterId bearer = plant(s);
        for (int i = 0; i < 45; ++i) StepRoom(s, {});
        s.world.SetTransform(s.player, Of(s, bearer).position + Vec2{0.6f, 2.2f}, {0, -1});
        int bare = 0;
        const float health = Of(s, bearer).health;
        for (int i = 0; i < 60; ++i) { StepRoom(s, i == 2 ? Cut({0, -1}, Kit(Rank::Ashigaru).light) : Command{}); bare += Of(s, bearer).phase == Phase::Idle; }
        CHECK(bare >= 18 && Of(s, bearer).health < health && !Does(Of(s, bearer), "move_shield_plant"));
    }
    {   // However good the moment is, ten seconds lie between two times.
        Sim s = Yard(1, {-5, 0});
        const FighterId gunner = Join(s, kGunner, {6, 0}), bearer = Join(s, kBearer, {1, 0});
        std::vector<Tick> times;
        for (int i = 0; i < 2000; ++i) {
            Empty(s, gunner);
            s.world.SetTransform(bearer, {1, 0}, Of(s, bearer).facing);
            StepRoom(s, {});
            if (Begins(Of(s, bearer), "move_shield_plant")) times.push_back(s.world.Now());
        }
        CHECK(times.size() >= 3);
        for (std::size_t i = 1; i < times.size(); ++i) CHECK(times[i] - times[i - 1] >= 600);
    }
}

// A heavy blow shakes him: what he was about to strike comes to nothing, and he does not strike back before the next one can land. A light one
// does neither. Three heavy ones break him within the three calls, and two more are his end.
void HeavyBlowsShakeHim() {
    for (const bool heavy : {true, false}) {
        Sim s = Yard(5, {});
        const FighterId bearer = Join(s, kBearer, {1.5f, 0});
        CHECK(Steps(s, kNobody, 900, [&] { return Begins(Of(s, bearer), "move_shield_jab"); }) > 0);
        const std::string& move = heavy ? Kit(Rank::Ashigaru).heavy : Kit(Rank::Ashigaru).light;
        const MoveDef& mine = MoveNamed(s.Hero().def, move);
        for (int i = 0; i < 27 - mine.startup; ++i) StepRoom(s, {});
        StepRoom(s, Cut({1, 0}, move));
        const int blocked = Steps(s, kNobody, 40, [&] { return !s.world.Events().empty(); });
        CHECK(blocked > 0 && s.world.Events()[0].outcome == HitOutcome::Blocked && Does(Of(s, bearer), "move_shield_jab"));
        bool struck = false;
        const int next = Steps(s, kNobody, 400, [&] { struck = struck || Blow(s.world, s.player, "move_shield_jab"); return Starts(Of(s, bearer)); });
        CHECK(struck == !heavy);
        if (heavy) CHECK(next >= 50);
    }
    Sim s = Yard(5, {});
    const FighterId bearer = Join(s, kBearer, {1.5f, 0});
    const std::string& heavy = Kit(Rank::Ashigaru).heavy;
    int blows = 0, broken = 0, dead = 0;
    for (int i = 1; i <= 600 && dead == 0; ++i) {
        StepRoom(s, Cut(Of(s, bearer).position - s.Hero().position, heavy));
        for (const CombatEvent& e : s.world.Events()) { blows += e.attacker == s.player; if (e.target == s.player) CHECK(e.damage == 0); }
        if (broken == 0 && Of(s, bearer).phase == Phase::Broken) { broken = i; CHECK(blows == 3); }
        if (Of(s, bearer).phase == Phase::Dead) dead = i;
    }
    CHECK(broken > 0 && broken <= 210 && dead > 0 && dead - broken < 150 && blows == 5);
    std::printf("  bearer: three heavy blows break him after %d ticks, two more kill him %d ticks later\n", broken, dead - broken);
}

void WithoutHisBundle() {
    Sim s = Yard(4, {});
    const FighterId bearer = Join(s, kBearer, {1.5f, 0});
    Change(s, bearer).coverHits = 0;                                                // before the first step: he never had one
    int jabs = 0;
    for (int i = 0; i < 1800; ++i) { StepRoom(s, {}); jabs += Begins(Of(s, bearer), "move_shield_jab"); CHECK(!Does(Of(s, bearer), "move_shield_press") && !Does(Of(s, bearer), "move_shield_plant") && Of(s, bearer).phase != Phase::Guard); }
    CHECK(jabs >= 3);

    // He covers nobody any more, so he does not wait for a place that only a bundle has: held close beside the player, with the gun up all the
    // time, he strikes from there.
    {
        Sim f = Yard(5, {-3, 0});
        const FighterId gunner = Join(f, kGunner, {6, 0}), man = Join(f, kBearer, {-3, 1.1f});
        Change(f, man).coverHits = 0;
        int blows = 0;
        for (int i = 0; i < 1200; ++i) {
            f.world.SetTransform(man, {-3, 1.1f}, Of(f, man).facing);
            Mind(f, gunner).count = 0;                                              // never empty
            if (Of(f, gunner).moveIndex < 0) Mind(f, gunner).timer = f.world.Now() + 200;      // never at the end of his patience
            StepRoom(f, {});
            blows += Begins(Of(f, man), "move_shield_jab");
        }
        CHECK(blows >= 5);
        if (blows < 5) std::printf("  bearer: %d blows without his bundle\n", blows);
    }

    // It breaks in his hands, or where he has set it down: he lets go of it, turns to the player as before and never shows him his back.
    for (const bool planted : {false, true}) {
        Sim f = Yard(8, planted ? Vec2{-5, 0} : Vec2{-1.5f, 0});
        const FighterId gunner = Join(f, kGunner, {6, 0}), man = Join(f, kBearer, {1, 0});
        const auto held = [&] { return planted ? Does(Of(f, man), "move_shield_plant") && Of(f, man).phase == Phase::Active : Of(f, man).phase == Phase::Guard; };
        CHECK(Steps(f, kNobody, 900, [&] { if (planted) { Empty(f, gunner); f.world.SetTransform(man, {1, 0}, Of(f, man).facing); } return f.world.Now() > 120 && held(); }) > 0);
        for (const Prop& p : f.world.Props()) if (p.def.carrier == man) { f.world.RemoveProp(p.id); break; }
        CHECK(Of(f, man).coverHits == 0);
        const Tick broke = f.world.Now();
        int late = 0, away = 0;
        while (f.world.Now() < broke + 900) {
            StepRoom(f, Run({0, f.world.Now() / 120 % 2 == 0 ? 0.5f : -0.5f}));
            const Fighter& b = Of(f, man);
            if (f.world.Now() < broke + 45) continue;
            late += b.phase == Phase::Guard || Does(b, "move_shield_plant") || Does(b, "move_shield_press");
            away += b.phase == Phase::Idle && Dot(b.facing, Normalized(f.Hero().position - b.position)) < -0.3f;      // out of the line he walks sideways
        }
        CHECK(late == 0 && away < 30);
        if (late || away >= 30) std::printf("  bearer: %d ticks behind a bundle that is gone, %d turned away\n", late, away);
    }
}

// Whoever runs round him looks at the bundle all the time, except for a moment after each of his own blows.
void NobodyGetsRoundHim() {
    int looks = 0, front = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {});
        const FighterId gunner = Join(s, kGunner, {8, 0}), bearer = Join(s, kBearer, {2.5f, 0});
        for (int i = 0; i < 1800; ++i) {
            const Vec2 out = s.Hero().position - Of(s, bearer).position;
            StepRoom(s, Run(Side(Normalized(out)) * (seed % 2 ? 1.0f : -1.0f) + Normalized(out) * (2.0f - Length(out))));
            Change(s, gunner).health = 45;
            const Fighter& f = Of(s, bearer);
            if (i < 60 || f.phase != Phase::Guard) continue;
            ++looks;
            front += Dot(f.facing, Normalized(s.Hero().position - f.position)) > 0.7f;                      // 45 degrees; the bundle covers 75
        }
    }
    CHECK(looks > 5000 && front * 100 >= looks * 97);
    std::printf("  bearer: the hero runs round him and has the bundle before him %.1f %% of the time\n", 100.0 * front / looks);
}

// A dodge past him is worth nothing after a jab: the bundle stays up and he turns after the hero, so the blow that follows meets it. After a press he
// has it down for a moment, and there one blow lands. This is what sets him apart from the spear wall.
void DodgedPast() {
    for (const bool press : {false, true}) for (const std::string& move : {Kit(Rank::Ashigaru).light, kSickle}) {
        int dodged = 0, landed = 0;
        for (std::uint64_t seed = 1; seed <= 20; ++seed) {
            Sim s = Yard(seed, {});
            Change(s, s.player).def.moves.push_back(MoveNamed(HeroOf(Rank::Peasant), kSickle));
            const FighterId bearer = Join(s, kBearer, {press ? 3.2f : 1.5f, 0});
            const std::string blow = press ? "move_shield_press" : "move_shield_jab";
            Mind(s, bearer).beat.from = press ? 0 : 100000;
            const auto wait = [&](Sim& w) { const Vec2 to = Of(w, bearer).position - w.Hero().position; return press && Length(to) < 2.4f ? Run(to * -1.0f) : Command{}; };
            if (Steps(s, wait, 900, [&] { return Begins(Of(s, bearer), blow); }) < 0) continue;
            CHECK(Steps(s, kNobody, 60, [&] { return Of(s, bearer).action.startup - Of(s, bearer).phaseTick <= 5; }) > 0);
            const Vec2 to = Normalized(Of(s, bearer).position - s.Hero().position);
            StepRoom(s, Dodge(Side(to) * 0.5f + to * 0.87f));
            ++dodged;
            bool hurt = false, struck = false;
            for (int i = 0; i < 70 && !struck; ++i) {
                StepRoom(s, s.Hero().phase == Phase::Dodge ? Command{} : Assault(s, Of(s, bearer), move));
                for (const CombatEvent& e : s.world.Events()) if (e.target == bearer) { struck = true; hurt = e.damage > 0; }
            }
            landed += hurt;
        }
        CHECK(dodged >= 15 && (press ? landed * 2 >= dodged : landed == 0));             // the sickle is short: it does not reach him every time
        std::printf("  bearer: dodged past his %s and struck with %s: %d of %d land\n", press ? "press" : "jab", move.c_str(), landed, dodged);
    }
}

// A stone, a wall or the hero himself keeps him from the place where he would like to stand: he does not push against it for ever, but strikes from
// where he is. Here he is held in the line of a gun that is never empty, with the bundle and without it.
void StrikesFromWhereHeIs() {
    for (const int hits : {6, 0}) {
        Sim s = Yard(5, {-3, 0});
        const FighterId gunner = Join(s, kGunner, {6, 0}), man = Join(s, kBearer, {-1.45f, 0});
        int blows = 0;
        for (int i = 0; i < 1800; ++i) {
            s.world.SetTransform(man, {-1.45f, 0}, Of(s, man).facing);
            Change(s, man).coverHits = hits;
            Mind(s, gunner).count = 0;                                              // never empty
            if (Of(s, gunner).moveIndex < 0) Mind(s, gunner).timer = s.world.Now() + 200;      // never at the end of his patience
            StepRoom(s, Guard({1, 0}));
            const bool first = Begins(Of(s, man), "move_shield_jab");
            blows += first;
            if (first && blows == 1) CHECK(i >= 100);                               // at first he tries to get out of the line
        }
        CHECK(blows >= 5);
        if (blows < 5) std::printf("  bearer: %d blows from the line, %d hits left\n", blows, hits);
    }
}

// Two bearers and two gunners: each has his own. The hero may hide behind a bundle as well.
void ToEachHisOwn() {
    Sim s = Yard(6, {-6, 0});
    const FighterId guns[] = {Join(s, kGunner, {6, 4}), Join(s, kGunner, {6, -4})}, bearers[] = {Join(s, kBearer, {2, 2}), Join(s, kBearer, {2, -2})};
    StepRoom(s, {});
    CHECK(Mind(s, bearers[0]).other == guns[0] && Mind(s, bearers[1]).other == guns[1]);
    Fighter& dies = Change(s, guns[0]);
    dies.health = 0; dies.phase = Phase::Dead;
    StepRoom(s, {});
    CHECK(Mind(s, bearers[0]).other == guns[1] && Mind(s, bearers[1]).other == guns[1]);

    Sim behind = Yard(6, {-1.4f, 0});
    const FighterId gunner = Join(behind, kGunner, {8, 0}), bearer = Join(behind, kBearer, {});
    int shots = 0;
    for (int i = 0; i < 2400; ++i) {
        behind.world.SetTransform(bearer, {}, {1, 0});                              // both are held where they are, the bundle towards the gun
        behind.world.SetTransform(gunner, {8, 0}, Of(behind, gunner).facing);
        StepRoom(behind, {});
        shots += Leaves(Of(behind, gunner));
        CHECK(!Blow(behind.world, behind.player, "move_musketeer_shot"));
    }
    CHECK(shots >= 2);
}

// ---- 铁炮足轻 ----------------------------------------------------------------------------------------------------------------------------

// Steps from the moment the gun is up until the line is fixed; what the hero does about it is given.
struct Aim { Sim s; FighterId gunner; int fixed = -1; };
Aim UntilHeFires(float distance, const std::function<Command(Sim&, int)>& hero) {
    Aim a{Yard(9, {}), kNoFighter};
    a.gunner = Join(a.s, kGunner, {10, 0});
    CHECK(Steps(a.s, kNobody, 200, [&] { return StateOf(a.s, a.gunner) == "musketeer_aim"; }) > 0);
    const Vec2 gun = Of(a.s, a.gunner).position, way = Normalized(a.s.Hero().position - gun);
    a.s.world.SetTransform(a.s.player, gun + way * distance, way * -1.0f);
    int tick = 0;
    a.fixed = Steps(a.s, [&](Sim& s) { return hero(s, ++tick); }, 700, [&] { return StateOf(a.s, a.gunner) == "musketeer_locked"; });
    return a;
}

void WaitsForHim() {
    const std::string& light = Kit(Rank::Ashigaru).light;
    const auto still = [](Sim&, int) { return Command{}; };
    const auto swing = [&](Sim& s, int tick) { return tick == 100 ? Cut(Of(s, 1).position - s.Hero().position, light) : Command{}; };
    const auto walk = [](Sim& s, int) { return Run(Normalized(Of(s, 1).position - s.Hero().position)); };
    // Nobody moves: he fires on his own count, and not a tick earlier. So two who wait for each other never wait for long.
    const int count = UntilHeFires(10, still).fixed;
    CHECK(count >= 299 && count <= 302);
    // A blow within 12 metres brings it on, one beyond them does not. Neither does one while the gun has only just come up.
    const int within = UntilHeFires(11.0f, swing).fixed, beyond = UntilHeFires(12.8f, swing).fixed;
    CHECK(std::abs(within - 101) <= 1 && std::abs(beyond - count) <= 1);
    if (std::abs(within - 101) > 1 || std::abs(beyond - count) > 1) std::printf("  musketeer: %d %d, %d on his own count\n", within, beyond, count);
    const int early = UntilHeFires(9, [&](Sim& s, int tick) { return tick == 2 ? Cut(Of(s, 1).position - s.Hero().position, Kit(Rank::Ashigaru).heavy) : Command{}; }).fixed;
    CHECK(early >= 30);
    // Six metres are his limit.
    Aim near = UntilHeFires(9, walk);
    const float distance = Length(Of(near.s, near.gunner).position - near.s.Hero().position);
    CHECK(near.fixed > 0 && near.fixed < 120 && distance < 6.05f && distance > 5.6f);
    // From here on the line stands: 20 ticks, and whoever leaves it in time is not hit. A guard costs dearly.
    const auto after = [&](Command hero, bool& hit) {
        Aim a = UntilHeFires(10, still);
        const Vec2 line = Of(a.s, a.gunner).facing;
        const float stamina = a.s.Hero().stamina;
        const int leaves = Steps(a.s, [&](Sim&) { CHECK(Dot(Of(a.s, a.gunner).facing, line) > 0.99999f); return hero; }, 60, [&] { return Leaves(Of(a.s, a.gunner)); });
        CHECK(leaves >= 19 && leaves <= 22);
        hit = Steps(a.s, [&](Sim&) { return hero; }, 30, [&] { return Blow(a.s.world, a.s.player, "move_musketeer_shot"); }) > 0;
        return stamina - a.s.Hero().stamina;
    };
    bool hit = false;
    after({}, hit); CHECK(hit);
    after(Run({0, 1}), hit); CHECK(!hit);
    const float paid = after(Guard({1, 0}), hit);
    CHECK(!hit && paid > 50);
}

// Three calls of 70 ticks, always in this order. Struck, he begins the present call anew, neither the next one nor all of them.
void LoadsInThreeCalls() {
    const auto load = [](int strikeAt, std::vector<int>& calls) {
        Sim s = Yard(1, {});
        const FighterId gunner = Join(s, kGunner, {10, 0});
        CHECK(Steps(s, kNobody, 900, [&] { return Leaves(Of(s, gunner)); }) > 0);
        int from = Steps(s, kNobody, 90, [&] { return StateOf(s, gunner) == "musketeer_load_1"; }), all = 1;
        CHECK(from > 0);
        calls.assign(4, 0);
        calls[1] = 1;
        for (; all < 600; ++all) {
            if (all == strikeAt) s.world.SetTransform(s.player, Of(s, gunner).position + Vec2{-2.4f, 0}, {1, 0});      // out of reach of the butt
            StepRoom(s, all == strikeAt ? Cut({1, 0}, Kit(Rank::Ashigaru).light) : Command{});
            const std::string& state = StateOf(s, gunner);
            CHECK(!Leaves(Of(s, gunner)));
            if (state.empty() && Of(s, gunner).phase != Phase::Stagger && Mind(s, gunner).count == 0) break;
            if (state.substr(0, 14) == "musketeer_load") ++calls[static_cast<std::size_t>(state.back() - '0')];
        }
        return all;
    };
    std::vector<int> calls;
    const int whole = load(-1, calls);
    CHECK(whole >= 208 && whole <= 212);
    for (int i = 1; i <= 3; ++i) CHECK(calls[static_cast<std::size_t>(i)] >= 68 && calls[static_cast<std::size_t>(i)] <= 71);
    const int again = load(100, calls);                                             // it lands in the middle of the second call: 40 ticks of it are lost, and those of the stagger
    CHECK(calls[1] <= 71 && calls[2] >= 105 && calls[2] <= 118 && calls[3] <= 71 && again - whole >= 40 + Foe(kGunner).fighter.staggerTicks && again - whole <= 52 + Foe(kGunner).fighter.staggerTicks);
}

// The butt is for whoever comes close while he loads, and for nobody else.
void ButtOnlyWhileHeLoads() {
    int butts = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed, {});
        const FighterId gunner = Join(s, kGunner, {8, 0});
        Tick last = -1000;
        const Bot follow = [&](Sim& sim) { return Run(Of(sim, gunner).position - sim.Hero().position); };
        for (int i = 0; i < 1800; ++i) {
            const int calls = Mind(s, gunner).count;
            StepRoom(s, follow(s));
            if (!Begins(Of(s, gunner), "move_musketeer_butt")) continue;
            ++butts;
            CHECK(calls > 0 && s.world.Now() - last >= 90);
            last = s.world.Now();
        }
    }
    CHECK(butts >= 20);
}

// He does not care who stands in the way when he is startled. When he only follows his count he waits for them to go, but not for ever.
void HisBallKnowsNoFriend() {
    const auto fight = [](bool startled) {
        Sim s = Yard(8, {});
        const FighterId gunner = Join(s, kGunner, {9, 0});
        const FighterId man = s.world.Add(Foe(kSwarmer).fighter, Team::Enemy, {-4, 0}, {1, 0});          // without a brain: he stands where he is put
        CHECK(Steps(s, kNobody, 200, [&] { return StateOf(s, gunner) == "musketeer_aim"; }) > 0);
        int tick = 0;
        s.world.SetTransform(man, (Of(s, gunner).position + s.Hero().position) * 0.5f, {-1, 0});
        const int fixed = Steps(s, [&](Sim&) { return startled && ++tick == 60 ? Cut({1, 0}, Kit(Rank::Ashigaru).light) : Command{}; }, 600, [&] { return StateOf(s, gunner) == "musketeer_locked"; });
        CHECK(Steps(s, kNobody, 60, [&] { return Blow(s.world, man, "move_musketeer_shot"); }) > 0 && s.Hero().health == kTough);
        return fixed;
    };
    CHECK(std::abs(fight(true) - 61) <= 1);
    const int late = fight(false);
    CHECK(late > 380 && late <= 395);
}

// Two of them: one gun is up at a time, and the balls leave at least 125 ticks apart.
void TakeTurns() {
    int shots = 0;
    Tick closest = 100000;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) for (const int capacity : {2, 4}) {
        Sim s = Yard(seed, {}, capacity);
        const FighterId guns[] = {Join(s, kGunner, {8, 3}), Join(s, kGunner, {-7, 5}), Join(s, kGunner, {0, -9})};
        const Bot hero = seed % 2 ? kNobody : With({})(seed);
        Tick last = -1000;
        for (int i = 0; i < 40 * 60; ++i) {
            for (const FighterId id : guns) Change(s, id).health = 45;
            StepRoom(s, hero(s));
            int up = 0;
            for (const FighterId id : guns) {
                up += StateOf(s, id) == "musketeer_aim";
                if (!Leaves(Of(s, id))) continue;
                closest = std::min(closest, s.world.Now() - last);
                last = s.world.Now();
                ++shots;
            }
            CHECK(up <= 1);
        }
    }
    CHECK(shots > 200 && closest >= 125);
}

// Behind a stone nobody is safe for good, and behind a bundle not for long: he comes round it, or fires into it. Then he has to load again.
void NoHidingForEver() {
    for (const int hits : {0, 6}) for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {-2, 0});
        const FighterId gunner = Join(s, kGunner, {8, 0});
        PutCover(s, {}, 0.8f, hits);
        int longest = 0, last = 0;
        for (int i = 0; i < 60 * 60; ++i) {
            StepRoom(s, [&] {                                                      // always on the far side of the stone
                const Vec2 want = Normalized(Of(s, gunner).position) * -1.4f, to = want - s.Hero().position;
                return Length(to) > 0.1f ? Run(to) : Command{};
            }());
            if (Leaves(Of(s, gunner))) last = i;
            longest = std::max(longest, i - last);
        }
        CHECK(longest < 16 * 60);
        if (longest >= 16 * 60) std::printf("  cover with %d hits, seed %d: %.1f s without a shot\n", hits, static_cast<int>(seed), longest / 60.0);
    }
}

// Whoever steps back for a moment while the gun is up does not make him begin anew: it stays up and goes off on its count. Only somebody who is far away,
// or out of its reach when the count is over, makes him take it down and come after him.
void StepsBackWhileHeAims() {
    struct Case { float far; int from, until; bool fires; };
    for (const Case& c : {Case{17.6f, 250, 900, true}, Case{21.5f, 200, 280, true}, Case{21.5f, 250, 420, false}, Case{23.5f, 200, 280, false}}) {
        Sim s = Yard(5, {-6, 0});
        s.edge = 40;
        const FighterId gunner = Join(s, kGunner, {6, 0});
        int up = -1, down = -1, fired = -1;
        for (int i = 0; i < 1200 && fired < 0; ++i) {
            const bool aims = Mind(s, gunner).mechanicState == "musketeer_aim";
            if (aims && up < 0) up = i;
            if (up >= 0 && down < 0 && Mind(s, gunner).mechanicState.empty()) down = i - up;
            const int since = up < 0 ? 0 : i - up;
            s.world.SetTransform(gunner, {6, 0}, Of(s, gunner).facing);
            s.world.SetTransform(s.player, {since >= c.from && since < c.until ? 6.0f - c.far : -6.0f, 0}, {1, 0});
            StepRoom(s, {});
            if (Leaves(Of(s, gunner))) fired = i - up;
        }
        const bool once = down < 0 || down > fired - 25;                             // he has not taken it down before he fired
        CHECK(up >= 0 && fired >= 0 && once == c.fires && (!c.fires || (fired >= 318 && fired <= 325)) && (c.fires || (down >= c.from && down <= 302)));
        if (once != c.fires) std::printf("  musketeer: %.1f m away from %d to %d: down at %d, the ball leaves at %d\n", static_cast<double>(c.far), c.from, c.until, down, fired);
    }
}

// The line comes and goes, as at the edge of a stone where every step changes it: he brings the gun up all the same, whatever the beat is on which it
// does so. And a stone right at the end of his reach, from where he cannot get nearer, holds him up no longer than any other.
void NoTremblingAtTheEdge() {
    for (const auto& [blocked, clear] : std::vector<std::pair<int, int>>{{1, 2}, {2, 1}, {11, 1}, {6, 6}, {23, 1}}) for (int beat = 0; beat < 24; ++beat) {
        Sim s = Yard(static_cast<std::uint64_t>(beat + 1), {});
        const FighterId gunner = Join(s, kGunner, {10, 0});
        PropId stone = -1;
        int up = -1;
        for (int i = 0; i < 600 && up < 0; ++i) {
            s.world.SetTransform(gunner, {10, 0}, Of(s, gunner).facing);
            const bool wants = (i + beat) % (blocked + clear) < blocked;
            if (wants && stone < 0) { PropDef cover; cover.at = {5, 0}; cover.radius = 0.8f; cover.tag = "cover"; stone = s.world.AddProp(cover); }
            if (!wants && stone >= 0) { s.world.RemoveProp(stone); stone = -1; }
            StepRoom(s, {});
            if (StateOf(s, gunner) == "musketeer_aim") up = i;
        }
        CHECK(up >= 0 && up <= 420);
        if (up < 0 || up > 420) std::printf("  musketeer: the line is blocked for %d ticks and clear for %d, beat %d: the gun is up after %d\n", blocked, clear, beat, up);
    }
    for (const float distance : {10.0f, 14.0f, 15.9f, 16.6f}) {
        Sim s = Yard(3, {-8, 0});
        s.edge = 20;
        const FighterId gunner = Join(s, kGunner, {-8 + distance, 0});
        PutCover(s, {-8 + distance * 0.5f, 0}, 0.8f, 0);
        const int up = Steps(s, [&](Sim& w) { w.world.SetTransform(gunner, {-8 + distance, 0}, Of(w, gunner).facing); return Command{}; }, 900, [&] { return StateOf(s, gunner) == "musketeer_aim"; });
        CHECK(up >= 240 && up <= 420);
        if (up < 240 || up > 420) std::printf("  musketeer: held behind a stone %.1f m away the gun is up after %d\n", static_cast<double>(distance), up);
    }
}

// A ball that meets its man right before the muzzle is spent like any other.
void PointBlank() {
    Sim s = Yard(1, {});
    const FighterId gunner = Join(s, kGunner, {0.8f, 0});
    int shots = 0;
    for (int i = 0; i < 1800; ++i) {
        s.world.SetTransform(s.player, Of(s, gunner).position - Of(s, gunner).facing * -0.75f, {1, 0});
        const int calls = Mind(s, gunner).count;
        StepRoom(s, {});
        if (Leaves(Of(s, gunner))) { CHECK(calls == 0); ++shots; }
    }
    CHECK(shots >= 2);
}

// ---- 焙烙手 ------------------------------------------------------------------------------------------------------------------------------

void ThrowsFromAfar() {
    int throws = 0, landed = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed, {});
        s.edge = 40;                                                                // with a wall behind him he throws from nearer
        const FighterId bomber = Join(s, kBomber, {7.5f, 0});
        int weighed = 0;
        Vec2 aimed;
        for (int i = 0; i < 1800; ++i) {
            const Vec2 heroWas = s.Hero().position;
            StepRoom(s, Run(Normalized(Of(s, bomber).position - heroWas) * (i / 45 % 2 == 0 ? 0.5f : -0.5f)));      // to him and away from him, in turns
            const Fighter& f = Of(s, bomber);
            if (Begins(f, "move_bomber_throw")) {
                const float distance = Length(f.position - heroWas);
                CHECK(weighed >= 30 && weighed <= 111 && distance >= 5.9f && distance <= 9.1f);
                ++throws;
            }
            if (Does(f, "move_bomber_throw") && f.phase == Phase::Startup && f.phaseTick <= 30) aimed = heroWas;
            for (const Hazard& h : s.world.Hazards()) if (h.age == 1 && Does(f, "move_bomber_throw")) { CHECK(Length(h.def.from - aimed) < 0.15f); ++landed; }      // where he was when it was settled
            weighed = StateOf(s, bomber) == "bomber_toss" ? weighed + 1 : 0;
        }
    }
    CHECK(throws >= 60 && landed + 20 >= throws);
}

// He waits for open ground, but not for ever. A comrade without a brain stands beside the hero.
void WaitsForOpenGround() {
    const auto weighs = [](bool crowded) {
        Sim s = Yard(3, {});
        const FighterId bomber = Join(s, kBomber, {7.5f, 0});
        if (crowded) s.world.Add(Foe(kSwarmer).fighter, Team::Enemy, {-1.2f, 0}, {1, 0});
        CHECK(Steps(s, kNobody, 300, [&] { return StateOf(s, bomber) == "bomber_toss"; }) > 0);
        return Steps(s, kNobody, 300, [&] { return Begins(Of(s, bomber), "move_bomber_throw"); });
    };
    const int alone = weighs(false), crowded = weighs(true);
    CHECK(alone >= 29 && alone <= 32 && crowded >= 108 && crowded <= 112);

    // A bundle that would be caught is not open ground either, even when the man behind it would not be hurt.
    for (const float distance : {3.3f, 4.2f}) {
        Sim s = Yard(3, {});
        const FighterId bomber = Join(s, kBomber, {7.5f, 0});
        s.world.Add(Foe(kBearer).fighter, Team::Enemy, {-distance, 0}, {1, 0});                // without a brain
        CHECK(Steps(s, kNobody, 300, [&] { return StateOf(s, bomber) == "bomber_toss"; }) > 0);
        const int waits = Steps(s, kNobody, 300, [&] { return Begins(Of(s, bomber), "move_bomber_throw"); });
        CHECK(distance < 4 ? waits >= 108 && waits <= 112 : waits >= 29 && waits <= 32);
    }
}

// The bearer gives ground as soon as one of his own weighs a pot, so that it need not wait for long, and comes back when it has gone off.
void MakesRoomForThePot() {
    int pots = 0, away = 0, back = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed, {});
        s.edge = 30;
        const FighterId bomber = Join(s, kBomber, {7.5f, 0}), bearer = Join(s, kBearer, {-1.6f, 0});
        bool near = false;
        for (int i = 0; i < 1800; ++i) {
            StepRoom(s, {});
            const float distance = Length(Of(s, bearer).position - s.Hero().position);       // the press pushes the hero about
            near = near || distance < 1.8f;
            if (!Begins(Of(s, bomber), "move_bomber_throw")) continue;
            ++pots; away += distance > 3.4f; back += near;
            near = false;
        }
        CHECK(Of(s, bearer).coverHits > 0);
    }
    CHECK(pots >= 80 && away * 10 >= pots * 9 && back * 10 >= pots * 8);
    std::printf("  bearer: %d pots thrown, out of the way of %d, back at the hero before %d\n", pots, away, back);
}

// Over whole fights in the groups that have both: a pot that nobody has kicked breaks the bearer only now and then. Kicked back at him it does.
void HisOwnPotsSpareTheBearer() {
    const std::vector<std::pair<const char*, Maker>> ways = {{"the right answer", With({})}, {"only dodges", OnlyDodges()}, {"stands there", OnlyStands()}};
    int groups = 0;
    for (const auto& [name, maker] : ways) {
        const bool fights = std::string(name) == "the right answer";
        int pots = 0, own = 0, kicked = 0;
        for (const Group& g : AllGroups()) {
            const auto has = [&](const std::string& id) { return std::find(g.ids.begin(), g.ids.end(), id) != g.ids.end(); };
            if (!has(kBearer) || !has(kBomber)) continue;
            ++groups;
            for (int seed = 1; seed <= 60; ++seed) {
                Sim s(static_cast<std::uint64_t>(seed), 2, HeroOf(Rank::Ashigaru, fights ? 110 : kTough), {-7.5f, 0});
                Scatter(s, g.ids, static_cast<std::uint64_t>(seed), true);
                const Bot hero = maker(static_cast<std::uint64_t>(seed) * 31 + 5);
                std::set<HazardId> seen;
                for (int tick = 0; tick < 45 * 60 && Living(s) > 0 && s.Hero().phase != Phase::Dead; ++tick) {
                    StepRoom(s, hero(s));
                    for (const Hazard& h : s.world.Hazards()) pots += seen.insert(h.id).second;
                    for (const CombatEvent& e : s.world.Events()) if (e.outcome == HitOutcome::PostureBroken && e.moveId.substr(0, 11) == "move_bomber" && Of(s, e.target).def.id == kBearer) ++(e.attacker == s.player ? kicked : own);
                }
            }
        }
        std::printf("  bearer: the hero %s: %d pots, %d of them break him unkicked, %d kicked\n", name, pots, own, kicked);
        CHECK(pots >= 500 && own * 20 <= pots);
        if (fights) CHECK(kicked >= 20);
    }
    CHECK(groups == 3 * 9);
}

// Somebody comes close: he drops it between them, runs, and is out of the circle in time. With a wall behind him he only runs.
void DropsAndRuns() {
    int drops = 0, caught = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        Sim s = Yard(seed, {});
        s.edge = 30;
        const FighterId bomber = Join(s, kBomber, {5, 0});
        Change(s, bomber).def.maxHealth = Change(s, bomber).health = kTough;
        Tick last = -1000;
        for (int i = 0; i < 1200; ++i) {
            const Vec2 to = Of(s, bomber).position - s.Hero().position;
            StepRoom(s, Run(to));
            if (Begins(Of(s, bomber), "move_bomber_drop")) { CHECK(Length(to) < 3.0f && s.world.Now() - last >= 200); last = s.world.Now(); ++drops; }
            caught += Blow(s.world, bomber, "move_bomber_drop");
        }
    }
    CHECK(drops >= 60 && caught * 20 <= drops);
    std::printf("  bomber: %d pots dropped before a pursuer, %d of them caught him\n", drops, caught);

    Sim s = Yard(2, {8, 0});
    const FighterId bomber = Join(s, kBomber, {10.6f, 0});
    Mind(s, bomber).count = 20; Mind(s, bomber).nextThink = 1; Mind(s, bomber).lastPosition = {10.6f, 0};
    StepRoom(s, {});
    CHECK(Mind(s, bomber).step == 2 && !Does(Of(s, bomber), "move_bomber_drop") && !s.tokens.Holds(bomber));
}

// Somebody stays behind him, too far for a drop and too near for a throw: he does not run for ever but turns round.
void TurnsOnAPursuer() {
    for (const float gap : {3.8f, 4.5f, 5.2f}) for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {});
        s.edge = 200;                                                               // no wall that would stop him
        const FighterId bomber = Join(s, kBomber, {gap, 0});
        int pots = 0, longest = 0, last = 0;
        for (int i = 0; i < 1800; ++i) {
            const Vec2 to = Of(s, bomber).position - s.Hero().position;
            StepRoom(s, Run(Normalized(to) * std::clamp((Length(to) - gap) * 4.0f, -1.0f, 1.0f)));
            if (Begins(Of(s, bomber), "move_bomber_throw") || Begins(Of(s, bomber), "move_bomber_drop")) { ++pots; last = i; }
            longest = std::max(longest, i - last);
        }
        CHECK(pots >= 3 && longest <= 9 * 60);
        if (pots < 3 || longest > 9 * 60) std::printf("  bomber: pursued at %.1f m, seed %d: %d pots, %.1f s without one\n", static_cast<double>(gap), static_cast<int>(seed), pots, longest / 60.0);
    }
}

// The pot belongs to whoever kicked it last: it goes off among them, and hurts them as it would have hurt him.
void KickedBack() {
    int kicks = 0, paid = 0;
    for (std::uint64_t seed = 1; seed <= 60; ++seed) {
        Sim s = Yard(seed, {});
        Join(s, kBomber, {7, 0}); Join(s, kSwarmer, {4, 2}); Join(s, kSwarmer, {4, -2});
        for (const Actor& a : s.enemies) Change(s, a.id).def.maxHealth = Change(s, a.id).health = kTough;
        const Bot hero = With({})(seed);
        for (int i = 0; i < 1200; ++i) {
            StepRoom(s, hero(s));
            for (const WorldEvent& e : s.world.WorldEvents()) kicks += e.kind == WorldEventKind::PotKicked;
            for (const CombatEvent& e : s.world.Events()) paid += e.attacker == s.player && e.damage > 0 && e.moveId.substr(0, 11) == "move_bomber";
        }
    }
    CHECK(kicks >= 20 && paid * 2 >= kicks);
    std::printf("  bomber: %d pots kicked back, %d men hurt by them\n", kicks, paid);
}

// Two of them never let two circles go off within 30 ticks, so there is always time to get out of the second one as well.
void OneCircleAtATime() {
    int pots = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Sim s = Yard(seed, {}, 4);
        for (const Vec2 at : {Vec2{7, 2}, Vec2{-7, 1}, Vec2{0, 8}}) Join(s, kBomber, at);
        for (const Actor& a : s.enemies) Change(s, a.id).def.maxHealth = Change(s, a.id).health = kTough;
        std::vector<Tick> off;
        for (int i = 0; i < 1800; ++i) { StepRoom(s, {}); for (const Hazard& h : s.world.Hazards()) if (h.age == 1) off.push_back(s.world.Now() + h.def.warn - h.age); }
        std::sort(off.begin(), off.end());
        for (std::size_t i = 1; i < off.size(); ++i) CHECK(off[i] - off[i - 1] >= AttackTokens::kApart);
        pots += static_cast<int>(off.size());
    }
    CHECK(pots >= 300);
}

// ---- The smallest groups: DESIGN.md 8.4, row W3 ----------------------------------------------------------------------------------------------

// They come from anywhere at least seven metres away. A stone and a bundle stand in the yard with every second seed. `cluttered`: more than that, in
// four ways in turn: nothing, two rows as along a trench, three kilns, six things anywhere.
void Scatter(Sim& s, const std::vector<std::string>& ids, std::uint64_t seed, bool cluttered) {
    s.edge = 11;
    if (!cluttered && seed % 2 == 0) { PutCover(s, {0, 4}, 0.8f, 0); PutCover(s, {1, -4}, 0.7f, 6); }
    if (cluttered && seed % 4 == 1) for (int i = 0; i < 4; ++i) for (const float y : {-2.4f, 2.4f}) PutCover(s, {3.4f * static_cast<float>(i) - 5.0f, y}, i == 1 ? 0.7f : 0.9f, i == 1 ? 6 : 0);
    if (cluttered && seed % 4 == 2) for (const Vec2 at : {Vec2{4.0f, 1.8f}, Vec2{-3.4f, 3.0f}, Vec2{-0.5f, -4.4f}}) PutCover(s, at, 1.5f, 0);
    if (cluttered && seed % 4 == 3) {
        Rng put(seed * 991);
        for (int tries = 0; tries < 60 && s.posts.size() < 6; ++tries) {
            const Vec2 at{put.Unit() * 20 - 10, put.Unit() * 20 - 10};
            const bool bundle = s.posts.size() % 2 == 1, fits = Length(at) < 8.5f && Length(at - s.Hero().position) > 2.5f && std::none_of(s.posts.begin(), s.posts.end(), [&](const Post& p) { return Length(p.at - at) < p.radius + 2.0f; });
            if (fits) PutCover(s, at, bundle ? 0.7f : 0.9f, bundle ? 6 : 0);
        }
    }
    Rng place(seed * 77);
    for (const std::string& id : ids) {
        const auto free = [&](Vec2 at) {
            const auto apart = [&](const auto& all, float least, auto where) { return std::none_of(all.begin(), all.end(), [&](const auto& one) { return Length(where(one) - at) < least; }); };
            return Length(at) <= 10 && Length(at - s.Hero().position) >= 7 && apart(s.posts, 1.5f, [](const Post& p) { return p.at; }) && apart(s.enemies, 1.2f, [&](const Actor& a) { return Of(s, a.id).position; });
        };
        Vec2 at;
        do at = {place.Unit() * 22 - 11, place.Unit() * 22 - 11}; while (!free(at));
        Join(s, id, at);
    }
}
constexpr int kFights = 240;                    // of every program
constexpr float kLimit = 90.0f;                 // seconds; whoever has not won by then has not won

// The programs of chapter 1 were written for the sickle. They keep it in their belt here, and each of them also fights with the spear.
FighterDef Veteran() {
    FighterDef hero = HeroOf(Rank::Ashigaru, 110);
    hero.moves.push_back(MoveNamed(HeroOf(Rank::Peasant), kSickle));
    hero.moves.back().next.clear();
    return hero;
}
struct Result { Score score; std::map<std::string, float> from; };          // from: health lost to each of them, on average
Result Fights(const std::vector<std::string>& ids, const Maker& maker) {
    Result result;
    Score& score = result.score;
    for (int seed = 1; seed <= kFights; ++seed) {
        Sim s(static_cast<std::uint64_t>(seed), 2, Veteran(), {-7.5f, 0});
        Scatter(s, ids, static_cast<std::uint64_t>(seed), false);
        float total = 0, left = 0;
        for (const Actor& a : s.enemies) total += a.def.fighter.maxHealth;
        const Bot bot = maker(static_cast<std::uint64_t>(seed) * 31 + 5);
        int tick = 0;
        while (tick < static_cast<int>(kLimit * 60) && Living(s) > 0 && s.Hero().phase != Phase::Dead) {
            StepRoom(s, bot(s));
            ++tick;
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0 && e.attacker != kNoFighter) result.from[Of(s, e.attacker).def.id.substr(6)] += e.damage / static_cast<float>(kFights);
        }
        for (const Actor& a : s.enemies) left += Of(s, a.id).health;
        Count(score, s, Living(s) == 0, tick, total - left);
    }
    Average(score);
    return result;
}
// How a wrong answer has to fail: by the win rate alone, or by that or the health it costs, or by either of them or by taking two and a half times as long.
// Printed: it need not, and is only shown to be honest about it.
enum class Fails { ByWins, ByWinsOrHealth, ByTimeAsWell, Printed };
struct Way { std::string name; Maker maker; Fails how = Fails::ByWinsOrHealth; };
struct Trial { std::string title; std::vector<std::string> ids; Maker right; std::vector<Way> wrong; };

Ideas Wrong(ShieldIdea idea, GunIdea gun) { Ideas ideas; ideas.shield = idea; ideas.gun = gun; return ideas; }
Ideas Wrong(GunIdea idea) { Ideas ideas; ideas.gun = idea; return ideas; }
Ideas Wrong(PotIdea idea) { Ideas ideas; ideas.pot = idea; return ideas; }

std::vector<Trial> Trials() {
    const GunIdea looksOnlyAtHim = GunIdea::Overlook;
    // The ways of chapter 1 must fail against the bearer because he does not fall to them, and not only because a gun stands behind him.
    const std::vector<Way> bearer = {
        {"round him", With(Wrong(ShieldIdea::Circle, looksOnlyAtHim)), Fails::ByWins}, {"one blow after each of his", With(Wrong(ShieldIdea::AfterHisBlow, looksOnlyAtHim)), Fails::ByTimeAsWell}, {"light blows without end", With(Wrong(ShieldIdea::Chip, looksOnlyAtHim))},
        {"spear wall: TakeFlank, sickle", Old(TakeFlank), Fails::ByWins}, {"spear wall: TakeFlank, spear", Old(WithSpear(TakeFlank)), Fails::ByWins},
        {"swarmer: Punish, sickle", Old(DodgeWell), Fails::ByWins}, {"swarmer: Punish, spear", Old(WithSpear(DodgeWell)), Fails::ByWins}};
    std::vector<Way> besideAGun = bearer;
    besideAGun[1].how = Fails::ByWinsOrHealth;
    besideAGun.push_back({"(round him, but baits the gun)", With(Wrong(ShieldIdea::Circle, GunIdea::Bait)), Fails::Printed});
    besideAGun.push_back({"(after his blows, but baits the gun)", With(Wrong(ShieldIdea::AfterHisBlow, GunIdea::Bait)), Fails::Printed});
    return {
        {"bearer", {kBearer}, With({}), bearer},
        {"bearer + swarmer (drill_yard 1)", {kBearer, kSwarmer}, With({}), bearer},
        {"bearer + musketeer", {kBearer, kGunner}, With({}), besideAGun},
        {"musketeer + swarmer", {kGunner, kSwarmer}, With({}), {
            {"runs at him", With(Wrong(GunIdea::RushIn))}, {"trades blows in his line", With(Wrong(GunIdea::TradeBlows))}, {"holds the guard against it", With(Wrong(GunIdea::Block))},
            {"archer: CloseBetweenShots, sickle", Old(CloseBetweenShots)}, {"archer: CloseBetweenShots, spear", Old(WithSpear(CloseBetweenShots))}}},
        {"bomber + 2 swarmers", {kBomber, kSwarmer, kSwarmer}, With({}), {
            {"guards and waits", With(Wrong(PotIdea::StandAndGuard))}, {"dodges and stays", With(Wrong(PotIdea::DodgeOnTheSpot))},
            {"archer: CloseBetweenShots, sickle", Old(CloseBetweenShots)}, {"archer: CloseBetweenShots, spear", Old(WithSpear(CloseBetweenShots))}}}};
}
void TheRightAnswerPays(const Trial& t) {
    const auto show = [](const std::string& name, const Result& r) {
        Show(name, r.score);
        std::printf("  %-44s ", "    lost to");
        for (const auto& [who, health] : r.from) std::printf(" %s %.1f", who.c_str(), static_cast<double>(health));
        std::puts(r.from.empty() ? " nobody" : "");
    };
    std::printf("%s\n", t.title.c_str());
    const Result best = Fights(t.ids, t.right);
    const Score& right = best.score;
    show("the right answer", best);
    CHECK(right.fights >= 200 && right.wins * 10 >= right.fights * 9);
    for (const Way& way : t.wrong) {
        const Result result = Fights(t.ids, way.maker);
        const Score& score = result.score;
        show(way.name, result);
        const bool wins = score.wins * 2 < right.wins, health = score.lost >= 1.5f * right.lost, time = score.seconds >= 2.5f * right.seconds;
        std::printf("  %-44s  %s\n", "    fails by", wins ? "the win rate" : health ? "the health it costs" : time ? "the time it takes, and by nothing else" : "nothing");
        CHECK(way.how == Fails::Printed || wins || (way.how != Fails::ByWins && health) || (way.how == Fails::ByTimeAsWell && time));
    }
}

// ---- Every group of the chapter -----------------------------------------------------------------------------------------------------------------

std::vector<Group> AllGroups() {
    std::vector<Group> all;
    const ChapterDef& chapter = shipped::Both().chapters.at(1);
    for (const RoomDef& r : chapter.rooms) for (std::size_t i = 0; i < r.groups.size(); ++i) all.push_back({r.id.substr(9) + " " + std::to_string(i + 1), r.groups[i], r.kind == RoomKind::Elite ? 27.0f : 20.0f});
    for (std::size_t i = 0; i < chapter.deck.size(); ++i) all.push_back({"deck " + std::to_string(i + 1), chapter.deck[i], 20.0f});
    return all;
}
bool IsNew(const std::string& id) { return id == kBearer || id == kGunner || id == kBomber; }

struct Log {
    Tick nearest = 1000;                        // between two circles
    int fights = 0, wins = 0, late = 0, pots = 0, ownPots = 0, balls = 0, ownBalls = 0;
    int longIdle = 0, longSilence = 0;          // fights with more than 8 and more than 16 seconds of it
    float lost = 0, seconds = 0, longest = 0, idle = 0, silence = 0;      // idle: of the new ones, standing about with nothing in hand; silence: between two balls
    std::string idler;
};
void Watch(const Group& g, int seed, const Bot& hero, float health, float limit, bool cluttered, Log& log) {
    Sim s(static_cast<std::uint64_t>(seed), 2, HeroOf(Rank::Ashigaru, health), {-7.5f, 0});
    Scatter(s, g.ids, static_cast<std::uint64_t>(seed), cluttered);
    struct Man { Vec2 at; int still = 0; };
    std::map<FighterId, Man> men;
    std::map<HazardId, bool> pots;                                                 // whether whoever threw it is caught
    std::vector<Tick> off;
    int tick = 0, quiet = 0;
    float stood = 0, silent = 0;
    while (tick < static_cast<int>(limit * 60) && Living(s) > 0 && s.Hero().phase != Phase::Dead) {
        StepRoom(s, hero(s));
        ++tick; ++quiet;
        const bool others = Living(s) > 1;
        bool gun = false;
        for (const Actor& a : s.enemies) {
            const Fighter& f = Of(s, a.id);
            Man& man = men[a.id];
            const bool busy = !InFight(f) || (f.phase != Phase::Idle && f.phase != Phase::Guard) || !a.memory.mechanicState.empty();
            if (busy || !others || Length(f.position - man.at) > 0.4f) man = {f.position, 0}; else ++man.still;
            if (const float idle = static_cast<float>(man.still) / 60.0f; IsNew(f.def.id)) { stood = std::max(stood, idle); if (idle > log.idle) { log.idle = idle; log.idler = f.def.id; } }
            gun = gun || (f.def.id == kGunner && InFight(f));
            if (Leaves(f)) { ++log.balls; quiet = 0; }
        }
        if (!gun) quiet = 0;
        silent = std::max(silent, static_cast<float>(quiet) / 60.0f);
        for (const Hazard& h : s.world.Hazards()) {
            if (pots.emplace(h.id, false).second) { ++log.pots; off.push_back(s.world.Now() + h.def.warn - h.age); }
        }
        for (const CombatEvent& e : s.world.Events()) {
            const bool own = e.target != s.player && e.damage > 0 && e.attacker != s.player;
            log.ownBalls += own && e.moveId == "move_musketeer_shot";
            log.ownPots += own && e.moveId.substr(0, 11) == "move_bomber" && Of(s, e.target).def.id == kBomber;
        }
    }
    log.silence = std::max(log.silence, silent); log.longIdle += stood > 8; log.longSilence += silent > 16;
    // In chapter 2 nobody has a blow that must not be dodged, so what is left to keep apart are the circles.
    std::sort(off.begin(), off.end());
    for (std::size_t i = 1; i < off.size(); ++i) log.nearest = std::min(log.nearest, off[i] - off[i - 1]);
    const float seconds = static_cast<float>(tick) / 60.0f;
    ++log.fights; log.wins += Living(s) == 0; log.late += seconds > 2 * g.budget; log.lost += s.Hero().def.maxHealth - s.Hero().health; log.seconds += seconds; log.longest = std::max(log.longest, seconds);
}
void EveryGroup(const Group& g) {
    constexpr int kSeeds = 120;                 // some groups see one pot in a fight: with 40 fights one more or less of them decided about the share of the caught
    Log log;
    for (int seed = 1; seed <= kSeeds; ++seed) Watch(g, seed, With({})(static_cast<std::uint64_t>(seed) * 31 + 5), 110, 120, false, log);
    const float n = static_cast<float>(log.fights);
    std::string who;
    for (const std::string& id : g.ids) who += " " + id.substr(6);
    std::printf("  %-18s wins %3d/%d  lost %5.1f  %5.1f s, longest %5.1f  idle %4.1f  pots %3d, thrower caught %2d  balls %3d, own men %3d %s\n", g.name.c_str(), log.wins, log.fights, static_cast<double>(log.lost / n), static_cast<double>(log.seconds / n), static_cast<double>(log.longest), static_cast<double>(log.idle), log.pots, log.ownPots, log.balls, log.ownBalls, who.c_str());
    CHECK(log.wins * 10 >= log.fights * 8);
    CHECK(log.seconds / n <= 2 * g.budget && log.late * 20 <= log.fights && log.longest <= 3.5f * g.budget);
    CHECK(log.idle <= 8);
    CHECK(log.nearest >= AttackTokens::kApart - 6);                                 // a blow of the hero can freeze one of the two throwers for a few ticks
    if (log.nearest < AttackTokens::kApart) std::printf("    two circles %d ticks apart\n", log.nearest);
    CHECK(log.ownPots * 10 <= log.pots && log.ownBalls * 4 <= log.balls);

    // Against somebody who waits nobody falls asleep either, wherever the stones lie, and the guns keep firing: whoever is behind a stone, without a
    // place to stand or without his bundle once stood still for the rest of the fight. It is rare, so it takes many fights to see it. Measured over all
    // groups: idle for more than 8 s in 1 fight of 31200, before the repair in 171; the longest silence 19.4 s, before it 37.9 s.
    const std::vector<std::pair<const char*, Maker>> waiting = {{"only dodges", OnlyDodges()}, {"only guards", OnlyGuards()}, {"stands there", OnlyStands()}};
    for (const auto& [name, maker] : waiting) {
        Log waits;
        for (int seed = 1; seed <= 200; ++seed) Watch(g, seed, maker(static_cast<std::uint64_t>(seed) * 31 + 5), kTough, 45, true, waits);
        const bool lively = waits.idle <= 10 && waits.longIdle * 100 <= waits.fights && waits.silence <= 22 && waits.longSilence * 100 <= 3 * waits.fights;
        CHECK(lively);
        if (!lively || waits.longIdle > 0) std::printf("    the hero %s: idle %.1f s (%s), %d fights over 8 s; %.1f s without a shot, %d fights over 16 s\n", name, static_cast<double>(waits.idle), waits.idler.c_str(), waits.longIdle, static_cast<double>(waits.silence), waits.longSilence);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    void (*const rules[])() = {NobodyThere, Rules, NobodyIsHeldInPlace, StruckBeforeLoosing, OutOfTheFire, TakesTheBundleOutOfTheFire, SameSeedSameFight, AbsurdNumbers, StandsBesideAndSteps, BehindTheBundle, SetsItDown, HeavyBlowsShakeHim, WithoutHisBundle, NobodyGetsRoundHim, DodgedPast, StrikesFromWhereHeIs, ToEachHisOwn,
        WaitsForHim, LoadsInThreeCalls, ButtOnlyWhileHeLoads, HisBallKnowsNoFriend, TakeTurns, NoHidingForEver, StepsBackWhileHeAims, NoTremblingAtTheEdge, PointBlank, ThrowsFromAfar, WaitsForOpenGround, MakesRoomForThePot, HisOwnPotsSpareTheBearer, DropsAndRuns, TurnsOnAPursuer, KickedBack, OneCircleAtATime};
    int job = 0;
    for (const auto rule : rules) if (shard.Owns(job++)) rule();
    for (const Trial& t : Trials()) if (shard.Owns(job++)) TheRightAnswerPays(t);
    for (const Group& g : AllGroups()) if (shard.Owns(job++)) EveryGroup(g);
    return Report("ai_ch2");
}
