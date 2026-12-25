// No boon answers Gensai in the player's place. Whoever never touches the mechanic, or does everything right and only leaves his big gun alone, wins at most
// one fight in ten (DESIGN.md 4.5), whatever single boon he brings, with what that one needs. So it is with the image and its trap together, and with those
// that go well with them: they have been the way round him twice. First volleys sprang the trap, and those two alone won 75 of 100. Then the trap took the
// big gun out of his hands on the step on which it went off, the shot was not counted, and they won 92 of 100 without a look at the gun. And with the ten
// boons that somebody really has by then, the trap still held him fast often enough for 34 of 100: so a boss is caught once in ten seconds only.
// Shards: 16
#if __has_include("BotsGensai.h")
#include "BotsGensai.h"

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_SLOW_BUILD 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define HATA_SLOW_BUILD 1
#endif

namespace {

using namespace gensai;

#if defined(HATA_SLOW_BUILD)
constexpr int kShare = 10;                      // with the sanitizers everything takes ten times as long; then it is only about crashes
#else
constexpr int kShare = 1;
#endif

void AddWithNeeds(const std::string& id, std::vector<std::string>& all) {
    if (std::find(all.begin(), all.end(), id) != all.end()) return;
    for (const std::string& need : Boon(Both(), id).requires_) AddWithNeeds(need, all);
    all.push_back(id);
}

Habits Human(Habits habits) { habits.eyes = kHuman; return habits; }
const std::vector<Habits>& Programs() {
    static const std::vector<Habits> all{NoMechanic(), IgnoresWhite(Human(CoverCount())), FleesTheGun(Human(CoverCount())), StrikesTooSoon(Human(CoverCount()))};
    return all;
}

// `most`: of 100 fights. `way`: he has what he found on his way through the chapter as well, eight to ten others.
void Ignores(const std::vector<std::string>& wanted, const Habits& habits, int fights, int most, bool way = false) {
    int wins = 0, traps = 0, byGun = 0, seconds = 0;
    for (int k = 1; k <= fights; ++k) {
        const std::uint64_t seed = 30000 + static_cast<std::uint64_t>(k);
        Profile profile = Ashigaru();
        if (way) profile.run = Prepared(seed).run;
        for (const std::string& id : wanted) AddWithNeeds(id, profile.run.boons);
        profile.run.chapterId = "ch2";                                                  // from there on some boons have other numbers
        const FighterDef hero = RunDirector(Both(), profile).ApplyBoons(HeroOf(Rank::Ashigaru, 110));
        RunState run = profile.run;
        run.health = hero.maxHealth;
        Platform s(seed, hero);
        BoonEffects effects(Both(), run);
        effects.EnterRoom(s.world, s.player);
        Soldier bot(habits, seed);
        int tick = 0;
        for (; tick < 1200 * 60 && s.Boss().phase != Phase::Dead && s.Hero().phase != Phase::Dead; ++tick) {
            s.Step(bot(s));
            const bool gun = std::any_of(s.world.WorldEvents().begin(), s.world.WorldEvents().end(), [](const WorldEvent& e) { return e.kind == WorldEventKind::HazardStruck && e.id == "move_gensai_cannon"; });
            for (const CombatEvent& e : s.world.Events()) if (e.moveId == "afterimage_trap" && e.target == s.bossId) { ++traps; byGun += gun; }
        }
        wins += s.Boss().phase == Phase::Dead && s.Hero().phase != Phase::Dead;
        seconds += tick / 60;
    }
    std::string names = way ? "what he found" : "";
    std::vector<std::string> all;
    for (const std::string& id : wanted) AddWithNeeds(id, all);
    for (const std::string& id : all) names += (names.empty() ? "" : " + ") + id.substr(5);
    std::printf("  %-56s %-30s wins %d of %d, %d s a fight", names.c_str(), habits.name, wins, fights, seconds / fights);
    if (traps > 0) std::printf(", the trap springs %.1f times", static_cast<double>(traps) / fights);
    std::printf("\n");
    CHECK(byGun == 0);                                                                  // on the step on which it goes off
    if (kShare == 1) CHECK(wins * 100 <= fights * most);
    if (wanted == std::vector<std::string>{"boon_shadow_stitch"} && habits.counts == false && !way) CHECK(traps >= fights);       // his own blows, balls and pots still spring it
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    int job = 0;
    for (const Habits& habits : Programs()) {
        for (const BoonDef& boon : Both().boons) if (shard.Owns(job++)) Ignores({boon.id}, habits, (boon.id == "boon_shadow_stitch" ? 200 : 50) / kShare, 10);
        for (const char* with : {"boon_brace_shock", "boon_corpse_fire", "boon_brace_powder", "boon_second_step", "boon_last_ember", "boon_shadow_counter", "boon_pinning", "boon_follow_through", "boon_shared_wound"})
            if (shard.Owns(job++)) Ignores({"boon_shadow_stitch", with}, habits, 200 / kShare, 10);
        // With everything that he has found by then, and one of the two strongest on top of it for certain. That is more than he has on the average, so it may go
        // beyond the ten: measured are 0 to 18 of 100, in a thousand fights each. It must not come near what somebody wins who does what the gun asks for, which is all of them.
        for (const char* with : {"boon_shadow_stitch", "boon_shared_wound"}) if (shard.Owns(job++)) Ignores({with}, habits, 200 / kShare, 25, true);
    }
    return Report("combat_boon_boss");
}
#else
#include "Check.h"
int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    std::printf("  Gensai is not here yet: nothing to fight\n");
    return Report("combat_boon_boss");
}
#endif
