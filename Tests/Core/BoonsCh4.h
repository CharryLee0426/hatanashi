#pragma once
// A retainer on his way through chapter 4, for comparing boons: the samurai of BoonsCh3.h, whose hands shake, with the banner in one of the ways in which it can be
// used. The rooms are open places with the people of the data; in rooms with a goal
// he simply fights. So this says which boon helps more than another. How hard the chapter is, or how it feels, it does not say.
#include "BoonsCh3.h"
#include "BotsBanner.h"

#if defined(__SANITIZE_ADDRESS__)
#define HATA_FLAG_SLOW 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_FLAG_SLOW 1
#endif
#endif

namespace flag {
// With the sanitizers everything takes ten times as long: there these scenes only look for crashes, with a few players, and nothing is said about how often who wins.
#if defined(HATA_FLAG_SLOW)
inline constexpr bool kSlowBuild = true;
#else
inline constexpr bool kSlowBuild = false;
#endif
using namespace room;
using moon::Fencer; using moon::kSteady; using moon::kMiddling; using moon::kShaky; using moon::Dodging; using moon::Waiting; using moon::Spending;

inline const RunContent& Fourfold() { return Four().content; }
inline const ChapterDef& Field4() { return Fourfold().chapters.at(3); }

// ---- What he does with the banner --------------------------------------------------------------------------------------------------------------

// Never: he leaves it on his back. Keeps: he plants it as soon as two are near, fights beside it and takes it back when it is worn or of no use any more.
// Leaves: he plants it and gives it up as soon as two of them stand round it. Carries: he plants it, pulls it out at once and walks about.
enum class Use : std::uint8_t { Never, Keeps, Leaves, Carries };
// wary: he plants it only against people who come up to him: not while a gun or a bow is about, nor a swordsman or a man who hides.
struct Cloth { const char* name; Use use; bool wary = false; };
inline constexpr Cloth kNever{"never", Use::Never}, kKeeps{"keeps", Use::Keeps}, kLeaves{"leaves", Use::Leaves}, kCarries{"carries", Use::Carries};
inline constexpr Cloth Wary(Cloth c) { c.wary = true; return c; }

class Retainer : public moon::Blade {
public:
    struct Told { int planted = 0, pulled = 0, given = 0, fell = 0, caught = 0; } told;
    Retainer(const Fencer& skill, const Cloth& cloth, std::uint64_t seed, const std::vector<std::string>& boons, const BoonEffects* effects) : Blade(skill, seed, boons, effects), cloth_(cloth), effects_(effects), hedges_(moon::Has(boons, "boon_banner_hedge")), kindles_(moon::Has(boons, "boon_fallen_fire")) {}

    Command operator()(Sim& s) {
        const Fighter& me = s.Hero();
        const Tick now = s.world.Now();
        for (const WorldEvent& e : s.world.WorldEvents()) if (e.who == s.player) { told.planted += e.kind == WorldEventKind::BannerPlanted; told.pulled += e.kind == WorldEventKind::BannerPulled; told.given += e.kind == WorldEventKind::BannerLeft; told.fell += e.kind == WorldEventKind::BannerFallen; }
        for (const CombatEvent& e : s.world.Events()) {
            if (e.attacker == s.player && e.damage > 0.0f) lastHit_ = now;
            if (e.target == s.player && e.outcome == HitOutcome::Braced) { ++told.caught; thrown_ = e.attacker; thrownAt_ = now; }      // whoever has run into the spear is as open as whoever has been parried
        }
        Command c = Blade::operator()(s);
        const Prop* pole = s.world.BannerOf(s.player);
        const BannerDef& rule = me.def.banner;
        if (cloth_.use == Use::Never || !me.def.canPlant) return c;
        const bool free = me.phase == Phase::Idle || me.phase == Phase::Guard;
        if (!pole) {
            giving_ = useless_ = false; stands_ = now;
            const bool carries = effects_ && effects_->CarriedFor() > 30;
            if (now >= again_ && me.plant.wait == 0 && !carries && free && Near(s, me.position, rule.feltWithin) >= rule.needs && Sensible(s) && Quiet(s, 30)) return Plant(s);
            return c;
        }
        if (pole->given) {                                                              // whoever strikes at a pole does not look at him
            if (free && Quiet(s, 24)) { const Fighter* busy = nullptr; for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f) && Length(f.position - pole->position) < 2.6f && Attacking(f) && (!busy || Length(f.position - me.position) < Length(busy->position - me.position))) busy = &f; if (busy) return Strike(s, *busy, true); }
            return c;
        }
        const Vec2 home = pole->position - me.position;
        const float away = Length(home);
        const int near = Near(s, pole->position, rule.feltWithin), round = Near(s, pole->position, rule.decoyRadius);
        if (giving_) { giving_ = near > 0; if (giving_) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return c; } }
        const bool worn = pole->hitsLeft <= 1, leaves = cloth_.use == Use::Leaves || (worn && kindles_);
        if (!useless_ && now - std::max(lastHit_, stands_) > 240) { useless_ = true; again_ = now + 900; }
        if (leaves && round >= 2) {
            if (away > rule.reach) { giving_ = true; s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return c; }
            if (c.kind == CommandKind::Move && Quiet(s, 24)) return Run(Normalized(home) * -1.0f);      // out of its reach first
        } else if (near < rule.needs || useless_ || worn || cloth_.use == Use::Carries) {
            if (away <= rule.reach && Quiet(s, 24) && free) return Plant(s);
            if (Quiet(s, 40) && c.kind == CommandKind::Move) return Run(Normalized(home));
        }
        if (c.kind == CommandKind::Move && Quiet(s, 24)) {                              // before the pole, on the side of the enemies: whoever stands beside it has it cut down together with himself
            Vec2 from{}; int n = 0;
            for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f) && Length(f.position - pole->position) <= rule.feltWithin) { from = from + f.position - pole->position; ++n; }
            const Vec2 place = pole->position + Normalized(from) * 1.8f;
            if (n && away < 1.4f && Length(place - me.position) > 0.3f) return Run(Normalized(place - me.position));
        }
        if (c.kind == CommandKind::Move && away > rule.radius * 0.8f && Dot(c.direction, home) < 0.0f && Quiet(s, 20)) return Run(Normalized(home) * 0.5f);
        return c;
    }

protected:
    // With 旗下枪列 he meets everything that the spear stops with the spear, as long as the circle helps him.
    bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const override {
        const Fighter& me = s.Hero();
        const Telegraph kind = MoveOf(threat)->telegraph;
        if (!hedges_ || (kind != Telegraph::Normal && kind != Telegraph::Heavy) || !s.world.InBanner(s.player) || (me.phase != Phase::Brace && eta < 10)) return Blade::Defend(s, threat, eta, out);
        const Vec2 to = threat.position - me.position;
        const bool set = me.phase == Phase::Brace && Dot(me.facing, Normalized(to)) > 0.75f;
        if (me.phase == Phase::Brace && !set && eta < 4) return Blade::Defend(s, threat, eta, out);
        out = set ? Command{} : Command{CommandKind::Brace, to, {}};
        return eta <= 24;
    }

private:
    static int Near(const Sim& s, Vec2 at, float reach) { int n = 0; for (const Fighter& f : s.world.Fighters()) n += f.team == Team::Enemy && InFight(f) && Length(f.position - at) <= reach; return n; }
    static bool Quiet(const Sim& s, int ticks) { for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) if (const int eta = ch2::EtaOf(s, f); eta >= 0 && eta < ticks) return false; return s.world.Projectiles().empty(); }
    static Command Plant(Sim& s) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return {}; }
    bool Sensible(const Sim& s) const {
        if (!cloth_.wary) return true;
        return std::none_of(s.world.Fighters().begin(), s.world.Fighters().end(), [](const Fighter& f) { return f.team == Team::Enemy && InFight(f) && (ch2::Shot(f) || f.def.id == ch3::kDuelist || f.def.id == ch3::kAmbusher); });
    }
    Cloth cloth_;
    const BoonEffects* effects_;
    bool hedges_, kindles_, giving_ = false, useless_ = false;
    Tick lastHit_ = 0, stands_ = 0, again_ = 0;
};

// Whether a boon does something only for somebody who plants the banner. 不举旗 is the opposite: nobody wants it together with one of these. 绣名 and 背旗 help him who
// leaves it on his back as well.
inline bool ForTheBanner(const std::string& id) { const std::string& does = Boon(Fourfold(), id).behaviour; return does.rfind("banner_", 0) == 0 && does != "banner_none" && does != "banner_names" && does != "banner_carried"; }
// How somebody goes about it who looks at what he owns: he plants it when a boon makes that worth his while, against those who come up to him, and gives it up to them.
inline Cloth WayOf(const std::vector<std::string>& boons) { return !moon::Has(boons, "boon_no_banner") && std::any_of(boons.begin(), boons.end(), ForTheBanner) ? Wary(kLeaves) : kNever; }
// He takes nothing that what he owns already has made useless to him.
inline std::vector<BoonDef> Useful(std::vector<BoonDef> offers, const std::vector<std::string>& boons) {
    const bool without = moon::Has(boons, "boon_no_banner"), with = std::any_of(boons.begin(), boons.end(), ForTheBanner);
    std::erase_if(offers, [&](const BoonDef& b) { return (without && ForTheBanner(b.id)) || (with && b.id == "boon_no_banner"); });
    return offers;
}

// ---- One room ------------------------------------------------------------------------------------------------------------------------------------

struct Fought : moon::Fought { int inside = 0; Retainer::Told told; };
inline Fought FightRoom(const std::string& id, const FightPlan& plan, const FighterDef& hero, BoonEffects& boons, const std::vector<std::string>& owned, const Fencer& skill, const Cloth& cloth, std::uint64_t seed, bool endlessly = false) {
    Fought out;
    if (plan.enemies.empty()) { out.won = true; return out; }
    static std::map<std::string, career::Place> places;
    if (!places.count(id)) places.emplace(id, ch4::PlaceFor(id));
    Rng rng(seed);
    ch4::Field s(places.at(id), rng.Next(), hero, AttackersAllowed(CombatWorld(), plan.extraAttackers));
    for (std::size_t i = 0; i < plan.enemies.size(); ++i) {
        s.Enter(plan.enemies[i], false);
        if (static_cast<int>(i) != plan.veteran) continue;
        Fighter& f = *s.world.FindMutable(s.enemies.back().id);
        f.def.maxHealth *= plan.veteranHealth; f.def.maxPosture *= plan.veteranPosture; f.health = f.def.maxHealth;
    }
    boons.EnterRoom(s.world, s.player);
    Retainer hands(skill, cloth, rng.Next(), owned, &boons);
    career::GetsLoose loose;
    const float before = s.Hero().health;
    std::string lastBlow = plan.enemies.front();
    std::size_t wave = 0;
    Tick quiet = 0;
    while (s.Hero().phase != Phase::Dead && !out.endless) {
        if (wave < plan.waves.size() && s.Standing() <= plan.waves[wave].whenLeft && ++quiet > plan.waves[wave].after) { for (const std::string& one : plan.waves[wave].enemies) s.Enter(one, true); ++wave; quiet = 0; }
        if (s.Standing() == 0 && wave == plan.waves.size()) break;
        s.tokens.SetCapacity(AttackersAllowed(s.world, plan.extraAttackers));
        ch3::StepRoom(s, loose(s, hands(s)));
        out.inside += s.world.InBanner(s.player);
        for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0 && e.attacker != kNoFighter && e.attacker != s.player) lastBlow = s.world.Find(e.attacker)->def.id;
        if (Fighter& me = *s.world.FindMutable(s.player); endlessly && me.health < 45.0f && me.phase != Phase::Dead) { out.lost += me.def.maxHealth - me.health; me.health = me.def.maxHealth; }
        out.endless = ++out.ticks > moon::kEndless;
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost += before - s.Hero().health;
    out.parried = hands.parried;
    out.told = hands.told;
    if (!out.won) out.killer = lastBlow;
    return out;
}

// ---- One way through the chapter -----------------------------------------------------------------------------------------------------------------

struct Trip : moon::Trip { Retainer::Told told; double seconds = 0, inside = 0; };
// How he uses the banner may hang on what he has found so far.
using Wont = std::function<Cloth(const std::vector<std::string>&)>;
// As moon::Walk for chapter 3: boons is what he owns from the beginning, choose what he takes on the way.
inline Trip Walk(std::uint64_t seed, const Fencer& skill, const Wont& cloth, const std::vector<std::string>& boons, const moon::Choice& choose, bool endlessly, const std::string& school = {}, Profile* known = nullptr) {
    Trip trip;
    Rng rng(seed);
    Profile fresh = Hatamoto();
    Profile& profile = known ? *known : fresh;
    const float health = Kit(Rank::Hatamoto).maxHealth;
    RunDirector director(Fourfold(), profile);
    director.SetBaseHealth(health);
    CHECK(director.Begin("ch4", rng.Next()).ok);
    if (choose) { const auto start = director.StartOffers(); if (const BoonDef* b = choose(start, rng)) CHECK(director.TakeStart(b->id).ok); }
    for (const std::string& id : boons) if (!moon::Has(profile.run.boons, id)) profile.run.boons.push_back(id);
    const FighterDef body = ch4::Bearer(health);
    if (!boons.empty()) profile.run.health = director.ApplyBoons(body).maxHealth;
    for (;;) {
        const auto doors = director.Doors();
        CHECK(!doors.empty()); if (doors.empty()) return trip;
        const float share = profile.run.health / health;
        const auto easy = [&](const RoomChoice& door) { return share >= 0.5f || (door.kind != RoomKind::Elite && door.risk.empty()); };
        std::vector<const RoomChoice*> open;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Rest && share < 0.6f && !endlessly) open.push_back(&door);
        if (open.empty() && !school.empty()) for (const RoomChoice& door : doors) if (door.rewardPreview.find(school) != std::string::npos && easy(door)) open.push_back(&door);
        if (open.empty()) for (const RoomChoice& door : doors) if (easy(door)) open.push_back(&door);
        if (open.empty()) for (const RoomChoice& door : doors) open.push_back(&door);
        const RoomChoice door = *open[rng.Below(static_cast<std::uint32_t>(open.size()))];
        CHECK(director.Enter(door.roomId).ok);
        if (door.kind == RoomKind::Boss) { trip.rooms = Field4().roomsBeforeBoss; trip.atTheDoor = true; trip.boons = profile.run.boons; trip.health = profile.run.health; return trip; }
        const FightPlan plan = director.Plan();
        BoonEffects effects(Fourfold(), profile.run);
        const Fought fight = FightRoom(door.roomId, plan, director.ApplyBoons(body), effects, profile.run.boons, skill, cloth(profile.run.boons), rng.Next(), endlessly);
        trip.lost += static_cast<double>(fight.lost); trip.parried += fight.parried; trip.fights += !plan.enemies.empty(); trip.endless = trip.endless || fight.endless;
        trip.told.planted += fight.told.planted; trip.told.pulled += fight.told.pulled; trip.told.given += fight.told.given; trip.told.fell += fight.told.fell; trip.told.caught += fight.told.caught;
        trip.seconds += fight.ticks / 60.0; trip.inside += fight.inside / 60.0;
        if (!fight.won) { trip.rooms = profile.run.depth; trip.boons = profile.run.boons; trip.killer = fight.killer; return trip; }
        const float most = director.ApplyBoons(body).maxHealth;
        if (!plan.enemies.empty()) profile.run.health = std::min(profile.run.health + director.FightWon(), most);
        if (endlessly) profile.run.health = most;
        if (!choose) continue;
        std::vector<BoonDef> offers = director.Offers();
        std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
        if (const BoonDef* b = choose(offers, rng)) CHECK(director.Take(b->id).ok);
    }
}

inline Trip Walk(std::uint64_t seed, const Fencer& skill, const Cloth& cloth, const std::vector<std::string>& boons, const moon::Choice& choose, bool endlessly, const std::string& school = {}, Profile* known = nullptr) {
    return Walk(seed, skill, [cloth](const std::vector<std::string>&) { return cloth; }, boons, choose, endlessly, school, known);
}

}  // namespace flag
