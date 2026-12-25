#pragma once
// The enemies of chapter 2 in the simulated room, and the programs that fight them. All of them have the same eyes and hands: they notice a
// change 15 to 25 ticks after it shows, and they dodge, brace and step out of a line or a circle in the same way. What sets them apart is one
// idea about one enemy: the right one, or one of the wrong ones of DESIGN.md 3.3. They prove that the rules ask for an answer; how hard it is
// for a person to find or to give, and how it feels, they cannot tell.
#include "Bots.h"
#include <deque>
#include <map>

namespace ch2 {
using namespace room;

inline const std::string kBearer = "enemy_shield_bearer", kGunner = "enemy_musketeer", kBomber = "enemy_bomber";

// ---- The room --------------------------------------------------------------------------------------------------------------------

inline const EnemyDef& Foe(const std::string& id) {
    static const std::vector<EnemyDef> all = [] {
        std::vector<EnemyDef> read;
        for (const JsonValue& json : List("enemies/chapter2.json", "enemies")) { EnemyDef def; Good(LoadEnemy(json, def)); read.push_back(def); }
        return read;
    }();
    for (const EnemyDef& def : all) if (def.fighter.id == id) return def;
    return Enemy(id);
}
inline FighterId Join(Sim& s, const std::string& id, Vec2 at) {
    const EnemyDef& def = Foe(id);
    s.enemies.push_back({s.world.Add(def.fighter, Team::Enemy, at, s.Hero().position - at), def, {}});
    return s.enemies.back().id;
}
// A stone that no ball breaks (hits 0), or a bundle. Bodies walk round it, shots end at it.
inline void PutCover(Sim& s, Vec2 at, float radius, int hits) {
    s.posts.push_back({at, radius});
    PropDef cover;
    cover.at = at; cover.radius = radius; cover.hits = hits; cover.tag = "cover";
    s.world.AddProp(cover);
}
// What the engine does before every step: a pot drops where it meets the wall, a ball ends there. Afterwards a bundle that has been broken is
// no obstacle any more.
inline void StepRoom(Sim& s, const Command& hero) {
    std::vector<std::pair<PropId, Vec2>> landed;
    for (const Prop& p : s.world.Props()) {
        if (p.def.kind != PropKind::Pot || p.lands <= s.world.Now()) continue;
        const Vec2 next = p.position + p.velocity * kFixedDt;
        if (Length(next) > s.edge - 0.2f) landed.push_back({p.id, Normalized(next) * (s.edge - 0.2f)});
    }
    for (const auto& [id, at] : landed) s.world.LandProp(id, at);
    std::vector<ProjectileId> gone;
    for (const Projectile& p : s.world.Projectiles()) if (Length(p.position) > s.edge + 0.5f) gone.push_back(p.id);
    for (const ProjectileId id : gone) s.world.RemoveProjectile(id);
    s.Step(hero);
    for (const WorldEvent& e : s.world.WorldEvents()) if (e.kind == WorldEventKind::PropBroken) std::erase_if(s.posts, [&](const Post& post) { return Length(post.at - e.at) < 0.01f; });
}

inline const MoveDef* Shot(const Fighter& f) { for (const MoveDef& m : f.def.moves) if (m.projectileSpeed > 0) return &m; return nullptr; }
inline const std::string& StateOf(const Sim& s, FighterId id) {
    static const std::string none;
    for (const Actor& a : s.enemies) if (a.id == id) return a.memory.mechanicState;
    return none;
}
inline bool Throws(const MoveDef& m) { return m.blast.radius > 0; }
// As Eta in Bots.h, for blows that strike by themselves. A pot is no blow: where it lands counts, not how far it can be thrown.
inline int EtaOf(const Sim& s, const Fighter& f) { const MoveDef* m = MoveOf(f); return m && Throws(*m) ? -1 : Eta(s, f); }

// ---- Eyes -------------------------------------------------------------------------------------------------------------------------

struct Reaction { Tick fastest = 15, slowest = 25; float overlooks = 0.0f; };        // overlooks: share of the blows that he never sees coming; a circle on the ground he sees when it hisses

class Eyes {
public:
    Eyes(std::uint64_t seed, Reaction reaction) : rng_(seed), reaction_(reaction) {}

    void Watch(const Sim& s) {
        now_ = s.world.Now();
        looks_.resize(s.world.Fighters().size());
        for (const Fighter& f : s.world.Fighters()) {
            Look& look = looks_[static_cast<std::size_t>(f.id)];
            const Phase phase = f.phase == Phase::Active ? Phase::Startup : f.phase;
            if (phase != look.phase || f.action.swing != look.swing) { look.swing = f.action.swing; look.phase = phase; look.from = now_; look.delay = Delay(); look.early = static_cast<int>(rng_.Below(5)); look.overlooked = Misses(); }
            const std::string& state = StateOf(s, f.id);
            if (state != look.shows) { look.shows = state; look.coming.push_back({now_ + Delay(), state}); }
            while (!look.coming.empty() && look.coming.front().at <= now_) {
                look.before = look.state; look.state = look.coming.front().state; look.since = now_;
                look.coming.pop_front();
            }
        }
        std::erase_if(circles_, [&](const auto& one) { return !s.world.FindHazard(one.first); });
        for (const Hazard& h : s.world.Hazards()) if (!circles_.count(h.id)) circles_[h.id] = now_ + Delay() + (Misses() ? kHisses : 0);
    }
    bool Noticed(const Fighter& f) const { const Look& look = At(f); return now_ - look.from >= look.delay; }
    bool Sees(const Fighter& f) const { return f.team == Team::Enemy && Attacking(f) && Noticed(f) && !At(f).overlooked; }      // a blow on its way
    bool Sees(const Hazard& h) const { const auto it = circles_.find(h.id); return it != circles_.end() && it->second <= now_; }
    int Early(const Fighter& f) const { return reaction_.slowest > 0 ? At(f).early : 0; }
    const std::string& State(const Fighter& f) const { return At(f).state; }

    // For so many ticks at least the gun of this man cannot go off: he has seen it fire, or heard the calls, and counts on from there.
    int EmptyFor(const Fighter& f) const {
        const Look& look = At(f);
        const int since = now_ - look.since, slack = 12;
        if (look.state == "musketeer_locked") return since > 8 ? 240 - since : 0;
        if (look.state.empty() && look.before == "musketeer_locked") return 235 - since;
        if (look.state.substr(0, 15) == "musketeer_load_") return (4 - (look.state[15] - '0')) * 70 - since - slack;
        return 0;
    }
    bool GunIsUp(const Fighter& f) const { return At(f).state == "musketeer_aim"; }

    // The fight as he has noticed it: whoever has begun something a moment ago still seems to stand there. For programs that read the world
    // themselves, like those of chapter 1.
    template <class Program> Command Through(Sim& s, const Program& program) {
        struct Hidden { FighterId id; Phase phase; Tick tick; int move; };
        std::vector<Hidden> hidden;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || f.phase == Phase::Dead || Noticed(f)) continue;
            hidden.push_back({f.id, f.phase, f.phaseTick, f.moveIndex});
            Fighter& veiled = *s.world.FindMutable(f.id);
            veiled.phase = Phase::Idle; veiled.phaseTick = 0; veiled.moveIndex = -1;
        }
        const Command command = program(s);
        for (const Hidden& h : hidden) { Fighter& f = *s.world.FindMutable(h.id); f.phase = h.phase; f.phaseTick = h.tick; f.moveIndex = h.move; }
        return command;
    }

private:
    struct Coming { Tick at; std::string state; };
    struct Look { int swing = 0; Phase phase = Phase::Idle; Tick from = 0, delay = 0; int early = 0; bool overlooked = false; std::string shows, state, before; Tick since = 0; std::deque<Coming> coming; };
    const Look& At(const Fighter& f) const { return looks_[static_cast<std::size_t>(f.id)]; }
    static constexpr Tick kHisses = 20;
    bool Misses() { return reaction_.overlooks > 0.0f && rng_.Unit() < reaction_.overlooks; }
    Tick Delay() { return reaction_.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(reaction_.slowest - reaction_.fastest + 1))); }
    Rng rng_;
    Reaction reaction_;
    Tick now_ = 0;
    std::vector<Look> looks_;
    std::map<HazardId, Tick> circles_;
};

// ---- One soldier, several ideas -------------------------------------------------------------------------------------------------------

enum class ShieldIdea { Smash, Circle, AfterHisBlow, Chip };                    // three heavy blows while the gun is empty; or round him; or one blow after each of his; or light blows without end
enum class GunIdea { Bait, RushIn, TradeBlows, Block, Overlook };               // choose when it goes off and count; or run at him as at an archer; or fight the others in his line; or hold the guard against it; or look at the bearer only, and at the gun when it hisses
enum class PotIdea { UseIt, StandAndGuard, DodgeOnTheSpot };                    // kick it back or lead it among them; or guard; or dodge when it goes off and stay
struct Ideas { ShieldIdea shield = ShieldIdea::Smash; GunIdea gun = GunIdea::Bait; PotIdea pot = PotIdea::UseIt; };

class Soldier {
public:
    Soldier(std::uint64_t seed, Ideas ideas = {}, Reaction reaction = {}) : eyes_(seed, reaction), ideas_(ideas) {}
    void Think(const Ideas& ideas) { ideas_ = ideas; }          // he may change his mind in the middle of a fight

    Command operator()(Sim& s) {
        eyes_.Watch(s);
        now_ = s.world.Now();
        const Fighter& me = s.Hero();
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) { aside_ = aside_ && me.phase != Phase::Dodge; return Run({}); }
        const Fighter* threat = nullptr;
        int soonest = 1000;
        for (const Fighter& f : s.world.Fighters()) if (eyes_.Sees(f)) if (const int eta = EtaOf(s, f); eta >= 0 && eta < soonest) { threat = &f; soonest = eta; }
        soonest_ = soonest;
        if (threat) if (Command c; Defend(s, *threat, soonest, c)) return c;
        if (Command c; LeaveLine(s, c)) return c;
        if (Command c; LeaveCircle(s, c)) return c;
        if (me.phase == Phase::Brace || (me.phase == Phase::Guard && !HoldsGuard(s))) return Lower();
        return Offend(s, threat, soonest);
    }

protected:                                                     // the samurai of chapter 3 is the same man with another blade: BotsCh3.h
    // ---- What he does against each warning, the same whatever his ideas are
    bool Affords(const Sim& s, float cost) const { return s.Hero().stamina >= cost; }
    virtual bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const {
        const Fighter& me = s.Hero();
        const Telegraph kind = MoveOf(threat)->telegraph;
        const Vec2 from = me.position - threat.position, side = AwayFromLine(s, threat);
        const auto guard = [&] { out = Guard(DefenceAim(s.world, s.player, from * -1.0f, false)); return eta <= 14; };
        if (kind == Telegraph::Undodgeable) return guard();
        if (kind == Telegraph::Charge && me.stamina > 0) { out = me.phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, DefenceAim(s.world, s.player, from * -1.0f, true), {}}; return eta <= 24; }
        if (!Affords(s, me.def.dodgeCost)) {
            if (kind == Telegraph::Unparryable || kind == Telegraph::Charge) { out = Run(Normalized(from)); return true; }
            return guard();
        }
        if (eta > 5 + eyes_.Early(threat)) return false;
        out = Dodge(kind == Telegraph::Charge ? side : side * 0.5f - Normalized(from) * 0.87f);
        return true;
    }

    // ---- Guns and bows
    static float Aside(const Sim& s, const Fighter& f) { return std::fabs(Dot(s.Hero().position - f.position, Side(f.facing))); }
    static bool Ahead(const Sim& s, const Fighter& f) { return Dot(s.Hero().position - f.position, f.facing) > 0; }
    // Whether something stands between him and the muzzle that takes the ball: a cover, or one of them.
    static bool Shielded(const Sim& s, const Fighter& gunner) {
        const Vec2 to = s.Hero().position - gunner.position, way = Normalized(to);
        const float length = Length(to);
        for (const Fighter& f : s.world.Fighters()) {
            if (f.id == s.player || f.id == gunner.id || !InFight(f)) continue;
            const Vec2 at = f.position - gunner.position;
            if (const float along = Dot(at, way); along > 0 && along < length && std::fabs(Dot(at, Side(way))) < f.def.radius) return true;
        }
        for (const Prop& p : s.world.Props()) {
            if (p.def.kind != PropKind::Cover) continue;
            const Vec2 at = p.position - gunner.position;
            if (const float along = Dot(at, way); along > 0 && along < length && std::fabs(Dot(at, Side(way))) < p.def.radius) return true;
        }
        return false;
    }
    bool LeaveLine(const Sim& s, Command& out) {
        const Fighter& me = s.Hero();
        if (aside_ && baited_ != kNoFighter) {                                          // he has asked for this ball and does not wait to see it: the next thing is the step aside
            const Fighter& gunner = *s.world.Find(baited_);
            if (now_ - baitedAt_ > 60 || !InFight(gunner)) aside_ = false;
            else if (Affords(s, me.def.dodgeCost)) { out = Dodge(SideStep(s, gunner)); return true; }
        }
        for (const Projectile& p : s.world.Projectiles()) {                             // an arrow is slow enough to be seen coming
            const Vec2 to = me.position - p.position, way = Normalized(p.velocity);
            const float along = Dot(to, way), aside = Dot(to, Side(way));
            if (Length(p.velocity) > 40 || along < 0 || std::fabs(aside) > 0.6f) continue;
            if (along / Length(p.velocity) * 60.0f < 8 && Affords(s, me.def.dodgeCost)) { out = Dodge(Side(way) * (aside < 0 ? -1.0f : 1.0f)); return true; }
        }
        for (const Fighter& f : s.world.Fighters()) {
            const MoveDef* m = MoveOf(f);
            if (!eyes_.Sees(f) || f.phase != Phase::Startup || !m || m->projectileSpeed <= 0 || !Ahead(s, f) || Aside(s, f) > (m->blockOnly ? 0.75f : 1.6f)) continue;
            const bool gun = m->blockOnly;
            if (gun && Shielded(s, f)) continue;
            if (gun && ideas_.gun == GunIdea::Block) { out = Guard(DefenceAim(s.world, s.player, f.position - me.position, false)); return true; }
            const float left = static_cast<float>(f.action.startup - f.phaseTick) + Length(me.position - f.position) / m->projectileSpeed * 60.0f, needs = (0.55f - Aside(s, f)) / (me.def.moveSpeed * kFixedDt);
            if (gun && left < needs + 2 && Affords(s, me.def.dodgeCost)) { out = Dodge(AwayFromLine(s, f)); return true; }
            if (gun || f.action.startup - f.phaseTick < 20) { out = Run(AwayFromLine(s, f)); return true; }
        }
        return false;
    }
    // To the side on which fewer of them stand.
    static Vec2 SideStep(const Sim& s, const Fighter& gunner) {
        const Vec2 side = Side(Normalized(s.Hero().position - gunner.position));
        float left = 0;
        for (const Fighter& f : s.world.Fighters()) {
            const Vec2 to = f.position - s.Hero().position;
            if (f.team == Team::Enemy && InFight(f) && Length(to) < 5.0f) left += Dot(Normalized(to), side) * (5.0f - Length(to));
        }
        const Vec2 at = s.Hero().position + side * (left > 0 ? -3.4f : 3.4f);
        return Length(at) > s.edge - 0.5f ? side * (left > 0 ? 1.0f : -1.0f) : side * (left > 0 ? -1.0f : 1.0f);
    }
    // For how long he can swing before a ball comes. A gun that is not up cannot go off at once.
    int Quiet(const Sim& s) const {
        int quiet = 1000;
        for (const Fighter& f : s.world.Fighters()) {
            const MoveDef* shot = Shot(f);
            if (f.team == Team::Player || !InFight(f) || !shot || !shot->blockOnly) continue;
            const int empty = eyes_.EmptyFor(f);
            if (Shielded(s, f)) continue;
            quiet = std::min(quiet, std::max(empty, 0) + (eyes_.GunIsUp(f) ? 0 : 30));
        }
        return quiet;
    }
    const Fighter* GunThatIsUp(const Sim& s) const {
        const Fighter* best = nullptr;
        for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f) && eyes_.GunIsUp(f) && (!best || Length(f.position - s.Hero().position) < Length(best->position - s.Hero().position))) best = &f;
        return best;
    }

    // ---- Pots
    struct Kick { bool possible = false; Vec2 aim; };
    // A light blow sends the pot five metres along his aim. He looks for the way on which most of them stand when it goes off.
    Kick BestKick(const Sim& s, const Prop& pot) const {
        const Fighter& me = s.Hero();
        const MoveDef& light = MoveNamed(me.def, Mine().light);
        const Vec2 to = pot.def.at - me.position;
        Kick best;
        const Tick strikes = now_ + 1 + light.startup;
        if (Length(to) > light.range || strikes < pot.lands || strikes + 4 > pot.fuseEnds) return best;
        const float rolls = static_cast<float>(std::min(20, pot.fuseEnds - strikes)) / 20.0f * pot.def.blast.kick;
        int most = 0;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || !InFight(f)) continue;
            const Vec2 aim = Normalized(f.position - pot.def.at), end = pot.def.at + aim * rolls;
            if (Length(to) > 0.7f && Dot(aim, Normalized(to)) < 0.97f) continue;       // it has to lie where he strikes
            if (Length(end - me.position) < pot.def.blast.radius + me.def.radius) continue;
            int caught = 0;
            for (const Fighter& other : s.world.Fighters()) caught += other.team == Team::Enemy && InFight(other) && Length(other.position - end) < pot.def.blast.radius;
            if (caught > most) { most = caught; best = {true, aim}; }
        }
        return best;
    }
    bool LeaveCircle(const Sim& s, Command& out) {
        const Fighter& me = s.Hero();
        const Hazard* near = nullptr;
        for (const Hazard& h : s.world.Hazards()) if (!h.def.lane && eyes_.Sees(h) && Length(me.position - h.def.from) < h.def.radius + me.def.radius + 0.3f && (!near || h.def.warn - h.age < near->def.warn - near->age)) near = &h;
        if (!near) return false;
        if (ideas_.pot == PotIdea::StandAndGuard) { out = Guard(near->def.from - me.position); return true; }
        const int left = near->def.warn - near->age;
        if (ideas_.pot == PotIdea::DodgeOnTheSpot) {
            if (left > 6) return false;
            out = Dodge(near->def.from - me.position);
            return Affords(s, me.def.dodgeCost);
        }
        if (const Fighter* threat = Nearest(s, Attacking); !threat || Length(threat->position - me.position) > 2.5f) {
            for (const Prop& p : s.world.Props()) if (p.circle == near->id && p.def.kind == PropKind::Pot && p.def.blast.kick > 0) {
                const Kick kick = BestKick(s, p);
                if (kick.possible && Quiet(s) > 20) { out = Cut(kick.aim, Mine().light); return true; }
                if (s.world.Now() < p.lands && left > 40 && Length(p.def.at - me.position) < 1.5f) { out = Run({}); return true; }       // it is still in the air: he waits for it
            }
        }
        const Vec2 offset = me.position - near->def.from;
        Vec2 way = Normalized(offset);
        if (Length(offset) < 1.2f) if (const Fighter* foe = Nearest(s)) way = Normalized(way * Length(offset) + Normalized(foe->position - near->def.from));      // from the middle he goes to where they stand: they have to get out as well
        const float needs = (near->def.radius + me.def.radius + 0.1f - Length(offset)) / (me.def.moveSpeed * kFixedDt);
        out = needs > static_cast<float>(left - 3) && Affords(s, me.def.dodgeCost) ? Dodge(way) : Run(way);
        return true;
    }
    bool HoldsGuard(const Sim& s) const {
        if (ideas_.gun != GunIdea::Block) return false;
        const Fighter* gun = GunThatIsUp(s);
        return gun && !Shielded(s, *gun);
    }

    // ---- How he attacks
    // He begins no blow from which he cannot be back in time for the one that he sees coming.
    Command With(const Sim& s, const Fighter& foe, const std::string& move) const {
        const Command c = Assault(s, foe, move);
        const MoveDef& mine = MoveNamed(s.Hero().def, move);
        const bool late = c.kind == CommandKind::Attack && soonest_ < mine.startup + mine.active + (mine.cancelFrom > 0 ? mine.cancelFrom : mine.recovery) + 8;
        return late ? Run({}) : c;
    }
    virtual const KitDef& Mine() const { return Kit(Rank::Ashigaru); }
    virtual bool HitOther(const Sim&, const Fighter&, Command&) { return false; }      // somebody whom chapter 2 does not know
    virtual Command Strike(const Sim& s, const Fighter& foe, bool defenceless) const {
        const MoveDef& heavy = MoveNamed(s.Hero().def, Mine().heavy);
        const int left = foe.phase == Phase::Broken ? foe.brokenTicks - foe.phaseTick : foe.phase == Phase::Recovery && MoveOf(foe) ? MoveOf(foe)->recovery - foe.phaseTick : 0;
        return With(s, foe, defenceless && left > heavy.startup + 12 && Affords(s, heavy.staminaCost + 22) ? Mine().heavy : Mine().light);
    }
    Command HitBearer(const Sim& s, const Fighter& foe, int quiet) const {
        const Fighter& me = s.Hero();
        const Vec2 to = foe.position - me.position;
        const Vec2 from = Normalized(to) * -1.0f;
        const MoveDef& heavy = MoveNamed(me.def, Mine().heavy);
        const bool open = foe.phase == Phase::Broken || foe.phase == Phase::Stagger || Dot(foe.facing, from) < 0.2f || foe.coverHits <= 0;
        const Vec2 wait = Length(to) < 2.6f ? from : Length(to) > 3.4f ? from * -1.0f : Vec2{};
        if (open && quiet > 20) return Strike(s, foe, true);
        switch (ideas_.shield) {
            case ShieldIdea::Smash:                                                        // from close up: there he has no room to come running with the bundle
                if (!Affords(s, heavy.staminaCost) || quiet <= heavy.startup + heavy.active + 24) return Run(wait);
                return Length(to) > 1.8f ? Run(to) : With(s, foe, Mine().heavy);
            case ShieldIdea::Circle: { const Vec2 side = Dot(Side(foe.facing), from) < 0 ? Side(from) * -1.0f : Side(from); return Run(Normalized(side + from * (1.7f - Length(to)))); }
            case ShieldIdea::AfterHisBlow: return foe.phase == Phase::Recovery && eyes_.Noticed(foe) && quiet > 20 ? With(s, foe, Mine().light) : Run(wait);
            case ShieldIdea::Chip: return Affords(s, 12) && quiet > 20 ? With(s, foe, Mine().light) : Run(wait);
        }
        return Run({});
    }
    // The ball that he has asked for himself. Far away: a blow into the air on the line, with breath left for the step aside. Nearby, or when he
    // is short of breath: a step inside the six metres and out to the side at once, which costs nothing but nerve.
    bool AskForTheBall(const Sim& s, const Fighter& gunner, const Fighter* threat, int soonest, Command& out) {
        const Fighter& me = s.Hero();
        const float distance = Length(gunner.position - me.position);
        const MoveDef& light = MoveNamed(me.def, Mine().light);
        if (Shielded(s, gunner)) return false;
        if (threat && soonest < 40) return false;
        if (distance < 5.9f) { out = Run(SideStep(s, gunner)); return true; }
        if (distance > 11.0f || distance < 7.5f || !Affords(s, light.staminaCost + me.def.dodgeCost + 22)) { out = Run(gunner.position - me.position); return true; }
        baited_ = gunner.id; baitedAt_ = now_; aside_ = true;
        const Fighter* near = Nearest(s);
        const bool hits = near && Length(near->position - me.position) < light.range && near->phase != Phase::Guard;
        out = Cut((hits ? near->position : gunner.position) - me.position, Mine().light);
        return true;
    }

    Command Offend(Sim& s, const Fighter* threat, int soonest) {
        const Fighter& me = s.Hero();
        if (threat && soonest < 24) return Run(Normalized(me.position - threat->position) * 0.3f);
        const int quiet = ideas_.gun == GunIdea::Bait ? Quiet(s) : 1000;
        if (ideas_.gun == GunIdea::Bait) if (const Fighter* gun = GunThatIsUp(s)) if (Command c; AskForTheBall(s, *gun, threat, soonest, c)) return c;

        const Fighter* open = nullptr;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || !InFight(f) || !Open(f) || !eyes_.Noticed(f)) continue;
            if (f.def.id == kBearer && f.phase == Phase::Recovery) continue;               // his bundle is up again before a blow can reach him
            const float distance = Length(f.position - me.position), far = f.phase == Phase::Broken ? 8.0f : 3.6f;
            if (distance < far && (!open || distance < Length(open->position - me.position))) open = &f;
        }
        if (open && quiet > 20) { patience_ = now_; return Strike(s, *open, true); }

        const Fighter* focus = nullptr;
        float best = 1e9f;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || !InFight(f)) continue;
            const float worth = Length(f.position - me.position) + Bias(s, f);
            if (worth < best) { best = worth; focus = &f; }
        }
        if (!focus) return Run({});
        const Vec2 to = focus->position - me.position, from = Normalized(to) * -1.0f;
        if (focus->def.id == kGunner) return HitGunner(s, *focus, quiet);
        if (quiet <= 20) return Run(KeepAway(s));
        if (focus->def.id == kBearer) return HitBearer(s, *focus, quiet);
        if (Command c; HitOther(s, *focus, c)) return c;
        if (focus->def.id == kBomber || focus->def.id == kArcher) return Strike(s, *focus, false);
        if (focus->def.id == kSpear) {
            if (Dot(focus->facing, from) < -0.1f) return Strike(s, *focus, false);
            const Vec2 side = Dot(Side(focus->facing), from) < 0 ? Side(from) * -1.0f : Side(from);
            return Run(Normalized(side + from * (1.7f - Length(to))));
        }
        if (now_ - patience_ > 90) { if (now_ - patience_ > 150) patience_ = now_; return Strike(s, *focus, false); }
        return Run(KeepAway(s) * (focus->def.id == kCharger && Length(to) < 3.5f ? 1.0f : 0.6f));
    }
    virtual float Bias(const Sim& s, const Fighter& f) const {
        if (f.def.id == kBearer) {                                                      // he stands in the way of whoever wants to get at the gun; alone he does little
            if (ideas_.shield != ShieldIdea::Smash) return -5.0f;
            return std::any_of(s.world.Fighters().begin(), s.world.Fighters().end(), [](const Fighter& other) { return other.def.id == kGunner && InFight(other); }) ? 0.0f : 4.0f;
        }
        if (f.def.id == kGunner) return ideas_.gun == GunIdea::RushIn ? -20.0f : ideas_.gun == GunIdea::Bait && eyes_.EmptyFor(f) > 60 ? -4.0f : 6.0f;
        if (f.def.id == kBomber) return -3.0f;
        if (f.def.id == kArcher) return -3.0f;
        return f.def.id == kSpear ? 1.5f : 0.0f;
    }
    Command HitGunner(const Sim& s, const Fighter& gunner, int quiet) const {
        const Vec2 to = gunner.position - s.Hero().position;
        const float distance = Length(to);
        if (ideas_.gun != GunIdea::Bait || quiet > 20 || distance < 3.2f) return Strike(s, gunner, false);
        return Run(distance > 9.5f ? to : distance < 7.5f ? to * -1.0f : Vec2{});        // out of the six metres until the gun is empty
    }
    // Out from among them, when somebody stands behind his back.
    Vec2 KeepAway(const Sim& s) const {
        const Fighter& me = s.Hero();
        Vec2 middle;
        bool close = false;
        for (const Fighter& f : s.world.Fighters()) {
            const Vec2 to = f.position - me.position;
            if (f.team == Team::Player || !InFight(f) || Length(to) > 4.0f) continue;
            middle = middle + Normalized(to) * (4.0f - Length(to));
            close = close || Length(to) < 2.4f;
        }
        return close ? Normalized(middle) * -1.0f : Vec2{};
    }

    Eyes eyes_;
    Ideas ideas_;
    Tick now_ = 0, patience_ = 0, baitedAt_ = -1000;
    int soonest_ = 1000;                                        // ticks until the next blow that he has noticed
    FighterId baited_ = kNoFighter;
    bool aside_ = false;
};

// ---- The old ways: programs of chapter 1 with the eyes of the soldier --------------------------------------------------------------------

class OldHand {
public:
    OldHand(std::uint64_t seed, Bot program, Reaction reaction = {}) : eyes_(seed, reaction), program_(std::move(program)) {}
    Command operator()(Sim& s) { eyes_.Watch(s); return eyes_.Through(s, program_); }
private:
    Eyes eyes_;
    Bot program_;
};
// The same programs with the spear in hand instead of the sickle.
inline Bot WithSpear(Bot program) {
    return [program](Sim& s) {
        Command c = program(s);
        if (c.kind == CommandKind::Attack && c.moveId == kSickle) c.moveId = Kit(Rank::Ashigaru).light;
        return c;
    };
}

// ---- Fights ------------------------------------------------------------------------------------------------------------------------------

using Maker = std::function<Bot(std::uint64_t seed)>;
inline Maker With(Ideas ideas, Reaction reaction = {}) { return [=](std::uint64_t seed) { return Bot([soldier = Soldier(seed, ideas, reaction)](Sim& s) mutable { return soldier(s); }); }; }
inline Maker Old(Bot program, Reaction reaction = {}) { return [=](std::uint64_t seed) { return Bot([hand = OldHand(seed, program, reaction)](Sim& s) mutable { return hand(s); }); }; }

// Those who wait. One gets out of the way of everything and never strikes; one hides behind his guard and strikes only at whoever is open; one stands there.
inline Maker OnlyDodges() {
    return [](std::uint64_t seed) { return Bot([soldier = Soldier(seed)](Sim& s) mutable { const Command c = soldier(s); return c.kind == CommandKind::Attack ? Run({}) : c; }); };
}
inline Maker OnlyGuards() {
    return [](std::uint64_t) {
        return Bot([](Sim& s) {
            const Fighter& me = s.Hero();
            const Fighter *open = Nearest(s, Open), *foe = Nearest(s);
            if (!foe) return Command{};
            if (open && !Nearest(s, Attacking) && Length(open->position - me.position) < 3.0f) return Assault(s, *open, Kit(Rank::Ashigaru).light);
            return Guard(DefenceAim(s.world, s.player, foe->position - me.position, false));
        });
    };
}
inline Maker OnlyStands() { return [](std::uint64_t) { return Bot([](Sim&) { return Command{}; }); }; }

}  // namespace ch2
