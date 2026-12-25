// The simulated room of Room.h must keep the promises that every other result rests on.
#include "Bots.h"
namespace {
using namespace room;

// The room must do what the engine promises: nobody stands in a wall or, unless he dodges, in another body, and the spear tip
// stops Gonzo. It pushes bodies apart once per tick, so somebody squeezed against the palisade overlaps for a moment. That
// must stay rare.
void Solid() {
    int pairs = 0, squeezed = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Sim s(seed, 3, HeroOf(Rank::Peasant, 1.0e5f), {-8, 0}); s.posts.push_back({{0, 0}, 0.4f});
        s.AddGonzo({4, 0}); s.AddRing({kSwarmer, kSwarmer, kCharger}, 3.0f);
        for (int i = 0; i < 40 * 60; ++i) {
            s.Step(Lure(s));
            const auto& fighters = s.world.Fighters();
            for (std::size_t a = 0; a < fighters.size(); ++a) {
                const Fighter& f = fighters[a];
                if (f.phase == Phase::Dead) continue;
                CHECK(Length(f.position) <= s.edge - f.def.radius + 0.001f);
                for (std::size_t b = a + 1; b < fighters.size(); ++b) {
                    if (!Sim::Bump(f, fighters[b])) continue;
                    const float share = Length(f.position - fighters[b].position) / (f.def.radius + fighters[b].def.radius);
                    CHECK(share > 0.4f);
                    ++pairs; squeezed += share < 0.8f;
                }
            }
            if (s.Is("charge")) { const Fighter& g = s.Gonzo(); CHECK(Length(g.position + g.facing * MoveOf(g)->range) < s.edge + 0.35f); }
        }
    }
    std::printf("  %d of %d pairs of bodies overlap by more than a fifth\n", squeezed, pairs);
    CHECK(squeezed * 200 < pairs);
}

// A dodge goes through a body and comes out behind it. The dust veil and every blow at a back depend on that.
void DodgeThrough() {
    RunState run; run.active = true; run.boons = {"boon_dust_veil"};
    BoonEffects boons(Content(), run);
    Sim s(1, 2, HeroOf(Rank::Peasant)); s.AddEnemy(kSpear, {1.2f, 0});
    boons.EnterRoom(s.world, s.player);
    s.Step(Dodge({1, 0}));
    while (s.Hero().phase == Phase::Dodge) s.Step({});
    CHECK(Dot(s.Hero().position - s.world.Find(1)->position, {1, 0}) > 0.7f && s.world.Find(1)->moveScale < 1.0f);
}

// The bots with the starting kit use only what a peasant has.
void PeasantOnly() {
    const std::set<std::string> kit = {"move_player_sickle_1", "move_player_sickle_2", "move_player_sickle_3", "move_player_bamboo_thrust", "move_player_sickle_heavy"};
    for (const Bot& bot : {Bot(PunishRecovery), Bot(TakeFlank), Bot(Sidestep), Bot(CloseBetweenShots), Bot(Lure), Bot(GuardAndPunish), Bot(DodgeAndPunish), Bot(RunAwayAndPunish)}) {
        Sim s(1, 2, HeroOf(Rank::Peasant, 1.0e5f), {-3, 0}); s.AddGonzo({4, 0});
        for (int i = 0; i < 30 * 60; ++i) { s.Step(bot(s)); CHECK(s.Hero().phase != Phase::Brace); for (const CombatEvent& e : s.world.Events()) CHECK(e.attacker != s.player || kit.count(e.moveId) == 1); }
    }
}

}  // namespace

int main() {
    CHECK(Data().enemies.size() == 4 && Data().kits.size() == 4 && Data().gonzo.phases.size() == 3);
    Solid();
    DodgeThrough();
    PeasantOnly();
    return Report("ai_room");
}
