#pragma once
// The boons of the hatamoto against a boss: against Higaki, whom they are for, and against two who ask something else: the twins, who are two and so let the circle
// work all the time, and Gensai, who is alone but for his runners. The programs are those of BotsHigaki.h, BotsTwins.h and BotsGensai.h; around them there is somebody who plants
// the banner in every pause that is long enough, takes it back before it falls and gives it up when the fight has gone elsewhere.
#include "BoonsCh4.h"
#include "BotsGensai.h"
#include "BotsHigaki.h"
#include "BotsTwins.h"

namespace flag {

inline int Pause(const twins::Court& s) {
    int soonest = 1000;
    if (const auto& blades = s.Blades(); s.Next() < blades.size()) soonest = static_cast<int>(blades[s.Next()].falls - s.world.Now());
    for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) if (const int eta = Eta(s, f); eta >= 0) soonest = std::min(soonest, eta);
    return soonest;
}
inline int Pause(const higaki::Meadow& s) {
    int soonest = 1000;
    for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) if (const int eta = Eta(s, f); eta >= 0) soonest = std::min(soonest, eta);
    return soonest;
}
inline int Pause(const gensai::Platform& s) {
    int soonest = s.world.Projectiles().empty() ? 1000 : 0;
    if (const int fire = s.Fire(s.Hero().position); fire >= 0) soonest = std::min(soonest, fire);
    for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) if (const int eta = ch2::EtaOf(s, f); eta >= 0) soonest = std::min(soonest, eta);
    return soonest;
}

template <class Bot>
class WithBanner {
public:
    int planted = 0;
    WithBanner(Bot bot, bool uses, bool kindles) : bot_(std::move(bot)), uses_(uses), kindles_(kindles) {}
    template <class Stage>
    Command operator()(Stage& s) {
        const Command c = bot_(s);
        const Fighter& me = s.Hero();
        const BannerDef& rule = me.def.banner;
        if (!uses_ || !me.def.canPlant) return c;
        for (const WorldEvent& e : s.world.WorldEvents()) planted += e.kind == WorldEventKind::BannerPlanted && e.who == s.player;
        const bool free = me.phase == Phase::Idle || me.phase == Phase::Guard;
        const Command plant{CommandKind::Plant, {}, {}};
        const Prop* pole = s.world.BannerOf(s.player);
        if (!pole) {
            int near = 0;
            for (const Fighter& f : s.world.Fighters()) near += f.team == Team::Enemy && InFight(f) && Length(f.position - me.position) <= rule.feltWithin;
            if (me.plant.wait > 0 || !free || near < rule.needs || Pause(s) < 28) return c;
            s.world.Submit(s.player, plant); return {};
        }
        if (pole->given) return c;
        const float away = Length(pole->position - me.position);
        if (away <= rule.reach && pole->hitsLeft <= 1 && !kindles_ && free && Pause(s) >= 20) { s.world.Submit(s.player, plant); return {}; }
        if (away > rule.radius || (kindles_ && away > rule.reach)) s.world.Submit(s.player, plant);           // the key held down while he goes on fighting
        return c;
    }
private:
    Bot bot_;
    bool uses_, kindles_;
};

// What somebody has with him when he stands before the boss of chapter 4: he has gone through the doors as they came and taken one of what he was offered each time.
struct Kitted { RunState run; FighterDef hero; };
inline Kitted Prepared(std::uint64_t seed) {
    Kitted out;
    Profile profile = Hatamoto();
    Rng dice(seed * 6151 + 13);
    RunDirector director(Fourfold(), profile);
    director.SetBaseHealth(Kit(Rank::Hatamoto).maxHealth);
    CHECK(director.Begin("ch4", dice.Next()).ok);
    if (const auto start = director.StartOffers(); !start.empty()) CHECK(director.TakeStart(start[dice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
    for (int depth = 1; depth <= Field4().roomsBeforeBoss + 1; ++depth) {
        const auto doors = director.Doors();
        if (doors.empty()) break;
        const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
        CHECK(director.Enter(door.roomId).ok);
        if (door.kind == RoomKind::Boss) break;
        (void)director.FightWon(true);
        std::vector<BoonDef> offers = director.Offers();
        std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
        if (!offers.empty()) CHECK(director.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id).ok);
    }
    out.run = profile.run;
    return out;
}
inline void AddWithNeeds(const std::string& id, std::vector<std::string>& all) {
    if (moon::Has(all, id)) return;
    for (const std::string& need : Boon(Fourfold(), id).requires_) AddWithNeeds(need, all);
    all.push_back(id);
}

struct Bout { int fights = 0, wins = 0, planted = 0, endless = 0, runs = 0; float seconds = 0, left = 0; float Rate() const { return fights ? static_cast<float>(wins) / static_cast<float>(fights) : 0; } };
// extra: what he has for certain; way: what he has found on his way as well. 不举旗 is in the hands of somebody who leaves the banner on his back.
struct Terms { std::vector<std::string> extra; bool way = true, uses = true; };
inline std::pair<RunState, FighterDef> Outfit(std::uint64_t seed, const Terms& terms, const FighterDef& body) {
    RunState run;
    if (terms.way) run = Prepared(seed).run;
    run.chapterId = "ch4";
    for (const std::string& id : terms.extra) AddWithNeeds(id, run.boons);
    Profile profile = Hatamoto(); profile.run = run;
    FighterDef hero = RunDirector(Fourfold(), profile).ApplyBoons(body);
    run.health = hero.maxHealth;
    return {run, hero};
}
template <class Stage, class Bot, class Over>
void Bouts(Stage& s, WithBanner<Bot>& bot, int limit, Bout& b, const Over& over) {
    int tick = 0;
    while (tick < limit * 60 && !over(s) && s.Hero().phase != Phase::Dead) { s.Step(bot(s)); ++tick; }
    ++b.fights; b.wins += over(s) && s.Hero().phase != Phase::Dead; b.endless += tick >= limit * 60; b.seconds += static_cast<float>(tick) / 60.0f; b.planted += bot.planted;
}
inline Bout AgainstTwins(const twins::Habits& habits, std::uint64_t from, int fights, const Terms& terms) {
    Bout b;
    for (int k = 0; k < fights; ++k) {
        const std::uint64_t seed = from + static_cast<std::uint64_t>(k);
        auto [run, hero] = Outfit(seed, terms, ch4::Bearer(Kit(Rank::Hatamoto).maxHealth));
        twins::Court s(seed, hero);
        BoonEffects effects(Fourfold(), run); effects.EnterRoom(s.world, s.player);
        WithBanner bot(twins::Soldier(habits, seed), terms.uses && !moon::Has(terms.extra, "boon_no_banner"), moon::Has(run.boons, "boon_fallen_fire"));
        const auto down = [](const twins::Court& c) { return c.Down(); };
        Bouts(s, bot, 420, b, down); b.left += s.Left();
    }
    return b;
}
inline Bout AgainstHigaki(const higaki::Habits& habits, std::uint64_t from, int fights, const Terms& terms) {
    Bout b;
    for (int k = 0; k < fights; ++k) {
        const std::uint64_t seed = from + static_cast<std::uint64_t>(k);
        auto [run, hero] = Outfit(seed, terms, higaki::Hero());
        higaki::Meadow s(seed, hero);
        BoonEffects effects(Fourfold(), run); effects.EnterRoom(s.world, s.player);
        WithBanner bot(higaki::Soldier(habits, seed), terms.uses && !moon::Has(terms.extra, "boon_no_banner"), moon::Has(run.boons, "boon_fallen_fire"));
        const auto down = [](const higaki::Meadow& m) { return m.Down(); };
        Bouts(s, bot, 420, b, down); b.left += s.Left(); b.runs += static_cast<int>(s.runs.size());
    }
    return b;
}
// Gensai is met with the spear, the kit that his programs know how to use; the banner is laid on top of it.
inline Bout AgainstGensai(const gensai::Habits& habits, std::uint64_t from, int fights, const Terms& terms, int limit = 600) {
    static const FighterDef body = [] {
        FighterDef d = gensai::HeroOf(Rank::Ashigaru, 110); const FighterDef flag = ch4::Bearer(130);
        d.canPlant = flag.canPlant; d.banner = flag.banner;
        for (const std::string& id : {flag.banner.plantMove, flag.banner.pullMove}) for (const MoveDef& m : flag.moves) if (m.id == id && std::none_of(d.moves.begin(), d.moves.end(), [&](const MoveDef& had) { return had.id == id; })) d.moves.push_back(m);
        return d;
    }();
    Bout b;
    for (int k = 0; k < fights; ++k) {
        const std::uint64_t seed = from + static_cast<std::uint64_t>(k);
        auto [run, hero] = Outfit(seed, terms, body);
        gensai::Platform s(seed, hero);
        BoonEffects effects(Fourfold(), run); effects.EnterRoom(s.world, s.player);
        WithBanner bot(gensai::Soldier(habits, seed), terms.uses && !moon::Has(terms.extra, "boon_no_banner"), moon::Has(run.boons, "boon_fallen_fire"));
        const auto down = [](const gensai::Platform& p) { return p.Boss().phase == Phase::Dead; };
        Bouts(s, bot, limit, b, down); b.left += std::max(s.Boss().health, 0.0f) / s.Boss().def.maxHealth;
    }
    return b;
}
inline void Show(const char* who, const std::string& what, const Bout& b) { std::printf("  %-30s %-64s wins %4d of %4d %5.1f%% +- %.1f  planted %.1f, %3.0f s, left %2.0f%%%s\n", who, what.c_str(), b.wins, b.fights, 100.0 * static_cast<double>(b.Rate()), 100 * std::sqrt(std::max(static_cast<double>(b.Rate() * (1 - b.Rate())), 1e-9) / b.fights), 1.0 * b.planted / b.fights, static_cast<double>(b.seconds) / b.fights, 100.0 * static_cast<double>(b.left) / b.fights, b.endless ? (", endless " + std::to_string(b.endless)).c_str() : ""); std::fflush(stdout); }

}  // namespace flag
