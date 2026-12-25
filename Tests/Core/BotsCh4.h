#pragma once
// The two enemies of chapter 4 in the simulated room, and the programs that fight them: the swordsman of chapter 3 a year later. What sets the programs apart is again one
// idea about one enemy: the right one, or one of the wrong ones of DESIGN.md 3.3. With all of them goes the banner, used well, used badly or left at home
// (BotsBanner.h). They prove that the rules ask for an answer; how hard it is for a person to find or to give, and how it feels, they cannot tell.
#include "BotsBanner.h"
#include <array>

namespace ch4 {
using ch2::Maker;
using ch2::StateOf;
using ch2::StepRoom;

inline const std::string kMonk = "enemy_monk", kDrummer = "enemy_drummer";
inline bool IsOurs(const std::string& id) { return id == kMonk || id == kDrummer; }

// ---- One man, several ideas -----------------------------------------------------------------------------------------------------------------

// Parry: both of them. StepsIn: to his chest while the blade is still drawn back, and parries when it is too late for that. DodgesIn: the same with one jump. The other
// three are the ways of the last three chapters: DodgesAside just before the blade is there; DodgesBack, as often as he has breath; Circles: goes round him.
enum class SweepIdea { Parry, StepsIn, DodgesIn, DodgesAside, DodgesBack, Circles };
// GoesThrough: past the others and at the drummer first. Plants: goes to him, puts the banner beside him, and fights the others there. FrontFirst: those who stand in front first, and him last.
enum class DrumIdea { GoesThrough, Plants, FrontFirst };
struct Ideas : ch3::Ideas { SweepIdea sweep = SweepIdea::Parry; DrumIdea drum = DrumIdea::GoesThrough; };

class Vassal : public ch3::Swordsman {
public:
    explicit Vassal(std::uint64_t seed, Ideas ideas = {}, ch2::Reaction reaction = {}) : Swordsman(seed, ideas, reaction), his_(ideas) {}
    void Think(const Ideas& ideas) { Swordsman::Think(ideas); his_ = ideas; }

    // Plant takes the place of no other command, so he submits it himself.
    Command operator()(Sim& s) {
        const Fighter& me = s.Hero();
        Command c = Swordsman::operator()(s);
        const Fighter* drummer = Drums(s);
        const bool there = drummer && Length(drummer->position - me.position) < kBeside, free = me.phase == Phase::Idle || me.phase == Phase::Guard;
        if (his_.drum == DrumIdea::Plants && there && free && soonest_ > 26 && me.def.canPlant && me.plant.wait == 0 && !s.world.BannerOf(s.player)) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return {}; }
        // Nobody has touched anybody for eight seconds: two spears behind their guards and he round them, and so they would go on. For a second he stops waiting for his moment.
        for (const CombatEvent& e : s.world.Events()) if (e.attacker == s.player || e.target == s.player) met_ = s.world.Now();
        if (const Tick quiet = s.world.Now() - met_; quiet > 480 && c.kind == CommandKind::Move && soonest_ > 26) if (const Fighter* near = Nearest(s)) { if (quiet > 540) met_ = s.world.Now(); return Strike(s, *near, false); }
        return c;
    }

protected:
    const KitDef& Mine() const override { return Kit(Rank::Hatamoto); }
    static const Fighter* Drums(const Sim& s) { return Nearest(s, [](const Fighter& f) { return f.def.id == kDrummer; }); }

    bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const override {
        const Fighter& me = s.Hero();
        const MoveDef& move = *MoveOf(threat);
        if (threat.def.id != kMonk || move.telegraph != Telegraph::Undodgeable) return Swordsman::Defend(s, threat, eta, out);
        const Vec2 from = me.position - threat.position, away = Normalized(from);
        const bool breath = Affords(s, me.def.dodgeCost);
        const float distance = Length(from);
        const auto parry = [&] { if (eta > 3 + eyes_.Early(threat)) return false; out = Guard(DefenceAim(s.world, s.player, from * -1.0f, false)); return true; };
        const auto dodge = [&](Vec2 way, int when) { if (!breath) { out = Guard(from * -1.0f); return eta <= 14; } if (eta > when + eyes_.Early(threat)) return false; out = ::room::Dodge(way); return true; };
        switch (his_.sweep) {
            case SweepIdea::Parry: return parry();
            case SweepIdea::StepsIn: {
                const float chest = move.innerRadius - 0.25f;                              // where he is sure that it goes over him
                if (distance <= chest) { out = Assault(s, threat, Mine().light); return true; }
                if ((distance - chest) / (me.def.moveSpeed * kFixedDt) > static_cast<float>(eta) + 2) { if (breath && eta >= 5 && eta <= 9 && distance < 3.4f) { out = ::room::Dodge(away * -1.0f); return true; } return parry(); }
                out = Run(away * -1.0f);
                return true;
            }
            case SweepIdea::DodgesIn: return dodge(away * -1.0f, 5);
            case SweepIdea::DodgesAside: case SweepIdea::Circles: return dodge(Side(away) * (Dot(Side(away), me.position) > 0 ? -1.0f : 1.0f), 2);
            case SweepIdea::DodgesBack: return dodge(away, 4);
        }
        return false;
    }
    float Bias(const Sim& s, const Fighter& f) const override {
        if (f.def.id == kDrummer) {
            if (Living(s) == 1) return 0.0f;
            const bool dead = his_.drum == DrumIdea::Plants && s.world.DrumSilent(f.position);
            return his_.drum == DrumIdea::FrontFirst || dead ? 20.0f : -20.0f;
        }
        // He falls last, and never stops anybody for long; but while the long blade goes round, his chest is the best place to be.
        if (f.def.id == kMonk) return Attacking(f) && MoveOf(f)->telegraph == Telegraph::Undodgeable ? -3.0f : 2.0f;
        return Swordsman::Bias(s, f);
    }
    bool HitOther(const Sim& s, const Fighter& foe, Command& out) override {
        const Fighter& me = s.Hero();
        const Vec2 to = foe.position - me.position, way = Normalized(to);
        if (foe.def.id == kDrummer) {
            // Somebody stands in his way: one jump past him, as long as he keeps breath for another.
            const bool barred = std::any_of(s.world.Fighters().begin(), s.world.Fighters().end(), [&](const Fighter& f) { const Vec2 at = f.position - me.position; return f.team == Team::Enemy && InFight(f) && f.id != foe.id && Dot(at, way) > 0 && Dot(at, way) < 1.7f && std::fabs(Dot(at, Side(way))) < 0.9f; });
            out = barred && Length(to) > 3.0f && Affords(s, 2 * me.def.dodgeCost) ? ::room::Dodge(way) : Strike(s, foe, false);
            return true;
        }
        if (foe.def.id != kMonk) return Swordsman::HitOther(s, foe, out);
        if (his_.sweep == SweepIdea::Circles && Length(to) < 4.0f && !Open(foe)) {        // as round a spear: always beside him, and a blow when he shows his back
            if (Dot(foe.facing, way) > 0.1f) { out = Strike(s, foe, false); return true; }
            const Vec2 side = Dot(Side(foe.facing), way * -1.0f) < 0 ? Side(way) : Side(way) * -1.0f;
            out = Run(Normalized(side + way * (Length(to) - 1.8f)));
            return true;
        }
        // Once he has seen the blade go back he begins nothing more. Beside somebody who stands there free he waits for the blow, and cuts when it has gone by.
        const bool waits = Length(to) < 2.6f && !Open(foe);
        out = soonest_ < 40 || waits ? Run(way * (Length(to) > 1.2f ? 1.0f : 0.0f)) : Strike(s, foe, false);
        return true;
    }

    static constexpr float kBeside = 3.2f;
    Ideas his_;
    Tick met_ = 0;
};
inline Maker With(Ideas ideas, ch2::Reaction reaction = {}) { return [=](std::uint64_t seed) { return Bot([man = Vassal(seed, ideas, reaction)](Sim& s) mutable { return man(s); }); }; }
inline Ideas Thinks(SweepIdea sweep) { Ideas ideas; ideas.sweep = sweep; return ideas; }
inline Ideas Thinks(DrumIdea drum) { Ideas ideas; ideas.drum = drum; return ideas; }

// ---- People --------------------------------------------------------------------------------------------------------------------------------

// Somebody who has learned nothing about this chapter: ch3::Stranger, whose habit it is to jump to the side of whatever comes. From a flat blade as well.
class Newcomer {
public:
    explicit Newcomer(std::uint64_t seed) : man_(seed) {}
    Command operator()(Sim& s) {
        Command c = man_(s);
        if (c.kind != CommandKind::Dodge) return c;
        for (const Fighter& f : s.world.Fighters()) if (f.def.id == kMonk && Attacking(f) && MoveOf(f)->telegraph == Telegraph::Undodgeable) if (const int eta = Eta(s, f); eta >= 0 && eta <= 6) return ::room::Dodge(AwayFromLine(s, f));
        return c;
    }
private:
    ch3::Stranger man_;
};
// Somebody who has met both of them several times. As ch3::Knower: he thinks anew every four seconds, and now and then the wrong thing.
class Regular {
public:
    Regular(const career::Level& level, int runs, std::uint64_t seed) : level_(level), rng_(seed), practice_(Practice(runs)), man_(rng_.Next(), {}, {level.fastest, level.slowest, level.overlooks * practice_}) {}
    Command operator()(Sim& s) {
        if (s.world.Now() >= thinks_) { thinks_ = s.world.Now() + 240; man_.Think(Thought(Nearest(s, [](const Fighter& f) { return f.def.id == kMonk; }) != nullptr)); }
        return man_(s);
    }
private:
    static float Practice(int runs) { float share = 1.0f; for (int i = 0; i < runs; ++i) share *= career::kPerRun; return share; }
    bool Errs(float share) { return rng_.Unit() < std::min(0.95f, share * practice_); }
    // Where a monk stands before the drummer nobody runs past him twice: that one falls first.
    Ideas Thought(bool monk) {
        Ideas ideas;
        if (Errs(level_.wrong)) ideas.shield = std::array{ch2::ShieldIdea::Circle, ch2::ShieldIdea::AfterHisBlow, ch2::ShieldIdea::Chip}[rng_.Below(3)];
        if (Errs(level_.wrong)) ideas.pot = std::array{ch2::PotIdea::StandAndGuard, ch2::PotIdea::DodgeOnTheSpot}[rng_.Below(2)];
        if (Errs(level_.forgets)) ideas.gun = std::array{ch2::GunIdea::RushIn, ch2::GunIdea::TradeBlows, ch2::GunIdea::Overlook}[rng_.Below(3)];
        if (Errs(level_.wrong)) ideas.sword = std::array{ch3::SwordIdea::Dodge, ch3::SwordIdea::Press, ch3::SwordIdea::TooSoon}[rng_.Below(3)];
        if (Errs(level_.wrong)) ideas.back = ch3::BackIdea::Stares;
        if (Errs(level_.wrong)) ideas.fork = std::array{ch3::ForkIdea::Guards, ch3::ForkIdea::WalksAway, ch3::ForkIdea::TradesBlows}[rng_.Below(3)];
        ideas.sweep = Errs(level_.wrong) ? std::array{SweepIdea::DodgesAside, SweepIdea::DodgesBack}[rng_.Below(2)] : std::array{SweepIdea::Parry, SweepIdea::StepsIn}[rng_.Below(2)];
        ideas.drum = Errs(level_.wrong) != monk ? DrumIdea::FrontFirst : DrumIdea::GoesThrough;
        return ideas;
    }
    const career::Level& level_;
    Rng rng_;
    float practice_;
    Vassal man_;
    Tick thinks_ = 0;
};

// Nobody's pupil: he answers what he has seen coming for a quarter of a second or a little more, with a parry or with a jump back, and otherwise runs to whoever is nearest and
// cuts. Against what a drum does he has no answer, which is why it is measured with him: he shows what it costs. drum: to him first, or only when nobody else is left.
class Plain {
public:
    Plain(std::uint64_t seed, DrumIdea drum, bool parries) : rng_(seed), drum_(drum), parries_(parries) {}
    Command operator()(Sim& s) {
        const Fighter& me = s.Hero();
        const Fighter *threat = nullptr, *foe = nullptr;
        int soonest = 1000;
        float best = 0;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team != Team::Enemy || !InFight(f)) continue;
            const float cost = Length(f.position - me.position) + (f.def.id != kDrummer ? 0.0f : drum_ == DrumIdea::GoesThrough ? -50.0f : 50.0f);
            if (!foe || cost < best) { foe = &f; best = cost; }
            if (!Attacking(f)) continue;
            Seen& one = seen_[f.id];
            if (one.swing != f.action.swing) one = {f.action.swing, s.world.Now() + 16 + static_cast<Tick>(rng_.Below(11)) + (rng_.Below(10) == 0 ? 25 : 0)};
            if (const int eta = Eta(s, f); s.world.Now() >= one.knows && eta >= 0 && eta < soonest) { soonest = eta; threat = &f; }
        }
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken || me.phase == Phase::Held || !foe) return Run({});
        for (const Hazard& h : s.world.Hazards()) if (const Vec2 off = me.position - h.def.from; !h.def.lane && h.age > 18 && h.age < h.def.warn && Length(off) < h.def.radius + 0.6f) return Run(Normalized(Length(off) > 0.05f ? off : Vec2{1, 0}));
        for (const Projectile& p : s.world.Projectiles()) {
            const Vec2 to = me.position - p.position, way = Normalized(p.velocity);
            if (const float along = Dot(to, way); p.owner != s.player && along > 0 && std::fabs(Dot(to, Side(way))) < 0.5f && along < Length(p.velocity) * 6 / 60.0f) return Guard(way * -1.0f);
        }
        if (threat && soonest <= 6) {
            const Vec2 from = Normalized(me.position - threat->position);
            const Telegraph how = MoveOf(*threat)->telegraph;
            const bool jumps = how == Telegraph::Unparryable || how == Telegraph::Charge || (!parries_ && how != Telegraph::Undodgeable);
            if (jumps && me.stamina >= me.def.dodgeCost) return ::room::Dodge(how == Telegraph::Charge ? AwayFromLine(s, *threat) : from);
            if (soonest <= 5) return Guard(DefenceAim(s.world, s.player, from * -1.0f, false));
        }
        if (me.phase == Phase::Guard) return Lower();
        const Vec2 to = foe->position - me.position;
        if (threat && soonest < 26) return Run(drum_ == DrumIdea::GoesThrough && foe->def.id == kDrummer ? Normalized(to) : Vec2{});      // he waits for the blow
        if (me.stamina < 28 && !Open(*foe)) return Run(Length(to) < 3 ? Normalized(to) * -0.6f : Vec2{});
        return Length(to) <= 2.4f ? Cut(to, Kit(Rank::Hatamoto).light) : Run(Normalized(to));
    }
private:
    struct Seen { int swing = -1; Tick knows = 0; };
    std::map<FighterId, Seen> seen_;
    Rng rng_;
    DrumIdea drum_;
    bool parries_;
};

// What somebody does with the banner. Well: as in BotsBanner.h. Badly: he puts it down where he happens to stand as soon as anybody is there, forgets it, does not mind
// who stands beside it, and neither takes it back nor gives it up. Never: as if he had none.
enum class BannerUse { Well, Badly, Never };
inline BannerHabit Habit(BannerUse use) { return use == BannerUse::Badly ? BannerHabit{1, false, 100.0f, 0.0f, 1 << 30} : BannerHabit{}; }
template <class Man> Bot Bears(Man man, BannerUse use) {
    if (use == BannerUse::Never) return Bot([man = std::move(man)](Sim& s) mutable { return man(s); });
    return Bot([bearer = WithBanner<Man>(std::move(man), Habit(use))](Sim& s) mutable { return bearer(s); });
}

// The programs of chapter 1 with the sword and the health of this chapter, see ch3::Veteran.
inline FighterDef Old4(float health = 0.0f) {
    FighterDef hero = Bearer(health);
    for (const std::string& name : {kSickle, Kit(Rank::Ashigaru).light}) { MoveDef cut = MoveNamed(hero, Kit(Rank::Hatamoto).light); cut.id = name; cut.next.clear(); hero.moves.push_back(cut); }
    return hero;
}

}  // namespace ch4
