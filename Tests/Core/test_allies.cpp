// The three who fight for him, DESIGN.md 3.7: whoever keeps one enemy busy, and whoever carries a bundle before him. ARCHITECTURE.md 13.3.
#include "FieldCh4.h"
using namespace ch4;

namespace {

const std::string kToothless = "ally_toothless", kYahei = "ally_yahei", kSaburota = "ally_saburota";
career::Place Open() { career::Place place; place.edge = 14.0f; place.start = {0, 0}; place.spawns = career::Ring(place.edge); return place; }
const career::Place& Ground() { static const career::Place place = Open(); return place; }
Command Rests(Sim&) { return {}; }
FighterId OtherOf(const Field& s, FighterId not1) { for (const Actor& a : s.enemies) if (a.id != not1) return a.id; return kNoFighter; }

void WhoTheyAre() {
    for (const std::string& id : {kToothless, kYahei, kSaburota}) {
        const EnemyDef& def = Enemy4(id);
        CHECK(def.threatCost == 0 && def.archetype == (id == kSaburota ? Archetype::AllyShield : Archetype::AllyHold) && !def.fighter.moves.empty() && Harmful(def.fighter.moves[0]));
    }
    CHECK(Enemy4(kSaburota).fighter.cover.hits == 2);
    // Nobody pays for one, and nobody else is for nothing.
    JsonValue file = Parse(ReadData("enemies/allies.json")), one = file.Find("enemies")->array.at(0); EnemyDef out;
    for (auto& [key, value] : one.object) if (key == "threatCost") value.number = 2; const Result dear = LoadEnemy(one, out); CHECK(!dear.ok && dear.error.find("threatCost") != std::string::npos);
    JsonValue foes = Parse(ReadData("enemies/chapter1.json")), foe = foes.Find("enemies")->array.at(0); for (auto& [key, value] : foe.object) if (key == "threatCost") value.number = 0; const Result free = LoadEnemy(foe, out); CHECK(!free.ok && free.error.find("threatCost") != std::string::npos);
    JsonValue bare = file.Find("enemies")->array.at(0); std::erase_if(bare.object, [](const auto& member) { return member.first == "threatCost"; }); CHECK(LoadEnemy(bare, out).ok && out.threatCost == 0);
}

// He takes one man away from the player: that one goes for him, needs no place among those who may attack, and leaves the player alone. The player stands aside
// here: a charge that is meant for the ally runs over whoever stands behind him, as every charge does.
void HeHoldsOne() {
    for (const char* id : {"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger", "enemy_archer", "enemy_musketeer", "enemy_shield_bearer", "enemy_duelist", "enemy_monk"}) {
        int held = 0, ticks = 0, atHim = 0, atHero = 0, tokens = 0, thrusts = 0, blocked = 0; float hurt = 0, given = 0;
        for (std::uint64_t seed = 1; seed <= 10; ++seed) {
            Field s(Ground(), seed, Bearer(100000), 2);
            const FighterId ally = s.Join(kToothless, {0, 5}, Team::Player), foe = s.Join(id, {2.6f, 5});
            for (int i = 0; i < 60 * 20 && InFight(s.world.Fighters()[1]) && InFight(s.world.Fighters()[2]); ++i, ++ticks) {
                ch3::StepRoom(s, Rests(s));
                held += s.world.Find(ally)->holding == foe; tokens += s.world.Find(ally)->holding == foe && s.tokens.InUse() > 0;
                for (const CombatEvent& e : s.world.Events()) { if (e.attacker == foe) (e.target == ally ? atHim : atHero)++; if (e.target == ally) hurt += e.damage; if (e.attacker == ally) { given += e.damage; ++thrusts; blocked += e.outcome == HitOutcome::Blocked; } }
            }
        }
        std::printf("  he holds %-24s %3d%% of the time; %4.0f s until one of them lies there; blows at him %3d, at the player %2d; takes %.0f health, gives %.0f\n", id, held * 100 / ticks, static_cast<double>(ticks) / 600, atHim, atHero, static_cast<double>(hurt) / 10, static_cast<double>(given) / 10);
        CHECK(tokens == 0);                                                      // on no step does he who is held keep a place from the others
        // An archer is the one whom he cannot keep: he walks backwards faster than the ally runs, and away from the post. DESIGN.md 3.7 says so.
        if (std::string_view(id) == "enemy_archer") { CHECK(held * 100 <= ticks * 40 && atHero > atHim); continue; }
        CHECK(held * 100 >= ticks * 60 && atHim > 0 && atHero * 4 <= atHim && thrusts > 0);
        CHECK(std::string_view(id) == "enemy_shield_bearer" ? blocked == thrusts && given == 0 : given > 0);       // his bundle is up all the time, and a thrust from the front ends there
    }
}

void TwoHoldTwo() {
    int apart = 0, both = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Field s(Ground(), seed, Bearer(100000), 2);
        const FighterId a = s.Join(kToothless, {3, 1}, Team::Player), b = s.Join(kYahei, {3, -1}, Team::Player);
        s.Join("enemy_spear_wall", {6, 1.5f}); s.Join("enemy_spear_wall", {6, -1.5f});
        for (int i = 0; i < 600; ++i) { ch3::StepRoom(s, Rests(s)); const FighterId x = s.world.Find(a)->holding, y = s.world.Find(b)->holding; both += x != kNoFighter && y != kNoFighter; apart += x != kNoFighter && y != kNoFighter && x != y; }
    }
    CHECK(both > 20 * 200 && apart * 100 >= both * 95);
}

// He does not run after them through the whole room: six metres from where he was put down, and back again.
void HeStaysAtHisPost() {
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Field s(Ground(), seed, Bearer(100000), 2);
        const FighterId ally = s.Join(kToothless, {-8, 0}, Team::Player); s.world.FindMutable(ally)->def.maxHealth = s.world.FindMutable(ally)->health = 100000;
        const FighterId foe = s.Join("enemy_archer", {-4, 0}); s.world.FindMutable(foe)->def.maxHealth = s.world.FindMutable(foe)->health = 100000;
        for (int i = 0; i < 900; ++i) { ch3::StepRoom(s, Rests(s)); CHECK(Length(s.world.Find(ally)->position - Vec2{-8, 0}) <= 9.0f); }
        s.world.FindMutable(foe)->phase = Phase::Dead; for (int i = 0; i < 400; ++i) ch3::StepRoom(s, Rests(s));
        CHECK(Length(s.world.Find(ally)->position - Vec2{-8, 0}) < 0.5f && s.world.Find(ally)->holding == kNoFighter);
    }
    // Struck down he holds nobody any more, and the player is told his name.
    Field s(Ground(), 3, Bearer(100000), 2); const FighterId ally = s.Join(kYahei, {3, 0}, Team::Player), foe = s.Join("enemy_ashigaru_swarmer", {5, 0});
    for (int i = 0; i < 600 && s.world.Find(ally)->holding != foe; ++i) ch3::StepRoom(s, Rests(s)); CHECK(s.world.Find(ally)->holding == foe && ChooseTarget(s.world, foe, s.player, {}) == ally);
    s.world.Inflict(foe, ally, 1000, 0, "test"); CHECK(ChooseTarget(s.world, foe, s.player, {}) == s.player);
    int told = 0; for (int i = 0; i < 30; ++i) { ch3::StepRoom(s, Rests(s)); for (const WorldEvent& e : s.world.WorldEvents()) told += e.kind == WorldEventKind::AllyFell && e.id == kYahei; }      // read after a step, as the engine does
    CHECK(told == 1); CHECK(s.world.Find(ally)->holding == kNoFighter);
}

// The bundle goes before him, on the side from which they come, and stops two balls.
void TheBundleGoesBefore() {
    int before = 0, ticks = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Field s(Ground(), seed, Bearer(100000), 2);
        const FighterId ally = s.Join(kSaburota, {1, 0}, Team::Player); s.Join("enemy_spear_wall", {12, 0});
        for (int i = 0; i < 360; ++i) {
            ch3::StepRoom(s, Run(Vec2{0.3f, 1} * 0.4f));                       // he strolls sideways
            if (i < 60) continue; ++ticks;
            const Vec2 off = s.world.Find(ally)->position - s.Hero().position, foe = Normalized(s.world.Find(OtherOf(s, ally))->position - s.Hero().position);
            before += Length(off) < 2.2f && Dot(Normalized(off), Normalized(foe + s.Hero().facing)) > 0.5f;
        }
        for (const Actor& a : s.enemies) if (a.id == ally) CHECK(a.memory.mechanicState == "ally_shield");
    }
    std::printf("  the bundle is before him %d%% of the time while he walks\n", before * 100 / ticks); CHECK(before * 100 >= ticks * 85);

    int stopped = 0, hit = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) for (const bool withHim : {true, false}) {
        Field s(Ground(), seed, Bearer(100000), 2);
        if (withHim) s.Join(kSaburota, {1.4f, 0}, Team::Player);
        s.Join("enemy_musketeer", {10, 0}); int balls = 0, struck = 0;
        for (int i = 0; i < 60 * 12 && balls < 2; ++i) { ch3::StepRoom(s, Rests(s)); for (const CombatEvent& e : s.world.Events()) struck += e.target == s.player && e.damage > 0; for (const WorldEvent& e : s.world.WorldEvents()) balls += e.kind == WorldEventKind::PropHit; balls += struck > 0 && balls == 0 ? 2 : 0; }
        (withHim ? stopped : hit) += withHim ? struck == 0 && balls > 0 : struck > 0;
    }
    std::printf("  a musketeer at ten metres: the bundle takes his first balls in %d of 20 rooms; without it he is struck in %d\n", stopped, hit); CHECK(stopped >= 16 && hit >= 16);
}

// Whoever changes sides thinks with his own brain and strikes at those who were his.
void MenOfTheOtherSide() {
    int struck = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Field s(Ground(), seed, Bearer(100000), 2);
        const FighterId man = s.Join("enemy_ashigaru_swarmer", {4, 0}), foe = s.Join("enemy_spear_wall", {8, 0}); s.world.FindMutable(foe)->def.maxHealth = s.world.FindMutable(foe)->health = 1000;
        for (int i = 0; i < 120; ++i) ch3::StepRoom(s, Rests(s)); s.world.Rise(man, Team::Player); bool mine = false;
        for (int i = 0; i < 1200; ++i) { ch3::StepRoom(s, Rests(s)); for (const CombatEvent& e : s.world.Events()) { mine |= e.attacker == man && e.target == s.player && i > 0; struck += e.attacker == man && e.target == foe; } }
        CHECK(!mine && s.world.Find(man)->team == Team::Player);
    }
    std::printf("  a swarmer who has changed sides strikes his old comrade %.1f times in 20 s\n", static_cast<double>(struck) / 20); CHECK(struck >= 40);
}

}  // namespace

int main() {
    WhoTheyAre(); HeHoldsOne(); TwoHoldTwo(); HeStaysAtHisPost(); TheBundleGoesBefore(); MenOfTheOtherSide();
    return Report("allies");
}
