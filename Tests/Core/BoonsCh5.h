#pragma once
// The general on his way through chapter 5, for comparing boons: the whole man of Career5.h, who fights, plants his banner and gives his orders, in one of the ways in which orders can be
// given. The rooms are its places with the people of the data, and behind the last door stands 严景 himself. So this says which boon helps more than another. How hard the chapter is, or how it
// feels, it does not say.
#include "Career5.h"

#if defined(__SANITIZE_ADDRESS__)
#define HATA_BATON_SLOW 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_BATON_SLOW 1
#endif
#endif

namespace baton {
// With the sanitizers everything takes ten times as long: there these scenes only look for crashes, with a few players, and nothing is said about how often who wins.
#if defined(HATA_BATON_SLOW)
inline constexpr bool kSlowBuild = true;
#else
inline constexpr bool kSlowBuild = false;
#endif
using namespace room;
using career5::Five; using career5::Keep; using career5::Kind; using career5::Past; using career5::WholeMan;
using Ids = std::vector<std::string>;

// ---- How he gives his orders -----------------------------------------------------------------------------------------------------------------------

// orders: he gives them at all. first: the order for which he looks at every chance that it has; None = whichever fits, as Commander has it. need: he spends one on those who look as dangerous
// as that, on others only what he has left over; above 20 there is nobody like that. calls: when he is badly hurt and 应名 has not healed him yet, he gives one, whatever it is good for.
// hold, fear: the two who hold go in against more of them than usual, and for less. walls: the bundles as soon as anybody stands there with a gun or a bow, and otherwise what fits.
struct Way { const char* name; bool orders = true; OrderKind first = OrderKind::None; float need = 7.0f; bool calls = false; int hold = 3; float fear = 2.0f; bool walls = false; };
inline constexpr Way kFits{"what fits"}, kNever{"never", false}, kVolleys{"volleys", true, OrderKind::Volley}, kCharges{"charges", true, OrderKind::Charge}, kShields{"shields", true, OrderKind::Shield},
    kCalls{"when hurt", true, OrderKind::None, 7.0f, true}, kSparing{"sparing", true, OrderKind::None, 13.0f},
    kHolds{"holds more", true, OrderKind::None, 7.0f, false, 5, 1.0f}, kWalls{"walls", true, OrderKind::None, 7.0f, false, 3, 2.0f, true};

class Captain {
public:
    Captain(WholeMan man, const Way& way, int fightsAfter, const BoonEffects* effects) : way_(way), after_(fightsAfter), effects_(effects), man_(std::move(man), Habit(way), fightsAfter) {}
    int given[4] = {};
    Command operator()(Sim& s) {
        const int before = Sum();
        const Command c = man_(s);
        for (int k = 0; k < 4; ++k) given[k] = man_.given[k] + own_[k];
        const Baton* baton = s.world.Orders();
        if (!way_.orders || (Sum() != before && !way_.walls) || !baton || baton->away || baton->kind != OrderKind::None || baton->left <= 0 || baton->men.empty() || s.world.Now() < again_) return c;
        const Fighter& me = s.Hero();
        const bool hurt = way_.calls && effects_ && effects_->HearsHisName() && me.health <= me.def.maxHealth * 0.4f;
        if (!hurt && ((way_.first == OrderKind::None && !way_.walls) || baton->given >= 3)) return c;
        if (me.phase != Phase::Idle && me.phase != Phase::Guard) return c;
        float danger = 0; int guns = 0;
        for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) { if (const int eta = ch2::EtaOf(s, f); eta >= 0 && eta < 24) return c; danger += Fears(f.def.id); guns += f.def.id == "enemy_musketeer" || f.def.id == "enemy_archer"; }
        if (!hurt && danger < way_.need && baton->left <= after_) return c;
        if (!hurt && way_.walls && (guns == 0 || baton->given > 0)) return c;
        Vec2 aim;
        for (const OrderKind kind : hurt ? std::vector<OrderKind>{OrderKind::Volley, OrderKind::Shield} : std::vector<OrderKind>{way_.walls ? OrderKind::Shield : way_.first}) {
            if (!Fits(s, me, kind, aim)) continue;
            again_ = s.world.Now() + 60; ++own_[static_cast<int>(kind)]; ++given[static_cast<int>(kind)];
            s.world.Submit(s.player, orders::Orders(kind, aim));
            break;
        }
        return c;
    }

private:
    static career5::OrderHabit Habit(const Way& way) { career5::OrderHabit h; h.need = way.need; h.hold = way.hold; h.fear = way.fear; if (!way.orders || way.first != OrderKind::None) { h.inRoom = 0; h.muster = false; } return h; }
    int Sum() const { return man_.given[1] + man_.given[2] + man_.given[3]; }
    static float Fears(const std::string& id) { return id == "enemy_duelist" || id == "enemy_monk" ? 5.0f : id == "enemy_grappler" || id == "enemy_ambusher" ? 3.0f : id == "enemy_musketeer" ? 2.5f : id == "enemy_shield_bearer" || id == "enemy_spear_wall" || id == "enemy_bomber" || id == "enemy_charger" ? 2.0f : 1.0f; }
    static bool Holds(const std::string& id) { return id != "enemy_musketeer" && id != "enemy_archer" && id != "enemy_charger" && id != "enemy_bomber" && id != "enemy_ambusher" && id != "enemy_drummer"; }      // as Commander
    static bool Fits(const Sim& s, const Fighter& me, OrderKind kind, Vec2& aim) {
        std::vector<const Fighter*> open, hold; const Fighter* next = nullptr; int standing = 0;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team != Team::Enemy || !InFight(f) || f.unseen) continue;
            const float far = Length(f.position - me.position); ++standing;
            if (!next || far < Length(next->position - me.position)) next = &f;
            const bool sheltered = std::any_of(s.world.Props().begin(), s.world.Props().end(), [&](const Prop& p) { const Vec2 way = f.position - me.position, to = p.position - me.position; const float along = far > 0 ? Dot(to, way) / far : 0; return p.def.kind == PropKind::Cover && along > 0 && along < far && std::fabs(way.x * to.y - way.y * to.x) < p.def.radius * far; });
            if (f.def.id != "enemy_shield_bearer" && far < 14 && !sheltered) open.push_back(&f);
            if (Holds(f.def.id)) hold.push_back(&f);
        }
        if (!next) return false;
        aim = Normalized(next->position - me.position);
        if (kind == OrderKind::Shield) return standing >= 2;
        if (kind == OrderKind::Charge) { if (hold.size() < 2) return false; aim = Normalized(hold.front()->position - me.position); return true; }
        std::size_t most = 0; Vec2 where;
        for (const Fighter* f : open) for (const Fighter* g : open) { const Vec2 way = Normalized(Normalized(f->position - me.position) + Normalized(g->position - me.position)); std::size_t n = 0; for (const Fighter* h : open) n += Dot(Normalized(h->position - me.position), way) > 0.87f; if (n > most) { most = n; where = way; } }
        aim = where;
        return most >= 2;
    }
    Way way_;
    int after_;
    const BoonEffects* effects_;
    career5::Commander<WholeMan> man_;
    int own_[4] = {};
    Tick again_ = 0;
};
// He never falls: whenever he is nearly down he has all his health again, and what he loses is only written down.
struct Unending { Captain man; float lost = 0; Command operator()(Sim& s) { if (Fighter& me = *s.world.FindMutable(s.player); me.health < 45.0f && me.phase != Phase::Dead) { lost += me.def.maxHealth - me.health; me.health = me.def.maxHealth; } return man(s); } };

// ---- One way through the chapter --------------------------------------------------------------------------------------------------------------------

using Choice = std::function<const BoonDef*(const std::vector<BoonDef>&, const Ids&, Rng&)>;
struct Man { Kind kind; Way way; bool dodges = false; std::string school; float thinks = 1.0f; };         // school: whose doors he looks for; thinks: in how many rooms he thinks of the orders at all
struct Trip {
    int rooms = 0, fights = 0, given = 0, men = 0; bool atTheDoor = false, cleared = false, endless = false; double lost = 0, seconds = 0; Ids boons; float health = 0; std::string killer; int left = 0; double boss = 0;
    double Each() const { return lost / std::max(fights, 1); }
};
// own: what he has from the beginning. choose: what he takes on the way; nothing if it is empty. unending: see Unending; then he comes into every fight with all his health. boss: he goes through
// the last door too, `met` times he has been there. wayOf: how he gives his orders may hang on what he has found so far.
inline Trip Walk(std::uint64_t seed, const Man& who, const Past& past, const Ids& own, const Choice& choose, bool unending, Profile& profile, bool boss = false, int met = 0, const std::function<Way(const Ids&)>& wayOf = {}, Past* learns = nullptr) {
    Trip trip; Rng rng(seed); const RunContent& all = Five().content; RunDirector director(all, profile);
    const float health = HeroIn(all, "ch5", Rank::Taisho).maxHealth, help = HelpingHand(all, profile, "ch5"), full = health + help;
    FighterDef body = HeroIn(all, "ch5", Rank::Taisho); body.maxHealth = full; director.SetBaseHealth(health, help);
    CHECK(director.Begin("ch5", rng.Next()).ok);
    Rng dice(rng.Next());
    if (choose) { const auto start = director.StartOffers(); if (const BoonDef* b = choose(start, profile.run.boons, dice)) CHECK(director.TakeStart(b->id).ok); }
    for (const std::string& id : own) if (!career::Has(profile.run.boons, id)) profile.run.boons.push_back(id);
    if (!own.empty()) profile.run.health = director.ApplyBoons(body).maxHealth;
    moon::Fencer hands = career4::Practised(who.kind.same.same.hands, past.runs); if (who.dodges) hands = moon::Dodging(hands);
    for (;;) {
        const std::vector<RoomChoice> doors = director.Doors(); CHECK(!doors.empty()); if (doors.empty()) return trip;
        const float share = profile.run.health / full; const auto easy = [&](const RoomChoice& d) { return share >= 0.5f || (d.kind != RoomKind::Elite && d.risk.empty()); };
        std::vector<const RoomChoice*> open;
        if (!unending) for (const RoomChoice& d : doors) if (d.kind == RoomKind::Rest && share < 0.6f) open.push_back(&d);
        if (open.empty() && !who.school.empty()) for (const RoomChoice& d : doors) if (d.rewardPreview.find(who.school) != std::string::npos && easy(d)) open.push_back(&d);
        if (open.empty()) for (const RoomChoice& d : doors) if (easy(d)) open.push_back(&d);
        if (open.empty()) for (const RoomChoice& d : doors) open.push_back(&d);
        const RoomChoice door = *open[rng.Below(static_cast<std::uint32_t>(open.size()))]; CHECK(director.Enter(door.roomId).ok);
        const FighterDef hero = director.ApplyBoons(body); BoonEffects effects(all, profile.run);
        const std::uint64_t mind = rng.Next(), room = rng.Next(); const bool thinks = rng.Unit() < who.thinks;
        if (door.kind == RoomKind::Boss) {
            trip.rooms = Keep().roomsBeforeBoss; trip.atTheDoor = true; trip.boons = profile.run.boons; trip.health = profile.run.health; trip.left = profile.run.orders;
            if (!boss) return trip;
            const career5::Fought f = career5::kGenkei(director, profile, hero, effects, who.kind, met, room); trip.cleared = f.won; trip.boss = static_cast<double>(f.bossLeft); trip.endless = trip.endless || f.endless;
            if (f.won) director.DefeatBoss(); else director.Die(f.killer);
            return trip;
        }
        const FightPlan plan = director.Plan(); career5::Fought fight; float beside = 0; if (unending) profile.run.health = hero.maxHealth;
        if (plan.enemies.empty()) fight.won = true;
        else {
            Captain general(career5::TheWholeMan(who.kind.same, hands, past, mind, profile.run.boons, &effects), !thinks ? kNever : wayOf ? wayOf(profile.run.boons) : who.way, Keep().roomsBeforeBoss - profile.run.depth, &effects);
            if (unending) { Unending man{std::move(general)}; fight = career5::FightRoom(career5::PlaceOf(door.roomId), plan, hero, &effects, &director, man, room); beside = man.lost; }
            else fight = career5::FightRoom(career5::PlaceOf(door.roomId), plan, hero, &effects, &director, general, room);
            if (learns) { std::set<std::string> kinds(plan.enemies.begin(), plan.enemies.end()); for (const WaveDef& w : plan.waves) kinds.insert(w.enemies.begin(), w.enemies.end()); for (const std::string& id : kinds) ++learns->fought[id]; }
            ++trip.fights; trip.lost += static_cast<double>(fight.lost + beside); trip.given += fight.given; trip.men += fight.fell; trip.seconds += fight.ticks / 60.0; trip.endless = trip.endless || fight.endless;
        }
        if (!fight.won) { trip.rooms = profile.run.depth - 1; trip.boons = profile.run.boons; trip.killer = fight.killer; director.Die(fight.killer); return trip; }
        const float most = director.ApplyBoons(body).maxHealth;
        if (fight.came) profile.run.health = std::min(profile.run.health + director.FightWon(), most);
        if (unending) profile.run.health = most;
        if (!choose) continue;
        std::vector<BoonDef> offers = director.Offers(); std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
        if (const BoonDef* b = choose(offers, profile.run.boons, dice)) CHECK(director.Take(b->id).ok);
    }
}
// Somebody in the middle of the chapter: he has met everybody a few times and has died twice.
inline Past Midway() { Past past; past.runs = 2; for (const std::string& id : Taisho().metEnemies) past.fought[id] = 3; return past; }
inline bool Given(const std::string& id) { return Boon(Five().content, id).school == "军配"; }

struct Gain { double mean = 0, error = 0; };
inline Gain Of(const std::vector<double>& all, double unit = 1) {
    Gain g; for (const double x : all) g.mean += x / unit / static_cast<double>(all.size());
    for (const double x : all) g.error += (x / unit - g.mean) * (x / unit - g.mean);
    g.error = std::sqrt(g.error) / static_cast<double>(all.size()); return g;
}

}  // namespace baton
