// The boons of the hatamoto against a boss, with a banner that he plants in every pause that is long enough: against Higaki, against the twins, because against two the circle works all the
// time, and against Gensai. Asked is what test_combat_boon_boss.cpp asks: no boon answers a boss
// in the player's place. Whoever never touches what the fight is about wins at most one fight in ten, whatever single boon he brings, and at most one in four
// with everything that he has found on his way as well. And the strongest pair that there is with one of the eight does not make the fight a matter of course for
// somebody who meets the boss for the first time (all pairs were measured, DESIGN.md 2.8; here is the head of the list).
// Shards: 14
#include "BoonsCh4Boss.h"

namespace {

using namespace flag;

constexpr int kPart = kSlowBuild ? 10 : 1;

gensai::Habits Sees(gensai::Habits h) { h.eyes = gensai::kHuman; return h; }
std::string NamesOf(const std::vector<std::string>& ids) { std::string all; for (const std::string& id : ids) all += (all.empty() ? "" : " + ") + id.substr(5); return all.empty() ? "nothing" : all; }
void AtMost(const char* who, const Terms& t, const Bout& b, int of100) {
    Show(who, NamesOf(t.extra) + (t.way ? " and what he found" : ""), b);
    if (kPart == 1) CHECK(b.wins * 100 <= b.fights * of100);
}

// Only the spear, in the circle, from the first to the last tick. With 旗下枪列 it meets a boss once in ten seconds; without that bound it would hold him for good.
Command Spearman(twins::Court& s) {
    const Fighter& me = s.Hero();
    if (me.phase == Phase::Brace && me.plant.wait == 0 && !s.world.BannerOf(s.player) && Pause(s) >= 34) return {CommandKind::ReleaseGuard, {}, {}};      // to have a hand free for the banner
    Command c = twins::OnlyBrace(s);
    if (c.kind == CommandKind::Brace && s.Next() < s.Blades().size()) c.direction = s.Man(s.Blades()[s.Next()].man).position - me.position;        // the help of the game, DefenceAim, turns a spear to nothing but charges
    return c;
}
Bout OnlyTheSpear(int fights, std::uint64_t from, const Terms& terms, int& caught) {
    Bout b;
    for (int k = 0; k < fights; ++k) {
        const std::uint64_t seed = from + static_cast<std::uint64_t>(k);
        auto [run, hero] = Outfit(seed, terms, ch4::Bearer(Kit(Rank::Hatamoto).maxHealth));
        twins::Court s(seed, hero);
        BoonEffects effects(Fourfold(), run); effects.EnterRoom(s.world, s.player);
        WithBanner bot(Spearman, true, false);
        Bouts(s, bot, 420, b, [](const twins::Court& c) { return c.Down(); }); b.left += s.Left(); caught += s.braced;
    }
    return b;
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int fights = (argc > 3 ? std::max(kPart, std::atoi(argv[3])) : 60) / kPart;
    int job = 0;
    std::vector<std::string> eight;
    for (const BoonDef& b : Fourfold().boons) if (b.fromChapterId == "ch4") eight.push_back(b.id);
    CHECK(eight.size() == 8);
    std::vector<std::vector<std::string>> sets; for (const std::string& id : eight) sets.push_back({id});
    for (const auto& set : sets) for (const bool way : {false, true}) {
        const Terms t{set, way, true}; const int most = way ? 25 : 10;
        if (shard.Owns(job++)) AtMost("twins, into the empty beat", t, AgainstTwins(twins::IntoTheEmpty(twins::Reacts(twins::PairParry())), 51000, fights, t), most);
        if (shard.Owns(job++)) AtMost("twins, no mechanic", t, AgainstTwins(twins::NoMechanic(), 52000, fights, t), most);
        if (shard.Owns(job++)) AtMost("Gensai, ignores the white", t, AgainstGensai(gensai::IgnoresWhite(Sees(gensai::CoverCount())), 53000, fights, t), most);
        if (shard.Owns(job++)) AtMost("Gensai, flees the gun", t, AgainstGensai(gensai::FleesTheGun(Sees(gensai::CoverCount())), 54000, fights, t), most);
    }
    if (shard.Owns(job++)) { const Terms t{{"boon_banner_hedge"}, false, true}; int with = 0, without = 0; const Bout b = OnlyTheSpear(fights, 55000, t, with); OnlyTheSpear(fights, 55000, {{}, false, true}, without); std::printf("  they run into the spear %.1f times a fight, without 旗下枪列 %.1f\n", 1.0 * with / b.fights, 1.0 * without / b.fights); CHECK(b.planted > 0 && with > without); AtMost("twins, only the spear", t, b, 10); }
    if (shard.Owns(job++)) { const Terms t{{"boon_banner_hedge"}, true, true}; int with = 0; AtMost("twins, only the spear", t, OnlyTheSpear(fights, 56000, t, with), 25); }
    // 走空 against Higaki: with the speed that it gives elsewhere he never set off, for whoever had it was always there before him, and one fight in fifty was won instead of one in seven (DESIGN.md 4.3).
    for (const higaki::Habits& habits : {higaki::FirstTime(), higaki::Meeting(3)}) if (shard.Owns(job++)) {
        const Terms bare{{}, false, false}, quick{{"boon_gap_runner"}, false, false};
        const Bout without = AgainstHigaki(habits, 59000, 4 * fights, bare), with = AgainstHigaki(habits, 59000, 4 * fights, quick);
        Show("Higaki", habits.name, without); Show("Higaki", NamesOf(quick.extra), with); std::printf("  he sets off %.2f times a fight, and %.2f times\n", 1.0 * without.runs / without.fights, 1.0 * with.runs / with.fights);
        CHECK(with.wins == without.wins && with.runs == without.runs && without.runs > without.fights);
    }
    // Somebody who meets them for the first time, with what he has found and the strongest beside it. The one whom he does meet with a banner is Higaki; the twins stood here for him before
    // he was there, and are asked no longer: nobody carries a banner in their chapter (HeroFor), and with the circle of today (posture three times) they lose to 背旗 + 追枪 in 85 of 100.
    for (const auto& set : std::vector<std::vector<std::string>>{{}, {"boon_fallen_fire", "boon_jizo_bib"}, {"boon_fallen_fire", "boon_follow_through"}, {"boon_wide_cloth", "boon_follow_through"}, {"boon_name_thread", "boon_shadow_stitch"}, {"boon_carried_banner", "boon_follow_through"}}) {
        const Terms t{set, true, true};
        if (shard.Owns(job++)) AtMost("Higaki, first meeting", t, AgainstHigaki(higaki::FirstTime(), 57000, 3 * fights, t), 80);
        if (shard.Owns(job++)) AtMost("Gensai, first meeting", t, AgainstGensai(gensai::FirstTime(), 58000, 3 * fights, t), 80);
    }
    return Report("combat_boon_boss_ch4");
}
