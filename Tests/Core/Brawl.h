#pragma once
// A crowd in which everybody does something at random, with pots, kegs, covers and volleys, for trying boons in every combination: nothing that one of them
// sets off in another may go on for ever, grow with time or multiply without bound. Nobody in this crowd means anything by what he does.
#include "Bots.h"
#include "Chapter3.h"
#include <functional>
#include <map>

namespace brawl {
using namespace room;

using Set = std::vector<std::string>;

inline const FighterDef& Body(const std::string& id) {
    static const std::map<std::string, FighterDef> all = [] {
        std::map<std::string, FighterDef> defs;
        for (const std::string& text : {ReadData("enemies/chapter3.json"), ReadData("enemies/chapter2.json"), ReadData("enemies/chapter1.json")}) { const JsonValue json = Parse(text); for (const JsonValue& one : json.Find("enemies")->array) { EnemyDef def; Good(LoadEnemy(one, def)); defs[def.fighter.id] = def.fighter; } }
        return defs;
    }();
    return all.at(id);
}
// Who fights, and against whom. The first kWeak of the crowd are as strong as in the game and replaced when they fall; the others never fall.
struct Stage {
    const RunContent& content;
    const char* chapter;
    FighterDef hero;                            // with health enough for every scene to last
    KitDef kit;
    std::vector<std::string> crowd;
    bool parries = false;                       // he strikes less, and a blow that is about to land meets a guard that has just gone up
    std::string newFrom = {};                   // only sets with a boon that belongs to this chapter; empty: all sets
    bool plants = false;                        // he does something with the banner twice a second: plants it, pulls it out, or holds the key until it is given up
    std::vector<FighterDef> men = {};           // who answers his orders: then he gives one every two seconds, and never runs out of them
};
constexpr int kWeak = 4;
constexpr float kNeverFalls = 1.0e6f;

struct Brawl {
    double dealt = 0, early = 0, late = 0;      // health all enemies lost; in the first third, in the last
    bool fell = false;
    int most = 0, fires = 0, kills = 0, parries = 0, planted = 0, given = 0;         // events in one step, hazards at one time
    float biggest = 0;                          // the largest blow of his, in times of what the move itself does
    std::string how;                            // which one that was
    bool quiet = false; int after = 0;          // when everybody stands still, everything ends, and after how many steps
};

inline Brawl Scene(const Stage& stage, const Set& boons, std::uint64_t seed, int ticks) {
    RunState run; run.chapterId = stage.chapter; run.boons = boons; run.health = 1100; run.coins = 500;
    BoonEffects effects(stage.content, run);
    CombatWorld w; Rng rng(seed); Brawl r;
    const bool pays = std::find(boons.begin(), boons.end(), "boon_ferry_coin") != boons.end();
    const FighterDef& hero = stage.hero;
    w.Add(hero, Team::Player, {0, 0}, {1, 0});
    const auto enter = [&](const std::string& id, bool weak) { FighterDef def = Body(id); if (!weak) def.maxHealth = kNeverFalls; const Vec2 at{rng.Unit() * 10 - 5, rng.Unit() * 10 - 5}; return w.Add(def, Team::Enemy, at, at * -1.0f); };
    for (std::size_t i = 0; i < stage.crowd.size(); ++i) enter(stage.crowd[i], i < kWeak);
    for (const Vec2 at : {Vec2{3, 0}, Vec2{-2, 3}, Vec2{-1, -4}}) { PropDef cover; cover.at = at; cover.radius = 0.7f; cover.tag = "cover"; w.AddProp(cover); }
    std::vector<std::string> names; for (const FighterDef& man : stage.men) names.push_back(man.id);
    if (!names.empty()) w.TakeBaton(0, 100000, names);
    effects.EnterRoom(w, 0);
    std::vector<float> health; std::vector<bool> counted; int held = 0;
    const auto look = [&](bool late, bool early) {
        r.most = std::max(r.most, static_cast<int>(w.Events().size())); r.fires = std::max(r.fires, static_cast<int>(w.Hazards().size()));
        double now = 0;
        for (const Fighter& f : w.Fighters()) {
            const std::size_t id = static_cast<std::size_t>(f.id);
            if (id < health.size() && f.team == Team::Enemy) now += static_cast<double>(health[id] - f.health);
            CHECK(std::isfinite(f.health) && std::isfinite(f.posture) && std::isfinite(f.stamina) && std::isfinite(f.position.x) && f.health >= 0 && f.stamina >= 0 && f.posture >= 0);
        }
        r.dealt += now; if (early) r.early += now; if (late) r.late += now;
        for (const CombatEvent& e : w.Events()) {
            r.parries += e.outcome == HitOutcome::Parried && e.target == 0;
            r.kills += e.outcome == HitOutcome::Killed && e.target != 0;
            if (e.attacker != 0) continue;
            for (const MoveDef& m : hero.moves) if (m.id == e.moveId && m.damage > 0 && e.damage / m.damage > r.biggest) { r.biggest = e.damage / m.damage; r.how = m.id; }
        }
    };
    for (int tick = 0; tick < ticks; ++tick) {
        Fighter& me = *w.FindMutable(0);
        if (tick % 160 == 0) me.health = me.def.maxHealth;                                  // he is well and nearly dead in turn, and whoever can pay for his life has to
        if (tick % 160 == 80) me.health = std::min(me.health, 0.3f * me.def.maxHealth);
        if (tick % 160 == 140 && pays) me.health = 1;
        r.fell = r.fell || me.phase == Phase::Dead;
        if (tick % 150 == 20) for (int i = 0; i < 2; ++i) { PropDef keg; keg.kind = PropKind::Keg; keg.at = {rng.Unit() * 8 - 4, rng.Unit() * 8 - 4}; keg.radius = 0.35f; keg.hits = 1; keg.damage = 30; keg.postureDamage = 50; keg.blast = {3.0f, 0, 60, 0.0f}; keg.tag = "keg"; w.AddProp(keg); }
        if (tick % 200 == 60) { HazardDef lane; lane.lane = true; lane.from = {-9, me.position.y + 1.6f}; lane.to = {9, me.position.y + 1.6f}; lane.radius = 1.0f; lane.warn = 40; lane.active = 20; lane.damage = 24; lane.postureDamage = 34; lane.telegraph = Telegraph::Projectile; lane.blockOnly = true; lane.cause = "volley"; w.AddHazard(lane); }
        int weak = 0; for (const Fighter& f : w.Fighters()) weak += f.team == Team::Enemy && f.def.maxHealth < kNeverFalls && f.phase != Phase::Dead;
        if (weak < kWeak && tick % 20 == 0 && w.Fighters().size() < 90) enter(stage.crowd[0], true);
        const Vec2 mine = w.Find(0)->position;
        const Fighter* near = nullptr;
        for (const Fighter& f : w.Fighters()) if (f.team == Team::Enemy && f.phase != Phase::Dead && (!near || Length(f.position - mine) < Length(near->position - mine))) near = &f;
        const bool orders = !names.empty() && tick % 120 >= 30 && tick % 120 < 60 && w.Orders()->kind == OrderKind::None;      // half a second for it, and he does nothing else
        if (orders) { Command c; c.kind = CommandKind::Order; c.order = static_cast<OrderKind>(1 + tick / 120 % 3); c.direction = near->position - mine; w.Submit(0, c); }
        for (const Fighter& f : w.Fighters()) {
            if (orders && f.id == 0) continue;
            if (const OrderMan* task = w.OrderOf(f.id)) {                                      // his men do what they were sent for
                const Fighter* whom = w.Find(task->whom);
                w.Submit(f.id, {tick % 2 ? CommandKind::Guard : CommandKind::Move, (whom ? whom->position : mine) - f.position, {}});
                continue;
            }
            if (f.phase == Phase::Dead || f.out || f.team != (f.id == 0 ? Team::Player : Team::Enemy) || rng.Below(f.id != 0 ? 12 : stage.parries ? 24 : 6)) continue;
            Command c; const std::uint32_t roll = rng.Below(20);
            c.direction = f.id == 0 ? near->position - mine : mine - f.position;
            if (f.id == 0) {
                c.kind = roll < 3 ? CommandKind::Move : roll < 12 ? CommandKind::Attack : roll < 15 ? CommandKind::Dodge : roll < 16 ? CommandKind::Guard : CommandKind::Brace;
                const KitDef& kit = stage.kit; c.moveId = roll < 7 ? kit.light : roll < 10 ? kit.thrust : kit.heavy;
                for (const Prop& p : w.Props()) if (p.def.kind == PropKind::Pot && Length(p.position - mine) < 2.4f && roll < 12) { c.kind = CommandKind::Attack; c.moveId = kit.light; c.direction = p.position - mine; }
            } else {
                c.kind = roll < 6 ? CommandKind::Move : roll < 19 ? CommandKind::Attack : CommandKind::Guard;
                const MoveDef& move = f.def.moves[rng.Below(static_cast<std::uint32_t>(f.def.moves.size()))];
                c.moveId = move.id; if (move.blast.radius > 0.0f) c.distance = Length(c.direction);
            }
            w.Submit(f.id, c);
        }
        if (stage.parries) for (const Fighter& f : w.Fighters()) {
            if (f.team != Team::Enemy || f.phase != Phase::Startup || f.action.startup - f.phaseTick != 5 || Length(f.position - mine) > 3.0f) continue;
            w.Submit(0, {CommandKind::Guard, f.position - mine, {}});
            break;
        }
        if (stage.plants) {
            if (held > 0) --held; else if (rng.Below(25) == 0) held = rng.Below(2) ? 45 : 1;
            if (held > 0) w.Submit(0, {CommandKind::Plant, {}, {}});
        }
        health.clear(); for (const Fighter& f : w.Fighters()) health.push_back(f.health);
        w.Step(true);
        std::vector<WorldEvent> come; for (const WorldEvent& e : w.WorldEvents()) { r.given += e.kind == WorldEventKind::OrderGiven; if (e.kind == WorldEventKind::ManComes) come.push_back(e); }
        for (const WorldEvent& e : come) if (const auto man = std::find_if(stage.men.begin(), stage.men.end(), [&](const FighterDef& def) { return def.id == e.id; }); man != stage.men.end()) (void)w.AddOrdered(*man, e.thing, e.at);
        for (const WorldEvent& e : w.WorldEvents()) r.planted += e.kind == WorldEventKind::BannerPlanted;
        look(tick >= ticks * 2 / 3, tick < ticks / 3);
    }
    // Everybody lets go. What burns burns out, what flies lands, the dead burst half a second after they fell, and then nothing happens any more.
    for (const Fighter& f : w.Fighters()) w.Submit(f.id, {CommandKind::ReleaseGuard, {}, {}});
    int still = 0;
    for (int tick = 0; tick < (stage.men.empty() ? 900 : 1500) && still < 90; ++tick) {      // an order takes its time
        w.Step(true); still = w.Events().empty() && w.Hazards().empty() && w.Projectiles().empty() ? still + 1 : 0; ++r.after; }
    r.quiet = still == 90;
    return r;
}

inline const char* NameOf(const RunContent& content, const std::string& id) { return Boon(content, id).name.c_str(); }
inline std::string Names(const RunContent& content, const Set& set) { std::string all; for (const std::string& id : set) all += (all.empty() ? "" : " + ") + std::string(NameOf(content, id)); return all; }

// What a boon needs comes with it, as in a run.
inline Set With(const RunContent& content, const Set& wanted) {
    Set all;
    const std::function<void(const std::string&)> add = [&](const std::string& id) { if (std::find(all.begin(), all.end(), id) != all.end()) return; for (const std::string& need : Boon(content, id).requires_) add(need); all.push_back(id); };
    for (const std::string& id : wanted) add(id);
    return all;
}

// Every two and every three boons together, and all of them; what came of the worst of it.
struct Together { std::size_t sets = 0; int most = 0, fires = 0, after = 0; double grows = 0, times = 0, parries = 0, planted = 0, given = 0; float biggest = 0; bool quiet = true; };
inline Together TryAll(const Stage& stage, const Shard& shard, int ticks) {
    constexpr int kSeeds = 4;
    std::vector<Brawl> bare; for (int s = 1; s <= kSeeds; ++s) bare.push_back(Scene(stage, {}, static_cast<std::uint64_t>(s), ticks));
    for (const Brawl& r : bare) CHECK(r.dealt > 0 && r.quiet);

    std::vector<Set> sets; const std::vector<BoonDef>& boons = stage.content.boons; const std::size_t n = boons.size();
    const auto add = [&](Set set) { if (std::any_of(set.begin(), set.end(), [&](const std::string& id) { return Boon(stage.content, id).fromChapterId == stage.newFrom || stage.newFrom.empty(); })) sets.push_back(std::move(set)); };
    for (std::size_t a = 0; a < n; ++a) for (std::size_t b = a + 1; b < n; ++b) { add({boons[a].id, boons[b].id}); for (std::size_t c = b + 1; c < n; ++c) add({boons[a].id, boons[b].id, boons[c].id}); }
    if (stage.newFrom.empty()) CHECK(sets.size() == n * (n - 1) / 2 + n * (n - 1) * (n - 2) / 6);
    struct Line { double times; const Set* set; Brawl r; };
    std::vector<Line> lines;
    for (std::size_t job = 0; job < sets.size(); ++job) if (shard.Owns(static_cast<int>(job))) {
        const int s = static_cast<int>(job / static_cast<std::size_t>(shard.count)) % kSeeds;
        const Brawl r = Scene(stage, With(stage.content, sets[job]), static_cast<std::uint64_t>(s + 1), ticks);
        lines.push_back({r.dealt / bare[static_cast<std::size_t>(s)].dealt, &sets[job], r});
    }
    Set all; for (const BoonDef& b : boons) all.push_back(b.id);
    if (shard.Owns(0)) lines.push_back({Scene(stage, all, 1, ticks).dealt / bare[0].dealt, &all, Scene(stage, all, 1, ticks)});
    Together sum; int &most = sum.most, &fires = sum.fires, &after = sum.after; int fell = 0; double& grows = sum.grows; const Line* grown = &lines[0]; const Line* blow = &lines[0]; bool& quiet = sum.quiet; int parries = 0, planted = 0, given = 0;
    for (const Line& line : lines) { most = std::max(most, line.r.most); fires = std::max(fires, line.r.fires); after = std::max(after, line.r.after); fell += line.r.fell; parries += line.r.parries; planted += line.r.planted; given += line.r.given; if (const double g = line.r.late / std::max(line.r.early, 1.0); g > grows) { grows = g; grown = &line; } if (line.r.biggest > blow->r.biggest) blow = &line; if (!line.r.quiet) std::printf("  goes on: %s\n", Names(stage.content, *line.set).c_str()); quiet = quiet && line.r.quiet; }
    std::printf("  %zu sets of two and three: at most %d events in a step, %d fires and fuses at a time; everything over %d steps after the last command; he fell in %d; the biggest blow %.2f times its move (%s, %s)\n", lines.size(), most, fires, after, fell, static_cast<double>(blow->r.biggest), Names(stage.content, *blow->set).c_str(), blow->r.how.c_str());
    std::printf("  the last third brings at most %.2f times the damage of the first (%s)\n", grows, Names(stage.content, *grown->set).c_str());
    if (shard.Owns(0)) { const Line& every = lines.back(); std::printf("  all %zu: %.2f times the damage of no boon, %d events in a step, biggest blow %.2f, last third over first %.2f\n", n, every.times, every.r.most, static_cast<double>(every.r.biggest), every.r.late / every.r.early); }
    sum.planted = static_cast<double>(planted) / static_cast<double>(lines.size());
    sum.given = static_cast<double>(given) / static_cast<double>(lines.size());
    if (!stage.men.empty()) std::printf("  %.1f orders in a scene\n", sum.given);
    if (stage.plants) std::printf("  the banner planted %.1f times in a scene\n", sum.planted);
    if (stage.parries) std::printf("  %.1f parries in a scene\n", static_cast<double>(parries) / static_cast<double>(lines.size()));
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.times > b.times; });
    for (std::size_t i = 0; i < 5; ++i) std::printf("  %5.2f times the damage of no boon: %s\n", lines[i].times, Names(stage.content, *lines[i].set).c_str());
    sum.sets = lines.size() - (shard.Owns(0) ? 1 : 0); sum.biggest = blow->r.biggest; sum.times = lines[0].times; sum.parries = static_cast<double>(parries) / static_cast<double>(lines.size());
    return sum;
}

}  // namespace brawl
