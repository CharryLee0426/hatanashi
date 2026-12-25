#pragma once
// The court in which Saku and Nozomi fight, as DESIGN.md 4.2 has it, and the programs that fight them there. They prove that the rules of the two work
// and that they can be answered; they say nothing about how the fight feels.
#include "Bots.h"
#include "Chapter3.h"
#include "Hata/Boons.h"
#include <array>
#include <map>

namespace twins {
using namespace room;

inline const BossDef& Def() { return Three().twins; }
inline Tick Number(const char* name) { return static_cast<Tick>(Tuned(Def().tuning, name, -1000.0f)); }

// ---- The score, written down once more from the table of DESIGN.md 4.2 and not from the brain: the tests compare the two --------------------

struct Blade {
    Tick falls = 0;
    int man = 0;                                                // 0 Saku, 1 Nozomi
    std::string move;
    int string = 0;
    bool first = false, last = false;                           // of its string
};
inline std::vector<Blade> BladesOf(int phase, Tick from, int strings, const BossDef& def = Def()) {
    const auto number = [&](const char* name) { return static_cast<Tick>(Tuned(def.tuning, name, -1000.0f)); };
    const Tick even = number("beat_even"), shorter = number("beat_short"), longer = number("beat_long"), rest = number("rest_ticks");
    std::vector<Blade> blades;
    Tick at = from;
    int man = 0;
    const auto string = [&](int index, const std::vector<std::pair<Tick, std::string>>& blows) {
        for (std::size_t i = 0; i < blows.size(); ++i) {
            blades.push_back({at + blows[i].first, man, blows[i].second, index, i == 0, i + 1 == blows.size()});
            if (phase < 2) man = 1 - man;                        // blade by blade the other one, over the end of a string as well
        }
        at += blows.back().first + rest;
    };
    int extras = 0;
    for (int i = 0; i < strings; ++i) {
        const std::string cut = "move_twin_cut";
        if (phase == 0) string(i, {{0, cut}, {even, cut}, {2 * even, cut}});
        if (phase == 1) {
            string(i, {{0, cut}, {even, cut}, {even + shorter, cut}, {even + shorter + longer, cut}});
            if (i % 3 == 1) string(i, {{0, extras++ % 2 == 0 ? "move_twin_cross" : "move_twin_water"}});                  // one more for every three strings
        }
        if (phase == 2) {
            if (i % 3 == 1) string(i, {{0, cut}, {2 * even, "move_saku_grasp"}});                                          // the 2nd, the 5th, the 8th ...
            else if (i < 2) string(i, {{0, cut}, {2 * even, cut}});
            else string(i, {{0, cut}, {number("empty_cut"), cut}, {2 * even, "move_twin_cut_2"}});
        }
    }
    return blades;
}

// ---- The court -------------------------------------------------------------------------------------------------------------------------

constexpr float kCourt = 11.0f;                                 // 22 metres wide, nothing to hide behind
inline constexpr Vec2 kHeroStart{-7.0f, 0}, kTwinsStart{1.0f, 0};

struct Fall { Tick tick; int man; std::string move; };          // a blade that has really come down
struct Court : Sim {
    std::vector<FighterId> ids;
    std::array<BrainMemory, 2> minds;
    std::array<std::string, 2> shown;                           // the states of the last step
    std::set<std::string> heard;
    std::vector<Fall> falls;
    std::map<std::string, float> hurt, dealt;
    std::array<int, 2> parried{};
    std::array<int, 2> fallen{-1, -1};                          // the swing of each whose blade was written down last
    int inRow = 0, breaks = 0, fills = 0, braced = 0;           // inRow: parries of the one who had been parried last
    int lastParried = -1;
    std::function<void(const Court&)> watch;                    // called when the brains have decided and the rules have not stepped yet

    Court(std::uint64_t seed, const FighterDef& hero, const BossDef& def = Def()) : Sim(seed, 2, hero, kHeroStart) {
        edge = kCourt;
        bossDef = def;
        ids = AddBoss(world, bossDef, kTwinsStart, {-1, 0});
        bossId = ids[0];
    }
    const Fighter& Man(int man) const { return *world.Find(ids[static_cast<std::size_t>(man)]); }
    const Fighter& Saku() const { return Man(0); }
    const Fighter& Nozomi() const { return Man(1); }
    bool Gone(int man) const { return Man(man).out || Man(man).phase == Phase::Dead; }
    int ManOf(FighterId id) const { return id == ids[0] ? 0 : id == ids[1] ? 1 : -1; }
    const std::string& State(int man) const { return minds[static_cast<std::size_t>(man)].mechanicState; }
    int Stage() const { return minds[0].bossPhase; }
    bool Runs() const { return minds[0].step > 0; }
    bool Down() const { return !BossBody(bossDef, world); }
    float Left() const { const Fighter* body = BossBody(bossDef, world); return body ? body->health / bossDef.fighter.maxHealth : 0.0f; }

    void Step(const Command& hero) {
        world.Submit(player, hero);
        for (std::size_t i = 0; i < 2; ++i) world.Submit(ids[i], ThinkBoss(bossDef, minds[i], world, ids[i], player, rng));
        for (std::size_t i = 0; i < 2; ++i) if (minds[i].mechanicState != shown[i]) { heard.insert(minds[i].mechanicState); fills += minds[i].mechanicState == "twin_bell"; shown[i] = minds[i].mechanicState; }
        if (watch) watch(*this);
        world.Step(true);
        for (int man = 0; man < 2; ++man) {
            const Fighter& f = Man(man);
            int& known = fallen[static_cast<std::size_t>(man)];                                      // a hit freezes him on this very tick: each swing is written down once, when the blade comes down
            if (f.phase == Phase::Active && f.action.swing != known) { known = f.action.swing; falls.push_back({world.Now(), man, MoveOf(f)->id}); }
        }
        for (const CombatEvent& e : world.Events()) {                                                 // a heavy blade that is parried, and a run into the spear, throw him back within the same step
            const int man = ManOf(e.attacker);
            const bool written = std::any_of(falls.begin(), falls.end(), [&](const Fall& f) { return f.man == man && f.tick > world.Now() - 10; });
            if (man >= 0 && e.target == player && e.tick == world.Now() && !written) falls.push_back({world.Now(), man, e.moveId});
        }
        for (const CombatEvent& e : world.Events()) {
            if (e.target == player && e.damage > 0) hurt[e.moveId] += e.damage;
            if (const int man = ManOf(e.target); man >= 0 && e.attacker == player) { dealt[e.moveId] += e.damage; breaks += e.outcome == HitOutcome::PostureBroken; }
            if (const int man = ManOf(e.attacker); man >= 0 && e.target == player) {
                braced += e.outcome == HitOutcome::Braced;
                if (e.outcome == HitOutcome::Parried) { ++parried[static_cast<std::size_t>(man)]; inRow += man == lastParried; lastParried = man; }
            }
        }
        Collide();
        if (Down()) world.FallTogether(Team::Enemy);
    }

    // What somebody has who counts along: the blades of this phase, as the document has them.
    const std::vector<Blade>& Blades() const {
        const int stage = Stage();
        if (stage != kept_ || minds[0].beat.from != keptFrom_) { kept_ = stage; keptFrom_ = minds[0].beat.from; score_ = BladesOf(stage, keptFrom_, 150, bossDef); at_ = 0; }
        return score_;
    }
    // Between which two blades we are: the index of the next one to fall after this tick.
    std::size_t Next() const {
        const std::vector<Blade>& blades = Blades();
        while (at_ < blades.size() && blades[at_].falls <= world.Now()) ++at_;
        return at_;
    }

private:
    mutable int kept_ = -1;
    mutable Tick keptFrom_ = -1;
    mutable std::vector<Blade> score_;
    mutable std::size_t at_ = 0;
};

inline float Degrees(Vec2 a, Vec2 b) { return static_cast<float>(std::acos(std::clamp(static_cast<double>(Dot(Normalized(a), Normalized(b))), -1.0, 1.0)) * 57.29577951); }
inline float Angle(const Court& s) { return Degrees(s.Saku().position - s.Hero().position, s.Nozomi().position - s.Hero().position); }

// ---- What a program knows and what it does -----------------------------------------------------------------------------------------------

struct Eyes { const char* name; Tick fastest, slowest; float overlooks; int shaky; };        // ticks from a visible change to his answer; share of the blows he never sees coming; so many ticks too soon or too late at most
inline constexpr Eyes kSharp{"at once", 0, 0, 0.0f, 0}, kHuman{"15-25 ticks", 15, 25, 0.0f, 3}, kFirstMeeting{"15-25 ticks, misses 1 in 7", 15, 25, 0.14f, 6};

enum class With : std::uint8_t { Parry, Guard, Dodge, Step };   // what he does about an ordinary blade: lowers and raises his guard on it, holds it, dodges, walks out of its reach
struct Habits {
    const char* name = "";
    Eyes eyes = kSharp;
    With answer = With::Parry;
    bool braces = true;                                         // against whoever comes from behind; otherwise he dodges
    int hits = 2;                                               // so many blows at one opening, then he has his guard ready again
    bool waits = true;                                          // keeps his hands still in the empty beat ...
    bool usesEmpty = false;                                     // ... but not in the first two strings of the last phase, in which it is really empty
    bool blind = false;                                         // takes it for empty for ever: he does not even look for the blade that falls into it
    int untilCaught = 0;                                        // ... or, if this is not 0, only until the blade that falls into it has struck him so often; from then on he keeps his hands still
    int learnsEmpty = 0;                                        // ... only after it has cost him so many blows
    bool greedy = false;                                        // strikes as soon as nothing is coming that he has seen, not only after the last blade of a string
    bool tires = false;                                         // ... but after one to three blows in vain he waits for one or two seconds and watches
    int learnsBlade = 1000;                                     // after so many blows into a raised blade he strikes only at whoever has none before him
    bool onlyOne = false;                                       // parries Saku only and guards against Nozomi
    int shields = 12;                                           // raises his guard so many ticks before the blade falls; whoever does it earlier parries only those that he has seen late
    bool locked = false;                                        // looks at one of them and misses what comes from behind
    bool counts = true;                                         // knows how long the rest is; otherwise he learns of the next blade when he sees it
};

class Soldier {
public:
    Soldier(const Habits& habits, std::uint64_t seed) : habits_(habits), rng_(seed) {}

    Command operator()(Court& s) {
        const Tick now = s.world.Now();
        const Fighter& me = s.Hero();
        Watch(s, now);
        if (me.phase == Phase::Held) return me.phaseTick >= habits_.eyes.slowest ? Dodge({1, 0}) : Command{};       // tears at the hand
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Run({});
        const Fighter* threat = nullptr;
        int soonest = 1000;
        for (int man = 0; man < 2; ++man) if (const Fighter& f = s.Man(man); Knows(s, f, now)) if (const int eta = Eta(s, f); eta >= 0 && eta < soonest) { threat = &f; soonest = eta; }
        if (threat) if (Command c; Defend(s, *threat, soonest, c)) return c;
        if (me.phase == Phase::Guard || me.phase == Phase::Brace) return Lower();
        return Offend(s, now, threat, soonest);
    }
    int Caught() const { return caught_; }                      // so often has the blade in the empty beat struck him

private:
    struct Look { int swing = 0; Phase phase = Phase::Idle; Tick from = 0, delay = 0; bool overlooked = false; int early = 0; };

    void Watch(const Court& s, Tick now) {
        for (int man = 0; man < 2; ++man) {
            const Fighter& f = s.Man(man);
            Look& look = looks_[static_cast<std::size_t>(man)];
            const Phase phase = f.phase == Phase::Active ? Phase::Startup : f.phase;
            if (phase == look.phase && f.action.swing == look.swing) continue;
            const Tick delay = habits_.eyes.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(habits_.eyes.slowest - habits_.eyes.fastest + 1)));
            const bool overlooks = rng_.Unit() < habits_.eyes.overlooks;
            const int shaky = habits_.eyes.shaky;
            look = {f.action.swing, phase, now, delay, overlooks, shaky > 0 ? static_cast<int>(rng_.Below(static_cast<std::uint32_t>(2 * shaky + 1))) - shaky : 0};
        }
        for (const CombatEvent& e : s.world.Events()) {
            if (e.target == s.player && e.damage > 0 && s.Stage() == 2) ++burnt_;
            if (e.target == s.player && (e.outcome == HitOutcome::Hit || e.outcome == HitOutcome::PostureBroken) && InTheBeat(s)) ++caught_;
            if (s.ManOf(e.target) < 0 || e.attacker != s.player || (e.damage <= 0 && e.outcome != HitOutcome::Blocked)) continue;
            ++row_;
            vain_ = e.outcome == HitOutcome::Blocked ? vain_ + 1 : 0;
            clangs_ += e.outcome == HitOutcome::Blocked;
            if (habits_.tires && vain_ >= 3 - static_cast<int>(rng_.Below(3))) { vain_ = 0; rests_ = now + 60 + static_cast<Tick>(rng_.Below(60)); }
        }
        if (!s.falls.empty() && s.falls.back().tick == now) row_ = 0;
    }
    const Look& LookAt(const Court& s, const Fighter& f) const {
        const int man = s.ManOf(f.id);
        if (man < 0 || man > 1) { std::printf("  fighter %d is none of the two\n", static_cast<int>(f.id)); std::abort(); }
        return looks_[static_cast<std::size_t>(man)];
    }
    bool Noticed(const Court& s, const Fighter& f, Tick now) const { return now - LookAt(s, f).from >= LookAt(s, f).delay; }
    bool Believes() const { return habits_.blind && (habits_.untilCaught == 0 || caught_ < habits_.untilCaught); }
    // The blade that has come down last is the one in the middle of a string of the last phase.
    static bool InTheBeat(const Court& s) {
        const std::vector<Blade>& blades = s.Blades();
        const std::size_t next = s.Next();
        return s.Stage() == 2 && s.Runs() && next > 0 && next <= blades.size() && !blades[next - 1].first && !blades[next - 1].last;
    }
    // The blade in the middle of a string of the last phase, for whoever takes that beat for empty.
    bool Overrun(const Court& s) const {
        const std::vector<Blade>& blades = s.Blades();
        const std::size_t next = s.Next();
        return Believes() && s.Stage() == 2 && s.Runs() && next < blades.size() && !blades[next].first && !blades[next].last;
    }
    bool Knows(const Court& s, const Fighter& f, Tick now) const {
        if (Overrun(s)) return false;
        if (!Attacking(f) || LookAt(s, f).overlooked || !Noticed(s, f, now)) return false;
        const Fighter& watched = s.Man(watched_);
        return !habits_.locked || f.id == watched.id || MoveOf(f)->telegraph == Telegraph::Charge || watched.phase == Phase::Dead || Dot(f.position - s.Hero().position, watched.position - s.Hero().position) > -0.2f;
    }
    static bool Affords(const Court& s, float cost) { return s.Hero().stamina >= cost; }

    bool Defend(const Court& s, const Fighter& threat, int eta, Command& out) {
        const Fighter& me = s.Hero();
        const Telegraph kind = MoveOf(threat)->telegraph;
        const Vec2 from = me.position - threat.position, side = AwayFromLine(s, threat);
        const int early = LookAt(s, threat).early;
        if (kind == Telegraph::Charge) {
            if (!habits_.braces) { out = Dodge(side); return eta <= 6 + early; }
            out = me.phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, DefenceAim(s.world, me.id, from * -1.0f, true), {}};
            return eta <= 24;
        }
        if (kind == Telegraph::Unparryable) {                                               // the open hand is short: a step back is enough, a dodge as well
            if (eta <= 6 + early && Affords(s, me.def.dodgeCost)) { out = Dodge(side * 0.5f + Normalized(from) * 0.87f); return true; }
            if (me.phase == Phase::Guard || me.phase == Phase::Brace) { out = Lower(); return true; }
            out = Run(Normalized(from));
            return eta > 6 + early || !Affords(s, me.def.dodgeCost);
        }
        With answer = habits_.answer;
        if (habits_.onlyOne && s.ManOf(threat.id) == 1) answer = With::Guard;
        if (kind == Telegraph::Undodgeable && answer != With::Parry) answer = With::Guard;
        switch (answer) {
            case With::Parry:
                if (me.phase == Phase::Guard && me.phaseTick >= me.parryTicks && eta > 6) { out = Lower(); return true; }                   // too long up for a parry: down, and up again
                if (me.phase == Phase::Guard) { out = Guard(DefenceAim(s.world, me.id, from * -1.0f, false)); return true; }
                out = Guard(DefenceAim(s.world, me.id, from * -1.0f, false));
                return eta <= 5 + early;
            case With::Guard: out = Guard(DefenceAim(s.world, me.id, from * -1.0f, false)); return eta <= habits_.shields;
            case With::Dodge: out = Dodge(side * 0.5f - Normalized(from) * 0.87f); return eta <= 5 + early && Affords(s, me.def.dodgeCost);
            case With::Step: out = Run(Normalized(from)); return eta <= 24;
        }
        return false;
    }

    // Ticks for which that one lies open, as far as one can see.
    int OpenFor(const Court& s, const Fighter& f, Tick now) const {
        if (f.phase == Phase::Dead || !Noticed(s, f, now)) return 0;
        if (f.phase == Phase::Broken) return f.brokenTicks - f.phaseTick;
        if (f.phase == Phase::Stagger) return f.staggerTicks - f.phaseTick;
        if (f.phase == Phase::Recovery && MoveOf(f)) return MoveOf(f)->recovery - f.phaseTick;
        return 0;
    }
    Command Strike(const Court& s, const Fighter& foe, int time) const {
        const Fighter& me = s.Hero();
        const KitDef& kit = Kit(Rank::Samurai);
        const Vec2 to = foe.position - me.position;
        const MoveDef &heavy = MoveNamed(me.def, kit.heavy), &light = MoveNamed(me.def, kit.light);
        const auto reach = [&](const MoveDef& m) { return Length(to) <= m.range + foe.def.radius - 0.1f; };
        if (time > heavy.startup + 6 && foe.phase == Phase::Broken && Affords(s, heavy.staminaCost)) return reach(heavy) ? Cut(to, kit.heavy) : Run(to);
        return reach(light) ? Cut(to, kit.light) : Run(to);
    }

    Command Offend(Court& s, Tick now, const Fighter* threat, int soonest) {
        const Fighter& me = s.Hero();
        if (s.Gone(watched_)) watched_ = 1 - watched_;
        const Fighter &a = s.Saku(), &b = s.Nozomi();
        const Fighter& watched = s.Man(watched_);
        const Vec2 to = watched.position - me.position;
        if (s.Saku().phase == Phase::Broken) {                                              // both, so the nearer one
            const Fighter& foe = !s.Gone(1) && Length(b.position - me.position) < Length(a.position - me.position) ? b : a;
            if (const int time = OpenFor(s, foe, now); time > 0) return Strike(s, foe, time);
        }
        const std::size_t next = s.Next();
        const std::vector<Blade>& blades = s.Blades();
        const std::size_t expects = next + (Overrun(s) ? 1 : 0);
        const int until = habits_.counts && s.Runs() && expects < blades.size() ? static_cast<int>(blades[expects].falls - now) : 1000;
        const MoveDef& light = MoveNamed(me.def, Kit(Rank::Samurai).light);
        const int needs = light.startup + light.active + light.cancelFrom + 8;               // a cut, and the guard up again
        const bool time = std::min(threat ? soonest : 1000, until) > needs;
        const bool empties = habits_.usesEmpty && next < blades.size() && blades[next].string < 2;
        const bool waits = habits_.untilCaught > 0 ? !Believes() : habits_.waits && !empties && burnt_ >= habits_.learnsEmpty;

        // Into whom? After the last blade of a string into him whose it was; the greedy ones into anybody at any time.
        if (s.Runs() && next > 0 && next < blades.size() && time) {
            const Blade& before = blades[next - 1];
            const bool rests = before.last, empty = s.Stage() == 2 && !before.last;
            const bool sees = clangs_ >= habits_.learnsBlade;                               // that the blade of one is not before him just now
            const int man = s.Gone(1) ? 0 : !habits_.greedy ? before.man : sees && OpenFor(s, s.Man(1 - watched_), now) > 0 ? 1 - watched_ : watched_;
            const Fighter& foe = s.Man(man);
            const bool wants = habits_.greedy ? now >= rests_ && !(empty && waits) && (!sees || OpenFor(s, foe, now) > 0) : rests || (empty && !waits);
            if (wants && (row_ < habits_.hits || (empty && Believes())) && Length(foe.position - me.position) < 4.0f) return Strike(s, foe, 0);
        }
        // Both before him, or he gives ground.
        if (!s.Gone(1) && Angle(s) > 110.0f) return Run((Normalized(a.position - me.position) + Normalized(b.position - me.position)) * -1.0f);
        return Length(to) > 3.0f ? Run(to) : Command{CommandKind::Move, to * 0.0005f, {}};
    }

    Habits habits_;
    Rng rng_;
    std::array<Look, 2> looks_;
    int watched_ = 0, row_ = 0, vain_ = 0, clangs_ = 0, burnt_ = 0, caught_ = 0;
    Tick rests_ = 0;
};

// ---- Whole fights ---------------------------------------------------------------------------------------------------------------------

inline FighterDef Hero(float health = 120.0f) { FighterDef hero = HeroIn(Three().content, "ch3", Rank::Samurai); hero.maxHealth = health; return hero; }

// The boons that somebody has when he comes to the two: he walks through the whole chapter and takes one of what he is offered each time.
struct Kitted { RunState run; FighterDef hero; };
inline Kitted Prepared(std::uint64_t seed) {
    Kitted out;
    Profile profile = Samurai();
    Rng dice(seed * 6151 + 11);
    const RunContent& content = Three().content;
    RunDirector director(content, profile);
    director.SetBaseHealth(120);
    CHECK(director.Begin("ch3", dice.Next()).ok);
    const auto start = director.StartOffers();
    if (!start.empty()) CHECK(director.TakeStart(start[dice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
    for (int depth = 1; depth <= content.chapters.at(2).roomsBeforeBoss + 1; ++depth) {
        const auto doors = director.Doors();
        if (doors.empty()) break;
        const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
        CHECK(director.Enter(door.roomId).ok);
        if (door.kind == RoomKind::Boss) break;
        (void)director.FightWon(true);
        std::vector<BoonDef> offers = director.Offers();
        std::erase_if(offers, [&](const BoonDef& boon) { return director.Price(boon) > profile.run.coins; });
        if (!offers.empty()) CHECK(director.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id).ok);
    }
    out.hero = director.ApplyBoons(Hero());
    out.run = profile.run;
    out.run.health = out.hero.maxHealth;
    return out;
}

struct Tally {
    int fights = 0, wins = 0, deaths = 0, endless = 0;
    float lost = 0, seconds = 0, won = 0, left = 0;             // sums: health lost, length; `won`: length of the fights he won; `left`: what the two had left in those he lost, as a share
    int parries = 0, inRow = 0, breaks = 0, fills = 0, braced = 0;
    std::array<int, 3> diedIn{};
    std::array<float, 3> phaseSeconds{}, phaseLost{};           // of the fights that were won
    std::set<std::string> heard;
    std::map<std::string, float> hurt, dealt;
    std::map<std::string, int> killers;
    float Rate() const { return fights ? static_cast<float>(wins) / static_cast<float>(fights) : 0.0f; }
    float Lost() const { return fights ? lost / static_cast<float>(fights) : 0.0f; }
    float Won() const { return wins ? won / static_cast<float>(wins) : 0.0f; }
};

// phase -1: the whole fight; otherwise from the health at which this phase begins to the health at which the next one does.
struct Trial { int phase = -1; bool boons = true; float limit = 420; const BossDef* def = nullptr; std::vector<std::string> extra = {}; };
template <class Make>
Tally Fight(const Make& make, int from, int to, const Trial& trial = {}) {
    Tally t;
    const BossDef& def = trial.def ? *trial.def : Def();
    for (int seed = from; seed <= to; ++seed) {
        Kitted kit;
        if (trial.boons) kit = Prepared(static_cast<std::uint64_t>(seed)); else { kit.hero = Hero(); kit.run.health = 120; }
        for (const std::string& id : trial.extra) if (std::find(kit.run.boons.begin(), kit.run.boons.end(), id) == kit.run.boons.end()) kit.run.boons.push_back(id);
        Court s(static_cast<std::uint64_t>(seed), kit.hero, def);
        BoonEffects effects(Three().content, kit.run);
        effects.EnterRoom(s.world, s.player);
        const float full = def.fighter.maxHealth, before = s.Hero().health;
        float until = 0;
        if (trial.phase >= 0) {
            const std::size_t phase = static_cast<std::size_t>(trial.phase);
            for (std::size_t i = 0; i < 2; ++i) { s.world.FindMutable(s.ids[i])->health = full * def.phases[phase].healthBelow; s.minds[i].bossPhase = trial.phase; }
            if (phase + 1 < def.phases.size()) until = full * def.phases[phase + 1].healthBelow;
        }
        auto bot = make(static_cast<std::uint64_t>(seed));
        int tick = 0;
        std::array<float, 3> spent{}, bled{};
        while (tick < static_cast<int>(trial.limit * 60) && s.Left() * full > until && s.Hero().phase != Phase::Dead) {
            const std::size_t stage = static_cast<std::size_t>(std::clamp(s.Stage(), 0, 2));
            const float health = s.Hero().health;
            s.Step(bot(s));
            ++tick;
            spent[stage] += 1.0f / 60.0f;
            bled[stage] += std::max(health - s.Hero().health, 0.0f);
        }
        const bool won = s.Left() * full <= until && s.Hero().phase != Phase::Dead;
        ++t.fights; t.wins += won; t.deaths += s.Hero().phase == Phase::Dead; t.endless += tick >= static_cast<int>(trial.limit * 60);
        t.lost += std::max(before - s.Hero().health, 0.0f); t.seconds += static_cast<float>(tick) / 60.0f;
        if (won) { t.won += static_cast<float>(tick) / 60.0f; for (std::size_t i = 0; i < 3; ++i) { t.phaseSeconds[i] += spent[i]; t.phaseLost[i] += bled[i]; } } else t.left += s.Left();
        if (s.Hero().phase == Phase::Dead) {
            ++t.diedIn[static_cast<std::size_t>(std::clamp(s.Stage(), 0, 2))];
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.outcome == HitOutcome::Killed) ++t.killers[std::to_string(s.Stage() + 1) + " " + e.moveId];
        }
        t.parries += s.parried[0] + s.parried[1]; t.inRow += s.inRow; t.breaks += s.breaks; t.fills += s.fills; t.braced += s.braced;
        t.heard.insert(s.heard.begin(), s.heard.end());
        for (const auto& [what, sum] : s.hurt) t.hurt[what] += sum;
        for (const auto& [what, sum] : s.dealt) t.dealt[what] += sum;
    }
    return t;
}
inline void Show(const std::string& what, const Tally& t) {
    const auto each = [&](float sum) { return static_cast<double>(sum / static_cast<float>(std::max(t.fights, 1))); };
    const auto phase = [&](std::size_t i) { return static_cast<double>(t.phaseSeconds[i] / static_cast<float>(std::max(t.wins, 1))); };
    std::printf("  %-40s %4d/%d %5.1f%%  lost %5.1f  won in %5.1f s (%.0f+%.0f+%.0f)  left %3.0f%%  parry %.1f in row %.1f  break %.1f  fill %.1f braced %.1f  died in %d/%d/%d%s\n", what.c_str(), t.wins, t.fights, static_cast<double>(t.Rate() * 100),
        each(t.lost), static_cast<double>(t.Won()), phase(0), phase(1), phase(2), static_cast<double>(t.left * 100 / static_cast<float>(std::max(t.fights - t.wins, 1))),
        each(static_cast<float>(t.parries)), each(static_cast<float>(t.inRow)), each(static_cast<float>(t.breaks)), each(static_cast<float>(t.fills)), each(static_cast<float>(t.braced)), t.diedIn[0], t.diedIn[1], t.diedIn[2],
        t.endless ? ("  endless " + std::to_string(t.endless)).c_str() : "");
}
inline void ShowWhy(const Tally& t) {
    for (const auto* list : {&t.hurt, &t.dealt}) {
        std::printf("      %s", list == &t.hurt ? "he loses " : "he deals ");
        for (const auto& [what, sum] : *list) if (sum >= static_cast<float>(t.fights) * 2) std::printf(" %s %.1f", what.c_str(), static_cast<double>(sum / static_cast<float>(t.fights)));
        std::printf("\n");
    }
    if (!t.killers.empty()) { std::printf("      killed by"); for (const auto& [what, n] : t.killers) std::printf("  %s x%d", what.c_str(), n); std::printf("\n"); }
}

// ---- The people of DESIGN.md 4.5 -------------------------------------------------------------------------------------------------------

inline Habits PairParry() { Habits h; h.name = "PairParry"; h.usesEmpty = true; return h; }      // the answer: parries each blade, braces on the bell, strikes after a string
inline Habits Reacts(Habits h) { h.eyes = kHuman; return h; }
inline Habits NeverParries() { Habits h; h.name = "never parries"; h.answer = With::Dodge; return h; }
inline Habits StepsBack() { Habits h; h.name = "never parries, walks out"; h.answer = With::Step; return h; }
inline Habits SameMan() { Habits h; h.name = "parries only Saku"; h.onlyOne = true; return h; }
inline Habits IntoTheEmpty(Habits h) { h.name = "attacks into the empty beat"; h.waits = false; h.blind = true; return h; }
// He takes the beat for his, and finds out: it has to strike him `caught` times before he waits. What the last phase costs a learner has to be asked of this one: those who wait from the beginning never pay empty_harder.
inline Habits FindsOut(Habits h, int caught) { h.name = "finds out about the beat"; h.usesEmpty = false; h.waits = true; h.learnsEmpty = 0; h.blind = caught > 0; h.untilCaught = caught; return h; }
inline Habits NoMechanic() { Habits h; h.name = "no mechanic"; h.eyes = kHuman; h.answer = With::Dodge; h.braces = false; return h; }
inline Habits FirstTime() {
    Habits h;
    h.name = "first meeting"; h.eyes = kFirstMeeting; h.locked = h.greedy = h.tires = true; h.hits = 4; h.waits = true; h.learnsEmpty = 1; h.learnsBlade = 3; h.counts = false;
    return h;
}
inline auto As(const Habits& habits) { return [habits](std::uint64_t seed) { return Soldier(habits, seed); }; }

// Keeps out of the way instead of answering: he walks out of the reach of a blade that he has seen go up, stays just outside, and has his own cut under way
// before it falls. He neither parries nor braces. What he does about the last blade of a string can be something else: whoever has kept away from that one
// finds the sword before the man again.
struct Walks {
    const char* name = "";
    enum class Tool : std::uint8_t { Light, Thrust, Heavy } tool = Tool::Thrust;
    int lead = 6;                                               // begins his cut so many ticks before the blade falls
    With last = With::Step;                                     // Step, Dodge (past the man) or Guard
    bool mids = true;                                           // strikes behind the other blades of a string as well
    float margin = 0.2f, eye = 0.0f;                            // metres outside the reach of the blade where he wants to be, and by how much he misjudges it
    float reacts = 15, scatter = 2, hand = 3, overlooks = 0.04f;                                // ticks to see a blade, their spread and that of his fingers; share of the blades he does not see
};
class Walker {
public:
    Walker(const Walks& walks, std::uint64_t seed) : walks_(walks), rng_(seed * 7919 + 13) {}

    Command operator()(Court& s) {
        const Tick now = s.world.Now();
        const Fighter& me = s.Hero();
        const Fighter* threat = nullptr;
        const Look* look = nullptr;
        int eta = 1000;
        for (int man = 0; man < 2; ++man) {
            const Fighter& f = s.Man(man);
            Look& seen = looks_[static_cast<std::size_t>(man)];
            if (s.Gone(man)) continue;
            if (f.phase == Phase::Startup && f.action.swing != seen.swing) {
                const float reacts = std::max(8.0f, walks_.reacts + Error(walks_.scatter)), early = Error(walks_.hand), far = Error(walks_.eye);
                seen = {f.action.swing, now + static_cast<Tick>(reacts), static_cast<int>(std::lround(early)), far, rng_.Unit() < walks_.overlooks};
            }
            if (!Attacking(f) || seen.overlooked || now < seen.notices) continue;
            if (const int falls = Eta(s, f); falls >= 0 && falls < eta) { eta = falls; threat = &f; look = &seen; }
        }
        if (s.Saku().phase != Phase::Broken) broken_ = now;
        if (me.phase == Phase::Held) return Dodge({1, 0});
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return {};
        const bool shielded = me.phase == Phase::Guard || me.phase == Phase::Brace;
        const KitDef& kit = Kit(Rank::Samurai);
        const Fighter& near = !s.Gone(1) && Length(s.Nozomi().position - me.position) < Length(s.Saku().position - me.position) ? s.Nozomi() : s.Saku();
        if (now >= broken_ + 15) {
            const Vec2 to = near.position - me.position;
            if (shielded) return Lower();
            return Length(to) < 2.5f ? Cut(to, near.brokenTicks - near.phaseTick > 32 && me.stamina > 24 ? kit.heavy : kit.light) : Run(Normalized(to));
        }
        const MoveDef& tool = MoveNamed(me.def, walks_.tool == Walks::Tool::Light ? kit.light : walks_.tool == Walks::Tool::Thrust ? kit.thrust : kit.heavy);
        const float reach = tool.range + tool.lunge * 0.66f + near.def.radius - 0.1f;
        const bool canCut = me.stamina >= tool.staminaCost;
        const std::vector<Blade>& blades = s.Blades();
        const std::size_t next = s.Next();
        if (threat) return Avoid(s, *threat, *look, eta, tool, canCut ? reach : 0.0f, next < blades.size() && blades[next].last);
        if (shielded) return Lower();
        // Behind the last blade, for whoever has stayed near.
        if (walks_.last != With::Step && s.Runs() && next > 0 && blades[next - 1].last && now - blades[next - 1].falls < 40 && struck_ != next && canCut) {
            const Vec2 to = s.Man(s.Gone(1) ? 0 : blades[next - 1].man).position - me.position;
            if (Length(to) > reach) return Run(Normalized(to));
            if (me.phase == Phase::Idle) struck_ = next;
            return Cut(to, tool.id);
        }
        // Nothing is up: at arm's length from the nearer one, and not with his back to the wall.
        const Vec2 to = near.position - me.position;
        if (Length(to) < 2.4f) return Run(Normalized(Normalized(to) * -1.0f - (Length(me.position) > 8.5f ? Normalized(me.position) : Vec2{})));
        return Run(Length(to) > 3.1f ? Normalized(to) : to * 0.001f);
    }

private:
    struct Look { int swing = -1; Tick notices = 0; int early = 0; float far = 0; bool overlooked = false; };

    Command Avoid(const Court& s, const Fighter& threat, const Look& look, int eta, const MoveDef& tool, float reach, bool isLast) const {
        const Fighter& me = s.Hero();
        const Vec2 to = threat.position - me.position, toward = Normalized(to), away = toward * -1.0f;
        const float gap = Length(to), his = MoveOf(threat)->range + me.def.radius, wants = his + walks_.margin + look.far;
        const Telegraph kind = MoveOf(threat)->telegraph;
        const bool last = isLast && kind == Telegraph::Normal;
        if (kind == Telegraph::Charge) return eta <= 5 + look.early ? Dodge(Side(away)) : Command{};
        if (last && walks_.last == With::Guard) return eta <= 14 + look.early ? Guard(DefenceAim(s.world, me.id, to, false)) : gap > 1.5f ? Run(toward) : Command{};
        if (last && walks_.last == With::Dodge) {
            if (me.phase == Phase::Guard) return Lower();
            return eta <= 4 + look.early ? Dodge(toward + Side(away) * 0.5f) : gap > 1.5f ? Run(toward) : Command{};
        }
        if ((walks_.mids || last) && gap > wants - 0.1f && gap <= reach && eta <= walks_.lead + look.early) return Cut(to, tool.id);
        if (me.phase != Phase::Idle && me.phase != Phase::Guard) return Run(away);
        if (me.phase == Phase::Guard && kind != Telegraph::Undodgeable) return Lower();
        if (gap + static_cast<float>(std::max(eta - 1, 0)) * me.def.moveSpeed / 60.0f < his + 0.03f) {                       // he will not be out of it in time
            if (kind == Telegraph::Undodgeable) return eta <= 12 ? Guard(DefenceAim(s.world, me.id, to, false)) : Run(away);
            return eta <= 4 + look.early && me.stamina >= me.def.dodgeCost ? Dodge(away - Side(away) * 0.4f) : Run(away);
        }
        if (gap < wants) return Run(Length(me.position) > 9.5f ? Normalized(away + Side(away) * (Dot(Side(away), me.position) < 0 ? 1.2f : -1.2f)) : away);      // along the wall
        return Run(to * (gap > reach - 0.2f ? 0.6f / gap : 0.001f));
    }
    float Error(float spread) { float sum = -6.0f; for (int i = 0; i < 12; ++i) sum += rng_.Unit(); return sum * spread; }       // twelve dice make a bell

    Walks walks_;
    Rng rng_;
    std::array<Look, 2> looks_;
    Tick broken_ = 0;
    std::size_t struck_ = 0;
};
inline auto As(const Walks& walks) { return [walks](std::uint64_t seed) { return Walker(walks, seed); }; }

// Those who know one thing. Each strikes at every opening as well, or he could not win at all.
inline bool Opening(const Court& s, Command& out) {
    const Fighter* open = Nearest(s, Open);
    if (!open || Length(open->position - s.Hero().position) > 3.4f) return false;
    out = Assault(s, *open, Kit(Rank::Samurai).light);
    return true;
}
inline Vec2 ToNearest(const Court& s) { const Fighter* foe = Nearest(s); return foe ? foe->position - s.Hero().position : Vec2{1, 0}; }
inline Command OnlyDodge(Court& s) { Command c; return Opening(s, c) ? c : Dodge(Side(ToNearest(s))); }
inline Command OnlyGuard(Court& s) { Command c; return Opening(s, c) ? c : Guard(DefenceAim(s.world, s.player, ToNearest(s), false)); }
inline Command OnlyBack(Court& s) { Command c; return Opening(s, c) ? c : Run(Normalized(ToNearest(s)) * -1.0f); }
inline Command OnlyMash(Court& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe, Kit(Rank::Samurai).light) : Command{}; }
inline Command OnlyHeavy(Court& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe, Kit(Rank::Samurai).heavy) : Command{}; }
inline Command OnlyThrust(Court& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe, Kit(Rank::Samurai).thrust) : Command{}; }
inline Command OnlyBrace(Court& s) { Command c; return Opening(s, c) ? c : Command{CommandKind::Brace, DefenceAim(s.world, s.player, ToNearest(s), true), {}}; }
// Raises his guard again and again and lets the blades run into it: nothing but parries, without looking who strikes and when.
inline Command OnlyParry(Court& s) {
    if (Command c; Opening(s, c)) return c;
    const Fighter& me = s.Hero();
    if (me.phase == Phase::Guard && me.phaseTick >= me.parryTicks - 1) return Lower();
    return Guard(DefenceAim(s.world, s.player, ToNearest(s), false));
}
// The same with a start of their own for every seed: they decide nothing by chance, and all fights would be the same one.
inline auto Later(Command (*bot)(Court&)) { return [bot](std::uint64_t seed) { return [bot, waits = static_cast<int>(seed * 7 % 61)](Court& s) mutable { return waits-- > 0 ? Command{} : bot(s); }; }; }

}  // namespace twins
