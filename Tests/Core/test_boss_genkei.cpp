// 严景 and his five questions: the spear on the ground, three blows with one key, his black banner, order against order, and four questions with nothing in his hands but a sword; and
// whole fights. DESIGN.md 4.4 and 4.5. The rules on which his brain stands are in test_ch5_ground, the way through the chapter to him in test_ch5_walk.
// The fights at the end prove that his rules can be answered and cannot be got round. They say nothing about how the fight feels.
// Shards: 107
#include "BotsGenkei.h"
#include "Hash.h"
#include <tuple>
using namespace genkei;

namespace {

// The build with the sanitizers looks for errors of memory in fewer fights and proves no rate; the other one does.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_GENKEI_SLOW 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define HATA_GENKEI_SLOW 1
#endif
#if defined(HATA_GENKEI_SLOW)
constexpr bool kSlowBuild = true;
#else
constexpr bool kSlowBuild = false;
#endif

// ---- Tools ----------------------------------------------------------------------------------------------------------------------------

const std::string kKatana = "move_player_katana_1", kHeavy = "move_player_katana_heavy", kThrust = "move_player_katana_thrust";
const std::string kVolley = "move_genkei_volley", kRush = "move_genkei_rush", kShields = "move_genkei_guard", kRun = "move_genkei_charge", kCutOne = "move_genkei_cut_1";

// A hero who outlives any test: neither health nor breath nor posture ever runs out.
const FighterDef& Lasting() { static const FighterDef hero = [] { FighterDef h = Hero(1e6f); h.maxPosture = h.maxStamina = 1e6f; return h; }(); return hero; }
struct Swing { std::string move; Tick began = 0, over = 0; int startup = 0, recovered = 0; std::string state = {}; };       // recovered: ticks of its recovery
struct Sign { std::string state; Tick from = 0; };
struct Hall : Tower {
    std::vector<Swing> swings;
    std::vector<Sign> signs;
    bool heals = true;                                                              // whatever he loses, he stays in this part
    explicit Hall(int part = 0, std::uint64_t seed = 1, const BossDef& def = Def(), bool marks = true, const FighterDef& hero = Lasting()) : Tower(seed, hero, def, marks, 5) { if (part > 0) Set(part, 0.98f); }
    Fighter& Me() { return *world.FindMutable(player); }
    Fighter& Body() { return *world.FindMutable(bossId); }
    const std::string& State() const { return boss.mechanicState; }
    Tick Now() const { return world.Now(); }
    void Put(FighterId id, Vec2 at, Vec2 looksAt) { world.SetTransform(id, at, Normalized(looksAt - at)); }
    float Lasted() const { return Lasting().maxHealth - Hero().health; }                                  // what the hero has lost
    bool InCircle(Vec2 at) const { const FieldState* pole = Pole(); return pole && Length(at - pole->at) <= pole->circle; }
    Fighter& Man(std::size_t i) { return *world.FindMutable(attendants.at(i)); }
    void Floor(FighterId id) { world.Inflict(player, id, 5000, 0, kKatana); }                              // he falls
    void Go(const Command& hero = {}) {
        Step(hero);
        if (heals) Body().health = std::max(Body().health, bossDef.fighter.maxHealth * bossDef.phases[static_cast<std::size_t>(boss.bossPhase)].healthBelow * 0.98f);
        const Fighter& lord = Lord();
        if (signs.empty() || signs.back().state != state) signs.push_back({state, Now()});
        if (const MoveDef* move = MoveOf(lord); move && Attacking(lord) && at_ != lord.action.swing) { at_ = lord.action.swing; swings.push_back({move->id, Now(), 0, lord.action.startup, 0, state}); }
        if (!swings.empty() && swings.back().over == 0 && at_ == lord.action.swing) {
            if (lord.phase == Phase::Recovery) swings.back().recovered += lord.hitstop == 0;
            else if (lord.phase != Phase::Startup && lord.phase != Phase::Active) swings.back().over = Now();
        }
    }
    void Wait(int ticks, const Command& hero = {}) { for (int i = 0; i < ticks; ++i) Go(hero); }
    int Swung(std::string_view move) const { return static_cast<int>(std::count_if(swings.begin(), swings.end(), [&](const Swing& one) { return one.move == move; })); }
private:
    int at_ = -1;
};
using Way = std::function<Command(Hall&)>;
Command Still(Hall&) { return {}; }
Vec2 Within(Vec2 at, float margin) { return Length(at) > kWall - margin ? Normalized(at) * (kWall - margin) : at; }          // of the walls
// Runs until it holds after a step; false when that takes longer than `limit`.
template <class Until> bool Reach(Hall& s, int limit, const Until& until, const Way& hero = Still) { for (int i = 0; i < limit; ++i) { s.Go(hero(s)); if (until()) return true; } return false; }
const MoveDef& His(const std::string& id) { return MoveNamed(Def().fighter, id); }
Vec2 ToLord(const Hall& s) { return s.Lord().position - s.Hero().position; }
bool Gave(const Hall& s, FighterId by, FighterId to, HitOutcome outcome, std::string_view move = {}) {
    return std::any_of(s.world.Events().begin(), s.world.Events().end(), [&](const CombatEvent& e) { return e.attacker == by && e.target == to && e.outcome == outcome && (move.empty() || e.moveId == move); });
}
// So far before him, wherever he looks and goes: the hero is carried along.
Way Before(float metres) { return [metres](Hall& s) { s.Put(s.player, Within(s.Lord().position + s.Lord().facing * metres, 0.6f), s.Lord().position); return Command{}; }; }

// What the parts four and three count in his memory: orders that are owed, plantings that nobody has answered. The only place at which these tests look into his head (kGenkeiGrown, kGenkeiRight).
int Owed(const Hall& s) { return s.boss.count / 8192 % 8; }
void Owe(Hall& s, int orders) { s.boss.count += (orders - Owed(s)) * 8192; }
int Right(const Hall& s) { return s.boss.count / 524288 % 8; }

// The numbers of DESIGN.md 4.4, once more: the tests below measure him against his data, and this one the data against the document.
void Numbers() {
    const std::map<std::string, float> values{{"learn_ticks", 600}, {"worn_share", 0.8f}, {"volley_share", 0.6f}, {"watch_turn", 900}, {"brace_turn", 120}, {"open_brace", 30}, {"open_thrust", 60}, {"open_charge", 90}, {"read_window", 120}, {"read_posture", 35},
        {"circle", 5}, {"circle_step", 1}, {"circle_regen", 28}, {"circle_posture", 0.15f}, {"pole_hits", 3}, {"pole_ticks", 90}, {"rise_after", 900}, {"rise_share", 0.4f}, {"rise_step", 0.2f}, {"stands_ticks", 300},
        {"plants_again", 240}, {"lure_ticks", 90}, {"beaten_ticks", 120}, {"slow_ticks", 51}, {"listens_ticks", 60}, {"order_rise", 540}, {"hides", 2}, {"comes_himself", 2}, {"question_every", 60}, {"answered_ticks", 150}, {"last_recovery", 54}, {"asks_ticks", 300}};
    CHECK(values.size() == Def().tuning.size());
    for (const auto& [name, value] : values) if (Number(name.c_str()) != value) { std::printf("  %s is %.2f\n", name.c_str(), static_cast<double>(Number(name.c_str()))); CHECK(false); }
    const std::map<std::string, std::array<float, 3>> costs{{"move_genkei_thrust_1", {34, 7, 18}}, {"move_genkei_thrust_2", {24, 7, 18}}, {"move_genkei_thrust_3", {30, 7, 18}}, {kRun, {46, 22, 45}}, {"move_genkei_answer", {22, 14, 24}},
        {kCutOne, {36, 7, 20}}, {"move_genkei_cut_2", {28, 7, 20}}, {"move_genkei_cut_3", {26, 7, 20}}, {"move_genkei_cut_4", {30, 7, 20}}, {kVolley, {90, 26, 34}}, {kRush, {90, 0, 0}}, {kShields, {90, 0, 0}},
        {"move_genkei_five_cut", {40, 11, 20}}, {"move_genkei_five_fall", {40, 17, 46}}, {"move_genkei_five_sweep", {40, 14, 30}}, {"move_genkei_five_seize", {40, 18, 20}}};
    for (const auto& [id, cost] : costs) CHECK(static_cast<float>(His(id).startup) == cost[0] && His(id).damage == cost[1] && His(id).postureDamage == cost[2]);
    CHECK(Def().fighter.maxHealth == 960 && Def().fighter.maxPosture == 420 && Def().fighter.counter.health == 6 && Def().fighter.counter.posture == 30);
    for (std::size_t i = 0; i < kParts; ++i) CHECK(std::fabs(Def().phases[i].healthBelow - (1.0f - 0.2f * static_cast<float>(i))) < 0.001f);
    // Nobody has to see what nobody can see: each blow of a string shows itself for longer than a human eye needs, which is 25 ticks in every one of these programs.
    for (const MoveDef& move : Def().fighter.moves) if (move.damage > 0 && move.id != "move_genkei_answer") CHECK(move.startup >= 24);
}

// ---- The first part: the spear on the ground --------------------------------------------------------------------------------------------

// He braces, takes it up and is open for thirty ticks, and strikes three times; behind the third he is open for sixty, and then he braces again. He says so each time. For six hundred ticks
// there is nothing else, and what is shown for the first time comes a quarter slower.
void HisStance() {
    int rounds = 0, breaths = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Hall s(0, seed);
        const Way near = [](Hall& g) { return Length(ToLord(g)) > 2.6f ? Run(ToLord(g)) : Command{}; };
        for (int i = 0; i < 1500; ++i) { s.Go(near(s)); CHECK(s.Lord().def.turnDegreesPerSecond == (s.State() == "genkei_brace" ? Number("brace_turn") : Def().fighter.turnDegreesPerSecond)); }          // slow only as long as he braces
        for (std::size_t i = 0; i + 1 < s.signs.size(); ++i) {
            const Tick lasted = s.signs[i + 1].from - s.signs[i].from;
            if (s.signs[i].state == "genkei_brace") { CHECK(std::abs(lasted - His("move_genkei_brace").startup - His("move_genkei_brace").active) <= 2 && s.signs[i + 1].state == "genkei_open"); ++rounds; }
            if (s.signs[i].state.empty() && i > 0 && s.signs[i - 1].state == "genkei_open" && s.signs[i + 1].state == "genkei_brace") { CHECK(lasted >= 14); ++breaths; }          // from the end of his recovery until the spear is on the ground again
            if (s.signs[i].state == "genkei_open" && s.signs[i - 1].state == "genkei_brace") CHECK(lasted >= Ticks("open_brace") - 2 && lasted <= Ticks("open_brace") + 4);
        }
        std::size_t third = 0;
        for (const Swing& one : s.swings) {
            if (one.began < 600) CHECK(one.move.rfind("move_genkei_thrust_", 0) == 0 || one.move == "move_genkei_brace");
            if (one.move == "move_genkei_thrust_3" && one.over > 0) { ++third; CHECK(std::abs(one.recovered - Ticks("open_thrust")) <= 6 && one.state != "genkei_brace"); }
        }
        CHECK(!s.swings.empty() && third >= 2);
        const auto first = std::find_if(s.swings.begin(), s.swings.end(), [](const Swing& one) { return one.move == "move_genkei_thrust_1"; });
        CHECK(first != s.swings.end() && first->startup == (34 * 5 + 2) / 4);
        CHECK(s.heard.count("genkei_open") == 1);
    }
    CHECK(rounds >= 36 && breaths >= 24);
}
// Who goes round him is faster than he turns, and strikes him; from the front it all comes back.
void RoundHisSide() {
    for (const bool round : {false, true}) {
        Hall s(0, 3);
        CHECK(Reach(s, 400, [&] { return s.State() == "genkei_brace"; }));
        s.Wait(His("move_genkei_brace").startup);                                                           // whoever has begun before the spear is down strikes him still
        s.Put(s.player, s.Lord().position + s.Lord().facing * 1.6f, s.Lord().position);
        const float health = s.Lord().health, mine = s.Hero().health;
        float most = 0;
        int cuts = 0;
        for (int i = 0; i < 118 && s.State() == "genkei_brace"; ++i) {
            const Vec2 was = s.Lord().facing, out = s.Hero().position - s.Lord().position;
            const bool aside = Dot(Normalized(out), s.Lord().facing) < 0.2f;                                 // he turns a little further while the blow is under way
            s.Go(!round || aside ? (Length(out) < 1.8f ? Cut(ToLord(s), kKatana) : Run(ToLord(s))) : Run(Side(Normalized(out)) - Normalized(out) * (Length(out) - 1.5f)));
            most = std::max(most, std::acos(std::clamp(Dot(was, s.Lord().facing), -1.0f, 1.0f)) * 57.29578f * 60.0f);
            cuts += Gave(s, s.player, s.bossId, HitOutcome::Hit);
        }
        CHECK(most <= Number("brace_turn") + 2);
        if (round) CHECK(cuts >= 1 && s.Lord().health < health && s.returned == 0);
        else CHECK(cuts == 0 && s.Lord().health == health && s.returned >= 1 && mine - s.Hero().health >= 6);
    }
}
// A run that a spear has met costs him ninety ticks, one that ends in a pillar a hundred and sixty-five. He never runs before six hundred ticks have gone.
void HisRun() {
    int met = 0, stuck = 0;
    for (std::uint64_t seed = 1; seed <= 24; ++seed) {
        const bool lures = seed % 2 == 0;
        Hall s(0, seed);
        const Way hero = [&](Hall& g) {
            const Fighter& lord = g.Lord();
            const Vec2 behind = kPillars[2] + Normalized(kPillars[2] - lord.position) * 1.2f;
            if (lures) { g.Put(g.player, behind, lord.position); return Command{}; }
            if (g.Swung(kRun) == 0 && Length(ToLord(g)) < 5.0f) return Run(ToLord(g) * -1.0f);
            return Attacking(lord) && MoveOf(lord)->id == kRun ? Command{CommandKind::Brace, DefenceAim(g.world, g.player, ToLord(g), true), {}} : g.Hero().phase == Phase::Brace ? Lower() : Command{};
        };
        const std::string wanted = lures ? "genkei_stuck" : "genkei_open";
        const bool came = Reach(s, 2400, [&] { return lures ? s.stuck > 0 : s.braced > 0; }, hero);
        CHECK(came);
        if (!came) continue;
        for (const Swing& one : s.swings) if (one.move == kRun) { CHECK(one.began >= 600); break; }
        CHECK(s.State() == wanted || Reach(s, 3, [&] { return s.State() == wanted; }, hero));
        const Tick from = s.Now();
        CHECK(Reach(s, 400, [&] { return s.State() != wanted; }, hero));
        const Tick stood = s.Now() - from, should = lures ? 165 : Ticks("open_charge");
        CHECK(stood >= should && stood <= should + 12);                                                     // and the ticks for which the blow itself holds both of them
        ++(lures ? stuck : met);
    }
    std::printf("  a spear met his run %d times, a pillar caught it %d times\n", met, stuck);
    CHECK(met == 12 && stuck == 12);
}
// Whoever stays far away is fetched as soon as he has shown what is new.
void RunsAtWhoStaysAway() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(0, seed);
        const Way away = [](Hall& g) { g.Put(g.player, Vec2{g.Lord().position.x > 0 ? -9.5f : 9.5f, 0}, g.Lord().position); return Command{}; };
        CHECK(Reach(s, 1200, [&] { return s.Swung(kRun) > 0; }, away) && s.Now() >= 600);
    }
}

// ---- The second part: three blows with one key ------------------------------------------------------------------------------------------

// Two light blows, and he waits for the third; it is parried, costs 35 of posture, and his own comes at once. Another key, or a pause, and nothing happens. Behind the fourth cut he does not
// count: that is the moment for a whole string.
void ThreeAlike() {
    const auto strikes = [](const std::vector<std::string>& moves, int pause) {
        Hall s(1, 5);
        CHECK(Reach(s, 200, [&] { return s.State() == "genkei_draw"; }) && Reach(s, 200, [&] { return s.State().empty(); }));
        s.boss.nextThink = s.Now() + 2000;                                                                  // he stands there and looks
        bool waited = false;
        const float posture = s.Hero().posture;
        float most = posture;
        for (const std::string& move : moves) {
            CHECK(Reach(s, 300, [&] { return s.Hero().action.swing > 0 && s.Hero().phase == Phase::Startup && s.Hero().phaseTick <= 1; }, [&](Hall& g) { return Length(ToLord(g)) > 1.5f ? Run(ToLord(g)) : Cut(ToLord(g), move); }));
            for (int i = 0; i < 26 && s.State() != "genkei_read"; ++i) { s.Go(); most = std::max(most, s.Hero().posture); waited = waited || s.State() == "genkei_reads"; }
            s.Wait(pause);
        }
        s.Wait(60);
        return std::tuple<int, bool, int, float>{s.read, waited, s.Swung("move_genkei_answer"), most - posture};
    };
    { const auto [read, waited, answers, cost] = strikes({kKatana, kKatana, kKatana}, 0); CHECK(read == 1 && waited && answers == 1 && cost >= Number("read_posture") - 1); }
    { const auto [read, waited, answers, cost] = strikes({kKatana, kKatana, kHeavy}, 0); CHECK(read == 0 && waited && answers == 0 && cost < 1); }
    { const auto [read, waited, answers, cost] = strikes({kKatana, kThrust, kKatana}, 0); CHECK(read == 0 && answers == 0 && cost < 1); (void)waited; }
    { const auto [read, waited, answers, cost] = strikes({kKatana, kKatana, kKatana}, 70); CHECK(read == 0 && answers == 0 && cost < 1); (void)waited; }
}
// Four cuts without a gap, and eighty ticks behind the last one, also when each of them has been parried: a parry of the last blow must not shorten the opening. Three light blows into it are
// not read.
void FourCuts() {
    for (const bool parries : {false, true}) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(1, seed);
        const Way hero = [&](Hall& g) {
            if (!parries) return Length(ToLord(g)) > 1.8f ? Run(ToLord(g)) : Command{};
            const int eta = Eta(g, g.Lord());
            if (Attacking(g.Lord()) && eta >= 0 && eta <= 5) return Guard(ToLord(g));
            return g.Hero().phase == Phase::Guard ? Lower() : Length(ToLord(g)) > 1.8f ? Run(ToLord(g)) : Command{};
        };
        CHECK(Reach(s, 1500, [&] { return s.Swung("move_genkei_cut_4") >= 2 && s.swings.back().over > 0; }, hero));
        for (std::size_t i = 0; i < s.swings.size(); ++i) {
            const Swing& one = s.swings[i];
            if (one.move == kCutOne && i > 0 && !parries) CHECK(one.began - s.swings[i - 1].over >= 80);          // and between two of these there is a second and a third
            if (one.move == kCutOne) CHECK(i + 3 < s.swings.size() && s.swings[i + 1].move == "move_genkei_cut_2" && s.swings[i + 2].move == "move_genkei_cut_3" && s.swings[i + 3].move == "move_genkei_cut_4");
            if (one.move == "move_genkei_cut_4") CHECK(one.recovered >= 70 && one.recovered <= 82);
        }
    }
    Hall s(1, 7);
    const Way hero = [](Hall& g) { return Length(ToLord(g)) > 1.5f ? Run(ToLord(g)) : Command{}; };
    CHECK(Reach(s, 900, [&] { return s.Lord().phase == Phase::Recovery && MoveOf(s.Lord())->id == "move_genkei_cut_4"; }, hero));
    int hits = 0;
    for (int i = 0; i < 74; ++i) { s.Go(Cut(ToLord(s), kKatana)); hits += Gave(s, s.player, s.bossId, HitOutcome::Hit); }
    CHECK(hits >= 3 && s.read == 0);
}

// Whoever is far away he leaps after, and no more often than every hundred ticks. Whoever runs just out of his reach all the time is cut at all the same, after four seconds.
void Follows() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(1, seed);
        CHECK(Reach(s, 400, [&] { return s.State() == "genkei_draw"; }) && Reach(s, 200, [&] { return s.State().empty(); }));
        std::vector<Tick> leaps;
        const Way far = [](Hall& g) { g.Put(g.player, Vec2{g.Lord().position.x > 0 ? -9.5f : 9.5f, 0}, g.Lord().position); return Command{}; };
        for (int i = 0; i < 600; ++i) {
            const bool leapt = s.Lord().phase == Phase::Dodge;
            const float distance = Length(ToLord(s));
            s.Go(far(s));
            if (s.Lord().phase == Phase::Dodge && !leapt) { leaps.push_back(s.Now()); CHECK(distance > 4.2f); }
        }
        CHECK(leaps.size() >= 3);
        for (std::size_t i = 1; i < leaps.size(); ++i) CHECK(leaps[i] - leaps[i - 1] >= 100);

        Hall t(1, seed);
        CHECK(Reach(t, 400, [&] { return t.State() == "genkei_draw"; }) && Reach(t, 200, [&] { return t.State().empty(); }));
        const Tick from = t.Now();
        const Way ring = [](Hall& g) { const Vec2 ahead = g.Lord().facing; g.Put(g.player, Within(g.Lord().position + Normalized(ahead + Side(ahead) * 0.05f) * 3.8f, 0.6f), g.Lord().position); return Command{}; };          // in a circle, so that no wall helps him
        CHECK(Reach(t, 600, [&] { return t.Swung(kCutOne) > 0; }, ring));
        CHECK(t.Now() - from >= 240 && t.Now() - from <= 300);
        CHECK(Reach(t, 300, [&] { return t.Swung("move_genkei_cut_4") > 0; }, ring));              // the whole string, and then he is open
    }
}

// ---- The third part: a banner of his own ------------------------------------------------------------------------------------------------

// Both of his men lie there, as long as nobody calls them.
void Fell(Hall& s) { for (std::size_t i = 0; i < s.attendants.size(); ++i) if (InFight(s.Man(i))) s.Floor(s.attendants[i]); }
// In his circle, and out of his way: on the far side of the pole from him.
Command OnTheFarSide(Hall& s) {
    if (const FieldState* pole = s.Pole()) s.Put(s.player, pole->at + Normalized(pole->at - s.Lord().position) * (pole->circle - 0.6f), s.Lord().position);
    return {};
}
bool Stands(Hall& s, const Way& hero = Still) { return Reach(s, 900, [&] { return s.Pole() != nullptr; }, hero); }

// He goes to one of the marks and drives it in. Every three hundred ticks in which nobody has done anything about it he does so once more, and it is a metre wider each time, nine at the most;
// and whoever of his men lies there gets up with more.
void Wider() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(2, seed);
        CHECK(Reach(s, 5, [&] { return s.attendants.size() == 2; }) && s.signs[0].state == "genkei_men");
        const Way hero = [](Hall& g) { Fell(g); return OnTheFarSide(g); };
        CHECK(Stands(s, hero) && s.Pole()->circle == 5 && s.State() == "genkei_banner");
        CHECK(std::any_of(Marks().begin(), Marks().end(), [&](const PointDef& p) { return p.id == "plant" && Length(p.at - s.Pole()->at) < 0.01f; }));
        const Vec2 at = s.Pole()->at;
        Tick last = s.Now();
        for (int i = 1; i <= 6; ++i) {
            const int before = s.plantings;
            CHECK(Reach(s, 900, [&] { return s.plantings > before; }, hero));
            CHECK(s.Pole() && Length(s.Pole()->at - at) < 0.01f && s.Pole()->circle == std::min(5.0f + static_cast<float>(i), 9.0f));
            CHECK(s.Now() - last >= Ticks("stands_ticks") && s.Now() - last <= Ticks("stands_ticks") + 200);
            last = s.Now();
        }
        CHECK(s.attendants.size() == 2);
    }
}
// Three blows at the pole, and it lies there; he stands beside it for ninety ticks. The next one comes no sooner than two hundred and forty after that, somewhere else, and is as small as
// the first.
void CutDown() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(2, seed);
        const Way hero = [](Hall& g) { Fell(g); return OnTheFarSide(g); };
        CHECK(Stands(s, hero) && Reach(s, 900, [&] { return s.plantings == 2; }, hero));
        const Vec2 at = s.Pole()->at;
        int blows = 0;
        const Way cuts = [&](Hall& g) {
            Fell(g);
            if (g.Hero().phase == Phase::Idle) g.Put(g.player, at + Normalized(at - g.Lord().position) * 1.2f, at);
            for (const WorldEvent& e : g.world.WorldEvents()) blows += e.kind == WorldEventKind::PropHit && e.who == g.player;
            return Cut(at - g.Hero().position, kKatana);
        };
        CHECK(Reach(s, 400, [&] { return s.State() == "genkei_pole"; }, cuts));
        for (const WorldEvent& e : s.world.WorldEvents()) blows += e.kind == WorldEventKind::PropHit && e.who == s.player;
        const Tick fell = s.Now();
        CHECK(s.Pole() == nullptr && s.cut == 1 && blows <= 3);
        int free = 0;
        const Way strikes = [&](Hall& g) { Fell(g); g.Put(g.player, g.Lord().position + g.Lord().facing * 1.4f, g.Lord().position); return Command{}; };
        for (; s.State() == "genkei_pole" && free < 300; ++free) { s.Go(strikes(s)); if (s.State() == "genkei_pole") CHECK(!Attacking(s.Lord())); }
        CHECK(std::abs(free - Ticks("pole_ticks")) <= 8);
        CHECK(Reach(s, 1500, [&] { return s.Pole() != nullptr; }, [&](Hall& g) { Fell(g); g.Put(g.player, at * -2.2f, at); return Command{}; }));          // the old place is the farthest from the hero, and he would like it best
        CHECK(s.Now() - fell >= Ticks("pole_ticks") + Ticks("plants_again") && s.Pole()->circle == 5 && Length(s.Pole()->at - at) > 1.0f);
    }
}
// The banner of the player over his own does the same, and beside it he does not plant.
void MetByTheOther() {
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(2, seed);
        const Way hero = [](Hall& g) { Fell(g); return OnTheFarSide(g); };
        CHECK(Stands(s, hero));
        const Vec2 at = s.Pole()->at;
        CHECK(Reach(s, 500, [&] { return s.State() == "genkei_pole"; }, [&](Hall& g) {
            Fell(g);
            if (g.Hero().phase == Phase::Idle && !g.world.BannerOf(g.player)) { g.Put(g.player, at + Normalized(at - g.Lord().position) * 3.0f, at); if (g.Hero().plant.wait == 0) g.world.Submit(g.player, {CommandKind::Plant, {}, {}}); }
            return Command{};
        }));
        CHECK(s.met == 1 && s.Pole() == nullptr && s.Lord().phase == Phase::Stagger);
    }
    for (const std::size_t mark : {3u, 4u, 5u}) for (std::uint64_t seed = 1; seed <= 3; ++seed) {
        Hall s(1, seed);                                                                                   // it stands there already when he begins
        s.Go(); s.Go();
        const Vec2 place = Marks()[mark].at;
        s.Put(s.player, place, s.Lord().position);
        s.world.Submit(s.player, {CommandKind::Plant, {}, {}});
        CHECK(Reach(s, 60, [&] { return s.world.BannerOf(s.player) != nullptr; }));
        s.Put(s.player, place * -2.2f, place);
        s.world.SetTransform(s.bossId, place * 0.8f, {1, 0});
        s.Body().health = s.Lord().def.maxHealth * 0.59f;
        CHECK(Stands(s, [](Hall& g) { Fell(g); return Command{}; }));
        CHECK(Length(s.Pole()->at - place) > 5.5f && !s.world.BannersMeet());
    }
}
// In his circle nothing gets at him from the front, not in the middle of a cut either, and his posture takes a quarter; from behind everything does. He strikes twice there and never four times.
void Shut() {
    BossDef firm = Def();                                                                                   // his banner does not fall while somebody cuts at him beside it
    for (auto& [name, value] : firm.tuning) if (name == "pole_hits") value = 1000;
    for (const bool behind : {false, true}) {
        Hall s(2, 11, firm);
        const Way hero = [&](Hall& g) {
            Fell(g);
            const FieldState* pole = g.Pole();
            if (!pole) return Command{};
            const Vec2 side = behind ? g.Lord().facing * -1.0f : g.Lord().facing;
            if (behind || g.Hero().phase == Phase::Idle) g.Put(g.player, g.Lord().position + side * 1.4f, g.Lord().position);          // he turns after him all the time
            if (!g.InCircle(g.Hero().position)) { g.Put(g.player, pole->at + Normalized(g.Hero().position - pole->at) * (pole->circle - 0.2f), g.Lord().position); return Command{}; }
            return g.InCircle(g.Lord().position) ? Cut(ToLord(g), kKatana) : Command{};
        };
        CHECK(Stands(s, hero));
        s.Wait(60);
        int through = 0, stopped = 0, during = 0;
        const int planted = s.plantings;
        for (int i = 0; i < 1100; ++i) {
            const bool inside = s.InCircle(s.Lord().position);
            s.Go(hero(s));
            const bool hit = Gave(s, s.player, s.bossId, HitOutcome::Hit), blocked = Gave(s, s.player, s.bossId, HitOutcome::Blocked);
            if (inside) { through += hit; stopped += blocked; during += blocked && Attacking(s.Lord()); }
        }
        CHECK(s.plantings > planted);
        if (!behind) CHECK(through == 0 && stopped >= 12 && during >= 2 && s.Lord().posture < 90);
        else CHECK(through >= 6);
        for (const Swing& one : s.swings) CHECK(one.move != "move_genkei_cut_3");
        CHECK(behind || s.Swung(kCutOne) >= 3);
        if (!behind) for (const Swing& one : s.swings) if (one.move == "move_genkei_cut_2" && one.over != 0) CHECK(one.recovered <= 6);          // and his guard is up again
        int rests = 0;
        for (std::size_t i = 1; !behind && i < s.swings.size() && rests < 3; ++i) if (s.swings[i].move == kCutOne && s.swings[i - 1].move == "move_genkei_cut_2") { ++rests; CHECK(s.swings[i].began - s.swings[i - 1].over >= 70); }
        CHECK(behind || rests == 3);                                                                        // and he takes his time in it: more than a second as long as it has hardly grown
    }
}
// The longer nobody answers it the less he rests in it: under the first one more than a second, under the widest one clearly less.
void Sooner() {
    BossDef firm = Def();
    for (auto& [name, value] : firm.tuning) if (name == "pole_hits") value = 1000;
    double early = 0, late = 0;
    int of[2] = {};
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(2, seed, firm);
        const Way hero = [](Hall& g) {
            Fell(g);
            if (const FieldState* pole = g.Pole()) g.Put(g.player, pole->at + Normalized(g.Lord().position - pole->at + Vec2{0.01f, 0}) * std::min(Length(g.Lord().position - pole->at) + 1.4f, pole->circle - 0.2f), g.Lord().position);
            return Command{};
        };
        for (int i = 0; i < 60 * 60; ++i) {
            const std::size_t blows = s.swings.size();
            s.Go(hero(s));
            if (s.swings.size() == blows || blows == 0 || s.swings.back().move != kCutOne || s.swings[blows - 1].move != "move_genkei_cut_2" || s.plantings == 0) continue;
            const double rest = static_cast<double>(s.swings.back().began - s.swings[blows - 1].over);
            if (s.plantings <= 2) { early += rest; ++of[0]; } else if (s.plantings >= 5) { late += rest; ++of[1]; }
        }
    }
    std::printf("  between two blows in the circle: %.0f ticks at first, %.0f when it is widest\n", early / std::max(of[0], 1), late / std::max(of[1], 1));
    CHECK(of[0] >= 4 && of[1] >= 12 && early / of[0] >= 90 && late / of[1] <= early / of[0] - 20);
}
const char* StateOf(OrderKind kind) { return kind == OrderKind::Volley ? "genkei_order_volley" : kind == OrderKind::Charge ? "genkei_order_charge" : "genkei_order_shield"; }
// He turns as fast as he turns, whatever he holds before him: a guard that goes up does not bring him round. Only a leap and a blow that throws him do.
void Turns() {
    int turns = 0, quick = 0, slow = 0;
    for (const int part : {1, 2, 3}) {
        Hall s(part, 7);
        for (int i = 0; i < 60 * 40; ++i) {
            const Vec2 was = s.Lord().facing;
            const Phase before = s.Lord().phase;
            const float pace = s.Lord().def.turnDegreesPerSecond, ever = Def().fighter.turnDegreesPerSecond;
            CHECK(pace == ever || (pace == Number("watch_turn") && (part == 3 || (part == 2 && s.Pole()))));         // faster only in his circle, and where he gives orders
            quick += pace > ever; slow += pace == ever;
            Fell(s);
            s.Put(s.player, Within(s.Lord().position + s.Lord().facing * -1.8f, 0.6f), s.Lord().position);
            s.Go();
            const Phase after = s.Lord().phase;
            if (before == Phase::Dodge || after == Phase::Dodge || before == Phase::Stagger || after == Phase::Stagger) continue;
            const float degrees = std::acos(std::clamp(Dot(was, s.Lord().facing), -1.0f, 1.0f)) * 57.29578f;
            CHECK(degrees <= std::max(pace, s.Lord().def.turnDegreesPerSecond) / 60.0f + 0.5f);
            turns += degrees > 1.0f;
        }
    }
    CHECK(turns >= 200 && quick >= 2400 && slow >= 2400);
    // When he hops away to give an order he turns to him in the air: whoever stood behind him then does not stand behind him when he lands.
    int leaps = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(3, seed);
        for (int i = 0; i < 60 * 40; ++i) {
            const auto off = [&] { return Dot(s.Lord().facing, Normalized(s.Hero().position - s.Lord().position)); };
            Fell(s);
            if (s.Lord().phase == Phase::Idle || s.Lord().phase == Phase::Guard) s.Put(s.player, Within(s.Lord().position + s.Lord().facing * -1.8f, 0.6f), s.Lord().position);
            s.Go();
            if (s.Lord().phase != Phase::Dodge || off() > -0.5f || s.State() == "genkei_men") continue;          // not the hop with which the part begins
            const Tick from = s.Now();
            while (s.Lord().phase == Phase::Dodge && s.Now() - from < 60) s.Go();
            if (s.Now() - from < 12) continue;
            ++leaps;
            CHECK(off() > 0.8f);
        }
    }
    CHECK(leaps >= 6);
    // And what he cannot turn in any more he begins only when he looks at whom it is for: somebody jumps behind him again and again.
    for (const int part : {2, 3}) {
        int begun = 0, looks = 0;
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            Hall s(part, seed);
            for (int i = 0; i < 60 * 40; ++i) {
                Fell(s);
                if (i % (part == 2 ? 97 : 41) == 0) s.Put(s.player, Within(s.Lord().position + s.Lord().facing * (part == 2 ? -2.6f : -5.6f), 0.6f), s.Lord().position);          // for an order so far that he need not make room first
                if (s.Pole() && !s.InCircle(s.Hero().position)) s.Put(s.player, s.Pole()->at + Normalized(s.Hero().position - s.Pole()->at) * (s.Pole()->circle - 0.4f), s.Lord().position);          // outside he would draw him out
                const bool pole = s.Pole() != nullptr;
                s.Go();
                const MoveDef* move = MoveOf(s.Lord());
                if (!move || s.Lord().phase != Phase::Startup || s.Lord().phaseTick != 0 || !(part == 2 ? pole && move->id == "move_genkei_plant" : move->id == kVolley || move->id == kRush || move->id == kShields)) continue;
                ++begun;
                looks += Dot(s.Lord().facing, Normalized(s.Hero().position - s.Lord().position)) >= 0.95f;
            }
        }
        CHECK(begun >= 20 && looks * 20 >= begun * 19);                                                    // whoever has kept him from it for two seconds and a half does not keep him any longer
    }
}
// Out of the circle he comes when nobody is left to go for him, and only after somebody has stood outside for ninety ticks. There he is as open as anywhere, strikes four times, and goes back.
// As long as one of his men stands it is no use to wait.
void DrawnOut() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        for (const bool man : {false, true}) {
            Hall s(2, seed);
            Tick outside = 0;
            const Way hero = [&](Hall& g) {
                if (man) { if (!g.attendants.empty()) { if (InFight(g.Man(0))) g.Floor(g.attendants[0]); g.world.SetTransform(g.attendants[1], {-10, 3}, {-1, 0}); g.Man(1).health = 60; g.Man(1).hitstop = 3; } }
                else Fell(g);
                const FieldState* pole = g.Pole();
                if (!pole || (!man && Attacking(g.Lord()))) return Command{};
                const Vec2 way = Normalized(pole->at * -1.0f);
                g.Put(g.player, Within(pole->at + way * (pole->circle + 1.6f), 0.6f), g.Lord().position);
                if (outside == 0) outside = g.Now();
                return Command{};
            };
            CHECK(Stands(s, hero));
            bool came = false, open = false;
            Tick left = 0;
            for (int i = 0; i < 280; ++i) {
                s.Go(hero(s));
                if (Attacking(s.Lord()) && MoveOf(s.Lord())->damage > 0 && !came) { came = true; left = s.Now(); open = !MoveOf(s.Lord())->keepsGuard; }
            }
            CHECK(came == !man);
            if (man || !came) continue;
            CHECK(open && left - outside >= Ticks("lure_ticks"));
            CHECK(Reach(s, 400, [&] { return s.Swung("move_genkei_cut_4") == 1 && s.swings.back().over > 0; }, hero));
            CHECK(s.plantings == 1);                                                                        // to be drawn out is an answer as well: it has not grown
            for (int i = 0; i < 88; ++i) { s.Go(hero(s)); CHECK(!Attacking(s.Lord()) || MoveOf(s.Lord())->damage == 0); }          // whoever wants him to come out once more stands there once more
            CHECK(Reach(s, 200, [&] { return s.InCircle(s.Lord().position); }, hero));
        }
    }
}
// Who falls in this part lies there until he is called, and stands up with four tenths of his health, two more for each time the banner has grown. He calls only from beside it. Under the
// first banner he leaves the fight to the two of them as long as both stand.
void HisMen() {
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(2, seed);
        s.Go(); s.Go();
        CHECK(s.attendants.size() == 2);
        s.Floor(s.attendants[0]); s.Floor(s.attendants[1]);
        s.Go();
        const Tick fell = s.Now();
        CHECK(s.Standing() == 0);
        const Way hero = [](Hall& g) { return OnTheFarSide(g); };
        CHECK(Reach(s, 2400, [&] { return s.State() == "genkei_calls"; }, hero) && s.Now() - fell >= Ticks("rise_after") && s.InCircle(s.Lord().position));
        const float circle = s.Pole() ? s.Pole()->circle : 0;
        CHECK(Reach(s, 90, [&] { return s.Standing() == 2; }, hero));
        const float full = Attendant().fighter.maxHealth, share = std::min(0.4f + 0.2f * (circle - 5.0f), 1.0f);
        for (std::size_t i = 0; i < 2; ++i) CHECK(std::fabs(s.Man(i).health - full * share) < 1.0f || std::fabs(s.Man(i).health - full * std::min(share + 0.2f, 1.0f)) < 1.0f);
        CHECK(s.Lord().phase != Phase::Dead && s.bodiesMost == 4);
    }
    Hall s(2, 5);
    CHECK(Stands(s));
    const Way beside = [](Hall& g) { for (std::size_t i = 0; i < 2; ++i) { g.Man(i).health = 60; g.world.SetTransform(g.attendants[i], {-10, i ? 3.0f : -3.0f}, {-1, 0}); g.Man(i).hitstop = 3; } return Before(1.5f)(g); };
    for (int i = 0; i < 280 && s.plantings == 1; ++i) s.Go(beside(s));
    CHECK(s.Swung(kCutOne) == 0);
    CHECK(Reach(s, 900, [&] { return s.Swung(kCutOne) > 0; }, beside) && s.plantings >= 2);
}

// ---- The fourth part: order against order ------------------------------------------------------------------------------------------------

constexpr OrderKind kKinds[] = {OrderKind::Volley, OrderKind::Charge, OrderKind::Shield};
int Volleys(const Hall& s) { int hits = 0; for (const CombatEvent& e : s.world.Events()) hits += e.target == s.player && e.moveId == kVolley && e.damage > 0; return hits; }
// Behind the pillar from the first of his lanes, or from him as long as there is none.
Vec2 Behind(const Hall& s, Vec2 pillar) { const std::vector<Hazard> lanes = s.Lanes(); return pillar + Normalized(pillar - (lanes.empty() ? s.Lord().position : lanes[0].def.from)) * (kPillar + 0.45f); }
// His men have as much as they want, so that there is always somebody to carry an order out.
void Hale(Hall& s) { for (const FighterId id : s.attendants) if (Fighter& man = *s.world.FindMutable(id); InFight(man)) man.health = man.def.maxHealth; }
Command InTheOpen(Hall& s) { Hale(s); s.Put(s.player, {0, -3.5f}, s.Lord().position); return {}; }

// Where he has his guard before him nobody gets behind him, neither on foot nor with a leap through him: in his circle as long as he does not strike himself, and as long as he gives an order. He turns quickly enough there.
void HisBack() {
    BossDef firm = Def();
    for (auto& [name, value] : firm.tuning) if (name == "pole_hits") value = 1000;
    for (const int part : {2, 3}) for (const bool leaps : {false, true}) {
        int hits = 0, blocked = 0;
        for (std::uint64_t seed = 1; seed <= 8; ++seed) {
            Hall s(part, seed, firm);
            int runs = 0;
            for (int i = 0; i < 60 * 45; ++i) {
                if (part == 2) Fell(s); else Hale(s);
                const bool shut = part == 2 ? s.InCircle(s.Lord().position) && s.State() == "genkei_banner" && !MoveOf(s.Lord()) && s.Lord().phase != Phase::Dodge : s.State().rfind("genkei_order", 0) == 0;          // until it has been carried out: also while his arm is down and the lanes are still lit
                const Vec2 to = ToLord(s), out = Normalized(to) * -1.0f;
                const bool free = s.Hero().phase == Phase::Idle;
                Command hero;
                if (!shut) { runs = 0; s.Put(s.player, Within(s.Lord().position + s.Lord().facing * 1.4f, 0.6f), s.Lord().position); }
                else if (free && runs < (leaps ? 1 : 30)) { ++runs; hero = leaps ? Dodge(to) : Run(Side(out) + out * (1.4f - Length(to))); }
                else if (free) { runs = 0; hero = Cut(to, kKatana); }
                s.Go(hero);
                if (shut) { hits += Gave(s, s.player, s.bossId, HitOutcome::Hit); blocked += Gave(s, s.player, s.bossId, HitOutcome::Blocked); }
            }
        }
        std::printf("  %s, part %d: %d cuts met his guard, %d got through\n", leaps ? "through him" : "round him", part + 1, blocked, hits);
        CHECK(blocked >= 30 && hits * 10 <= blocked);
    }
}
// He has three orders when the part begins, whatever he has spent before; whoever has kept more keeps them. Before that nobody gives him any.
void Refill() {
    for (const int left : {0, 1, 2, 3, 5}) {
        Tower s(4, Lasting(), Def(), true, left);
        s.Set(2, 0.98f);
        for (int i = 0; i < 200; ++i) s.Step({});
        CHECK(s.world.Orders()->left == left && s.boss.bossPhase == 2);
        s.world.FindMutable(s.bossId)->health = Def().fighter.maxHealth * 0.39f;
        for (int i = 0; i < 5; ++i) s.Step({});
        CHECK(s.boss.bossPhase == 3 && s.world.Orders()->left == std::max(left, 3));
    }
}
// Whoever has never come through this part is always asked with the run first. Whoever has is asked with any of the three.
void ChargeFirst() {
    for (const int passed : {0, 3, 4}) {
        const BossDef def = Worn(Def(), passed);
        std::set<OrderKind> first;
        for (std::uint64_t seed = 1; seed <= 16; ++seed) { Hall s(3, seed, def); CHECK(Reach(s, 900, [&] { return !s.orders.empty(); }, InTheOpen)); first.insert(s.orders[0].kind); }
        CHECK(passed == 4 ? first.size() == 3 : first == std::set<OrderKind>{OrderKind::Charge});
    }
}
// All three of them before one comes twice, and never the same one twice in a row. Each has a move and a state of its own from its first tick on; it is said in ninety ticks, a quarter slower for
// the first time, and while he says it his men listen: nobody of them begins a cut.
void ThreeOrders() {
    int said = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Hall s(3, seed);
        std::set<OrderKind> seen;
        for (int i = 0; i < 60 * 70; ++i) {
            const std::size_t before = s.orders.size();
            s.Go(InTheOpen(s));
            if (s.orders.size() > before) {
                const OrderSeen& one = s.orders.back();
                CHECK(s.State() == StateOf(one.kind) && s.signs.back().from == s.Now() && s.signs.back().state == s.State());
                CHECK(one.startup == (seen.insert(one.kind).second ? 113 : 90));
                CHECK(before == 0 || s.orders[before - 1].kind != one.kind);
                CHECK(Length(ToLord(s)) <= 7.5f);                                                          // and he says it to somebody who can see him
            }
            const bool speaks = Attacking(s.Lord()) && !s.orders.empty() && s.Now() - s.orders.back().began > 2 && s.Now() - s.orders.back().began < s.orders.back().startup;
            if (speaks) for (const FighterId id : s.attendants) { const Fighter& man = *s.world.Find(id); if (MoveOf(man) && man.phase == Phase::Startup) CHECK(MoveOf(man)->id != "move_attendant_cut"); }
        }
        CHECK(seen.size() == 3 && s.orders.size() >= 10);
        CHECK(s.orders[0].kind != s.orders[1].kind && s.orders[0].kind != s.orders[2].kind && s.orders[1].kind != s.orders[2].kind);
        said += static_cast<int>(s.orders.size());
    }
    std::printf("  %d orders in eight times seventy seconds\n", said);
}
// Shields beat a volley, a volley beats a run, a run beats shields, and nothing else does. Whoever needs twenty-five ticks to see it and twenty to say his own has forty-five left; and he
// stands there for a hundred and twenty.
void WhichBeatsWhich() {
    int tried = 0;
    for (const OrderKind his : kKinds) for (const OrderKind mine : kKinds) for (std::uint64_t seed = 1; seed <= 2; ++seed) {
        Hall s(3, seed * 10 + static_cast<std::uint64_t>(his));
        CHECK(Reach(s, 6000, [&] { return s.orders.size() > 3 && s.orders.back().kind == his && s.orders.back().began == s.Now(); }, InTheOpen));
        const Tick began = s.Now();
        const float lost = s.Lasted();
        Owe(s, 3);
        s.Wait(25);
        s.Go(orders::Orders(mine, Normalized(ToLord(s))));
        CHECK(Reach(s, 30, [&] { return s.given == 1; }));
        CHECK(began + s.orders.back().startup - s.Now() >= 43);                                             // one tick for the key, and one until the event is seen
        const bool beats = Beats(mine, his);
        const Way hero = [](Hall& g) { Hale(g); return Command{}; };
        const bool stands = Reach(s, 160, [&] { return s.State() == "genkei_beaten"; }, hero);
        ++tried;
        if (beats) {
            CHECK(stands && s.Lord().phase == Phase::Stagger);
            const Tick from = s.Now();
            CHECK(Reach(s, 200, [&] { return s.State() != "genkei_beaten"; }, hero));
            CHECK(s.Now() - from >= Ticks("beaten_ticks") && s.Now() - from <= Ticks("beaten_ticks") + 12 && s.orders.back().became == "beaten");
            CHECK(his != OrderKind::Volley || s.Lasted() - lost < 1 || mine != OrderKind::Shield || Volleys(s) == 0);
            CHECK(Owed(s) == 0);                                                                            // and whatever was owed is forgotten
        } else CHECK(!stands || s.orders.back().became != "beaten");
    }
    CHECK(tried == 18);
    // His volley into raised shields hurts nobody, wherever the bundles stand.
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Hall s(3, seed);
        CHECK(Reach(s, 6000, [&] { return !s.orders.empty() && s.orders.back().kind == OrderKind::Volley && s.orders.back().began == s.Now(); }, InTheOpen));
        s.Wait(25);
        s.Go(orders::Orders(OrderKind::Shield, Side(Normalized(ToLord(s))) * (seed % 2 ? 1.0f : -1.0f)));
        int hits = 0;
        for (int i = 0; i < 160; ++i) { s.Go(); hits += Volleys(s); }
        CHECK(hits == 0 && s.orders[s.orders.size() - 1].became == "beaten");
    }
}
// The next order of this kind, on its first tick; a hero of flesh and blood stands in the open until then.
bool Comes(Hall& s, OrderKind kind, std::size_t after = 0) { return Reach(s, 9000, [&] { return s.orders.size() > after && s.orders.back().kind == kind && s.orders.back().began == s.Now(); }, InTheOpen); }
bool IsOver(Hall& s, const Way& hero) { const std::string his = StateOf(s.orders.back().kind); return Reach(s, 900, [&] { return s.State() != his && s.State() != "genkei_flank"; }, hero); }
// The wrong order is worse than none: it is owed twice whatever else happens, also behind his bundles, against which patience would have been enough.
void WrongOrder() {
    int tried = 0;
    for (const OrderKind his : kKinds) for (const OrderKind mine : kKinds) for (std::uint64_t seed = 1; seed <= 2 && !Beats(mine, his); ++seed) {
        Hall s(3, seed * 10 + static_cast<std::uint64_t>(his));
        CHECK(Comes(s, his));
        Owe(s, 1);
        const std::size_t number = s.orders.size();
        s.Wait(25);
        s.Go(orders::Orders(mine, Normalized(ToLord(s))));
        CHECK(Reach(s, 30, [&] { return s.given == 1; }) && IsOver(s, InTheOpen));
        CHECK(s.orders.size() == number && s.orders.back().became.empty() && Owed(s) == 3);
        ++tried;
    }
    CHECK(tried == 12);
}
// What still stands there from before has stopped his order by luck. He has not looked at it either, but it is worth as much as a pillar: he stands for a moment when nothing is owed, and pays for one otherwise.
void ByLuck() {
    int lucky = 0;
    for (const int owed : {0, 3}) for (std::uint64_t seed = 1; seed <= 24; ++seed) {
        Hall s(3, seed);
        CHECK(Reach(s, 900, [&] { return !s.orders.empty(); }, InTheOpen) && IsOver(s, InTheOpen));
        s.Go(orders::Orders(OrderKind::Shield, Normalized(ToLord(s))));
        CHECK(Reach(s, 900, [&] { return s.orders.size() == 2; }, InTheOpen));
        if (s.orders[1].kind != OrderKind::Volley || s.world.Orders()->kind != OrderKind::Shield || s.world.Orders()->lastAt >= s.Now() - 1) continue;
        Owe(s, owed);
        CHECK(IsOver(s, InTheOpen));
        ++lucky;
        CHECK(s.orders[1].became == (owed == 0 ? "slow" : "") && Owed(s) == std::max(owed - 1, 0));
    }
    std::printf("  %d volleys into shields that stood there already\n", lucky);
    CHECK(lucky >= 8);
}
// Nothing between him and that place.
bool Clear(const Hall& s, Vec2 at) {
    for (const Vec2 pillar : kPillars) { const Vec2 way = s.Lord().position - at, to = pillar - at; const float along = std::clamp(Dot(way, to) / std::max(Dot(way, way), 0.01f), 0.0f, 1.0f); if (Length(to - way * along) < kPillar + 0.6f) return false; }
    return true;
}
// Whoever only comes through a run unhurt, without a spear, a pillar or an order, gets nothing for it, and nothing new is owed. Of what is owed he pays one back, but never the last one. Balls that
// his guard has stopped are owed like those that have struck him: a guard is no answer to a volley.
void Unhurt() {
    for (const int owed : {0, 1, 3}) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(3, seed);
        CHECK(Comes(s, OrderKind::Charge, 1));
        Owe(s, owed);
        const float before = s.Lasted();
        const Way away = [](Hall& g) {
            Vec2 best{0, -9};
            float most = -1;
            for (int i = 0; i < 16; ++i) {
                const ai_detail::Rotation turn = ai_detail::RotationOf(static_cast<float>(i) * 22.5f);
                const Vec2 at = Vec2{turn.cos, turn.sin} * 9.0f;
                float least = 100;
                for (const FighterId id : g.attendants) least = std::min(least, Length(g.world.Find(id)->position - at));
                if (Clear(g, at) && least > most) { most = least; best = at; }
            }
            Hale(g);
            g.Put(g.player, best, g.Lord().position);
            return Command{};
        };
        CHECK(IsOver(s, away));
        CHECK(s.Lasted() == before && s.orders.back().became.empty() && Owed(s) == (owed > 1 ? owed - 1 : owed));
    }
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(3, seed);
        CHECK(Comes(s, OrderKind::Volley, 1));
        Owe(s, 0);
        int stopped = 0, hits = 0;
        const Way guards = [&](Hall& g) { Hale(g); stopped += Gave(g, g.bossId, g.player, HitOutcome::Blocked, kVolley); hits += Gave(g, g.bossId, g.player, HitOutcome::Hit, kVolley); const auto lanes = g.Lanes(); return lanes.empty() ? Command{} : Guard(lanes[0].def.from - g.Hero().position); };
        CHECK(IsOver(s, guards));
        CHECK(stopped >= 1 && hits == 0 && s.orders.back().became.empty() && Owed(s) == 1);
    }
    // Nor for whoever has stood behind a pillar and comes out while they still go off.
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(3, seed);
        CHECK(Comes(s, OrderKind::Volley, 1));
        Owe(s, 0);
        int stopped = 0;
        const Way out = [&](Hall& g) {
            Hale(g);
            stopped += Gave(g, g.bossId, g.player, HitOutcome::Blocked, kVolley);
            const auto lanes = g.Lanes();
            if (lanes.empty()) return Command{};
            if (lanes[0].age <= lanes[0].def.warn) { g.Put(g.player, Behind(g, kPillars[seed % 4]), lanes[0].def.from); return Guard(lanes[0].def.from - g.Hero().position); }
            const Vec2 along = Normalized(lanes[0].def.to - lanes[0].def.from);
            g.Put(g.player, lanes[0].def.from + along * 3.0f, lanes[0].def.from);                          // before the pillar, in the middle of the lane
            return Command{};
        };
        CHECK(IsOver(s, out));
        CHECK(stopped >= 1 && s.orders.back().became.empty() && Owed(s) == 1);
    }
}
// The first lane goes with him until twenty-six ticks before it goes off, and from then on it stays where it is: whoever is out of it then is out of it.
void LanesFollow() {
    int volleys = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(3, seed);
        CHECK(Comes(s, OrderKind::Volley));
        Vec2 to;
        int hits = 0;
        for (int i = 0; i < 160 && (i < 5 || !s.Lanes().empty()); ++i) {
            const auto lanes = s.Lanes();
            const Tick left = lanes.empty() ? 1000 : lanes[0].def.warn - lanes[0].age;
            Hale(s);
            s.Put(s.player, left > 24 ? Vec2{i / 10 % 2 ? 2.0f : -2.0f, -3.5f} : Vec2{i / 10 % 2 ? 6.5f : 6.3f, -7.0f}, s.Lord().position);          // to and fro, and at the last moment far away
            s.Go();
            hits += Volleys(s);
            const auto now = s.Lanes();
            if (now.empty() || lanes.empty()) continue;
            const Vec2 way = Normalized(now[0].def.to - now[0].def.from), off = s.Hero().position - now[0].def.from;
            if (left > 28) CHECK(std::fabs(way.x * off.y - way.y * off.x) < 0.3f);
            if (left < 26) CHECK(Length(now[0].def.to - to) < 0.01f);
            to = now[0].def.to;
        }
        CHECK(hits == 0);
        ++volleys;
    }
    CHECK(volleys == 6);
}
// The more is owed the sooner the next order comes: after one that has just struck him he has a second to breathe, with four of them half of that.
void SoonerOrders() {
    double rest[2] = {};
    int of[2] = {};
    for (const int much : {0, 1}) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(3, seed);
        const Way hero = [&](Hall& g) { Owe(g, much ? 4 : 0); return InTheOpen(g); };
        CHECK(Reach(s, 900, [&] { return !s.orders.empty(); }, hero));
        while (s.orders.size() < 8) {
            const std::size_t before = s.orders.size();
            CHECK(IsOver(s, hero));
            const Tick over = s.Now();
            if (!Reach(s, 900, [&] { return s.orders.size() > before; }, hero)) { CHECK(false); break; }
            rest[much] += s.Now() - over; ++of[much];
        }
    }
    std::printf("  from one order to the next: %.0f ticks, and %.0f when four are owed\n", rest[0] / of[0], rest[1] / of[1]);
    CHECK(rest[0] / of[0] >= 50 && rest[1] / of[1] <= rest[0] / of[0] - 20);
}
// The second volley is the price for what is owed, and not another question: whoever has waited behind a pillar for the first pays one back, also when the second finds him. Whoever has not, owes one more.
void SecondVolley() {
    for (const bool hides : {true, false}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(3, seed);
        CHECK(Comes(s, OrderKind::Volley, 1));
        Owe(s, 3);
        int first = 0, second = 0;
        const Way hero = [&](Hall& g) {
            Hale(g);
            const std::vector<Hazard> lanes = g.Lanes();
            const bool again = !lanes.empty() && lanes[0].def.warn == 54;
            (again ? second : first) += Volleys(g);
            g.Put(g.player, hides && !again && !lanes.empty() ? Behind(g, kPillars[seed % 4]) : Vec2{0, -3.5f}, g.Lord().position);
            return Command{};
        };
        CHECK(IsOver(s, hero));
        CHECK(second > 0 && (first > 0) == !hides && s.orders.back().became.empty() && Owed(s) == (hides ? 2 : 4));
    }
}
// He knows the word that sends balls, and turns aside from them: six tenths of each get him, and they do not stop him. Only while he stands there beaten they get him whole.
void TheirVolley() {
    const float shot = Lasting().orders.volley.damage;
    int aside = 0, whole = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(3, seed);
        CHECK(Comes(s, OrderKind::Charge));
        s.Wait(25);
        s.Go(orders::Orders(OrderKind::Volley, Normalized(ToLord(s))));
        bool again = false;
        for (int i = 0; i < 320; ++i) {
            const bool beaten = s.State() == "genkei_beaten";
            if (beaten && !again && s.world.WhyNot(s.player, OrderKind::Volley) == OrderBar::None) { again = true; s.Go(orders::Orders(OrderKind::Volley, Normalized(ToLord(s)))); } else s.Go();
            for (const CombatEvent& e : s.world.Events()) {
                if (e.target != s.bossId || e.moveId != Lasting().orders.volleyMove || e.damage <= 0) continue;
                CHECK(std::fabs(e.damage - shot * (beaten ? 1.0f : Number("volley_share"))) < 0.01f);
                CHECK(beaten || s.Lord().phase != Phase::Stagger);
                ++(beaten ? whole : aside);
            }
        }
    }
    std::printf("  %d of his balls found him turned aside, %d beaten\n", aside, whole);
    CHECK(aside >= 6 && whole >= 4);
}
// When he has stood there and the player is still at him, he drives him off with two cuts, as soon as he has shown what is new; and then he takes his time before the next order.
void DrivesOff() {
    int driven = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Hall s(3, seed);
        CHECK(Reach(s, 6000, [&] { return !s.orders.empty() && s.orders.back().began == s.Now() && s.Now() > 700; }, InTheOpen));
        const OrderKind his = s.orders.back().kind;
        s.Wait(25);
        s.Go(orders::Orders(his == OrderKind::Volley ? OrderKind::Shield : his == OrderKind::Charge ? OrderKind::Volley : OrderKind::Charge, Normalized(ToLord(s))));
        CHECK(Reach(s, 200, [&] { return s.State() == "genkei_beaten"; }));
        const std::size_t blows = s.swings.size(), orders = s.orders.size();
        CHECK(Reach(s, 200, [&] { return s.State() != "genkei_beaten"; }, Before(1.6f)));
        CHECK(Reach(s, 6, [&] { return s.swings.size() > blows; }, Before(1.6f)) && s.swings.back().move == kCutOne);
        CHECK(Reach(s, 200, [&] { return s.swings.size() == blows + 2 && s.swings.back().over > 0; }, Before(1.6f)));
        CHECK(Reach(s, 600, [&] { return s.orders.size() > orders; }, Before(5.8f)));                       // so far away that he need not make room first
        CHECK(s.swings.size() >= blows + 2 && s.swings[blows + 1].move == "move_genkei_cut_2" && s.Swung("move_genkei_cut_3") == 0 && static_cast<float>(s.orders.back().began - s.swings[blows + 1].over) >= 40.0f / Def().phases[3].tempo);
        ++driven;
    }
    CHECK(driven == 8);
}
// What needs no order: a pillar against the volley, a braced spear against the run, patience against the bundles. He stands for seventy-two ticks. A pillar against the other two is none.
struct Answers { std::vector<std::pair<OrderKind, std::string>> became; int volleys = 0; };
Answers Slow(std::uint64_t seed, const std::function<bool(std::size_t, OrderKind)>& answers, bool pillars, int ticks, std::vector<Tick>* stood = nullptr, bool spear = false) {
    Hall s(3, seed);
    Answers out;
    std::size_t at = 0, pillar = 0;
    Tick from = 0;
    const auto holds = [](Hall& g) {                                                                       // the spear, against whoever of them runs
        const Fighter* runs = nullptr;
        for (const FighterId id : g.attendants) if (const Fighter& man = *g.world.Find(id); MoveOf(man) && MoveOf(man)->id == "move_attendant_rush" && Attacking(man)) runs = &man;
        return runs ? Command{CommandKind::Brace, DefenceAim(g.world, g.player, runs->position - g.Hero().position, true), {}} : g.Hero().phase == Phase::Brace ? Lower() : Command{};
    };
    const Way hero = [&](Hall& g) {
        Hale(g);
        const OrderKind kind = g.orders.empty() ? OrderKind::None : g.orders.back().kind;
        const bool under = !g.orders.empty() && (g.State() == StateOf(kind));
        const bool does = under && answers(g.orders.size() - 1, kind);
        if (does && (pillars || kind == OrderKind::Volley)) {
            if (g.orders.size() != at) { at = g.orders.size(); ++pillar; }
            const Command holding = spear && kind == OrderKind::Charge ? holds(g) : Command{};
            const Vec2 place = Behind(g, kPillars[pillar % 4]);
            g.Put(g.player, place, holding.kind == CommandKind::Brace ? place + holding.direction : g.Lord().position);
            return holding;
        }
        if (does && kind == OrderKind::Charge) {
            if (g.Hero().phase == Phase::Idle) g.Put(g.player, {0, -3.5f}, g.Lord().position);
            return holds(g);
        }
        if (g.Hero().phase == Phase::Brace) return Lower();
        g.Put(g.player, {0, -3.5f}, g.Lord().position);
        return Command{};
    };
    for (int i = 0; i < ticks; ++i) {
        const std::string was = s.State();
        const std::size_t count = s.orders.size();
        s.Go(hero(s));
        out.volleys += Volleys(s);
        if (s.orders.size() > count && count > 0) out.became.push_back({s.orders[count - 1].kind, s.orders[count - 1].became});
        if (s.State() == "genkei_beaten" && was != s.State()) from = s.Now();
        if (was == "genkei_beaten" && was != s.State() && stood) stood->push_back(s.Now() - from);
    }
    return out;
}
void SlowOnes() {
    std::map<OrderKind, int> good;
    std::vector<Tick> stood;
    int all = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        const Answers t = Slow(seed, [](std::size_t, OrderKind) { return true; }, false, 60 * 60, &stood);
        CHECK(t.volleys == 0);                                                                              // never the same pillar twice in a row, and none of the three lanes finds him
        for (const auto& [kind, became] : t.became) { ++all; good[kind] += became == "slow"; CHECK(became != "beaten"); }
    }
    std::printf("  %d orders answered without one: he stands %d times behind a volley, %d times behind a run, %d times behind the bundles\n", all, good[OrderKind::Volley], good[OrderKind::Charge], good[OrderKind::Shield]);
    CHECK(good[OrderKind::Volley] >= 12 && good[OrderKind::Charge] >= 12 && good[OrderKind::Shield] >= 12 && (good[OrderKind::Volley] + good[OrderKind::Charge] + good[OrderKind::Shield]) * 10 >= all * 9);
    for (const Tick ticks : stood) CHECK(ticks >= Ticks("slow_ticks") && ticks <= Ticks("slow_ticks") + 12);
    // A pillar for all three: he stands behind a volley only as long as nothing is owed, and each run and each bundle that finds nobody owes one.
    int stands = 0, others = 0, of = 0;
    for (const bool spear : {false, true}) for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const auto& [kind, became] : Slow(seed, [](std::size_t, OrderKind) { return true; }, true, 60 * 60, nullptr, spear).became) { ++of; stands += became == "slow" && kind == OrderKind::Volley; others += became == "slow" && kind != OrderKind::Volley; }
    std::printf("  a pillar for all of them, with a spear and without: %d of %d\n", stands + others, of);
    CHECK(stands * 5 <= of && others * 20 <= of);
}
// What nobody has answered is owed: a volley or a run that has struck him. The next slow answer pays for one of them and brings nothing; when nothing is owed any more, he stands. Bundles in the
// open need no more than patience, so they pay as well. While two are owed a volley comes twice, the second time from the doors at the sides.
void WhatIsOwed() {
    int right = 0, of = 0, paid = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        int owed = 0;
        std::size_t number = 0;
        for (const auto& [kind, became] : Slow(seed, [](std::size_t at, OrderKind) { return at >= 4; }, false, 60 * 50).became) {
            const bool answered = number++ >= 4 || kind == OrderKind::Shield, stands = answered && owed == 0;
            paid += answered && owed > 0;
            owed = answered ? std::max(owed - 1, 0) : std::min(owed + 1, 4);
            ++of; right += became == (stands ? "slow" : "");
        }
    }
    std::printf("  %d of %d orders end as what is owed says, %d of them pay\n", right, of, paid);
    CHECK(of >= 90 && paid >= 20 && right * 20 >= of * 19);
    int first = 0, second = 0;
    for (const std::uint64_t seed : {4, 5, 6}) {
    Hall s(3, seed);
    std::set<HazardId> known;
    for (int i = 0; i < 60 * 60; ++i) {
        s.Go(InTheOpen(s));
        for (const Hazard& lane : s.Lanes()) if (known.insert(lane.id).second) {
            const bool window = std::any_of(Marks().begin(), Marks().end(), [&](const PointDef& p) { return p.id == "window" && Length(p.at - lane.def.from) < 0.01f; });
            const bool door = std::any_of(Marks().begin(), Marks().end(), [&](const PointDef& p) { return p.id == "attendant" && Length(p.at - lane.def.from) < 0.01f; });
            if (lane.def.warn >= 90) { first += window; CHECK(window); } else { second += door; CHECK(lane.def.warn == 54); }
        }
    }
    }
    CHECK(first >= 18 && second >= 6);
}
// How many of his orders have been beaten in this part (kGenkeiBeaten).
void HasBeaten(Hall& s, int orders) { s.boss.count += (orders - s.boss.count / 65536 % 8) * 65536; }
void Has(Hall& s, int orders) { s.world.TakeBaton(s.player, orders, orders::Nine()); }
// Whoever has none left and meets one of his with his own hands, a pillar, a braced spear or three heavy cuts at a bundle, gets one back: when nothing is owed, and never a second one.
// To wait until they are tired of holding their bundles brings him to a stand as well, and nobody comes for it.
void OneComesBack() {
    enum class Hand { Pillar, Spear, Cuts, Waits };
    struct Case { OrderKind his; Hand hand; int left, owed, then; };
    int tried = 0, opened = 0;
    for (const Case& c : std::vector<Case>{{OrderKind::Volley, Hand::Pillar, 0, 0, 1}, {OrderKind::Volley, Hand::Pillar, 0, 1, 0}, {OrderKind::Volley, Hand::Pillar, 1, 0, 1}, {OrderKind::Volley, Hand::Pillar, 2, 0, 2}, {OrderKind::Volley, Hand::Waits, 0, 0, 0},
            {OrderKind::Charge, Hand::Spear, 0, 0, 1}, {OrderKind::Charge, Hand::Spear, 0, 2, 0}, {OrderKind::Shield, Hand::Waits, 0, 0, 0}, {OrderKind::Shield, Hand::Cuts, 0, 0, 1}}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(3, seed);
        CHECK(Comes(s, c.his, 1));
        Has(s, c.left);
        Owe(s, c.owed);
        int downed = 0;
        const Way hero = [&](Hall& g) {
            Hale(g);
            for (const FighterId id : g.attendants) downed += Gave(g, g.player, id, HitOutcome::PostureBroken, kHeavy);
            const Fighter* man = nullptr;
            for (const FighterId id : g.attendants) if (const Fighter& f = *g.world.Find(id); MoveOf(f) && f.phase != Phase::Recovery && MoveOf(f)->id == (c.his == OrderKind::Charge ? "move_attendant_rush" : "move_attendant_guard")) man = &f;
            if (c.hand == Hand::Pillar) { g.Put(g.player, Behind(g, kPillars[seed % 4]), g.Lord().position); return Command{}; }
            if (c.hand == Hand::Spear && man) return Command{CommandKind::Brace, DefenceAim(g.world, g.player, man->position - g.Hero().position, true), {}};
            if (g.Hero().phase == Phase::Brace) return Lower();
            if (c.hand == Hand::Cuts && man) { if (g.Hero().phase == Phase::Idle) g.Put(g.player, man->position + man->facing * 1.5f, man->position); return Cut(man->position - g.Hero().position, kHeavy); }
            if (g.Hero().phase == Phase::Idle) g.Put(g.player, {0, -3.5f}, g.Lord().position);
            return Command{};
        };
        CHECK(IsOver(s, hero));
        const std::string& became = s.orders.back().became;
        ++tried; opened += downed > 0;
        CHECK((became == "slow") == (c.owed == 0 && !(c.his == OrderKind::Volley && c.hand == Hand::Waits)));
        CHECK(s.world.Orders()->left == c.then);
    }
    std::printf("  %d orders met by hand or not, %d of them with a guard behind a bundle beaten down\n", tried, opened);
    CHECK(tried == 54 && opened == 6);
}
// Whoever has beaten two of his and has none left meets him in person: before each of his next orders he comes with all four cuts and is open behind the fourth, as in the second part. Not for
// whoever has thrown his orders away, and not for whoever still has one.
void ComesHimself() {
    struct Case { int beaten, left; bool comes; };
    for (const Case& c : {Case{2, 0, true}, Case{5, 0, true}, Case{1, 0, false}, Case{0, 0, false}, Case{2, 1, false}}) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(3, seed);
        CHECK(Reach(s, 900, [&] { return s.orders.size() == 1; }, InTheOpen));
        Has(s, c.left);
        const Way hero = [&](Hall& g) { HasBeaten(g, c.beaten); return InTheOpen(g); };
        while (s.orders.size() < 6) if (const std::size_t n = s.orders.size(); !Reach(s, 1200, [&] { return s.orders.size() > n; }, hero)) { CHECK(false); break; }
        for (std::size_t i = 1; i < s.orders.size(); ++i) {                                                 // between one order and the next
            std::vector<std::string> own;
            for (const Swing& one : s.swings) if (one.began > s.orders[i - 1].began && one.began < s.orders[i].began && one.move != kVolley) { own.push_back(one.move); if (one.move == "move_genkei_cut_4") CHECK(one.recovered >= 70); }
            CHECK(own == (c.comes ? std::vector<std::string>{kCutOne, "move_genkei_cut_2", "move_genkei_cut_3", "move_genkei_cut_4"} : std::vector<std::string>{}));
        }
    }
}
// Whoever stands behind a pillar as his lanes go off is hurt by none of the three, whichever pillar it is and wherever they were lit; behind the same one again he is brought out.
void BehindAPillar() {
    int volleys = 0, again = 0, struck = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const Vec2 pillar : kPillars) {
        Hall s(3, seed);
        std::size_t of = 0;
        int hits = 0, number = 0, men = 0;
        for (int i = 0; i < 60 * 50 && number < 3; ++i) {
            const std::size_t count = s.orders.size();
            Hale(s);
            const bool lights = !s.Lanes().empty();
            s.Put(s.player, lights ? Behind(s, pillar) : Vec2{0, -3.5f}, s.Lord().position);
            s.Go();
            if (s.orders.size() > count) { if (of != 0 && s.orders[of - 1].kind == OrderKind::Volley) { ++number; if (number == 1) { CHECK(hits == 0); ++volleys; } else { ++again; struck += hits + men > 0; } } of = s.orders.size(); hits = men = 0; }
            hits += Volleys(s);
            for (const CombatEvent& e : s.world.Events()) men += lights && e.target == s.player && e.damage > 0 && s.IsAttendant(e.attacker);
        }
    }
    std::printf("  %d volleys behind a pillar; %d times behind the same one again, and %d times it did not help\n", volleys, again, struck);
    CHECK(volleys >= 28 && again >= 28 && struck * 10 >= again * 7);
}
// It says so whenever they go round it: before the next volley, when he stands there again already, and in the middle of one. They go for five seconds, one on each side.
void RoundThePillar() {
    int before = 0, during = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const bool stays : {false, true}) {
        Hall s(3, seed);
        std::map<FighterId, Tick> until;
        for (int i = 0; i < 60 * 70; ++i) {
            const bool lit = !s.Lanes().empty();
            Hale(s);
            s.Put(s.player, lit || stays ? Behind(s, kPillars[seed % 4]) : Vec2{0, -3.5f}, s.Lord().position);
            s.Go();
            int sent = 0;
            for (const FighterId id : s.attendants) { const Fighter& man = *s.world.Find(id); if (man.round != 0 && man.roundUntil > until[id]) { ++sent; until[id] = man.roundUntil; CHECK(man.roundUntil - s.Now() >= 299); } }
            if (sent == 0) continue;
            CHECK(s.State() == "genkei_flank");
            const Tick from = s.Now();
            ++(lit ? during : before);
            if (lit) continue;
            CHECK(Reach(s, 60, [&] { return s.State() != "genkei_flank"; }, [&](Hall& g) { Hale(g); g.Put(g.player, Behind(g, kPillars[seed % 4]), g.Lord().position); return Command{}; }));
            CHECK(s.Now() - from >= 30 && s.State() == "genkei_order_volley");
        }
    }
    std::printf("  they were sent round a pillar %d times before a volley and %d times in one\n", before, during);
    CHECK(before >= 12 && during >= 12);
}
// The player calls one of his own by his name, and they stop for sixty ticks: whoever of them is raising his blade lowers it, and nobody begins anew.
void TheyHearNames() {
    int lowered = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Hall s(3, seed);
        const auto raises = [&](FighterId id) { const Fighter& man = *s.world.Find(id); return MoveOf(man) && MoveOf(man)->id == "move_attendant_cut" && man.phase == Phase::Startup; };
        const auto anybody = [&] { return std::any_of(s.attendants.begin(), s.attendants.end(), raises); };
        CHECK(Reach(s, 1200, [&] { return s.attendants.size() == 2 && !Attacking(s.Lord()) && anybody(); }));
        s.Go(orders::Orders(OrderKind::Shield, Normalized(ToLord(s))));
        CHECK(Reach(s, 30, [&] { return s.given == 1; }));
        const bool raised = anybody();
        s.Go();
        if (Attacking(s.Lord())) continue;                                                                 // he speaks himself: then they listen to him in any case
        lowered += raised;
        for (int i = 0; i < Ticks("listens_ticks") - 2; ++i) { s.Go(); CHECK(!anybody()); if (Attacking(s.Lord())) break; }
    }
    CHECK(lowered >= 4);
}
// A blow does not take an order back; but when his posture is gone in the middle of it nothing goes off, and nobody runs.
void TakenBack() {
    int broken = 0, kept = 0, lit = 0;
    for (std::uint64_t seed = 1; seed <= 18; ++seed) for (const bool breaks : {false, true}) {
        Hall s(3, seed);
        CHECK(Reach(s, 3000, [&] { return s.orders.size() == 1 + seed % 3 && s.Now() - s.orders.back().began == 40; }, InTheOpen));
        const OrderKind kind = s.orders.back().kind;
        const Vec2 back = s.Lord().position - s.Lord().facing * 1.2f;
        lit += breaks && !s.Lanes().empty();
        if (breaks) s.world.Break(s.player, s.bossId, 120, kHeavy); else { s.Put(s.player, back, s.Lord().position); s.world.Inflict(s.player, s.bossId, 20, 48, kHeavy); }
        s.Wait(3, {});
        if (breaks) {
            CHECK(s.Lord().phase == Phase::Broken && s.Lanes().empty() && s.State().empty());
            for (int i = 0; i < 110; ++i) { s.Go(); CHECK(Volleys(s) == 0); for (const FighterId id : s.attendants) CHECK(s.world.Find(id)->told == OrderKind::None); }
            ++broken;
        } else {
            CHECK(s.State() == StateOf(kind) && s.Lord().phase == Phase::Startup);
            kept += Reach(s, 100, [&] { return s.Lord().phase == Phase::Active || s.Lord().phase == Phase::Recovery; });
        }
    }
    CHECK(broken == 18 && kept == 18 && lit >= 3);
}
// Whoever of his men lies there long enough gets up before an order. With two of the player's there are six, and never more; and if the third part has been skipped they come in now.
void MenForOrders() {
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(3, seed);
        CHECK(Reach(s, 5, [&] { return s.attendants.size() == 2; }));
        s.Wait(30);
        Fell(s); s.Go();
        const Tick fell = s.Now();
        const auto alone = [](Hall& g) { g.Put(g.player, {0, -3.5f}, g.Lord().position); return Command{}; };
        CHECK(Reach(s, 2000, [&] { return s.State() == "genkei_calls"; }, alone) && s.Now() - fell >= Ticks("order_rise"));
        for (const OrderSeen& one : s.orders) CHECK(one.kind == OrderKind::Volley || one.began < fell);      // as long as nobody is there he has only his gunners
        CHECK(Reach(s, 60, [&] { return s.Standing() == 2; }, alone));
        for (int i = 0; i < 60 * 40; ++i) { s.Go(i % 700 == 100 ? orders::Orders(kKinds[i / 700 % 3], Normalized(ToLord(s))) : Command{}); Hale(s); }
        CHECK(s.given >= 2 && s.bodiesMost == 6 && s.attendants.size() == 2);
    }
    // Whoever lies there when the part begins gets up at once, however short a time he has lain there.
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(2, seed);
        s.Wait(200);
        Fell(s); s.Wait(30);
        CHECK(s.attendants.size() == 2 && s.Standing() == 0);
        s.Body().health = s.Lord().def.maxHealth * 0.39f;
        CHECK(Reach(s, 100, [&] { return s.boss.bossPhase == 3 && s.Standing() == 2; }));
    }
    // The more is owed the better they are when they get up.
    for (const int owed : {0, 2, 4}) for (std::uint64_t seed = 1; seed <= 2; ++seed) {
        Hall s(3, seed);
        s.Wait(60);
        Fell(s); s.Go();
        const Way waits = [&](Hall& g) { Owe(g, owed); g.Put(g.player, {0, -3.5f}, g.Lord().position); return Command{}; };
        CHECK(Reach(s, 2000, [&] { return s.State() == "genkei_calls"; }, waits) && Reach(s, 60, [&] { return s.Standing() == 2; }, waits));
        for (std::size_t i = 0; i < 2; ++i) CHECK(std::fabs(s.Man(i).health - s.Man(i).def.maxHealth * std::min(0.4f + 0.2f * static_cast<float>(owed), 1.0f)) < 1.0f);
    }
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(2, seed);
        s.Wait(static_cast<int>(seed) * 130);
        s.Body().health = s.Lord().def.maxHealth * 0.39f;
        s.Wait(10);
        CHECK(s.boss.bossPhase == 3 && s.attendants.size() == 2 && !s.Pole());                             // they are here already
    }
}

// ---- The fifth part: nothing at all ----------------------------------------------------------------------------------------------------------

const std::set<std::string> kFive{"move_genkei_five_cut", "move_genkei_five_fall", "move_genkei_five_sweep", "move_genkei_five_seize"};
bool Question(const std::string& state) { return state.rfind("genkei_five_", 0) == 0; }

// He puts everything away: no banner, no lane, nobody of his men, and no order any more. It does not matter in what he was interrupted.
void PutsAway() {
    for (const int part : {2, 3}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(part, seed);
        s.Wait(150 + static_cast<int>(seed) * 170);
        CHECK(!s.attendants.empty() || part == 2);
        s.Body().health = s.Lord().def.maxHealth * 0.19f;
        s.heals = false;
        const std::size_t orders = s.orders.size();
        const int planted = s.plantings;
        CHECK(Reach(s, 5, [&] { return s.boss.bossPhase == 4; }, Before(1.6f)));
        const Tick from = s.Now();
        s.Go(Before(1.6f)(s));
        int struck = 0;                                                                                    // and at once: whoever of them was in the middle of a cut lets it be
        CHECK(Reach(s, 400, [&] { for (const CombatEvent& e : s.world.Events()) struck += e.target == s.player && s.IsAttendant(e.attacker); return s.State() == "genkei_alone"; }, Before(1.6f)));
        CHECK(struck == 0 && Volleys(s) == 0);
        const Tick alone = s.Now();
        CHECK(Reach(s, 400, [&] { return Question(s.State()); }, Before(1.4f)) && s.Now() - alone >= 70 && s.Now() - from < 280);          // he takes his time to put it all away, and then he asks
        CHECK(s.boss.bossPhase == 4 && s.Pole() == nullptr && s.Lanes().empty());
        s.heals = true;
        s.Wait(240);
        CHECK(s.Standing() == 0 && s.Lanes().empty());
        for (int i = 0; i < 60 * 40; ++i) { s.Go(Before(1.6f)(s)); CHECK(s.Standing() == 0 && s.Pole() == nullptr && s.Lanes().empty()); }
        CHECK(s.orders.size() == orders && s.plantings == planted);
        std::set<std::string> blows;
        for (const Swing& one : s.swings) if (one.began > s.Now() - 60 * 40) blows.insert(one.move);
        CHECK(blows == kFive);
    }
}
// Each of the four once in every string, in an order that nobody knows beforehand: sixty ticks from one to the next, seventy-five the first time, and fifty-four after the last one.
void FourQuestions() {
    std::set<std::string> orders;
    int strings = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Hall s(4, seed);
        for (int i = 0; i < 60 * 50; ++i) s.Go(Before(1.6f)(s));
        std::vector<Swing> all;
        for (const Swing& one : s.swings) if (kFive.count(one.move) && one.over != 0) all.push_back(one);
        CHECK(all.size() >= 16);
        for (std::size_t at = 0; at + 4 <= all.size(); at += 4) {
            std::set<std::string> once;
            std::string order;
            for (std::size_t i = at; i < at + 4; ++i) { once.insert(all[i].move); order += all[i].move; CHECK("move_" + all[i].state == all[i].move); }
            CHECK(once == kFive);
            orders.insert(order); ++strings;
            if (at > 0) CHECK(all[at].began - all[at - 1].over >= 34);                                      // and a breath between two strings
            for (std::size_t i = at + 1; i < at + 4; ++i) { const Tick apart = all[i].began - all[i - 1].began; CHECK(apart >= (at == 0 ? 75 : 60) && apart <= (at == 0 ? 75 : 60) + 2); }
            const Tick last = all[at + 3].over - all[at + 3].began - all[at + 3].startup - His(all[at + 3].move).active;
            CHECK(last >= Ticks("last_recovery") && last <= Ticks("last_recovery") + 2);
            CHECK(all[at].startup == (at == 0 ? 50 : 40));
        }
    }
    std::printf("  %d strings, %zu orders of the four\n", strings, orders.size());
    CHECK(orders.size() >= 12);
}
// What answers which of the four, and that he is open behind a blow only when it has been answered. A blow that strikes nobody because nobody is there has not been answered.
void WhatAnswers() {
    enum class How { Parries, Guards, Dodges, DodgesFar, Leaves };
    struct Case { const char* move; How how; bool right; };
    const Case cases[] = {{"move_genkei_five_cut", How::Parries, true}, {"move_genkei_five_cut", How::Guards, true}, {"move_genkei_five_cut", How::Dodges, true}, {"move_genkei_five_cut", How::DodgesFar, true}, {"move_genkei_five_cut", How::Leaves, false},
        {"move_genkei_five_fall", How::Parries, true}, {"move_genkei_five_fall", How::Guards, false}, {"move_genkei_five_fall", How::Dodges, true}, {"move_genkei_five_fall", How::Leaves, false},
        {"move_genkei_five_sweep", How::Parries, true}, {"move_genkei_five_sweep", How::Guards, true}, {"move_genkei_five_sweep", How::Dodges, false}, {"move_genkei_five_sweep", How::DodgesFar, false}, {"move_genkei_five_sweep", How::Leaves, false},
        {"move_genkei_five_seize", How::Parries, false}, {"move_genkei_five_seize", How::Guards, false}, {"move_genkei_five_seize", How::Dodges, true}, {"move_genkei_five_seize", How::Leaves, false}};
    for (const Case& one : cases) {
        int tried = 0, right = 0;
        for (std::uint64_t seed = 1; seed <= 2; ++seed) {
            Hall s(4, seed);
            for (int i = 0; i < 60 * 45; ++i) {
                const Fighter& lord = s.Lord();
                const MoveDef* move = MoveOf(lord);
                const bool asks = move && Attacking(lord) && kFive.count(move->id), it = asks && move->id == one.move;
                Command hero;
                if (!asks) { if (s.Hero().phase == Phase::Guard) hero = Lower(); else if (s.Hero().phase == Phase::Idle) s.Put(s.player, Within(lord.position + lord.facing * 1.4f, 0.6f), lord.position); }
                else if (!it || one.how == How::Leaves) s.Put(s.player, Within(lord.position - lord.facing * 6.0f, 0.6f), lord.position);
                else {
                    if (lord.phase == Phase::Startup && lord.phaseTick <= 1) s.Put(s.player, Within(lord.position + lord.facing * 1.4f, 0.6f), lord.position);
                    const int left = lord.phase == Phase::Startup ? lord.action.startup - lord.phaseTick : 0;
                    if (one.how == How::DodgesFar && s.Hero().phase == Phase::Dodge) s.Put(s.player, Within(lord.position - lord.facing * 6.0f, 0.6f), lord.position);
                    else if (one.how == How::Dodges || one.how == How::DodgesFar) { if (left <= 5 && s.Hero().phase == Phase::Idle) hero = Dodge(Side(Normalized(ToLord(s)))); }
                    else if (left <= (one.how == How::Parries ? 5 : 30)) hero = Guard(ToLord(s));
                }
                const int before = Right(s);
                const bool recovers = lord.phase == Phase::Recovery;
                s.Go(hero);
                if (!it || recovers || s.Lord().phase != Phase::Recovery) continue;
                s.Go();                                                                                    // his brain sees it on the tick after
                if (!MoveOf(s.Lord()) || s.Lord().phase != Phase::Recovery) continue;                       // the fourth right one
                ++tried;
                CHECK(s.Lord().action.open == (Right(s) > before));
                right += Right(s) > before;
            }
        }
        if (tried < 6 || right != (one.right ? tried : 0)) std::printf("  %s, %s: right %d times of %d\n", one.move, one.how == How::Parries ? "parried" : one.how == How::Guards ? "blocked" : one.how == How::Dodges ? "dodged" : one.how == How::DodgesFar ? "dodged, far away" : "nobody there", right, tried);
        CHECK(tried >= 6 && right == (one.right ? tried : 0));
    }
}
// He gives nothing away: whoever strikes at him all the time, whatever he asks, strikes his guard, also between two strings and while he puts everything away.
void NothingForMashing() {
    for (const bool heavy : {false, true}) {
        int hits = 0, blocked = 0, between = 0, open = 0;
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            Hall s(4, seed);
            General bot(Mashes5(heavy), seed);
            for (int i = 0; i < 60 * 40; ++i) {
                const bool counts = s.boss.bossPhase == 4 && s.State() != "genkei_asks" && s.State() != "genkei_answered" && s.Lord().phase != Phase::Broken && s.Lord().phase != Phase::Stagger;
                s.Go(bot(s));
                if (!counts) continue;
                const int in = Gave(s, s.player, s.bossId, HitOutcome::Hit), met = Gave(s, s.player, s.bossId, HitOutcome::Blocked);
                hits += in; blocked += met;
                if (s.State() == "genkei_alone" && !MoveOf(s.Lord())) { open += in; between += met; }           // between two strings, and while he puts everything away
            }
        }
        std::printf("  %s in the fifth part: %d blows met his guard, %d got through; between two strings %d and %d\n", heavy ? "heavy blows" : "light blows", blocked, hits, between, open);
        CHECK(blocked >= 30 && hits * 5 <= blocked);
        CHECK(between >= 5 && open * 5 <= between);
    }
}
// All four answered: he stands for a hundred and fifty ticks. Three of them are not enough.
void AllFour() {
    int stands = 0, strings = 0, wrong = 0, of = 0;
    for (const int misses : {-1, 0, 1, 2, 3}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(4, seed);
        General bot(FiveAnswers(), seed);
        int put = -1;
        Tick from = 0;
        bool within = false, broke = false, before = false;
        const Way hero = [&](Hall& g) { const Command c = bot(g); return within && put == misses ? Command{} : c; };
        for (int i = 0; i < 60 * 40; ++i) {
            const std::string was = s.State();
            const std::size_t blows = s.swings.size();
            s.Go(hero(s));
            if (s.swings.size() > blows && kFive.count(s.swings.back().move)) { put = within ? put + 1 : 0; within = true; if (put == 3) (misses < 0 ? strings : of) += 1; }
            if (s.State() == "genkei_alone" || s.State() == "genkei_answered" || s.State() == "genkei_asks") within = false;
            if (s.State() == "genkei_answered" && was != s.State()) { (misses < 0 ? stands : wrong) += 1; from = s.Now(); CHECK(s.Lord().phase == Phase::Stagger); }
            before = broke;
            broke = s.State() == "genkei_answered" && (broke || s.Lord().phase == Phase::Broken || Gave(s, s.player, s.bossId, HitOutcome::PostureBroken));
            if (was == "genkei_answered" && was != s.State() && s.Lord().phase != Phase::Broken) CHECK(s.Now() - from >= Ticks("answered_ticks") && s.Now() - from <= Ticks("answered_ticks") + (before ? 130 : 40));          // every blow holds him a little longer, and his posture may go
        }
    }
    std::printf("  all four answered in %d of %d strings; with one of them left out he stood %d times in %d\n", stands, strings, wrong, of);
    CHECK(strings >= 20 && stands * 2 >= strings && of >= 100 && wrong * 10 <= of);                         // the program is caught in the middle of its own cut now and then, and its dodge outlasts what it leaves out
}
// Whoever has been where his son stands is asked once, after the first string, for three hundred ticks in which he does nothing. A blow ends it. Nobody else is asked at all.
void HeAsks() {
    BossDef silent = Def();
    for (auto& [name, value] : silent.tuning) if (name == "asks_ticks") value = 0;                          // what BossFor makes of him for everybody else, see test_ch5_ground
    for (const bool strikes : {false, true}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Hall s(4, seed);
        CHECK(Reach(s, 2400, [&] { return s.State() == "genkei_asks"; }, Before(1.6f)));
        CHECK(s.Swung("move_genkei_five_cut") == 1 && s.Swung("move_genkei_five_seize") == 1);              // the first string is over
        const std::size_t blows = s.swings.size();
        const Tick from = s.Now();
        CHECK(Reach(s, 400, [&] { return s.State() != "genkei_asks"; }, [&](Hall& g) { return strikes && g.Now() - from > 60 ? Assault(g, g.Lord(), Kit(Rank::Hatamoto).light) : Command{}; }));
        CHECK(s.swings.size() == blows);
        if (strikes) CHECK(s.Now() - from < 160); else CHECK(std::abs(s.Now() - from - Ticks("asks_ticks")) <= 2);
        for (int i = 0; i < 60 * 40; ++i) { s.Go(Before(1.6f)(s)); CHECK(s.State() != "genkei_asks"); }
        CHECK(s.swings.size() > blows + 8);
        Hall t(4, seed, silent);
        for (int i = 0; i < 60 * 40; ++i) { t.Go(Before(1.6f)(t)); CHECK(t.State() != "genkei_asks"); }
    }
}
// Whoever keeps a pillar between them all the time is asked all the same.
void AsksAnyway() {
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Hall s(4, seed);
        for (int i = 0; i < 60 * 40; ++i) {
            const Vec2 pillar = kPillars[seed % 4], away = Normalized(pillar - s.Lord().position);
            s.Put(s.player, pillar + away * (kPillar + 0.45f), s.Lord().position);
            s.Go();
        }
        int put = 0;
        for (const std::string& move : kFive) put += s.Swung(move);
        CHECK(put >= 16);
    }
}

// ---- Between the parts --------------------------------------------------------------------------------------------------------------------------

// Every question is asked anew: what his posture had suffered is forgotten when a part begins, and his banner and his men belong to theirs.
void Anew() {
    for (int part = 0; part < 4; ++part) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Hall s(part, seed);
        s.Wait(static_cast<int>(seed) * 97);
        s.Body().posture = 300;
        s.Body().health = s.Lord().def.maxHealth * (Def().phases[static_cast<std::size_t>(part) + 1].healthBelow - 0.01f);
        CHECK(Reach(s, 300, [&] { return s.boss.bossPhase == part + 1 && s.Lord().posture < 60; }));
        s.Wait(120);
        CHECK(part == 1 || s.Pole() == nullptr);
    }
}
// What belongs to one part ends with it: his slow feet behind the spear, that he counts keys, the guard and the thick skin of his circle, and how quickly he turns there and where he gives orders.
void Forgets() {
    const float ever = Def().fighter.turnDegreesPerSecond;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (int part = 0; part < 4; ++part) {
        Hall s(part, seed);
        const auto held = [&] {
            const Fighter& lord = s.Lord();
            const float pace = lord.def.turnDegreesPerSecond;
            return part == 0 ? pace == Number("brace_turn") : part == 1 ? lord.reading.window > 0 : part == 2 ? lord.postureTaken < 1 && pace == Number("watch_turn") && MoveNamed(lord.def, kCutOne).keepsGuard && MoveNamed(lord.def, "move_genkei_plant").keepsGuard : pace == Number("watch_turn");
        };
        CHECK(Reach(s, 1500, held, Before(1.6f)));
        s.Body().health = s.Lord().def.maxHealth * (Def().phases[static_cast<std::size_t>(part) + 1].healthBelow - 0.01f);
        CHECK(Reach(s, 300, [&] { return s.boss.bossPhase == part + 1; }));
        s.Go();
        for (int i = 0; i < 400 && s.boss.bossPhase == part + 1; ++i) {
            const Fighter& lord = s.Lord();
            const bool circle = s.Pole() != nullptr;
            CHECK(part == 0 || lord.reading.window == 0);
            CHECK(circle || lord.postureTaken == 1);
            CHECK(circle || (!MoveNamed(lord.def, kCutOne).keepsGuard && !MoveNamed(lord.def, "move_genkei_cut_2").keepsGuard && !MoveNamed(lord.def, "move_genkei_plant").keepsGuard));
            CHECK(circle || lord.def.turnDegreesPerSecond == (part == 2 ? Number("watch_turn") : ever));
            s.Go(Before(1.6f)(s));
        }
    }
}
// One blow takes him past two or three parts, at any moment: he comes to the last one all the same, nothing of the others is left, and the fight can be won.
void Skips() {
    for (std::uint64_t seed = 1; seed <= 32; ++seed) {
        Hall s(static_cast<int>(seed % 4), seed);
        s.heals = false;
        s.Wait(60 + static_cast<int>(seed) * 23);
        s.world.Inflict(s.player, s.bossId, s.Lord().health - s.Lord().def.maxHealth * 0.19f, 0, kKatana);
        s.Wait(6);
        CHECK(s.boss.bossPhase == 4);
        s.Wait(300);
        CHECK(s.Pole() == nullptr && s.Lanes().empty() && s.Standing() == 0);
        CHECK(Reach(s, 900, [&] { return Question(s.State()); }, Before(1.6f)));
        s.world.Inflict(s.player, s.bossId, 5000, 0, kKatana); s.Go({});
        CHECK(s.Down());
    }
}
// When he falls in the middle of anything, nothing goes off after him: no lane and no state.
void Falls() {
    for (int part = 0; part < 5; ++part) for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Hall s(part, seed);
        s.Wait(40 + static_cast<int>(seed) * 131, {});
        s.heals = false;
        s.world.Inflict(s.player, s.bossId, 5000, 0, kKatana);
        s.Wait(2);
        CHECK(s.Down() && s.State().empty() && s.Lanes().empty());
        const float lost = s.Lasted();
        for (int i = 0; i < 300; ++i) { s.Go(); CHECK(Volleys(s) == 0 && s.State().empty()); }
        CHECK(s.Lasted() - lost < 120);                                                                    // his men stand there still, until the engine ends the room
    }
}
// A room without a mark and without a pillar: he plants and shoots all the same.
void WithoutMarks() {
    Hall s(2, 3, Def(), false);
    CHECK(Reach(s, 1200, [&] { return s.Pole() != nullptr; }));
    Hall t(3, 3, Def(), false);
    int lanes = 0;
    for (int i = 0; i < 60 * 60; ++i) { t.Go(InTheOpen(t)); lanes += !t.Lanes().empty(); }
    CHECK(t.orders.size() >= 6 && lanes > 60);
    Hall u(1, 3, Def(), false);
    u.Wait(1200);
    CHECK(!u.swings.empty());
}

// ---- Whole fights ---------------------------------------------------------------------------------------------------------------------------------

constexpr int kPeople = 9;
Habits Person(int i) {
    const Habits people[kPeople] = {FiveAnswers(), Reacts(SlowAnswers()), FirstTime(), Reacts(IgnoresBanner()), Reacts(AlwaysPillar()), Reacts(Hides()), NoMechanic(), Reacts(PlantsOwn()), Reacts(Lures())};
    return people[i];
}
// Never more than six bodies, nobody of his own is struck by his blade or his lanes, every state is one that ARCHITECTURE.md 14.1 knows, and only one kind of blow in the first ten seconds of a part.
void Watched(int part) {
    const Habits habits = Person(part);
    std::set<std::string> heard;
    long steps = 0;
    int orders = 0, calls = 0, most = 0;
    for (std::uint64_t seed = 1; seed <= (kSlowBuild ? 2u : 25u); ++seed) {
        Kitted kit = Prepared(seed + 700);
        Tower s(seed + 700, kit.hero);
        BoonEffects effects(Five().content, kit.run);
        effects.EnterRoom(s.world, s.player);
        General bot(habits, seed);
        int now = -1;
        Tick began = 0;
        std::set<std::string> kinds;
        for (int i = 0; i < 60 * 240 && !s.Down() && s.Hero().phase != Phase::Dead; ++i) {
            s.Step(bot(s));
            ++steps;
            CHECK(s.Bodies() <= 6);
            CHECK(s.attendants.size() <= 2);
            if (s.boss.bossPhase != now) { now = s.boss.bossPhase; began = s.world.Now(); kinds.clear(); }
            const MoveDef* move = MoveOf(s.Lord());
            if (move && s.Lord().phase == Phase::Startup && s.Lord().phaseTick == 0 && s.world.Now() - began < Ticks("learn_ticks")) kinds.insert(move->id.substr(0, move->id.find_last_not_of("_1234567890") + 1));
            for (const std::string& kind : kinds) {                                                       // in the second part his answer to three alike belongs to it, and his banner to the third
                const bool cuts = kind == "move_genkei_cut", five = Question(kind.substr(5)), order = kind == kVolley || kind == kRush || kind == kShields;
                CHECK(now == 0 ? kind == "move_genkei_thrust" : now == 1 ? cuts || kind == "move_genkei_answer" : now == 2 ? cuts || kind == "move_genkei_plant" : now == 3 ? order : five);
            }
            for (const CombatEvent& e : s.world.Events()) if (e.attacker >= 0 && e.target >= 0 && e.attacker != e.target && e.damage > 0) CHECK(s.world.Find(e.attacker)->team != s.world.Find(e.target)->team);
        }
        orders += static_cast<int>(s.orders.size()); calls += s.called; most = std::max(most, s.bodiesMost);
        heard.insert(s.heard.begin(), s.heard.end());
    }
    std::printf("  %-38s %ld ticks, %d orders, his men raised %d times, at most %d bodies\n", habits.name, steps, orders, calls, most);
    const std::set<std::string> all{"", "genkei_brace", "genkei_charge", "genkei_stuck", "genkei_open", "genkei_draw", "genkei_reads", "genkei_read", "genkei_banner", "genkei_pole", "genkei_men", "genkei_calls",
        "genkei_order_volley", "genkei_order_charge", "genkei_order_shield", "genkei_beaten", "genkei_flank", "genkei_alone", "genkei_five_cut", "genkei_five_fall", "genkei_five_sweep", "genkei_five_seize", "genkei_answered", "genkei_asks"};
    for (const std::string& state : heard) if (all.count(state) == 0) { std::printf("  a state that nobody knows: %s\n", state.c_str()); CHECK(false); }
}
std::uint64_t Trace(std::uint64_t seed, const Habits& habits) {
    Kitted kit = Prepared(seed);
    Tower s(seed, kit.hero);
    BoonEffects effects(Five().content, kit.run);
    effects.EnterRoom(s.world, s.player);
    General bot(habits, seed);
    Hash hash;
    for (int i = 0; i < 60 * 90 && !s.Down() && s.Hero().phase != Phase::Dead; ++i) {
        s.Step(bot(s));
        for (const Fighter& f : s.world.Fighters()) { hash.Add(f.position); hash.Add(f.facing); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina); hash.Add(static_cast<std::int32_t>(f.phase)); }
        hash.Add(s.boss.mechanicState);
    }
    return hash.value;
}
void Same() {
    std::set<std::uint64_t> different;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const Habits& habits : {FiveAnswers(), FirstTime(), Hides()}) {
        const std::uint64_t one = Trace(seed, habits);
        CHECK(one == Trace(seed, habits));
        different.insert(one);
    }
    CHECK(different.size() == 24);
}

constexpr int kFights = kSlowBuild ? 4 : 200;
constexpr float kPaper = 20 + 20 + 20 + 20 + 15;                // seconds, DESIGN.md 4.4
const Tally& Answer() { static const Tally t = Fight(As(FiveAnswers()), 1, kFights); return t; }

void WholeAnswer() {
    const Tally& t = Answer();
    Show("the answer: FiveAnswers", t);
    ShowWhy(t);
    if (kSlowBuild) return;
    CHECK(t.Rate() >= 0.8f && t.endless == 0);
    CHECK(t.Won() >= kPaper * 0.7f && t.Won() <= kPaper * 1.3f);
    CHECK(t.cut >= t.fights && t.beaten * 2 >= t.fights && t.answered * 2 >= t.fights);                   // it wins by his rules and not beside them
    for (std::size_t i = 0; i < kParts; ++i) CHECK(t.partSeconds[i] <= 0.4f * t.won && t.partSeconds[i] >= 5.0f * static_cast<float>(t.wins));          // no part is the whole of it, and none is nothing
}
void PartAnswer(int part, bool boons) {
    const Tally t = Fight(As(FiveAnswers()), 1, kFights, {part, boons});
    Show("  part " + std::to_string(part + 1) + (boons ? "" : ", without a boon"), t);
    if (!kSlowBuild) CHECK(t.Rate() >= (boons ? 0.9f : 0.8f) && (!boons || t.Lost() < 35));              // no part asks for a boon
}
void Others(const Habits& habits) {
    const Tally t = Fight(As(habits), 1, kFights);
    Show(std::string(habits.name) + ", " + habits.eyes.name, t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.8f && t.endless == 0);
}
void OneTrick(const char* name, Command (*bot)(Tower&)) {
    const Tally t = Fight(Later(bot), 1, kSlowBuild ? kFights : 200);
    Show(std::string("only ") + name, t);
    CHECK(kSlowBuild || t.wins * 20 <= t.fights);
}
// None of what is new in a part: it wins at least one fight in ten, no more than four, and it needs half as long again.
void Slowly(const Habits& habits) {
    const Tally t = Fight(As(habits), 1, kSlowBuild ? kFights : 600), &answer = Answer();
    Show(std::string(habits.name) + ", " + habits.eyes.name, t);
    ShowWhy(t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.1f && t.Rate() <= 0.4f && t.Won() >= 1.4f * answer.Won() && t.endless * 100 <= t.fights);
}
void FirstMeeting() {
    const Tally t = Fight(As(FirstTime()), 1, kSlowBuild ? 8 : 1600);
    Show("the first meeting", t);
    ShowWhy(t);
    CHECK(t.endless == 0);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.25f && t.Rate() <= 0.4f);
}
void Meetings() {
    float rate[7] = {};
    for (const int number : {1, 2, 3, 4, 6}) {
        const Tally t = Fight(As(Meeting(number)), 20001, 20000 + (kSlowBuild ? 3 : 300));
        Show("meeting " + std::to_string(number), t);
        CHECK(t.endless == 0);
        rate[number] = t.Rate();
    }
    if (!kSlowBuild) CHECK(rate[1] >= 0.18f && rate[1] <= 0.45f && rate[2] > rate[1] && rate[3] > rate[2] && rate[4] > rate[3] && rate[6] >= 0.8f);
}
// Everything right but the one question: a tenth of the fights at most.
void Ignored(const Habits& habits, int fights = 400) {
    const Tally t = Fight(As(habits), 1, kSlowBuild ? kFights : fights);
    Show(std::string(habits.name) + ", " + habits.eyes.name, t);
    CHECK(kSlowBuild || (t.wins * 10 <= t.fights && t.endless * 50 <= t.fights));
}
// Those who have found a way that is not one of his questions: a tenth of the fights at most.
void NoWayRound(const Habits& habits, int fights = 400) { Ignored(habits, fights); Ignored(Reacts(habits), fights); }
// One and the same order against all of his, or any: that may be worth as much as the slow answers, and no more.
void SameOrder(const Habits& habits) {
    for (const Habits& one : {habits, Reacts(habits)}) {
        const Tally t = Fight(As(one), 1, kSlowBuild ? kFights : 400);
        Show(std::string(one.name) + ", " + one.eyes.name, t);
        CHECK(kSlowBuild || (t.Rate() <= 0.4f && t.endless * 50 <= t.fights));
    }
}
// Everything right, and no order at all: pillar, spear and patience. That is the slow answer to one part, and costs time and blood.
void NoOrders() {
    for (const Habits& one : {GivesNone(), Reacts(GivesNone())}) {
        const Tally t = Fight(As(one), 1, kSlowBuild ? kFights : 400);
        Show(std::string(one.name) + ", " + one.eyes.name, t);
        CHECK(kSlowBuild || (t.Rate() <= 0.6f && t.partSeconds[3] >= 2.0f * static_cast<float>(t.wins) * Answer().partSeconds[3] / static_cast<float>(Answer().wins)));
    }
}
// One key for all four costs a whole fight what the right answers do not cost: the one that cannot be parried strikes him each time. For somebody who sees all this for the first time it is far too much.
void ParryThemAll() {
    for (const Habits& one : {ParriesAll(), Reacts(ParriesAll())}) {
        const Tally t = Fight(As(one), 1, kSlowBuild ? kFights : 400);
        Show(std::string(one.name) + ", " + one.eyes.name, t);
        CHECK(kSlowBuild || t.partLost[4] >= 25.0f * static_cast<float>(t.fights));
    }
    Habits first = FirstTime();
    first.sees5 = false;
    const Tally t = Fight(As(first), 1, kSlowBuild ? kFights : 800);
    Show("the first meeting, parries all four", t);
    CHECK(kSlowBuild || t.Rate() <= 0.15f);
    CHECK(kSlowBuild || Answer().partLost[4] <= 5.0f * static_cast<float>(Answer().fights));
}
// He has three orders in the fourth part, whatever he has done before (DESIGN.md 2.6). To spend one in each of the first three is therefore no mistake, and nobody has to know it: all in all it stays
// in the band of a first meeting, and the best plan does not leave it by much.
void SpentEarly() {
    const OrderKind v = OrderKind::Volley, c = OrderKind::Charge, d = OrderKind::Shield;
    float sum = 0;
    int plans = 0;
    for (const auto& plan : std::vector<std::array<OrderKind, 3>>{{v, v, v}, {c, c, c}, {d, d, d}, {v, d, c}, {c, v, d}}) {
        const Tally t = Fight(As(Spends(plan[0], plan[1], plan[2])), 1, kSlowBuild ? 2 : 800);
        std::string name = "the first meeting, spends";
        for (const OrderKind one : plan) name += one == v ? " volley" : one == c ? " charge" : " shields";
        Show(name, t);
        CHECK(kSlowBuild || (t.Rate() >= 0.25f && t.Rate() <= 0.45f));
        sum += t.Rate();
        ++plans;
    }
    std::printf("  spent early, all in all: %.1f%%\n", static_cast<double>(sum * 100 / static_cast<float>(plans)));
    CHECK(kSlowBuild || (sum >= 0.25f * static_cast<float>(plans) && sum <= 0.4f * static_cast<float>(plans)));
}
// And whoever answers nothing with them: he presses for the bundles whenever his hands are free, as long as there is a fourth part to come. With the three orders that the door gives him it stays under
// the line of every single plan. With six it would be 60 of 100, so nobody may bring more than three.
struct Bundles {
    General man;
    explicit Bundles(std::uint64_t seed) : man(FirstTime(), seed) {}
    Command operator()(Tower& s) {
        const Fighter& me = s.Hero(); int soonest = 1000;
        for (const Fighter& f : s.world.Fighters()) if (f.team != Team::Player && InFight(f) && Attacking(f)) if (const int eta = Eta(s, f); eta >= 0) soonest = std::min(soonest, eta);
        if (s.Part() < 3 && me.phase == Phase::Idle && soonest > 26 && s.world.WhyNot(s.player, OrderKind::Shield) == OrderBar::None) s.world.Submit(s.player, orders::Orders(OrderKind::Shield, Normalized(s.Lord().position - me.position)));
        return man(s);
    }
};
void BundledUp() {
    const Tally t = Fight([](std::uint64_t seed) { return Bundles(seed); }, 1, kSlowBuild ? 2 : 1600);
    Show("the first meeting, shields whenever he can", t);
    CHECK(kSlowBuild || t.Rate() <= 0.45f);
}
// Whoever has fallen behind with his answers comes out of it again: with slow ones only, and a hero who cannot die, the fourth and fifth part are over within seven minutes in four of five fights.
// 200 fights lie here: among 6000 it is 16 of 100, and the first 200 say 22.
void ComesOutAgain(const Habits& one) {
    const Tally t = Fight(As(one), 1, kSlowBuild ? kFights : 800, {3, true, 420, nullptr, {}, 3, 1e5f});
    Show(std::string("cannot die: ") + one.name + ", " + one.eyes.name, t);
    CHECK(kSlowBuild || t.endless * 5 <= t.fights);
}
// Behind the four pillars for seven minutes: he is fetched there.
void Hidden(const Habits& habits) {
    const Tally t = Fight(As(habits), 1, kFights);
    Show(std::string(habits.name) + ", " + habits.eyes.name, t);
    ShowWhy(t);
    CHECK(kSlowBuild || t.endless * 10 <= t.fights);
}
void AddWithNeeds(const std::string& id, std::vector<std::string>& all) {
    if (std::find(all.begin(), all.end(), id) != all.end()) return;
    for (const std::string& need : Boon(Five().content, id).requires_) AddWithNeeds(need, all);
    all.push_back(id);
}
// No boon answers one of his questions in place of the player, whatever else he has found on his way. The best of them may help one in four, all together one in ten.
void WithBoons(const Habits& habits, const std::vector<std::vector<std::string>>& bags, int fights) {
    int wins = 0;
    std::vector<std::pair<int, std::string>> each;
    std::set<std::vector<std::string>> asked;
    for (const std::vector<std::string>& bag : bags) {
        Trial trial;
        for (const std::string& id : bag) AddWithNeeds(id, trial.extra);
        std::vector<std::string> sorted = trial.extra;
        std::sort(sorted.begin(), sorted.end());
        if (!asked.insert(sorted).second) continue;                                                      // the same in another order
        const Tally t = Fight(As(habits), 5001, 5000 + fights, trial);
        wins += t.wins;
        std::string names;
        for (const std::string& id : trial.extra) names += " " + id.substr(5);
        each.push_back({t.wins, names});
    }
    std::stable_sort(each.begin(), each.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    const int all = fights * static_cast<int>(asked.size());
    std::printf("  %s, with %zu bags of boons: %d of %d won; the best:", habits.name, asked.size(), wins, all);
    for (std::size_t i = 0; i < std::min<std::size_t>(each.size(), 4); ++i) std::printf("%s %d,", each[i].second.c_str(), each[i].first);
    std::printf(" of %d\n", fights);
    CHECK(!asked.empty() && (kSlowBuild || (wins * 10 <= all && each[0].first * 4 <= fights)));
}
void EveryBoon(const Habits& habits, int part, int parts) {
    std::vector<std::vector<std::string>> bags;
    int at = 0;
    for (const BoonDef& boon : Five().content.boons) if (at++ % parts == part) bags.push_back({boon.id});
    WithBoons(habits, bags, kSlowBuild ? 1 : 60);
}
// As in test_boss_higaki.cpp: those that strike without him, and 借刃 beside them.
void Pairs(const Habits& habits, int part) {
    const std::vector<std::string> alone{"boon_shadow_stitch", "boon_brace_shock", "boon_corpse_fire", "boon_shared_wound"};
    std::vector<std::vector<std::string>> bags;
    if (part == 0) { bags.push_back({"boon_afterimage", "boon_shadow_stitch"}); for (std::size_t i = 0; i < alone.size(); ++i) for (std::size_t k = i + 1; k < alone.size(); ++k) bags.push_back({alone[i], alone[k]}); }
    else for (const std::string& id : alone) bags.push_back({"boon_moon_debt", id});
    WithBoons(habits, bags, kSlowBuild ? 1 : 120);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    std::vector<std::function<void()>> jobs{Numbers, HisStance, RoundHisSide, HisRun, RunsAtWhoStaysAway, ThreeAlike, FourCuts, Follows, Wider, CutDown, MetByTheOther, Shut, Sooner, Turns, DrawnOut, HisMen,
        HisBack, Refill, ChargeFirst, ThreeOrders, WhichBeatsWhich, WrongOrder, ByLuck, Unhurt, SoonerOrders, SecondVolley, TheirVolley, DrivesOff, SlowOnes, WhatIsOwed, OneComesBack, ComesHimself, BehindAPillar, LanesFollow, RoundThePillar, TheyHearNames, TakenBack, MenForOrders,
        PutsAway, FourQuestions, WhatAnswers, NothingForMashing, AllFour, HeAsks, AsksAnyway, Anew, Forgets, Skips, Falls, WithoutMarks, Same,
        WholeAnswer, [] { Others(Reacts(FiveAnswers())); }, [] { Others(PlantsOwn()); Others(Reacts(PlantsOwn())); }, [] { Slowly(SlowAnswers()); }, [] { Slowly(Reacts(SlowAnswers())); }, FirstMeeting, SpentEarly, Meetings,
        [] { OneTrick("dodge", OnlyDodge); OneTrick("guard", OnlyGuard); OneTrick("back away", OnlyBack); }, [] { OneTrick("strike", OnlyMash); OneTrick("strike hard", OnlyHeavy); OneTrick("thrust", OnlyThrust); },
        [] { OneTrick("brace", OnlyBrace); OneTrick("parry", OnlyParry); OneTrick("plant and stand", OnlyPlants); },
        [] { NoWayRound(IgnoresBanner()); }, [] { NoWayRound(MenBeforePole(), 1200); }, [] { NoWayRound(AlwaysPillar()); }, [] { NoWayRound(CutsBacks()); }, [] { NoWayRound(GoesThrough()); },
        [] { NoWayRound(Mashes5(false)); }, [] { NoWayRound(Mashes5(true)); }, [] { NoWayRound(IgnoresFour(false)); }, [] { NoWayRound(IgnoresFour(true)); }, ParryThemAll, NoOrders, [] { ComesOutAgain(SlowAnswers()); }, [] { ComesOutAgain(Reacts(SlowAnswers())); },
        [] { SameOrder(AlwaysSame(OrderKind::Volley)); }, [] { SameOrder(AlwaysSame(OrderKind::Charge)); }, [] { SameOrder(AlwaysSame(OrderKind::Shield)); }, [] { SameOrder(Guesses()); },
        [] { Hidden(Hides()); Hidden(Reacts(Hides())); Hidden(Sees(Hides())); }};
    for (int part = 0; part < kPeople; ++part) jobs.push_back([part] { Watched(part); });
    for (int part = 0; part < static_cast<int>(kParts); ++part) jobs.push_back([part] { PartAnswer(part, true); PartAnswer(part, false); });
    for (int part = 0; part < 4; ++part) for (const bool banner : {true, false}) jobs.push_back([part, banner] { EveryBoon(Reacts(banner ? IgnoresBanner() : AlwaysPillar()), part, 4); });
    for (int part = 0; part < 2; ++part) for (const bool banner : {true, false}) jobs.push_back([part, banner] { Pairs(Reacts(banner ? IgnoresBanner() : AlwaysPillar()), part); });
    jobs.push_back(BundledUp);
    for (int job = 0; job < static_cast<int>(jobs.size()); ++job) if (shard.Owns(job)) jobs[static_cast<std::size_t>(job)]();
    return Report("boss_genkei");
}
