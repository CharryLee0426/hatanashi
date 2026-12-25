// The three enemies of chapter 3 in the simulated room: what each of them does and never does, that the right answer of DESIGN.md 3.3 beats him
// while the wrong ones and the ways of the enemies he resembles do not, and how every group of the chapter with one of them in it plays out.
// Shards: 4
//
// The programs that fight here notice a change after 15 to 30 ticks and know one idea. They say nothing about how it feels to play against them.
#include "BotsCh3.h"
#include "Hash.h"
using namespace ch3;

namespace {

constexpr float kTough = 1.0e6f;
const Bot kNobody = [](Sim&) { return Command{}; };

Sim Yard(std::uint64_t seed, Vec2 hero = {}, int capacity = 2, float health = kTough) { return Sim(seed, capacity, Hero(health), hero); }
const Fighter& Of(const Sim& s, FighterId id) { return *s.world.Find(id); }
Fighter& Change(Sim& s, FighterId id) { return *s.world.FindMutable(id); }
BrainMemory& Mind(Sim& s, FighterId id) { for (Actor& a : s.enemies) if (a.id == id) return a.memory; std::abort(); }
bool Does(const Fighter& f, const std::string& move) { const MoveDef* m = MoveOf(f); return m && m->id == move; }
bool Begins(const Fighter& f, const std::string& move) { return Does(f, move) && f.phase == Phase::Startup && f.phaseTick == 0; }
// Tells once for every swing that its blade is where it hurts: whoever is met there stops for a moment, and stays on that tick.
struct Blades {
    std::map<FighterId, int> told;
    bool Falls(const Fighter& f, const std::string& move = {}) {
        if (!MoveOf(f) || f.phase != Phase::Active || f.phaseTick != 0 || (!move.empty() && !Does(f, move))) return false;
        const auto [at, first] = told.emplace(f.id, f.action.swing);
        const bool falls = first || at->second != f.action.swing;
        at->second = f.action.swing;
        return falls;
    }
};
void Looks(Sim& s, Vec2 way) { s.world.SetTransform(s.player, s.Hero().position, Normalized(way)); }
float DegreesFrom(Vec2 a, Vec2 b) { return std::acos(std::clamp(Dot(Normalized(a), Normalized(b)), -1.0f, 1.0f)) * 57.29578f; }
Vec2 Turned(Vec2 v, float degrees) { const float c = std::cos(degrees / 57.29578f), n = std::sin(degrees / 57.29578f); return {v.x * c - v.y * n, v.x * n + v.y * c}; }
void MakeTough(Sim& s) { for (const Actor& a : s.enemies) Change(s, a.id).def.maxHealth = Change(s, a.id).health = kTough; }
// Steps until something is true; -1 when it does not come true in time.
template <class Until> int Steps(Sim& s, const Bot& hero, int most, Until until) {
    for (int i = 1; i <= most; ++i) { StepRoom(s, hero(s)); if (until()) return i; }
    return -1;
}
void Hides(Sim& s, const std::vector<Vec2>& at) {
    std::vector<PointDef> points;
    for (const Vec2 one : at) points.push_back({"hide", static_cast<int>(points.size()), one, Normalized(one) * -1.0f, 0.9f});
    s.world.SetPoints(points);
}
const std::vector<Vec2> kThreePlaces{{-2, 7.0f}, {5.5f, -5.0f}, {6.5f, 4.0f}};
Ideas Wrong(SwordIdea idea) { Ideas ideas; ideas.sword = idea; return ideas; }
Ideas Wrong(BackIdea idea) { Ideas ideas; ideas.back = idea; return ideas; }
Ideas Wrong(ForkIdea idea) { Ideas ideas; ideas.fork = idea; return ideas; }

// ---- What is true of all three -----------------------------------------------------------------------------------------------------------

void NobodyThere() {
    for (const std::string& id : {kDuelist, kAmbusher, kGrappler}) {
        const EnemyDef& def = Foe(id);
        for (const FighterId target : {kNoFighter, 99, 0, 1}) {                     // nobody, nobody any more, himself, a comrade
            CombatWorld w; AttackTokens tokens(2); Rng rng(5); BrainMemory memory;
            const FighterId self = w.Add(def.fighter, Team::Enemy, {}, {1, 0}); w.Add(def.fighter, Team::Enemy, {1, 0}, {1, 0});
            for (int i = 0; i < 400; ++i) {
                const Command c = ThinkEnemy(def, memory, w, self, target, tokens, rng);
                CHECK(c.kind != CommandKind::Attack && tokens.InUse() == 0 && memory.mechanicState.empty() && !w.Find(self)->unseen);
                w.Submit(self, c); w.Step(true);
            }
            CHECK(Length(w.Find(self)->position) == 0 && w.Find(self)->phase == Phase::Idle);
        }
        // The hero dies, or he does, at any moment: the turn is given back, nothing is shown any more and nobody strikes the dead.
        for (const bool heroDies : {true, false}) for (int when = 40; when < 640; when += 37) {
            Sim s = Yard(7, {}, 1);
            Hides(s, kThreePlaces);
            const FighterId self = Join(s, id, {id == kAmbusher ? -5.0f : 4.0f, 0});
            for (int i = 0; i < when; ++i) StepRoom(s, {});
            Fighter& dies = Change(s, heroDies ? s.player : self);
            dies.health = 0; dies.phase = Phase::Dead; dies.moveIndex = -1;
            for (int i = 0; i < 120; ++i) { StepRoom(s, {}); CHECK(!Starts(Of(s, self)) || i == 0); }
            CHECK(s.tokens.InUse() == 0 && StateOf(s, self).empty() && !Of(s, self).unseen);
        }
    }
}

// No more of them strike than may, every blow is announced long enough and fixed in time, and none begins out of reach. Of the men who hide and of
// the catchers there is one at a time, and the former has a place of his own beside the others.
void Rules() {
    const std::vector<std::vector<std::string>> groups = {{kDuelist, kAmbusher, kGrappler, kSwarmer}, {kDuelist, kDuelist, kDuelist}, {kAmbusher, kAmbusher, kGrappler, kDuelist}, {kGrappler, kGrappler, kSpear, kSwarmer}, {kDuelist, kDuelist}, {kAmbusher, kAmbusher, kAmbusher}};
    std::set<std::string> seen;
    int four = 0;
    for (const auto& ids : groups) for (std::uint64_t seed = 1; seed <= 10; ++seed) for (const int capacity : {1, 2, 4}) {
        Sim s = Yard(seed, {}, capacity);
        Hides(s, kThreePlaces);
        for (std::size_t i = 0; i < ids.size(); ++i) Join(s, ids[i], {i % 2 == 0 ? 7.0f : -7.0f, static_cast<float>(i) * 2.0f - 3.0f});
        MakeTough(s);
        const Bot hero = With({})(seed);
        std::vector<Vec2> facing(8);
        for (int i = 0; i < 1800; ++i) {
            StepRoom(s, hero(s));
            int striking = 0, hidden = 0, catchers = 0;
            for (const Actor& a : s.enemies) {
                const Fighter& f = Of(s, a.id);
                const MoveDef* m = MoveOf(f);
                hidden += f.def.id == kAmbusher && Attacking(f); catchers += f.def.id == kGrappler && Attacking(f); striking += Attacking(f);
                if (Starts(f)) {
                    seen.insert(m->id);
                    CHECK(f.action.startup >= (m->telegraph == Telegraph::Normal ? 20 : 36));
                    CHECK(Length(s.heroBefore - f.position) <= m->range + m->lunge + s.Hero().def.radius + (m->id.find("cut_2") + m->id.find("cut_3") < 40 ? 0.35f : 0.0f));     // he follows through a little way
                    CHECK(f.phase == Phase::Startup && !f.unseen);
                }
                const bool fixed = Attacking(f) && f.phaseTick > 0 && f.hitstop == 0 && (f.phase == Phase::Active || f.phaseTick > f.action.tracking);
                if (fixed) CHECK(Dot(f.facing, facing[static_cast<std::size_t>(f.id)]) > 0.9999f);
                facing[static_cast<std::size_t>(f.id)] = f.facing;
                if (f.unseen) CHECK(f.def.id == kAmbusher && StateOf(s, a.id) == "ambusher_hide" && Length(f.desiredVelocity) < 0.02f);
            }
            CHECK(hidden <= 1 && catchers <= 1 && striking - hidden <= capacity && striking <= AttackTokens::kMostAttackers);
            four += striking - hidden == capacity && hidden == 1;
        }
    }
    CHECK(four > 0);                                                                // he really comes when all the other places are taken
    for (const char* move : {"move_duelist_cut_1", "move_duelist_cut_2", "move_duelist_cut_3", "move_duelist_held", "move_ambusher_leap", "move_ambusher_low_cut", "move_grappler_hook", "move_grappler_rope", "move_grappler_shove"}) {
        CHECK(seen.count(move) == 1);
        if (seen.count(move) == 0) std::printf("  nobody has used %s\n", move);
    }
}

// One button, pressed for ever, holds none of them in place.
void NobodyIsHeldInPlace() {
    for (const std::string& id : {kDuelist, kAmbusher, kGrappler}) for (const std::string& button : {Kit(Rank::Samurai).light, Kit(Rank::Samurai).thrust, Kit(Rank::Samurai).heavy}) {
        int longest = 0;
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            Sim s = Yard(seed);
            Hides(s, kThreePlaces);
            const FighterId self = Join(s, id, {2, 0});
            Change(s, self).def.maxHealth = kTough;
            const Bot press = Press(button);
            for (int i = 0, last = 0; i < 40 * 60; ++i) {
                Change(s, self).health = kTough;
                StepRoom(s, press(s));
                const Fighter& f = Of(s, self);
                if (Starts(f) || f.phase == Phase::Broken || Does(f, "move_ambusher_vanish")) last = i;
                longest = std::max(longest, i - last);
            }
        }
        CHECK(longest < 6 * 60);
        if (longest >= 6 * 60) std::printf("  %s, %s: %.1f s without an attack\n", id.c_str(), button.c_str(), longest / 60.0);
    }
}

// Whoever is struck while he hides, steps in or swings gives up his turn on the next tick, shows nothing any more and can be seen.
void StruckInTheMiddle() {
    for (const std::string& id : {kDuelist, kAmbusher, kGrappler}) for (const Phase how : {Phase::Stagger, Phase::Broken}) for (const bool swings : {false, true}) for (std::uint64_t seed = 1; seed <= 5; ++seed) {
        Sim s = Yard(seed, {}, 1);
        Hides(s, kThreePlaces);
        const FighterId self = Join(s, id, {id == kAmbusher ? -5.0f : 4.0f, 0});
        const Bot looks = [&](Sim& x) { if (!swings) Looks(x, Of(x, self).position); return Command{}; };        // under his eyes the man who hides goes home first
        const int reached = Steps(s, looks, 1200, [&] { return swings ? Starts(Of(s, self)) : id == kAmbusher ? Of(s, self).unseen : s.tokens.Holds(self); });
        CHECK(reached > 0);
        Fighter& f = Change(s, self);
        f.phase = how; f.phaseTick = 0; f.moveIndex = -1;
        StepRoom(s, {});
        CHECK(!s.tokens.Holds(self) && StateOf(s, self).empty() && !Of(s, self).unseen && s.world.Projectiles().empty());
        CHECK(Steps(s, kNobody, 1500, [&] { return Starts(Of(s, self)); }) > 0);     // and he fights on
    }
}

// Whoever stands where something is about to go off gets out of there, whatever he is doing, as long as he can walk at all. Out of his hiding place too.
void OutOfTheFire() {
    int tried = 0;
    for (const std::string& id : {kDuelist, kAmbusher, kGrappler}) for (int when = 30; when < 1600; when += 45) {
        Sim s = Yard(static_cast<std::uint64_t>(when), {});
        Hides(s, kThreePlaces);
        const FighterId self = Join(s, id, {id == kAmbusher ? 6.0f : 4.0f, 0});
        for (int i = 0; i < when; ++i) StepRoom(s, {});
        if (Of(s, self).phase != Phase::Idle && Of(s, self).phase != Phase::Guard) continue;
        HazardDef fire;
        fire.from = Of(s, self).position + Vec2{0.4f, 0.3f}; fire.radius = 1.5f; fire.warn = 75; fire.active = 1; fire.damage = 5; fire.cause = "test_fire";
        s.world.AddHazard(fire);
        bool burnt = false;
        for (int i = 0; i < 80; ++i) { StepRoom(s, {}); burnt = burnt || std::any_of(s.world.Events().begin(), s.world.Events().end(), [&](const CombatEvent& e) { return e.target == self && e.moveId == "test_fire"; }); }
        ++tried;
        CHECK(!burnt);
        if (burnt) std::printf("  %s burns, from tick %d\n", id.c_str(), when);
    }
    CHECK(tried >= 50);
}

void SameSeedSameFight() {
    const auto fight = [](std::uint64_t seed) {
        Sim s = Yard(seed, {-6, 0}, 2, 120);
        Hides(s, kThreePlaces);
        for (const std::string& id : {kDuelist, kAmbusher, kGrappler, kAmbusher, kDuelist}) Join(s, id, {6, static_cast<float>(s.enemies.size()) * 2 - 4});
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
    for (const std::string& id : {kDuelist, kAmbusher, kGrappler}) for (const float number : {0.0f, -5.0f, 1.0e6f}) for (const bool two : {false, true}) {
        Sim s = Yard(2);
        Hides(s, kThreePlaces);
        Join(s, id, {3, 0});
        if (two) Join(s, id, {-3, 0});
        for (Actor& a : s.enemies) { for (auto& [name, value] : a.def.tuning) value = number; a.def.thinkInterval = 0; a.def.preferredRange = number; }
        for (int i = 0; i < 1200; ++i) StepRoom(s, {});
        for (const Actor& a : s.enemies) CHECK(std::isfinite(Of(s, a.id).position.x) && std::isfinite(Of(s, a.id).facing.x));
        CHECK(s.tokens.InUse() <= 3);
    }
}

// ---- 城下剑客 ------------------------------------------------------------------------------------------------------------------------------

// Eight of ten blows that begin before his eyes, and none that begins behind them.
void GuardsWhatHeSees() {
    const auto share = [](float guards, float degrees) {
        int blows = 0, caught = 0;
        for (std::uint64_t seed = 1; seed <= 150; ++seed) {
            Sim s = Yard(seed);
            const FighterId self = Join(s, kDuelist, {4, 0});
            for (auto& [name, value] : s.enemies[0].def.tuning) if (name == "guard_share") value = guards;
            for (int n = 0; n < 6; ++n) {
                Change(s, self).health = kTough; Change(s, self).posture = 0;
                for (int i = 0; i < 100; ++i) StepRoom(s, {});                      // so the next one is not in a row with the last
                if (Steps(s, kNobody, 400, [&] { const Fighter& f = Of(s, self); return f.phase == Phase::Idle && f.staggerImmune == 0 && !s.tokens.Holds(self); }) < 0) continue;
                // From one tick to the next the hero stands beside him or behind him, and strikes.
                const Vec2 looks = Mind(s, self).lastPosition, way = Turned(looks, degrees);
                s.world.SetTransform(s.player, Of(s, self).position + way * 1.4f, way * -1.0f);
                StepRoom(s, Cut(way * -1.0f, Kit(Rank::Samurai).light));
                for (int i = 0; i < 14; ++i) {
                    StepRoom(s, {});
                    for (const CombatEvent& e : s.world.Events()) if (e.target == self && e.attacker == s.player) { ++blows; caught += e.outcome == HitOutcome::Blocked; }
                }
            }
        }
        CHECK(blows >= 200);
        return static_cast<float>(caught) / static_cast<float>(std::max(blows, 1));
    };
    const float front = share(0.8f, 0), side = share(0.8f, 60), behind = share(0.8f, 150), across = share(0.8f, 95);
    std::printf("  duelist: catches %.0f %% from in front, %.0f %% at 60 degrees, %.0f %% at 95, %.0f %% from behind\n", static_cast<double>(front * 100), static_cast<double>(side * 100), static_cast<double>(across * 100), static_cast<double>(behind * 100));
    CHECK(front > 0.74f && front < 0.86f && side > 0.7f && across == 0 && behind == 0);
    CHECK(share(0.0f, 0) == 0 && share(1.0f, 0) > 0.98f);
}

// The third blow in a row that he catches he answers, and his blade is there 20 ticks later. In a row are they as long as no blade of his has met the
// player meanwhile and five seconds have not gone by: whoever cuts twice, runs away and comes back goes on counting for him.
void AnswersTheThird() {
    struct Answer { int blocked = 0, met = 0; Tick delay = -1; bool shown = false; };
    enum class Rest { Stays, RunsAway, IsMet };
    const auto string = [](int cuts, int inOne, int pause, Rest how) {              // `inOne`: so many of them without a rest between
        Answer out;
        Sim s = Yard(3);
        const FighterId self = Join(s, kDuelist, {1.7f, 0});
        for (auto& [name, value] : s.enemies[0].def.tuning) if (name == "guard_share") value = 1;
        s.enemies[0].def.aggression = 0;                                            // he begins nothing himself
        MakeTough(s);
        for (int i = 0; i < 20; ++i) StepRoom(s, {});
        Tick last = 0;
        for (int i = 0, rest = 0; i < 3600; ++i) {
            const Fighter& me = s.Hero();
            --rest;
            const bool away = how == Rest::RunsAway && rest > 0 && rest < pause - 30;        // his own recovery holds him that long
            s.world.SetTransform(self, {1.7f, 0}, Of(s, self).facing);
            if (rest >= 0) s.world.SetTransform(s.player, {away ? -5.0f : 0.0f, 0}, {1, 0});
            if (how == Rest::IsMet && rest == pause - 5) {                           // a blade of his that nobody has caught
                Fighter& f = Change(s, self);
                while (++f.moveIndex < static_cast<int>(f.def.moves.size()) && f.def.moves[static_cast<std::size_t>(f.moveIndex)].id != "move_duelist_cut_1") {}
                f.phase = Phase::Startup; f.phaseTick = 33; f.action.startup = 34; f.action.swing += 1000; f.facing = {-1, 0};
            }
            StepRoom(s, out.blocked < cuts && rest <= 0 && me.phase != Phase::Startup ? Cut(Of(s, self).position - me.position, Kit(Rank::Samurai).light) : Command{});
            for (const CombatEvent& e : s.world.Events()) out.met += e.target == s.player;
            for (const CombatEvent& e : s.world.Events()) if (e.target == self) { CHECK(e.outcome == HitOutcome::Blocked); ++out.blocked; last = s.world.Now(); if (out.blocked % inOne == 0) rest = pause; }
            if (Begins(Of(s, self), "move_duelist_riposte")) { out.delay = s.world.Now() - last; out.shown = StateOf(s, self) == "duelist_caught"; break; }
        }
        return out;
    };
    const Answer row = string(3, 3, 0, Rest::Stays);
    CHECK(row.blocked == 3 && row.delay >= 0 && row.delay <= 8 && row.shown);       // the stop of the blow itself is part of it
    std::printf("  duelist: his answer begins %d ticks after the third blow, and lands 20 ticks later\n", row.delay);
    CHECK(string(2, 2, 0, Rest::Stays).delay == -1);
    for (const Rest how : {Rest::Stays, Rest::RunsAway}) {
        const Answer twice = string(9, 2, 200, how), once = string(9, 1, 150, how);
        CHECK(twice.blocked >= 3 && twice.blocked <= 4 && twice.delay >= 0 && twice.delay <= 30 && once.blocked == 3);
        const Answer slow = string(8, 2, 330, how);
        CHECK(slow.blocked == 8 && slow.delay == -1);
    }
    // Whoever is gone before he can answer is not struck for it when he comes back: he has let it be by then.
    for (const bool goes : {false, true}) for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed);
        const FighterId self = Join(s, kDuelist, {1.7f, 0});
        for (auto& [name, value] : s.enemies[0].def.tuning) if (name == "guard_share") value = 1;
        s.enemies[0].def.aggression = 0;
        MakeTough(s);
        for (int i = 0; i < 20; ++i) StepRoom(s, {});
        int blocked = 0;
        const Bot cuts = [&](Sim& x) { x.world.SetTransform(self, {1.7f, 0}, Of(x, self).facing); return x.Hero().phase == Phase::Startup ? Command{} : Cut({1, 0}, Kit(Rank::Samurai).light); };
        CHECK(Steps(s, cuts, 300, [&] { for (const CombatEvent& e : s.world.Events()) blocked += e.target == self; return blocked == 3; }) > 0);
        s.world.SetTransform(s.player, {goes ? -5.0f : 0.0f, 0}, {1, 0});
        for (int i = 0; i < 45; ++i) { StepRoom(s, {}); if (goes) CHECK(!Starts(Of(s, self))); if (Starts(Of(s, self))) blocked = 0; }
        CHECK(goes == (blocked == 3));
        const Vec2 there = Of(s, self).position + Vec2{-1.7f, 0};
        if (goes) for (int i = 0; i < 200; ++i) { s.world.SetTransform(s.player, there, {1, 0}); StepRoom(s, {}); CHECK(!Begins(Of(s, self), "move_duelist_riposte")); }
    }
    const Answer met = string(8, 2, 200, Rest::IsMet);
    CHECK(met.blocked == 8 && met.delay == -1 && met.met >= 3);
}

// A heavy blow is no way round that. When he sees it in time he takes a step back, it goes past him, and he strikes at whoever stands there with his blade
// down. When there is no time or no room he catches it, and answers that one at once.
void AnswersTheHeavyBlow() {
    struct Result { int blows = 0, past = 0, caught = 0, taken = 0, answers = 0, lands = 0; Tick latest = 0; };
    const auto strike = [](float from, bool wall, float guards) {
        Result out;
        for (std::uint64_t seed = 1; seed <= 40; ++seed) {
            Sim s = Yard(seed);
            const FighterId self = Join(s, kDuelist, {from, 0});
            for (auto& [name, value] : s.enemies[0].def.tuning) if (name == "guard_share") value = guards;
            s.enemies[0].def.aggression = 0;
            MakeTough(s);
            for (int i = 0; i < 20; ++i) { StepRoom(s, {}); s.world.SetTransform(self, {from, 0}, {-1, 0}); }
            StepRoom(s, Cut({1, 0}, Kit(Rank::Samurai).heavy));
            ++out.blows;
            bool met = false, answers = false;
            Tick over = 0;                                                          // when that blow has met him or gone past him
            for (int i = 0; i < 90; ++i) {
                if (wall && Of(s, self).position.x > from) s.world.SetTransform(self, {from, Of(s, self).position.y}, Of(s, self).facing);
                StepRoom(s, {});
                for (const CombatEvent& e : s.world.Events()) {
                    if (e.target == self) { met = true; over = s.world.Now(); out.caught += e.outcome == HitOutcome::Blocked; out.taken += e.outcome != HitOutcome::Blocked; }
                    if (e.target == s.player && e.moveId == "move_duelist_riposte") ++out.lands;
                }
                if (over == 0 && s.Hero().phase == Phase::Recovery) over = s.world.Now();
                if (Begins(Of(s, self), "move_duelist_riposte")) { answers = true; out.latest = std::max(out.latest, s.world.Now() - over); CHECK(StateOf(s, self) == "duelist_caught" && over > 0); }
            }
            out.past += !met; out.answers += answers;
        }
        return out;
    };
    const Result far = strike(2.7f, false, 1), wall = strike(2.7f, true, 1), near = strike(1.6f, false, 1), blind = strike(2.7f, false, 0);
    std::printf("  duelist: of 40 heavy blows that he judges %d go past him and %d of those he answers, %d in time; with a wall behind him he catches %d and answers %d, from near by %d and %d\n", far.past, far.answers, far.lands, wall.caught, wall.answers, near.caught, near.answers);
    CHECK(far.past == far.blows && far.answers == far.blows && far.lands * 10 >= far.blows * 9 && far.latest <= 12);
    CHECK(wall.caught == wall.blows && wall.answers == wall.blows && near.caught == near.blows && near.answers == near.blows && wall.latest <= 20 && near.latest <= 20);
    CHECK(blind.taken == blind.blows && blind.answers == 0);                        // one of five he does not judge, and that one is the player's
}

// Three blades at 34, 65 and 104, and the blow that is held: his arm stands still until the fortieth tick, then the shoulder falls.
void KeepsHisTime() {
    int strings = 0, held = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Sim s = Yard(seed);
        const FighterId self = Join(s, kDuelist, {4, 0});
        Blades blades;
        Tick began = -1, holds = -1;
        for (int i = 0; i < 3000; ++i) {
            StepRoom(s, {});
            const Fighter& f = Of(s, self);
            const Tick now = s.world.Now();
            if (Begins(f, "move_duelist_cut_1")) { began = now; ++strings; }
            if (Begins(f, "move_duelist_held")) { holds = now; ++held; }
            if (Does(f, "move_duelist_held") && f.phase == Phase::Startup) CHECK(StateOf(s, self) == (now - holds < 40 ? "duelist_held" : "duelist_drop"));
            if (blades.Falls(f, "move_duelist_held")) CHECK(now - holds == 58);
            if (blades.Falls(f, "move_duelist_cut_1")) CHECK(now - began == 34);
        }
        CHECK(began > 0);
    }
    CHECK(strings >= 60 && held * 10 >= strings * 2 && held * 10 <= strings * 7);
    std::printf("  duelist: %d strings, %d blows held back\n", strings, held);

    // All three into the air: whoever is not met learns the beat as it is written.
    Sim s = Yard(1);
    const FighterId self = Join(s, kDuelist, {4, 0});
    for (auto& [name, value] : s.enemies[0].def.tuning) if (name == "held_share") value = 0;
    CHECK(Steps(s, kNobody, 900, [&] { return Begins(Of(s, self), "move_duelist_cut_1"); }) > 0);
    const Tick began = s.world.Now();
    std::vector<Tick> falls;
    Blades blades;
    for (int i = 0; i < 130; ++i) {
        Change(s, s.player).phase = Phase::Dodge; Change(s, s.player).phaseTick = 5; s.world.SetTransform(s.player, {}, s.Hero().facing);
        StepRoom(s, {});
        if (blades.Falls(Of(s, self))) falls.push_back(s.world.Now() - began);
    }
    CHECK((falls == std::vector<Tick>{34, 65, 104}));
}

// Whoever steps out of the string is not followed by the rest of it. He comes after him, and that is a new string.
void LetsGoOfWhoeverStepsBack() {
    for (std::uint64_t seed = 1; seed <= 20; ++seed) for (const float back : {0.0f, 1.6f}) {
        Sim s = Yard(seed);
        const FighterId self = Join(s, kDuelist, {4, 0});
        CHECK(Steps(s, kNobody, 1500, [&] { return Begins(Of(s, self), "move_duelist_cut_1"); }) > 0);
        s.world.SetTransform(s.player, s.Hero().position - Normalized(Of(s, self).position - s.Hero().position) * back, s.Hero().facing);
        const int follows = Steps(s, kNobody, 60, [&] { return Begins(Of(s, self), "move_duelist_cut_2"); });
        CHECK((follows > 0) == (back == 0));
        if (back > 0) CHECK(!Attacking(Of(s, self)) && Steps(s, kNobody, 400, [&] { return Starts(Of(s, self)); }) > 0);
    }
}

// Three of them: one is at it, the others watch from five metres and say so. When he is dead the next one comes.
void OneAgainstOne() {
    int ticks = 0, away = 0, says = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Sim s = Yard(seed, {}, 3);
        for (const Vec2 at : {Vec2{4, 0}, Vec2{-6, 3}, Vec2{-5, -4}}) Join(s, kDuelist, at);
        const Bot hero = With({})(seed);
        std::set<FighterId> fought;
        for (int i = 0; i < 2400; ++i) {
            StepRoom(s, hero(s));
            int busy = 0;
            for (const Actor& a : s.enemies) if (Attacking(Of(s, a.id))) { ++busy; fought.insert(a.id); }
            CHECK(busy <= 1);
            for (const Actor& a : s.enemies) { Change(s, a.id).health = kTough; Change(s, a.id).def.maxHealth = kTough; }
            if (i < 240) continue;
            for (const Actor& a : s.enemies) if (StateOf(s, a.id) == "duelist_waits") { ++says; const float far = Length(Of(s, a.id).position - s.Hero().position); ++ticks; away += far > 4.0f && far < 6.6f; }
        }
        CHECK(!fought.empty());
        // He falls: somebody else is there within a few seconds.
        const FighterId first = *fought.begin();
        Fighter& dies = Change(s, first);
        dies.health = 0; dies.phase = Phase::Dead; dies.moveIndex = -1;
        CHECK(Steps(s, hero, 600, [&] { return std::any_of(s.enemies.begin(), s.enemies.end(), [&](const Actor& a) { return a.id != first && Starts(Of(s, a.id)); }); }) > 0);
    }
    CHECK(says >= 12 * 2 * 1500 && away * 10 >= ticks * 9);
    std::printf("  duelist: two of three wait, %.0f %% of the time between 4 and 6.6 m away\n", 100.0 * away / std::max(ticks, 1));
}

struct Fall { Tick at; FighterId who; };
// Lets two of them stand there with whoever else is named and writes down whose blade falls when.
std::vector<Fall> PairAt(Sim& s, const Bot& hero, int ticks) {
    std::vector<Fall> falls;
    Blades blades;
    for (int i = 0; i < ticks; ++i) {
        StepRoom(s, hero(s));
        for (const Actor& a : s.enemies) { const Fighter& f = Of(s, a.id); if (f.def.id == kDuelist && blades.Falls(f)) falls.push_back({s.world.Now(), a.id}); }
    }
    return falls;
}
// The two last ones: A B A, one blade every 45 ticks, a rest of 90, B A B. Only the first cut. The one whose blade is next shows it and stands nearer.
void TwoTakeTurns() {
    int whole = 0, nearer = 0, looked = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed);
        const FighterId a = Join(s, kDuelist, {4, 1}), b = Join(s, kDuelist, {-3, 4});
        MakeTough(s);
        Blades blades;
        std::vector<Fall> falls;
        for (int i = 0; i < 2400; ++i) {
            const bool leadsA = StateOf(s, a) == "duelist_lead", leadsB = StateOf(s, b) == "duelist_lead";
            StepRoom(s, {});
            if (i > 1) CHECK(leadsA != leadsB);                                      // always one of them, never both
            if (i > 300 && !MoveOf(Of(s, a)) && !MoveOf(Of(s, b))) { ++looked; nearer += (Length(Of(s, a).position) < Length(Of(s, b).position)) == leadsA; }
            for (const FighterId id : {a, b}) {
                const Fighter& f = Of(s, id);
                if (MoveOf(f)) CHECK(Does(f, "move_duelist_cut_1"));
                if (blades.Falls(f)) { falls.push_back({s.world.Now(), id}); CHECK(id == a ? leadsA : leadsB); }
            }
        }
        CHECK(falls.size() >= 30);
        const Tick from = falls.empty() ? 0 : falls[0].at;
        CHECK(from >= 90);                                                          // they gather first
        for (const Fall& fall : falls) CHECK((fall.at - from) % 45 == 0);
        // Once they have found their places no beat stays empty but every fourth.
        for (std::size_t i = 0; i + 6 < falls.size(); ++i) {
            if (falls[i].at - from < 720 || falls[i + 1].at - falls[i].at != 45 || (i > 0 && falls[i].at - falls[i - 1].at == 45)) continue;
            const FighterId one = falls[i].who, other = one == a ? b : a;
            const Tick at = falls[i].at;
            const std::vector<Fall> wanted = {{at, one}, {at + 45, other}, {at + 90, one}, {at + 180, other}, {at + 225, one}, {at + 270, other}, {at + 360, one}};
            const bool right = std::equal(wanted.begin(), wanted.end(), falls.begin() + static_cast<std::ptrdiff_t>(i), [](const Fall& x, const Fall& y) { return x.at == y.at && x.who == y.who; });
            CHECK(right);
            whole += right;
        }
    }
    CHECK(whole >= 30 && nearer * 10 >= looked * 7);
    std::printf("  two duelists: %d times A B A - B A B without a gap; whose turn it is stands nearer in %.0f %% of the looks\n", whole, 100.0 * nearer / std::max(looked, 1));
}

// Taking turns does not make them forget how to answer. But an answer never falls on a beat, for that belongs to the other: twelve ticks from it at least.
void TheTwoAnswerTo() {
    int answers = 0;
    Tick apart = 45;
    for (const bool heavy : {false, true}) for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed);
        Join(s, kDuelist, {4, 1}); Join(s, kDuelist, {-3, 4});
        MakeTough(s);
        const Bot hero = heavy ? OnlyHeavy()(seed) : CutsAndRuns(2, 90)(seed);
        for (int i = 0; i < 2400; ++i) {
            StepRoom(s, hero(s));
            for (const Actor& a : s.enemies) if (const Fighter& f = Of(s, a.id); Begins(f, "move_duelist_riposte")) {
                const Tick off = ((s.world.Now() + f.action.startup - a.memory.beat.from) % 45 + 45) % 45;
                apart = std::min({apart, off, 45 - off});
                ++answers;
            }
        }
    }
    CHECK(answers >= 80 && apart >= 12);
    std::printf("  two duelists: %d answers between their beats, the nearest %d ticks from one\n", answers, apart);
}

// Nobody else may be there. And what happens to them does not move the beat: a blade that was struck aside is missing, the next one is where it would be.
void OnlyTheLastTwo() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Sim s = Yard(seed, {}, 3);
        const FighterId a = Join(s, kDuelist, {4, 1}), b = Join(s, kDuelist, {-3, 4}), third = Join(s, seed % 2 == 0 ? kDuelist : kSwarmer, {-8, 0});
        MakeTough(s);
        int strings = 0;
        for (int i = 0; i < 1500; ++i) { StepRoom(s, {}); for (const FighterId id : {a, b}) { strings += Begins(Of(s, id), "move_duelist_cut_2"); CHECK(StateOf(s, id) != "duelist_lead"); } }
        CHECK(strings >= 3);
        Fighter& gone = Change(s, third);
        gone.health = 0; gone.phase = Phase::Dead; gone.moveIndex = -1;
        const Tick died = s.world.Now();
        const Bot parries = [&](Sim& x) { for (const FighterId id : {a, b}) if (const Fighter& f = Of(x, id); Attacking(f) && f.phase == Phase::Startup && f.action.startup - f.phaseTick <= 5 && x.rng.Below(3) == 0) return Guard(f.position - x.Hero().position); return x.Hero().phase == Phase::Guard ? Lower() : Command{}; };
        for (int i = 0; i < 60; ++i) StepRoom(s, {});                               // what has begun goes to its end
        const std::vector<Fall> falls = PairAt(s, parries, 2400);
        CHECK(falls.size() >= 20 && falls[0].at - died >= 60);
        int struck = 0;
        for (const Fall& fall : falls) { CHECK((fall.at - falls.back().at) % 45 == 0); struck += fall.who == a; }
        CHECK(struck > 0 && struck < static_cast<int>(falls.size()));
        // One left: he fights again as if he had always been alone.
        Fighter& other = Change(s, b);
        other.health = 0; other.phase = Phase::Dead; other.moveIndex = -1;
        CHECK(Steps(s, kNobody, 900, [&] { return Begins(Of(s, a), "move_duelist_cut_2"); }) > 0 && StateOf(s, a) != "duelist_lead");
    }
}

// ---- 乱波 --------------------------------------------------------------------------------------------------------------------------------

// Somebody else is there and does nothing: so the man who hides need not come from in front.
FighterId Bystander(Sim& s, Vec2 at) { const FighterId id = Join(s, kSwarmer, at); s.enemies.back().def.aggression = 0; return id; }

// He leaps from behind only, always with the scrape, from three to six metres; and nobody who is hidden moves.
void ComesFromBehind() {
    int leaps = 0, low = 0, hits = 0;
    float least = 180, nearest = 9, farthest = 0;
    std::vector<Tick> warned;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        Sim s = Yard(seed);
        Hides(s, kThreePlaces);
        const FighterId self = Join(s, kAmbusher, {6, 3});
        Bystander(s, {-9, 0});
        MakeTough(s);
        const Bot hero = seed % 3 == 0 ? kNobody : seed % 3 == 1 ? With({})(seed) : Bot([](Sim& x) { return Run(Turned({1, 0}, static_cast<float>(x.world.Now()) * 0.7f)); });
        Tick began = -1;
        for (int i = 0; i < 2400; ++i) {
            const Command does = hero(s);
            const Vec2 faces = s.Hero().facing;                                     // as he sees it when he decides
            StepRoom(s, does);
            const Fighter& f = Of(s, self);
            const Vec2 to = f.position - s.heroBefore;
            if (Begins(f, "move_ambusher_leap")) {
                began = s.world.Now(); ++leaps;
                least = std::min(least, DegreesFrom(faces, to)); nearest = std::min(nearest, Length(to)); farthest = std::max(farthest, Length(to));
                CHECK(StateOf(s, self) == "ambusher_scrape");
            }
            low += Begins(f, "move_ambusher_low_cut");
            if (Does(f, "move_ambusher_leap") && f.phase == Phase::Startup) CHECK(StateOf(s, self) == "ambusher_scrape");
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.moveId == "move_ambusher_leap") { ++hits; warned.push_back(s.world.Now() - began); }
        }
    }
    CHECK(leaps >= 60 && least >= 99.0f && nearest >= 2.95f && farthest <= 6.05f && hits >= 20);
    for (const Tick ticks : warned) CHECK(ticks >= 34 && ticks <= 45);               // DESIGN.md 3.5: 38 to 45 from the sound to the blade, 34 for whoever comes to meet it
    std::printf("  ambusher: %d leaps, the nearest to his face at %.0f degrees, from %.1f to %.1f m; %d low cuts\n", leaps, static_cast<double>(least), static_cast<double>(nearest), static_cast<double>(farthest), low);
}

// Looked at for a third of a second he is gone, and for three seconds nobody sees him strike.
void LeavesWhenLookedAt() {
    int gone = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed);
        Hides(s, kThreePlaces);
        const FighterId self = Join(s, kAmbusher, {7, 0});
        Bystander(s, {-9, 0});
        int looked = 0;
        Tick left = -1000;
        for (int i = 0; i < 2400; ++i) {
            Looks(s, Of(s, self).position - s.Hero().position);
            StepRoom(s, {});
            const Fighter& f = Of(s, self);
            if (Begins(f, "move_ambusher_vanish")) {
                ++gone;
                CHECK(StateOf(s, self) == "ambusher_vanish" && s.world.Now() - left >= 180 && looked >= 19);
                left = s.world.Now();
                const float before = Length(f.position);
                for (int k = 0; k < 26; ++k) { Looks(s, Of(s, self).position); StepRoom(s, {}); ++i; }
                CHECK(Length(Of(s, self).position) > before - 0.5f);                 // away from the player, or along the wall
                looked = 0;
            } else {
                CHECK(!Starts(f) || s.world.Now() - left >= 180);
                CHECK(!Does(f, "move_ambusher_leap"));                               // who is watched all the time never sees that one
                looked = f.unseen ? 0 : looked + 1;
                if (s.world.Now() - left > 210) CHECK(looked <= 60);                 // he does not stand about in the open under the player's eyes
            }
        }
    }
    CHECK(gone >= 30);
}

// He crouches where the room has a place for it, two of them never in the same one, and behind a shelf only while that stands, whatever else does.
void HidesWhereItCounts() {
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {-6, 0});
        Hides(s, kThreePlaces);
        const FighterId a = Join(s, kAmbusher, {7, 1}), b = Join(s, kAmbusher, {7, -1});
        Bystander(s, {-9, 0});
        int both = 0;
        for (int i = 0; i < 1500; ++i) {
            Looks(s, {1, 0});
            StepRoom(s, {});
            for (const FighterId id : {a, b}) if (Of(s, id).unseen) CHECK(std::any_of(kThreePlaces.begin(), kThreePlaces.end(), [&](Vec2 at) { return Length(Of(s, id).position - at) < 0.6f; }));
            if (Of(s, a).unseen && Of(s, b).unseen) { ++both; CHECK(Length(Of(s, a).position - Of(s, b).position) > 3); }
        }
        CHECK(both > 200);
    }
    for (const bool breaks : {false, true}) for (const bool second : {false, true}) for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {-6, 0});
        const Vec2 at{4, 0}, other{4, 6};
        const PropId shelf = s.world.AddProp(Shelf(at));
        std::vector<PointDef> points = {{"hide_shelf", 0, at + Vec2{0.9f, 0}, {-1, 0}, 0.9f}};
        if (second) { s.world.AddProp(Shelf(other)); points.push_back({"hide_shelf", 1, other + Vec2{0.9f, 0}, {-1, 0}, 0.9f}); }
        s.world.SetPoints(points);
        const FighterId self = Join(s, kAmbusher, {7, 1});
        Bystander(s, {-9, 0});
        CHECK(Steps(s, [](Sim& x) { Looks(x, {1, 0}); return Command{}; }, 600, [&] { return Of(s, self).unseen; }) > 0 && Length(Of(s, self).position - points[0].at) < 0.6f);
        if (breaks) CHECK(s.world.RemoveProp(shelf));
        int hidden = 0;
        for (int i = 0; i < 200; ++i) { Looks(s, {1, 0}); StepRoom(s, {}); hidden += Of(s, self).unseen && Length(Of(s, self).position - points[0].at) < 1.5f; }
        CHECK(breaks ? hidden <= 1 : hidden >= 100);
    }
    // Whoever is pushed out from there can be seen on the next tick. A little to one side he still crouches behind it.
    for (const float pushed : {0.4f, 0.8f}) for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed, {-6, 0});
        Hides(s, kThreePlaces);
        const FighterId self = Join(s, kAmbusher, {7, 1});
        Bystander(s, {-9, 0});
        const Bot looks = [](Sim& x) { Looks(x, {1, 0}); return Command{}; };
        CHECK(Steps(s, looks, 600, [&] { return Of(s, self).unseen; }) > 0);
        const Vec2 place = Mind(s, self).lastPosition;
        s.world.SetTransform(self, place + Vec2{0, pushed}, Of(s, self).facing);
        StepRoom(s, looks(s));
        CHECK(Of(s, self).unseen == (pushed < 0.6f));
    }
    // With nowhere to go he only jumps back.
    int jumps = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s = Yard(seed);
        const FighterId self = Join(s, kAmbusher, {4, 0});
        Bystander(s, {-9, 0});
        for (int i = 0; i < 1500; ++i) {
            Looks(s, Of(s, self).position - s.Hero().position);
            StepRoom(s, {});
            jumps += Begins(Of(s, self), "move_ambusher_vanish");
            CHECK(!Of(s, self).unseen && StateOf(s, self) != "ambusher_hide");
        }
    }
    CHECK(jumps >= 20 && jumps <= 10 * 1500 / 180);
}

// Two of them who look for a place at the same time do not end up in the same one, whatever the room and whatever the player does.
void EachHasAPlaceOfHisOwn() {
    int both = 0;
    float nearest = 99;
    for (const char* room : {"room_ch3_dyers_yard", "room_ch3_red_thread_slope", "room_ch3_store_lane", "room_ch3_ledger_outer", "room_ch3_book_corridor"}) for (const Maker& maker : {With({}), With(Wrong(SwordIdea::Dodge)), ch2::OnlyStands()}) for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Field s(PlanOf(room), seed * 31, Hero(kTough), 2);
        for (const std::string& id : {kAmbusher, kAmbusher, kDuelist}) s.Enter(id);
        const Bot hero = maker(seed * 31 + 5);
        career::GetsLoose loose;
        for (int tick = 0; tick < 40 * 60 && Living(s) > 0; ++tick) {
            s.Advance(loose(s, hero(s)));
            const Fighter &a = Of(s, s.enemies[0].id), &b = Of(s, s.enemies[1].id);
            if (a.unseen && b.unseen) { ++both; nearest = std::min(nearest, Length(a.position - b.position)); }
        }
    }
    std::printf("  ambusher: two of them crouch at the same time for %d ticks, never nearer to one another than %.1f m\n", both, static_cast<double>(nearest));
    CHECK(both >= 20000 && nearest > 2.0f);
}

// He runs faster than the player. So whoever is the last one left may slip away from somebody who runs after him, but not again before he has come at him:
// otherwise the two run from one hiding place to the other until somebody switches the game off. One who only runs and strikes has him in a minute, even
// if he always strikes too early.
void CannotBeChasedForEver() {
    float longest = 0;
    for (const char* room : {"room_ch3_dyers_yard", "room_ch3_red_thread_slope", "room_ch3_store_lane", "room_ch3_ledger_outer", "room_ch3_book_corridor"}) for (int men = 1; men <= 2; ++men) for (const float strikesFrom : {1.9f, 2.7f, 3.4f}) for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Field s(PlanOf(room), seed * 31, Hero(kTough), 2);
        for (int i = 0; i < men; ++i) s.Enter(kAmbusher);
        career::GetsLoose loose;
        int tick = 0;
        std::map<FighterId, int> gone;                                                   // how often he has slipped away since his last blow
        for (; tick < 90 * 60 && Living(s) > 0; ++tick) {
            const Fighter* foe = Nearest(s);
            const Vec2 to = foe->position - s.Hero().position;
            s.Advance(loose(s, Length(to) > strikesFrom ? Run(to) : Cut(to, Kit(Rank::Samurai).light)));
            for (const Actor& a : s.enemies) {
                const Fighter& f = Of(s, a.id);
                if (Begins(f, "move_ambusher_low_cut") || Begins(f, "move_ambusher_leap")) gone[a.id] = 0;
                else if (Begins(f, "move_ambusher_vanish")) CHECK(++gone[a.id] <= 1);
            }
        }
        CHECK(Living(s) == 0);
        longest = std::max(longest, static_cast<float>(tick) / 60.0f);
    }
    std::printf("  ambusher: whoever only runs after him and strikes has one or two of them after %.0f seconds at the latest\n", static_cast<double>(longest));
    CHECK(longest <= 60);
}

// Everybody else's places are taken: he comes all the same, but never two of them.
void HasATurnOfHisOwn() {
    int leaps = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed, {}, 2);
        Hides(s, kThreePlaces);
        const FighterId a = Join(s, kAmbusher, {-6, 3}), b = Join(s, kAmbusher, {-6, -3});
        Bystander(s, {9, 0});
        MakeTough(s);
        for (int i = 0; i < 1200; ++i) {
            s.tokens.TryAcquire(90, s.world.Now(), 100); s.tokens.TryAcquire(91, s.world.Now(), 100);
            StepRoom(s, {});
            CHECK(!(Attacking(Of(s, a)) && Attacking(Of(s, b))));
            leaps += Begins(Of(s, a), "move_ambusher_leap") + Begins(Of(s, b), "move_ambusher_leap");
        }
        CHECK(s.tokens.Holds(90) && s.tokens.Holds(91));
    }
    CHECK(leaps >= 40);
}

// Beside a swordsman he waits for the last blade of the string and leaps with it, so the player hears the scrape while he counts to three. That is
// against somebody who stands there and looks at the swordsman; whoever walks and turns shows him his back less often at the right moment.
void LeapsWithTheThird() {
    int leaps = 0, with = 0, early = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        Sim s = Yard(seed);
        Hides(s, kThreePlaces);
        const FighterId sword = Join(s, kDuelist, {4, 0}), self = Join(s, kAmbusher, {-4, 4});
        MakeTough(s);
        for (int i = 0; i < 2400; ++i) {
            Looks(s, Of(s, sword).position - s.Hero().position);
            const std::string before = MoveOf(Of(s, sword)) ? MoveOf(Of(s, sword))->id : std::string();
            StepRoom(s, {});
            if (!Begins(Of(s, self), "move_ambusher_leap")) continue;
            ++leaps;
            with += before == "move_duelist_cut_3" || Does(Of(s, sword), "move_duelist_cut_3");
            early += (before == "move_duelist_cut_1" || before == "move_duelist_cut_2") && !Does(Of(s, sword), "move_duelist_cut_3");
        }
    }
    CHECK(leaps >= 80 && early == 0 && with * 100 >= leaps * 68);                    // of those who only leap when they feel like it 60 of 100 do so by chance
    std::printf("  ambusher: %d leaps beside a swordsman, %d with his third blade, %d during the first two\n", leaps, with, early);
}

// ---- 捕手 --------------------------------------------------------------------------------------------------------------------------------

// He comes from the side of whoever keeps the player busy, never first, and his fork stands still from the twenty-fourth tick on.
void ComesFromTheSide() {
    int looks = 0, beside = 0, hooks = 0, second = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Sim s = Yard(seed, {}, 3);
        const FighterId sword = Join(s, kDuelist, {4, 0}), self = Join(s, kGrappler, {5, seed % 2 ? 2.0f : -2.0f});
        MakeTough(s);
        Tick inReach = -1, lastSword = -1000;
        Vec2 aim;
        int held = 0;
        for (int i = 0; i < 2400; ++i) {
            StepRoom(s, {});
            const Fighter &f = Of(s, self), &other = Of(s, sword);
            const Tick now = s.world.Now();
            const float degrees = DegreesFrom(f.position - s.Hero().position, other.position - s.Hero().position), distance = Length(f.position - s.Hero().position);
            if (Attacking(other)) lastSword = now;
            if (i > 240 && f.phase == Phase::Idle) { ++looks; beside += degrees >= 50 && degrees <= 130; }
            if (distance > 2.75f) inReach = -1; else if (inReach < 0) inReach = now;
            if (Begins(f, "move_grappler_hook")) { ++hooks; second += now - lastSword <= 2; CHECK(now - lastSword <= 2 || now - inReach >= 150); }
            if (Does(f, "move_grappler_hook") && f.phase == Phase::Startup) {
                CHECK(StateOf(s, self) == (f.phaseTick < 24 ? "grappler_level" : "grappler_fixed"));
                if (f.phaseTick == 24) aim = f.facing;
                if (f.phaseTick > 24) CHECK(Dot(aim, f.facing) > 0.9999f);
            }
            held = s.Hero().phase == Phase::Held ? held + 1 : 0;
            if (held > 1) CHECK(StateOf(s, self) == "grappler_hold" && s.Hero().heldBy == self);        // his brain sees it one tick later
        }
    }
    CHECK(hooks >= 100 && beside * 10 >= looks * 7 && second * 10 >= hooks * 8);
    std::printf("  grappler: %.0f %% of his way at the side of the swordsman, %d forks, %d while the other was at it\n", 100.0 * beside / std::max(looks, 1), hooks, second);
}

// He waits a little more than three seconds for somebody else to begin, and not from the beginning again each time when he is pushed a hand's breadth
// out of reach.
void WaitsNoLongerWhenPushed() {
    for (const bool pushed : {false, true}) for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed);
        Bystander(s, {2.5f, 0});
        const FighterId self = Join(s, kGrappler, {0, 2.65f});
        MakeTough(s);
        CHECK(Steps(s, kNobody, 420, [&] { const bool began = Begins(Of(s, self), "move_grappler_hook"); s.world.SetTransform(self, {0, pushed && s.world.Now() / 20 % 2 == 0 ? 2.9f : 2.65f}, {0, -1}); return began; }) > 0);
    }
}

// The player stands in a doorway, where there is no way to his side. Then the catcher comes straight at him, behind the back of the other one.
void ComesThroughTheDoor() {
    constexpr float kWall = 3.2f, kHalf = 0.7f;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s = Yard(seed, {}, 3);
        const FighterId other = Bystander(s, {1.8f, 0}), self = Join(s, kGrappler, {6, seed % 2 ? 3.0f : -3.0f});
        MakeTough(s);
        const auto began = [&] {
            const Fighter& f = Of(s, self);
            s.world.SetTransform(other, {1.8f, 0}, {-1, 0});
            // The wall is as thick as the doorway is long: whoever is not in it stands before the wall.
            if (f.position.x < kWall && std::fabs(f.position.y) > kHalf) s.world.SetTransform(self, f.position.x > kWall - 0.2f ? Vec2{kWall, f.position.y} : Vec2{f.position.x, std::clamp(f.position.y, -kHalf, kHalf)}, f.facing);
            return Begins(f, "move_grappler_hook");
        };
        CHECK(Steps(s, kNobody, 1200, began) > 0);
    }
}

// Steps aside once the tip stands still: out of the way. With the guard up, or on his feet but late: caught. Held, he is struck by the others.
void TheForkAndItsAnswers() {
    enum class Answer { Dodge, Guard, Brace, Stand };
    const auto caught = [](Answer answer, const std::string& beside, int& struck) {
        int forks = 0, holds = 0;
        for (std::uint64_t seed = 1; seed <= 20; ++seed) {
            Sim s = Yard(seed, {}, 3);
            const FighterId self = Join(s, kGrappler, {3, 0});
            if (beside == kDuelist) Join(s, kDuelist, {0, 4}); else Bystander(s, {0, 9});
            MakeTough(s);
            bool was = false;
            Blades blades;
            for (int i = 0; i < 2400; ++i) {
                const Fighter& f = Of(s, self);
                Change(s, s.player).stamina = 100;
                Command c;
                if (Does(f, "move_grappler_hook") && f.phase == Phase::Startup) {
                    const Vec2 to = f.position - s.Hero().position;
                    if (answer == Answer::Dodge && StateOf(s, self) == "grappler_fixed" && f.phaseTick == 32) c = Dodge(Side(Normalized(to)));
                    if (answer == Answer::Guard) c = Guard(to);
                    if (answer == Answer::Brace) c = {CommandKind::Brace, to, {}};
                } else if (s.Hero().phase == Phase::Guard) c = Lower();
                StepRoom(s, c);
                if (blades.Falls(Of(s, self), "move_grappler_hook")) ++forks;
                const bool held = s.Hero().phase == Phase::Held;
                holds += held && !was;
                was = held;
                for (const CombatEvent& e : s.world.Events()) struck += e.target == s.player && e.attacker != self && e.damage > 0 && s.Hero().holdImmune > 80;
            }
        }
        CHECK(forks >= 40);
        return static_cast<float>(holds) / static_cast<float>(std::max(forks, 1));
    };
    int none = 0, struck = 0;
    const float dodges = caught(Answer::Dodge, kSwarmer, none), guards = caught(Answer::Guard, kSwarmer, none), braces = caught(Answer::Brace, kSwarmer, none), stands = caught(Answer::Stand, kSwarmer, none);
    caught(Answer::Guard, kDuelist, struck);
    std::printf("  grappler: holds whoever steps aside %.0f %%, guards %.0f %%, braces %.0f %%, stands %.0f %%; %d of the held were struck by the other\n", static_cast<double>(dodges * 100), static_cast<double>(guards * 100), static_cast<double>(braces * 100), static_cast<double>(stands * 100), struck);
    CHECK(dodges < 0.1f && guards > 0.7f && braces > 0.7f && stands > 0.7f && struck >= 20);
}

// The rope: from four metres on, seven seconds apart at least, and not when one of his own or a stone is in the way.
void TheRope() {
    int ropes = 0, bound = 0, own = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Sim s = Yard(seed, {}, 3);
        const FighterId self = Join(s, kGrappler, {6, 0});
        Join(s, kSwarmer, {5, seed % 2 ? 1.0f : -1.0f});
        if (seed % 3 == 0) ch2::PutCover(s, {2.5f, 0}, 0.6f, 0);
        MakeTough(s);
        Tick last = -1000;
        for (int i = 0; i < 3000; ++i) {
            // He keeps away, so that there is something to throw at, and now and then he stands still for a second.
            const bool rests = seed % 2 == 0 && s.world.Now() % 180 > 110;
            StepRoom(s, rests ? Command{} : Run(Normalized(s.Hero().position - Of(s, self).position + Side(s.Hero().position) * 0.6f)));
            const Fighter& f = Of(s, self);
            if (Begins(f, "move_grappler_rope")) {
                CHECK(StateOf(s, self) == "grappler_rope" && s.world.Now() - last >= 420 && Length(s.heroBefore - f.position) >= 3.9f && Length(s.heroBefore - f.position) <= 7.0f);
                const Vec2 way = s.heroBefore - f.position;
                for (const Fighter& g : s.world.Fighters()) if (g.id != self && g.team == Team::Enemy) { const float along = Dot(g.position - f.position, Normalized(way)); CHECK(along < 0 || along > Length(way) || std::fabs(Dot(g.position - f.position, Side(Normalized(way)))) > g.def.radius); }
                last = s.world.Now(); ++ropes;
            }
            for (const CombatEvent& e : s.world.Events()) if (e.moveId == "move_grappler_rope") { bound += e.target == s.player && e.outcome == HitOutcome::Hit; own += e.target != s.player; }
        }
    }
    CHECK(ropes >= 25 && bound >= 5 && own == 0);
    std::printf("  grappler: %d ropes thrown, %d bound the player, %d his own people\n", ropes, bound, own);
}

// The same with everybody nailed to his place: it is only thrown when nothing at all stands between the two.
void TheRopeFliesFree() {
    enum class There { Nobody, Comrade, Stone };
    for (const There what : {There::Nobody, There::Comrade, There::Stone}) for (const float aside : {0.0f, 1.4f}) {
        int ropes = 0;
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            Sim s = Yard(seed, {}, 3);
            const FighterId self = Join(s, kGrappler, {5.5f, 0}), other = Bystander(s, {3, what == There::Comrade ? aside : 9.0f});
            if (what == There::Stone) ch2::PutCover(s, {3, aside}, 0.5f, 0);
            const Vec2 stands = Of(s, other).position;
            for (int i = 0; i < 900; ++i) {
                s.world.SetTransform(self, {5.5f, 0}, Of(s, self).facing); s.world.SetTransform(other, stands, {-1, 0}); s.world.SetTransform(s.player, {}, {1, 0});
                StepRoom(s, {});
                ropes += Begins(Of(s, self), "move_grappler_rope");
            }
        }
        CHECK((ropes > 0) == (what == There::Nobody || aside > 0));
    }
}

// While he waits for the others he sways from one foot to the other at the player's side, and neither stands like a post nor trembles, however many
// of them stand there.
void WaitsAndSways() {
    for (int men = 1; men <= 3; ++men) {
        int windows = 0, posts = 0, looks = 0, turns = 0, most = 0;
        for (std::uint64_t seed = 1; seed <= 10; ++seed) {
            Sim s = Yard(seed);
            Bystander(s, {2.5f, 0});
            std::vector<FighterId> catchers;
            for (int i = 0; i < men; ++i) catchers.push_back(Join(s, kGrappler, {3, i % 2 ? -2.0f - static_cast<float>(i) : 2.0f + static_cast<float>(i)}));
            std::map<FighterId, Vec2> was, way;
            std::map<FighterId, float> covered;
            std::map<FighterId, int> back;
            for (int i = 0; i < 1500; ++i) {
                s.tokens.TryAcquire(90, s.world.Now(), 100); s.tokens.TryAcquire(91, s.world.Now(), 100);       // nobody lets him strike
                StepRoom(s, {});
                for (const FighterId id : catchers) {
                    const Fighter& f = Of(s, id);
                    CHECK(!Starts(f));
                    if (i < 300) continue;
                    if (i % 300 == 0) { if (i > 300) { ++windows; posts += covered[id] < 0.4f; most = std::max(most, back[id]); } was[id] = f.position; covered[id] = 0; back[id] = 0; }
                    covered[id] = std::max(covered[id], Length(f.position - was[id]));
                    ++looks;
                    if (Length(f.desiredVelocity) > 0.2f) { const bool turned = Length(way[id]) > 0 && Dot(f.desiredVelocity, way[id]) < 0; turns += turned; back[id] += turned; way[id] = f.desiredVelocity; }
                }
            }
        }
        std::printf("  grappler: %d of them wait, in %d of %d times five seconds one stands like a post; they turn round %.1f times a minute, %d times in five seconds at most\n", men, posts, windows, 3600.0 * turns / std::max(looks, 1), most);
        CHECK(posts <= (men == 3 ? windows / 2 : 0) && most <= 6);                  // the third has no room left
    }
}

// Two of them and a player without a breath left, who only stands there: at least half of a minute he is his own master. One at a time, and never the
// fork on somebody who has just come free.
void TwoCannotHoldHimForEver() {
    int worst = 3600;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) for (const bool more : {false, true}) {
        Sim s = Yard(seed, {}, more ? 4 : 2);
        const FighterId a = Join(s, kGrappler, {4, 1}), b = Join(s, kGrappler, {-4, 1});
        if (more) { Join(s, kSwarmer, {0, 5}); Join(s, kSwarmer, {0, -5}); }
        MakeTough(s);
        int free = 0, longest = 0, bound = 0;
        for (int i = 0; i < 3600; ++i) {
            Change(s, s.player).stamina = 0;
            StepRoom(s, {});
            const Fighter& me = s.Hero();
            const bool his = me.phase != Phase::Held && me.slowTicks == 0 && me.phase != Phase::Stagger && me.phase != Phase::Broken;
            free += his;
            bound = me.phase == Phase::Held ? bound + 1 : 0;
            longest = std::max(longest, bound);
            CHECK(!(Attacking(Of(s, a)) && Attacking(Of(s, b))));
            for (const FighterId id : {a, b}) if (Begins(Of(s, id), "move_grappler_hook")) CHECK(me.holdImmune <= 41);
        }
        CHECK(free >= 1800 && longest <= 95);                                    // 90, and the stop of the blow
        worst = std::min(worst, free);
    }
    std::printf("  two grapplers: a player without breath is free for at least %d of 3600 ticks\n", worst);
}

// ---- The smallest groups: DESIGN.md 8.4, row W3 ----------------------------------------------------------------------------------------------

constexpr int kFights = 240;                    // of every program
constexpr float kLimit = 90.0f;                 // seconds; whoever has not won by then has not won
struct Outcome { Score score; std::map<std::string, float> from; };         // from: health lost to each of them, on average

// They come from anywhere at least seven metres away, the man who hides from one of three places in the yard.
Outcome Fights(const std::vector<std::string>& ids, const Maker& maker) {
    Outcome result;
    static const FighterDef hero = Veteran();
    for (int seed = 1; seed <= kFights; ++seed) {
        Sim s(static_cast<std::uint64_t>(seed), 2, hero, {-7.5f, 0});
        s.edge = 10;
        Hides(s, kThreePlaces);
        Rng place(static_cast<std::uint64_t>(seed) * 77);
        float total = 0, left = 0;
        for (const std::string& id : ids) {
            Vec2 at;
            do at = {place.Unit() * 20 - 10, place.Unit() * 20 - 10}; while (Length(at) > 9 || Length(at - s.Hero().position) < 7 || std::any_of(s.enemies.begin(), s.enemies.end(), [&](const Actor& a) { return Length(Of(s, a.id).position - at) < 1.2f; }));
            if (id == kAmbusher) at = kThreePlaces[place.Below(3)];
            Join(s, id, at);
            total += s.enemies.back().def.fighter.maxHealth;
        }
        const Bot bot = maker(static_cast<std::uint64_t>(seed) * 31 + 5);
        int tick = 0;
        while (tick < static_cast<int>(kLimit * 60) && Living(s) > 0 && s.Hero().phase != Phase::Dead) {
            StepRoom(s, bot(s));
            ++tick;
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0 && e.attacker != kNoFighter) result.from[Of(s, e.attacker).def.id.substr(6)] += e.damage / static_cast<float>(kFights);
        }
        for (const Actor& a : s.enemies) left += Of(s, a.id).health;
        Count(result.score, s, Living(s) == 0, tick, total - left);
    }
    Average(result.score);
    return result;
}
// How a wrong answer has to fail: by winning less than half as often, or that or by costing one and a half times the health, and `least` at least.
// Printed: it need not, and is only shown to be honest about it.
enum class Fails { ByWins, ByWinsOrHealth, Printed };
struct Way { std::string name; Maker maker; Fails how = Fails::ByWinsOrHealth; float least = 5.0f; };
struct Trial { std::string title; std::vector<std::string> ids; std::vector<Way> wrong; };

std::vector<Trial> Trials() {
    const Way press{"strikes on and on", With(Wrong(SwordIdea::Press))}, dodges{"(only dodges, never parries)", With(Wrong(SwordIdea::Dodge)), Fails::Printed};
    // One button. That each of these is paid for is what the count of the blows in a row and his step out of the heavy one are there for.
    const Way heavy{"only the heavy blow", OnlyHeavy(), Fails::ByWinsOrHealth, 20}, dodgesAndHeavy{"dodges, and the heavy blow", DodgesAndHeavy(), Fails::ByWinsOrHealth, 18};
    const Way cutsTwice{"two cuts, and away", CutsAndRuns(2, 90), Fails::ByWinsOrHealth, 20}, cutsOnce{"one cut, and away", CutsAndRuns(1, 60), Fails::ByWinsOrHealth, 8};
    const Way guards{"raises the guard", With(Wrong(ForkIdea::Guards))}, braces{"braces", With(Wrong(ForkIdea::Braces))}, walks{"walks away from it", With(Wrong(ForkIdea::WalksAway))}, trades{"trades blows with him", With(Wrong(ForkIdea::TradesBlows))};
    return {
        // By himself he has nobody to hide behind and 36 health: whatever anybody does beats him, and nothing of it can fail. What he is there for shows beside the
        // swordsman, further down.
        {"ambusher", {kAmbusher}, {{"(looks at one man until he is dead)", With(Wrong(BackIdea::Stares)), Fails::Printed}, {"(archer: CloseBetweenShots)", Old(CloseBetweenShots), Fails::Printed}, {"(swarmer: DodgeWell)", Old(DodgeWell), Fails::Printed}, {"(spear wall: GuardAndPunish)", Old(GuardAndPunish), Fails::Printed}}},
        // Whoever dodges as from a swarmer does well here too, for the fork is an answer to the guard. It is the swordsman who makes one want to raise it.
        {"grappler + swarmer", {kGrappler, kSwarmer}, {guards, braces, walks, trades, {"spear wall: GuardAndPunish", Old(GuardAndPunish), Fails::ByWins}, {"charger: BraceForIt", Old(BraceForIt), Fails::ByWins}, {"(swarmer: DodgeWell)", Old(DodgeWell), Fails::Printed}}},
        {"duelist", {kDuelist}, {press, heavy, dodgesAndHeavy, cutsTwice, cutsOnce, {"strikes back after the first blade", With(Wrong(SwordIdea::AfterTheFirst))}, {"holds the guard, does not parry", With(Wrong(SwordIdea::Blocks))}, dodges, {"(parries the held blow like a cut)", With(Wrong(SwordIdea::TooSoon)), Fails::Printed},
            {"swarmer: DodgeWell", Old(DodgeWell)}, {"spear wall: GuardAndPunish", Old(GuardAndPunish), Fails::ByWins}, {"spear wall: TakeFlank", Old(TakeFlank)}, {"charger: BraceForIt", Old(BraceForIt), Fails::ByWins}}},
        {"two duelists", {kDuelist, kDuelist}, {press, heavy, dodgesAndHeavy, cutsTwice, cutsOnce, {"only dodges, never parries", With(Wrong(SwordIdea::Dodge)), Fails::ByWinsOrHealth, 15}, {"swarmer: DodgeWell", Old(DodgeWell), Fails::ByWins}, {"spear wall: GuardAndPunish", Old(GuardAndPunish), Fails::ByWins}}},
        {"duelist + ambusher", {kDuelist, kAmbusher}, {heavy, cutsTwice, {"looks at one man until he is dead", With(Wrong(BackIdea::Stares))}, {"archer: CloseBetweenShots", Old(CloseBetweenShots)}, {"swarmer: DodgeWell", Old(DodgeWell)}, {"spear wall: GuardAndPunish", Old(GuardAndPunish), Fails::ByWins}}},
        {"duelist + grappler", {kDuelist, kGrappler}, {heavy, cutsTwice, guards, braces, walks, trades,
            {"spear wall: GuardAndPunish", Old(GuardAndPunish), Fails::ByWins}, {"charger: BraceForIt", Old(BraceForIt), Fails::ByWins}, {"swarmer: DodgeWell", Old(DodgeWell)}}}};      // the last costs one and a half times and more, as long as the right answer costs little
}
void TheRightAnswerPays(const Trial& t) {
    const auto show = [](const std::string& name, const Outcome& r) {
        Show(name, r.score);
        std::printf("  %-44s ", "    lost to");
        for (const auto& [who, health] : r.from) std::printf(" %s %.1f", who.c_str(), static_cast<double>(health));
        std::puts(r.from.empty() ? " nobody" : "");
    };
    std::printf("%s\n", t.title.c_str());
    const Outcome best = Fights(t.ids, With({}));
    const Score& right = best.score;
    show("the right answer", best);
    CHECK(right.fights >= 200 && right.wins * 10 >= right.fights * 9);
    for (const Way& way : t.wrong) {
        const Outcome result = Fights(t.ids, way.maker);
        const Score& score = result.score;
        show(way.name, result);
        const bool wins = score.wins * 2 < right.wins, health = score.lost >= 1.5f * right.lost && score.lost >= way.least;
        std::printf("  %-44s  %s\n", "    fails by", wins ? "the win rate" : health ? "the health it costs" : "nothing");
        CHECK(way.how == Fails::Printed || wins || (way.how == Fails::ByWinsOrHealth && health));
    }
}

// ---- Every group of the chapter with one of the three in it ------------------------------------------------------------------------------------

struct Group { std::string name; std::vector<std::string> ids, rooms; float budget; };      // rooms: where it can be met. budget: seconds that a program should need, DESIGN.md 1.2
std::vector<Group> AllGroups() {
    std::vector<Group> all;
    const ChapterDef& chapter = Three().content.chapters.at(2);
    const auto ours = [](const std::vector<std::string>& ids) { return std::any_of(ids.begin(), ids.end(), IsNew); };
    const auto fits = [](const RoomDef& r, const std::string& id) { const std::string& ground = Foe(id).ground; return ground.empty() || career::Has(r.ground, ground); };
    for (const RoomDef& r : chapter.rooms) for (std::size_t i = 0; i < r.groups.size(); ++i) if (ours(r.groups[i])) all.push_back({r.id.substr(9) + " " + std::to_string(i + 1), r.groups[i], {r.id}, r.kind == RoomKind::Elite ? 27.0f : 20.0f});
    for (std::size_t i = 0; i < chapter.deck.size(); ++i) {
        if (!ours(chapter.deck[i])) continue;
        Group g{"deck " + std::to_string(i + 1), chapter.deck[i], {}, 20.0f};
        for (const RoomDef& r : chapter.rooms) if (r.kind == RoomKind::Combat && std::all_of(g.ids.begin(), g.ids.end(), [&](const std::string& id) { return fits(r, id); })) g.rooms.push_back(r.id);
        CHECK(!g.rooms.empty());
        if (!g.rooms.empty()) all.push_back(g);
    }
    return all;
}
const Plan& PlanFor(const std::string& id) {
    static std::map<std::string, Plan> plans;
    const auto known = plans.find(id);
    return known != plans.end() ? known->second : plans[id] = PlanOf(id);
}
struct Log { int fights = 0, wins = 0, longIdle = 0; float lost = 0, seconds = 0, longest = 0, idle = 0, against = 0; std::string idler, pusher; };
// idle: of the three, standing about in the open with nothing in hand. Whoever crouches, watches or walks is not idle. against: he walks and does not
// come on, because he has a wall, a stone or somebody else before him. Not the swordsman: he keeps his ring as the people of chapter 1 do, and now and
// then a stone stands exactly in his way for three or four seconds.
void Watch(const Group& g, int seed, const Bot& person, float health, float limit, Log& log) {
    const Plan& plan = PlanFor(g.rooms[static_cast<std::size_t>(seed) % g.rooms.size()]);
    Field s(plan, static_cast<std::uint64_t>(seed) * 31, Veteran(health), 2);
    for (const std::string& id : g.ids) s.Enter(id);
    struct Man { Vec2 at; int still = 0; Vec2 was; int pushes = 0; };
    std::map<FighterId, Man> men;
    career::GetsLoose loose;
    int tick = 0;
    float stood = 0;
    while (tick < static_cast<int>(limit * 60) && Living(s) > 0 && s.Hero().phase != Phase::Dead) {
        s.Advance(loose(s, person(s)));
        ++tick;
        for (const Actor& a : s.enemies) {
            const Fighter& f = Of(s, a.id);
            Man& man = men[a.id];
            if (!IsNew(f.def.id)) continue;
            const bool busy = !InFight(f) || (f.phase != Phase::Idle && f.phase != Phase::Guard) || (!a.memory.mechanicState.empty() && a.memory.mechanicState != "duelist_lead");
            if (busy || Length(f.position - man.at) > 0.4f) { man.at = f.position; man.still = 0; } else ++man.still;
            const float wants = f.phase == Phase::Idle ? Length(f.desiredVelocity) : 0.0f;
            man.pushes = wants > 1.0f && Length(f.position - man.was) * 60 < 0.15f * wants ? man.pushes + 1 : std::max(man.pushes - 3, 0);
            man.was = f.position;
            if (const float pushes = static_cast<float>(man.pushes) / 60.0f; f.def.id != kDuelist && pushes > log.against) { log.against = pushes; log.pusher = f.def.id.substr(6); }
            const float idle = static_cast<float>(man.still) / 60.0f;
            stood = std::max(stood, idle);
            if (idle > log.idle) { log.idle = idle; log.idler = f.def.id.substr(6); }
        }
    }
    const float seconds = static_cast<float>(tick) / 60.0f;
    ++log.fights; log.wins += Living(s) == 0; log.longIdle += stood > 8; log.lost += s.Hero().def.maxHealth - std::max(s.Hero().health, 0.0f); log.seconds += seconds; log.longest = std::max(log.longest, seconds);
}
void EveryGroup(const Group& g) {
    constexpr int kTimes = 60;
    const auto stranger = [](std::uint64_t seed) { return Bot([man = Stranger(seed)](Sim& s) mutable { return man(s); }); };
    const auto knower = [](std::uint64_t seed) { return Bot([man = Knower(career::kAverage, 8, seed)](Sim& s) mutable { return man(s); }); };
    Log first, later;
    for (int seed = 1; seed <= kTimes; ++seed) { Watch(g, seed, stranger(static_cast<std::uint64_t>(seed) * 7 + 1), 0, 120, first); Watch(g, seed, knower(static_cast<std::uint64_t>(seed) * 7 + 1), 0, 120, later); }
    const auto tell = [](const Log& log) { std::printf("  %3.0f %% -%5.1f %5.1f s", 100.0 * log.wins / log.fights, static_cast<double>(log.lost / static_cast<float>(log.fights)), static_cast<double>(log.seconds / static_cast<float>(log.fights))); };
    std::string who;
    for (const std::string& id : g.ids) who += " " + id.substr(6);
    std::printf("  %-18s first time", g.name.c_str());
    tell(first);
    std::printf("   knows them");
    tell(later);
    const bool hard = first.wins * 10 < kTimes * 7 || later.wins * 10 < kTimes * 9;
    std::printf(" %s%s\n", who.c_str(), hard ? "   BELOW 70 / 90" : "");
    // The lines of the plan are 70 and 90 of 100. The groups belong to the run data, so whatever misses them by a little is printed and not a failure here.
    CHECK(first.wins * 10 >= kTimes * 7 && later.wins * 10 >= kTimes * 7);
    CHECK(later.seconds / kTimes <= 2.5f * g.budget && first.seconds / kTimes <= 2.5f * g.budget);

    // Against somebody who waits nobody falls asleep, wherever the stones, the shelves and the rails are.
    const std::vector<std::pair<const char*, Maker>> waiting = {{"only dodges", OnlyDodges()}, {"only guards", OnlyGuards()}, {"stands there", ch2::OnlyStands()}, {"has his back to the wall", BackToTheWall()}};
    for (const auto& [name, maker] : waiting) {
        Log waits;
        for (int seed = 1; seed <= 30; ++seed) Watch(g, seed, maker(static_cast<std::uint64_t>(seed) * 31 + 5), kTough, 45, waits);
        const bool lively = waits.idle <= 10 && waits.longIdle <= 1;
        CHECK(lively);
        if (!lively) std::printf("    the hero %s: idle %.1f s (%s), %d fights over 8 s\n", name, static_cast<double>(waits.idle), waits.idler.c_str(), waits.longIdle);
        CHECK(waits.against <= 2.5f);
        if (waits.against > 2.5f) std::printf("    the hero %s: %s walks against something for %.1f s\n", name, waits.pusher.c_str(), static_cast<double>(waits.against));
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    void (*const rules[])() = {NobodyThere, Rules, NobodyIsHeldInPlace, StruckInTheMiddle, OutOfTheFire, SameSeedSameFight, AbsurdNumbers, GuardsWhatHeSees, AnswersTheThird, AnswersTheHeavyBlow, KeepsHisTime, LetsGoOfWhoeverStepsBack, OneAgainstOne, TwoTakeTurns, TheTwoAnswerTo, OnlyTheLastTwo,
        ComesFromBehind, LeavesWhenLookedAt, HidesWhereItCounts, EachHasAPlaceOfHisOwn, CannotBeChasedForEver, HasATurnOfHisOwn, LeapsWithTheThird, ComesFromTheSide, WaitsNoLongerWhenPushed, ComesThroughTheDoor, TheForkAndItsAnswers, TheRope, TheRopeFliesFree, WaitsAndSways, TwoCannotHoldHimForEver};
    int job = 0;
    for (const auto rule : rules) if (shard.Owns(job++)) rule();
    for (const Trial& t : Trials()) if (shard.Owns(job++)) TheRightAnswerPays(t);
    for (const Group& g : AllGroups()) if (shard.Owns(job++)) EveryGroup(g);
    return Report("ai_ch3");
}
