// What the brains of chapter 2 and later stand on: how many may attack, a string that takes one turn, one grappler at a time, blows that must
// not fall together, the beat, the place at somebody's side, a counter that is heard, and several bodies with one bar. The small brains in here
// are written the way ARCHITECTURE.md 11.3 says, with the numbers of DESIGN.md 3.2 and 4.2.
#include "Bots.h"
#include "../../Source/HataCore/Private/AiLoadShared.h"
#include <array>
#include <map>
using namespace room;

namespace {

using ai_detail::Mind;
using ai_detail::Moment;

MoveDef Swing(const std::string& id, Tick startup, Tick tracking, Tick active, Tick recovery, float range, float arc, float damage, float posture, Telegraph telegraph) {
    MoveDef m;
    m.id = id; m.startup = startup; m.tracking = tracking; m.active = active; m.recovery = recovery; m.range = range; m.arcDegrees = arc; m.damage = damage; m.postureDamage = posture; m.telegraph = telegraph;
    return m;
}
EnemyDef Man(const std::string& id, Archetype archetype, std::vector<MoveDef> moves) {
    EnemyDef def;
    def.fighter.id = id; def.fighter.maxHealth = 100; def.fighter.maxPosture = 100; def.fighter.moveSpeed = 4; def.fighter.radius = 0.35f; def.fighter.parryWindow = 0;
    def.fighter.moves = std::move(moves);
    def.archetype = archetype; def.preferredRange = 1.8f; def.aggression = 1.0f; def.thinkInterval = 6;
    return def;
}
EnemyDef Duelist() {
    EnemyDef def = Man("enemy_duelist", Archetype::Duelist, {Swing("move_duelist_cut_1", 34, 24, 3, 6, 2, 80, 10, 18, Telegraph::Normal), Swing("move_duelist_cut_2", 22, 12, 3, 8, 2, 80, 10, 18, Telegraph::Normal), Swing("move_duelist_cut_3", 28, 18, 4, 52, 2, 80, 14, 26, Telegraph::Normal)});
    def.fighter.moves[0].next = "move_duelist_cut_2"; def.fighter.moves[1].next = "move_duelist_cut_3";
    return def;
}
EnemyDef Monk() {
    EnemyDef def = Man("enemy_monk", Archetype::Monk, {Swing("move_monk_sweep_1", 50, 36, 6, 10, 3.4f, 240, 14, 30, Telegraph::Undodgeable), Swing("move_monk_sweep_2", 36, 20, 6, 50, 3.4f, 240, 14, 30, Telegraph::Undodgeable)});
    def.fighter.moves[0].next = "move_monk_sweep_2";
    return def;
}
EnemyDef Shover() { return Man("enemy_shover", Archetype::Charger, {Swing("move_shove", 36, 16, 4, 34, 1.9f, 100, 7, 24, Telegraph::Unparryable)}); }
EnemyDef Grappler() {
    EnemyDef def = Man("enemy_grappler", Archetype::Grappler, {Swing("move_grappler_hook", 40, 24, 6, 56, 2.6f, 26, 6, 10, Telegraph::Unparryable), Swing("move_grappler_rope", 36, 26, 2, 44, 7, 6, 0, 8, Telegraph::Projectile), Swing("move_grappler_shove", 30, 20, 4, 36, 1.3f, 90, 6, 22, Telegraph::Normal)});
    def.fighter.moves[0].hold = 90; def.fighter.moves[1].slow = 120; def.fighter.moves[1].projectileSpeed = 14; def.fighter.moves[2].push = 2;
    def.fighter.maxHealth = 80; def.preferredRange = 2.2f; def.aggression = 0.6f; def.thinkInterval = 12;
    return def;
}

// ---- A yard without walls, in which test brains and test bosses act in the order of the engine ------------------------------------------

using Think = Command (*)(Mind&);
struct Yard {
    struct Actor { FighterId id; EnemyDef def; BrainMemory memory; Think think; };
    CombatWorld world;
    AttackTokens tokens;
    Rng rng;
    FighterId hero;
    std::vector<Actor> men;
    BossDef boss;
    std::vector<FighterId> bodies;
    std::vector<BrainMemory> minds;

    Yard(std::uint64_t seed, int capacity, float health = 1.0e6f) : tokens(capacity), rng(seed) {
        FighterDef def = HeroOf(Rank::Samurai, health);
        hero = world.Add(def, Team::Player, {}, {1, 0});
    }
    FighterId Add(const EnemyDef& def, Vec2 at, Think think) { men.push_back({world.Add(def.fighter, Team::Enemy, at, at * -1.0f), def, {}, think}); return men.back().id; }
    void AddBoss(const BossDef& def, Vec2 at, Vec2 facing = {-1, 0}) { boss = def; bodies = hata::AddBoss(world, boss, at, facing); minds.resize(bodies.size()); }
    const Fighter& F(FighterId id) const { return *world.Find(id); }
    const Fighter& Hero() const { return F(hero); }
    void ThinkAll() {
        for (std::size_t i = 0; i < bodies.size(); ++i) world.Submit(bodies[i], ThinkBoss(boss, minds[i], world, bodies[i], hero, rng));
        for (Actor& a : men) {
            Mind m = ai_detail::Attend(a.def, a.memory, world, a.id, hero, tokens, rng);
            world.Submit(a.id, a.think(m));
        }
    }
    void Step(const Command& command = {}) { world.Submit(hero, command); ThinkAll(); world.Step(true); }
};

Command Turn(const Mind& m) { return m.foe && ai_detail::StillTracking(*m.me) ? ai_detail::Face(m.foe->position - m.me->position) : Command{}; }
// Goes up to the hero and plays the string of his first move whenever he gets a turn.
Command Eager(Mind& m) {
    if (m.moment == Moment::Swinging) return Turn(m);
    if (const MoveDef* next = m.moment == Moment::Struck ? ai_detail::NextInString(*m.me) : nullptr) return {CommandKind::Attack, m.toward, next->id};
    if (m.moment != Moment::Free) return {};
    const MoveDef& first = m.me->def.moves[0];
    if (m.distance > ai_detail::ReachOf(first, m.foe->def.radius) - ai_detail::kReachMargin) return ai_detail::Walk(m.toward);
    if (ai_detail::WantsTurn(m) && ai_detail::TakeTurn(m, first)) { m.memory.timer = m.now + 60 + static_cast<Tick>(m.rng.Below(60)); return {CommandKind::Attack, m.toward, first.id}; }
    return ai_detail::Prowl(m, 0.3f, 0.3f);
}
Command Idle(Mind&) { return {}; }

// ---- Turns ----------------------------------------------------------------------------------------------------------------------

void HowMany() {
    CombatWorld world;
    CHECK(AttackersAllowed(world, 0) == 2 && AttackersAllowed(world, 1) == 3 && AttackersAllowed(world, -1) == 1 && AttackersAllowed(world, 1 << 30) == 4 && AttackersAllowed(world, -(1 << 30)) == 1);
    PropDef banner;
    banner.kind = PropKind::Banner;
    banner.side = Team::Enemy;
    const PropId black = world.AddProp(banner);
    CHECK(AttackersAllowed(world, 0) == 2);                  // theirs does not call anybody to the player
    banner.side = Team::Player;
    const PropId own = world.AddProp(banner);
    PropDef cart;
    cart.side = Team::Player;
    world.AddProp(cart);
    CHECK(AttackersAllowed(world, 0) == 3 && AttackersAllowed(world, 1) == 4 && AttackersAllowed(world, 2) == 4 && AttackersAllowed(world, -1) == 2);
    world.AddProp(banner);
    CHECK(AttackersAllowed(world, 0) == 3);                  // one banner or two: one more
    CHECK(world.RemoveProp(own) && world.RemoveProp(black) && AttackersAllowed(world, 0) == 3);

    // A beat of the drum lets one more in until the next one is due. It ends by itself and takes nobody's turn away.
    AttackTokens tokens(2);
    CHECK(tokens.TryAcquire(1, 0, 500) && tokens.TryAcquire(2, 0, 500) && !tokens.TryAcquire(3, 0, 500));
    tokens.Drum(120);
    CHECK(tokens.TryAcquire(3, 10, 200) && !tokens.TryAcquire(4, 10, 200) && tokens.InUse() == 3);
    CHECK(!tokens.TryAcquire(4, 120, 200) && tokens.InUse() == 3 && tokens.TryAcquire(3, 120, 300));
    tokens.Release(3);
    CHECK(!tokens.TryAcquire(4, 121, 200));
    tokens.Drum(300);
    CHECK(tokens.TryAcquire(4, 121, 200) && tokens.Holds(4) && !tokens.Holds(3));
    tokens.Release(4);
    tokens.Drum(0);                                          // he has been struck down
    CHECK(!tokens.TryAcquire(4, 122, 200));
    // Drum, banner and risk together stop at four.
    AttackTokens full(4);
    full.Drum(1000);
    for (FighterId id = 1; id <= 4; ++id) CHECK(full.TryAcquire(id, 0, 100));
    CHECK(!full.TryAcquire(5, 0, 100));
}

// Three cuts on ticks 34, 65 and 104 take one turn, and nobody gets in between them.
void OneString() {
    Yard yard(3, 1);
    const FighterId duelist = yard.Add(Duelist(), {1.5f, 0}, Eager), other = yard.Add(Duelist(), {-1.5f, 0.2f}, Eager);
    yard.world.FindMutable(yard.hero)->staggerImmune = 1 << 20;
    int strings = 0;
    std::array<Tick, 2> begun{0, 0};
    std::array<int, 2> cuts{0, 0};
    std::array<Phase, 2> before{Phase::Idle, Phase::Idle};
    for (int i = 0; i < 60 * 60; ++i) {
        yard.Step();
        int busy = 0;
        for (std::size_t k = 0; k < 2; ++k) {
            const Fighter& f = yard.F(k == 0 ? duelist : other);
            const bool last = f.moveIndex == 2;
            if (f.phase == Phase::Startup && f.phaseTick == 0) { if (f.moveIndex == 0) { begun[k] = yard.world.Now(); cuts[k] = 0; ++strings; } else CHECK(f.moveIndex == ++cuts[k]); }
            busy += f.moveIndex >= 0 && !(last && f.phase == Phase::Recovery);          // from the first tick of the string to its last blow, with the gaps between
            // The hero stands still and is struck by every cut, which stops the blade for the hitstop and moves the rest of the string by as much.
            if (f.phase == Phase::Active && before[k] == Phase::Startup) CHECK(yard.world.Now() - begun[k] == (f.moveIndex == 0 ? 34 : f.moveIndex == 1 ? 65 + 4 : 104 + 8));
            before[k] = f.phase;
        }
        CHECK(busy <= 1 && yard.tokens.InUse() <= 1);
    }
    CHECK(strings > 15);
    std::printf("  one turn, two duelists: %d strings, never two at once\n", strings);

    // Struck in the middle of it he gives the turn back at once, and what he had booked with it.
    Yard small(4, 1);
    const FighterId monk = small.Add(Monk(), {1.5f, 0}, Eager);
    for (int i = 0; i < 400 && !(small.F(monk).phase == Phase::Startup && small.F(monk).phaseTick == 10); ++i) small.Step();
    CHECK(small.F(monk).phase == Phase::Startup && small.tokens.Holds(monk));
    AttackTokens& tokens = small.tokens;
    tokens.SetCapacity(2);
    const Tick now = small.world.Now();
    CHECK(!tokens.TryAcquire(50, now, 60, Shover().fighter.moves[0], 40));              // his first sweep is 40 ticks away
    CHECK(!tokens.TryAcquire(50, now, 60, Shover().fighter.moves[0], 40 + 52));          // and here the second one would fall
    small.world.Inflict(small.hero, monk, 1.0f, 0.0f, "test", 20);
    small.ThinkAll();
    CHECK(small.F(monk).phase == Phase::Stagger && !tokens.Holds(monk) && tokens.TryAcquire(50, now, 60, Shover().fighter.moves[0], 40));

    // A string that runs in a circle has an end here, and a follow-up that nobody has is none.
    FighterDef ring = Duelist().fighter;
    ring.moves[2].next = "move_duelist_cut_1";
    for (MoveDef& m : ring.moves) m.telegraph = Telegraph::Undodgeable;
    CHECK(ai_detail::BlowsOf(ring, ring.moves[0], 100).size() == 3);
    ring.moves[0].next = "move_gone";
    CHECK(ai_detail::BlowsOf(ring, ring.moves[0], 100).size() == 1);
}

// Whoever throws or shoots gives his turn back as well when he is struck before anything has left his hand, and keeps it for what is on its way.
void BeforeItLeavesHisHand() {
    MoveDef pot = Swing("move_bomber_throw", 40, 30, 2, 50, 9, 20, 20, 40, Telegraph::Unparryable), shot = Swing("move_shot", 20, 0, 2, 40, 12, 20, 10, 10, Telegraph::Projectile);
    pot.blast = {2.3f, 20, 45, 5};
    shot.projectileSpeed = 8;
    const struct { EnemyDef def; bool looses, old; } men[] = {
        {Man("enemy_bomber", Archetype::Bomber, {pot}), true, false}, {Man("enemy_musketeer", Archetype::Musketeer, {shot}), true, false},
        {Grappler(), false, false},                          // he has a rope as well, but it is the hook that he is about to strike with
        {Man("enemy_archer", Archetype::Archer, {shot}), true, true}};      // he keeps it, as he always has: chapter 1 must not change
    const MoveDef sweep = Monk().fighter.moves[1];
    for (const auto& man : men) {
        const auto until = [&](Yard& yard, Phase phase, Tick tick) {
            const Fighter& f = yard.F(yard.men[0].id);
            for (int i = 0; i < 600 && !(f.phase == phase && f.phaseTick == tick && f.moveIndex == 0); ++i) yard.Step();
            CHECK(f.phase == phase && f.phaseTick == tick && yard.tokens.Holds(f.id));
        };
        const float from = man.looses ? 7.0f : 1.8f;
        Yard early(3, 2);
        const FighterId one = early.Add(man.def, {from, 0}, Eager);
        until(early, Phase::Startup, 5);
        early.world.Inflict(early.hero, one, 1.0f, 0.0f, "test", 60);
        early.ThinkAll();
        CHECK(early.F(one).phase == Phase::Stagger && early.tokens.Holds(one) == man.old);
        CHECK(man.old || early.tokens.TryAcquire(50, early.world.Now(), 60, sweep, 40));                    // and with it goes the blow that will never fall
        if (!man.looses) continue;

        Yard late(3, 2);
        const FighterId two = late.Add(man.def, {from, 0}, Eager);
        until(late, Phase::Active, 0);
        // [W1] lets the pot fly; until that is merged the test puts down its circle.
        HazardId circle = 0;
        if (man.def.archetype == Archetype::Bomber) {
            if (late.world.Hazards().empty()) { HazardDef lit; lit.warn = 65; lit.owner = two; late.world.AddHazard(lit); }
            circle = late.world.Hazards()[0].id;
        } else CHECK(late.world.Projectiles().size() == 1);
        late.world.Inflict(late.hero, two, 1.0f, 0.0f, "test", 100);                                      // too late: it is on its way
        for (int i = 0; i < 20; ++i) { late.Step(); CHECK(late.F(two).phase == Phase::Stagger && late.tokens.Holds(two)); }
        if (circle) late.world.RemoveHazard(circle); else while (!late.world.Projectiles().empty()) late.Step();
        late.ThinkAll();
        CHECK(late.F(two).phase == Phase::Stagger && late.tokens.Holds(two) == man.old);                  // it has struck or gone out, and his turn is over
    }
}

void Grapplers() {
    const MoveDef hook = Grappler().fighter.moves[0], cut = Duelist().fighter.moves[0];
    AttackTokens tokens(4);
    CHECK(tokens.TryAcquire(1, 0, 100, hook, 41) && !tokens.TryAcquire(2, 0, 100, hook, 41) && tokens.TryAcquire(3, 0, 100, cut, 35) && tokens.InUse() == 2);
    CHECK(tokens.TryAcquire(1, 10, 100, hook, 41));                                     // his own turn does not stand in his way
    CHECK(!tokens.TryAcquire(2, 20, 100, std::vector<Blow>{}, true));                    // a grappler who only wants to push waits as well
    tokens.Release(1);
    CHECK(tokens.TryAcquire(2, 20, 100, hook, 41));

    // Four of them and room for four: never two of them at it.
    Yard yard(8, 4);
    for (const Vec2 at : {Vec2{2, 0}, Vec2{-2, 0}, Vec2{0, 2}, Vec2{0, -2}}) yard.Add(Grappler(), at, Eager);
    std::set<FighterId> had;
    for (int i = 0; i < 60 * 60; ++i) {
        yard.Step();
        int busy = 0;
        for (const Yard::Actor& a : yard.men) if (Attacking(yard.F(a.id))) { ++busy; had.insert(a.id); }
        CHECK(busy <= 1 && yard.tokens.InUse() <= 1);
    }
    CHECK(had.size() == 4);
}

// Two grapplers who step in before they strike, the way a brain is told to: whoever comes in holds the only turn that grapplers have.
Command StepIn(Mind& m) {
    if (m.moment == Moment::Swinging) return Turn(m);
    if (m.moment != Moment::Free) return {};
    const MoveDef& hook = m.me->def.moves[0];
    if (m.memory.step == 0 && ai_detail::WantsTurn(m) && ai_detail::HoldTurn(m)) { m.memory.step = 1; m.memory.timer = m.now + 90; }
    if (m.memory.step == 1) {
        if (m.now >= m.memory.timer || !ai_detail::HoldTurn(m)) { m.memory.step = 0; m.memory.timer = m.now + 30; return ai_detail::Stand(*m.me); }
        if (m.distance > hook.range - 0.6f) return ai_detail::Walk(m.toward);
        if (ai_detail::TakeTurn(m, hook)) { m.memory.step = 0; m.memory.timer = m.now + 60; return {CommandKind::Attack, m.toward, hook.id}; }
    }
    return ai_detail::Prowl(m, 0.3f, 0.3f);
}
void OneStepsIn() {
    EnemyDef far = Grappler();
    far.preferredRange = 4.5f;
    far.aggression = 1.0f;
    EnemyDef other = far;                                    // no grappler by name, but his rope makes him one
    other.archetype = Archetype::Duelist;
    int together = 0, coming = 0;
    std::map<FighterId, int> hooks;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Yard yard(seed, 4);
        yard.Add(far, {4, 0}, StepIn); yard.Add(other, {-4, 0}, StepIn);
        const FighterId cutter = yard.Add(Duelist(), {0, 2}, Eager);
        for (int i = 0; i < 60 * 60; ++i) {
            yard.Step();
            int held = 0;
            for (const Yard::Actor& a : yard.men) {
                if (a.id != cutter) held += yard.tokens.Holds(a.id);
                hooks[a.id] += yard.F(a.id).phase == Phase::Active && yard.F(a.id).phaseTick == 0 && yard.F(a.id).hitstop == 0;
                coming += a.memory.step == 1;
            }
            together += held > 1;
        }
    }
    std::printf("  two grapplers who step in: %d and %d hooks, %d ticks on the way, %d ticks with a turn for both\n", hooks[1], hooks[2], coming, together);
    CHECK(together == 0 && hooks[1] > 50 && hooks[2] > 50 && hooks[3] > 50 && coming > 1000);
}

// ---- Blows that want opposite answers -------------------------------------------------------------------------------------------

void ApartByRule() {
    const MoveDef shove = Shover().fighter.moves[0], cut = Duelist().fighter.moves[0];
    MoveDef sweep = Monk().fighter.moves[0];
    for (const bool swap : {false, true}) {
        const MoveDef &first = swap ? sweep : shove, &second = swap ? shove : sweep;
        for (const Tick gap : {-60, -40, -36, -35, -34, -30, -10, 0, 10, 30, 33, 34, 35, 36, 60}) {
            AttackTokens tokens(4);
            CHECK(tokens.TryAcquire(1, 0, 300, first, 100));
            // The two stretches of ticks on which they can fall, [100, 100 + active - 1] and the other one, need 30 between them.
            const Tick between = gap >= 0 ? gap - (first.active - 1) : -gap - (second.active - 1);
            CHECK(tokens.TryAcquire(2, 0, 300, second, 100 + gap) == (between >= 30));
            AttackTokens alike(4);                           // two of one kind, and a plain cut, may fall as they like
            CHECK(alike.TryAcquire(1, 0, 300, first, 100) && alike.TryAcquire(2, 0, 300, first, 100 + gap) && alike.TryAcquire(3, 0, 300, cut, 100 + gap) && alike.InUse() == 3);
        }
    }
    AttackTokens tokens(1);
    CHECK(tokens.TryAcquire(1, 0, 10, shove, 40) && !tokens.TryAcquire(2, 0, 100, cut, 40));                  // refused for want of room ...
    CHECK(tokens.TryAcquire(2, 41 + 4, 100, sweep, 51));                                                       // ... which leaves nothing behind
    // What he swings now is no reason against his next move, and what is long past is none for anybody.
    CHECK(tokens.TryAcquire(2, 50, 100, shove, 40));

    // Kept while he swings: a blow that a freeze has put off counts from where it now falls.
    AttackTokens late(2);
    CHECK(late.TryAcquire(1, 0, 60, shove, 40));
    late.Keep(1, 20, 60, {{Telegraph::Unparryable, 60, 63}});
    CHECK(!late.TryAcquire(2, 20, 100, sweep, 63 + 29 - 20) && late.TryAcquire(2, 20, 100, sweep, 63 + 30 - 20));
    // Somebody who swings without a turn, because nobody asked, still has to be reckoned with.
    AttackTokens none(1);
    CHECK(none.TryAcquire(1, 0, 500));
    none.Keep(2, 0, 60, {{Telegraph::Unparryable, 40, 43}});
    CHECK(!none.Holds(2) && !none.TryAcquire(1, 0, 500, sweep, 50));
}

// A pot strikes when it goes off, not when it leaves the hand; a circle in the world counts whoever lit it; and a fire that burns is a place, not a blow.
void Circles() {
    EnemyDef bomber = Man("enemy_bomber", Archetype::Bomber, {Swing("move_bomber_throw", 40, 30, 2, 50, 9, 20, 20, 40, Telegraph::Unparryable)});
    bomber.fighter.moves[0].blast = {2.3f, 20, 45, 5};
    const std::vector<Blow> pot = ai_detail::BlowsOf(bomber.fighter, bomber.fighter.moves[0], 41);
    CHECK(pot.size() == 1 && pot[0].from == 41 + 65 && pot[0].to == pot[0].from);
    CHECK(ai_detail::TokenTicks(bomber.fighter.moves[0], 42, 5.0f) >= 42 + 65);

    CombatWorld world;
    const FighterId monk = world.Add(Monk().fighter, Team::Enemy, {}, {1, 0}), shover = world.Add(Shover().fighter, Team::Enemy, {3, 0}, {1, 0});
    const MoveDef &sweep = world.Find(monk)->def.moves[1], &shove = world.Find(shover)->def.moves[0];       // the last sweep: one blow, 37 ticks from now
    HazardDef circle;
    circle.radius = 2.3f;
    circle.active = 1;
    circle.damage = 20;
    for (const Tick warn : {1, 6, 7, 37, 71, 72, 200}) {
        circle.warn = warn;
        const HazardId id = world.AddHazard(circle);
        CHECK(ai_detail::Clashes(world, *world.Find(monk), sweep) == (warn > 37 - 30 && warn < 42 + 30) && !ai_detail::Clashes(world, *world.Find(shover), shove));
        world.RemoveHazard(id);
    }
    circle.warn = 0;
    circle.active = 600;
    world.AddHazard(circle);
    CHECK(!ai_detail::Clashes(world, *world.Find(monk), sweep));
    circle.warn = 37;
    circle.harms = Harms::Enemies;
    world.AddHazard(circle);
    CHECK(!ai_detail::Clashes(world, *world.Find(monk), sweep));
    circle.harms = Harms::All;
    circle.lane = true;
    circle.telegraph = Telegraph::Projectile;
    world.AddHazard(circle);
    CHECK(!ai_detail::Clashes(world, *world.Find(monk), sweep));                        // a volley is no question of dodging or not

    // Of a swing only what is still to come: before it, during it and after it.
    world.Submit(shover, {CommandKind::Attack, {1, 0}, shove.id});
    int refused = 0;
    for (int i = 0; i < 90; ++i) { refused += ai_detail::Clashes(world, *world.Find(monk), sweep); world.Step(true); }
    CHECK(refused > 30 && !ai_detail::Clashes(world, *world.Find(monk), sweep));
    // A blow of the other side, and of somebody dead, is nobody's business.
    world.Submit(shover, {CommandKind::Attack, {1, 0}, shove.id});
    world.Step(true);
    CHECK(ai_detail::Clashes(world, *world.Find(monk), sweep));
    world.FindMutable(shover)->team = Team::Player;
    CHECK(!ai_detail::Clashes(world, *world.Find(monk), sweep));
}

// The smallest number of ticks between a blow of one kind and one of the other that a hero met or could have met.
struct Gaps {
    std::vector<Tick> dodge, block;             // the last tick on which each kind was out
    Tick lastDodge = -1000, lastBlock = -1000, least = 1000;
    int dodges = 0, blocks = 0;
    void Watch(const Yard& yard) {
        const Tick now = yard.world.Now();
        for (const Fighter& f : yard.world.Fighters()) {
            const MoveDef* m = MoveOf(f);
            if (f.team == Team::Player || !m || f.phase != Phase::Active || f.hitstop > 0) continue;
            if (m->telegraph == Telegraph::Unparryable) { least = std::min(least, now - lastBlock); lastDodge = now; dodges += f.phaseTick == 0; }
            if (m->telegraph == Telegraph::Undodgeable) { least = std::min(least, now - lastDodge); lastBlock = now; blocks += f.phaseTick == 0; }
        }
    }
};
// The same without the rule, to see that the test would notice.
Command Careless(Mind& m) {
    if (m.moment == Moment::Swinging) return Turn(m);
    if (const MoveDef* next = m.moment == Moment::Struck ? ai_detail::NextInString(*m.me) : nullptr) return {CommandKind::Attack, m.toward, next->id};
    if (m.moment != Moment::Free) return {};
    const MoveDef& first = m.me->def.moves[0];
    if (m.distance > ai_detail::ReachOf(first, m.foe->def.radius) - ai_detail::kReachMargin) return ai_detail::Walk(m.toward);
    if (ai_detail::WantsTurn(m) && m.tokens.TryAcquire(m.me->id, m.now, 60)) { m.memory.timer = m.now + 60 + static_cast<Tick>(m.rng.Below(60)); return {CommandKind::Attack, m.toward, first.id}; }
    return {};
}
void ApartInAFight() {
    Tick least = 1000, careless = 1000, mashed = 1000;
    int dodges = 0, blocks = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) for (const int kind : {0, 1, 2}) {
        Yard yard(seed, 4);
        const Think think = kind == 1 ? Careless : Eager;
        yard.Add(Monk(), {2, 0}, think); yard.Add(Shover(), {-2, 0}, think); yard.Add(Monk(), {0, 2}, think); yard.Add(Shover(), {0, -2}, think);
        for (Yard::Actor& a : yard.men) yard.world.FindMutable(a.id)->def.maxHealth = yard.world.FindMutable(a.id)->health = 1.0e6f;
        Gaps gaps;
        for (int i = 0; i < 60 * 60; ++i) {
            const Fighter& near = yard.F(yard.men[static_cast<std::size_t>(i / 200) % 4].id);
            yard.Step(kind == 2 && Length(near.position - yard.Hero().position) < 2.2f ? Cut(near.position - yard.Hero().position, Kit(Rank::Samurai).light) : Command{});
            gaps.Watch(yard);
        }
        (kind == 0 ? least : kind == 1 ? careless : mashed) = std::min(kind == 0 ? least : kind == 1 ? careless : mashed, gaps.least);
        if (kind == 0) { dodges += gaps.dodges; blocks += gaps.blocks; }
    }
    std::printf("  unparryable %d, undodgeable %d: at least %d ticks apart; without the rule %d; when the hero freezes them with his own cuts %d\n", dodges, blocks, least, careless, mashed);
    CHECK(least >= 30 && dodges > 200 && blocks > 200 && careless < 10);
    CHECK(mashed >= 10);                                     // his own hits can put off a blow that somebody has reckoned with; never so far that both fall together
}

// ---- The beat and the place -------------------------------------------------------------------------------------------------------

void OnTheBeat() {
    const BeatClock drum{100, 120}, none;
    int beats = 0;
    for (Tick t = 0; t < 100 + 120 * 1000; ++t) { beats += drum.On(t); CHECK(drum.On(t) == (t >= 100 && drum.Count(t) != drum.Count(t - 1)) && !none.On(t)); if (t % 7 == 0) CHECK(drum.On(drum.Next(t))); }
    CHECK(beats == 1000);

    // Two men who keep one beat, 45 ticks apart in turn, strike on it for five minutes, although every hit freezes the one who lands it, and one
    // of them is thrown out of his step again and again.
    const auto twin = [](Mind& m) -> Command {
        if (m.memory.beat.every == 0) m.memory.beat = {m.now + 60, 45};                 // both wake on the same tick, so both count from the same one
        const MoveDef& cut = m.me->def.moves[0];
        if (m.moment != Moment::Free) return {};
        const Tick lands = m.now + 1 + cut.startup;
        const bool mine = m.memory.beat.Count(lands) % 2 == (m.me->id + 1) % 2;
        return m.memory.beat.On(lands) && mine && ai_detail::TakeTurn(m, cut) ? Command{CommandKind::Attack, m.toward, cut.id} : ai_detail::Face(m.toward);
    };
    EnemyDef one = Man("enemy_a", Archetype::Duelist, {Swing("move_twin_cut", 30, 20, 4, 20, 2.1f, 90, 10, 18, Telegraph::Normal)}), two = one;
    two.fighter.id = "enemy_b";
    Yard yard(5, 2);
    const FighterId a = yard.Add(one, {1.5f, 0}, twin), b = yard.Add(two, {0, 1.5f}, twin);
    yard.world.FindMutable(yard.hero)->staggerImmune = 1 << 20;
    std::map<Tick, FighterId> struck;
    for (int i = 0; i < 300 * 60; ++i) {
        if (i % 1000 == 500) yard.world.Inflict(yard.hero, i % 2000 == 500 ? a : b, 0.0f, 1.0f, "test", 37);
        yard.Step();
        for (const CombatEvent& e : yard.world.Events()) if (e.target == yard.hero) struck[yard.world.Now()] = e.attacker;
    }
    CHECK(struck.size() > 370);                              // 400 beats, some of them lost to the staggers
    const Tick from = struck.empty() ? 0 : struck.begin()->first;
    FighterId last = kNoFighter;
    Tick before = 0;
    for (const auto& [tick, who] : struck) {
        CHECK((tick - from) % 45 == 0);                      // not one tick late, after five minutes
        if (tick - before == 45) CHECK(who != last);
        last = who;
        before = tick;
    }
}

float Degrees(Vec2 a, Vec2 b) { return std::acos(std::clamp(Dot(Normalized(a), Normalized(b)), -1.0f, 1.0f)) * 57.29578f; }
void AtHisSide() {
    CombatWorld world;
    FighterDef def;
    def.id = "enemy_x";
    const FighterId foe = world.Add(HeroOf(Rank::Peasant), Team::Player, {3, -2}, {1, 0}), me = world.Add(def, Team::Enemy, {}, {1, 0}), more = world.Add(def, Team::Enemy, {}, {1, 0});
    const Fighter &hero = *world.Find(foe), &man = *world.Find(me);
    const Vec2 partner = hero.position + Vec2{0, 2};
    for (int degrees = 0; degrees < 360; degrees += 5) {
        const float turn = static_cast<float>(degrees) / 57.29578f;
        const Vec2 from{-std::sin(turn), std::cos(turn)};                               // seen from the hero, `degrees` to the left of the partner
        world.SetTransform(me, hero.position + from * 4.0f, {1, 0});
        const Vec2 spot = ai_detail::SideSpot(man, hero, partner, 60, 100, 2.2f) - hero.position;
        const float off = Degrees(spot, {0, 1}), now = degrees > 180 ? 360.0f - static_cast<float>(degrees) : static_cast<float>(degrees);
        CHECK(std::fabs(Length(spot) - 2.2f) < 1e-3f && off > 59.9f && off < 100.1f);
        if (now > 60.5f && now < 99.5f) CHECK(Degrees(spot, from) < 0.1f);              // already there: he only has to come nearer
        else CHECK(std::fabs(off - (now < 80 ? 60.0f : 100.0f)) < 0.1f);                // otherwise to the edge that is nearer ...
        if (degrees % 180 != 0) CHECK((spot.x < 0) == (degrees < 180));                  // ... on his side
    }
    // Straight before him two men take different sides, and the same one on every tick.
    world.SetTransform(me, hero.position + Vec2{0, 4}, {1, 0});
    world.SetTransform(more, hero.position + Vec2{0, 4}, {1, 0});
    const Vec2 left = ai_detail::SideSpot(man, hero, partner, 60, 100, 2) - hero.position, right = ai_detail::SideSpot(*world.Find(more), hero, partner, 60, 100, 2) - hero.position;
    CHECK(left.x * right.x < 0 && ai_detail::SideSpot(man, hero, partner, 60, 100, 2).x == ai_detail::SideSpot(man, hero, partner, 60, 100, 2).x);
    // At his back: `front` ahead of him. On one spot with him, or with a front that is where he stands, there is still an answer.
    const Vec2 back = ai_detail::SideSpot(man, hero, hero.position + hero.facing, 100, 180, 5) - hero.position;
    CHECK(Dot(back, hero.facing) < 0 && std::fabs(Length(back) - 5) < 1e-3f);
    world.SetTransform(me, hero.position, {1, 0});
    for (const Vec2 front : {partner, hero.position}) { const Vec2 spot = ai_detail::SideSpot(man, hero, front, 60, 100, 2) - hero.position; CHECK(std::fabs(Length(spot) - 2) < 1e-3f); }

    // Two grapplers beside a partner who holds the front get there and stay there.
    Yard yard(2, 2);
    const FighterId front = yard.Add(Duelist(), {2.8f, 0}, Idle);
    const auto flank = [](Mind& m) -> Command {
        if (m.moment != Moment::Free) return {};
        const Vec2 way = ai_detail::SideSpot(*m.me, *m.foe, m.world.Find(m.memory.other)->position, 60, 120, 2.2f) - m.me->position;
        return Length(way) < 0.1f ? ai_detail::Face(m.toward) : ai_detail::Walk(way * 2.0f);
    };
    for (const Vec2 at : {Vec2{4, 0.1f}, Vec2{4, -0.3f}}) { yard.Add(Grappler(), at, flank); yard.men.back().memory.other = front; }
    for (int i = 0; i < 180; ++i) yard.Step();
    for (std::size_t i = 1; i < 3; ++i) { const float off = Degrees(yard.F(yard.men[i].id).position, {1, 0}); CHECK(off > 55 && off < 125 && std::fabs(Length(yard.F(yard.men[i].id).position) - 2.2f) < 0.15f); }
    CHECK(yard.F(yard.men[1].id).position.y > 0 && yard.F(yard.men[2].id).position.y < 0);
}

void WhomToGoFor() {
    CombatWorld world;
    FighterDef def;
    def.id = "x";
    const FighterId hero = world.Add(def, Team::Player, {}, {1, 0}), friendly = world.Add(def, Team::Player, {0, 0}, {1, 0}), a = world.Add(def, Team::Enemy, {4, 0}, {1, 0}), b = world.Add(def, Team::Enemy, {-3, 0}, {1, 0});
    CHECK(ChooseTarget(world, a, hero, {}, b) == hero);
    CHECK(ChooseTarget(world, friendly, hero, {}) == b && ChooseTarget(world, friendly, hero, {}, a) == a);       // a metre nearer is not worth turning round for
    world.SetTransform(b, {-2, 0}, {1, 0});
    CHECK(ChooseTarget(world, friendly, hero, {}, a) == b);
    CHECK(ChooseTarget(world, friendly, hero, {b}, b) == a);                            // somebody else has him by now
    world.FindMutable(a)->out = true;                                                    // he has sat down
    CHECK(ChooseTarget(world, friendly, hero, {}, a) == b && ChooseTarget(world, friendly, hero, {b}, a) == kNoFighter);
}

// ---- The acceptance of DESIGN.md 8.4: two grapplers and a man without breath --------------------------------------------------------------

// [W1] puts the hold of a hook and of a rope into the core. Until that is merged the test applies the rule of DESIGN.md 3.2 itself: a hook
// holds for 90 ticks, a rope slows for 120, and for 90 ticks after either nothing does it again. It finds out by itself which of the two it has,
// so nothing has to be changed for the merge; the line it prints says which.
struct Holding {
    bool inCore;
    Phase before = Phase::Idle;
    Tick slowBefore = 0;
    Holding() {
        CombatWorld world;
        const FighterId man = world.Add(Grappler().fighter, Team::Enemy, {1.5f, 0}, {-1, 0}), hero = world.Add(HeroOf(Rank::Samurai), Team::Player, {}, {1, 0});
        world.Submit(man, {CommandKind::Attack, {-1, 0}, "move_grappler_hook"});
        for (int i = 0; i < 60; ++i) world.Step(true);
        inCore = world.Find(hero)->health < 100.0f && world.Find(hero)->phase == Phase::Held;
    }
    void After(Yard& yard) {
        if (inCore) return;
        Fighter& f = *yard.world.FindMutable(yard.hero);
        if (f.holdImmune > 0) --f.holdImmune;
        if (f.slowTicks > 0) --f.slowTicks;
        if ((before == Phase::Held && f.phase != Phase::Held) || (slowBefore > 0 && f.slowTicks == 0)) f.holdImmune = 90;
        for (const CombatEvent& e : yard.world.Events()) {
            if (e.target != f.id || e.outcome != HitOutcome::Hit || f.holdImmune > 0 || f.phase == Phase::Held || f.slowTicks > 0) continue;
            const MoveDef& move = MoveNamed(yard.F(e.attacker).def, e.moveId);
            if (move.hold > 0) { f.phase = Phase::Held; f.phaseTick = 0; f.moveIndex = -1; f.holdTicks = move.hold; f.desiredVelocity = {}; }
            f.slowTicks = move.slow;
        }
        before = f.phase;
        slowBefore = f.slowTicks;
    }
};
// `greedy`: takes every turn he can get, times the hook so that it falls when the ninety ticks are over, and pushes meanwhile.
template <bool greedy> Command Catch(Mind& m) {
    if (m.moment == Moment::Swinging) return Turn(m);
    if (m.moment != Moment::Free) return {};
    const MoveDef &hook = m.me->def.moves[0], &rope = m.me->def.moves[1], &shove = m.me->def.moves[2];
    const Fighter& foe = *m.foe;
    const Tick bound = std::max({foe.phase == Phase::Held ? foe.holdTicks - foe.phaseTick + 90 : 0, foe.slowTicks > 0 ? foe.slowTicks + 90 : 0, foe.holdImmune});
    const auto go = [&](const MoveDef& move) -> Command { m.memory.timer = m.now + ai_detail::Total(move) + (greedy ? 0 : 40 + static_cast<Tick>(m.rng.Below(20))); return {CommandKind::Attack, m.toward, move.id}; };
    if (greedy ? m.now >= m.memory.timer : ai_detail::WantsTurn(m)) {
        if (bound <= hook.startup && m.distance <= hook.range && ai_detail::TakeTurn(m, hook)) return go(hook);
        if (bound <= rope.startup && m.distance > 3 && m.distance < 6.5f && ai_detail::TakeTurn(m, rope)) return go(rope);
        if (m.distance <= shove.range + 0.2f && ai_detail::TakeTurn(m, shove)) return go(shove);
    }
    const Vec2 way = ai_detail::SideSpot(*m.me, foe, foe.position + foe.facing, 60, 120, greedy ? 1.4f : m.def.preferredRange) - m.me->position;
    return Length(way) < 0.1f ? ai_detail::Face(m.toward) : ai_detail::Walk(way);
}
void TwoGrapplers() {
    for (const bool greedy : {false, true}) {
        int most = 0, held = 0, slowed = 0, stuck = 0, holds = 0, ropes = 0, ticks = 0;
        bool inCore = false;
        for (std::uint64_t seed = 1; seed <= 40; ++seed) {
            Yard yard(seed, 2);
            Holding rule;
            inCore = rule.inCore;
            for (const Vec2 at : {Vec2{4, 1}, Vec2{-4, 1}}) yard.Add(Grappler(), at, greedy ? Catch<true> : Catch<false>);
            int bound = 0;
            Phase before = Phase::Idle;
            Tick slow = 0;
            for (int i = 0; i < 3600; ++i) {
                Fighter& hero = *yard.world.FindMutable(yard.hero);
                hero.stamina = 0.0f;                        // never the breath to tear himself loose
                hero.posture = 0.0f;                        // this is about ropes and hooks
                // He walks away as well as he can, and turns to the nearer one.
                const Fighter &a = yard.F(yard.men[0].id), &b = yard.F(yard.men[1].id);
                const Vec2 away = hero.position - (a.position + b.position) * 0.5f;
                yard.Step(seed % 2 ? Run(Length(away) > 0.01f ? Normalized(away) : Vec2{1, 0}) : Command{});
                rule.After(yard);
                const bool isHeld = hero.phase == Phase::Held, isStuck = hero.phase == Phase::Stagger || hero.phase == Phase::Broken || hero.hitstop > 0;
                held += isHeld; slowed += hero.slowTicks > 0; stuck += isStuck && !isHeld;
                bound += isHeld || isStuck;
                holds += isHeld && before != Phase::Held; ropes += hero.slowTicks > slow;
                before = hero.phase; slow = hero.slowTicks;
                ++ticks;
                CHECK(hero.phase != Phase::Held || hero.phaseTick <= 90);
            }
            most = std::max(most, bound);
        }
        std::printf("  two %s grapplers, the hold %s: in the worst of 40 minutes %.0f%% not free; on average %.0f%% held, %.0f%% staggered, %.0f%% on the rope; %d hooks, %d ropes\n", greedy ? "greedy" : "ordinary",
            inCore ? "from the core" : "by the test", most / 36.0, 100.0 * held / ticks, 100.0 * stuck / ticks, 100.0 * slowed / ticks, holds, ropes);
        CHECK(most <= 1800 && holds > 40);
    }
}

// ---- Counter and mechanics ----------------------------------------------------------------------------------------------------------

int asked[2] = {0, 0};
std::string firstState;
Command AskedFirst(const BossDef&, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId, Rng&) {
    ++asked[0];
    CHECK(memory.bossPhase == 0);
    if (world.Now() == 20) return {CommandKind::Brace, {-1, 0}, {}};
    if (world.Find(self)->phase == Phase::Brace && world.Find(self)->phaseTick == 9) memory.mechanicState = "test_ready";
    return {};
}
Command AskedSecond(const BossDef&, BrainMemory& memory, CombatWorld&, FighterId, FighterId, Rng&) {
    if (asked[1]++ == 0) CHECK(memory.step == 0);
    CHECK(memory.bossPhase == 1);
    memory.step = 7;
    return {};
}
BossDef PhasedBoss() {
    BossDef def;
    Good(LoadBoss(Parse(R"({"id":"boss_test","displayName":"甲","title":"乙","counterHint":"丙","maxHealth":200,"canBrace":true,"counter":{"from":30,"health":20,"posture":30,"halfAngle":45,"state":"test_brace"},
        "moves":[{"id":"move_test_cut","role":"strike","startup":30,"damage":5}],
        "phases":[{"healthBelow":1,"mechanic":"test_first","moves":["move_test_cut"]},{"healthBelow":0.5,"mechanic":"test_second","moves":["move_test_cut"]}]})"), def));
    return def;
}
void MechanicsAndCounters() {
    CHECK(!RegisterMechanic({}));
    CHECK(RegisterMechanic({"test_first", AskedFirst, {}, {}, {}, {}}) && RegisterMechanic({"test_second", AskedSecond, {}, {}, {}, {}}) && !RegisterMechanic({"test_first", AskedSecond, {}, {}, {}, {}}));
    CHECK(FindMechanic("test_first")->think == AskedFirst && !FindMechanic("test_firs") && !FindMechanic(""));

    Yard yard(1, 2);
    yard.AddBoss(PhasedBoss(), {6, 0});
    const Fighter& boss = yard.F(yard.bodies[0]);
    Tick heard = -1, stood = -1;
    for (int i = 0; i < 40; ++i) {
        const std::string before = yard.minds[0].mechanicState;
        yard.world.Submit(yard.hero, {});
        yard.ThinkAll();
        if (before != "test_brace" && yard.minds[0].mechanicState == "test_brace") heard = yard.world.Now() + 1;       // the engine sounds it before it steps
        yard.world.Step(true);
        if (boss.phase == Phase::Brace && stood < 0) stood = yard.world.Now();
    }
    CHECK(heard == 21 && stood == 21);                       // heard with the first tick of the stance
    CHECK(yard.minds[0].mechanicState == "test_ready");      // after that it is the brain's again
    CHECK(asked[0] == 40 && asked[1] == 0);
    // On the tick on which his health is low enough the other brain is asked, with the new phase, and the old one is not.
    yard.world.Inflict(yard.hero, boss.id, 100.0f, 0.0f, "test");
    yard.Step();
    CHECK(asked[0] == 40 && asked[1] == 1 && yard.minds[0].bossPhase == 1 && yard.minds[0].step == 7);
    yard.Step();
    CHECK(asked[1] == 2 && yard.minds[0].step == 7);         // step goes back to 0 once
    yard.world.FindMutable(boss.id)->health = 0.0f;
    for (int i = 0; i < 5; ++i) yard.Step();
    CHECK(asked[1] == 7 && yard.minds[0].bossPhase == 1);

    // The same for an ordinary enemy, while he can raise his guard and no earlier.
    BrainMemory memory;
    CombatWorld world;
    const FighterId man = world.Add(PhasedBoss().fighter, Team::Enemy, {}, {1, 0});
    const Command brace{CommandKind::Brace, {1, 0}, {}};
    ai_detail::AnnounceCounter("", world.Find(man), brace, memory);
    ai_detail::AnnounceCounter("test_brace", world.Find(man), {CommandKind::Guard, {1, 0}, {}}, memory);
    ai_detail::AnnounceCounter("test_brace", nullptr, brace, memory);
    world.FindMutable(man)->phase = Phase::Recovery;
    ai_detail::AnnounceCounter("test_brace", world.Find(man), brace, memory);
    CHECK(memory.mechanicState.empty());
    // It does not wait in the buffer either, to begin without a sound; that is only so for a stance that has one.
    CHECK(ai_detail::AnnounceCounter("test_brace", world.Find(man), brace, memory).kind == CommandKind::None && ai_detail::AnnounceCounter("", world.Find(man), brace, memory).kind == CommandKind::Brace);
    world.FindMutable(man)->phase = Phase::Guard;
    ai_detail::AnnounceCounter("test_brace", world.Find(man), brace, memory);
    CHECK(memory.mechanicState == "test_brace");
}

// Every stance is heard, not only the first: whichever way the last one has ended, and also when the next follows on the very next tick.
Command Stancer(const BossDef&, BrainMemory&, CombatWorld& world, FighterId self, FighterId, Rng&) {
    const Tick at = world.Now() % 300;
    const Command brace{CommandKind::Brace, {-1, 0}, {}};
    if (at == 20 || at == 61 || at == 141) return brace;                                // after a pause, at once after he let go, at once after a guard
    if (at == 60 || at == 270) return {CommandKind::ReleaseGuard, {}, {}};
    if (at == 80) return brace;                                                         // turns the stance that he is in: not a new one
    if (at == 140) return {CommandKind::Guard, {-1, 0}, {}};
    if (at == 170) return {CommandKind::Attack, {-1, 0}, "move_test_cut"};
    // Struck out of it on tick 100, and after the blow: he asks for it on every tick, also while he cannot raise it yet.
    return ((at >= 100 && at < 140) || (at > 170 && at < 270)) && world.Find(self)->phase != Phase::Brace ? brace : Command{};
}
void Stances() {
    CHECK(RegisterMechanic({"test_stancer", Stancer, {}, {}, {}, {}}));
    BossDef def = PhasedBoss();
    for (BossPhaseDef& phase : def.phases) phase.mechanic = "test_stancer";
    Yard yard(1, 2);
    yard.AddBoss(def, {6, 0});
    const Fighter& boss = yard.F(yard.bodies[0]);
    int heard = 0, stood = 0;
    for (int i = 0; i < 1500; ++i) {
        if (i % 300 == 40) yard.world.FindMutable(boss.id)->hitstop = 7;                 // frozen in the stance he is still in it
        if (i % 300 == 100) yard.world.Inflict(yard.hero, boss.id, 0.0f, 1.0f, "test", 12);
        const std::string before = yard.minds[0].mechanicState;
        const Phase phase = boss.phase;
        const Tick since = boss.phaseTick;
        yard.Step();
        const bool now = yard.minds[0].mechanicState == "test_brace", begins = boss.phase == Phase::Brace && (phase != Phase::Brace || boss.phaseTick < since);
        heard += now && before != "test_brace";
        stood += begins;
        CHECK((now && before != "test_brace") == begins);                               // on the same tick, every time
        CHECK(now == (boss.phase == Phase::Brace) || i % 300 == 170);                    // and gone with the stance; one tick later when he strikes out of it
    }
    std::printf("  %d stances, %d of them heard\n", stood, heard);
    CHECK(stood == 5 * 5 && heard == stood);
}

// A boss knows of the swings of his helpers and they of his, of a whole string as well as of a single blow, and also while he is between two
// blows of it. Only what both begin on the very same tick neither can see.
Command Sweeper(const BossDef&, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId, Rng& rng) {
    const Fighter& me = *world.Find(self);
    if (const MoveDef* next = ai_detail::NextInString(me)) return {CommandKind::Attack, me.facing, next->id};
    if (me.phase != Phase::Idle || world.Now() < memory.timer || ai_detail::Clashes(world, me, me.def.moves[0])) return {};
    memory.timer = world.Now() + (me.def.moves[0].next.empty() ? 120 : 170) + static_cast<Tick>(rng.Below(60));      // he pauses, so that the helpers do not only ever come after him
    return {CommandKind::Attack, me.facing, me.def.moves[0].id};
}
void BossAndHelpers() {
    CHECK(RegisterMechanic({"test_sweeper", Sweeper, {}, {}, {}, {}}));
    for (const bool whole : {false, true}) {
        int clashes = 0, blind = 0, sweeps = 0, shoves = 0;
        for (std::uint64_t seed = 1; seed <= (whole ? 40U : 20U); ++seed) {
            BossDef def;
            def.fighter = Monk().fighter;
            def.fighter.id = "boss_monk";
            if (!whole) { def.fighter.moves.resize(1); def.fighter.moves[0].next.clear(); }
            def.phases.push_back({1.0f, {"move_monk_sweep_1"}, "test_sweeper", 1.0f});
            def.roles = {BossRole::Strike, BossRole::FollowUp};
            Yard yard(seed, 4);
            yard.AddBoss(def, {2.5f, 0});
            for (const Vec2 at : {Vec2{-2, 0}, Vec2{0, 2}, Vec2{0, -2}}) yard.Add(Shover(), at, Eager);
            std::map<FighterId, Tick> began;                 // when he took his turn: the first move of a string
            Tick out[2] = {-1000, -1000};
            FighterId whose[2] = {0, 0};
            for (int i = 0; i < 60 * 60; ++i) {
                yard.Step();
                CHECK(yard.tokens.Holds(yard.bodies[0]) && yard.tokens.InUse() <= 4);
                for (const Fighter& f : yard.world.Fighters()) {
                    if (f.team == Team::Player || f.moveIndex < 0) continue;
                    if (f.phase == Phase::Startup && f.phaseTick == 0 && f.moveIndex == 0) began[f.id] = yard.world.Now();
                    if (f.phase != Phase::Active || f.hitstop > 0) continue;
                    const int kind = f.id == yard.bodies[0];
                    (kind ? sweeps : shoves) += f.phaseTick == 0;
                    if (yard.world.Now() - out[1 - kind] < 30 && f.phaseTick == 0) { ++clashes; blind += began[f.id] == began[whose[1 - kind]]; }
                    out[kind] = yard.world.Now();
                    whose[kind] = f.id;
                }
            }
        }
        std::printf("  a boss with %s and three helpers: %d sweeps, %d shoves, %d fell too near each other, %d of them begun on the same tick\n", whole ? "a string of two" : "one blow", sweeps, shoves, clashes, blind);
        CHECK(sweeps > 300 && shoves > 300 && clashes == blind && blind * 20 < sweeps);
    }
}

// Tick by tick, before, during and after a string of a boss: a shove that begins now is refused when it would fall too near one of his sweeps, and only
// then. That holds in the gap between them too, for as long as he can still go on; when he lets the string drop, nobody waits for it any more.
void InTheGap() {
    for (const bool goesOn : {true, false}) {
        CombatWorld world;
        FighterDef boss = Monk().fighter;
        boss.id = "boss_monk";
        for (MoveDef& move : boss.moves) move.hitstop = 0;
        const FighterId monk = world.Add(boss, Team::Enemy, {}, {1, 0}), shover = world.Add(Shover().fighter, Team::Enemy, {3, 0}, {1, 0});
        const Fighter& him = *world.Find(monk);
        const MoveDef& shove = world.Find(shover)->def.moves[0];
        world.Submit(monk, {CommandKind::Attack, {1, 0}, "move_monk_sweep_1"});
        world.Step(true);
        const Tick first = world.Now() + 50, second = first + 6 + 10 + 36;                 // when they fall: the numbers of the monk
        int gap = 0, refused = 0;
        for (int i = 0; i < 200; ++i) {
            const Tick from = world.Now() + 1 + shove.startup, to = from + shove.active - 1;
            const auto near = [&](Tick lands) { return from < lands + 6 - 1 + 30 && lands < to + 30; };
            const bool waits = him.phase == Phase::Recovery && him.moveIndex == 0, mayGoOn = goesOn || him.phase == Phase::Startup || him.phase == Phase::Active || (waits && him.phaseTick < 10);
            CHECK(ai_detail::Clashes(world, *world.Find(shover), shove) == (near(first) || (near(second) && mayGoOn && him.phase != Phase::Idle)));
            gap += waits;
            refused += waits && ai_detail::Clashes(world, *world.Find(shover), shove);
            if (const MoveDef* next = goesOn ? ai_detail::NextInString(him) : nullptr) world.Submit(monk, {CommandKind::Attack, {1, 0}, next->id});
            world.Step(true);
            if (him.phase == Phase::Active && him.phaseTick == 0) CHECK(world.Now() == (him.moveIndex == 0 ? first : second));
        }
        CHECK(gap == 10 && refused == 10);
    }
}

// A string that a boss shows for the first time comes slower, all of it. Whoever asks reckons with that: the boss before he begins, and the others from
// the startup of the swing he is in. For every slowness the blows fall inside the ticks that both have named.
void Slower() {
    FighterDef boss = Monk().fighter;
    boss.id = "boss_monk";
    for (MoveDef& move : boss.moves) move.hitstop = 0;
    const MoveDef shove = Shover().fighter.moves[0];
    for (const float slow : {0.5f, 1.0f, 1.1f, 1.25f, 1.33f, 2.0f, 4.0f, 9.0f}) {
        CombatWorld world;
        const FighterId monk = world.Add(boss, Team::Enemy, {}, {1, 0}), helper = world.Add(Shover().fighter, Team::Enemy, {3, 0}, {1, 0});
        const Fighter &him = *world.Find(monk), &man = *world.Find(helper);
        const float real = std::clamp(slow, 1.0f, 4.0f);
        const auto startup = [&](std::size_t i) { return static_cast<Tick>(static_cast<float>(boss.moves[i].startup) * real + 0.5f); };
        const Tick first = 1 + startup(0), second = first + 6 + 10 + startup(1);
        const std::vector<Blow> blows = ai_detail::BlowsOf(boss, boss.moves[0], first, slow);
        CHECK(blows.size() == 2 && blows[0].from == first && blows[1].from == second && blows[1].to == second + 5);
        // A circle that goes off 29 ticks before the second sweep stands in his way, and one 30 ticks before it and 30 after the first does not.
        for (const Tick at : {first + 5 + 29, first + 5 + 30, second - 30, second - 29}) {
            HazardDef circle;
            circle.warn = at;
            const HazardId id = world.AddHazard(circle);
            CHECK(ai_detail::Clashes(world, him, boss.moves[0], slow) == (at < first + 5 + 30 || at > second - 30));
            world.RemoveHazard(id);
        }
        Command go{CommandKind::Attack, {1, 0}, "move_monk_sweep_1"};
        go.slow = slow;
        world.Submit(monk, go);
        std::vector<Tick> fell;
        while (fell.size() < 2 && world.Now() < 600) {
            world.Step(true);
            if (him.phase == Phase::Active && him.phaseTick == 0) fell.push_back(world.Now());
            const Tick now = world.Now();
            if (him.phase == Phase::Startup || him.phase == Phase::Recovery) {
                const Blow close{shove.telegraph, second - 29, second - 29}, after{shove.telegraph, second + 5 + 29, second + 5 + 29}, clear{shove.telegraph, second - 33, second - 33}, past{shove.telegraph, second + 5 + 33, second + 5 + 33};
                CHECK(ai_detail::Clashes(world, man, {close}) && ai_detail::Clashes(world, man, {after}) && !ai_detail::Clashes(world, man, {past}));
                if (now > first + 5) CHECK(!ai_detail::Clashes(world, man, {clear}));
            }
            if (const MoveDef* next = ai_detail::NextInString(him)) { go.moveId = next->id; world.Submit(monk, go); }
        }
        CHECK(fell.size() == 2 && fell[0] == first && fell[1] == second);
    }
}

// [W1] In a string that is unbroken whoever stands still gets the ticks back in his recovery, as far as it is long enough. Until that is merged every
// tick is lost, and the string only has to go on without a gap. In both cases the others know when the next cut falls, from the tick on which he is
// frozen. The three cuts fall on ticks 35, 84 and 136.
template <class F> constexpr bool kCatchesUp = requires(const F& f) { f.owed; };
void Unbroken() {
    FighterDef def = Monk().fighter;
    def.moves.push_back(def.moves[1]);
    def.moves[2].id = "move_monk_sweep_3";
    def.moves[1].next = "move_monk_sweep_3";
    def.moves[1].cancelFrom = 10;
    def.moves[0].startup = 34; def.moves[0].active = 3; def.moves[0].tracking = 10;
    for (MoveDef& move : def.moves) move.unbroken = true;
    // Frozen in the first recovery, late in it, and in the startup after it: so many ticks he can make up for.
    const struct { Tick when, room; } times[] = {{40, 7}, {45, 2}, {70, 9}};
    for (const auto& time : times) for (const Tick frozen : {0, 1, 2, 3, 7, 9, 12, 30}) {
        CombatWorld world;
        const FighterId monk = world.Add(def, Team::Enemy, {}, {1, 0}), helper = world.Add(Shover().fighter, Team::Enemy, {3, 0}, {1, 0});
        const Fighter& him = *world.Find(monk);
        world.Submit(monk, {CommandKind::Attack, {1, 0}, def.moves[0].id});
        world.Step(true);
        std::vector<Tick> fell;
        std::vector<std::pair<Tick, Tick>> let;              // on this tick a shove would have been let in, to fall on that one
        while (fell.size() < 3 && world.Now() < 400) {
            if (world.Now() == time.when) world.FindMutable(monk)->hitstop = frozen;
            for (const Tick ahead : {1, 10, 25, 37}) if (!ai_detail::Clashes(world, *world.Find(helper), {{Telegraph::Unparryable, world.Now() + ahead, world.Now() + ahead}})) let.push_back({world.Now(), world.Now() + ahead});
            if (const MoveDef* next = ai_detail::NextInString(him)) world.Submit(monk, {CommandKind::Attack, {1, 0}, next->id});
            world.Step(true);
            if (him.phase == Phase::Active && him.phaseTick == 0 && him.hitstop == 0) fell.push_back(world.Now());
        }
        const Tick late = kCatchesUp<Fighter> ? std::max(frozen - time.room, 0) : frozen;
        CHECK(fell.size() == 3 && fell[0] == 35 && fell[1] == 84 + (time.when == 70 ? frozen : late) && fell[2] == 136 + late);
        CHECK(let.size() > 25);                             // the rule does not simply refuse everything
        for (const auto& [asked, at] : let) for (const Tick blow : fell) CHECK(std::abs(at - blow) >= 30 || asked >= blow || (asked < time.when && frozen > 0));
    }
}

// The same with real blows: whatever the first two cuts of a duelist meet, all three of them come, on ticks 34, 65 and 104. And a boss whom the player cuts
// into loses no blow of his string, although the ticks he stood still may carry him past the end of a short recovery at once.
void StringsThatMeetSomebody() {
    FighterDef duelist;
    duelist.id = "enemy_duelist";
    duelist.maxHealth = duelist.maxPosture = 1000;
    const Tick numbers[3][3] = {{34, 3, 6}, {22, 3, 8}, {28, 4, 52}};
    for (int i = 0; i < 3; ++i) {
        MoveDef cut;
        cut.id = "move_cut_" + std::to_string(i + 1);
        cut.startup = numbers[i][0]; cut.active = numbers[i][1]; cut.recovery = numbers[i][2];
        cut.damage = 1; cut.postureDamage = 18; cut.hitstop = 5; cut.range = 2.2f;
        if (i < 2) { cut.unbroken = true; cut.next = "move_cut_" + std::to_string(i + 2); }
        duelist.moves.push_back(cut);
    }
    FighterDef hero = HeroOf(Rank::Samurai, 100000.0f);
    hero.maxPosture = hero.maxStamina = 100000.0f;
    const Vec2 right{1, 0}, left{-1, 0};
    enum class Meets { Nobody, Body, Guard, Parry };
    const auto play = [&](const Meets meets, int cutAt) {
        CombatWorld world;
        const FighterId man = world.Add(duelist, Team::Enemy, {}, right), player = world.Add(hero, Team::Player, {meets == Meets::Nobody ? 9.0f : 1.5f, 0}, left);
        const Fighter& him = *world.Find(man);
        std::vector<Tick> fell;
        std::vector<HitOutcome> met;
        world.Submit(man, {CommandKind::Attack, right, "move_cut_1"});
        for (int i = 0; i < 200; ++i) {
            if (const MoveDef* next = ai_detail::NextInString(him)) world.Submit(man, {CommandKind::Attack, right, next->id});
            if (meets == Meets::Guard && i == 1) world.Submit(player, {CommandKind::Guard, left, {}});
            if (meets == Meets::Parry && him.phase == Phase::Startup && him.action.startup - him.phaseTick == 2) world.Submit(player, {CommandKind::Guard, left, {}});
            if (meets == Meets::Parry && him.phase == Phase::Active && him.hitstop == 0) world.Submit(player, {CommandKind::ReleaseGuard, {}, {}});
            if (i == cutAt) world.Submit(player, {CommandKind::Attack, left, "move_player_katana_thrust"});
            const Phase before = him.phase;
            world.Step(false);
            if (him.phase == Phase::Active && before != Phase::Active) fell.push_back(i);
            for (const CombatEvent& e : world.Events()) if (e.attacker == man) met.push_back(e.outcome);
        }
        return std::pair{fell, met};
    };
    for (const Meets meets : {Meets::Nobody, Meets::Body, Meets::Guard, Meets::Parry}) {
        const auto [fell, met] = play(meets, -1);
        const HitOutcome wanted = meets == Meets::Body ? HitOutcome::Hit : meets == Meets::Guard ? HitOutcome::Blocked : HitOutcome::Parried;
        CHECK((fell == std::vector<Tick>{34, 65, 104}) && met == std::vector<HitOutcome>(meets == Meets::Nobody ? 0 : 3, wanted));
    }
    duelist.maxPosture = 5000;                               // nothing staggers him any more
    int broken = 0;
    for (int at = 0; at < 100; ++at) broken += play(Meets::Body, at).first.size() != 3;
    CHECK(broken == 0);
}

// ---- Several bodies, one bar ----------------------------------------------------------------------------------------------------------

const std::string kTwins = R"({"id":"boss_twins","displayName":"望","title":"双刀","counterHint":"换着弹","maxHealth":660,"maxPosture":260,"postureRegenPerSecond":3,"staggerTicks":18,"brokenTicks":130,"moveSpeed":3.8,
    "moves":[{"id":"move_twin_cut","role":"strike","startup":40,"tracking":28,"active":4,"recovery":50,"range":2.1,"arcDegrees":90,"damage":10,"postureDamage":18},
             {"id":"move_twin_fill","role":"special","startup":34,"tracking":22,"active":5,"recovery":44,"lunge":5,"damage":16,"postureDamage":28,"telegraph":"charge"}],
    "members":[{"id":"boss_saku","displayName":"朔","beside":[0,-1.5],"moves":[{"id":"move_saku_grasp","role":"special","startup":40,"tracking":26,"active":5,"recovery":50,"range":1.6,"arcDegrees":40,"damage":12,"postureDamage":20,"telegraph":"unparryable"}]},
               {"id":"boss_nozomi","displayName":"望","beside":[1,1.5],"moveSpeed":4.1}],
    "phases":[{"healthBelow":1,"mechanic":"test_still","moves":["move_twin_cut","move_twin_fill"]},{"healthBelow":0.6,"mechanic":"test_still","moves":["move_twin_cut"]},{"healthBelow":0.3,"mechanic":"test_still","moves":["move_twin_cut","move_saku_grasp"]}]})";
Command Still(const BossDef&, BrainMemory&, CombatWorld&, FighterId, FighterId, Rng&) { return {}; }
const BossDef& Twins() {
    static const BossDef twins = [] { CHECK(RegisterMechanic({"test_still", Still, {}, {}, {}, {}})); BossDef def; Good(LoadBoss(Parse(kTwins), def)); return def; }();
    return twins;
}
struct Pair : Yard {
    FighterId saku, nozomi;
    explicit Pair(std::uint64_t seed = 1, const BossDef& def = Twins()) : Yard(seed, 2) { AddBoss(def, {2, 0}); saku = bodies[0]; nozomi = bodies[1]; }
    void Same() { CHECK(F(saku).health == F(nozomi).health && F(saku).posture == F(nozomi).posture); }
    // Harm as a blow does it: from the hero, with its event, in the middle of a step as far as the bars can tell.
    void Hurt(FighterId who, float damage, float posture) { world.Inflict(hero, who, damage, posture, "test"); }
    int Count(HitOutcome outcome) const { int n = 0; for (const CombatEvent& e : world.Events()) n += e.outcome == outcome; return n; }
};

void OneBar() {
    const BossDef& def = Twins();
    CHECK(def.members.size() == 2 && def.members[0].fighter.moves.size() == 3 && def.members[1].fighter.moves.size() == 2 && def.members[1].roles.size() == 2 && def.members[0].roles[2] == BossRole::Special);
    CHECK(def.members[0].fighter.maxHealth == 660 && def.members[0].fighter.brokenTicks == 130 && def.members[0].fighter.moveSpeed == 3.8f && def.members[1].fighter.moveSpeed == 4.1f && def.members[0].displayName == "朔" && def.members[0].fighter.parryWindow == 0);
    {   // `beside` is seen from the marker: this one looks along -y, so what is ahead of it lies at -y and its left at +x.
        CombatWorld world;
        const std::vector<FighterId> ids = AddBoss(world, def, {10, 10}, {0, -5});
        CHECK(ids.size() == 2 && world.Find(ids[0])->def.id == "boss_saku" && Length(world.Find(ids[0])->position - Vec2{8.5f, 10}) < 1e-4f && Length(world.Find(ids[1])->position - Vec2{11.5f, 9}) < 1e-4f && world.Find(ids[1])->facing.y == -1 && world.Find(ids[0])->team == Team::Enemy);
        CHECK(AddBoss(world, Data().gonzo, {1, 2}, {1, 0}).size() == 1 && world.Fighters().back().def.id == "boss_gonzo" && world.Fighters().back().position.y == 2);
        CHECK(BossBody(Data().gonzo, world) == &world.Fighters().back() && BossBody(def, world)->id == ids[0] && !BossBody(PhasedBoss(), world));
    }

    Pair p;
    p.Step();
    p.Hurt(p.saku, 30, 20);
    p.Step(); p.Same();
    CHECK(p.F(p.nozomi).health == 630 && p.F(p.nozomi).posture > 19.8f && p.F(p.nozomi).posture <= 20);
    p.Hurt(p.saku, 10, 5); p.Hurt(p.nozomi, 20, 7); p.Hurt(p.saku, 1, 0);                    // three blows between two thoughts add up
    p.Step(); p.Same();
    CHECK(p.F(p.saku).health == 599 && p.F(p.saku).posture > 31.7f && p.F(p.saku).posture <= 32);
    // Two bodies do not get their posture back twice as fast: 3 in a second. While both are staggered it stands still.
    p.world.FindMutable(p.saku)->phase = p.world.FindMutable(p.nozomi)->phase = Phase::Idle;
    p.Step();
    const float before = p.F(p.saku).posture;
    for (int i = 0; i < 120; ++i) { p.Step(); p.Same(); }
    CHECK(std::fabs(before - p.F(p.saku).posture - 6.0f) < 0.05f);

    // Broken together, for the same 130 ticks, and reported once.
    p.Hurt(p.nozomi, 0, 250);
    p.ThinkAll();
    CHECK(p.F(p.saku).phase == Phase::Broken && p.F(p.nozomi).phase == Phase::Broken);
    int ticks = 0, reports = 0;
    for (; ticks < 1000 && p.F(p.saku).phase == Phase::Broken; ++ticks) { p.Step(); reports += p.Count(HitOutcome::PostureBroken); CHECK((p.F(p.saku).phase == Phase::Broken) == (p.F(p.nozomi).phase == Phase::Broken)); }
    CHECK(ticks == 130 && reports == 1 && p.F(p.nozomi).phase == Phase::Idle);
    p.Step(); p.Same();
    CHECK(p.F(p.nozomi).posture == 0);

    // Beaten while he is broken, a man stands frozen for a moment, and with him the other: neither wakes before the other.
    p.Hurt(p.saku, 0, 300);
    for (ticks = 0; ticks < 1000; ++ticks) {
        p.Step();
        if (p.F(p.saku).phase != Phase::Broken && p.F(p.nozomi).phase != Phase::Broken) break;
        CHECK(p.F(p.saku).phase == p.F(p.nozomi).phase);
        if (ticks % 40 == 20) p.world.FindMutable(ticks == 20 ? p.saku : p.nozomi)->hitstop = 9;
    }
    CHECK(ticks > 130 + 2 * 9 && ticks < 130 + 4 * 9);

    // Two blows that together are enough, though neither is: one report, for one of them.
    p.Step();
    p.Hurt(p.saku, 0, 140); p.Hurt(p.nozomi, 0, 130);
    p.ThinkAll();
    CHECK(p.F(p.saku).phase == Phase::Broken && p.F(p.nozomi).phase == Phase::Broken);
    p.world.Step(true);
    CHECK(p.Count(HitOutcome::PostureBroken) == 1);
}

void FallTogether() {
    for (const int way : {0, 1, 2}) {
        Pair p;
        p.Step();
        p.Hurt(p.nozomi, 600, 0);
        p.Step();
        CHECK(BossBody(p.boss, p.world) && BossBody(p.boss, p.world)->health == 60 && p.minds[0].bossPhase >= 1 && p.minds[1].bossPhase == p.minds[0].bossPhase);
        p.Step();
        CHECK(p.minds[0].bossPhase == 2 && p.minds[1].bossPhase == 2);                    // both have moved on, on the same tick
        // One blow that is too much, two that are too much together, or the engine that drains one of them.
        if (way == 0) p.Hurt(p.saku, 100, 0);
        else if (way == 1) { p.Hurt(p.saku, 40, 0); p.Hurt(p.nozomi, 35, 0); }
        else p.world.FindMutable(p.nozomi)->health = 0;
        CHECK(way == 2 || BossBody(p.boss, p.world));                                     // until the next thought one of them still stands
        int killed = 0;
        for (int i = 0; i < 5; ++i) { p.Step(); killed += p.Count(HitOutcome::Killed); }
        CHECK(p.F(p.saku).phase == Phase::Dead && p.F(p.nozomi).phase == Phase::Dead && p.F(p.saku).health == 0 && p.F(p.nozomi).health == 0 && !BossBody(p.boss, p.world));
        CHECK(killed == 1);                                                              // one boss, one victory
        p.Step();
        CHECK(p.F(p.saku).phase == Phase::Dead && p.Count(HitOutcome::Killed) == 0);
    }
    // The one who caused it is named, also when only the sum of two blows did it.
    Pair p;
    p.Step();
    p.Hurt(p.saku, 330, 0); p.Hurt(p.nozomi, 331, 0);
    p.Step();
    const auto last = std::find_if(p.world.Events().begin(), p.world.Events().end(), [](const CombatEvent& e) { return e.outcome == HitOutcome::Killed; });
    CHECK(last != p.world.Events().end() && last->target == p.nozomi && last->attacker == p.hero && last->moveId == "test");
}

void OneLeaves() {
    Pair p;
    EnemyDef helper = Shover();
    p.Add(helper, {-3, 0}, Idle);
    p.Step();
    CHECK(p.tokens.InUse() == 1 && p.tokens.Holds(p.saku));                              // the two of them have one turn between them
    p.Hurt(p.nozomi, 500, 40);
    p.Step();
    ai_detail::LeaveFight(p.world, p.saku);                  // the first one, in whose name the bars and the turn are kept
    for (int i = 0; i < 200; ++i) p.Step();
    CHECK(p.F(p.saku).phase == Phase::Dead && p.F(p.saku).out && p.F(p.nozomi).health == 160 && p.F(p.nozomi).phase == Phase::Idle);
    CHECK(BossBody(p.boss, p.world) && BossBody(p.boss, p.world)->id == p.nozomi && p.tokens.InUse() == 1);
    p.Hurt(p.nozomi, 60, 0);
    p.Step();
    CHECK(p.F(p.nozomi).health == 100 && p.F(p.saku).health == 0 && p.F(p.saku).phase == Phase::Dead);
    p.Hurt(p.nozomi, 100, 0);
    for (int i = 0; i < 70; ++i) p.Step();
    p.tokens.Expire(p.world.Now());                          // otherwise whoever asks next does this
    CHECK(!BossBody(p.boss, p.world) && p.tokens.InUse() == 0);
    ai_detail::LeaveFight(p.world, p.nozomi);                // nothing to leave any more
    CHECK(!p.F(p.nozomi).out);
}

// The whole fight, against the common brain, which plays every body that has none of its own: real blows, real freezes, real falls.
void WholeFight() {
    CHECK(RegisterMechanic({"test_common", nullptr, {}, {}, {}, {}}));
    std::string text = kTwins;
    for (std::size_t at; (at = text.find("test_still")) != std::string::npos;) text.replace(at, 10, "test_common");
    BossDef def;
    CHECK(Good(LoadBoss(Parse(text), def)));
    int won = 0, both = 0;
    std::set<FighterId> struckBy;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Pair p(seed, def);
        const std::string* const moves[] = {&Kit(Rank::Samurai).light, &Kit(Rank::Samurai).thrust, &Kit(Rank::Samurai).heavy};
        float dealt = 0;
        int killed = 0, breaks = 0, phase = 0;
        std::set<FighterId> atOnce;                          // whom the last blow has struck, when it struck more than one
        for (int i = 0; i < 300 * 60 && BossBody(p.boss, p.world); ++i) {
            const Fighter& foe = p.F(p.bodies[static_cast<std::size_t>(i / 90) % 2]);
            const Vec2 to = foe.position - p.Hero().position;
            p.world.Submit(p.hero, i % 11 == 0 && seed % 3 == 0 ? Guard(to) : Length(to) > 2.0f ? Run(to) : Cut(to, *moves[static_cast<std::size_t>(i / 200) % 3]));
            p.ThinkAll();
            p.Same();                                        // after the thoughts and before the step: always one bar
            CHECK((p.F(p.saku).phase == Phase::Broken) == (p.F(p.nozomi).phase == Phase::Broken) && p.minds[0].bossPhase == p.minds[1].bossPhase && p.minds[0].bossPhase >= phase);
            phase = p.minds[0].bossPhase;
            p.world.Step(true);
            std::set<FighterId> hit;
            for (const CombatEvent& e : p.world.Events()) {
                if (e.target == p.hero) { if (e.damage > 0) struckBy.insert(e.attacker); continue; }
                dealt += e.damage; killed += e.outcome == HitOutcome::Killed; breaks += e.outcome == HitOutcome::PostureBroken;
                hit.insert(e.target);
            }
            both += hit.size() == 2;
            if (hit.size() == 2) atOnce = hit; else if (!hit.empty()) atOnce.clear();
        }
        p.Step();
        for (const CombatEvent& e : p.world.Events()) if (e.target != p.hero) { killed += e.outcome == HitOutcome::Killed; }
        won += !BossBody(p.boss, p.world);
        CHECK(killed == 1 || (killed == 2 && atOnce.size() == 2));                               // the core reports each body that one sweep ends
        CHECK(phase == 2 && breaks > 0 && dealt > 659.9f && dealt < 760.0f);       // the last blow may be more than was left
    }
    std::printf("  twins with one bar: %d of 12 fights to the end, %d steps in which both were struck\n", won, both);
    CHECK(won == 12 && both > 0 && struckBy.size() == 2);
}

// The same seed gives the same fight, with every rule of this file in play.
void Twice() {
    std::string first;
    for (int time = 0; time < 2; ++time) {
        Pair p(77);
        p.tokens.SetCapacity(4);
        p.Add(Monk(), {-2, 0}, Eager); p.Add(Shover(), {0, 2}, Eager); p.Add(Grappler(), {0, -3}, Catch<false>); p.Add(Duelist(), {-3, 3}, Eager);
        std::string all;
        for (int i = 0; i < 3600; ++i) {
            p.Step(i % 50 < 10 ? Cut({1, 0}, Kit(Rank::Samurai).light) : Run({i % 100 < 50 ? 0.3f : -0.3f, 0.1f}));
            for (const CombatEvent& e : p.world.Events()) all += std::to_string(e.tick) + e.moveId + std::to_string(static_cast<int>(e.outcome));
            for (const Fighter& f : p.world.Fighters()) { char text[64]; std::snprintf(text, sizeof text, "%a %a %a;", static_cast<double>(f.position.x), static_cast<double>(f.position.y), static_cast<double>(f.health)); all += text; }
        }
        CHECK(time == 0 || all == first);
        first = all;
    }
}

}  // namespace

int main() {
    HowMany();
    OneString();
    BeforeItLeavesHisHand();
    Grapplers();
    OneStepsIn();
    ApartByRule();
    Circles();
    ApartInAFight();
    OnTheBeat();
    AtHisSide();
    WhomToGoFor();
    TwoGrapplers();
    MechanicsAndCounters();
    Stances();
    BossAndHelpers();
    InTheGap();
    Slower();
    Unbroken();
    StringsThatMeetSomebody();
    OneBar();
    FallTogether();
    OneLeaves();
    WholeFight();
    Twice();
    return Report("test_ai_base");
}
