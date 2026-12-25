// Two against seven with every rule at once and random orders for hundreds of thousands of ticks. Nobody may be stuck, nothing may run
// below zero or be told twice or not at all, and the same seed must give the same fight, bit by bit.
#include "Precise.h"
#include "Check.h"
#include "Hash.h"
#include <map>
#include <set>
using namespace hata;

namespace {

constexpr Tick kHold = 90, kSlow = 120, kDown = 110;

MoveDef Move(const char* id, Tick startup, Tick active, Tick recovery, float range, float arc, float damage, float posture, Telegraph telegraph = Telegraph::Normal) {
    MoveDef m; m.id = id; m.startup = startup; m.active = active; m.recovery = recovery; m.range = range; m.arcDegrees = arc; m.damage = damage; m.postureDamage = posture; m.telegraph = telegraph;
    m.tracking = startup / 2; m.cancelFrom = recovery / 2;
    return m;
}
// All of them can do everything, so that every pair of rules meets sooner or later.
std::vector<MoveDef> Everything() {
    std::vector<MoveDef> all{
        Move("cut_1", 14, 3, 6, 2.0f, 80, 3.1f, 8.3f), Move("cut_2", 12, 3, 8, 2.0f, 80, 3.3f, 8.7f), Move("cut_3", 18, 4, 30, 2.1f, 80, 4.3f, 12.1f), Move("press", 24, 14, 30, 1.2f, 100, 4.7f, 17.0f, Telegraph::Heavy),
        Move("sweep", 26, 6, 20, 3.4f, 240, 4.1f, 11.0f, Telegraph::Undodgeable), Move("hook", 20, 6, 26, 2.6f, 26, 2.3f, 9.1f, Telegraph::Unparryable), Move("rope", 18, 2, 24, 7.0f, 10, 0.0f, 6.0f, Telegraph::Projectile),
        Move("ball", 20, 2, 30, 18.0f, 10, 7.7f, 21.0f, Telegraph::Projectile), Move("throw", 22, 2, 30, 7.0f, 10, 6.1f, 19.0f, Telegraph::Unparryable), Move("rush", 26, 20, 30, 1.2f, 60, 6.3f, 14.0f, Telegraph::Charge),
        Move("cannon", 40, 3, 40, 8.0f, 30, 7.9f, 18.0f, Telegraph::Heavy), Move("shove", 16, 4, 20, 1.4f, 90, 2.1f, 10.1f), Move("plant", 20, 60, 20, 1.0f, 10, 0.0f, 0.0f, Telegraph::None)};
    const auto of = [&](const char* id) -> MoveDef& { for (MoveDef& m : all) if (m.id == id) return m; std::abort(); };
    of("cut_1").next = "cut_2"; of("cut_2").next = "cut_3"; of("cut_1").unbroken = of("cut_2").unbroken = true;
    of("press").lunge = 3.1f; of("press").push = 2; of("press").keepsGuard = true; of("press").guardOpen = 12; of("sweep").innerRadius = 1.5f; of("hook").hold = kHold;
    of("rope").slow = kSlow; of("rope").projectileSpeed = 14.3f; of("ball").projectileSpeed = 60; of("ball").blockOnly = of("ball").harmsAll = true; of("ball").blockScale = 1.8f;
    of("throw").blast = {2.3f, 20, 45, 5}; of("rush").lunge = 6.7f; of("cannon").breaks = 2; of("cannon").harmsAll = true; of("shove").push = 2.3f; of("plant").keepsGuard = true;
    return all;
}
FighterDef One(int kind) {
    FighterDef d; d.id = "one_" + std::to_string(kind); d.maxHealth = 60.0f + 11.3f * static_cast<float>(kind); d.maxPosture = 50.0f + 9.7f * static_cast<float>(kind); d.canBrace = true; d.moves = Everything();
    d.heavyParry = 1.6f; d.brokenTicks = 70; d.staggerImmunity = 40;
    if (kind % 3 == 0) { d.cover = {0.7f, 3}; d.guardPostureScale = 0.3f; d.guardFullFrom = 15; }
    if (kind % 3 == 1) d.counter = {8, 6.1f, 17.0f, 60};
    if (kind % 2 == 0) d.downTicks = kDown;
    return d;
}

struct Tally final : CombatHooks {
    std::map<HitOutcome, long> blows; std::map<WorldEventKind, long> world; std::map<Phase, long> phases; long fromGround = 0, parryUnbroken = 0, slow = 0, pushed = 0, aimed = 0, bouts = 0;
    std::size_t heard = 0; long applied = 0;
    void OnStart(CombatWorld&, const Fighter&, Action&) override {}
    void OnContact(CombatWorld&, Contact&) override { ++applied; }
    void AfterStep(CombatWorld&, const std::vector<Contact>& contacts) override {
        for (const Contact& c : contacts) { fromGround += c.hazard >= 0 && c.result != HitOutcome::Miss; parryUnbroken += c.outcome == HitOutcome::Parried && c.result == HitOutcome::Parried && c.attacker >= 0 && c.moveIndex >= 0 && c.moveIndex < 2; }
    }
    void OnWorldEvent(CombatWorld&, const WorldEvent&) override { ++heard; }
};

Vec2 Somewhere(Rng& rng, float size) { const float x = rng.Unit() * size, y = rng.Unit() * size; return {x, y}; }

void Begin(CombatWorld& w, Rng& rng, Tally& tally) {
    w = CombatWorld(); w.SetHooks(&tally); ++tally.bouts;
    for (int i = 0; i < 9; ++i) { const Vec2 at = Somewhere(rng, 9), facing = Somewhere(rng, 1) - Vec2{0.5f, 0.5f}; w.Add(One(i), i < 2 ? Team::Player : Team::Enemy, at, facing); w.FindMutable(i)->undying = i == 4; }
    PropDef p; p.tag = "cart"; p.at = Somewhere(rng, 9); w.AddProp(p); p.hits = 4; p.tag = "bundle"; p.at = Somewhere(rng, 9); w.AddProp(p);
    p.kind = PropKind::Rack; p.hits = 0; p.posture = 40; p.tag = "rack"; p.at = Somewhere(rng, 9); w.AddProp(p);
    for (int i = 0; i < 2; ++i) { PropDef k; k.kind = PropKind::Keg; k.radius = 0.35f; k.hits = 1; k.damage = 7; k.postureDamage = 20; k.blast = {3, 0, 60, 0}; k.tag = "keg"; k.at = Somewhere(rng, 9); w.AddProp(k); }
}

void Orders(CombatWorld& w, Rng& rng, Tally& tally) {
    const std::uint32_t count = static_cast<std::uint32_t>(w.Fighters().size());
    for (std::uint32_t i = 0; i < count; ++i) {
        if (rng.Below(5)) continue;
        const FighterId id = static_cast<FighterId>(i);
        Vec2 toward = w.Find(static_cast<FighterId>(rng.Below(count)))->position - w.Find(id)->position;
        if (rng.Below(6) == 0) toward = Somewhere(rng, 1) - Vec2{0.5f, 0.5f};
        const std::uint32_t roll = rng.Below(20);
        Command c{CommandKind::Move, toward, {}};
        if (roll >= 6) c.kind = roll < 13 ? CommandKind::Attack : roll < 15 ? CommandKind::Dodge : roll < 17 ? CommandKind::Guard : roll < 18 ? CommandKind::Brace : CommandKind::ReleaseGuard;
        if (c.kind == CommandKind::Attack) c.moveId = w.Find(id)->def.moves[rng.Below(static_cast<std::uint32_t>(w.Find(id)->def.moves.size()))].id;
        if (c.kind == CommandKind::Guard || c.kind == CommandKind::Brace) { const Vec2 aim = DefenceAim(w, id, toward, c.kind == CommandKind::Brace); tally.aimed += aim.x != toward.x || aim.y != toward.y; c.direction = aim; }
        if (c.kind == CommandKind::Attack && rng.Below(6) == 0) c.moveId = "rush";                     // or hardly anybody would run into a spear
        c.distance = rng.Unit() * 9.0f;
        w.Submit(id, c);
    }
    // What brains and the engine do between two steps.
    const FighterId any = static_cast<FighterId>(rng.Below(count));
    if (rng.Below(40) == 0) { HazardDef h; h.lane = true; h.from = Somewhere(rng, 9); h.to = Somewhere(rng, 9); h.radius = 1; h.warn = 30; h.active = 20; h.damage = 3; h.postureDamage = 14; h.blockScale = 3; h.blockOnly = true; h.telegraph = Telegraph::Projectile; h.cause = "volley"; h.owner = any; w.AddHazard(h); }
    if (rng.Below(150) == 0) { HazardDef h; h.from = Somewhere(rng, 9); h.radius = 1.5f; h.active = 120; h.every = 30; h.damage = 1; h.cause = "fire"; w.AddHazard(h); }
    if (rng.Below(150) == 0) w.Raise(any, 0.4f);
    if (rng.Below(700) == 0) w.SetTeam(any, w.Find(any)->team == Team::Player ? Team::Enemy : Team::Player);
    if (rng.Below(900) == 0 && InFight(*w.Find(any))) w.FindMutable(any)->out = true;
    if (rng.Below(300) == 0 && !w.Props().empty()) { const PropId prop = w.Props()[rng.Below(static_cast<std::uint32_t>(w.Props().size()))].id; if (rng.Below(2)) w.LandProp(prop, Somewhere(rng, 9)); else w.RemoveProp(prop); }
    const std::vector<Projectile> shots = w.Projectiles();
    for (const Projectile& p : shots) if (rng.Below(30) == 0) w.RemoveProjectile(p.id, rng.Unit());
}

std::uint64_t Crowd(std::uint64_t seed, int ticks, bool check, Tally& tally) {
    Hash hash; Rng rng(seed); CombatWorld w; Begin(w, rng, tally);
    std::vector<int> held(9, 0), down(9, 0), slow(9, 0), still(9, 0);
    for (int tick = 0; tick < ticks; ++tick) {
        int sides[2] = {0, 0}; for (const Fighter& f : w.Fighters()) sides[f.team == Team::Player] += InFight(f) || f.phase == Phase::Down;
        if (!sides[0] || !sides[1] || w.Now() > 5000) { Begin(w, rng, tally); for (auto* counts : {&held, &down, &slow, &still}) counts->assign(9, 0); }
        Orders(w, rng, tally);
        const std::vector<Fighter> was = w.Fighters(); const std::vector<Prop> things = w.Props();
        tally.heard = 0;
        w.Step(true);
        hash.Add(w.Now()); for (const Projectile& p : w.Projectiles()) { hash.Add(p.id); hash.Add(p.position); }
        for (const Prop& p : w.Props()) { hash.Add(p.id); hash.Add(p.position); hash.Add(p.hitsLeft); hash.Add(p.worn); hash.Add(p.fuseEnds); } for (const Hazard& h : w.Hazards()) { hash.Add(h.id); hash.Add(h.age); hash.Add(h.def.from); }
        for (const Fighter& f : w.Fighters()) { hash.Add(f.position); hash.Add(f.facing); hash.Add(f.desiredVelocity); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina); hash.Add(static_cast<std::int32_t>(f.phase)); hash.Add(f.phaseTick); hash.Add(f.hitstop); hash.Add(f.moveIndex); hash.Add(f.slowTicks); hash.Add(f.holdImmune); hash.Add(f.owed); hash.Add(f.coverHits); }
        for (const CombatEvent& e : w.Events()) { hash.Add(static_cast<std::int32_t>(e.outcome)); hash.Add(e.attacker); hash.Add(e.target); hash.Add(e.damage); hash.Add(e.moveId); } for (const WorldEvent& e : w.WorldEvents()) { hash.Add(static_cast<std::int32_t>(e.kind)); hash.Add(e.who); hash.Add(e.thing); hash.Add(e.at); }
        if (!check) continue;

        CHECK(tally.heard == w.WorldEvents().size());                                          // everything is passed on, once
        std::vector<float> lost(9, 0.0f); std::vector<int> killed(9, 0), wentDown(9, 0), raised(9, 0);
        for (const CombatEvent& e : w.Events()) {
            ++tally.blows[e.outcome]; CHECK(e.tick == w.Now() && e.target >= 0 && e.attacker != e.target && !e.moveId.empty() && e.damage >= 0 && e.outcome != HitOutcome::Miss);
            lost[static_cast<std::size_t>(e.target)] += e.damage; killed[static_cast<std::size_t>(e.target)] += e.outcome == HitOutcome::Killed;
        }
        std::set<std::pair<int, std::int32_t>> once;
        for (const WorldEvent& e : w.WorldEvents()) {
            ++tally.world[e.kind]; CHECK(e.tick == w.Now());
            if (e.kind == WorldEventKind::WentDown) ++wentDown[static_cast<std::size_t>(e.who)];
            if (e.kind == WorldEventKind::Raised) ++raised[static_cast<std::size_t>(e.who)];
            if (e.kind == WorldEventKind::PropBroken || e.kind == WorldEventKind::HazardStruck || e.kind == WorldEventKind::HazardWarned) { CHECK(once.insert({static_cast<int>(e.kind), e.thing}).second); if (e.kind == WorldEventKind::PropBroken) CHECK(!w.FindProp(e.thing)); }
        }
        for (std::size_t i = 0; i < 9; ++i) {
            const Fighter& f = w.Fighters()[i]; const Fighter& old = was[i]; ++tally.phases[f.phase]; tally.slow += f.slowTicks > 0; tally.pushed += f.pushTicks > 0;
            CHECK(f.hitstop >= 0 && f.phaseTick >= 0 && f.staggerImmune >= 0 && f.holdImmune >= 0 && f.slowTicks >= 0 && f.pushTicks >= 0 && f.owed >= 0 && f.coverHits >= 0 && f.holdTicks >= 0);
            CHECK(f.health >= 0 && f.health <= f.def.maxHealth && f.posture >= 0 && f.posture <= f.def.maxPosture && f.stamina >= 0 && f.stamina <= f.def.maxStamina && std::isfinite(f.position.x) && std::isfinite(f.position.y) && std::fabs(Length(f.facing) - 1.0f) < 1e-4f);
            CHECK((f.phase == Phase::Dead || f.phase == Phase::Down) == (f.health == 0)); CHECK((f.phase == Phase::Held) == (f.heldBy != kNoFighter));
            if (raised[i] == 0) CHECK(std::fabs(old.health - f.health - lost[i]) < 1e-3f);          // no harm that is not told of
            const bool lay = old.phase == Phase::Down || old.phase == Phase::Dead, lies = f.phase == Phase::Down || f.phase == Phase::Dead;
            if (raised[i] == 0) CHECK(killed[i] == (!lay && lies ? 1 : 0)); CHECK(wentDown[i] == (f.phase == Phase::Down && (!lay || raised[i])));
            CHECK(!(old.phase == Phase::Dead) || f.phase == Phase::Dead); if (f.out) CHECK(lost[i] == 0);
            held[i] = f.phase == Phase::Held ? held[i] + 1 : 0; down[i] = f.phase == Phase::Down ? down[i] + 1 : 0; slow[i] = f.slowTicks > 0 ? slow[i] + 1 : 0; still[i] = f.hitstop > 0 ? still[i] + 1 : 0;
            CHECK(held[i] <= kHold + 60 && down[i] <= kDown + 60 && slow[i] <= kSlow + 120 && still[i] <= 60);       // the hitstop of blows that meet him meanwhile comes on top
            if (f.phase == Phase::Held) CHECK(InFight(*w.Find(f.heldBy)) || w.Find(f.heldBy)->health == 0 || w.Find(f.heldBy)->out);
            int shields = 0; for (const Prop& p : w.Props()) shields += p.def.kind == PropKind::Cover && p.def.carrier == f.id; CHECK(shields == (f.coverHits > 0 && InFight(f)));
        }
        for (const Hazard& h : w.Hazards()) CHECK(h.age > 0 && h.age < h.def.warn + h.def.active);
        for (const Prop& p : w.Props()) CHECK(p.id > 0 && p.hitsLeft >= 0 && (p.circle < 0 || (w.FindHazard(p.circle) && w.FindHazard(p.circle)->def.from.x == p.def.at.x && p.fuseEnds > w.Now())) && (p.falls == 0 || p.falls > w.Now()));
        for (const Prop& p : things) if (!w.FindProp(p.id)) {                                   // nothing disappears in silence
            bool heard = p.def.carrier != kNoFighter && p.def.kind == PropKind::Cover && !InFight(*w.Find(p.def.carrier));
            for (const WorldEvent& e : w.WorldEvents()) heard = heard || (e.kind == WorldEventKind::PropBroken && e.thing == p.id) || (e.kind == WorldEventKind::HazardStruck && e.thing == p.circle);
            CHECK(heard);
        }
        CHECK(w.Props().size() < 40 && w.Hazards().size() < 40 && w.Projectiles().size() < 40);
    }
    return hash.value;
}

}  // namespace

int main() {
    Tally tally, again;
    for (int job = 0; job < 8; ++job) {
        const std::uint64_t seed = 20261001ull + static_cast<std::uint64_t>(job), first = Crowd(seed, 60000, true, tally), second = Crowd(seed, 60000, false, again);
        CHECK(first == second && first != Crowd(seed + 100, 300, false, again));
        if (job == 0) { std::printf("hash 0x%016llx\n", static_cast<unsigned long long>(first)); CHECK(first == 0xd2de841a3a1ca942ull); }          // see test_combat_determinism.cpp
    }
    std::printf("bouts %ld, ground %ld, unbroken %ld, slow %ld, pushed %ld, aimed %ld\n", tally.bouts, tally.fromGround, tally.parryUnbroken, tally.slow, tally.pushed, tally.aimed);
    for (const auto& [outcome, times] : tally.blows) std::printf("  outcome %d: %ld\n", static_cast<int>(outcome), times);
    for (const auto& [kind, times] : tally.world) std::printf("  world event %d: %ld\n", static_cast<int>(kind), times);
    for (int i = 1; i < 9; ++i) CHECK(tally.blows[static_cast<HitOutcome>(i)] > 10);            // it was a fight in which everything happened
    for (const WorldEventKind kind : {WorldEventKind::PropHit, WorldEventKind::PropBroken, WorldEventKind::PotKicked, WorldEventKind::HazardWarned, WorldEventKind::HazardStruck, WorldEventKind::TeamChanged, WorldEventKind::WentDown, WorldEventKind::Raised}) CHECK(tally.world[kind] > 3);
    for (int i = 0; i < 12; ++i) CHECK(tally.phases[static_cast<Phase>(i)] > 100);
    CHECK(tally.fromGround > 50 && tally.parryUnbroken > 3 && tally.slow > 200 && tally.pushed > 200 && tally.aimed > 200 && tally.applied > 1000);
    return Report("combat_crowd");
}
