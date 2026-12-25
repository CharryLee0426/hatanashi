// Rules every fight has to keep: attack tokens, readable warnings, no enemy that one button can hold in place, and brains
// that cope with dead, missing or absurd fighters.
#include "Bots.h"
using namespace room;

namespace {

// Watches a fight tick by tick: who attacks at once, from where, how long the warning is, and when the direction is final.
struct Referee {
    int capacity;
    int most = 0, starts = 0;
    std::set<std::string> movesSeen;
    std::vector<Phase> before;
    std::vector<Vec2> facing;
    std::vector<Tick> arrowUntil;

    void Watch(const Sim& s) {
        const auto& fighters = s.world.Fighters();
        before.resize(fighters.size(), Phase::Idle); facing.resize(fighters.size()); arrowUntil.resize(fighters.size(), 0);
        int attacking = 0;
        for (const Fighter& f : fighters) {
            const std::size_t i = static_cast<std::size_t>(f.id);
            const MoveDef* m = MoveOf(f);
            if (f.team == Team::Enemy) {
                // Brains decide before anybody moves, so what counts is where the hero stood then.
                const float distance = Length(s.heroBefore - f.position);
                // An arrow in the air counts as an attack until it has reached the hero's distance.
                if (m && m->projectileSpeed > 0 && f.phase == Phase::Active && f.phaseTick == 0) arrowUntil[i] = s.world.Now() + 1 + static_cast<Tick>(distance / m->projectileSpeed * 60.0f);
                attacking += Attacking(f) || arrowUntil[i] > s.world.Now();
                if (Starts(f)) {
                    ++starts;
                    movesSeen.insert(m->id);
                    const float lunge = m->lunge * static_cast<float>(m->active - 1) / static_cast<float>(m->active);
                    const float reach = m->range + (m->projectileSpeed > 0 ? 0.0f : lunge + s.Hero().def.radius);
                    CHECK(distance <= reach);
                    CHECK(m->telegraph != Telegraph::None);
                    CHECK(f.action.startup >= (m->telegraph == Telegraph::Normal || m->telegraph == Telegraph::Projectile ? 18 : 30));
                }
                if (Attacking(f) && before[i] == Phase::Startup && (f.phase == Phase::Active || f.action.startup - f.phaseTick < 10)) CHECK(Dot(f.facing, facing[i]) > 0.9999f);
                if (f.phase == Phase::Active && before[i] != Phase::Active) CHECK(before[i] == Phase::Startup);
            }
            before[i] = f.phase; facing[i] = f.facing;
        }
        most = std::max(most, attacking);
        CHECK(attacking <= capacity);
        CHECK(s.tokens.InUse() <= capacity);
    }
};

void TokenRules() {
    AttackTokens t(2);
    CHECK(t.TryAcquire(1, 0, 10) && t.TryAcquire(2, 0, 10) && !t.TryAcquire(3, 0, 10) && t.InUse() == 2);
    CHECK(t.TryAcquire(1, 5, 20) && t.InUse() == 2);            // renewing does not cost a second token
    CHECK(!t.TryAcquire(3, 9, 10) && t.TryAcquire(3, 10, 10));  // 2 ran out at tick 10, 1 was renewed until 25
    CHECK(t.TryAcquire(1, 11, 1) && !t.TryAcquire(4, 19, 5));   // a short renewal never shortens a hold
    t.Release(3); t.Release(99); CHECK(t.InUse() == 1);
    t.Expire(24); CHECK(t.InUse() == 1); t.Expire(25); CHECK(t.InUse() == 0);
    CHECK(!t.TryAcquire(kNoFighter, 30, 5) && t.InUse() == 0);
    AttackTokens none(0); CHECK(!none.TryAcquire(1, 0, 5) && none.InUse() == 0);
    AttackTokens instant(1); CHECK(instant.TryAcquire(1, 0, 0) && !instant.TryAcquire(2, 0, 1) && instant.TryAcquire(2, 1, 1));
}

void SixAtOnce() {
    const std::vector<std::vector<std::string>> squads = {
        {kSwarmer, kSwarmer, kSpear, kCharger, kArcher, kArcher}, {kArcher, kArcher, kArcher, kArcher, kArcher, kArcher}, {kSwarmer, kSwarmer, kSwarmer, kSwarmer, kSwarmer, kSwarmer}, {kCharger, kCharger, kSpear, kSpear, kArcher, kSwarmer}};
    const Bot bots[] = {Mash, PunishRecovery, StayFar, [](Sim&) { return Command{}; }};
    std::set<std::string> moves;
    for (int capacity = 1; capacity <= 3; ++capacity) {
        int most = 0;
        for (std::size_t squad = 0; squad < squads.size(); ++squad) for (std::size_t bot = 0; bot < 4; ++bot) for (std::uint64_t seed = 1; seed <= 3; ++seed) {
            Sim s(seed * 100 + squad, capacity, HeroOf(Rank::Peasant, 1.0e5f));
            s.AddRing(squads[squad], 6.0f);
            Referee referee{capacity, 0, 0, {}, {}, {}, {}};
            std::vector<int> attacks(8, 0);
            for (int i = 0; i < 40 * 60; ++i) {
                s.Step(bots[bot](s));
                referee.Watch(s);
                for (const Actor& a : s.enemies) attacks[static_cast<std::size_t>(a.id)] += Starts(*s.world.Find(a.id));
            }
            most = std::max(most, referee.most);
            moves.insert(referee.movesSeen.begin(), referee.movesSeen.end());
            CHECK(referee.starts > 0);                                // few, if the hero kills them quickly or outruns them
            if (bot == 3) for (const Actor& a : s.enemies) CHECK(attacks[static_cast<std::size_t>(a.id)] > 0);      // everyone gets a turn at a hero who stands still
        }
        CHECK(most == capacity);                                 // the limit is used, not just never reached
    }
    CHECK(moves.size() == 5);                                    // every attack in the file was seen
}

// Gonzo owns one of the two tokens, so his helpers come one at a time.
void WithGonzo() {
    std::set<std::string> moves;
    for (const Bot& bot : {Bot(Lure), Bot(HoldGuard), Bot(Mash)}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Sim s(seed, 2, HeroOf(Rank::Peasant, 1.0e5f), {-3, 0}); s.AddGonzo({4, 0});
        Referee referee{2, 0, 0, {}, {}, {}, {}};
        for (int i = 0; i < 90 * 60 && s.Gonzo().phase != Phase::Dead; ++i) {
            if (i > 40 * 60) s.world.FindMutable(s.bossId)->health = std::max(1.0f, std::min(s.Gonzo().health, s.Gonzo().def.maxHealth * 0.3f));
            s.Step(bot(s));
            referee.Watch(s);
        }
        moves.insert(referee.movesSeen.begin(), referee.movesSeen.end());
    }
    CHECK(moves.size() == 7 && moves.count("move_ashigaru_slash") == 1);
}

// One button, pressed for ever from right next to him, must not keep anybody from acting. Nobody dies in this test, so what
// counts is how long the victim goes without starting an attack; an archer up close may also hop or run away.
void NobodyIsHeldInPlace() {
    for (const std::string& id : {kSwarmer, kSpear, kCharger, kArcher, std::string("boss_gonzo")}) for (const KitDef& kit : Data().kits) for (const std::string& button : {kit.light, kit.thrust, kit.heavy}) {
        int longest = 0;
        for (std::uint64_t seed = 1; seed <= 5; ++seed) {
            Sim s(seed, 2, HeroOf(kit.rank, 1.0e6f));
            if (id == "boss_gonzo") s.AddGonzo({2, 0}); else s.AddEnemy(id, {2, 0});
            Fighter& foe = *s.world.FindMutable(1);
            foe.def.maxHealth = 1.0e6f;
            const Bot press = Press(button);
            int last = 0;
            for (int i = 0; i < 40 * 60; ++i) {
                foe.health = foe.def.maxHealth * (id == "boss_gonzo" && i > 20 * 60 ? 0.6f : 1.0f);
                s.Step(press(s));
                const bool acts = Starts(foe) || (id == kArcher && (foe.phase == Phase::Dodge || (foe.phase == Phase::Idle && Length(foe.desiredVelocity) > 1.0f)));
                if (acts || foe.phase == Phase::Broken || s.Is("spear_stuck")) last = i;              // a broken posture has been earned
                longest = std::max(longest, i - last);
            }
        }
        CHECK(longest < 5 * 60);
        if (longest >= 5 * 60) std::printf("  %s, %s: %.1f s without an attack\n", id.c_str(), button.c_str(), longest / 60.0);
    }
}

// ---- Missing and dead fighters ----------------------------------------------------------------------------------------

void NobodyThere() {
    for (const EnemyDef& def : Data().enemies) {
        // A target that does not exist, is on the same side, or is the enemy itself.
        for (const FighterId target : {kNoFighter, 99, 0, 1}) {
            CombatWorld w; AttackTokens tokens(2); Rng rng(5); BrainMemory memory;
            const FighterId self = w.Add(def.fighter, Team::Enemy, {0, 0}, {1, 0}); w.Add(def.fighter, Team::Enemy, {1, 0}, {1, 0});
            for (int i = 0; i < 300; ++i) {
                const Command c = ThinkEnemy(def, memory, w, self, target, tokens, rng);
                CHECK(c.kind != CommandKind::Attack && tokens.InUse() == 0);
                w.Submit(self, c); w.Step(true);
            }
            CHECK(Length(w.Find(self)->position) == 0 && w.Find(self)->phase == Phase::Idle);
        }
        // The hero dies while the enemy holds a token: it lets go and stops. The enemy dies: its token comes back.
        for (const bool heroDies : {true, false}) {
            CombatWorld w; AttackTokens tokens(1); Rng rng(5); BrainMemory memory;
            const FighterDef hero = HeroOf(Rank::Peasant, 1.0e5f);
            const FighterId self = w.Add(def.fighter, Team::Enemy, {4, 0}, {-1, 0}), target = w.Add(hero, Team::Player, {0, 0}, {1, 0});
            int waited = 0;
            while (tokens.InUse() == 0 && ++waited < 2000) { w.Submit(self, ThinkEnemy(def, memory, w, self, target, tokens, rng)); w.Step(true); }
            CHECK(tokens.InUse() == 1);
            w.FindMutable(heroDies ? target : self)->health = 0;
            for (int i = 0; i < 200; ++i) {
                const Command c = ThinkEnemy(def, memory, w, self, target, tokens, rng);
                CHECK(c.kind != CommandKind::Attack);
                w.Submit(self, c); w.Step(true);
            }
            CHECK(tokens.InUse() == 0 && memory.step == 0 && memory.mechanicState.empty());
            CHECK(Length(w.Find(self)->desiredVelocity) == 0);
        }
        CombatWorld w; AttackTokens tokens(1); Rng rng(1); BrainMemory memory;
        CHECK(ThinkEnemy(def, memory, w, 0, 1, tokens, rng).kind == CommandKind::None && tokens.InUse() == 0);
    }
    // Definitions that never went through the loader must not crash the game either.
    CombatWorld w; AttackTokens tokens(2); Rng rng(1); BrainMemory memory;
    EnemyDef bare; w.Add(bare.fighter, Team::Enemy, {0, 0}, {1, 0}); w.Add(Data().player, Team::Player, {1, 0}, {-1, 0});
    for (const Archetype a : {Archetype::Swarmer, Archetype::SpearWall, Archetype::Charger, Archetype::Archer, Archetype::Monk}) { bare.archetype = a; CHECK(ThinkEnemy(bare, memory, w, 0, 1, tokens, rng).kind == CommandKind::Move); }

    const BossDef& gonzo = Data().gonzo;
    for (const FighterId target : {kNoFighter, 99, 0}) {
        CombatWorld v; BrainMemory m; const FighterId self = v.Add(gonzo.fighter, Team::Enemy, {0, 0}, {1, 0});
        for (int i = 0; i < 200; ++i) { const Command c = ThinkBoss(gonzo, m, v, self, target, rng); CHECK(c.kind != CommandKind::Attack && c.kind != CommandKind::Dodge); v.Submit(self, c); v.Step(true); }
        CHECK(Length(v.Find(self)->position) == 0);
    }
    CombatWorld v; BrainMemory m;
    CHECK(ThinkBoss(gonzo, m, v, 0, 1, rng).kind == CommandKind::None);
    v.Add(gonzo.fighter, Team::Enemy, {0, 0}, {1, 0}); v.Add(Data().player, Team::Player, {3, 0}, {-1, 0});
    BossDef hollow; CHECK(ThinkBoss(hollow, m, v, 0, 1, rng).kind == CommandKind::None);
    // The hero dies while Gonzo is in the middle of something: he finishes the move and then stands still.
    for (const char* state : {"make_room", "charge_windup", "charge"}) {
        Sim s(2, 2, HeroOf(Rank::Peasant, 1.0e5f)); s.AddGonzo({2, 0});
        while (!s.Is(state) && s.world.Now() < 500) s.Step({});
        CHECK(s.Is(state));
        s.world.FindMutable(s.player)->health = 0;
        for (int i = 0; i < 320; ++i) s.Step({});
        CHECK(s.Gonzo().phase == Phase::Idle && Length(s.Gonzo().desiredVelocity) == 0 && s.boss.mechanicState.empty());
    }
}

// For a moment after a stagger nothing staggers an enemy again, and it uses that moment: this is what beats a player who only
// knows one button. One heavy blow, then the hero stands there. The answer must come at once: a fifth of a second later the same blow would beat it.
void StrikesBack() {
    for (const std::string& id : {kSwarmer, kCharger}) {
        int answers = 0, staggers = 0;
        for (std::uint64_t seed = 1; seed <= 200; ++seed) {
            Sim s(seed, 2, HeroOf(Rank::Peasant, 1.0e5f)); s.AddEnemy(id, {1.4f, 0});
            Fighter& foe = *s.world.FindMutable(1);
            foe.def.maxHealth = foe.health = 1.0e5f;
            for (int i = 0; i < 240 && foe.phase != Phase::Stagger; ++i) s.Step(s.Hero().phase == Phase::Idle ? Assault(s, foe, "move_player_sickle_heavy") : Command{});
            if (foe.phase != Phase::Stagger) continue;
            ++staggers;
            while (foe.phase == Phase::Stagger) s.Step({});
            bool answered = false;
            for (int i = 0; i < 12; ++i) { s.Step({}); answered = answered || Attacking(foe) || foe.phase == Phase::Dodge; }     // a charger hops back first
            answers += answered;
        }
        std::printf("  %s: answers %d of %d staggers within 12 ticks\n", id.c_str(), answers, staggers);
        CHECK(staggers >= 100 && answers == staggers);
    }
}

// An attack with tracking follows a hero who walks round it, and only until the tick its data names.
void FollowsThenCommits() {
    const std::pair<std::string, std::string> attacks[] = {{kSwarmer, "move_ashigaru_slash"}, {kCharger, "move_charger_shove"}};
    for (const auto& [id, name] : attacks) {
        Sim s(1, 2, HeroOf(Rank::Peasant, 1.0e5f)); s.edge = 500; s.AddEnemy(id, {1.4f, 0});
        const Fighter& foe = *s.world.Find(1);
        const MoveDef& move = MoveNamed(foe.def, name);
        s.enemies[0].memory.nextThink = s.enemies[0].memory.timer = 10000;
        s.world.Submit(1, Cut({-1, 0}, name));
        int turned = 0, last = 0;
        for (int i = 0; i < 90; ++i) {
            const Vec2 before = foe.facing;
            const float angle = 0.03f * static_cast<float>(i);
            s.world.SetTransform(s.player, foe.position + Vec2{-std::cos(angle), std::sin(angle)} * 1.4f, {1, 0});
            s.Step({});
            if (Attacking(foe) && Dot(before, foe.facing) < 0.99999f) { ++turned; last = foe.phaseTick; }
        }
        std::printf("  %s turned on %d ticks, last on tick %d of %d; tracking %d\n", name.c_str(), turned, last, move.startup, move.tracking);
        CHECK(move.tracking >= 10 && turned >= move.tracking - 3 && last < move.tracking && last >= move.tracking - 2);
    }
}

// Values that no file could hold, because the loaders refuse them, must still not break the arithmetic.
void AbsurdNumbers() {
    for (const float speed : {1.0e-9f, 1.0e-30f, 1.0e6f}) for (const float distance : {3.5f, 13.0f}) {
        EnemyDef archer = Enemy(kArcher), charger = Enemy(kCharger);
        for (MoveDef& m : archer.fighter.moves) m.projectileSpeed = speed;
        for (MoveDef& m : charger.fighter.moves) { m.lunge = speed; m.active = 36000; }
        BossDef gonzo = Data().gonzo;
        for (MoveDef& m : gonzo.fighter.moves) { m.lunge = speed; m.active = 36000; }
        Sim s(1, 3, HeroOf(Rank::Peasant)); s.edge = 1.0e6f;
        s.enemies.push_back({s.world.Add(archer.fighter, Team::Enemy, {distance, 0}, {-1, 0}), archer, {}});
        s.enemies.push_back({s.world.Add(charger.fighter, Team::Enemy, {0, distance}, {0, -1}), charger, {}});
        s.bossDef = gonzo; s.bossId = s.world.Add(gonzo.fighter, Team::Enemy, {0, -distance}, {0, 1});
        for (int i = 0; i < 600; ++i) {
            if (i % 200 == 150) s.world.SetTransform(s.bossId, {i % 400 == 150 ? 9.0e5f : -9.0e5f, 0}, {1, 0});
            s.Step(Run({0, 1}));
        }
        for (const Fighter& f : s.world.Fighters()) CHECK(std::isfinite(f.position.x) && std::isfinite(f.position.y));
    }
}

}  // namespace

int main() {
    TokenRules();
    SixAtOnce();
    WithGonzo();
    NobodyIsHeldInPlace();
    StrikesBack();
    FollowsThenCommits();
    NobodyThere();
    AbsurdNumbers();
    return Report("ai");
}
