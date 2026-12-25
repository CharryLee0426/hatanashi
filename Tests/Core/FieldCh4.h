#pragma once
// The room of chapter 3 with the people of chapter 4 in it, on both sides: whom everybody goes for, who sits, who changes sides. Everybody thinks with his own brain.
#include "../../Source/HataCore/Private/AiShared.h"
#include "BotsCh3.h"
#include "Chapter4.h"

namespace ch4 {
using namespace room;
using career::Has;

inline const EnemyDef& Foe(const std::string& id) { return IsNew4(id) ? Enemy4(id) : ch3::Foe(id); }

// What the engine does before it asks a brain: whom this body goes for (ChooseTarget), and nobody is asked for one who sits or gets up.
struct Field : career::Field {
    std::map<FighterId, FighterId> goesFor;
    Field(const career::Place& place, std::uint64_t seed, const FighterDef& hero, int attackers) : career::Field(place, seed, hero, attackers) {
        thinker = [](Sim& s, Actor& a) { return static_cast<Field&>(s).Ask(a); };
    }
    Command Ask(Actor& a) {
        const Fighter& me = *world.Find(a.id);
        if (!world.Seated(a.id).empty()) return {};
        std::vector<FighterId> taken;
        if (me.team == Team::Player) for (const auto& [who, whom] : goesFor) if (who != a.id && world.Find(who)->team == Team::Player && InFight(*world.Find(who))) taken.push_back(whom);
        FighterId& target = goesFor.try_emplace(a.id, kNoFighter).first->second;
        target = ChooseTarget(world, a.id, player, taken, target);
        return ThinkEnemy(a.def, a.memory, world, a.id, target, tokens, rng);
    }
    FighterId Join(const std::string& id, Vec2 at, Team side = Team::Enemy, EncounterDirector* shapes = nullptr) {
        EnemyDef def = Foe(id);
        if (shapes) shapes->Shape(def.fighter);
        enemies.push_back({world.Add(def.fighter, side, at, side == Team::Enemy ? Hero().position - at : at - Hero().position), def, {}});
        return enemies.back().id;
    }
    Vec2 WhereTheyComeIn(bool late) {
        if (free.empty()) free = place.spawns;
        std::size_t best = 0;
        if (late) { for (std::size_t i = 1; i < free.size(); ++i) if (Length(free[i] - Hero().position) > Length(free[best] - Hero().position)) best = i; }
        else while (best + 1 < free.size() && Length(free[best] - Hero().position) < 6.0f) ++best;
        const Vec2 at = free[best] + Vec2{dice.Unit() - 0.5f, dice.Unit() - 0.5f};
        free.erase(free.begin() + static_cast<std::ptrdiff_t>(best));
        return at;
    }
    void Enter(const std::string& id, bool late, EncounterDirector* shapes = nullptr) { Join(id, WhereTheyComeIn(late), Team::Enemy, shapes); }
    int Standing() const { int n = 0; for (const Fighter& f : world.Fighters()) n += f.team == Team::Enemy && !f.out && f.phase != Phase::Dead; return n; }
};

// The hatamoto of chapter 4: 130 health, a parry window of 11 ticks, and his banner.
inline FighterDef Bearer(float health = 0.0f) { FighterDef hero = HeroIn(Four().content, "ch4", Rank::Hatamoto); if (health > 0) hero.maxHealth = health; return hero; }

// An open place with the marks that ARCHITECTURE.md 13.1 asks for in this room. Nobody has built one yet. The player comes in from -x.
inline career::Place PlaceFor(const std::string& id) {
    career::Place place;
    place.edge = 11.0f;
    place.start = {-9, 0};
    place.spawns = career::Ring(place.edge);
    const auto stone = [&](float x, float y) { place.covers.push_back({{x, y}, career::kBundle, 0}); };
    if (Has(RoomOf4(id).ground, "cover")) { stone(3, 5.5f); stone(3, -5.5f); stone(-3.5f, 6.5f); }
    if (Has(RoomOf4(id).ground, "hide")) place.points = {{"hide", 0, {7, 6}, {-1, 0}, 1}, {"hide", 1, {7, -6}, {-1, 0}, 1}, {"hide", 2, {9.5f, 0}, {-1, 0}, 1}};
    if (id == "room_ch4_red_camp") place.points.push_back({"banner", 0, {3, 0}, {-1, 0}, 0.3f});
    if (id == "room_ch4_ferry") {
        place.points = {{"boat", 0, {-8, 0}, {-1, 0}, 1.0f}, {"post", 0, {-3.2f, 1.6f}, {1, 0}, 1}, {"post", 1, {-3.2f, -1.6f}, {1, 0}, 1}};
        for (int i = 0; i < 6; ++i) place.points.push_back({"queue", i, {-9.5f, -2.5f + static_cast<float>(i)}, {-1, 0}, 0.5f});
    }
    return place;
}

// The flag field of 4.3 without its horses and carts: a flat place with the banner in the middle.
inline const career::Place& Ground4() { static const career::Place place = [] { career::Place p; p.edge = 15.0f; p.start = {-9, 0}; p.spawns = career::Ring(p.edge); return p; }(); return place; }

}  // namespace ch4
