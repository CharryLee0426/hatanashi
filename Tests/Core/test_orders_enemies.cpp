// Every enemy against every order, DESIGN.md 2.6 and 3.7: whom a volley stops, who can be held and what he does then, whose blows end in a bundle. He stands there and does
// nothing but give the order, so what he loses says what the men take off him. The table is in ARCHITECTURE.md 14.2.
#include "BotsOrders.h"
#include <initializer_list>
using namespace orders;

namespace {

career::Place Wide() { career::Place place; place.edge = 18.0f; place.start = {0, 0}; place.spawns = career::Ring(place.edge); place.points = {{"hide", 0, {8, 4}, {-1, 0}, 1}, {"hide", 1, {8, -4}, {-1, 0}, 1}, {"hide", 2, {-6, 5}, {1, 0}, 1}}; return place; }
const career::Place& Ground() { static const career::Place place = Wide(); return place; }

struct Outcome { float lost = 0, dealt = 0; int held = 0, ticks = 0, fell = 0, wasted = 0, stopped = 0, hits = 0, atMen = 0, atHim = 0, back = 0; };
constexpr int kSeeds = 20, kWatched = 360;

// Two of them eight metres ahead. The order is given on a tick of its own in every seed, so that it meets them at whatever they are at.
Outcome Meet(const std::string& id, OrderKind kind, bool walks) {
    Outcome out;
    for (std::uint64_t seed = 1; seed <= kSeeds; ++seed) {
        Field s(Ground(), seed, General(100000)); s.Join(id, {8, 1.2f}); s.Join(id, {8, -1.2f});
        for (const FighterId foe : {1, 2}) { Fighter& f = *s.world.FindMutable(foe); f.def.maxHealth = f.health = 10000; }
        Rng dice(seed * 77 + 5); const Tick at = 40 + static_cast<Tick>(dice.Below(120));
        const auto idle = [&](int i) { return walks ? Run(Vec2{(i / 45) % 2 ? 0.3f : -0.3f, 0.5f}) : Command{}; };
        for (int i = 0; i < at; ++i) s.Go(idle(i));
        int tries = 0;
        if (kind != OrderKind::None) for (; s.Told(WorldEventKind::OrderGiven) == 0 && tries < 600; ++tries) s.Go(s.Hero().action.kind == CommandKind::Order && s.Hero().phase == Phase::Startup ? Command{} : Orders(kind, s.Of(1).position + s.Of(2).position - s.Hero().position * 2.0f));
        const float before = s.Hero().health, foes = s.Of(1).health + s.Of(2).health;
        for (int i = 0; i < kWatched; ++i) {
            s.Go(idle(i)); ++out.ticks;
            for (const FighterId foe : {1, 2}) for (const FighterId man : s.came) out.held += s.Of(man).holding == foe;
            for (const CombatEvent& e : s.world.Events()) { if (e.attacker == 1 || e.attacker == 2) ++(e.target == s.player ? out.atHim : out.atMen); out.hits += e.attacker == s.player && e.damage > 0; }
            for (const WorldEvent& e : s.world.WorldEvents()) out.stopped += e.kind == WorldEventKind::PropHit && e.id == "shield" && e.who != s.player;
        }
        out.lost += before - s.Hero().health; out.dealt += foes - s.Of(1).health - s.Of(2).health;
        s.Wait(240);
        out.fell += s.Told(WorldEventKind::AllyFell); out.wasted += s.Told(WorldEventKind::OrderWasted); out.back += s.Told(WorldEventKind::ManGoes);
    }
    return out;
}

}  // namespace

int main() {
    std::printf("  health lost in six seconds, standing still, by two of a kind      | volley: balls that hit of 40, wasted | charge: held, men fallen, wasted of 20 | shield: stopped, men fallen, wasted\n");
    for (const char* id : {"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger", "enemy_archer", "enemy_musketeer", "enemy_shield_bearer", "enemy_duelist", "enemy_ambusher", "enemy_grappler", "enemy_bomber", "enemy_monk", "enemy_drummer"}) {
        const Outcome none = Meet(id, OrderKind::None, false), volley = Meet(id, OrderKind::Volley, false), charge = Meet(id, OrderKind::Charge, false), shield = Meet(id, OrderKind::Shield, false);
        const auto each = [](float x) { return static_cast<double>(x) / kSeeds; };
        std::printf("  %-24s none %5.1f  volley %5.1f  charge %5.1f  shield %5.1f | %2d, %2d | %3d%%, %2d, %2d | %2d, %2d, %2d\n", id, each(none.lost), each(volley.lost), each(charge.lost), each(shield.lost), volley.hits, volley.wasted,
            charge.held * 50 / charge.ticks, charge.fell, charge.wasted, shield.stopped, shield.fell, shield.wasted);
        const std::string_view who = id;
        const auto is = [&](std::initializer_list<std::string_view> names) { return std::find(names.begin(), names.end(), who) != names.end(); };
        const bool hides = who == "enemy_ambusher", bundle = who == "enemy_shield_bearer", runs = who == "enemy_charger", tears = is({"enemy_grappler", "enemy_bomber"});
        // Balls: everybody in the open, nobody behind his bundle, nobody who hides. The grappler is about to jump away, or behind the other one.
        CHECK(hides || bundle ? volley.hits == 0 && volley.wasted == kSeeds : volley.hits >= (who == "enemy_grappler" ? 12 : 32));
        // Held: whoever is there and does not run. Then they have little left for the player, but for what was in the air already.
        CHECK(hides ? charge.held == 0 && charge.wasted == kSeeds : runs ? charge.fell >= 10 && charge.wasted >= 5 : charge.held * 50 >= charge.ticks * 55 && charge.fell == 0 && charge.wasted == 0);
        if (!hides && !runs && !is({"enemy_musketeer", "enemy_drummer"})) CHECK(charge.lost <= none.lost * 0.6f);
        // Bundles: against blades and arrows, until each has stopped two; hooks, pots and spears at a run strike them down.
        CHECK(runs || tears ? shield.fell >= 30 && shield.wasted >= 15 && shield.lost >= none.lost * 0.9f : shield.fell == 0 && shield.wasted == 0);
        if (!hides && !runs && !tears && !is({"enemy_musketeer", "enemy_drummer"})) CHECK(shield.lost <= none.lost * 0.65f && shield.stopped >= 40);
        CHECK(charge.back + charge.fell == 2 * kSeeds && shield.back + shield.fell == 2 * kSeeds);              // nobody is left standing about
    }
    return Report("orders_enemies");
}
