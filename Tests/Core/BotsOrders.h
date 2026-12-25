#pragma once
// A room in which the orders of chapter 5 are given: it does with the events of Orders.cpp what the engine has to do (ARCHITECTURE.md 14.3), and it keeps everybody apart
// but those who walk off. Above it the test player who gives orders.
#include "FieldCh4.h"

namespace orders {
using namespace room;

// The general: the kit of the hatamoto with 140 health, the banner and the baton.
inline FighterDef General(float health = 0.0f, bool baton = true) {
    const std::vector<KitDef>& kits = Data().kits;
    FighterDef hero = ApplyKit(Data().player, *KitFor(kits, Rank::Taisho), true, Rank::Taisho, true, baton);
    if (health > 0.0f) hero.maxHealth = health;
    return hero;
}
inline const std::vector<std::string>& Nine() {
    static const std::vector<std::string> nine{"ally_toothless", "ally_yahei", "ally_saburota", "ally_matsukichi", "ally_choshichi", "ally_genkichi", "ally_sahei", "ally_tomekichi", "ally_kogo"};
    return nine;
}
inline Command Orders(OrderKind kind, Vec2 aim = {}) { Command c; c.kind = CommandKind::Order; c.order = kind; c.direction = aim; return c; }

struct Field : ch4::Field {
    std::vector<WorldEvent> told;                                                // every event of the orders since the beginning
    std::vector<FighterId> came;
    bool late = false;                                                           // the engine never brings anybody
    float half = 0.0f;                                                           // above 0: a bridge along x, so wide to either side
    int more = 0;                                                                // FightPlan::extraAttackers, the risk of a door
    Field(const career::Place& place, std::uint64_t seed, const FighterDef& hero, int left = 5, std::vector<std::string> men = Nine()) : ch4::Field(place, seed, hero, 2) {
        if (left >= 0) world.TakeBaton(player, left, std::move(men));
    }
    const Baton& Mine() const { return *world.Orders(); }
    void Go(const Command& hero = {}) {
        tokens.SetCapacity(AttackersAllowed(world, more));
        ch3::StepRoom(*this, hero);
        for (const Fighter& f : world.Fighters()) if (half > 0 && std::fabs(f.position.y) > half - f.def.radius) world.SetTransform(f.id, {f.position.x, std::clamp(f.position.y, f.def.radius - half, half - f.def.radius)}, f.facing);
        for (const WorldEvent& e : world.WorldEvents()) {
            const bool mine = e.kind == WorldEventKind::OrderGiven || e.kind == WorldEventKind::OrderWasted || e.kind == WorldEventKind::ManComes || e.kind == WorldEventKind::ManGoes || e.kind == WorldEventKind::ManRetires || e.kind == WorldEventKind::AllyFell;
            if (mine) told.push_back(e);
            if (e.kind != WorldEventKind::ManComes || late) continue;
            Vec2 at = e.at;
            if (Length(at) > edge - 0.5f) at = Normalized(at) * (edge - 0.5f);
            const EnemyDef& def = Enemy4(e.id);
            const FighterId id = world.AddOrdered(def.fighter, e.thing, at);
            if (id != kNoFighter) { enemies.push_back({id, def, {}}); came.push_back(id); }
        }
    }
    void Wait(int ticks, const Command& hero = {}) { for (int i = 0; i < ticks; ++i) Go(hero); }
    // Presses the key, and sees to it that the order is given.
    void Give(OrderKind kind, Vec2 aim = {}) { Go(Orders(kind, aim)); Wait(20); }
    int Told(WorldEventKind kind, std::string_view id = {}) const { return static_cast<int>(std::count_if(told.begin(), told.end(), [&](const WorldEvent& e) { return e.kind == kind && (id.empty() || e.id == id); })); }
    const Fighter& Of(FighterId id) const { return *world.Find(id); }
    int Bodies() const { int n = 0; for (const Fighter& f : world.Fighters()) n += f.phase != Phase::Dead && !f.out; return n; }
};

}  // namespace orders
