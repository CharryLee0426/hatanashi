#pragma once
// A samurai on his way through chapter 3, for comparing boons: the program of BotsCh3.h with hands that shake. The rooms are its plans.
// It says which boon helps more than another. How hard the chapter is and how anything feels, it does not say.
#include "BotsCh3.h"
#include "Hata/Boons.h"

namespace moon {
using namespace room;

inline bool Has(const std::vector<std::string>& items, std::string_view item) { return std::find(items.begin(), items.end(), item) != items.end(); }
inline const RunContent& All() { return Three().content; }
inline const ChapterDef& Castle() { return All().chapters.at(2); }

// ---- His blade -----------------------------------------------------------------------------------------------------------------------

// shake: by how many ticks he raises the guard too early or too late, one standard deviation. parries: the share of the blows that can be parried which
// he wants to parry; out of the way of the others he goes. waits: his whole fight is the parry. He goes up to them, lets them begin, meets arrows with the
// blade as well and strikes at whoever is open; at somebody who is not, only if nothing has come for two seconds. holds: he never parries on purpose but
// puts his guard up in good time and leaves it there. spends: he strikes as long as he has breath, whoever stands before him.
struct Fencer { const char* name; Tick fastest, slowest; float overlooks, shake, parries; bool waits = false, holds = false, spends = false; };
inline constexpr Fencer kSteady{"steady", 15, 25, 0.04f, 2.5f, 0.85f}, kMiddling{"middling", 20, 30, 0.14f, 4.0f, 0.7f}, kShaky{"shaky", 25, 35, 0.28f, 6.0f, 0.5f};
inline constexpr Fencer Dodging(Fencer f) { f.parries = 0.1f; return f; }
inline constexpr Fencer Waiting(Fencer f) { f.parries = 0.95f; f.waits = true; return f; }
inline constexpr Fencer Spending(Fencer f) { f.spends = true; return f; }
inline constexpr Fencer Holding(Fencer f) { f.parries = 0.95f; f.holds = true; return f; }

class Blade : public ch3::Swordsman {
public:
    int parried = 0;
    Blade(const Fencer& skill, std::uint64_t seed, const std::vector<std::string>& boons, const BoonEffects* effects) : Swordsman(seed, IdeasOf(skill), {skill.fastest, skill.slowest, skill.overlooks}), skill_(skill), dice_(seed ^ 0x51ed27u), effects_(effects),
        sharp_(Has(boons, "boon_clean_edge")), pledged_(Has(boons, "boon_moon_debt")), returns_(Has(boons, "boon_arrow_turn")) {}

    Command operator()(Sim& s) {
        const Fighter& me = s.Hero();
        window_ = Window(me);
        for (const CombatEvent& e : s.world.Events()) parried += e.target == s.player && e.outcome == HitOutcome::Parried;
        Command c = Swordsman::operator()(s);
        const bool free = me.phase == Phase::Idle || me.phase == Phase::Guard;
        // The answer to a parry comes straight out of the guard: a guard that is let go stays up until its window has closed, and the boons make that later.
        if (const Fighter* f = s.world.Find(thrown_); f && me.phase == Phase::Guard && c.kind == CommandKind::ReleaseGuard && (f->phase == Phase::Stagger || f->phase == Phase::Broken) && now_ - thrownAt_ < 30)
            if (const Command answer = Strike(s, *f, true); answer.kind == CommandKind::Attack) c = answer;
        if ((skill_.waits || returns_) && free && c.kind != CommandKind::Guard && c.kind != CommandKind::Attack) if (Command meets; MeetsArrow(s, meets)) return meets;
        return c;
    }

protected:
    bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const override {
        const Fighter& me = s.Hero();
        const MoveDef& move = *MoveOf(threat);
        if (move.telegraph != Telegraph::Normal && move.telegraph != Telegraph::Heavy) return Swordsman::Defend(s, threat, eta, out);
        Plan& plan = PlanFor(threat.id, threat.action.swing);
        if (!plan.parry) return Soldier::Defend(s, threat, std::max(eta - static_cast<int>(std::lround(plan.shake)), 0), out);       // his hands shake as much when he dodges
        if (skill_.holds) { out = Guard(DefenceAim(s.world, s.player, threat.position - me.position, false)); return eta <= 18; }
        if (me.phase != Phase::Guard && Swordsman::Defend(s, threat, eta, out) && out.kind == CommandKind::Dodge) return true;       // from two sides at once
        return Meets(s, threat.position, eta, plan, out);
    }
    bool HitOther(const Sim& s, const Fighter& foe, Command& out) override {
        if (skill_.spends && !foe.unseen) { out = s.Hero().stamina > 6 ? Assault(s, foe, Open(foe) && foe.phase == Phase::Broken ? Mine().heavy : Mine().light) : Run({}); return true; }
        if (!skill_.waits || foe.def.id == ch3::kDuelist || foe.def.id == ch3::kAmbusher || foe.def.id == ch2::kBomber) return Swordsman::HitOther(s, foe, out);
        for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && Attacking(f)) quietSince_ = now_;
        if (Open(foe) || now_ - quietSince_ > 120) return Swordsman::HitOther(s, foe, out);
        const Vec2 to = foe.position - s.Hero().position;
        out = Length(to) > 2.4f ? Run(to) : Run({});
        return true;
    }

private:
    static ch3::Ideas IdeasOf(const Fencer& skill) { ch3::Ideas ideas; if (skill.parries < 0.5f) ideas.sword = ch3::SwordIdea::Dodge; return ideas; }       // whoever does not parry the swordsman waits for the end of his string
    struct Plan { int swing = -1; bool parry = false; float shake = 0; bool raised = false; };        // raised: the guard that is up now went up for this blow

    // As long as the guard that he would raise now parries: the boons say it on their cards, and he knows what he has.
    Tick Window(const Fighter& me) const {
        if (pledged_) return 8;
        const Tick own = me.def.parryWindow, still = effects_ && effects_->Still() ? 15 : 0;
        return std::max(own, std::min<Tick>(16, std::max(own, still) + (sharp_ ? 3 : 0)));
    }
    // He aims for the middle of it.
    bool Meets(const Sim& s, Vec2 from, int eta, Plan& plan, Command& out) const {
        const Fighter& me = s.Hero();
        const float early = static_cast<float>(window_ - 1) * 0.5f + 1.0f + plan.shake;
        if (me.phase == Phase::Guard) {
            // Too early is too early: whoever has raised it for this blow holds it. The one before is let go, unless it still parries when this one lands or there is no time.
            if (!plan.raised && me.phaseTick + eta - 1 >= me.parryTicks && eta > 3) { out = Lower(); return true; }
        } else if (static_cast<float>(eta - 1) > early) return false;
        else plan.raised = true;
        out = Guard(DefenceAim(s.world, s.player, from - me.position, false));
        return true;
    }
    Plan& PlanFor(FighterId id, int swing) const {
        plans_.resize(std::max(plans_.size(), static_cast<std::size_t>(id) + 1));
        Plan& plan = plans_[static_cast<std::size_t>(id)];
        if (plan.swing != swing) plan = {swing, dice_.Unit() < skill_.parries, (dice_.Unit() + dice_.Unit() + dice_.Unit() + dice_.Unit() - 2.0f) * 1.732f * skill_.shake};
        return plan;
    }
    bool MeetsArrow(const Sim& s, Command& out) {
        const Fighter& me = s.Hero();
        for (const Projectile& p : s.world.Projectiles()) {
            const Vec2 to = me.position - p.position, way = Normalized(p.velocity);
            const Fighter* bow = s.world.Find(p.owner);
            const float along = Dot(to, way) - me.def.radius;
            if (!bow || !ch2::Shot(*bow) || ch2::Shot(*bow)->blockOnly || along < 0 || std::fabs(Dot(to, Side(way))) > 0.5f) continue;
            Plan& plan = PlanFor(p.owner, p.swing);
            const int eta = 1 + static_cast<int>(along / (Length(p.velocity) * kFixedDt));
            if (!plan.parry) return false;
            if (!Meets(s, bow->position, eta, plan, out)) out = Run({});                      // he lets it come
            return true;
        }
        // Whoever can send it back does not leave the line on which somebody draws.
        for (const Fighter& f : s.world.Fighters()) {
            const MoveDef* m = MoveOf(f);
            if (!returns_ || f.phase != Phase::Startup || !m || m->projectileSpeed <= 0 || m->blockOnly || m->damage <= 0 || !eyes_.Sees(f) || !Ahead(s, f) || Aside(s, f) > 0.6f || !PlanFor(f.id, f.action.swing).parry) continue;
            out = Run({});
            return true;
        }
        return false;
    }

    Fencer skill_;
    mutable Rng dice_;
    const BoonEffects* effects_;
    bool sharp_, pledged_, returns_;
    Tick window_ = 0, quietSince_ = 0;
    mutable std::vector<Plan> plans_;           // by fighter id
};

// ---- One room ------------------------------------------------------------------------------------------------------------------------------

struct Fought { bool won = false, endless = false; int ticks = 0, parried = 0; float lost = 0; std::string killer; };
constexpr int kEndless = 5 * 60 * 60;

// `endlessly`: he never falls. Whenever he is nearly down he has all his health again, and what he loses is only written down.
inline Fought FightRoom(const std::string& id, const FightPlan& plan, const FighterDef& hero, BoonEffects& boons, const std::vector<std::string>& owned, const Fencer& skill, std::uint64_t seed, bool endlessly = false) {
    Fought out;
    if (plan.enemies.empty()) { out.won = true; return out; }
    static std::map<std::string, ch3::Plan> places;
    if (!places.count(id)) {
        if (id != "room_ch3_nameless_mound") places.emplace(id, ch3::PlanOf(id));
        else { ch3::Plan& mound = places[id]; mound.edge = 9; mound.start = {-7.5f, 0}; mound.spawns = career::Ring(9); }           // the hidden room is nobody's but an open circle
    }
    Rng rng(seed);
    ch3::Field s(places.at(id), rng.Next(), hero, AttackersAllowed(CombatWorld(), plan.extraAttackers));
    for (std::size_t i = 0; i < plan.enemies.size(); ++i) {
        s.Enter(plan.enemies[i]);
        if (static_cast<int>(i) != plan.veteran) continue;
        Fighter& f = *s.world.FindMutable(s.enemies.back().id);
        f.def.maxHealth *= plan.veteranHealth; f.def.maxPosture *= plan.veteranPosture; f.health = f.def.maxHealth;
    }
    boons.EnterRoom(s.world, s.player);
    Blade hands(skill, rng.Next(), owned, &boons);
    career::GetsLoose loose;
    const float before = s.Hero().health;
    std::string lastBlow = plan.enemies.front();
    std::size_t wave = 0;
    Tick quiet = 0;
    while (s.Hero().phase != Phase::Dead && !out.endless) {
        if (wave < plan.waves.size() && Living(s) <= plan.waves[wave].whenLeft && ++quiet > plan.waves[wave].after) { for (const std::string& one : plan.waves[wave].enemies) s.Enter(one); ++wave; quiet = 0; }
        if (Living(s) == 0 && wave == plan.waves.size()) break;
        s.tokens.SetCapacity(AttackersAllowed(s.world, plan.extraAttackers));
        s.Advance(loose(s, hands(s)));
        for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0 && e.attacker != kNoFighter && e.attacker != s.player) lastBlow = s.world.Find(e.attacker)->def.id;
        if (Fighter& me = *s.world.FindMutable(s.player); endlessly && me.health < 45.0f && me.phase != Phase::Dead) { out.lost += me.def.maxHealth - me.health; me.health = me.def.maxHealth; }
        out.endless = ++out.ticks > kEndless;
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost += before - s.Hero().health;
    out.parried = hands.parried;
    if (!out.won) out.killer = lastBlow;
    return out;
}

// ---- One way through the chapter ----------------------------------------------------------------------------------------------------------------

using Choice = std::function<const BoonDef*(const std::vector<BoonDef>&, Rng&)>;

// What somebody goes for who wants one school: its boons, and the doors that promise them.
inline const BoonDef* OfSchool(const std::string& school, const std::vector<BoonDef>& offers, Rng& rng) {
    std::vector<const BoonDef*> own;
    for (const BoonDef& b : offers) if (!school.empty() && b.school == school) own.push_back(&b);
    if (own.empty()) for (const BoonDef& b : offers) own.push_back(&b);
    return own.empty() ? nullptr : own[rng.Below(static_cast<std::uint32_t>(own.size()))];
}

struct Trip { int rooms = 0, fights = 0, parried = 0; bool atTheDoor = false, endless = false; double lost = 0; std::vector<std::string> boons; float health = 0; std::string killer; };
// boons: what he owns from the beginning. choose: what he takes on the way, nothing if it is empty. endlessly: see FightRoom; then he comes to every fight with all his health.
inline Trip Walk(std::uint64_t seed, const Fencer& skill, const std::vector<std::string>& boons, const Choice& choose, bool endlessly, const std::string& school = {}, Profile* known = nullptr) {
    Trip trip;
    Rng rng(seed);
    Profile fresh = Samurai();
    Profile& profile = known ? *known : fresh;
    const float health = Kit(Rank::Samurai).maxHealth;
    RunDirector director(All(), profile);
    director.SetBaseHealth(health);
    CHECK(director.Begin("ch3", rng.Next()).ok);
    if (choose) { const auto start = director.StartOffers(); if (const BoonDef* b = choose(start, rng)) CHECK(director.TakeStart(b->id).ok); }
    for (const std::string& id : boons) if (!Has(profile.run.boons, id)) profile.run.boons.push_back(id);
    const FighterDef body = ch3::Hero(health);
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
        if (door.kind == RoomKind::Boss) { trip.rooms = Castle().roomsBeforeBoss; trip.atTheDoor = true; trip.boons = profile.run.boons; trip.health = profile.run.health; return trip; }
        const FightPlan plan = director.Plan();
        BoonEffects effects(All(), profile.run);
        const Fought fight = FightRoom(door.roomId, plan, director.ApplyBoons(body), effects, profile.run.boons, skill, rng.Next(), endlessly);
        trip.lost += static_cast<double>(fight.lost); trip.parried += fight.parried; trip.fights += !plan.enemies.empty(); trip.endless = trip.endless || fight.endless;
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

}  // namespace moon
