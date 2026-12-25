#pragma once
// Bots that fight in the simulated room. They prove that the rules work. They say nothing about how a fight feels.
#include "Room.h"

namespace room {

// ---- What the bots can do ----------------------------------------------------------------------------------------------

using Bot = std::function<Command(Sim&)>;

inline Command Run(Vec2 direction) { return {CommandKind::Move, direction, {}}; }
inline Command Cut(Vec2 direction, const std::string& move) { return {CommandKind::Attack, direction, move}; }
inline Command Dodge(Vec2 direction) { return {CommandKind::Dodge, direction, {}}; }
inline Command Guard(Vec2 direction) { return {CommandKind::Guard, direction, {}}; }
inline Command Lower() { return {CommandKind::ReleaseGuard, {}, {}}; }
inline Vec2 Side(Vec2 v) { return {-v.y, v.x}; }
inline const std::string kSickle = "move_player_sickle_1";

inline const Fighter* Nearest(const Sim& s, bool (*wanted)(const Fighter&) = [](const Fighter&) { return true; }) {
    const Fighter* best = nullptr;
    for (const Fighter& f : s.world.Fighters()) {
        if (f.team == Team::Player || f.phase == Phase::Dead || !wanted(f)) continue;
        if (!best || Length(f.position - s.Hero().position) < Length(best->position - s.Hero().position)) best = &f;
    }
    return best;
}
inline Command Assault(const Sim& s, const Fighter& foe, const std::string& move = kSickle) {
    const Vec2 to = foe.position - s.Hero().position;
    return Length(to) <= MoveNamed(s.Hero().def, move).range + 0.25f ? Cut(to, move) : Run(Normalized(to));
}

// Steps until the attack touches the hero if he stands still; -1 when it will not touch him.
inline int Eta(const Sim& s, const Fighter& f) {
    const MoveDef* m = MoveOf(f);
    if (!Attacking(f) || m->projectileSpeed > 0) return -1;
    const Vec2 to = s.Hero().position - f.position;
    const float along = Dot(to, f.facing), aside = std::fabs(to.x * f.facing.y - to.y * f.facing.x);
    const float still = m->range + s.Hero().def.radius, speed = m->lunge / static_cast<float>(m->active);
    if (m->arcDegrees < 60 || m->telegraph == Telegraph::Charge) { if (along < 0 || aside > 1.3f) return -1; }
    const float gap = std::max(0.0f, (m->telegraph == Telegraph::Charge ? along : Length(to)) - still);
    if (gap > m->lunge + 0.3f) return -1;
    return (f.phase == Phase::Startup ? f.action.startup - f.phaseTick : 1) + static_cast<int>(speed > 0 ? gap / speed : 0.0f);
}
inline Vec2 AwayFromLine(const Sim& s, const Fighter& f) { return Dot(s.Hero().position - f.position, Side(f.facing)) < 0 ? Side(f.facing) * -1.0f : Side(f.facing); }
// The defensive habit every careful bot shares: dodge out of the line just before the hit, like a player who reads the warning.
// With `onlyInFront` he misses what comes from behind his back while he looks at the nearest enemy.
inline bool Evade(const Sim& s, Command& out, bool onlyInFront = false) {
    if (s.Hero().phase == Phase::Dodge) { out = {}; return true; }
    const Fighter* watched = Nearest(s);
    for (const Fighter& f : s.world.Fighters()) {
        if (f.team == Team::Player || f.phase == Phase::Dead) continue;
        if (onlyInFront && Dot(f.position - s.Hero().position, watched->position - s.Hero().position) < 0) continue;
        const int eta = Eta(s, f);
        if (eta < 0 || eta > 5) continue;
        const Vec2 side = AwayFromLine(s, f);
        const bool line = MoveOf(f)->telegraph == Telegraph::Charge;
        out = Dodge(line ? side : side * 0.5f - Normalized(s.Hero().position - f.position) * 0.87f);     // past the attacker, unless he comes running
        return true;
    }
    return false;
}

// ---- Bots that know one thing --------------------------------------------------------------------------------------------

inline Bot Press(const std::string& move) { return [move](Sim& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe, move) : Command{}; }; }
inline Command Mash(Sim& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe) : Command{}; }

// Strikes only at an enemy who is open and close; the three below differ in the one defence they use the rest of the time.
inline bool Punish(const Sim& s, Command& out) {
    const Fighter* open = Nearest(s, Open);
    if (!open || Length(open->position - s.Hero().position) > 2.5f) return false;
    const Fighter* threat = Nearest(s, Attacking);
    if (threat && Length(threat->position - s.Hero().position) < 3.5f) return false;
    out = Assault(s, *open, Kit(Rank::Peasant).light);
    return true;
}
inline Command HoldGuard(Sim& s) {
    const Fighter* foe = Nearest(s, Attacking);
    if (!foe) foe = Nearest(s);
    return foe ? Guard(foe->position - s.Hero().position) : Command{};
}
inline Command GuardAndPunish(Sim& s) { Command c; return Punish(s, c) ? c : HoldGuard(s); }
inline Command DodgeAlways(Sim& s) { const Fighter* foe = Nearest(s); return foe ? Dodge(Side(foe->position - s.Hero().position)) : Command{}; }
inline Command DodgeAndPunish(Sim& s) { Command c; return Punish(s, c) ? c : DodgeAlways(s); }
inline Command RunAway(Sim& s) { const Fighter* foe = Nearest(s); return foe ? Run(Normalized(s.Hero().position - foe->position)) : Command{}; }
inline Command RunAwayAndPunish(Sim& s) {
    Command c;
    if (Punish(s, c)) return c;
    const Fighter* threat = Nearest(s, Attacking);
    return threat ? Run(Normalized(s.Hero().position - threat->position)) : Run({});
}

// Times every dodge perfectly and strikes at every opening, but has no other answer.
inline Command DodgeWell(Sim& s) { Command c; return Evade(s, c) || Punish(s, c) ? c : Command{}; }

// ---- Bots that follow the hints --------------------------------------------------------------------------------------------

// Dodges the cut and answers while the blade is still down. When somebody gets behind him, he gives ground first.
inline Command PunishRecovery(Sim& s) {
    Command c;
    if (Evade(s, c) || Punish(s, c)) return c;
    const Fighter* foe = Nearest(s);
    if (!foe) return {};
    Vec2 middle;
    bool behind = false;
    for (const Fighter& f : s.world.Fighters()) {
        if (f.team == Team::Player || f.phase == Phase::Dead) continue;
        const Vec2 to = f.position - s.Hero().position;
        middle = middle + to;
        behind = behind || (Length(to) < 2.4f && Dot(to, foe->position - s.Hero().position) < 0);
    }
    return Run(behind ? Normalized(middle) * -1.0f : Vec2{});
}
inline Command TakeFlank(Sim& s) {
    Command c;
    const Fighter* foe = Nearest(s);
    if (!foe) return {};
    if (Evade(s, c)) return c;
    const Vec2 to = foe->position - s.Hero().position, from = Normalized(to) * -1.0f;
    if (Dot(foe->facing, from) < -0.1f || foe->phase == Phase::Stagger || foe->phase == Phase::Broken) return Assault(s, *foe);
    const Vec2 side = Dot(Side(foe->facing), from) < 0 ? Side(from) * -1.0f : Side(from);    // keep circling the way he already leans
    return Run(Normalized(side + from * (1.5f - Length(to))));
}
inline Command Sidestep(Sim& s) {
    Command c;
    if (Evade(s, c)) return c;
    const Fighter* foe = Nearest(s);
    if (!foe) return {};
    if (Open(*foe)) return Assault(s, *foe);
    const Vec2 to = foe->position - s.Hero().position;
    return Length(to) < 4.0f ? Run(Normalized(to) * -1.0f) : Run({});
}
inline Command BraceForIt(Sim& s) {
    const Fighter* foe = Nearest(s);
    if (!foe) return {};
    const Vec2 to = foe->position - s.Hero().position;
    const MoveDef* m = MoveOf(*foe);
    if (Attacking(*foe) && m->telegraph == Telegraph::Charge) return s.Hero().phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, to, {}};
    if (s.Hero().phase == Phase::Brace) return Lower();
    Command c;
    if (Evade(s, c)) return c;
    if (Open(*foe)) return Assault(s, *foe, Kit(Rank::Ashigaru).light);
    return Length(to) < 4.0f ? Run(Normalized(to) * -1.0f) : Run({});
}
// Leaves the line once the arrow's direction is fixed, and runs in while the archer is busy with the next arrow. Up close he
// strikes first, unless a blow would not stop the archer now.
inline Command CloseBetweenShots(Sim& s) {
    const Fighter* foe = Nearest(s);
    if (!foe) return {};
    for (const Fighter& f : s.world.Fighters()) {
        if (f.team == Team::Player || f.phase != Phase::Startup || !Attacking(f)) continue;
        const Vec2 to = s.Hero().position - f.position;
        if (f.action.startup - f.phaseTick < 20 && std::fabs(Dot(to, Side(f.facing))) < 1.6f && (Length(to) > 2.0f || f.staggerImmune > 0)) return Run(AwayFromLine(s, f));
    }
    return Assault(s, *foe);
}
inline Command StayFar(Sim& s) {
    const Fighter* foe = Nearest(s);
    if (!foe) return {};
    const Vec2 to = foe->position - s.Hero().position;
    return Length(to) < 7.0f ? Run(Normalized(to) * -1.0f) : Run({});
}

// Meets each warning with the answer it asks for: guard for what cannot be dodged, a dodge for everything else. He keeps the
// palisade behind him when `lure` is set, so that a charge which misses ends in it.
inline Command AnswerGonzo(Sim& s, bool lure) {
    const Fighter& g = s.Gonzo(), &me = s.Hero();
    if (me.phase == Phase::Dodge) return {};
    const Fighter* threat = nullptr;
    int soonest = 1000;
    for (const Fighter& f : s.world.Fighters()) {
        if (f.team == Team::Player || f.phase == Phase::Dead) continue;
        if (const int eta = Eta(s, f); eta >= 0 && eta < soonest) { threat = &f; soonest = eta; }
    }
    if (threat && MoveOf(*threat)->telegraph == Telegraph::Undodgeable && soonest <= 12) return Guard(threat->position - me.position);
    if (Command c; Evade(s, c)) return c;
    const auto strike = [&](const Fighter& foe) {              // a swing takes about 20 ticks until a dodge can follow it
        return threat && soonest < 24 ? Run(Normalized(me.position - threat->position) * 0.2f) : Assault(s, foe);
    };
    if (me.phase == Phase::Guard && !threat) { if (!Open(g)) return Lower(); }
    if (s.Is("spear_stuck") || g.phase == Phase::Broken || g.phase == Phase::Stagger) return strike(g);
    if (const Fighter* near = Nearest(s, Open); near && Length(near->position - me.position) < 3.0f) return strike(*near);
    const Vec2 spot = lure ? Normalized(me.position) * (s.edge - 1.5f) : Vec2{};
    return Length(spot - me.position) > 0.5f ? Run(Normalized(spot - me.position)) : Run({});
}
inline Command Lure(Sim& s) { return AnswerGonzo(s, true); }
inline Command FightInTheOpen(Sim& s) { return AnswerGonzo(s, false); }

// ---- Whole fights ----------------------------------------------------------------------------------------------------------

struct Score { int fights = 0, wins = 0, flawless = 0, unhurt = 0, deaths = 0; float lost = 0, dealt = 0, seconds = 0; };   // flawless: won without losing health
inline void Count(Score& score, const Sim& s, bool won, int ticks, float dealt) {
    const float lost = s.Hero().def.maxHealth - s.Hero().health;
    ++score.fights; score.wins += won; score.flawless += won && lost == 0; score.unhurt += lost == 0; score.deaths += s.Hero().phase == Phase::Dead;
    score.lost += lost; score.dealt += dealt; score.seconds += static_cast<float>(ticks) / 60.0f;
}
inline void Average(Score& s) { const float n = static_cast<float>(s.fights); s.lost /= n; s.dealt /= n; s.seconds /= n; }
inline void Show(const std::string& what, const Score& s) {
    std::printf("  %-44s wins %3d/%d  unhurt %3d  deaths %3d  health lost %5.1f  damage dealt %5.1f  %5.1f s\n", what.c_str(), s.wins, s.fights, s.flawless, s.deaths, static_cast<double>(s.lost), static_cast<double>(s.dealt), static_cast<double>(s.seconds));
}

inline Score Play(const std::vector<std::string>& ids, const Bot& bot, int seeds, float seconds, float distance = 6.0f, float edge = 11.0f, Rank rank = Rank::Peasant) {
    Score score;
    for (int seed = 1; seed <= seeds; ++seed) {
        Sim s(static_cast<std::uint64_t>(seed), 2, HeroOf(rank));
        s.edge = edge;
        s.AddRing(ids, distance);
        float total = 0, left = 0;
        for (const Actor& a : s.enemies) total += a.def.fighter.maxHealth;
        const int limit = static_cast<int>(seconds * 60);
        int tick = 0;
        while (tick < limit && Living(s) > 0 && s.Hero().phase != Phase::Dead) { s.Step(bot(s)); ++tick; }
        for (const Actor& a : s.enemies) left += s.world.Find(a.id)->health;
        Count(score, s, Living(s) == 0, tick, total - left);
    }
    Average(score);
    return score;
}

// One phase of Gonzo's fight, from the health at which it begins to the health at which the next one does.
inline Score PlayPhase(int phase, const Bot& bot, int seeds, float seconds, Rank rank = Rank::Peasant, float distance = 7.0f) {
    Score score;
    const std::vector<BossPhaseDef>& phases = Data().gonzo.phases;
    const std::size_t p = static_cast<std::size_t>(phase);
    const float full = Data().gonzo.fighter.maxHealth, from = full * phases[p].healthBelow, to = p + 1 < phases.size() ? full * phases[p + 1].healthBelow : 0.0f;
    for (int seed = 1; seed <= seeds; ++seed) {
        Sim s(static_cast<std::uint64_t>(seed), 2, HeroOf(rank), {-distance * 0.45f, 0});
        s.AddGonzo({distance * 0.55f, 0});
        s.world.FindMutable(s.bossId)->health = from;
        s.boss.bossPhase = phase;
        const int limit = static_cast<int>(seconds * 60);
        int tick = 0;
        while (tick < limit && s.Gonzo().health > to && s.Hero().phase != Phase::Dead) { s.Step(bot(s)); ++tick; }
        Count(score, s, s.Gonzo().health <= to, tick, from - s.Gonzo().health);
    }
    Average(score);
    return score;
}

// Everybody who knows only one thing.
struct Named { std::string name; Bot bot; Rank rank; };
inline std::vector<Named> OneThing() {
    std::vector<Named> bots;
    for (const KitDef& kit : Data().kits) for (const std::string& move : {kit.light, kit.thrust, kit.heavy}) bots.push_back({"only " + move.substr(12), Press(move), kit.rank});
    // Without a single blow nobody wins, so each of the other three also comes in a version that strikes at every opening.
    bots.push_back({"only guard", HoldGuard, Rank::Peasant}); bots.push_back({"guard, strike at openings", GuardAndPunish, Rank::Peasant});
    bots.push_back({"only dodge", DodgeAlways, Rank::Peasant}); bots.push_back({"dodge, strike at openings", DodgeAndPunish, Rank::Peasant});
    bots.push_back({"only back away", RunAway, Rank::Peasant}); bots.push_back({"back away, strike at openings", RunAwayAndPunish, Rank::Peasant});
    return bots;
}

}  // namespace room
