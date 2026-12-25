// The banner in the hands of a program (BotsBanner.h), and what every enemy that there is does when it stands and when it is given up. DESIGN.md 2.5 has the
// rules and the table that comes out of this. Nobody's brain knows of the banner but for ThinkEnemy, which sends whoever has a blade to a banner that has been given
// up. A program plays here: what the numbers say about each other can be trusted, how hard it feels cannot be read from them.
// Shards: 3
#include "BotsBanner.h"
using namespace ch4;

namespace {

const std::vector<std::string>& Everybody() {
    static const std::vector<std::string> all{"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger", "enemy_archer", "enemy_shield_bearer", "enemy_musketeer", "enemy_bomber", "enemy_duelist", "enemy_ambusher", "enemy_grappler", "enemy_monk", "enemy_drummer"};
    return all;
}
career::Place Wide() { career::Place place; place.edge = 13.0f; place.start = {-6, 0}; place.spawns = career::Ring(place.edge); place.points = {{"hide", 0, {7, 6}, {-1, 0}, 1}, {"hide", 1, {7, -6}, {-1, 0}, 1}, {"hide", 2, {9.5f, 0}, {-1, 0}, 1}}; return place; }
const career::Place& Yard() { static const career::Place place = Wide(); return place; }

// ---- A program that plays with it -----------------------------------------------------------------------------------------------------------

struct Sum { int fights = 0, won = 0, endless = 0, planted = 0, pulled = 0, given = 0, fell = 0, polesHit = 0, inside = 0, stands = 0, ticks = 0; double lost = 0, squares = 0, seconds = 0; };
std::string Trace(const Sim& s) { char line[96]; std::snprintf(line, sizeof line, "%lld %.3f %.3f %.3f", static_cast<long long>(s.world.Now()), static_cast<double>(s.Hero().health), static_cast<double>(s.Hero().position.x), static_cast<double>(s.Hero().position.y)); return line; }
std::string Play(const std::vector<std::string>& group, std::uint64_t seed, BannerHabit habit, bool banner, Sum& sum) {
    FighterDef hero = Bearer(); hero.canPlant = banner;
    Field s(Yard(), seed, hero, 2);
    Bannerman man(seed, habit);
    for (const std::string& id : group) s.Enter(id, false);
    int tick = 0;
    for (; tick < 60 * 180 && s.Standing() > 0 && s.Hero().phase != Phase::Dead; ++tick) {
        s.tokens.SetCapacity(AttackersAllowed(s.world, 0));
        ch3::StepRoom(s, man(s));
        sum.stands += s.world.BannerOf(s.player) != nullptr; sum.inside += s.world.InBanner(s.player);
        for (const WorldEvent& e : s.world.WorldEvents()) sum.polesHit += e.kind == WorldEventKind::PropHit && e.id == "banner";
    }
    ++sum.fights; sum.won += s.Standing() == 0; sum.endless += s.Standing() > 0 && s.Hero().phase != Phase::Dead; sum.ticks += tick; sum.seconds += tick / 60.0;
    const double lost = static_cast<double>(s.Hero().def.maxHealth - std::max(s.Hero().health, 0.0f));
    sum.lost += lost; sum.squares += lost * lost;
    sum.planted += man.told.planted; sum.pulled += man.told.pulled; sum.given += man.told.given; sum.fell += man.told.fell;
    return Trace(s);
}
double Of(double a, double b) { return b > 0 ? a / b : 0; }
double Error(const Sum& s) { const double mean = Of(s.lost, s.fights); return std::sqrt(std::max(Of(s.squares, s.fights) - mean * mean, 0.0) / s.fights); }
constexpr int kFights = 120;

void ItIsPlayed(const Shard& shard) {
    Sum all;
    int turn = 0;
    std::printf("  three of each (two monks, two drummers), 120 fights with the banner and 120 without; +- is one standard error:\n");
    for (const std::string& id : Everybody()) {
        if (!shard.Owns(turn++)) continue;
        const std::vector<std::string> group(id == "enemy_monk" || id == "enemy_drummer" || id == "enemy_duelist" ? 2 : 3, id);
        Sum with, without;
        for (std::uint64_t seed = 1; seed <= kFights; ++seed) { Play(group, seed, {}, true, with); Play(group, seed, {}, false, without); }
        std::printf("    %-24s with: won %3.0f%%, lost %5.1f +- %3.1f, %4.0f s, planted %.1f, back %.1f, given up %.1f, cut down %.1f, stood %2.0f%%, gave something %2.0f%%, blows at the pole %.1f | without: won %3.0f%%, lost %5.1f +- %3.1f, %4.0f s\n", id.c_str(), 100 * Of(with.won, with.fights), Of(with.lost, with.fights), Error(with), Of(with.seconds, with.fights),
            Of(with.planted, with.fights), Of(with.pulled, with.fights), Of(with.given, with.fights), Of(with.fell, with.fights), 100 * Of(with.stands, with.ticks), 100 * Of(with.inside, with.ticks), Of(with.polesHit, with.fights), 100 * Of(without.won, without.fights), Of(without.lost, without.fights), Error(without), Of(without.seconds, without.fights));
        CHECK(with.endless == 0 && with.planted > 0);                // without it the man of chapter 3 needs more than three minutes for three gunners now and then: that is his affair
        CHECK(with.pulled + with.given + with.fell <= with.planted + kFights);
        all.planted += with.planted; all.pulled += with.pulled; all.given += with.given; all.fell += with.fell; all.inside += with.inside;
    }
    CHECK(all.planted > 40 && all.pulled > 0 && all.inside > 0);
}
// He does all three: a program that never took it back or never gave it up would leave the rest of the rule unplayed.
void AllThreeAreUsed() {
    Sum rooms;
    const std::vector<std::vector<std::string>> groups{{"enemy_spear_wall", "enemy_spear_wall", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer"}, {"enemy_charger", "enemy_spear_wall", "enemy_ashigaru_swarmer"}, {"enemy_monk", "enemy_charger", "enemy_ashigaru_swarmer"}};
    for (std::uint64_t seed = 1; seed <= 30; ++seed) for (const auto& group : groups) { const std::string a = Play(group, seed, {}, true, rooms); Sum again; CHECK(seed % 10 || a == Play(group, seed, {}, true, again)); }
    std::printf("  mixed rooms, 90 fights: planted %d, taken back %d, given up %d, cut down %d; won %d\n", rooms.planted, rooms.pulled, rooms.given, rooms.fell, rooms.won);
    CHECK(rooms.planted >= 90 && rooms.pulled > 0 && rooms.given > 0 && rooms.fell > 0 && rooms.endless == 0);
}

// ---- What they do when it is given up ----------------------------------------------------------------------------------------------------------

struct Bait { int rooms = 0, struck = 0, poleGone = 0, atHim = 0; double blows = 0, freeTicks = 0; };
Bait Given(const std::string& id, int count) {
    Bait out;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Field s(Yard(), seed, Bearer(100000), 2);
        s.world.SetTransform(s.player, {0, 0}, {1, 0});
        s.world.Submit(s.player, {CommandKind::Plant, {}, {}});
        for (int i = 0; i < 30 && !s.world.BannerOf(s.player); ++i) s.Step({});
        CHECK(s.world.BannerOf(s.player));
        for (int i = 0; i < count; ++i) s.Join(id, Vec2{0.8f, 0} + Vec2{std::cos(2.1f * static_cast<float>(i)), std::sin(2.1f * static_cast<float>(i))} * 2.2f);
        s.world.SetTransform(s.player, {-5.5f, 0}, {1, 0});
        int held = 0;
        while (held < 60 && !(s.world.BannerOf(s.player) && s.world.BannerOf(s.player)->given)) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); ch3::StepRoom(s, {}); ++held; }
        const Prop* bait = s.world.BannerOf(s.player); if (!bait || !bait->given) continue;
        ++out.rooms; bool any = false, gone = false; int free = -1;
        for (int i = 0; i < 300; ++i) {
            s.tokens.SetCapacity(AttackersAllowed(s.world, 0)); ch3::StepRoom(s, {});
            for (const WorldEvent& e : s.world.WorldEvents()) { if (e.kind == WorldEventKind::PropHit && e.id == "banner") { out.blows += 1; any = true; } if ((e.kind == WorldEventKind::BannerFallen || e.kind == WorldEventKind::BannerBack) && !gone) { gone = true; out.poleGone += e.kind == WorldEventKind::BannerFallen; } }
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && free < 0) free = i;
            if (gone && free >= 0) break;
        }
        out.struck += any; out.atHim += free >= 0 && free < 120; out.freeTicks += free < 0 ? 300 : free;
    }
    return out;
}
void WhatTheyDoWithIt(const Shard& shard) {
    int turn = 0;
    std::printf("  given up, three of each round the pole and he 5.5 m away, 30 rooms:\n");
    for (const std::string& id : Everybody()) {
        if (!shard.Owns(turn++)) continue;
        const Bait b = Given(id, 3);
        std::printf("    %-24s strike it in %2d rooms, %.1f blows, cut it down in %2d; he is hit before the 120 ticks are over in %2d; on average after %3.0f ticks\n", id.c_str(), b.struck, Of(b.blows, b.rooms), b.poleGone, b.atHim, Of(b.freeTicks, b.rooms));
        CHECK(b.rooms >= 28);
        // The archer and the bomber have no blow for near by and go on with what they do; the ambusher has walked away to hide before it is given up. Everybody else
        // goes for it, whatever his brain is, the musketeer with the butt of his gun.
        const bool never = id == "enemy_archer" || id == "enemy_bomber" || id == "enemy_ambusher";
        CHECK(never ? b.struck == 0 : id == "enemy_drummer" ? b.struck > 0 : b.struck * 10 >= b.rooms * 7);       // the drummer keeps away from everybody, and in every third room he has walked away
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    ItIsPlayed(shard);
    if (shard.Owns(0)) AllThreeAreUsed();
    WhatTheyDoWithIt(shard);
    return Report("banner_play");
}
