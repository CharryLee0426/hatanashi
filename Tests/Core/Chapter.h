#pragma once
// Plays the whole of chapter 1 without the engine: ferry, doors, rooms with the shipped spawns, boons, clues, the dry well,
// Gonzo, death and the next run. The player is a program that answers what it has seen, some time after it could be seen, and
// overlooks a share of it. It does not learn, does not get tired and never admires the view, so its results compare rooms and
// boons with each other. They are no forecast of what people will do, and its fighting time is no play time.
#include "Bots.h"
#include <functional>

namespace chapter {
using namespace room;

struct Skill { const char* name; Tick fastest, slowest; float overlooks; };        // ticks from a visible change to his answer; share of blows he never sees coming
inline constexpr Skill kPerfect{"perfect answers", 0, 0, 0.0f}, kLate{"late answers", 15, 25, 0.0f}, kMiddling{"late, overlooks 1 in 7", 15, 25, 0.14f}, kWeak{"late, overlooks 1 in 3", 15, 25, 0.33f};

// Boons reward different habits, so each is tried by players who fight in different ways: one waits and strikes at openings, one
// does the same from as far as his spear reaches, one goes in, beats on raised guards and swings while there is time to, and one
// throws heavy blows at everything and so is often out of breath.
enum class Style { Counter, Reach, Press, Spend };
inline constexpr Style kStyles[] = {Style::Counter, Style::Reach, Style::Press, Style::Spend};
inline constexpr const char* kStyleNames[] = {"counter", "reach", "press", "spend"};

inline bool Has(const std::vector<std::string>& items, std::string_view item) { return std::find(items.begin(), items.end(), item) != items.end(); }

// ---- Hands and eyes ----------------------------------------------------------------------------------------------------------

class Hand {
public:
    Hand(const Skill& skill, std::uint64_t seed, const std::vector<std::string>& boons, bool knowsPosts, Style style = Style::Counter)
        : skill_(skill), rng_(seed), style_(style), knowsPosts_(knowsPosts), borrows_(Has(boons, "boon_borrowed_breath")), twice_(Has(boons, "boon_second_step")), rushes_(Has(boons, "boon_blood_rush")), ripostes_(Has(boons, "boon_brace_riposte")) {}

    Command operator()(Sim& s) {
        const Tick now = s.world.Now();
        const Fighter& me = s.Hero();
        Watch(s, now);
        if (me.phase == Phase::Dodge) dodged_ = now;
        for (const CombatEvent& e : s.world.Events()) if (e.outcome == HitOutcome::Braced && e.target == s.player) { braced_ = now; caught_ = e.attacker; }
        if (ripostes_ && now - braced_ < 30 && me.phase == Phase::Brace) if (const Fighter* foe = s.world.Find(caught_); foe && foe->phase != Phase::Dead) return Strike(s, *foe, false);
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Run({});

        const Fighter* threat = nullptr;
        int soonest = 1000;
        for (const Fighter& f : s.world.Fighters()) if (Knows(f, now)) if (const int eta = Eta(s, f); eta >= 0 && eta < soonest) { threat = &f; soonest = eta; }
        if (threat) if (Command c; Defend(s, *threat, soonest, c)) return c;
        if (Command c; LeaveLine(s, now, c)) return c;
        if (me.phase == Phase::Guard || me.phase == Phase::Brace) return Lower();
        return Offend(s, now, threat, soonest);
    }

private:
    struct Look { int swing = 0; Phase phase = Phase::Idle; Tick from = 0, delay = 0; bool overlooked = false; int early = 0; };

    // A blow is one thing to notice from its first tick to its last; so is each time an enemy stands open.
    void Watch(const Sim& s, Tick now) {
        looks_.resize(s.world.Fighters().size());
        for (const Fighter& f : s.world.Fighters()) {
            Look& look = looks_[static_cast<std::size_t>(f.id)];
            const Phase phase = f.phase == Phase::Active ? Phase::Startup : f.phase;
            if (phase == look.phase && f.action.swing == look.swing) continue;
            look = {f.action.swing, phase, now, skill_.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(skill_.slowest - skill_.fastest + 1))), rng_.Unit() < skill_.overlooks, static_cast<int>(rng_.Below(5))};
        }
    }
    const Look& LookAt(const Fighter& f) const { return looks_[static_cast<std::size_t>(f.id)]; }
    bool Noticed(const Fighter& f, Tick now) const { return now - LookAt(f).from >= LookAt(f).delay; }
    bool Knows(const Fighter& f, Tick now) const { return f.team == Team::Enemy && Attacking(f) && !LookAt(f).overlooked && Noticed(f, now); }

    // Whether he has the breath for something, counting what his boons lend him.
    bool Affords(const Sim& s, float cost) const { const Fighter& me = s.Hero(); return me.stamina >= cost || (borrows_ && me.health > 25); }
    float DodgeCost(const Sim& s) const { return s.Hero().def.dodgeCost * (twice_ && s.world.Now() - dodged_ < 30 ? 0.5f : 1.0f); }

    // The answer each warning asks for, as the hints teach it.
    bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const {
        const Fighter& me = s.Hero();
        const Telegraph kind = MoveOf(threat)->telegraph;
        const Vec2 from = me.position - threat.position, side = AwayFromLine(s, threat);
        const int early = skill_.slowest > 0 ? LookAt(threat).early : 0;
        if (kind == Telegraph::Undodgeable) { out = Guard(from * -1.0f); return eta <= 14; }
        if (kind == Telegraph::Charge && me.def.canBrace && me.stamina > 0) { out = me.phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, from * -1.0f, {}}; return eta <= 24; }
        if (!Affords(s, DodgeCost(s))) {                                            // out of breath: guard what a guard stops, walk away from the rest
            if (kind == Telegraph::Unparryable || kind == Telegraph::Charge) { out = Run(kind == Telegraph::Charge ? side : Normalized(from)); return true; }
            out = Guard(from * -1.0f); return eta <= 14;
        }
        if (eta > 5 + early) return false;
        out = Dodge(kind == Telegraph::Charge ? side : side * 0.5f - Normalized(from) * 0.87f);
        return true;
    }
    // Arrows: out of the line of a drawn bow or of an arrow in the air.
    bool LeaveLine(const Sim& s, Tick now, Command& out) const {
        const Fighter& me = s.Hero();
        for (const Projectile& p : s.world.Projectiles()) {
            const Vec2 to = me.position - p.position, way = Normalized(p.velocity);
            const float along = Dot(to, way), aside = Dot(to, Side(way));
            const Fighter& owner = *s.world.Find(p.owner);
            if (along < 0 || std::fabs(aside) > 0.6f || LookAt(owner).overlooked) continue;
            if (along / Length(p.velocity) * 60.0f < 8 && Affords(s, DodgeCost(s))) { out = Dodge(Side(way) * (aside < 0 ? -1.0f : 1.0f)); return true; }
        }
        for (const Fighter& f : s.world.Fighters()) {
            if (!Knows(f, now) || f.phase != Phase::Startup || MoveOf(f)->projectileSpeed <= 0) continue;
            const Vec2 to = me.position - f.position;
            if (f.action.startup - f.phaseTick < 20 && std::fabs(Dot(to, Side(f.facing))) < 1.6f && (Length(to) > 2.0f || f.staggerImmune > 0)) { out = Run(AwayFromLine(s, f)); return true; }
        }
        return false;
    }

    Command Strike(const Sim& s, const Fighter& foe, bool defenceless) const {
        const Fighter& me = s.Hero();
        const KitDef& kit = Kit(me.def.canBrace ? Rank::Ashigaru : Rank::Peasant);
        const Vec2 to = foe.position - me.position;
        const MoveDef &heavy = MoveNamed(me.def, kit.heavy), &thrust = MoveNamed(me.def, kit.thrust);
        const int left = foe.phase == Phase::Broken ? foe.brokenTicks - foe.phaseTick : foe.phase == Phase::Recovery && MoveOf(foe) ? MoveOf(foe)->recovery - foe.phaseTick : 0;
        if (((defenceless && left > heavy.startup + 12) || style_ == Style::Spend || (style_ == Style::Press && foe.phase == Phase::Guard)) && Affords(s, heavy.staminaCost)) return Assault(s, foe, kit.heavy);
        if (Affords(s, thrust.staminaCost) && (style_ == Style::Reach || (defenceless && Length(to) > 1.9f))) return Assault(s, foe, kit.thrust);
        return Assault(s, foe, kit.light);
    }
    Command Offend(const Sim& s, Tick now, const Fighter* threat, int soonest) {
        const Fighter& me = s.Hero();
        const bool boss = s.bossId != kNoFighter;
        const bool presses = style_ == Style::Press || style_ == Style::Spend || (rushes_ && now < 12 * 60);
        if (threat && soonest < (presses ? 16 : 24)) return Run(Normalized(me.position - threat->position) * 0.3f);       // no time left to swing

        // An opening he has noticed, near enough to use before it closes.
        const Fighter* open = nullptr;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || !Open(f) || !Noticed(f, now)) continue;
            const float distance = Length(f.position - me.position), far = f.phase == Phase::Broken || s.Is("spear_stuck") ? 8.0f : 3.4f;
            if (distance < far && (!open || distance < Length(open->position - me.position))) open = &f;
        }
        if (open) { patience_ = now; return Strike(s, *open, true); }

        const Fighter* focus = nullptr;
        float best = 1e9f;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || f.phase == Phase::Dead) continue;
            const float worth = Length(f.position - me.position) - (f.def.id == kArcher ? 3.0f : 0.0f) + (f.def.id == kSpear ? 1.5f : 0.0f);
            if (worth < best) { best = worth; focus = &f; }
        }
        if (!focus) return Run({});
        if (boss && focus->id == s.bossId) {
            const Vec2 spot = knowsPosts_ ? Normalized(me.position) * (s.edge - 1.5f) : Vec2{};
            return Length(spot - me.position) > 0.5f ? Run(Normalized(spot - me.position)) : Run({});
        }
        const Vec2 to = focus->position - me.position, from = Normalized(to) * -1.0f;
        if (focus->def.id == kArcher || presses) return Strike(s, *focus, false);
        if (focus->def.id == kSpear) {
            if (Dot(focus->facing, from) < -0.1f) return Strike(s, *focus, false);
            const Vec2 side = Dot(Side(focus->facing), from) < 0 ? Side(from) * -1.0f : Side(from);
            return Run(Normalized(side + from * (1.5f - Length(to))));
        }
        // Everybody else is met on the counter; but he does not wait for ever, and then goes in himself.
        if (now - patience_ > 150) { if (now - patience_ > 210) patience_ = now; return Strike(s, *focus, false); }
        Vec2 middle;
        bool behind = false;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || f.phase == Phase::Dead) continue;
            middle = middle + (f.position - me.position);
            behind = behind || (Length(f.position - me.position) < 2.4f && Dot(f.position - me.position, to) < 0);
        }
        if (behind) return Run(Normalized(middle) * -1.0f);
        return Run(focus->def.id == kCharger && Length(to) < 3.5f ? from : Vec2{});
    }

    Skill skill_;
    Rng rng_;
    Style style_;
    bool knowsPosts_, borrows_, twice_, rushes_, ripostes_;
    std::vector<Look> looks_;
    Tick patience_ = 0, dodged_ = -1000, braced_ = -1000;
    FighterId caught_ = kNoFighter;
};

// ---- One room ------------------------------------------------------------------------------------------------------------------

struct Fought { bool won = false, endless = false; int ticks = 0; float lost = 0; std::string killer; float bossLeft = 0; };

// The player comes in at one side and the enemies stand at least 6 m away. A habit is a bot that fights in his place.
inline Fought FightRoom(Profile& profile, const RunDirector& director, BoonEffects& boons, const Skill& skill, std::uint64_t seed, Style style, const Bot& habit = nullptr) {
    Fought out;
    const std::vector<std::string> spawns = director.Spawns();
    if (spawns.empty()) return out.won = true, out;
    Rng rng(seed);
    const bool boss = spawns.front() == Data().gonzo.fighter.id;
    const float edge = boss ? 11.0f : 8.5f + 3.0f * rng.Unit();
    Sim s(rng.Next(), 2, director.ApplyBoons(HeroOf(profile.rank)), {1.5f - edge, 0});
    s.edge = edge;
    if (boss) s.AddGonzo({2, 0});
    else for (const std::string& id : spawns) {
        Vec2 at;
        do at = {(rng.Unit() * 2 - 1) * edge, (rng.Unit() * 2 - 1) * edge}; while (Length(at) > edge - 1 || Length(at - s.Hero().position) < 6);
        s.AddEnemy(id, at);
    }
    boons.EnterRoom(s.world, s.player);
    const float before = s.Hero().health;
    Hand hand(skill, rng.Next(), profile.run.boons, profile.HasFlag("flag_ch1_pillar_hint"), style);
    const Bot& bot = habit ? habit : Bot(std::ref(hand));
    std::string lastBlow = spawns.front();
    while (Living(s) > 0 && s.Hero().phase != Phase::Dead && !out.endless) {
        s.Step(bot(s));
        for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0) lastBlow = s.world.Find(e.attacker)->def.id;
        if (boss && s.Gonzo().phase == Phase::Dead) break;
        out.endless = ++out.ticks > 5 * 60 * 60;
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost = before - s.Hero().health;
    if (boss) out.bossLeft = s.Gonzo().health / s.Gonzo().def.maxHealth;
    if (!out.won) out.killer = lastBlow;
    return out;
}

// ---- One player, from his first visit to the ferry on ----------------------------------------------------------------------------

struct Visit { std::string room; int depth = 0; Fought fight; bool silent = false, first = false; };
struct RunLog { std::vector<Visit> visits; std::vector<std::string> boons; bool cleared = false; int fightTicks = 0, lines = 0, characters = 0; std::string killer; int depth = 0; };

class Player {
public:
    Player(const Skill& skill, std::uint64_t seed, Style style = Style::Counter, Bot habit = nullptr) : skill_(skill), rng_(seed), style_(style), habit_(std::move(habit)) {}
    Profile profile;

    // Forced: a boon he owns from the first room on, for comparing boons.
    RunLog PlayRun(const std::vector<std::string>& forced = {}, bool takesOthers = true) {
        RunLog log;
        RunDirector director(Content(), profile);
        Show("hub", log);
        while (rng_.Below(2) == 0 && Show("hub", log)) {}                               // some talk to everybody, some leave at once
        director.SyncClues();
        CHECK(director.Begin("ch1", rng_.Next()).ok);
        profile.run.boons = forced;
        BoonEffects boons(Content(), profile.run);
        Show("intro", log);
        for (;;) {
            const std::vector<RoomChoice> doors = director.Doors();
            CHECK(!doors.empty());
            if (doors.empty()) return log;
            Visit visit;
            visit.room = Choose(doors);
            visit.first = !Has(everSeen_, visit.room);
            if (visit.first) everSeen_.push_back(visit.room);
            CHECK(director.Enter(visit.room).ok);
            visit.depth = profile.run.depth;
            const RoomDef& room = Room(Content(), visit.room);
            const bool boss = room.kind == RoomKind::Boss;
            if (boss) { Show("room", log); Show("boss_intro", log); }
            visit.fight = FightRoom(profile, director, boons, skill_, rng_.Next(), style_, habit_);
            log.fightTicks += visit.fight.ticks;
            if (!visit.fight.won) {
                log.visits.push_back(visit);
                log.killer = visit.fight.killer; log.depth = visit.depth; log.boons = profile.run.boons;
                last_ = director.Die(visit.fight.killer);
                return log;
            }
            if (boss) {
                Show("boss_defeat", log);
                log.visits.push_back(visit);
                log.cleared = true; log.depth = visit.depth; log.boons = profile.run.boons;
                last_ = director.DefeatBoss();
                return log;
            }
            visit.silent = !Show("room", log);
            for (const std::string& clue : room.clueFlags) if (room.kind != RoomKind::Hidden && rng_.Below(3) != 0) { CHECK(director.FindClue(clue).ok); Show("room", log); }
            log.visits.push_back(visit);
            if (takesOthers) TakeOne(director);
        }
    }

private:
    bool Show(std::string_view scene, RunLog& log) {
        const auto shown = SelectScene(Script(), profile, last_, scene);
        MarkSeen(shown, profile);
        log.lines += static_cast<int>(shown.size());
        for (const LineDef* line : shown) log.characters += static_cast<int>(std::count_if(line->text.begin(), line->text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
        return !shown.empty();
    }
    // Rests when hurt, looks into a well that has opened when he is not, and otherwise takes any door.
    std::string Choose(const std::vector<RoomChoice>& doors) {
        std::vector<RoomChoice> open = doors;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Rest && profile.run.health < 60) return door.roomId;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Hidden && profile.run.health >= 60) return door.roomId;
        std::erase_if(open, [](const RoomChoice& door) { return door.kind == RoomKind::Hidden; });
        return open[rng_.Below(static_cast<std::uint32_t>(open.size()))].roomId;
    }
    void TakeOne(RunDirector& director) {
        std::vector<BoonDef> offers = director.Offers();
        std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
        if (!offers.empty()) CHECK(director.Take(offers[rng_.Below(static_cast<std::uint32_t>(offers.size()))].id).ok);
    }

    Skill skill_;
    Rng rng_;
    Style style_;
    Bot habit_;
    RunSummary last_;
    std::vector<std::string> everSeen_;
};

}  // namespace chapter
