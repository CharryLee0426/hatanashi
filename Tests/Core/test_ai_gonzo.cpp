// Gonzo: which answer each of his attacks takes, when the spear is caught, the feint, the call, and whole fights.
#include "Bots.h"
using namespace room;

namespace {

// ---- Every attack asks for a different answer ------------------------------------------------------------------------------

enum Answer { Stand, Shield, Roll, StepAside, Stroll, StepBack, kAnswers };
constexpr const char* kAnswerNames[] = {"stand still", "guard", "dodge", "step aside", "stroll on", "step back"};

struct Outcome { double hit = 0, stamina = 0; };                // share of attacks that hurt, and the most stamina that one block took
Outcome Meet(const std::string& move, Answer answer) {
    int hits = 0, tries = 0;
    float cost = 0;
    for (const float distance : {1.6f, 2.0f, 2.4f, 2.8f}) for (const float side : {-1.0f, 1.0f}) {
        Sim s(1, 2, HeroOf(Rank::Peasant)); s.edge = 500; s.AddGonzo({distance, 0});
        s.boss.nextThink = 10000;                               // he makes no decision of his own; the brain only guides this one attack
        s.world.Submit(s.bossId, Cut({-1, 0}, move));
        bool began = false;
        for (int i = 0; i < 160; ++i) {
            const Fighter& g = s.Gonzo();
            const Vec2 to = g.position - s.Hero().position;
            Command c;
            // Stepping aside starts 15 ticks before the blow. Strolling is walking in a circle the whole time, blind to any warning.
            const bool coming = Attacking(g), late = coming && (g.phase == Phase::Active || g.action.startup - g.phaseTick <= 15);
            if (answer == Shield) c = Guard(to);
            if (answer == Roll) Evade(s, c);
            if (answer == StepAside && late) c = Run(Side(Normalized(to)) * side);
            if (answer == Stroll) c = Run(Side(Normalized(to)) * side);
            if (answer == StepBack && coming) c = Run(Normalized(to) * -1.0f);
            const float stamina = s.Hero().stamina;
            s.Step(c);
            began = began || Attacking(s.Gonzo());
            if (answer == Shield) cost = std::max(cost, stamina - s.Hero().stamina);
        }
        CHECK(began);
        ++tries; hits += s.Hero().health < 100;
    }
    return {100.0 * hits / tries, static_cast<double>(cost)};
}

void Answers() {
    enum Effect { Safe, Hurt, Depends };
    struct Row { const char* move; Effect result[kAnswers]; };
    // Standing still never works, and no single answer works against everything.
    const Row rows[] = {
        {"move_gonzo_thrust", {Hurt, Safe, Safe, Safe, Hurt, Depends}},   // quick, and aimed at where the hero is going
        {"move_gonzo_smash", {Hurt, Hurt, Safe, Safe, Safe, Safe}},       // breaks any guard, but comes straight down
        {"move_gonzo_sweep", {Hurt, Safe, Hurt, Hurt, Hurt, Safe}},       // sweeps all around him: guard, or be out of reach
        {"move_gonzo_charge", {Hurt, Safe, Safe, Safe, Hurt, Hurt}}};     // nobody outruns it, and a guard costs half of the stamina
    for (const Row& row : rows) {
        std::printf("  %-20s", row.move);
        for (int a = 0; a < kAnswers; ++a) {
            const Outcome o = Meet(row.move, static_cast<Answer>(a));
            std::printf("  %s %3.0f%%", kAnswerNames[a], o.hit);
            if (a == Shield) std::printf(" (%.0f stamina)", o.stamina);
            CHECK(row.result[a] == Depends || (row.result[a] == Hurt ? o.hit >= 50 : o.hit == 0));
        }
        std::printf("\n");
    }
    for (int a = 1; a < kAnswers; ++a) { bool fails = false; for (const Row& row : rows) fails = fails || row.result[a] == Hurt; CHECK(fails); }
    CHECK(Meet("move_gonzo_charge", Shield).stamina >= 50);
}

// ---- The spear ---------------------------------------------------------------------------------------------------------------

// One charge from six metres at a hero who is gone when it starts. Returns whether the spear was caught.
enum class Behind { Nothing, Post, PostAtTheEnd, Man, Hiccup, HeroStays };
bool ChargeInto(Behind behind) {
    Sim s(7, 2, HeroOf(Rank::Peasant, 1000));
    s.edge = 500;
    s.AddGonzo({6, 0});
    if (behind == Behind::Post) s.posts.push_back({{-2.5f, 0.1f}, 0.2f});
    if (behind == Behind::PostAtTheEnd) s.posts.push_back({{-5.15f, 0}, 0.2f});                 // the tip gets there on the very last tick
    if (behind == Behind::Man) s.world.Add(Enemy(kSwarmer).fighter, Team::Enemy, {-0.5f, 0}, {1, 0});
    bool ran = false, hit = false;
    Vec2 start;
    for (int i = 0; i < 200; ++i) {
        const Vec2 from = s.Gonzo().position;
        s.Step({});
        if (s.Is("charge_locked") && behind != Behind::HeroStays) s.world.SetTransform(s.player, {0, 6}, {1, 0});
        if (s.Is("charge")) {
            if (!ran) start = from;
            ran = true;
            // A frame in which the engine did not move the capsule for two ticks and then caught up.
            if (behind == Behind::Hiccup && (s.Gonzo().phaseTick == 9 || s.Gonzo().phaseTick == 10)) s.world.SetTransform(s.bossId, from, s.Gonzo().facing);
        }
        for (const CombatEvent& e : s.world.Events()) hit = hit || e.outcome == HitOutcome::Hit;
        if (s.Is("spear_stuck")) {
            const Fighter& g = s.Gonzo();
            CHECK(ran && g.phase == Phase::Recovery && MoveOf(g)->id == "move_gonzo_stuck" && Length(g.position - Vec2{behind == Behind::Post ? -0.1f : -2.7f, 0}) < 0.5f);
            return true;
        }
        if (ran && s.Gonzo().phase == Phase::Idle) break;
    }
    CHECK(ran && hit == (behind == Behind::HeroStays));
    if (behind == Behind::Nothing || behind == Behind::Hiccup) CHECK(Length(s.Gonzo().position - start) > 7.0f);
    return false;
}

// The hero stays on one spot with the palisade `gap` metres behind him, for a minute of charges. The opening is the reward
// for getting out of the way: it must not come from a charge that struck him or his guard, but it does from one he dodged.
enum class AtTheWall { Idle, Guarding, Dodging };
void WallBehindTheHero(AtTheWall how, float gap) {
    int struck = 0, slipped = 0, caught = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        FighterDef hero = HeroOf(Rank::Peasant, 1.0e6f); hero.staggerTicks = 1; hero.dodgeDistance = 0.01f;
        const Vec2 spot{gap - 11.0f, 0};
        Sim s(seed, 2, hero, spot); s.AddGonzo({spot.x + 6, 0});
        bool touched = false, dodged = false;
        std::string before;
        for (int i = 0; i < 60 * 60; ++i) {
            s.world.FindMutable(s.bossId)->health = s.Gonzo().def.maxHealth;
            s.world.FindMutable(s.player)->stamina = 100;
            s.world.SetTransform(s.player, spot, Normalized(s.Gonzo().position - spot));
            Command c;
            if (how == AtTheWall::Guarding) c = Guard(s.Gonzo().position - spot);
            if (how == AtTheWall::Dodging) Evade(s, c);
            s.Step(c);
            if (s.Is("charge") && before != "charge") touched = dodged = false;
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.moveId == "move_gonzo_charge") {
                const bool slip = e.outcome == HitOutcome::Dodged || e.outcome == HitOutcome::PerfectDodge;
                (slip ? dodged : touched) = true; (slip ? slipped : struck) += 1;
            }
            if (s.Is("spear_stuck") && before != "spear_stuck") { ++caught; CHECK(!touched && dodged); }
            before = s.boss.mechanicState;
        }
    }
    if (how == AtTheWall::Dodging) CHECK(slipped >= 20 && caught >= slipped / 2);
    else CHECK(struck >= 20 && caught == 0);
}

// The run touches the hero on its very last tick, when something has already held Gonzo for `held` ticks. This contact counts
// as well, with or without hitstop. (Held for longer, he is caught before he gets that far.)
void StruckOnTheLastTick(int held, Tick hitstop) {
    for (const bool there : {false, true}) {
        CombatWorld world;
        BossDef def = Data().gonzo;
        for (MoveDef& m : def.fighter.moves) m.hitstop = hitstop;
        const FighterId player = world.Add(HeroOf(Rank::Peasant, 1000), Team::Player, {0, 50}, {1, 0}), gonzo = world.Add(def.fighter, Team::Enemy, {0, 0}, {1, 0});
        BrainMemory memory; memory.nextThink = 10000;
        Rng rng(1);
        const Tick active = MoveNamed(def.fighter, "move_gonzo_charge").active;
        world.Submit(gonzo, Cut({1, 0}, "move_gonzo_charge"));
        bool wasCaught = false, wasStruck = false;
        for (int i = 0; i < 160; ++i) {
            world.Submit(gonzo, ThinkBoss(def, memory, world, gonzo, player, rng));
            const Fighter before = *world.Find(gonzo);
            const bool running = before.phase == Phase::Active;
            if (running && before.phaseTick == active - 2 && there) world.SetTransform(player, before.position + before.facing * 1.5f, {-1, 0});
            world.Step(true);
            if (running && before.phaseTick >= active - 1 - held) world.SetTransform(gonzo, before.position, before.facing);
            for (const CombatEvent& e : world.Events()) wasStruck = wasStruck || e.outcome == HitOutcome::Hit;
            wasCaught = wasCaught || memory.mechanicState == "spear_stuck";
        }
        CHECK(wasStruck == there && wasCaught == !there);
    }
}

void SpearRules() {
    for (int held = 1; held <= 3; ++held) for (const Tick hitstop : {0, 6}) StruckOnTheLastTick(held, hitstop);
    CHECK(ChargeInto(Behind::Post) && ChargeInto(Behind::PostAtTheEnd));
    CHECK(!ChargeInto(Behind::Nothing) && !ChargeInto(Behind::Man) && !ChargeInto(Behind::Hiccup) && !ChargeInto(Behind::HeroStays));
    for (const float gap : {0.4f, 1.0f, 1.6f, 2.2f}) { WallBehindTheHero(AtTheWall::Idle, gap); WallBehindTheHero(AtTheWall::Guarding, gap); }
    for (const float gap : {0.4f, 1.0f}) WallBehindTheHero(AtTheWall::Dodging, gap);

    // Dying with the spear in a post keeps the state for the defeat scene; dying otherwise clears it.
    for (const char* state : {"spear_stuck", "charge"}) {
        Sim s(1, 2, HeroOf(Rank::Peasant)); s.AddGonzo({4, 0});
        s.world.FindMutable(s.bossId)->health = 0; s.boss.mechanicState = state; s.boss.timer = 1000;
        s.Step({}); s.Step({});
        CHECK(s.Gonzo().phase == Phase::Dead && s.boss.mechanicState == (std::string(state) == "spear_stuck" ? state : ""));
    }
    // However much health he loses at once, each phase is entered in turn.
    Sim s(1, 2, HeroOf(Rank::Peasant)); s.AddGonzo({4, 0});
    s.world.FindMutable(s.bossId)->health = 1;
    s.Step({}); CHECK(s.boss.bossPhase == 1); s.Step({}); CHECK(s.boss.bossPhase == 2); s.Step({}); CHECK(s.boss.bossPhase == 2);
}

// He keeps turning to the hero until the last twelve ticks of the wind-up and never after. "charge_locked" says exactly when,
// also when a boon makes the wind-up longer.
struct LongWindup final : CombatHooks {
    void OnStart(CombatWorld&, const Fighter& self, Action& action) override { if (self.team == Team::Enemy) action.startup = (action.startup * 13 + 5) / 10; }
    void OnContact(CombatWorld&, Contact&) override {}
    void AfterStep(CombatWorld&, const std::vector<Contact>&) override {}
};
void Tracking() {
    for (const bool longer : {false, true}) {
        LongWindup hook;
        Sim s(3, 2, HeroOf(Rank::Peasant, 1.0e5f)); s.edge = 500; s.AddGonzo({6, 0});
        if (longer) s.world.SetHooks(&hook);
        int turned = 0, locked = 0;
        for (int i = 0; i < 200 && !s.Is("charge"); ++i) {
            const Vec2 before = s.Gonzo().facing;
            const bool charging = s.Is("charge_windup") || s.Is("charge_locked");
            s.Step(charging ? Run(Side(Normalized(s.Gonzo().position - s.Hero().position))) : Command{});
            const bool moved = Dot(before, s.Gonzo().facing) < 0.99999f;
            if (s.Is("charge_locked")) { locked += s.Gonzo().phase == Phase::Startup; CHECK(!moved); } else turned += moved;
        }
        CHECK(s.Is("charge") && turned > 15 && locked == (longer ? 28 : 12));
    }
}

// He varies his strikes, and he sees a guard that stays up. Here every strike reaches the hero all the time.
void Variety() {
    double smashes[2] = {};
    for (const bool guards : {false, true}) {
        int strikes = 0, repeats = 0;
        for (std::uint64_t seed = 1; seed <= 20; ++seed) {
            Sim s(seed, 2, HeroOf(Rank::Peasant, 1.0e6f)); s.edge = 500; s.AddGonzo({1.6f, 0});
            std::string before;
            for (int i = 0; i < 90 * 60; ++i) {
                s.world.FindMutable(s.bossId)->health = s.Gonzo().def.maxHealth;
                s.world.FindMutable(s.player)->stamina = 100;
                const Vec2 to = s.Gonzo().position - s.Hero().position;
                if (!s.Is("make_room") && s.Gonzo().phase == Phase::Idle) s.world.SetTransform(s.player, s.Gonzo().position - Normalized(to) * 1.6f, Normalized(to));
                s.Step(guards ? Guard(to) : Command{});
                if (!Starts(s.Gonzo())) continue;
                const std::string& id = MoveOf(s.Gonzo())->id;
                if (id != "move_gonzo_charge") { ++strikes; repeats += id == before; smashes[guards] += id == "move_gonzo_smash"; }
                before = id;
            }
        }
        smashes[guards] /= strikes;
        std::printf("  %s: %d strikes, %.0f%% of them the smash, %d repeated\n", guards ? "guarding hero" : "hero without a guard", strikes, 100 * smashes[guards], repeats);
        CHECK(strikes >= 200);
        if (!guards) CHECK(repeats == 0);
    }
    CHECK(smashes[0] > 0.2 && smashes[0] < 0.4 && smashes[1] > 1.6 * smashes[0]);
}

// ---- The call ----------------------------------------------------------------------------------------------------------------

// It can be stopped with a heavy blow while he raises the spear; a light one does not stop him.
void CallForHelp() {
    CHECK(Data().gonzo.summon.enemyId == kSwarmer && Data().gonzo.summon.count == 2);
    for (const std::string blow : {"", "move_player_sickle_1", "move_player_sickle_heavy"}) {
        Sim s(3, 2, HeroOf(Rank::Peasant, 1000)); s.AddGonzo({6, 0});
        s.world.FindMutable(s.bossId)->health = s.Gonzo().def.maxHealth * 0.3f;
        for (int i = 0; i < 300 && !s.Is("calling"); ++i) s.Step({});
        CHECK(s.Is("calling") && s.summons == 0);
        s.world.SetTransform(s.player, s.Gonzo().position - Vec2{1.5f, 0}, {1, 0});
        for (int i = 0; i < 70; ++i) {
            s.Step(!blow.empty() && s.Is("calling") && s.Hero().phase == Phase::Idle ? Cut({1, 0}, blow) : Command{});
            if (s.Gonzo().phase == Phase::Stagger && s.Gonzo().phaseTick > 0) CHECK(s.boss.mechanicState.empty());
        }
        const bool stopped = blow == "move_player_sickle_heavy";
        CHECK(s.Gonzo().health < s.Gonzo().def.maxHealth * 0.3f || blow.empty());
        CHECK(s.summons == (stopped ? 0 : 1) && Living(s) == (stopped ? 1 : 3));
    }
}

// The roles decide what a move is for, whatever it is called.
void RolesNotNames() {
    Sim s(5, 2, HeroOf(Rank::Peasant, 1.0e5f), {-3, 0}); s.AddGonzo({4, 0});
    const auto gonzo = [&]() -> Fighter& { return *s.world.FindMutable(s.bossId); };          // looked up each time: the call adds fighters
    const auto rename = [](std::string& id) { if (!id.empty()) id = "move_x" + std::to_string(std::hash<std::string>{}(id)); };
    for (MoveDef& m : gonzo().def.moves) { rename(m.id); rename(m.next); }
    for (BossPhaseDef& phase : s.bossDef.phases) for (std::string& id : phase.moves) rename(id);
    gonzo().health = gonzo().def.maxHealth * 0.3f;
    std::set<std::string> seen;
    for (int i = 0; i < 90 * 60; ++i) { s.Step(Lure(s)); gonzo().health = std::max(gonzo().health, 50.0f); seen.insert(s.boss.mechanicState); }
    for (const char* state : {"make_room", "feint", "charge_windup", "charge_locked", "charge", "spear_stuck", "calling", "call_ashigaru"}) CHECK(seen.count(state) == 1);
}

// ---- Whole fights --------------------------------------------------------------------------------------------------------------

struct BossRun { bool won = false; int ticks = 0, caught = 0, feints = 0, summons = 0, phases = 0; float hurtWhileStuck = 0, lost = 0; std::set<std::string> moves[3]; };

BossRun PlayGonzo(const Bot& bot, std::uint64_t seed, float heroHealth, int limit) {
    Sim s(seed, 2, HeroOf(Rank::Peasant, heroHealth), {-3, 0});
    s.AddGonzo({4, 0});
    BossRun run;
    std::string before;
    int stuckTicks = 0, phase = 0;
    bool feinted = false;
    while (run.ticks < limit && s.Gonzo().phase != Phase::Dead && s.Hero().phase != Phase::Dead) {
        const float health = s.Gonzo().health;
        s.Step(bot(s));
        ++run.ticks;
        const std::string& state = s.boss.mechanicState;
        CHECK(s.boss.bossPhase == phase || s.boss.bossPhase == phase + 1);                      // never skips a phase or goes back
        phase = s.boss.bossPhase;
        if (Starts(s.Gonzo())) run.moves[phase].insert(MoveOf(s.Gonzo())->id);
        if (state == "spear_stuck") {
            CHECK(!Attacking(s.Gonzo()));
            run.hurtWhileStuck += health - s.Gonzo().health;
            ++stuckTicks;
            if (before != state) { ++run.caught; CHECK(before == "charge"); }
        } else {
            if (before == "spear_stuck") CHECK(stuckTicks >= 165);                              // hitting him must not cut the opening short
            stuckTicks = 0;
        }
        if (state == "feint" && before != state) { ++run.feints; feinted = true; CHECK(phase >= 1); }
        if (feinted && before == "feint" && state != "feint") { CHECK(state == "charge_windup" || s.Gonzo().phase == Phase::Broken || s.Gonzo().phase == Phase::Dead || Length(s.Hero().position - s.Gonzo().position) > 10); feinted = false; }
        if (state == "call_ashigaru" && before != state) CHECK(phase == 2 && before == "calling");
        for (const CombatEvent& e : s.world.Events()) CHECK(e.moveId != "move_gonzo_feint" && e.moveId != "move_gonzo_stuck" && e.moveId != "move_gonzo_call");
        before = state;
    }
    run.won = s.Gonzo().phase == Phase::Dead;
    run.phases = phase + 1; run.summons = s.summons; run.lost = heroHealth - s.Hero().health;
    return run;
}

void Fights() {
    BossRun sums[2];
    const Bot bots[] = {Lure, FightInTheOpen};
    const int n = 20;
    std::set<std::string> moves[3];
    for (int b = 0; b < 2; ++b) {
        int wins = 0;
        for (int seed = 1; seed <= n; ++seed) {
            const BossRun r = PlayGonzo(bots[b], static_cast<std::uint64_t>(seed), 1000, 8 * 60 * 60);
            wins += r.won; sums[b].ticks += r.ticks; sums[b].caught += r.caught; sums[b].feints += r.feints; sums[b].summons += r.summons; sums[b].hurtWhileStuck += r.hurtWhileStuck; sums[b].lost += r.lost;
            CHECK(r.won && r.phases == 3 && r.feints >= 1 && r.summons >= 1);
            if (b == 0) CHECK(r.caught >= 2);
            for (int p = 0; p < 3; ++p) moves[p].insert(r.moves[p].begin(), r.moves[p].end());
        }
        std::printf("  gonzo, %-26s wins %2d  %5.1f s  caught %.1f  hurt while caught %5.1f  feints %.1f  calls %.1f  health lost %5.1f\n", b == 0 ? "palisade behind you" : "in the open", wins,
            static_cast<double>(sums[b].ticks) / 60 / n, static_cast<double>(sums[b].caught) / n, static_cast<double>(sums[b].hurtWhileStuck) / n, static_cast<double>(sums[b].feints) / n, static_cast<double>(sums[b].summons) / n, static_cast<double>(sums[b].lost) / n);
    }
    CHECK(sums[0].ticks < sums[1].ticks * 3 / 4);               // the lure is worth learning
    for (const auto& seen : moves) for (const char* id : {"move_gonzo_thrust", "move_gonzo_smash", "move_gonzo_sweep", "move_gonzo_charge"}) CHECK(seen.count(id) == 1);
    CHECK(moves[0].size() == 4 && moves[1].count("move_gonzo_quick_charge") == 1);
    // From the second phase on he thrusts again when the first thrust did not drive the hero away.
    for (int phase = 0; phase < 3; ++phase) {
        Sim s(1, 2, HeroOf(Rank::Peasant, 1.0e6f), {-3, 0}); s.AddGonzo({4, 0});
        bool again = false;
        for (int i = 0; i < 60 * 60; ++i) {
            s.world.FindMutable(s.bossId)->health = s.Gonzo().def.maxHealth * Data().gonzo.phases[static_cast<std::size_t>(phase)].healthBelow;
            s.Step(HoldGuard(s));
            again = again || (Starts(s.Gonzo()) && MoveOf(s.Gonzo())->id == "move_gonzo_thrust_again");
        }
        CHECK(again == (phase > 0));
    }

    // With the health a hero really has, reading him wins most fights and swinging wins none.
    int read = 0, mashed = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) { read += PlayGonzo(Lure, seed, 100, 8 * 60 * 60).won; mashed += PlayGonzo(Mash, seed, 100, 8 * 60 * 60).won; }
    std::printf("  gonzo, hero with 100 health: reads the warnings %d/40, keeps swinging %d/40\n", read, mashed);
    CHECK(read >= 30 && mashed == 0);
}

}  // namespace

int main() {
    Answers();
    SpearRules();
    Tracking();
    Variety();
    CallForHelp();
    RolesNotNames();
    Fights();
    return Report("ai_gonzo");
}
