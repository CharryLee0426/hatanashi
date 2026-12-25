// Saku and Nozomi: the beat they keep, how it is answered, where they stand, what is to be seen and heard of them, and whole fights. DESIGN.md 4.2 and 4.5.
// The fights at the end prove that their rules can be answered and cannot be got round. They say nothing about how the fight feels.
// Shards: 55
#include "BotsTwins.h"
#include "Hash.h"
using namespace twins;

namespace {

// The build with the sanitizers looks for errors of memory in fewer fights and proves no rate; the other one does.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_TWINS_SLOW 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define HATA_TWINS_SLOW 1
#endif
#if defined(HATA_TWINS_SLOW)
constexpr bool kSlowBuild = true;
#else
constexpr bool kSlowBuild = false;
#endif

// ---- Tools ----------------------------------------------------------------------------------------------------------------------------

const std::string kCut = "move_twin_cut", kQuick = "move_twin_cut_2", kCross = "move_twin_cross", kWater = "move_twin_water", kGrasp = "move_saku_grasp", kFill = "move_twin_fill";
const std::string kKatana = "move_player_katana_1";

// A hero who outlives any test: neither health nor breath nor posture ever runs out.
const FighterDef& Lasting() { static const FighterDef hero = [] { FighterDef h = Hero(1e6f); h.maxPosture = h.maxStamina = 1e6f; return h; }(); return hero; }
struct Yard : Court {
    explicit Yard(int phase = 0, std::uint64_t seed = 1, const BossDef& def = Def(), const FighterDef& hero = Lasting()) : Court(seed, hero, def) {
        if (phase == 0) return;
        world.SetTransform(player, {0, 0}, {1, 0});                                                      // the later ones begin where the fight is, not at the gate
        world.SetTransform(ids[0], {1.6f, 1.1f}, {-1, 0}); world.SetTransform(ids[1], {1.6f, -1.1f}, {-1, 0});
        for (std::size_t i = 0; i < 2; ++i) { world.FindMutable(ids[i])->health = def.fighter.maxHealth * def.phases[static_cast<std::size_t>(phase)].healthBelow * 0.98f; minds[i].bossPhase = phase; }
    }
    Fighter& Body(int man) { return *world.FindMutable(ids[static_cast<std::size_t>(man)]); }
    // As if the hero had struck him just now, wherever he stands.
    void Blow(int man, float damage = 1.0f, float posture = 0.0f) { world.Inflict(player, ids[static_cast<std::size_t>(man)], damage, posture, kKatana); }
    Tick From() const { return minds[0].beat.from; }
    Tick At() const { return world.Now() - From(); }                                                    // ticks since the first blow of the phase
    // Whatever they lose, they stay in this phase.
    void Heal() {
        const float least = bossDef.fighter.maxHealth * bossDef.phases[static_cast<std::size_t>(Stage())].healthBelow * 0.98f;
        for (int man = 0; man < 2; ++man) if (Body(man).health > 0) Body(man).health = std::max(Body(man).health, least);
        for (BrainMemory& mind : minds) if (mind.sharedHealth > 0) mind.sharedHealth = Body(0).health;
    }
};
const MoveDef& Plain(const std::string& id) {
    for (const BossMember& member : Def().members) for (const MoveDef& move : member.fighter.moves) if (move.id == id) return move;
    CHECK(false);
    static const MoveDef none; return none;
}
int First(const std::string& id) { return static_cast<int>(static_cast<float>(Plain(id).startup) * 1.25f + 0.5f); }          // shown for the first time

// Runs until it holds after a step; false when that takes longer than `limit`.
template <class Until, class Do> bool Reach(Court& s, int limit, const Until& until, const Do& hero) { for (int i = 0; i < limit; ++i) { s.Step(hero(s)); if (until()) return true; } return false; }
template <class Until> bool Reach(Court& s, int limit, const Until& until) { return Reach(s, limit, until, [](const Court&) { return Command{}; }); }

// Writes down every swing: whose it is, which move, on which tick it is raised, and on which the blade falls. -1: it never fell.
struct Swing { int man; std::string move; Tick raised, falls = -1; bool guarded = false; };
struct Clerk {
    std::vector<Swing> swings;
    std::array<int, 2> last{-1, -1};
    std::size_t written = 0;
    void operator()(const Court& s) {
        for (int man = 0; man < 2; ++man) {
            const Fighter& f = s.Man(man);
            if (f.phase == Phase::Startup && f.phaseTick == 0 && f.action.swing != last[static_cast<std::size_t>(man)]) { last[static_cast<std::size_t>(man)] = f.action.swing; swings.push_back({man, MoveOf(f)->id, s.world.Now()}); }
        }
        for (; written < s.falls.size(); ++written) for (std::size_t i = swings.size(); i-- > 0;) if (swings[i].man == s.falls[written].man) { swings[i].falls = s.falls[written].tick; break; }
    }
};

// ---- The beat ---------------------------------------------------------------------------------------------------------------------------

// Nobody hinders them: then what falls is the table of the document, blade by blade, for a minute and a half, whatever the hero does with his feet and his
// guard. What is shown for the first time is raised for 1.25 times as long, and it is the raising that begins earlier; everything else keeps to its startup.
void Beat(int phase) {
    struct Hero { const char* name; bool stays; std::function<Command(const Court&)> plays; };
    const std::vector<Hero> heroes{
        {"stands", true, [](const Court&) { return Command{}; }},
        {"guards", true, [](const Court& s) { return Guard(DefenceAim(s.world, s.player, s.Saku().position - s.Hero().position, false)); }},
        {"walks round them", false, [](const Court& s) { return Run(Side(Normalized(s.Saku().position - s.Hero().position)) * 0.5f); }},
        {"dodges for ever", false, [](const Court& s) { return Dodge(Side(Normalized(s.Saku().position - s.Hero().position))); }}};
    for (const auto& [name, stays, hero] : heroes) {
        Yard s(phase);
        Clerk clerk;
        std::array<std::vector<float>, 2> away;                                                          // how far he was from each of them, by ticks
        s.watch = [&](const Court& c) { clerk(c); for (int man = 0; man < 2; ++man) away[static_cast<std::size_t>(man)].push_back(Length(c.Man(man).position - c.Hero().position)); };
        for (int i = 0; i < 60 * 90; ++i) s.Step(hero(s));
        // What falls is in the table, with its man and its move. What is in the table and does not fall was not begun, for he was too far away just then.
        const std::vector<Blade> score = BladesOf(phase, s.From(), 60);
        int due = 0, missed = 0, wrong = 0;
        for (const Fall& fall : s.falls) wrong += std::none_of(score.begin(), score.end(), [&](const Blade& b) { return b.falls == fall.tick && b.man == fall.man && b.move == fall.move; });
        for (const Blade& blade : score) {
            if (blade.falls > s.world.Now()) break;
            ++due;
            if (std::any_of(s.falls.begin(), s.falls.end(), [&](const Fall& f) { return f.tick == blade.falls; })) continue;
            ++missed;
            const MoveDef& move = Plain(blade.move);
            const std::vector<float>& distance = away[static_cast<std::size_t>(blade.man)];
            bool near = true;
            for (const int startup : {move.startup, First(blade.move)}) {
                const Tick begins = blade.falls - startup - 1;
                if (begins >= 0) near = near && distance[static_cast<std::size_t>(begins)] <= move.range + Lasting().radius;
            }
            wrong += near;
        }
        std::printf("  phase %d, he %s: %d of %d blades have fallen, %d wrong\n", phase + 1, name, due - missed, due, wrong);
        CHECK(due > 40 && wrong == 0 && static_cast<int>(s.falls.size()) == due - missed);
        if (stays) CHECK(missed == 0);
        std::set<std::string> shown;
        for (std::size_t i = 0; i < clerk.swings.size(); ++i) {
            const Swing& swing = clerk.swings[i];
            if (swing.falls < 0) { CHECK(s.world.Now() - swing.raised < 80); continue; }
            const auto blade = std::find_if(score.begin(), score.end(), [&](const Blade& b) { return b.falls == swing.falls; });
            const bool slow = blade != score.end() && (blade->string == 0 || (swing.move != kCut && swing.move != kQuick && shown.count(swing.move) == 0));
            CHECK(swing.falls - swing.raised == (slow ? First(swing.move) : Plain(swing.move).startup));
            shown.insert(swing.move);
        }
    }
}
// The first string of a phase begins when both are on their feet, and in the first one when he is near: whoever waits at the gate is not struck at.
void Begins() {
    Yard far;
    far.world.SetTransform(far.player, {-10.0f, 0}, {1, 0});
    for (int man = 0; man < 2; ++man) far.world.SetTransform(far.ids[static_cast<std::size_t>(man)], {8.0f, man ? -2.0f : 2.0f}, {-1, 0});
    int ran = 0;
    for (int i = 0; i < 60; ++i) { far.Step({}); ran += far.Runs(); }
    CHECK(ran == 0 && far.falls.empty());
    CHECK(Reach(far, 600, [&] { return far.Runs(); }));                                                  // they come to him
    CHECK(far.minds[0].beat.from == far.minds[1].beat.from && far.minds[0].beat.from == far.world.Now() - 1 + 20 + 1 + First(kCut));
    for (const int phase : {1, 2}) {
        // The bar is struck down to the next phase while both lie broken: the new beat waits until they are up again.
        Yard s(phase - 1);
        CHECK(Reach(s, 900, [&] { return s.falls.size() == 2; }));
        s.Blow(0, s.Body(0).health - Def().fighter.maxHealth * Def().phases[static_cast<std::size_t>(phase)].healthBelow * 0.97f, 5000);
        CHECK(Reach(s, 5, [&] { return s.Stage() == phase; }) && s.Saku().phase == Phase::Broken);
        const Tick now = s.world.Now();
        CHECK(!s.Runs());
        CHECK(Reach(s, 200, [&] { return s.Runs(); }));
        CHECK(s.Saku().phase != Phase::Broken && s.world.Now() - now >= Def().fighter.brokenTicks - 5);
        CHECK(Reach(s, 100, [&] { return s.falls.size() == 3; }) && s.falls.back().tick == s.From());
    }
}

// No phase begins without its first blade. Whatever they were at when the bar crossed the line, a cross and its long recovery as well, what falls first is
// blade 0, Saku's, raised slowly, and the clock counts from there. The same when something comes between on the very tick on which he has to raise it.
void FirstBlade() {
    int later = 0;
    Tick longest = 0;
    for (const int phase : {0, 1}) for (Tick at = -45; at < (phase ? 640 : 380); at += kSlowBuild ? 23 : 1) {
        Yard s(phase);
        CHECK(Reach(s, 300, [&] { return s.Runs(); }));
        while (s.At() < at) s.Step({});
        const Tick crossed = s.world.Now();
        s.Blow(0, s.Body(0).health - Def().fighter.maxHealth * Def().phases[static_cast<std::size_t>(phase) + 1].healthBelow + 1);
        Clerk clerk;
        s.watch = [&](const Court& c) { clerk(c); };
        CHECK(Reach(s, 400, [&] { return s.Stage() == phase + 1 && s.Runs() && s.At() >= 0; }));
        CHECK(!s.falls.empty() && s.falls.back().tick == s.From() && s.falls.back().man == 0 && s.falls.back().move == kCut);
        s.Step({});                                                                                      // the clerk writes it down now
        CHECK(std::any_of(clerk.swings.begin(), clerk.swings.end(), [&](const Swing& swing) { return swing.falls == s.From() && swing.falls - swing.raised == First(kCut); }));
        longest = std::max(longest, s.From() - crossed);
        later += s.From() - crossed > 71;
    }
    std::printf("  the first blade of a phase falls %d ticks after the blow at the latest, and %d times later than 71\n", longest, later);
    CHECK(later > 0 && longest <= 71 + First(kCross) + 5 + 56 + 8);                                       // a whole cross, with what it freezes, and no more
    for (const int phase : {0, 1, 2}) for (const bool stands : {true, false}) {
        Yard s(phase);
        CHECK(Reach(s, 300, [&] { return s.Runs() && s.At() == -First(kCut) - 1; }));
        const Tick from = s.From();
        if (stands) s.Body(0).phase = Phase::Stagger, s.Body(0).phaseTick = 0, s.Body(0).staggerTicks = 18;
        else s.world.SetTransform(s.player, s.Saku().position + Vec2{-9, 0}, {1, 0});                     // he has run away, and nobody raises a blade at nobody
        CHECK(Reach(s, 600, [&] { return !s.falls.empty(); }));
        CHECK(s.From() > from && s.falls[0].tick == s.From() && s.falls[0].man == 0 && (s.Gone(1) || s.minds[1].beat.from == s.From()));
    }
    // Both on their feet: it does not matter which of the two still has to get up.
    for (const int man : {0, 1}) {
        Yard s(1);
        s.Body(man).phase = Phase::Stagger; s.Body(man).phaseTick = 0; s.Body(man).staggerTicks = 40;
        CHECK(Reach(s, 300, [&] { CHECK(!s.Runs() || s.Man(man).phase != Phase::Stagger); return s.Runs(); }) && s.world.Now() >= 40);
    }
}

// Whatever is done to them, the beat stays where it is. At random moments one of them is struck, staggered or frozen, or both are broken. A blade that falls
// falls on the tick that was written for it, also when he was frozen in the middle of the swing. One that does not fall belonged to somebody who could not.
void Disturbed(int part) {
    int struck = 0, missed = 0, fallen = 0, filled = 0;
    for (int seed = 1 + part * 100; seed <= (kSlowBuild ? 4 : 25) + part * 100; ++seed) for (const int phase : {0, 1, 2}) {
        Yard s(phase, static_cast<std::uint64_t>(seed));
        Rng dice(static_cast<std::uint64_t>(seed) * 977 + static_cast<std::uint64_t>(phase));
        CHECK(Reach(s, 600, [&] { return s.Runs() && s.At() > -First(kCut); }));                          // the first blade is up: from here on nothing moves the beat
        const Tick from = s.From();
        std::array<std::vector<bool>, 2> helpless;                                                       // by ticks since here: staggered, broken, or in the recovery of a run
        const Tick start = s.world.Now();
        std::map<int, int> comes;                                                                        // which blade is to be replaced by a run, and whose it is then
        s.watch = [&](const Court& c) {
            for (int man = 0; man < 2; ++man) {
                const Fighter& f = c.Man(man);
                const bool pays = f.phase == Phase::Recovery && MoveOf(f)->id != kCut && MoveOf(f)->id != kQuick && MoveOf(f)->id != kGrasp;       // that recovery is the player's, and nothing ends it
                helpless[static_cast<std::size_t>(man)].push_back(f.phase == Phase::Stagger || f.phase == Phase::Broken || pays);
            }
            if (const int due = c.minds[0].thing; phase < 2 && due > 0) comes[due / 2 - 1] = due % 2;
        };
        for (int i = 0; i < 60 * 40; ++i) {
            const int man = phase == 2 ? 0 : static_cast<int>(dice.Below(2));
            switch (dice.Below(60)) {
                case 0: s.world.Inflict(s.player, s.ids[static_cast<std::size_t>(man)], 1, 0, kKatana, 18); ++struck; break;
                case 1: if (s.Body(man).phase != Phase::Broken) s.Body(man).hitstop = 3 + static_cast<Tick>(dice.Below(8)); ++struck; break;
                case 2: s.Blow(man); ++struck; break;
                case 3: if (dice.Below(60) == 0) { s.Blow(man, 1, 5000); ++struck; } break;
                default: break;
            }
            s.Step({});
            s.Heal();
        }
        CHECK(s.From() == from && (s.Gone(1) || s.minds[1].beat.from == from));
        const std::vector<Blade> score = BladesOf(phase, from, 40);
        for (const Fall& fall : s.falls) {
            ++fallen;
            const bool fill = fall.move == kFill;
            filled += fill;
            const auto blade = std::find_if(score.begin(), score.end(), [&](const Blade& b) { return b.falls == fall.tick + (fill ? 2 : 0); });
            CHECK(blade != score.end() && (fill ? blade->move == kCut : blade->man == fall.man && blade->move == fall.move));
        }
        for (std::size_t number = 0; number < score.size(); ++number) {
            const Blade& blade = score[number];
            if (blade.falls >= s.world.Now()) break;
            if (blade.falls <= from) continue;
            if (std::any_of(s.falls.begin(), s.falls.end(), [&](const Fall& f) { return f.tick == blade.falls || (f.move == kFill && f.tick + 2 == blade.falls); })) continue;
            ++missed;
            const auto run = comes.find(static_cast<int>(number));
            const std::size_t man = static_cast<std::size_t>(run != comes.end() ? run->second : blade.man);
            bool could = true;
            for (Tick t = blade.falls - First(blade.move) - 3; t < blade.falls; ++t) {
                const std::size_t at = static_cast<std::size_t>(std::max(t - start, 0));
                if (at < helpless[0].size()) could = could && !helpless[man][at];
            }
            if (could) std::printf("  seed %d, phase %d: nothing hindered blade %d at %d, and it did not fall\n", seed, phase + 1, static_cast<int>(number), blade.falls - from);
            CHECK(!could);
        }
    }
    std::printf("  hindered %d times: %d blades fell, %d of them fills, each on its tick, and %d did not fall\n", struck, fallen, filled, missed);
    CHECK(missed > 0 && fallen > 500 / (kSlowBuild ? 10 : 1) && filled > 0);
}
// One of them is gone altogether: the other one's blades fall as if she were still there.
void OneIsGone() {
    for (const int phase : {0, 1}) for (const int gone : {0, 1}) {
        Yard s(phase);
        CHECK(Reach(s, 900, [&] { return s.falls.size() == 3; }));
        const Tick from = s.From();
        s.Body(gone).out = true;
        for (int i = 0; i < 60 * 30; ++i) s.Step({});
        CHECK(s.From() == from);
        std::vector<Blade> his;
        for (const Blade& blade : BladesOf(phase, from, 20)) if (blade.falls <= s.world.Now() && (blade.man != gone || blade.falls <= s.falls[2].tick)) his.push_back(blade);
        CHECK(s.falls.size() == his.size());
        for (std::size_t i = 0; i < std::min(his.size(), s.falls.size()); ++i) CHECK(s.falls[i].tick == his[i].falls && s.falls[i].man == his[i].man);
    }
}

// ---- Parrying one, and then the other --------------------------------------------------------------------------------------------------------

Habits Only(Habits habits) { habits.hits = 0; habits.usesEmpty = false; return habits; }                 // he defends himself and never strikes
// A parry of the other one than last time gives back 35, one of the same one half of it. Eight in turn break them in seven seconds, twenty on one man in 38.
void InTurn() {
    struct Row { const char* what; Habits habits; int parries; float seconds, most; };
    for (const Row& row : {Row{"in turn", Only(PairParry()), 8, 6.75f, 0.1f}, Row{"always Saku", Only(SameMan()), 20, 37.5f, 0.1f}}) {
        Yard s;
        Soldier bot(row.habits, 1);
        int parries = 0, last = -1, wrong = 0;
        Tick first = 0;
        while (s.breaks == 0 && s.world.Now() < 60 * 60) {
            const float before = s.Saku().posture;
            s.Step(bot(s));
            for (const CombatEvent& e : s.world.Events()) {
                if (e.target != s.player || e.outcome != HitOutcome::Parried) continue;
                const int man = s.ManOf(e.attacker);
                const float share = man == last ? Tuned(Def().tuning, "same_man", 1) : 1.0f, rises = s.Man(man).posture - before;
                wrong += s.Man(man).phase != Phase::Broken && std::abs(rises - 35.0f * share) > 0.2f;
                last = man;
                if (++parries == 1) first = s.world.Now();
            }
        }
        const float seconds = static_cast<float>(s.world.Now() - first) / 60.0f;
        std::printf("  parried %s: %d break them in %.1f s\n", row.what, parries, static_cast<double>(seconds));
        CHECK(wrong == 0 && parries == row.parries && std::abs(seconds - row.seconds) <= row.most);
        CHECK(s.Saku().phase == Phase::Broken || s.Nozomi().phase == Phase::Broken);
        s.Step({});
        CHECK(s.Saku().phase == Phase::Broken && s.Nozomi().phase == Phase::Broken);                     // both, and for the same time
        CHECK(Reach(s, 200, [&] { return s.Saku().phase != Phase::Broken; }));
        s.Step({});
        CHECK(s.Nozomi().phase != Phase::Broken);
    }
    // The first parry of all counts in full, whoever it is.
    for (const int man : {0, 1}) CHECK(Yard().Man(man).parryTaken == 1.0f);
}
// Alone every parry counts in full, and that of the blade in the empty beat three times.
void Alone() {
    Yard s(2);
    Soldier bot(Only(PairParry()), 1);
    int parries = 0, filled = 0, wrong = 0;
    Tick first = 0;
    while (s.breaks == 0 && s.world.Now() < 60 * 60) {
        const float before = s.Saku().posture;
        s.Step(bot(s));
        for (const CombatEvent& e : s.world.Events()) {
            if (e.target != s.player || e.outcome != HitOutcome::Parried) continue;
            const Blade& blade = s.Blades()[s.Next() - 1];
            const bool fills = !blade.first && !blade.last;
            filled += fills;
            wrong += s.Saku().phase != Phase::Broken && std::abs(s.Saku().posture - before - 35.0f * (fills ? Tuned(Def().tuning, "empty_parry", 1) : 1.0f)) > 0.2f;
            if (++parries == 1) first = s.world.Now();
        }
    }
    std::printf("  alone: %d parries, %d of them in the empty beat, break him in %.1f s\n", parries, filled, static_cast<double>(s.world.Now() - first) / 60);
    CHECK(wrong == 0 && filled >= 1 && parries <= 9);
    // Also for somebody who comes into the blade late: it cuts for four ticks, and on each of them the parry is worth the same.
    for (const bool fills : {true, false}) for (Tick late = 0; late < Plain(kCut).active; ++late) {
        Yard y(2);
        CHECK(Reach(y, 300, [&] { return y.Runs(); }));
        const std::vector<Blade> score = BladesOf(2, y.From(), 4);
        const auto blade = std::find_if(score.begin(), score.end(), [&](const Blade& b) { return fills ? !b.first && !b.last : b.first && b.string == 1; });
        while (y.world.Now() < blade->falls + late - 1) {
            const Tick left = blade->falls - y.world.Now();
            y.world.FindMutable(y.player)->phase = Phase::Idle;
            y.world.SetTransform(y.player, y.Saku().position + y.Saku().facing * (left > 3 ? 1.6f : 4.0f), y.Saku().facing * -1.0f);
            y.Step({});
        }
        y.world.SetTransform(y.player, y.Saku().position + y.Saku().facing * 1.4f, y.Saku().facing * -1.0f);
        const float before = y.Saku().posture;
        y.Step(Guard(y.Saku().position - y.Hero().position));
        CHECK(std::any_of(y.world.Events().begin(), y.world.Events().end(), [&](const CombatEvent& e) { return e.target == y.player && e.outcome == HitOutcome::Parried; }));
        CHECK(std::abs(y.Saku().posture - before - 35.0f * (fills ? Tuned(Def().tuning, "empty_parry", 1) : 1.0f)) < 0.2f);
    }
}

// A plain blow does only a quarter of its posture to whoever is not swinging himself: with cuts alone nobody breaks them. What a parry gives back counts in
// full, that is in InTurn. And when the hero lies broken they have their breath back.
void Breath() {
    const float share = Tuned(Def().tuning, "blow_posture", 1);
    CHECK(share == 0.25f);
    for (const bool swinging : {false, true}) {
        Yard s;
        CHECK(Reach(s, 600, [&] { return s.Runs(); }));
        CHECK(Reach(s, 200, [&] { return swinging ? s.Man(1).phase == Phase::Startup && s.Man(1).phaseTick > 5 : s.At() > 10 && s.Man(0).phase == Phase::Guard; }));
        const int man = swinging ? 1 : 0;
        const float before = s.Man(man).posture;
        s.Blow(man, 1, 100);
        CHECK(std::abs(s.Man(man).posture - before - 100.0f * (swinging ? 1.0f : share)) < 0.1f);
        s.Step({}); s.Step({});
        CHECK(std::abs(s.Man(0).posture - s.Man(1).posture) < 0.11f && s.Man(1).posture > before + 20);    // of both
    }
    FighterDef hero = Lasting();
    hero.maxPosture = 30;                                                                                // two cuts, and he lies there
    Yard s(0, 1, Def(), hero);
    CHECK(Reach(s, 600, [&] { return s.Runs(); }));
    s.Blow(0, 1, 400);
    CHECK(s.Man(0).posture > 90);
    CHECK(Reach(s, 300, [&] { return s.Hero().phase == Phase::Broken; }));
    s.Step({}); s.Step({});
    CHECK(s.Man(0).posture < 1 && s.Man(1).posture < 1);
}

// ---- The other one comes ---------------------------------------------------------------------------------------------------------------------

// The hero parries what falls, or only stands there, and blows come down on them as written: into whom, and on which tick after the first blade.
struct Rain { Tick at; int man; };
struct Rained { std::vector<Tick> bells, fills, blades; int comes = -1; };                               // blades: every other one that has fallen
using Hands = std::function<Command(Yard&, const Command&)>;
Rained Pour(int phase, const std::vector<Rain>& rain, bool parries, Tick until = 400, const Hands& hands = {}) {
    Yard s(phase);
    Rained out;
    Soldier bot(Only(PairParry()), 1);
    CHECK(Reach(s, 600, [&] { return s.Runs(); }));
    std::array<std::string, 2> before;
    while (s.At() < until) {
        for (const Rain& drop : rain) if (drop.at == s.At()) s.Blow(drop.man);
        const Command does = parries ? bot(s) : Command{};
        s.Step(hands ? hands(s, does) : does);
        for (int man = 0; man < 2; ++man) {
            if (s.State(man) == "twin_bell" && before[static_cast<std::size_t>(man)] != "twin_bell") { out.bells.push_back(s.At()); out.comes = man; }
            before[static_cast<std::size_t>(man)] = s.State(man);
        }
    }
    for (const Fall& f : s.falls) (f.move == kFill ? out.fills : out.blades).push_back(f.tick - s.From());
    return out;
}
void Fill() {
    CHECK(Number("fill_after") == 3);
    const auto rings = [](const Rained& r) { return r.bells.size(); };
    // Three blows into one of them, and the other one takes the place of the next cut for which he can be on his way in time: he rings a bell and comes.
    // Two ticks of run, and he is there on the beat. The first bell of all rings a quarter longer.
    const Rained nozomi = Pour(0, {{2, 1}, {8, 1}, {14, 1}}, false);
    CHECK(rings(nozomi) == 1 && nozomi.comes == 0 && nozomi.fills == std::vector<Tick>{88} && nozomi.bells[0] == 88 - First(kFill));
    // Her own blade falls at 45, so she cannot have rung by 45: she does that one, and comes for the next that she can reach. No beat goes by in silence.
    const Rained saku = Pour(0, {{2, 0}, {8, 0}, {14, 0}}, false, 200);
    CHECK(rings(saku) == 1 && saku.comes == 1 && saku.fills == std::vector<Tick>{178} && saku.blades == (std::vector<Tick>{0, 45, 90}));
    // From the second time on the bell is as long as the table says.
    const Rained twice = Pour(0, {{2, 1}, {8, 1}, {14, 1}, {130, 1}, {136, 1}, {142, 1}}, false);
    CHECK(rings(twice) == 2 && twice.fills == (std::vector<Tick>{88, 223}) && twice.bells[1] == 223 - Plain(kFill).startup);
    // Two are not enough. Nor are three with one for the other one between them, or a parry or a block of the other one's blade.
    CHECK(rings(Pour(0, {{2, 0}, {8, 0}}, false)) == 0);
    CHECK(rings(Pour(0, {{2, 0}, {8, 0}, {14, 1}, {20, 0}, {26, 0}}, false)) == 0);
    CHECK(rings(Pour(0, {{2, 0}, {8, 0}, {50, 0}}, true)) == 0);                                         // hers was parried at 45
    CHECK(rings(Pour(0, {{2, 0}, {8, 0}, {50, 0}}, false)) == 1);                                        // here it struck him: that is no answer
    CHECK(rings(Pour(0, {{2, 0}, {8, 0}, {50, 0}}, false, 400, [](Yard& s, const Command&) { return s.At() < 50 ? Guard(s.Nozomi().position - s.Hero().position) : Lower(); })) == 0);
    CHECK(rings(Pour(0, {{2, 1}, {8, 1}, {50, 1}}, true)) == 1);                                         // to parry the one whom he strikes is no look at the other
    // What hits both at once is no blow into one of them.
    CHECK(rings(Pour(0, {{2, 0}, {8, 0}, {14, 0}, {14, 1}}, false)) == 0);
    // While they are broken nobody can come, and nothing is counted.
    CHECK(rings(Pour(0, {{12, 0}, {20, 0}, {28, 0}, {36, 0}}, false, 400, [](Yard& s, const Command& does) { if (s.At() == 5) s.Blow(0, 1, 5000); return does; })) == 0);
    // A cross and a sweep are not given up for it: three blows before the cross, and the bell rings for a cut after it.
    const Tick cross = [] { for (const Blade& blade : BladesOf(1, 0, 4)) if (blade.move == kCross) return blade.falls; return 0; }();
    const Rained late = Pour(1, {{cross - 80, 0}, {cross - 76, 0}, {cross - 72, 0}}, false, cross + 200);
    CHECK(rings(late) == 1 && late.bells[0] > cross && std::find(late.blades.begin(), late.blades.end(), cross) != late.blades.end());
    // In the last phase there is nobody left who could come.
    CHECK(rings(Pour(2, {{2, 0}, {8, 0}, {14, 0}, {20, 0}, {26, 0}}, false)) == 0);
    // Boons, traps and fire strike on their own. They are no blows of his.
    Yard s;
    CHECK(Reach(s, 600, [&] { return s.Runs(); }));
    for (int i = 0; i < 300; ++i) { if (i % 10 == 0) s.world.Inflict(s.player, s.ids[0], 1, 0, "afterimage_trap"); s.Step({}); }
    CHECK(s.fills == 0);
}
// The bell is a warning for somebody who listens: with 15 to 25 ticks to react he still has the spear down in time, and that pays, 45 and 60 as with
// every charge. And whoever strikes at one of them without looking round finds the other one behind him.
void FromBehind() {
    // He does not come from where he stood: he goes round to the back first, as far as there is time.
    for (const int phase : {0, 1}) for (const int struck : {0, 1}) {
        Yard s(phase);
        CHECK(Reach(s, 600, [&] { return s.Runs(); }));
        while (s.fills == 0 && s.At() < 300) { if (s.At() == 2 || s.At() == 8 || s.At() == 14) s.Blow(struck); s.Step({}); }
        CHECK(s.fills == 1 && s.State(1 - struck) == "twin_bell" && Angle(s) >= 105);                             // about 80 if he came straight
    }
    int came = 0, braced = 0;
    for (int seed = 1; seed <= (kSlowBuild ? 5 : 40); ++seed) {
        Yard s(seed % 2, static_cast<std::uint64_t>(seed));
        Clerk clerk;
        s.watch = [&](const Court& c) { clerk(c); };
        Soldier bot(Only(Reacts(PairParry())), static_cast<std::uint64_t>(seed));
        std::size_t after = 0;
        for (int i = 0; i < 60 * 40; ++i) {
            // Three quick ones into Saku behind the last blade of a string.
            if (!s.falls.empty() && s.Next() > 0 && s.Blades()[s.Next() - 1].last && s.world.Now() == s.Blades()[s.Next() - 1].falls + 12) after = 3;
            if (after > 0 && i % 4 == 0) { s.Blow(0); --after; }
            s.Step(bot(s));
            s.Heal();
            for (const CombatEvent& e : s.world.Events()) if (e.outcome == HitOutcome::Braced && e.target == s.player) CHECK(MoveNamed(Lasting(), Lasting().braceMove).damage == 45 && MoveNamed(Lasting(), Lasting().braceMove).postureDamage == 60);
        }
        braced += s.braced;
        came += s.fills;
        for (const Swing& swing : clerk.swings) if (swing.move == kFill && swing.falls >= 0) { const int raised = swing.falls - swing.raised; CHECK(raised == Plain(kFill).startup || raised == First(kFill)); }
    }
    std::printf("  whoever listens: %d came, and %d ran into the spear\n", came, braced);
    CHECK(came > 0 && braced <= came && (kSlowBuild || braced * 10 >= came * 8));

    int seen = 0, behind = 0, struck = 0;
    for (int seed = 1; seed <= (kSlowBuild ? 5 : 40); ++seed) {
        Yard s(seed % 2, static_cast<std::uint64_t>(seed));
        Habits habits = Reacts(PairParry());
        habits.greedy = true; habits.hits = 6;                                                           // strikes at Saku only, whenever there is time
        Soldier bot(habits, static_cast<std::uint64_t>(seed));
        std::size_t falls = 0;
        for (int i = 0; i < 60 * 40; ++i) {
            s.Step(bot(s));
            s.Heal();
            if (s.falls.size() > falls && s.falls.back().move == kFill) { ++seen; behind += Angle(s) >= 100; }
            falls = s.falls.size();
            for (const CombatEvent& e : s.world.Events()) struck += e.target == s.player && e.moveId == kFill && e.damage > 0;
        }
    }
    std::printf("  whoever only looks at one: %d came, %d of them more than 100 degrees away from the other one, and %d struck him\n", seen, behind, struck);
    CHECK(seen > 0 && (kSlowBuild || behind * 10 >= seen * 8));
}

// ---- What opens them and what does not ----------------------------------------------------------------------------------------------------------

// One light blow at Saku, `after` ticks after one of his blades has fallen. Returns how it ended.
HitOutcome Strikes(int phase, int blade, Tick after, float* damage = nullptr) {
    Yard s(phase);
    const std::vector<Blade> score = BladesOf(phase, 0, 6);
    CHECK(score[static_cast<std::size_t>(blade)].man == 0);
    const MoveDef& light = MoveNamed(Lasting(), Kit(Rank::Samurai).light);
    CHECK(Reach(s, 600, [&] { return s.Runs(); }));
    const Tick hits = s.From() + score[static_cast<std::size_t>(blade)].falls + after;
    while (s.world.Now() < hits - light.startup - 1) {
        // He stands where he will have to, and nothing hinders him.
        s.world.FindMutable(s.player)->phase = Phase::Idle; s.world.FindMutable(s.player)->hitstop = 0;
        s.Step({});
    }
    s.world.FindMutable(s.player)->phase = Phase::Idle; s.world.FindMutable(s.player)->hitstop = 0;
    s.world.SetTransform(s.player, s.Saku().position + s.Saku().facing * 1.3f, s.Saku().facing * -1.0f);
    HitOutcome out = HitOutcome::Miss;
    for (int i = 0; i < light.startup + light.active + 3; ++i) {
        s.Step(i == 0 ? Cut(s.Saku().position - s.Hero().position, light.id) : Command{});
        for (const CombatEvent& e : s.world.Events()) if (e.attacker == s.player && e.target == s.ids[0] && out == HitOutcome::Miss) { out = e.outcome; if (damage) *damage = e.damage; }
    }
    return out;
}
// His blade is before him while he waits, while he raises it, and soon after every blow in the middle of a string. Behind the last one he is open.
void Opens() {
    // Blade 0 and 2 of the first string are his, 2 is the last one; the next that is his is number 4.
    float open = 0, shut = 0;
    CHECK(Strikes(0, 2, 20, &open) == HitOutcome::Hit && open > 0);
    CHECK(Strikes(0, 2, 35) == HitOutcome::Hit);
    CHECK(Strikes(0, 0, 24, &shut) == HitOutcome::Blocked && shut == 0);
    CHECK(Strikes(0, 0, 70) == HitOutcome::Blocked);                                                     // while the blade is up already
    CHECK(Strikes(0, 2, 70) == HitOutcome::Blocked);
    CHECK(Strikes(2, 0, 24) == HitOutcome::Hit);                                                         // the first empty beat is really empty
    // Behind a last blade that has been parried he takes two blows, behind any other one.
    for (const bool parries : {true, false}) {
        Yard s;
        Habits habits = parries ? PairParry() : NeverParries();
        habits.hits = 9;
        Soldier bot(habits, 1);
        int most = 0, blocked = 0;
        std::array<int, 2> takes{};                                                                      // since his blade fell
        for (int i = 0; i < 60 * 30; ++i) {
            s.Step(bot(s));
            s.Heal();
            for (int man = 0; man < 2; ++man) { s.Body(man).posture = 0; s.minds[static_cast<std::size_t>(man)].sharedPosture = 0; if (s.Man(man).phase == Phase::Startup) takes[static_cast<std::size_t>(man)] = 0; }
            for (const CombatEvent& e : s.world.Events()) {
                const int man = s.ManOf(e.target);
                if (e.attacker != s.player || man < 0 || std::none_of(Lasting().moves.begin(), Lasting().moves.end(), [&](const MoveDef& m) { return m.id == e.moveId; })) continue;
                if (e.damage > 0) { if (s.Man(man).phase == Phase::Recovery) most = std::max(most, ++takes[static_cast<std::size_t>(man)]); }        // thrown back by a spear he lies open in any case
                else blocked += e.outcome == HitOutcome::Blocked;
            }
        }
        std::printf("  %s: %d blows into one of them at the most, %d into the blade\n", parries ? "parried" : "not parried", most, blocked);
        CHECK(most == (parries ? 2 : 1) && blocked > 0);
    }
}
// For how many ticks one of Saku's blades leaves him open once it is through, by what the hero has done about it. `blows`: so many come down on him then, one
// every five ticks; `taken` counts those that have met him before his sword was up again.
enum class How : std::uint8_t { IsStruck, Blocks, Parries, SlipsPast, KeepsAway };
int OpenAfter(int phase, std::size_t number, How how, int blows = 0, int* taken = nullptr) {
    Yard s(phase);
    CHECK(Reach(s, 600, [&] { return s.Runs(); }));
    const Tick falls = s.From() + BladesOf(phase, 0, 2)[number].falls;
    while (s.world.Now() < falls - 1) {
        const Tick left = falls - s.world.Now();
        s.Step(left <= (how == How::Blocks ? 20 : how == How::Parries ? 4 : 0) ? Guard(s.Saku().position - s.Hero().position) : s.Hero().phase == Phase::Guard ? Lower() : Command{});
    }
    if (how == How::SlipsPast) s.world.SetTransform(s.player, s.Saku().position - s.Saku().facing * 1.2f, s.Saku().facing);
    if (how == How::KeepsAway) s.world.SetTransform(s.player, s.Saku().position + s.Saku().facing * 3.4f, s.Saku().facing * -1.0f);
    int open = 0;
    bool met = false;
    for (int i = 0; i < 80; ++i) {
        s.Step(how == How::Blocks || how == How::Parries ? Guard(s.Saku().position - s.Hero().position) : Command{});
        for (const CombatEvent& e : s.world.Events()) met = met || (e.attacker == s.ids[0] && e.target == s.player && e.outcome == (how == How::IsStruck ? HitOutcome::Hit : how == How::Blocks ? HitOutcome::Blocked : HitOutcome::Parried));
        if (s.Saku().phase != Phase::Recovery) { if (i > 0 && s.Saku().phase != Phase::Active) break; continue; }
        if (blows > 0 && open % 5 == 2) { s.Blow(0); --blows; if (taken) ++*taken; }
        ++open;
    }
    CHECK(met == (how != How::SlipsPast && how != How::KeepsAway));
    return open;
}
void Shut() {
    const auto is = [](const char* what, int open, int least, int most) { if (open < least || open > most) std::printf("  %s: open for %d ticks\n", what, open); CHECK(open >= least && open <= most); };
    // Behind the last blade of a string: the whole recovery for whoever has parried it, forty ticks for whoever has met it otherwise, and nothing for whoever was not there.
    is("the last one, parried", OpenAfter(0, 2, How::Parries), 46, 50);                                   // what the parry froze him for counts (Fighter::owed)
    is("the last one, blocked", OpenAfter(0, 2, How::Blocks), 40, 41);
    is("the last one, taken", OpenAfter(0, 2, How::IsStruck), 40, 41);
    is("the last one, slipped past", OpenAfter(0, 2, How::SlipsPast), 40, 41);
    is("the last one, from outside", OpenAfter(0, 2, How::KeepsAway), 0, 0);
    // In the middle of one: six ticks, in which nobody who has met the blade can strike, and nothing where it has met nobody.
    is("in the middle, parried", OpenAfter(0, 0, How::Parries), 6, 7);
    is("in the middle, taken", OpenAfter(0, 0, How::IsStruck), 6, 7);
    is("in the middle, slipped past", OpenAfter(0, 0, How::SlipsPast), 0, 0);
    is("in the middle, from outside", OpenAfter(0, 0, How::KeepsAway), 0, 0);
    // The empty beat is really empty, for whoever stands in it.
    is("the empty beat, taken", OpenAfter(2, 0, How::IsStruck), 30, 40);
    is("the empty beat, slipped past", OpenAfter(2, 0, How::SlipsPast), 30, 40);
    is("the empty beat, from outside", OpenAfter(2, 0, How::KeepsAway), 0, 0);
    // Whoever has parried gets two blows in, everybody else one, however quick he is.
    for (const How how : {How::Parries, How::Blocks, How::IsStruck, How::SlipsPast}) {
        int taken = 0;
        OpenAfter(0, 2, how, 9, &taken);
        CHECK(taken == (how == How::Parries ? 2 : 1));
    }
}
// Behind the cross, the sweep and the run he is open for the whole recovery, whoever strikes at him and as often as he likes.
void Paid() {
    std::map<std::string, Tick> longest;
    for (const int phase : {0, 1}) {
        Yard s(phase);
        CHECK(Reach(s, 600, [&] { return s.Runs(); }));
        for (int i = 0; i < 60 * 60; ++i) {
            if (phase == 0 && s.At() % 200 > 0 && s.At() % 200 < 18 && s.At() % 6 == 0) s.Blow(0);        // calls her
            for (int man = 0; man < 2; ++man) {
                const Fighter& f = s.Man(man);
                if (f.phase != Phase::Recovery || (MoveOf(f)->id != kCross && MoveOf(f)->id != kWater && MoveOf(f)->id != kFill)) continue;
                Tick& most = longest[MoveOf(f)->id];
                most = std::max(most, f.phaseTick + f.owed + 1);
                if (f.phaseTick % 9 == 4) s.Blow(man);
            }
            s.Step({});
            s.Heal();
        }
    }
    CHECK(longest.size() == 3);
    for (const auto& [move, ticks] : longest) { if (ticks != Plain(move).recovery) std::printf("  behind %s: %d ticks\n", move.c_str(), ticks); CHECK(ticks == Plain(move).recovery); }
}
// He cuts at where somebody will be who goes on walking, not at where he was when the blade stopped following him.
void Ahead() {
    int blades = 0, ahead = 0, met = 0;
    for (const float side : {1.0f, -1.0f}) {
        Yard s;
        int seen = -1;
        for (int i = 0; i < 60 * 30; ++i) {
            const Vec2 to = s.Saku().position - s.Hero().position, along = Side(Normalized(to)) * side;
            s.world.FindMutable(s.player)->phase = Phase::Idle; s.world.FindMutable(s.player)->hitstop = 0;
            s.Step(Run(Normalized(along + Normalized(to) * (Length(to) - 1.8f)) * 0.8f));
            const Fighter& f = s.Saku();
            if (f.phase == Phase::Startup && f.phaseTick == f.action.tracking && f.action.swing != seen) {
                seen = f.action.swing;
                ++blades;
                const Vec2 at = Normalized(s.Hero().position - f.position);
                ahead += Dot(f.facing, along) > Dot(at, along) + 0.1f;
            }
            for (const CombatEvent& e : s.world.Events()) met += e.attacker == s.ids[0] && e.target == s.player && e.damage > 0;
        }
    }
    std::printf("  he walks on: %d blades of Saku, %d turned ahead of him, %d met him\n", blades, ahead, met);
    CHECK(blades > 20 && ahead * 10 >= blades * 9 && met * 10 >= blades * 8);
}
// Somebody makes the player's enemies take a third longer over whatever is announced as heavy (boon_jizo_lantern). The two keep their beat, so they raise it
// sooner: the first one of each man is as long as ever, for he does not know yet, and every one after it a third longer. All of them fall when they are due.
void Longer() {
    for (const bool owns : {false, true}) for (const int phase : {0, 1, 2}) {
        Yard s(phase);
        RunState run;
        run.health = 1e6f;
        if (owns) run.boons = {"boon_jizo_lantern"};
        BoonEffects effects(Three().content, run);
        effects.EnterRoom(s.world, s.player);
        Clerk clerk;
        s.watch = [&](const Court& c) { clerk(c); };
        CHECK(Reach(s, 600, [&] { return s.Runs(); }));
        for (int i = 0; i < 60 * 60; ++i) { if (phase == 0 && s.At() > 0 && s.At() % 270 < 18 && s.At() % 6 == 0) s.Blow(1); s.Step({}); s.Heal(); }
        const std::vector<Blade> score = BladesOf(phase, s.From(), 60);
        for (const Fall& fall : s.falls) CHECK(std::any_of(score.begin(), score.end(), [&](const Blade& b) { return b.falls == fall.tick + (fall.move == kFill ? 2 : 0); }));
        std::set<std::string> shown;
        std::set<int> knows;
        int longer = 0, others = 0;
        for (const Swing& swing : clerk.swings) {
            if (swing.falls < 0 || swing.move == kCut || swing.move == kQuick) continue;
            const int plain = shown.insert(swing.move).second ? First(swing.move) : Plain(swing.move).startup, took = swing.falls - swing.raised;
            if (!owns || knows.insert(swing.man).second) { CHECK(took == plain); continue; }
            CHECK(took == plain || took == (plain * 13 + 5) / 10);
            (took > plain ? longer : others)++;
        }
        if (owns) std::printf("  with the lantern, phase %d: %d of %d are announced a third longer\n", phase + 1, longer, longer + others);
        CHECK(!owns || (longer > 0 && longer >= others * (phase == 0 ? 1 : 1000)));                      // she cannot always ring sooner: her own blade comes first
    }
}
// After four blades in a row that nobody has parried the cuts reach 15 centimetres farther, after eight 30, after twelve 45 and no more. They do not cost
// more. One parry, or a run into the spear, and they are as they were; a dodge is no answer. The blades are counted, not the beats: an empty one is none.
void Bolder() {
    for (const int phase : {1, 2}) {
        Yard s(phase);
        int seen = 0;
        s.watch = [&](const Court& c) {
            for (int man = 0; man < 2; ++man) {
                const Fighter& f = c.Man(man);
                if (f.phase != Phase::Active || f.phaseTick != 0 || (MoveOf(f)->id != kCut && MoveOf(f)->id != kQuick)) continue;
                const int grown = std::min((static_cast<int>(c.falls.size()) - 1) / Number("bolder_after"), 3);
                CHECK(std::abs(MoveOf(f)->range - Plain(kCut).range - static_cast<float>(grown) * Tuned(Def().tuning, "bolder_reach", 0)) < 0.001f);
                ++seen;
            }
        };
        for (int i = 0; i < 60 * 25; ++i) s.Step({});
        CHECK(seen > 14 && s.falls.size() > 16);
    }
    for (const int early : {4, 9}) {                                                                     // a dodge in the last moment, and one that is only in time
        Yard s;
        int dodged = 0, perfect = 0, braced = 0;
        float reach = 0;
        const auto cuts = [&] { for (int man = 0; man < 2; ++man) if (const Fighter& f = s.Man(man); f.phase == Phase::Active && MoveOf(f)->id == kCut) reach = MoveOf(f)->range; };
        const auto count = [&] { for (const CombatEvent& e : s.world.Events()) { dodged += e.target == s.player && e.outcome == HitOutcome::Dodged; perfect += e.target == s.player && e.outcome == HitOutcome::PerfectDodge; braced += e.outcome == HitOutcome::Braced; } };
        // He dodges whatever falls: they reach farther all the same.
        while (s.world.Now() < 60 * 14) {
            const Fighter* up = s.Saku().phase == Phase::Startup ? &s.Saku() : s.Nozomi().phase == Phase::Startup ? &s.Nozomi() : nullptr;
            s.Step(up && Eta(s, *up) <= early ? Dodge(Side(Normalized(up->position - s.Hero().position))) : Length(s.Saku().position - s.Hero().position) > 2.2f ? Run(Normalized(s.Saku().position - s.Hero().position)) : Command{});
            cuts(); count();
        }
        std::printf("  dodged %d ticks early: %d in the last moment, %d in time\n", early, perfect, dodged);
        CHECK((early == 4 ? perfect : dodged) >= 3 && std::abs(reach - Plain(kCut).range - 3 * Tuned(Def().tuning, "bolder_reach", 0)) < 0.001f);
        // Now he calls one of them and has the spear down.
        for (int i = 0; i < 3; ++i) { s.Blow(0); s.Step({}); s.Step({}); }
        const auto spear = [&](const Court&) { const Fighter& she = s.Nozomi(); return s.State(1) == "twin_bell" ? Command{CommandKind::Brace, DefenceAim(s.world, s.player, she.position - s.Hero().position, true), {}} : s.Hero().phase == Phase::Brace ? Lower() : Command{}; };
        CHECK(Reach(s, 400, [&] { count(); return braced > 0; }, spear));
        const std::size_t falls = s.falls.size();
        CHECK(Reach(s, 400, [&] { cuts(); return s.falls.size() == falls + 2; }, spear));
        CHECK(s.falls.back().move == kCut && std::abs(reach - Plain(kCut).range) < 0.001f);
    }
    Yard s;
    std::vector<std::pair<int, float>> reaches;                                                          // number of the blade, reach
    std::set<float> costs;
    s.watch = [&](const Court& c) {
        for (int man = 0; man < 2; ++man) {
            const Fighter& f = c.Man(man);
            if (f.phase != Phase::Active || f.phaseTick != 0 || MoveOf(f)->id != kCut) continue;
            reaches.push_back({static_cast<int>(c.falls.size()), MoveOf(f)->range});
            costs.insert(MoveOf(f)->damage);
        }
    };
    const float plain = Plain(kCut).range, more = Tuned(Def().tuning, "bolder_reach", 0);
    const int after = Number("bolder_after");
    CHECK(after == 4 && more > 0);
    for (int i = 0; i < 60 * 25; ++i) s.Step({});
    std::set<int> steps;
    for (const auto& [number, reach] : reaches) { const int grown = std::min((number - 1) / after, 3); steps.insert(grown); CHECK(std::abs(reach - plain - static_cast<float>(grown) * more) < 0.001f); }
    CHECK(steps.size() == 4 && costs == std::set<float>{Plain(kCut).damage});
    // Now he parries one.
    Soldier bot(Only(PairParry()), 1);
    const int before = s.parried[0] + s.parried[1];
    CHECK(Reach(s, 300, [&] { return s.parried[0] + s.parried[1] > before; }, [&](Court& c) { return bot(c); }));
    reaches.clear();
    const std::size_t falls = s.falls.size();
    CHECK(Reach(s, 300, [&] { return s.falls.size() == falls + 2; }));
    CHECK(!reaches.empty() && std::abs(reaches.back().second - plain) < 0.001f);
}
// The blade that falls into the empty beat. It throws whoever is swinging then off his feet, and the next one finds him there. The first pair costs no more
// than any other two; the second and the third time it does. Parried once, or met with empty hands, and it is as light as in the beginning.
void IntoTheBeat() {
    const float harder = Tuned(Def().tuning, "empty_harder", 0), plain = Plain(kCut).damage;
    CHECK(harder > 0);
    // `greedy`: in which of the beats that he fills the hero is in the middle of a swing. Returns what the filling blade and the one after it cost, each time.
    const auto run = [&](const std::vector<int>& what, std::vector<std::array<float, 2>>& cost, std::vector<int>& broken) {
        FighterDef hero = Lasting();
        hero.maxPosture = 100;
        Yard s(2, 1, Def(), hero);
        Soldier careful(Only(PairParry()), 1);
        CHECK(Reach(s, 300, [&] { return s.Runs(); }));
        const std::vector<Blade> score = BladesOf(2, s.From(), 20);
        const MoveDef& heavy = MoveNamed(hero, Kit(Rank::Samurai).heavy);
        std::size_t turn = 0;
        for (std::size_t i = 0; i + 1 < score.size() && turn < what.size(); ++i) {
            if (score[i].first || score[i].last) { while (s.world.Now() < score[i].falls) s.Step(careful(s)); continue; }
            cost.push_back({}); broken.push_back(0);
            while (s.world.Now() < score[i + 1].falls + 2) {
                if (s.Hero().phase != Phase::Broken) s.world.FindMutable(s.player)->posture = 0;         // what throws him down is this one blade, not the sum of all
                const Tick left = score[i].falls - s.world.Now();
                const bool swings = what[turn] == 1 && left <= heavy.startup - 6 && s.Hero().phase == Phase::Idle && left > 0;
                s.Step(what[turn] == 2 ? careful(s) : what[turn] == 1 && left > 0 ? (swings ? Cut({0, 1}, heavy.id) : left > heavy.startup - 6 ? Lower() : Command{}) : s.Hero().phase == Phase::Guard ? Lower() : Command{});
                for (const CombatEvent& e : s.world.Events()) {
                    if (e.attacker != s.ids[0] || e.target != s.player) continue;
                    cost.back()[s.world.Now() > score[i].falls + 5] += e.damage;
                    broken.back() += e.outcome == HitOutcome::PostureBroken;
                }
            }
            ++turn;
        }
    };
    std::vector<std::array<float, 2>> cost;
    std::vector<int> broken;
    run({1, 1, 1, 1, 1}, cost, broken);                                                                  // greedy five times
    CHECK((broken == std::vector<int>{1, 1, 1, 1, 1}));
    for (std::size_t i = 0; i < cost.size(); ++i) { const float times = static_cast<float>(std::min<std::size_t>(i, 3)); CHECK(cost[i][0] == plain + times * harder); }
    for (std::size_t i = 0; i < cost.size(); ++i) CHECK(cost[i][1] == plain + static_cast<float>(std::min<std::size_t>(i, 2)) * harder);
    cost.clear(); broken.clear();
    run({1, 1, 2, 1}, cost, broken);                                                                     // parries the third
    CHECK((broken == std::vector<int>{1, 1, 0, 1}) && cost[1][0] == plain + harder && cost[2][0] == 0 && cost[3][0] == plain);
    cost.clear(); broken.clear();
    run({0, 0, 0}, cost, broken);                                                                        // stands there with empty hands: struck, but not thrown down, and never more
    if (cost[0][0] != plain || cost[1][0] != plain || cost[2][0] != plain) std::printf("  with empty hands: %.0f %.0f %.0f, thrown down %d %d %d\n", static_cast<double>(cost[0][0]), static_cast<double>(cost[1][0]), static_cast<double>(cost[2][0]), broken[0], broken[1], broken[2]);
    CHECK((broken == std::vector<int>{0, 0, 0}) && cost[0][0] == plain && cost[1][0] == plain && cost[2][0] == plain);
}
// The open hand holds for as long as the fork of the catcher, and a dodge tears it off.
void Grasp() {
    for (const bool tears : {true, false}) {
        Yard s(2);
        CHECK(Reach(s, 900, [&] { return s.Hero().phase == Phase::Held; }));
        CHECK(s.falls.back().move == kGrasp && s.falls.back().tick - s.From() == BladesOf(2, 0, 2).back().falls);
        const Tick caught = s.world.Now();
        CHECK(Reach(s, 200, [&] { return s.Hero().phase != Phase::Held; }, [&](const Court&) { return tears ? Dodge({-1, 0}) : Command{}; }));
        const Tick held = s.world.Now() - caught;
        CHECK(tears ? held >= 28 && held <= 36 : held >= 90 && held <= 98);
    }
    // Whoever steps back is not caught, and no guard and no parry helps.
    Yard away(2), guard(2);
    CHECK(!Reach(away, 900, [&] { return away.Hero().phase == Phase::Held; }, [](const Court& s) { return s.State(0) == "saku_reaches" ? Run(Normalized(s.Hero().position - s.Saku().position)) : Command{}; }));
    CHECK(Reach(guard, 900, [&] { return guard.Hero().phase == Phase::Held; }, [](const Court& s) { return Guard(s.Saku().position - s.Hero().position); }));
}

// ---- The two together ------------------------------------------------------------------------------------------------------------------------

// The cross: only the one whose turn it is submits it, the other one does the same as soon as her own last blade is behind her, and it strikes once.
// Parried it gives back 56.
void Cross() {
    for (const bool parries : {false, true}) {
        Yard s(1);
        Soldier bot(Only(PairParry()), 1);
        Clerk clerk;
        std::array<std::vector<bool>, 2> shows;
        int hits = 0, parried = 0, wrong = 0;
        s.watch = [&](const Court& c) { clerk(c); for (int man = 0; man < 2; ++man) shows[static_cast<std::size_t>(man)].push_back(c.State(man) == "twin_both"); };
        while (s.world.Now() < 60 * 60) {
            const float before = s.Saku().posture;
            s.Step(parries ? bot(s) : Command{});
            s.Heal();
            for (const CombatEvent& e : s.world.Events()) {
                if (e.moveId != kCross || e.target != s.player) continue;
                ++hits;
                if (e.outcome != HitOutcome::Parried) continue;
                ++parried;
                const Fighter& his = s.Man(s.ManOf(e.attacker));
                wrong += his.phase != Phase::Broken && std::abs(his.posture - before - 56.0f) > 0.2f;
            }
        }
        int count = 0;
        for (const Swing& swing : clerk.swings) {
            if (swing.move != kCross || swing.falls < 0) continue;
            ++count;
            const auto both = [&](Tick t) { return shows[0][static_cast<std::size_t>(t)] && shows[1][static_cast<std::size_t>(t)]; };
            const bool other = std::none_of(clerk.swings.begin(), clerk.swings.end(), [&](const Swing& o) { return o.man != swing.man && o.raised < swing.falls + 10 && o.raised > swing.raised; });
            CHECK(other);                                                                                // she raises no blade that would do harm
            for (Tick t = swing.falls - 34; t < swing.falls; ++t) CHECK(both(t));
        }
        std::printf("  %d crosses, %d strike him, %d parried, %d with a wrong price\n", count, hits, parried, wrong);
        CHECK(count >= 2 && hits == count && wrong == 0 && (parried > 0) == parries);
    }
}
// On the first tick of the last phase Nozomi goes, and nobody asks for her any more; all blades after it are his.
void SheGoes() {
    Yard s(1);
    CHECK(Reach(s, 900, [&] { return s.falls.size() == 6; }));
    s.Blow(1, s.Body(1).health - Def().fighter.maxHealth * Def().phases[2].healthBelow * 0.97f);
    s.Step({});
    CHECK(s.Stage() == 2 && s.Nozomi().out && s.State(1) == "nozomi_falls" && !s.Saku().out && !s.Down());
    const Vec2 lies = s.Nozomi().position;
    const std::size_t falls = s.falls.size();
    for (int i = 0; i < 60 * 40; ++i) s.Step({});
    CHECK(s.falls.size() > falls + 10 && s.State(1) == "nozomi_falls" && Length(s.Nozomi().position - lies) < 0.8f);
    for (std::size_t i = falls; i < s.falls.size(); ++i) CHECK(s.falls[i].man == 0);
    // When the bar is empty, the fight is over: she does not count.
    s.Blow(0, 10000);
    s.Step({});
    CHECK(s.Down());
}
// While he stands they are where they have to be, all the time: 60 to 100 degrees and two metres between them. While he wanders about they follow, but
// whoever has his blade up cannot walk, and who runs is faster than both and has them behind him. They never stand in each other's way.
void Places() {
    struct Row { const char* what; float pace; double inside, near; };
    for (const Row& row : {Row{"stands", 0.0f, 100, 0}, Row{"walks slowly about", 0.3f, 85, 1}, Row{"walks fast about", 0.6f, 55, 2}, Row{"runs about", 1.0f, 30, 3}}) {
        int steps = 0, wide = 0, narrow = 0, close = 0;
        float least = 100;
        for (int seed = 1; seed <= (kSlowBuild ? 1 : 6); ++seed) for (const int phase : {0, 1}) {
            Yard s(phase, static_cast<std::uint64_t>(seed));
            Rng dice(static_cast<std::uint64_t>(seed) * 31);
            Vec2 way{1, 0};
            CHECK(Reach(s, 600, [&] { return s.Runs(); }));
            for (int i = 0; i < 60 * 60; ++i) {
                if (i % 45 == 0) { const double turn = static_cast<double>(dice.Unit()) * 6.2831853; way = {static_cast<float>(std::cos(turn)), static_cast<float>(std::sin(turn))}; }
                if (Length(s.Hero().position) > 7) way = Normalized(s.Hero().position) * -1.0f;
                s.world.FindMutable(s.player)->phase = Phase::Idle;                                      // whatever has struck him
                s.Step(row.pace > 0 ? Run(way * row.pace) : Command{});
                if (i < 120) continue;
                ++steps;
                const float angle = Angle(s), gap = Length(s.Saku().position - s.Nozomi().position);
                wide += angle > 100.5f; narrow += angle < 59.5f; close += gap < 1.99f; least = std::min(least, gap);
            }
        }
        const auto share = [&](int n) { return 100.0 * n / steps; };
        std::printf("  he %-20s wider than 100 degrees %4.1f%%, narrower than 60 %4.1f%%, nearer than 2 m %4.1f%%, nearest %.2f m\n", row.what, share(wide), share(narrow), share(close), static_cast<double>(least));
        CHECK(100.0 - share(wide) - share(narrow) >= row.inside && share(close) <= row.near && least > 1.2f);
    }
}

// ---- Seen and heard ------------------------------------------------------------------------------------------------------------------------------

// The states, tick by tick, against ARCHITECTURE.md 12.1.
void States() {
    // The first two phases: whoever strikes next leads as soon as his blade is up, and rests as soon as it has fallen; in the second he says his half then.
    for (const int phase : {0, 1}) {
        Yard s(phase);
        std::array<std::vector<std::pair<Tick, std::string>>, 2> changes;
        std::array<std::string, 2> was;
        CHECK(Reach(s, 600, [&] { return s.Runs(); }));
        while (s.At() < 1400) {
            s.Step({});
            for (std::size_t man = 0; man < 2; ++man) if (s.State(static_cast<int>(man)) != was[man]) { was[man] = s.State(static_cast<int>(man)); changes[man].push_back({s.At(), was[man]}); }
        }
        const auto on = [&](int man, Tick at) { std::string state; for (const auto& [tick, name] : changes[static_cast<std::size_t>(man)]) if (tick <= at) state = name; return state; };
        std::set<std::string> shown;
        const std::vector<Blade> score = BladesOf(phase, 0, 12);
        for (std::size_t i = 0; i < score.size() && score[i].falls < 1300; ++i) {
            const Blade& b = score[i];
            const int startup = b.string == 0 || !shown.count(b.move) ? First(b.move) : Plain(b.move).startup;
            if (b.last) shown.insert(b.move);
            const std::string up = b.move == kCross ? "twin_both" : b.move == kWater ? "twin_low" : "twin_lead";
            CHECK(on(b.man, b.falls - startup) == up && on(b.man, b.falls - 1) == up);
            CHECK(on(b.man, b.falls - startup - 1) != up);
            const auto place = [&] { int n = 0; for (std::size_t j = i; j-- > 0 && score[j].string == b.string && !score[j].last;) ++n; return n; }();
            if (b.move == kCut) CHECK(on(b.man, b.falls) == (phase == 0 ? "twin_rest" : place % 2 == 0 ? "twin_call" : "twin_answer"));
            CHECK(on(1 - b.man, b.falls) != "twin_lead" || (i + 1 < score.size() && score[i + 1].falls - b.falls <= Plain(kCut).startup + 10));
        }
    }
    // Alone: the beat is empty for 26 ticks, then the sleeve lights up, 64 before the blade falls. Where he fills it, it does so for each of the two, and
    // between them it is dark for one tick.
    Yard s(2);
    std::vector<std::pair<Tick, std::string>> changes;
    CHECK(Reach(s, 300, [&] { return s.Runs(); }));
    std::string was = s.State(0);
    while (s.At() < 1100) { s.Step({}); if (s.State(0) != was) { was = s.State(0); changes.push_back({s.At(), was}); } }
    const std::vector<std::pair<Tick, std::string>> wanted{
        {0, "saku_empty"}, {26, "twin_lead"}, {90, "saku_empty"}, {116, "twin_lead"},
        {180, "saku_empty"}, {180 + 90 - First(kGrasp), "saku_reaches"}, {275, "saku_empty"}, {296, "twin_lead"},
        {360, "saku_empty"}, {375, "twin_lead"}, {415, ""}, {416, "twin_lead"}, {450, "saku_empty"}, {476, "twin_lead"},
        {540, "saku_empty"}, {555, "twin_lead"}, {595, ""}, {596, "twin_lead"}, {630, "saku_empty"}, {656, "twin_lead"}};
    std::size_t i = 0;
    while (i < changes.size() && changes[i].first < 0) ++i;
    for (const auto& [tick, state] : wanted) {
        const Tick late = tick == 275 ? 8 : 0;                                                           // the hand has caught him, and the hit freezes it
        const std::pair<Tick, std::string> got = i < changes.size() ? changes[i] : std::pair<Tick, std::string>{0, "nothing"};
        const bool right = got.first >= tick && got.first <= tick + late && got.second == state;
        if (!right) std::printf("  wanted %s at %d, got %s at %d\n", state.c_str(), tick, got.second.c_str(), got.first);
        CHECK(right);
        ++i;
    }
}
// Every state has a row in the table of sounds, all of them come up, and there is no other one.
void Sounds() {
    std::ifstream in(std::string(HATA_DATA_DIR) + "/../../SourceAudio/audio_events.json", std::ios::binary);
    CHECK(in.good());
    std::ostringstream text; text << in.rdbuf();
    const JsonValue events = Parse(text.str());
    const JsonValue* states = events.Find("mechanicState");
    CHECK(states != nullptr);
    std::set<std::string> heard;
    for (const Habits& habits : {PairParry(), NeverParries(), FirstTime(), NoMechanic()}) { const Tally t = Fight(As(habits), 1, 12); heard.insert(t.heard.begin(), t.heard.end()); }
    heard.erase("");
    for (const std::string& state : heard) std::printf("  heard: %s\n", state.c_str());
    CHECK((heard == std::set<std::string>{"twin_lead", "twin_rest", "twin_call", "twin_answer", "twin_both", "twin_low", "twin_bell", "saku_empty", "saku_reaches", "nozomi_falls"}));
    for (const std::string& state : heard) if (state != "nozomi_falls" && !states->Find(state)) { std::printf("  no row for %s\n", state.c_str()); CHECK(false); }
}

// ---- Whole fights under the eyes of a watchman --------------------------------------------------------------------------------------------------

struct Watchman {
    int blades = 0, unseen = 0, two = 0, moved = 0, torn = 0, unled = 0;
    int far = 0, narrow = 0, close = 0, steps = 0;
    std::array<int, 2> raised{};
    std::array<std::string, 2> up;
    Tick from = -1;
    int phase = -1;
    void operator()(const Court& s) {
        int active = 0;
        for (int man = 0; man < 2; ++man) {
            const Fighter& f = s.Man(man);
            const std::size_t m = static_cast<std::size_t>(man);
            if (f.phase == Phase::Startup) { if (up[m] != MoveOf(f)->id + std::to_string(f.action.swing)) { up[m] = MoveOf(f)->id + std::to_string(f.action.swing); raised[m] = 0; } ++raised[m]; }
            if (f.phase != Phase::Active) continue;
            ++active;
            if (f.phaseTick != 0 || s.falls.empty() || s.falls.back().tick != s.world.Now()) continue;
            // This blade has been up, for everybody to see, for as long as the table says. What a hit has frozen of it does not count against him.
            ++blades;
            unseen += raised[m] < Plain(MoveOf(f)->id).startup;
            unled += s.State(man).empty() && MoveOf(f)->id != kCut;
        }
        two += active > 1;                                                                               // one hand between the two of them
        if (s.Runs()) { if (phase == s.Stage() && from != s.minds[0].beat.from) ++moved; phase = s.Stage(); from = s.minds[0].beat.from; CHECK(s.Gone(1) || s.minds[1].beat.from == from); }
        if (!s.Gone(1) && (s.Saku().health != s.Nozomi().health || s.Saku().posture != s.Nozomi().posture)) ++torn;
        if (s.Gone(1) || !s.Runs() || s.State(0) == "twin_bell" || s.State(1) == "twin_bell") return;
        ++steps;
        far += Angle(s) > 110; narrow += Angle(s) < 50; close += Length(s.Saku().position - s.Nozomi().position) < 1.8f;
    }
};
void Watched(int job) {
    const std::vector<std::pair<const char*, std::function<Command(Court&)>>> tricks{{"mash", OnlyMash}, {"parry", OnlyParry}};
    Watchman all;
    const int each = kSlowBuild ? 2 : 10;
    for (int seed = job * each + 1; seed <= job * each + each; ++seed) for (std::size_t who = 0; who < 8; ++who) {
        const std::array<Habits, 6> people{PairParry(), Reacts(PairParry()), NoMechanic(), FirstTime(), IntoTheEmpty(PairParry()), StepsBack()};
        Kitted kit = Prepared(static_cast<std::uint64_t>(seed));
        Court s(static_cast<std::uint64_t>(seed), kit.hero);
        BoonEffects effects(Three().content, kit.run);
        effects.EnterRoom(s.world, s.player);
        Watchman w;
        s.watch = [&](const Court& c) { w(c); };
        Soldier bot(who < people.size() ? people[who] : PairParry(), static_cast<std::uint64_t>(seed));
        for (int i = 0; i < 60 * 150 && !s.Down() && s.Hero().phase != Phase::Dead; ++i) s.Step(who < people.size() ? bot(s) : tricks[who - people.size()].second(s));
        CHECK(w.blades > 0 && w.unseen == 0 && w.two == 0 && w.moved == 0 && w.unled == 0);
        all.blades += w.blades; all.steps += w.steps; all.far += w.far; all.narrow += w.narrow; all.close += w.close; all.torn += w.torn;
    }
    const auto share = [&](int n) { return 100.0 * n / std::max(all.steps, 1); };
    std::printf("  %d blades watched. Wider than 110 degrees %.1f%%, narrower than 50 %.1f%%, nearer than 1.8 m %.1f%%\n", all.blades, share(all.far), share(all.narrow), share(all.close));
    CHECK(share(all.far) <= 10 && share(all.narrow) <= 10 && share(all.close) <= 5);
}

std::uint64_t Trace(std::uint64_t seed, const Habits& habits) {
    Kitted kit = Prepared(seed);
    Court s(seed, kit.hero);
    BoonEffects effects(Three().content, kit.run);
    effects.EnterRoom(s.world, s.player);
    Soldier bot(habits, seed);
    Hash hash;
    for (int i = 0; i < 60 * 60 && !s.Down() && s.Hero().phase != Phase::Dead; ++i) {
        s.Step(bot(s));
        for (const Fighter& f : s.world.Fighters()) { hash.Add(f.position); hash.Add(f.facing); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina); hash.Add(static_cast<std::int32_t>(f.phase)); }
        for (const BrainMemory& mind : s.minds) hash.Add(mind.mechanicState);
    }
    return hash.value;
}
void Same() {
    std::set<std::uint64_t> different;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const Habits& habits : {PairParry(), FirstTime()}) {
        const std::uint64_t one = Trace(seed, habits);
        CHECK(one == Trace(seed, habits));
        different.insert(one);
    }
    CHECK(different.size() == 16);
}

// ---- Whole fights: DESIGN.md 4.5 -------------------------------------------------------------------------------------------------------------

constexpr int kFights = kSlowBuild ? 10 : 200;
constexpr float kPaper = 18 + 14 + 19;                          // seconds, DESIGN.md 4.2
const Tally& Answer() { static const Tally t = Fight(As(PairParry()), 1, kFights); return t; }

void WholeAnswer() {
    const Tally& t = Answer();
    Show("the answer: PairParry", t);
    if (kSlowBuild) return;
    CHECK(t.Rate() >= 0.8f && t.endless == 0);
    CHECK(t.Won() >= kPaper * 0.7f && t.Won() <= kPaper * 1.3f);
    CHECK(t.breaks >= t.fights * 3 && t.parries >= t.fights * 20);                                       // it wins by their rules and not beside them
}
void PhaseAnswer(int phase, bool boons) {
    const Tally t = Fight(As(PairParry()), 1, kFights, {phase, boons});
    Show("  phase " + std::to_string(phase + 1) + (boons ? "" : ", without a boon"), t);
    if (!kSlowBuild) CHECK(t.Rate() >= (boons ? 0.9f : 0.8f) && (!boons || t.Lost() < 35));              // no phase asks for a boon
}
void Reacting() {
    const Tally t = Fight(As(Reacts(PairParry())), 1, kFights);
    Show("  the same with 15-25 ticks to react", t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.8f);
}
// Whoever never parries gets through as well. This one dodges all and has the spear down for every bell, which is an answer too: he takes half as long again
// at least. Whoever does neither needs twice as long, see Without.
void Never() {
    const Tally t = Fight(As(NeverParries()), 1, kFights), &answer = Answer();
    Show(NeverParries().name, t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.8f && t.Won() >= 1.4f * answer.Won() && t.Won() <= 2.8f * answer.Won());
}
void OneTrick(const char* name, Command (*bot)(Court&)) {
    const Tally t = Fight(Later(bot), 1, kFights);
    Show(std::string("only ") + name, t);
    CHECK(kSlowBuild || t.wins * 20 <= t.fights);
}
// Only parries, in whatever rhythm he taps.
void Taps(int gap) {
    const Tally t = Fight([gap](std::uint64_t seed) {
        return [gap, down = 0, waits = static_cast<int>(seed * 7 % 61)](Court& s) mutable -> Command {
            if (waits-- > 0) return {};
            if (Command c; Opening(s, c)) return c;
            const Fighter& me = s.Hero();
            if (me.phase == Phase::Guard && me.phaseTick >= me.parryTicks - 1) { down = gap; return Lower(); }
            if (down > 0) { --down; return {}; }
            return Guard(DefenceAim(s.world, s.player, ToNearest(s), false));
        };
    }, 1, kFights);
    Show("only parry, " + std::to_string(gap) + " ticks between two", t);
    CHECK(kSlowBuild || t.wins * 20 <= t.fights);
}
// Not far from either bound, and two hundred fights deceive: single ranges of a thousand seeds lie up to three in a hundred beside the mean of six thousand.
void FirstMeeting() {
    const Tally t = Fight(As(FirstTime()), 1, kSlowBuild ? 20 : 1600);
    Show("the first meeting", t);
    ShowWhy(t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.25f && t.Rate() <= 0.4f);
}
void Without() {
    const Tally t = Fight(As(NoMechanic()), 1, kSlowBuild ? kFights : 800), &answer = Answer();         // 12 in 100 with the samurai's boons: near the lower bound
    Show(NoMechanic().name, t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.1f && t.Rate() <= 0.4f && t.Won() >= 1.7f * answer.Won());
}
// Whoever does neither may get through, but it takes him longer: not with his feet, just outside the reach of the blades and with his own cut under way
// before they fall, not past the last blade, not behind his guard, and not with a heavy cut either. More than two in five only in half as long again.
constexpr Walks kWalks[] = {
    {"walks out, cuts hard", Walks::Tool::Heavy, 18, With::Step, true, 0.15f, 0.0f}, {"walks out, cuts hard, unsure eye", Walks::Tool::Heavy, 18, With::Step, true, 0.2f, 0.1f},
    {"walks out, thrusts", Walks::Tool::Thrust, 6, With::Step, true, 0.15f, 0.0f}, {"walks out, thrusts, slower", Walks::Tool::Thrust, 6, With::Step, true, 0.2f, 0.1f, 20.0f},
    {"past the last one, cuts hard", Walks::Tool::Heavy, 18, With::Dodge, false, 0.2f, 0.1f}, {"past the last one, thrusts", Walks::Tool::Thrust, 6, With::Dodge, true, 0.4f, 0.0f},
    {"guards the last one, cuts hard", Walks::Tool::Heavy, 18, With::Guard, false, 0.2f, 0.0f}, {"guards the last one, thrusts", Walks::Tool::Thrust, 14, With::Guard, true, 0.4f, 0.0f}};
void Avoiding(std::size_t which) {
    const Tally t = Fight(As(kWalks[which]), 1, kFights), &answer = Answer();
    Show(kWalks[which].name, t);
    if (!kSlowBuild) CHECK(t.wins * 20 <= t.fights || t.Won() >= (t.wins * 5 <= t.fights * 2 ? 1.4f : 1.5f) * answer.Won());
}
// Holds his guard against everything, the bell as well, and strikes behind the last blade. What a cut costs him who only blocks it (blockScale) stops him: one
// in nine at most gets through, with the boons of the whole way, in more than twice the time of the answer, and without a boon nobody. When he puts his guard up decides over two or
// three in a hundred, so it is asked at three moments. All of them parry as well, a dozen times in a fight, whenever they have seen a blade so late that it falls into the
// parry window; whoever puts his guard up less than eighteen ticks before parries often, and is somebody else.
void BehindTheGuard(int shields) {
    Habits habits = Reacts(PairParry());
    habits.name = "blocks all, strikes behind the last";
    habits.answer = With::Guard;
    habits.shields = shields;
    const Tally t = Fight(As(habits), 1, kSlowBuild ? kFights : 800), &answer = Answer();
    Show(std::string(habits.name) + ", " + std::to_string(shields) + " ticks before", t);
    const float fights = static_cast<float>(t.fights);
    if (!kSlowBuild) CHECK(static_cast<float>(t.wins) <= 0.12f * fights + 2 * std::sqrt(0.12f * 0.88f * fights) && (t.wins == 0 || t.Won() >= 1.7f * answer.Won()));       // 12 in 100, and two standard errors
}
// Whoever takes the empty beat for his and strikes, until the blade that falls into it has struck him so often. To be caught once decides nothing, twice may cost him the fight, and
// three times does: that is what `empty_harder` is for. FirstTime() and the people of Career3.h never pay it: they keep their hands still in that beat as soon as the last phase has
// cost them a blow, so nothing that they do says whether it is too much.
void FindingOut() {
    const Tally once = Fight(As(FindsOut(Reacts(PairParry()), 1)), 1, kFights), twice = Fight(As(FindsOut(Reacts(PairParry()), 2)), 1, kFights), thrice = Fight(As(FindsOut(Reacts(PairParry()), 3)), 1, kFights);
    Show("finds out about the beat, struck once", once); Show("  struck twice", twice); Show("  struck three times", thrice);
    if (!kSlowBuild) CHECK(once.Rate() >= 0.9f && twice.Rate() >= 0.45f && thrice.Rate() <= 0.35f);
}
void Ignored(const Habits& habits) {
    const Tally t = Fight(As(IntoTheEmpty(habits)), 1, kFights);
    Show(std::string(IntoTheEmpty(habits).name) + ", " + habits.eyes.name, t);
    CHECK(kSlowBuild || (t.wins * 10 <= t.fights && t.endless == 0));
}
// No boon beats the empty beat in his place, whatever else he has found on his way: all of them one by one, and those that strike on their own two by two.
// The best of them may help one in four, all together one in ten. A boon that comes to the game later is asked as well.
void AddWithNeeds(const std::string& id, std::vector<std::string>& all) {
    if (std::find(all.begin(), all.end(), id) != all.end()) return;
    for (const std::string& need : Boon(Three().content, id).requires_) AddWithNeeds(need, all);
    all.push_back(id);
}
void WithBoons(const std::vector<std::vector<std::string>>& bags, int fights) {
    int wins = 0, most = 0;
    std::string best;
    std::set<std::vector<std::string>> asked;
    for (const std::vector<std::string>& bag : bags) {
        Trial trial;
        for (const std::string& id : bag) AddWithNeeds(id, trial.extra);
        std::vector<std::string> sorted = trial.extra;
        std::sort(sorted.begin(), sorted.end());
        if (!asked.insert(sorted).second) continue;                                                      // the same in another order
        const Tally t = Fight(As(IntoTheEmpty(Reacts(PairParry()))), 5001, 5000 + fights, trial);
        wins += t.wins;
        if (t.wins < most) continue;
        most = t.wins;
        best.clear();
        for (const std::string& id : trial.extra) best += " " + id.substr(5);
    }
    const int all = fights * static_cast<int>(asked.size());
    std::printf("  into the empty beat with %zu bags of boons: %d of %d won; the best,%s, %d of %d\n", asked.size(), wins, all, best.c_str(), most, fights);
    CHECK(!asked.empty() && (kSlowBuild || (wins * 10 <= all && most * 4 <= fights)));
}
void EveryBoon() {
    std::vector<std::vector<std::string>> bags;
    for (const BoonDef& boon : Three().content.boons) bags.push_back({boon.id});
    WithBoons(bags, kSlowBuild ? 1 : 60);
}
// The trap, the shock after a brace, the fire and the shared wound: those four strike without him. DESIGN.md 4.5 names them, and the image with its trap.
// With them the four that help him most of those that came with chapter 3: the stake that takes a break away, and the short window that pays more.
void Pairs() {
    const std::vector<std::string> alone{"boon_shadow_stitch", "boon_brace_shock", "boon_corpse_fire", "boon_shared_wound"};
    std::vector<std::vector<std::string>> bags{{"boon_afterimage", "boon_shadow_stitch"}};
    for (std::size_t i = 0; i < alone.size(); ++i) for (std::size_t k = i + 1; k < alone.size(); ++k) bags.push_back({alone[i], alone[k]});
    bags.insert(bags.end(), {{"boon_shared_wound", "boon_unplaned_stake"}, {"boon_split_guard", "boon_unplaned_stake"}, {"boon_rooted", "boon_moon_debt"}, {"boon_shared_wound", "boon_moon_debt"}});
    WithBoons(bags, kSlowBuild ? 1 : 200);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    std::vector<std::function<void()>> jobs{
        [] { Beat(0); }, [] { Beat(1); }, [] { Beat(2); }, Begins, FirstBlade, [] { Disturbed(0); }, [] { Disturbed(1); }, OneIsGone, InTurn, Alone, Breath, Fill, FromBehind, Opens, Shut, Paid, Ahead, Longer, Bolder, IntoTheBeat, Grasp, Cross, SheGoes,
        Places, States, Sounds, [] { Watched(0); }, [] { Watched(1); }, [] { Watched(2); }, [] { Watched(3); }, Same,
        WholeAnswer, [] { for (int p = 0; p < 3; ++p) { PhaseAnswer(p, true); PhaseAnswer(p, false); } }, Reacting, Never,
        [] { OneTrick("dodge", OnlyDodge); OneTrick("guard", OnlyGuard); }, [] { OneTrick("back away", OnlyBack); OneTrick("strike", OnlyMash); }, [] { OneTrick("strike hard", OnlyHeavy); OneTrick("thrust", OnlyThrust); OneTrick("brace", OnlyBrace); },
        [] { OneTrick("parry", OnlyParry); }, [] { Taps(12); Taps(14); }, [] { Taps(18); Taps(24); Taps(32); }, Without, [] { Ignored(PairParry()); }, [] { Ignored(Reacts(PairParry())); }, FirstMeeting, EveryBoon, Pairs,
        [] { Avoiding(0); Avoiding(1); }, [] { Avoiding(2); Avoiding(3); }, [] { Avoiding(4); Avoiding(5); }, [] { Avoiding(6); Avoiding(7); }, [] { BehindTheGuard(18); }, [] { BehindTheGuard(20); }, [] { BehindTheGuard(24); }, FindingOut};
    for (int job = 0; job < static_cast<int>(jobs.size()); ++job) if (shard.Owns(job)) jobs[static_cast<std::size_t>(job)]();
    return Report("boss_twins");
}
