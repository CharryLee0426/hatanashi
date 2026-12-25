#pragma once
// Whoever plays the hatamoto: the swordsman of chapter 3 who also plants the banner, keeps near it, takes it back and gives it up (DESIGN.md 2.5). The engine's
// program that plays can be built after this one. It is a habit, not the best way: it decides from what stands on the screen, and it never plants because a number says so.
#include "FieldCh4.h"

namespace ch4 {

struct BannerHabit {
    int from = 2;                      // plants while so many enemies stand near enough
    bool givesUp = true;               // leaves it to them when it is about to fall and they stand round it
    float strays = 0.8f;               // of the radius: farther than that he goes no farther
    float standsOff = 1.8f;            // metres before the pole, on the side of the enemies: whoever stands beside it has it cut down together with himself. 0 = he does not care
    Tick patience = 240;               // for so long he waits for one of his blows to land before he takes it back: those who shoot do not come to him
    bool never = false;                // he leaves it on his back: nobody has to use it
    bool wary = false;                 // he plants it only against people who come up to him: not while a gun, a bow or a fire pot is about, nor a swordsman or a man who hides
};

// `Man`: who fights when he has nothing to do with the banner. Anybody who takes a Sim and gives a Command.
template <class Man> class WithBanner {
public:
    explicit WithBanner(Man man, BannerHabit habit = {}) : man_(std::move(man)), habit_(habit) {}
    struct Told { int planted = 0, pulled = 0, given = 0, fell = 0; } told;

    // Plant takes the place of no other command, so he submits it beside the one that he returns.
    Command operator()(Sim& s) {
        const Fighter& me = s.Hero();
        for (const WorldEvent& e : s.world.WorldEvents()) if (e.who == s.player) {
            told.planted += e.kind == WorldEventKind::BannerPlanted; told.pulled += e.kind == WorldEventKind::BannerPulled;
            told.given += e.kind == WorldEventKind::BannerLeft; told.fell += e.kind == WorldEventKind::BannerFallen;
        }
        for (const CombatEvent& e : s.world.Events()) if (e.attacker == s.player && e.damage > 0.0f) lastHit_ = s.world.Now();
        Command c = man_(s);
        const Prop* pole = s.world.BannerOf(s.player);
        const BannerDef& rule = me.def.banner;
        if (!pole) {
            giving_ = false; useless_ = false; stands_ = s.world.Now();
            if (!habit_.never && Sensible(s) && s.world.Now() >= again_ && me.def.canPlant && me.plant.wait == 0 && Near(s, me.position, rule.feltWithin) >= habit_.from && Quiet(s, 30) && (me.phase == Phase::Idle || me.phase == Phase::Guard)) return Plant(s);
            return c;
        }
        if (pole->given) return c;
        const Vec2 home = pole->position - me.position;
        const float away = Length(home);
        const int near = Near(s, pole->position, rule.feltWithin);
        if (giving_) { giving_ = near > 0; if (giving_) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return c; } }
        // One man left, or a pole that the next heavy blow fells: he takes it back, if he can do it in peace.
        const bool worn = pole->hitsLeft < rule.hits;
        if (!useless_ && s.world.Now() - std::max(lastHit_, stands_) > habit_.patience) { useless_ = true; again_ = s.world.Now() + 900; }
        if (near < rule.needs || useless_ || (worn && !habit_.givesUp)) {
            if (away <= rule.reach && Quiet(s, 24) && (me.phase == Phase::Idle || me.phase == Phase::Guard)) return Plant(s);
            if (Quiet(s, 40) && c.kind == CommandKind::Move) return Run(Normalized(home));
        } else if (worn && habit_.givesUp && away > rule.reach && Near(s, pole->position, rule.decoyRadius) >= 2) {
            giving_ = true; s.world.Submit(s.player, {CommandKind::Plant, {}, {}});
        }
        if (c.kind == CommandKind::Move && habit_.standsOff > 0.0f && Quiet(s, 24)) {
            Vec2 from{}; int n = 0;
            for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f) && Length(f.position - pole->position) <= rule.feltWithin) { from = from + f.position - pole->position; ++n; }
            const Vec2 place = pole->position + Normalized(from) * habit_.standsOff;
            if (n && away < habit_.standsOff - 0.4f && Length(place - me.position) > 0.3f) return Run(Normalized(place - me.position));
        }
        // He may go wherever the man of chapter 3 goes, only not out of the circle.
        if (c.kind == CommandKind::Move && away > rule.radius * habit_.strays && Dot(c.direction, home) < 0.0f && Quiet(s, 20)) return Run(Normalized(home) * 0.5f);
        return c;
    }

private:
    bool Sensible(const Sim& s) const { return !habit_.wary || std::none_of(s.world.Fighters().begin(), s.world.Fighters().end(), [](const Fighter& f) { return f.team == Team::Enemy && InFight(f) && (ch2::Shot(f) || f.def.id == ch2::kBomber || f.def.id == ch3::kDuelist || f.def.id == ch3::kAmbusher); }); }
    static int Near(const Sim& s, Vec2 at, float reach) { int n = 0; for (const Fighter& f : s.world.Fighters()) n += f.team == Team::Enemy && InFight(f) && Length(f.position - at) <= reach; return n; }
    static bool Quiet(const Sim& s, int ticks) { for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) if (const int eta = ch2::EtaOf(s, f); eta >= 0 && eta < ticks) return false; return s.world.Projectiles().empty(); }
    // Only the press takes it back, and there is none as long as the button is still down from giving it up: whoever has held it for a third of a second for nothing lets go once.
    Command Plant(Sim& s) {
        const Tick now = s.world.Now();
        presses_ = now - pressed_ > 1 ? 1 : presses_ + 1;
        pressed_ = now;
        if (presses_ > 20) presses_ = 0; else s.world.Submit(s.player, {CommandKind::Plant, {}, {}});
        return {};
    }
    Man man_;
    BannerHabit habit_;
    bool giving_ = false, useless_ = false;
    Tick lastHit_ = 0, stands_ = 0, again_ = 0, pressed_ = -2;
    int presses_ = 0;
};
class Bannerman : public WithBanner<ch3::Swordsman> {
public:
    explicit Bannerman(std::uint64_t seed, BannerHabit habit = {}, ch3::Ideas ideas = {}) : WithBanner(ch3::Swordsman(seed, ideas), habit) {}
};

}  // namespace ch4
