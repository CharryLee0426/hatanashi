// Higaki and the banner of the field: his runs and what stops them, the banner in his hands, his spear between two blows, the last phase; and whole fights.
// DESIGN.md 4.3 and 4.5. What the banner itself does is in test_field, and the way through the chapter to him in test_ch4_walk.
// The fights at the end prove that his rules can be answered and cannot be got round. They say nothing about how the fight feels.
// Shards: 60
#include "BotsHigaki.h"
#include "Hash.h"
using namespace higaki;

namespace {

// The build with the sanitizers looks for errors of memory in fewer fights and proves no rate; the other one does.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_HIGAKI_SLOW 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define HATA_HIGAKI_SLOW 1
#endif
#if defined(HATA_HIGAKI_SLOW)
constexpr bool kSlowBuild = true;
#else
constexpr bool kSlowBuild = false;
#endif

// ---- Tools ----------------------------------------------------------------------------------------------------------------------------

const std::string kCharge = "move_higaki_charge", kCut1 = "move_higaki_cut_1", kCut2 = "move_higaki_cut_2";
const std::string kKatana = "move_player_katana_1", kHeavy = "move_player_katana_heavy";

// A hero who outlives any test: neither health nor breath nor posture ever runs out.
const FighterDef& Lasting() { static const FighterDef hero = [] { FighterDef h = Hero(1e6f); h.maxPosture = h.maxStamina = 1e6f; return h; }(); return hero; }
struct Swing { std::string move; Tick began = 0, over = 0; int startup = 0, recovered = 0; int planted = 0; bool sheltered = false, stayed = false; float damage = 0; std::string state = {}; };       // recovered: ticks of its recovery; sheltered: begun in his circle; stayed: and ended there
struct Grass : Meadow {
    std::vector<Swing> swings;
    explicit Grass(int phase = 0, std::uint64_t seed = 1, const BossDef& def = Def(), bool marks = true) : Meadow(seed, Lasting(), def, marks) {
        if (phase == 0) return;
        Set(phase, 0.98f);
    }
    Fighter& Me() { return *world.FindMutable(player); }
    Fighter& Body() { return *world.FindMutable(bossId); }
    const std::string& State() const { return boss.mechanicState; }
    Tick Now() const { return world.Now(); }
    void Put(FighterId id, Vec2 at, Vec2 looksAt) { world.SetTransform(id, at, Normalized(looksAt - at)); }
    float Lasted() const { return Lasting().maxHealth - Hero().health; }                                  // what the hero has lost
    // Whatever he loses, he stays in this phase.
    void Heal() { Body().health = std::max(Body().health, bossDef.fighter.maxHealth * bossDef.phases[static_cast<std::size_t>(boss.bossPhase)].healthBelow * 0.98f); }
    bool InCircle(Vec2 at) const { return Field().prop != 0 && Field().owner == FieldOwner::Enemy && Length(at - Field().at) <= Field().circle; }
    void Go(const Command& hero) {
        Step(hero);
        const Fighter& lord = Lord();
        if (Attacking(lord) && (swings.empty() || at_ != lord.action.swing)) { at_ = lord.action.swing; swings.push_back({MoveOf(lord)->id, Now(), 0, lord.action.startup, 0, plantings, InCircle(lord.position), false, MoveOf(lord)->damage, State()}); }
        if (!swings.empty() && swings.back().over == 0 && at_ == lord.action.swing) {
            if (lord.phase == Phase::Active) swings.back().stayed = InCircle(lord.position);
            if (lord.phase == Phase::Recovery) swings.back().recovered += lord.hitstop == 0;
            else if (lord.phase != Phase::Startup && lord.phase != Phase::Active) swings.back().over = Now();
        }
    }
private:
    int at_ = -1;
};
using Way = std::function<Command(Grass&)>;
Command Still(Grass&) { return {}; }
// Runs until it holds after a step; false when that takes longer than `limit`.
template <class Until> bool Reach(Grass& s, int limit, const Until& until, const Way& hero = Still) { for (int i = 0; i < limit; ++i) { s.Go(hero(s)); if (until()) return true; } return false; }
const MoveDef& His(const std::string& id) { return MoveNamed(Def().fighter, id); }
Vec2 ToLord(const Grass& s) { return s.Lord().position - s.Hero().position; }

// Always on the other side of the horse from him, as near to it as one can stand; and somewhere beside him.
Command BehindTheHorse(Grass& g) { g.Put(g.player, kHorseAt + Normalized(kHorseAt - g.Lord().position) * 1.7f, g.Lord().position); return Command{}; }
int Things(const Meadow& s) { int things = 0; for (const Charge& run : s.runs) things += run.thing; return things; }

// Out of the way of a run at the last moment, and otherwise on the other side of the field from him, never near the banner. He never strikes.
Command Matador(Grass& s) {
    const Fighter &lord = s.Lord(), &me = s.Hero();
    if (me.phase != Phase::Idle) return {};
    const MoveDef* move = MoveOf(lord);
    if (move && move->id == kCharge && Attacking(lord)) return lord.phase == Phase::Active && Length(ToLord(s)) < 3.4f ? Dodge(AwayFromLine(s, lord)) : Command{};
    Vec2 spot{lord.position.x > 0 ? -6.0f : 6.0f, 3.2f};
    const Vec2 way = spot - me.position, pole = s.Field().at - me.position;
    if (Length(way) < 0.4f) return {};
    return Run(Length(pole) < 3.4f && Dot(pole, way) > 0 ? Side(Normalized(pole)) * (Side(pole).x * way.x + Side(pole).y * way.y > 0 ? 1.0f : -1.0f) : Normalized(way));
}

// The numbers of DESIGN.md 4.3, once more: the tests below measure him against his data, and this one the data against the document.
void Numbers() {
    const std::map<std::string, int> ticks{{"run_gap", 40}, {"halt_ticks", 150}, {"hunt_halt", 20}, {"stopped_ticks", 110}, {"tired_ticks", 96}, {"breath_ticks", 90}, {"stands_ticks", 480}, {"fall_ticks", 60}, {"lure_ticks", 90}, {"hunt_ticks", 240}, {"stays_ticks", 300},
        {"runs", 3}, {"men_most", 4}, {"string_most", 4}, {"circle", 5}, {"circle_step", 1}, {"circle_most", 8}, {"circle_regen", 28}, {"circle_harder", 4}, {"widest_heals", 4}, {"fall_posture", 60}};
    for (const auto& [name, value] : ticks) if (Number(name.c_str()) != static_cast<float>(value)) { std::printf("  %s is %.2f\n", name.c_str(), static_cast<double>(Number(name.c_str()))); CHECK(false); }
    const std::map<std::string, std::array<float, 2>> costs{{kCharge, {34, 50}}, {kCut1, {13, 20}}, {kCut2, {13, 20}}, {"move_higaki_sweep", {16, 32}}, {"move_higaki_fall", {24, 46}}, {"move_higaki_shoulder", {10, 24}}};
    for (const auto& [id, cost] : costs) CHECK(His(id).damage == cost[0] && His(id).postureDamage == cost[1]);
    for (const MoveDef& m : Def().fighter.moves) CHECK(m.push == (m.id == kCharge ? 2.5f : m.id == "move_higaki_shoulder" ? 1.2f : 0.0f));
    CHECK(Def().fighter.maxHealth == 1550 && Def().fighter.maxPosture == 320 && Def().phases[1].healthBelow == 0.65f && Def().phases[2].healthBelow == 0.25f);
}

// ---- The first phase -------------------------------------------------------------------------------------------------------------------

// Three in a row, the first one ever a quarter slower; none begins sooner than 40 ticks after he has come out of the last one, and after the third he stands for 96.
void Runs() {
    int sets = 0, others = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Grass s(0, seed);
        Tick tired = 0, stirs = 0;
        for (int i = 0; i < 60 * 60; ++i) {
            const std::size_t before = s.runs.size();
            const Vec2 stood = s.Lord().position;
            s.boss.rest = s.Now();                                                                          // he does not lose his patience: see LosesPatience
            s.Go(Matador(s));
            s.Heal();
            if (s.runs.size() > before) CHECK(s.runs.back().startup == (before == 0 ? (His(kCharge).startup * 5 + 2) / 4 : His(kCharge).startup));
            const std::size_t n = s.runs.size();
            const bool third = n >= 3 && s.runs[n - 1].ended == s.Now() && s.runs[n - 1].began - s.runs[n - 2].ended <= 90 && s.runs[n - 2].began - s.runs[n - 3].ended <= 90;
            if (third && !s.runs[n - 1].thing) { tired = s.Now(); stirs = 0; }
            if (tired > 0 && stirs == 0 && s.Now() > tired + 2 && Length(s.Lord().position - stood) > 0.001f && s.Lord().phase != Phase::Recovery) { stirs = s.Now(); CHECK(stirs - tired >= Ticks("tired_ticks") - 1 && stirs - tired <= Ticks("tired_ticks") + 20); ++sets; }
        }
        for (std::size_t i = 1; i < s.runs.size(); ++i) {
            const Tick gap = s.runs[i].began - s.runs[i - 1].ended;
            CHECK(gap >= His(kCharge).recovery + Ticks("run_gap"));
            others += gap > 90;
        }
        // Never more than three without a pause.
        int row = 1;
        for (std::size_t i = 1; i < s.runs.size(); ++i) { row = s.runs[i].began - s.runs[i - 1].ended <= 90 ? row + 1 : 1; CHECK(row <= Ticks("runs")); }
    }
    std::printf("  %d whole sets of runs, %d pauses\n", sets, others);
    CHECK(sets >= 32);                                                                                      // a run ends at the ring, and not where it is spent
}

// A run is to be seen on the ground for a second at least before it can touch anybody, from wherever it comes; and it ends at the ring, or in the lane beyond it. Those who
// stay close to him see it latest: in whole fights 71 ticks were the least among thousands.
void Seen() {
    int ran = 0, touched = 0; Tick least = 1000; float farthest = 0;
    const auto counts = [&](const Meadow& s) {
        for (const Charge& run : s.runs) {
            ++ran;
            if (run.strikes > 0) { ++touched; least = std::min(least, run.strikes - run.began); }
            CHECK(run.startup >= 60);
            if (run.ended > 0) farthest = std::max(farthest, Length(run.to - run.from));
        }
    };
    for (std::uint64_t seed = 1; seed <= 20; ++seed) for (int phase = 0; phase < 3; ++phase) {
        Grass s(phase, seed);
        Soldier bot(phase == 0 ? LockedOn() : Hides(), seed);
        for (int i = 0; i < 60 * 40; ++i) { s.Go(phase == 0 && seed % 2 == 0 ? Command{} : bot(s)); s.Heal(); if (s.boss.bossPhase != phase) break; CHECK(Length(s.Lord().position) <= kLaneEnd && (Length(s.Lord().position) <= kRing || std::fabs(s.Lord().position.y) < kLaneHalf)); }
        counts(s);
    }
    // Those who are always at him, those who run round him, and those who overlook a thing now and then.
    for (std::uint64_t seed = 1; seed <= (kSlowBuild ? 4u : 60u); ++seed) for (const Habits& habits : {FirstTime(), Sees(Keeps()), NoMechanic()}) {
        Meadow s(seed + 900, Hero());
        Soldier bot(habits, seed);
        for (int i = 0; i < 60 * 180 && !s.Down() && s.Hero().phase != Phase::Dead; ++i) s.Step(bot(s));
        counts(s);
    }
    std::printf("  %d runs, %d touched somebody, the soonest %d ticks after it was to be seen; the longest %.1f m\n", ran, touched, static_cast<int>(least), static_cast<double>(farthest));
    CHECK(ran > (kSlowBuild ? 150 : 600) && touched > (kSlowBuild ? 20 : 200) && least >= 60 && farthest > 15 && farthest <= His(kCharge).lunge + 0.5f);
}

// Whom he has met he stays with: the set is over, and the next run comes only when he has struck at him or has looked for him long enough, and has walked to an end again.
void MeetsSomebody() {
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Grass s(0, seed);
        CHECK(Reach(s, 900, [&] { return !s.runs.empty() && s.runs.back().ended > 0; }));
        CHECK(s.runs.size() == 1 && s.runs.back().landed);
        const Way far = [](Grass& g) { g.Put(g.player, Meadow::Within(Normalized(g.Lord().position) * -10.0f, 0.5f), g.Lord().position); return Command{}; };
        CHECK(Reach(s, 60 * 20, [&] { s.Heal(); return s.runs.size() == 2; }, far));
        CHECK(s.runs[1].began - s.runs[0].ended > His(kCharge).recovery + 40 + 100);
    }
}

// A run that strikes somebody down throws him: two and a half metres along the run, or as far as the wall lets him. Whoever holds up his blade is thrown as well, whoever stops it with the spear is not.
void Thrown() {
    int hit = 0, blocked = 0, braced = 0; float least = 100, farthest = 0;
    for (std::uint64_t seed = 1; seed <= 24; ++seed) for (const int answer : {0, 1, 2}) {
        Grass s(0, seed);
        const Way waits = [answer](Grass& g) {
            const Fighter& me = g.Hero(); const Vec2 him = ToLord(g);
            if (answer == 1) return Guard(him);
            if (answer == 2 && Attacking(g.Lord()) && me.phase == Phase::Idle && Length(him) < 7.0f) return Command{CommandKind::Brace, him, {}};
            return Command{};
        };
        if (!Reach(s, 900, [&] { return !s.runs.empty() && s.runs.back().strikes > 0; }, waits)) continue;
        const Vec2 from = s.Hero().position, along = s.Lord().facing;
        const HitOutcome how = [&] { for (const CombatEvent& e : s.world.Events()) if (e.target == s.player) return e.outcome; return HitOutcome::Miss; }();
        for (int i = 0; i < 26; ++i) s.Go(answer == 2 ? Command{CommandKind::Brace, along * -1.0f, {}} : Command{});
        const float way = Dot(s.Hero().position - from, along);
        if (how == HitOutcome::Braced) { ++braced; CHECK(std::fabs(way) < 0.3f); continue; }
        ++(how == HitOutcome::Blocked ? blocked : hit); least = std::min(least, way); farthest = std::max(farthest, way);
        CHECK(way > 1.5f && way < 4.0f);
    }
    std::printf("  thrown %d times, %d of them behind his blade, %.2f to %.2f m; %d times his spear stood\n", hit + blocked, blocked, static_cast<double>(least), static_cast<double>(farthest), braced);
    CHECK(hit >= 12 && blocked >= 12 && braced >= 8);
}

// Beside the mouth of the lane there is a wall between him and its end: he runs from the mouth. Whoever pushes against the wall all the time is not where he would be without it.
void BesideTheMouth() {
    for (const Vec2 at : {Vec2{9.2f, -6.4f}, Vec2{-9.4f, -6.0f}, Vec2{9.9f, 5.0f}, Vec2{-9.8f, 5.2f}}) for (const bool pushes : {false, true}) {
        Grass s;
        s.world.SetTransform(s.player, at, {1, 0});
        const Way waits = [&](Grass& g) { return pushes ? Run(Normalized(at)) : Length(g.Hero().position - at) > 0.4f ? Run(at - g.Hero().position) : Command{}; };
        s.Put(s.bossId, at * 0.2f + Vec2{at.x > 0 ? 3.0f : -3.0f, 0}, at);
        CHECK(Reach(s, 60 * 40, [&] { return std::any_of(s.runs.begin(), s.runs.end(), [](const Charge& run) { return run.landed; }); }, waits));
        CHECK(s.runs.size() <= 3);
    }
}

// The spear braced against it: it costs him a third of his posture, he stands for 150 ticks, and whatever strikes him then goes into the flesh.
void Braced() {
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Grass s(0, seed);
        const Way braces = [](Grass& g) -> Command {
            const Fighter& lord = g.Lord();
            if (lord.phase == Phase::Startup && MoveOf(lord)->id == kCharge && lord.action.startup - lord.phaseTick < 20) return {CommandKind::Brace, ToLord(g), {}};
            return lord.phase == Phase::Active ? Command{CommandKind::Brace, ToLord(g), {}} : Command{};
        };
        CHECK(Reach(s, 900, [&] { return !s.runs.empty() && s.runs.back().braced; }, braces));
        CHECK(s.runs.size() == 1);
        s.Go(Still(s));
        CHECK(s.State() == "higaki_halted" && s.Lord().phase == Phase::Stagger && s.Lord().staggerTicks == Ticks("halt_ticks") && Ticks("halt_ticks") == 150);
        const Tick from = s.Now();
        const float health = s.Lord().health;
        CHECK(Reach(s, 100, [&] { return s.Lord().health < health; }, [](Grass& g) { return Assault(g, g.Lord(), kHeavy); }));
        CHECK(Reach(s, 200, [&] { return s.Lord().phase != Phase::Stagger; }));
        CHECK(s.Now() - from >= 145 && s.Now() - from <= 150 + 2 * MoveNamed(s.Hero().def, kHeavy).hitstop);
        // He goes on on foot, and not with the second run of the set.
        CHECK(Reach(s, 900, [&] { return Attacking(s.Lord()); }) && MoveOf(s.Lord())->id != kCharge);
    }
}

// The horse and a cart stop him; the cart is gone after that, the horse is not, but he knows it now: he does not run into it twice. He comes to whoever hides behind it, strikes over it
// with his spear and nothing else, three times, and stands for 90 ticks then to get his breath back.
void RunsInto() {
    for (int what = 0; what < 3; ++what) {
        Grass s;
        const Vec2 thing = what == 0 ? kHorseAt : kCartAt[what - 1], in = Normalized(thing) * -1.0f;
        const Vec2 behind = Meadow::Within(thing - in * 1.9f, 0.5f);
        const Way waits = [&](Grass& g) { g.Put(g.player, behind, g.Lord().position); return Command{}; };
        s.Put(s.bossId, thing + in * 8.0f, thing);
        s.boss.step = 0;
        CHECK(Reach(s, 1200, [&] { return !s.runs.empty() && s.runs.back().thing; }, waits));
        s.Go(waits(s));
        CHECK(s.State() == "higaki_halted" && s.Lord().staggerTicks == Ticks("halt_ticks"));
        CHECK(what == 0 ? s.carts[0] && s.carts[1] : !s.carts[static_cast<std::size_t>(what - 1)]);
        int things = 0;
        for (const Prop& prop : s.world.Props()) things += prop.def.kind == PropKind::Cover;
        CHECK(things == (what == 0 ? 3 : 2));
        if (what > 0) continue;
        s.swings.clear();
        int halts = 0, sweeps = 0, since = 0;
        bool halted = true;
        for (int i = 0; i < 60 * 60; ++i) {
            const std::size_t before = s.swings.size();
            s.Go(BehindTheHorse(s)); s.Heal();
            const bool stands = s.State() == "higaki_halted" && s.Lord().phase == Phase::Stagger;
            if (stands && !halted) { ++halts; CHECK(since == 3 && s.Lord().staggerTicks == Ticks("breath_ticks")); since = 0; }
            halted = stands;
            if (s.swings.size() == before || s.swings.back().move == kCharge) continue;
            CHECK(s.swings.back().move == "move_higaki_sweep");
            ++sweeps; ++since;
        }
        std::printf("  behind the horse: %d sweeps over it in a minute, %d times he stood to get his breath back; %d runs into it\n", sweeps, halts, Things(s));
        CHECK(Things(s) == 1 && halts >= 5 && sweeps >= 15 && s.Lasted() > 200);
    }
}

// Two of the men who stand up for the player, one behind the other, hold him up: the first one falls and is called by his name, and he stands for 110 ticks. One does not.
void TheMen() {
    for (const int row : {2, 1}) {
        Grass s;
        s.world.GiveField(FieldOwner::Player, 4);
        for (int i = 0; i < 61; ++i) s.Go({});
        CHECK(s.Standing(Team::Player) == 4);
        std::string fell;
        s.watch = [&](Meadow& m) {
            // Everybody keeps his place: the hero behind them, he before them.
            m.world.SetTransform(m.player, {-9, 0}, {1, 0});
            for (std::size_t i = 0; i < 4; ++i) if (InFight(m.Man(i))) m.world.SetTransform(m.men[i], static_cast<int>(i) < row ? Vec2{-3.0f + 1.5f * static_cast<float>(i), 0.1f} : Vec2{-6, 8}, {1, 0});
            for (const WorldEvent& e : m.world.WorldEvents()) if (e.kind == WorldEventKind::AllyFell) fell = e.id;
        };
        CHECK(Reach(s, 900, [&] { return !s.runs.empty() && (s.runs.back().men || s.runs.back().ended > 0); }));
        CHECK(s.runs.back().men == (row == 2));
        s.Go({}); s.Go({});
        CHECK((s.State() == "higaki_halted") == (row == 2));
        if (row == 1) continue;
        CHECK(s.Lord().phase == Phase::Stagger && s.Lord().staggerTicks == Ticks("stopped_ticks") && Ticks("stopped_ticks") == 110);
        CHECK(fell == s.bossDef.men[1].name && !InFight(s.Man(1)) && InFight(s.Man(0)));                    // he came from the side of the second one
        CHECK(s.Lord().health == s.Lord().def.maxHealth);
    }
    // While they are his they do not stop him, and neither do those who sit.
    Grass s;
    s.watch = [](Meadow& m) { m.world.SetTransform(m.player, {-9, 0}, {1, 0}); };
    CHECK(Reach(s, 900, [&] { return !s.runs.empty() && s.runs.back().ended > 0; }) && !s.runs.back().men && s.fallen == 0);
}

// Through the player, and with the second run of a set through the banner.
void WhereTo() {
    int through = 0, seconds = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Grass s(0, seed);
        std::size_t known = 0;
        for (int i = 0; i < 60 * 40; ++i) {
            s.Go(Matador(s)); s.Heal();
            if (s.runs.size() == known || s.Lord().phase != Phase::Active) continue;
            known = s.runs.size();
            const std::size_t n = known - 1;
            const bool second = n >= 1 && s.runs[n].began - s.runs[n - 1].ended <= 90 && (n < 2 || s.runs[n - 1].began - s.runs[n - 2].ended > 90);
            const Vec2 pole = s.Field().at - s.Lord().position;
            if (!second || Length(pole) < 6.5f) continue;
            ++seconds;
            through += std::fabs(pole.x * s.Lord().facing.y - pole.y * s.Lord().facing.x) < 0.6f && Dot(pole, s.Lord().facing) > 0;
        }
    }
    std::printf("  %d of %d second runs went through the banner\n", through, seconds);
    CHECK(seconds >= 15 && through == seconds);
}

// ---- The banner in his hands -----------------------------------------------------------------------------------------------------------

// He takes it wherever it stands and whoever it belongs to, and plants it at one of the three places, never twice running at the same one. As long as nobody cuts it down the
// circle grows by a metre each time and one more man gets up; at eight metres all of them are up and he leaves it there. That one does not take in the horse.
void Plants() {
    std::set<int> places;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Grass s(1, seed);
        if (seed % 2 == 0) { s.world.GiveField(FieldOwner::Player, 4); for (int i = 0; i < 61; ++i) s.world.Step(true); }
        std::vector<float> circles; std::vector<int> at, up;
        for (int i = 0; i < 60 * 90; ++i) {
            const int before = s.plantings;
            s.Go({}); s.Heal();
            if (s.plantings == before) continue;
            CHECK(s.State() == "higaki_planted" && s.Field().owner == FieldOwner::Enemy && std::fabs(s.Field().regen - Number("circle_regen")) < 0.01f);
            circles.push_back(s.Field().circle);
            if (s.Field().circle == 8) CHECK(Length(s.Field().at - kHorseAt) > 8 + kHorse + 1);            // nobody hides from him in there for ever
            for (int p = 0; p < 3; ++p) if (Length(s.Field().at - Marks()[static_cast<std::size_t>(5 + p)].at) < 1.0f) at.push_back(p);
            for (int k = 0; k < 61; ++k) s.Go({});
            up.push_back(s.Standing(Team::Enemy));
        }
        CHECK((circles == std::vector<float>{5, 6, 7, 8}) && at.size() == circles.size() && (up == std::vector<int>{0, 1, 2, 4}));
        for (std::size_t i = 1; i < at.size(); ++i) CHECK(at[i] != at[i - 1]);
        places.insert(at.begin(), at.end());
        CHECK(s.Field().prop != 0 && s.heard.count("higaki_calls") == 1 && s.heard.count("higaki_carry") == 1);
    }
    CHECK(places.size() == 3);
}

// Three blows at the pole: he loses 60 of his posture and stands for 100 ticks, his men sit down, and the next circle is the first one again.
void CutDown() {
    for (const int grown : {0, 2}) {
        Grass s(1, 5);
        CHECK(Reach(s, 60 * 60, [&] { s.Heal(); return s.plantings == grown + 1; }));
        CHECK(std::fabs(s.Field().circle - 5.0f - static_cast<float>(grown)) < 0.01f);
        s.Body().posture = 0;
        const Prop pole = *s.world.FindProp(s.Field().prop);
        CHECK(pole.hitsLeft == 3);
        const Way chops = [&](Grass& g) {
            const Vec2 off = Normalized(g.Hero().position - pole.position);
            g.Put(g.player, pole.position + off * 1.4f, pole.position);
            return g.Hero().phase == Phase::Idle ? Cut(pole.position - g.Hero().position, kKatana) : Command{};
        };
        CHECK(Reach(s, 300, [&] { return s.Field().prop == 0; }, chops) && s.cut == 1);
        CHECK(s.Field().owner == FieldOwner::Nobody);
        const float before = s.Lord().posture;
        s.Go({});
        CHECK(s.State() == "higaki_pole" && s.Lord().phase == Phase::Stagger && s.Lord().staggerTicks == Ticks("fall_ticks"));
        CHECK(s.Lord().posture - before > Number("fall_posture") - 2.0f && s.Lord().posture - before <= Number("fall_posture") + 0.01f && Number("fall_posture") == 60);
        const Tick from = s.Now();
        CHECK(Reach(s, 200, [&] { return s.Lord().phase != Phase::Stagger; }));
        CHECK(s.Now() - from + 2 >= Ticks("fall_ticks") && s.Now() - from <= Ticks("fall_ticks") + 6);                                                 // the hitstop of the last cut comes on top
        CHECK(s.Standing(Team::Enemy) == 0);
        CHECK(Reach(s, 60 * 20, [&] { s.Heal(); return s.plantings == grown + 2; }) && std::fabs(s.Field().circle - 5.0f) < 0.01f);
    }
}

// Wherever he is while it stands, he feels it when it falls: in his circle, while he calls his men, on his way to it, running after somebody, held up by a spear, and out there at him.
// Somebody else cuts it down here, so that it falls at that very moment.
void CutAnywhere() {
    enum Moment { kStands, kCalls, kOnTheWay, kRunning, kHeldUp, kAfterHim };
    const char* names[] = {"while he stands by", "while he calls", "on his way to it", "while he runs", "while he is held up", "while he is after somebody"};
    for (int moment = kStands; moment <= kAfterHim; ++moment) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Grass s(1, seed);
        CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        const Vec2 pole = s.Field().at, beside = pole + Normalized(pole) * 1.3f;
        const FighterId cutter = s.world.Add(Lasting(), Team::Player, beside, pole - beside);
        bool called = false, cuts = false;
        s.watch = [&](Meadow& m) { m.world.SetTransform(cutter, beside, Normalized(pole - beside)); m.world.Submit(cutter, cuts ? Cut(pole - beside, kKatana) : Command{}); };
        const Way far = [](Grass& g) -> Command {
            if (g.State() == "higaki_charge") return {CommandKind::Brace, ToLord(g), {}};
            g.Put(g.player, Meadow::Within(Normalized(g.Lord().position) * -10.5f, 0.5f), g.Lord().position);
            return g.Hero().phase == Phase::Brace ? Lower() : Command{};
        };
        const auto now = [&] {
            const std::string& state = s.State();
            called |= state == "higaki_calls";
            switch (moment) {
                case kStands: return state == "higaki_planted" && s.InCircle(s.Lord().position) && !called;
                case kCalls: return state == "higaki_calls";
                case kOnTheWay: return called && state == "higaki_planted";
                case kRunning: return state == "higaki_charge" && s.Lord().phase == Phase::Startup;
                case kHeldUp: return state == "higaki_halted";
                default: return state == "higaki_planted" && !s.runs.empty() && s.runs.back().braced;
            }
        };
        const Way hero = moment >= kRunning ? far : Way(Still);
        // He has to come from somewhere, or he would have it in his hands at once.
        CHECK(Reach(s, 60 * 12, [&] { s.Heal(); if (moment == kOnTheWay && s.State() == "higaki_calls") s.Put(s.bossId, pole - Normalized(pole) * 4.6f, pole); return now(); }, hero));
        s.world.PlantField(pole, 1, s.Field().circle, s.Field().regen);
        cuts = true;
        CHECK(Reach(s, 40, [&] { s.Body().posture = 0; return s.Field().prop == 0; }, hero) && s.cut == 1);
        cuts = false;
        const std::string at = s.State();
        const bool right = moment == kStands || moment == kOnTheWay || moment == kAfterHim ? at == "higaki_planted" : at == (moment == kCalls ? "higaki_calls" : moment == kRunning ? "higaki_charge" : "higaki_halted");
        CHECK(right);
        const bool felt = Reach(s, moment == kRunning || moment == kHeldUp ? 250 : 2, [&] { return s.State() == "higaki_pole"; }, hero);      // at once, if he is not in a run or held up by one
        if (!felt || !right) std::printf("  cut down %s (%s): %s\n", names[moment], at.c_str(), felt ? "that was not when it was to fall" : "he does not notice it");
        CHECK(felt && s.Field().owner == FieldOwner::Nobody && s.Lord().posture > Number("fall_posture") - 2.0f && s.Lord().phase == Phase::Stagger);
        CHECK(Reach(s, 60 * 25, [&] { s.Heal(); return s.plantings == 2; }) && std::fabs(s.Field().circle - 5.0f) < 0.01f);          // and the next one is the first again
    }
}

// A run is over when a phase begins, wherever he is in it.
void BrokenOff() {
    int runs = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const int phase : {0, 1}) for (const Phase when : {Phase::Startup, Phase::Active}) {
        Grass s(phase, seed);
        const Way far = [](Grass& g) { g.Put(g.player, Meadow::Within(Normalized(g.Lord().position) * -10.5f, 0.5f), g.Lord().position); return Command{}; };
        CHECK(Reach(s, 60 * 30, [&] { s.Heal(); return s.State() == "higaki_charge" && s.Lord().phase == when && s.Lord().phaseTick >= 5; }, far));
        s.Body().health = s.Lord().def.maxHealth * (Def().phases[static_cast<std::size_t>(phase) + 1].healthBelow - 0.01f);
        s.Go(far(s)); s.Go(far(s));
        CHECK(s.boss.bossPhase == phase + 1 && s.State() != "higaki_charge" && !(Attacking(s.Lord()) && MoveOf(s.Lord())->id == kCharge));
        ++runs;
    }
    CHECK(runs == 24);
}

// Whoever strikes at him while he has the pole on his shoulder does not keep him from where he wants it, in either phase, and neither does whoever is only at his side, wherever
// that is: he never stands there for longer than a turn takes. A shove every four seconds is all they get.
void OnHisWay() {
    Tick slowest = 0, longest = 0; int most = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const int phase : {1, 2}) for (int how = 0; how < 6; ++how) {
        Grass s(1, seed);
        if (phase == 2) {
            CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
            for (int i = 0; i < 100; ++i) s.Go({});
            s.Body().health = s.Lord().def.maxHealth * (Def().phases[2].healthBelow - 0.01f);
        }
        const auto carries = [&] { return s.Field().carried && s.boss.bossPhase == phase; };
        CHECK(Reach(s, 60 * 20, carries));
        const Tick from = s.Now();
        const std::size_t before = s.swings.size();
        Tick stands = 0;
        const Way presses = [&](Grass& g) -> Command {
            if (how == 5) return Run(Normalized(Side(Normalized(ToLord(g))) + ToLord(g) * (Length(ToLord(g)) - 1.3f)));       // round and round him
            if (how > 0) { constexpr Vec2 kSides[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}; g.Put(g.player, g.Lord().position + kSides[how - 1] * 1.3f, g.Lord().position); return {}; }
            return Length(ToLord(g)) > 1.9f ? Run(ToLord(g)) : g.Hero().phase == Phase::Idle ? Cut(ToLord(g), kKatana) : Command{};
        };
        for (int i = 0; i < 60 * 30 && carries(); ++i) {
            const Vec2 at = s.Lord().position, looks = s.Lord().facing;
            s.Go(presses(s)); s.Heal();
            stands = Length(s.Lord().position - at) < 0.001f && Dot(looks, s.Lord().facing) > 0.9999f && (s.Lord().phase == Phase::Guard || s.Lord().phase == Phase::Idle) && s.Lord().hitstop == 0 ? stands + 1 : 0;
            longest = std::max(longest, stands);
        }
        const Tick took = s.Now() - from;
        const int shoves = static_cast<int>(std::count_if(s.swings.begin() + static_cast<std::ptrdiff_t>(before), s.swings.end(), [](const Swing& swing) { return swing.damage > 0; }));
        CHECK(!s.Field().carried && s.Field().prop != 0 && shoves <= 1 + took / 240);
        slowest = std::max(slowest, took); most = std::max(most, shoves);
    }
    std::printf("  with the pole on his shoulder, and somebody at him: at most %d ticks, %d shoves, and he stood still for %d\n", static_cast<int>(slowest), most, static_cast<int>(longest));
    CHECK(slowest <= 600 && longest <= 30);
}

// In his circle he strikes one blow at a time, and behind it his spear is up after five ticks. Outside of it, and when it has been cut down, his blows leave him open.
void Shut() {
    int inside = 0, outside = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const bool stays : {true, false}) {
        Grass s(1, seed);
        CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        s.swings.clear();
        const Way stands = [&](Grass& g) {
            const Vec2 out = Normalized(g.Hero().position - g.Field().at);
            if (g.Field().prop != 0) g.Put(g.player, g.Field().at + out * (stays ? 2.8f : g.Field().circle + 3.0f), g.Lord().position);
            return Command{};
        };
        for (int i = 0; i < 1500; ++i) { s.Go(stands(s)); s.Heal(); }
        for (std::size_t i = 0; i < s.swings.size(); ++i) {
            const Swing& swing = s.swings[i];
            if (swing.over == 0 || swing.damage == 0 || swing.move == kCharge || swing.sheltered != swing.stayed) continue;
            if (swing.sheltered) { ++inside; CHECK(swing.recovered <= 7 && swing.move != kCut2); }
            else if (!(swing.move == kCut1 && i + 1 < s.swings.size() && s.swings[i + 1].move == kCut2)) { ++outside; CHECK(swing.recovered >= 38); }
        }
    }
    std::printf("  %d blows in his circle, %d outside of it\n", inside, outside);
    CHECK(inside >= 20 && outside >= 10);
}

// There is no string in there that he would wait to go on with: behind a blow he comes up to whoever has stepped back, at once.
void ComesCloser() {
    int blows = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Grass s(1, seed);
        CHECK(Reach(s, 60 * 40, [&] { return s.plantings == 3; }));                                          // outside he strikes three times in a row by now
        const Vec2 pole = s.Field().at, along = Normalized(pole);
        const auto hero = [&](float at) { s.Put(s.player, pole + along * at, s.Lord().position); };
        const std::size_t before = s.swings.size();
        CHECK(Reach(s, 200, [&] { return s.swings.size() > before && s.Lord().phase == Phase::Active; }, [&](Grass& g) { if (!Attacking(g.Lord())) g.Put(g.bossId, pole - along * 2.4f, pole); hero(-0.6f); return Command{}; }));
        if (s.swings.back().damage == 0 || s.State() != "higaki_planted" || s.swings.back().move == "move_higaki_shoulder") continue;          // that one carries him forward
        hero(1.4f);
        CHECK(Reach(s, 60, [&] { return s.Lord().phase == Phase::Guard; }));
        s.boss.nextThink = s.Now() + 60;
        const float away = Length(ToLord(s));
        for (int i = 0; i < 30; ++i) s.Go({});
        ++blows;
        CHECK(away > 2.8f && Length(ToLord(s)) < away - 0.5f);
    }
    CHECK(blows >= 4);
}

// Whoever steps over the edge does not draw him out; whoever stays there for 90 ticks does, and only then does he set a foot outside.
void DrawnOut() {
    int strings = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Grass s(1, seed);
        CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        // In the way that leads to the middle of the field: on the other side there is hardly room.
        const auto spot = [&](float beyond) { return s.Field().at + Normalized(s.Field().at * -1.0f) * (s.Field().circle + beyond); };
        const Way beyond = [&](Grass& g) { g.boss.rest = g.Now(); g.Put(g.player, spot(3.6f), g.Lord().position); return Command{}; };      // and he has patience: he does not run
        CHECK(Reach(s, 300, [&] { return (s.Lord().phase == Phase::Idle || s.Lord().phase == Phase::Guard) && Length(s.Lord().position - s.Field().at) < s.Field().circle - 0.5f; }));
        s.boss.beat.from = s.Now();                                                                         // from here he has been outside
        const Tick from = s.Now();
        Tick left = 0;
        for (int i = 0; i < 240 && left == 0; ++i) { s.Go(beyond(s)); s.Heal(); if (Length(s.Lord().position - s.Field().at) > s.Field().circle + 0.05f) left = s.Now(); }
        CHECK(left > 0 && left - from >= Ticks("lure_ticks"));
        // For one string: then he goes back in, and has to be drawn out once more.
        Tick struck = 0, back = 0; int again = 0;
        s.boss.timer = s.Now() + 1200;                                                                      // it stands there for longer than usual
        for (int i = 0; i < 900 && s.State() == "higaki_planted" && s.plantings == 1; ++i) {
            const std::size_t before = s.swings.size();
            s.Go(beyond(s)); s.Heal();
            const bool in = s.InCircle(s.Lord().position);
            if (in && struck > 0 && back == 0) back = s.Now();
            if (s.swings.size() == before || s.swings.back().damage == 0 || s.swings.back().move == kCut2 || in) continue;
            if (struck > 0) { CHECK(back > struck && s.Now() - back >= Ticks("lure_ticks") - 60); ++again; }
            struck = s.Now(); back = 0;
        }
        CHECK(struck > 0);
        strings += again;
        // In and out again, never for so long: he stays where he is.
        Grass t(1, seed);
        CHECK(Reach(t, 60 * 20, [&] { return t.plantings == 1; }));
        float farthest = 0;
        for (int i = 0; i < 420; ++i) {
            t.Put(t.player, t.Field().at + Normalized(t.Field().at * -1.0f) * (t.Field().circle + (i % 80 < 70 ? 2.0f : -1.0f)), t.Lord().position);
            t.Go({}); t.Heal();
            if (i > 60 && !Attacking(t.Lord())) farthest = std::max(farthest, Length(t.Lord().position - t.Field().at) - t.Field().circle);
        }
        CHECK(farthest < 2.0f);                                                                             // a shove takes him a little over it
        // Too far away, more than four metres: he waits at the edge, until he runs.
        Grass u(1, seed);
        CHECK(Reach(u, 60 * 20, [&] { return u.plantings == 1; }));
        CHECK(Reach(u, 300, [&] { return (u.Lord().phase == Phase::Idle || u.Lord().phase == Phase::Guard) && Length(u.Lord().position - u.Field().at) < u.Field().circle - 0.5f; }));
        u.boss.rest = u.Now();                                                                              // they have only just come to a blow: he does not run yet
        for (int i = 0; i < Ticks("hunt_ticks") - 5; ++i) {
            u.Put(u.player, u.Field().at + Normalized(u.Field().at * -1.0f) * (u.Field().circle + 4.8f), u.Lord().position);
            u.Go({}); u.Heal();
            CHECK(Length(u.Lord().position - u.Field().at) < u.Field().circle + 0.1f && !Attacking(u.Lord()));
        }
    }
    CHECK(strings >= 4);
}

// Each planting that stands makes his blows so much harder, as long as the banner stands. What he has learnt so is gone when it falls.
void Harder() {
    std::map<int, std::set<float>> costs;                                                                   // by planting
    Grass s(1, 3);
    int falls = 0;
    for (int i = 0; i < 60 * 80; ++i) {
        s.Go(Length(ToLord(s)) > 1.8f ? Run(ToLord(s)) : Command{}); s.Heal();
        for (const Swing& swing : s.swings) if (swing.began == s.Now() && swing.move == kCut1 && swing.sheltered && swing.state == "higaki_planted") costs[s.plantings].insert(swing.damage);
    }
    CHECK(costs.size() == 4);
    for (const auto& [planted, damage] : costs) CHECK(damage.size() == 1 && std::fabs(*damage.begin() - His(kCut1).damage - static_cast<float>(planted - 1) * Number("circle_harder")) < 0.01f);
    s.world.Inflict(s.player, s.bossId, 1, 0, kKatana);
    // Cut down: plain again.
    const Prop pole = *s.world.FindProp(s.Field().prop);
    for (int i = 0; i < 3 && s.Field().prop != 0; ++i) { s.Put(s.player, pole.position + Vec2{0.0f, 1.4f}, pole.position); for (int k = 0; k < 40; ++k) { s.Put(s.player, pole.position + Vec2{0.0f, 1.4f}, pole.position); s.Go(k < 3 ? Cut({0, -1}, kKatana) : Command{}); } }
    CHECK(s.Field().prop == 0);
    s.swings.clear();
    for (int i = 0; i < 60 * 25; ++i) { s.Go(Length(ToLord(s)) > 1.8f ? Run(ToLord(s)) : Command{}); s.Heal(); }
    for (const Swing& swing : s.swings) if (swing.move == kCut1 && swing.planted == 5) { ++falls; CHECK(std::fabs(swing.damage - His(kCut1).damage) < 0.01f); break; }
    CHECK(falls == 1);
}

// Behind his raised spear nothing hurts him, and whoever strikes at it is answered at once. He never takes it down from a blow that is on its way.
void PaysBack() {
    int blocked = 0, quick = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Grass s(1, seed);
        CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        const auto near = [](Grass& g) { return Length(ToLord(g)) < 2.4f; };
        const Way strikes = [&](Grass& g) { return near(g) && g.Lord().phase == Phase::Guard && g.Hero().phase == Phase::Idle && Dot(g.Lord().facing, ToLord(g)) < -0.9f * Length(ToLord(g)) ? Cut(ToLord(g), kKatana) : near(g) ? Command{} : Run(ToLord(g)); };
        for (int i = 0; i < 900 && s.State() == "higaki_planted"; ++i) {
            const float health = s.Lord().health;
            const int clangs = s.clangs, before = s.boss.step;
            const bool raised = s.Lord().phase == Phase::Guard, coming = s.Hero().phase == Phase::Startup || s.Hero().phase == Phase::Active, close = Length(ToLord(s)) < 4.0f;
            s.Go(strikes(s));
            if (raised && coming && close) CHECK(!Attacking(s.Lord()) || s.Lord().phase == Phase::Active);
            if (s.clangs == clangs || s.boss.step != before) continue;
            ++blocked;
            CHECK(s.Lord().health == health);
            Tick waits = 0;
            while (!Attacking(s.Lord()) && waits < 60 && s.State() == "higaki_planted") { s.Go({}); ++waits; }
            quick += waits <= 20;
        }
    }
    std::printf("  %d blows on his raised spear, %d paid back within a third of a second\n", blocked, quick);
    CHECK(blocked >= 20 && quick * 10 >= blocked * 9);
}

// In his circle a parry does not make him stagger, whatever he strikes with; outside of it one does, if it is not one of the blows that never stop for a parry.
// A bare parry would be too weak for it in there, because he takes only half the posture: this one is as strong as the boons make it.
void NotShaken() {
    int inside = 0, outside = 0, shaken = 0;
    for (std::uint64_t seed = 1; seed <= 16; ++seed) for (const int phase : {1, 2}) {
        Grass s(phase, seed);
        if (phase == 1) CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        Habits habits = Ignores();
        habits.hits = 0;                                                                                    // he parries, and that is all
        Soldier bot(habits, seed);
        for (MoveDef& move : s.Me().def.moves) if (move.id == s.Me().def.parryMove) move.postureDamage *= 2.5f;
        for (int i = 0; i < 60 * 25; ++i) {
            const bool in = s.InCircle(s.Lord().position);
            s.Go(bot(s)); s.Heal();
            s.Body().posture = std::min(s.Lord().posture, 100.0f);                                          // his balance does not break
            for (const CombatEvent& e : s.world.Events()) {
                if (e.target != s.player || e.attacker != s.bossId || (e.outcome != HitOutcome::Parried)) continue;
                const bool plain = His(e.moveId).unbroken;
                const bool staggers = s.Lord().phase == Phase::Stagger;
                if (in) { ++inside; CHECK(!staggers); } else if (!plain) { ++outside; shaken += staggers; }
            }
        }
    }
    std::printf("  %d of his blows were parried in his circle and he stood; %d of %d outside of it made him stagger\n", inside, shaken, outside);
    CHECK(inside >= 100 && outside >= 60 && shaken == outside);
}

// He gets his posture back in the circle, 28 a second, behind his raised spear as well; outside of it he gets none behind it. Under the widest circle his wounds are
// bound, four points a second, up to what he came into the phase with, and under a smaller one they are not; nor when nobody is in there with him: it is meant against those who
// stay in it, and must not undo what somebody does to him elsewhere.
void InItsShade() {
    for (const int planted : {1, 4}) {
        Grass s(1, 4);
        CHECK(Reach(s, 60 * 80, [&] { s.Heal(); return s.plantings == planted; }));
        s.Body().health = s.Lord().def.maxHealth * 0.5f;
        const Way near = [](Grass& g) { g.Me().unhurt = 10; return Length(ToLord(g)) > 2.6f ? Run(ToLord(g)) : Command{}; };
        float regained = 0, health = 0; int ticks = 0, raised = 0;
        for (int i = 0; i < 420; ++i) {
            s.Body().posture = 200;
            const float before = s.Lord().health;
            const bool guard = s.Lord().phase == Phase::Guard, in = s.InCircle(s.Lord().position) && s.InCircle(s.Hero().position);
            s.Go(near(s));
            if (!in || !s.InCircle(s.Lord().position) || !s.InCircle(s.Hero().position)) continue;
            ++ticks; health += s.Lord().health - before;
            if (guard && s.Lord().phase == Phase::Guard) { ++raised; regained += 200 - s.Lord().posture; }
        }
        CHECK(raised > 60 && std::fabs(regained / static_cast<float>(raised) * 60 - Number("circle_regen")) < 0.5f);
        CHECK(ticks > 200 && std::fabs(health / static_cast<float>(ticks) * 60 - (planted == 4 ? Number("widest_heals") : 0.0f)) < 0.2f);
        if (planted < 4) continue;
        const float full = s.Lord().def.maxHealth * Def().phases[1].healthBelow;
        s.Body().health = full - 3;
        for (int i = 0; i < 300; ++i) { s.Go(near(s)); CHECK(s.Lord().health <= full + 0.01f); }
        CHECK(s.Lord().health > full - 1);
        s.Body().health = full - 100;
        for (int i = 0; i < 80; ++i) { s.Put(s.player, s.Field().at + Normalized(s.Field().at * -1.0f) * (s.Field().circle + 1.0f), s.Lord().position); s.Go({}); }
        CHECK(s.Lord().health < full - 99);
    }
    // Behind his spear in the last phase: nothing.
    Grass s(2, 4);
    int raised = 0;
    for (int i = 0; i < 900; ++i) {
        const bool guard = s.Lord().phase == Phase::Guard;
        s.Body().posture = 200;
        s.Go(Length(ToLord(s)) > 2.6f ? Run(ToLord(s)) : Command{}); s.Heal();
        if (guard && s.Lord().phase == Phase::Guard) { ++raised; CHECK(s.Lord().posture >= 200); }
    }
    CHECK(raised > 40);
}

// Nobody can keep him from his banner by standing in his way: after a second he gets a blow for it.
void InHisWay() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Grass s(1, seed);
        CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        CHECK(Reach(s, 700, [&] { s.Heal(); return s.State() == "higaki_calls"; }));
        CHECK(Reach(s, 200, [&] { return s.State() != "higaki_calls"; }));
        const Vec2 from = s.Field().at + Normalized(s.Field().at * -1.0f) * 4.0f;
        const std::size_t before = s.swings.size();
        // The body of the hero is in his way: he does not get on. Whoever is behind him does not keep him, however long he is there.
        const auto holds = [&](float side) { return [&, side](Grass& g) { const Vec2 to = Normalized(g.Field().at - from); if (!Attacking(g.Lord())) g.Put(g.bossId, from, from + to); g.Put(g.player, from + to * (0.9f * side), from); return Command{}; }; };
        for (int i = 0; i < 200; ++i) s.Go(holds(-1)(s));
        CHECK(s.swings.size() == before && !s.Field().carried);
        CHECK(Reach(s, 200, [&] { return s.swings.size() > before && s.swings.back().damage > 0; }, holds(1)));
        CHECK(!s.Field().carried && s.Field().prop != 0);
    }
    // Nor from the one that lies on the ground when the last phase begins.
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Grass s(1, seed);
        CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        s.Put(s.bossId, s.Field().at + Normalized(s.Field().at * -1.0f) * 4.0f, s.Field().at);
        s.Body().health = s.Lord().def.maxHealth * (Def().phases[2].healthBelow - 0.01f);
        const std::size_t before = s.swings.size();
        const Way bars = [](Grass& g) { const Vec2 to = Normalized(g.Field().at - g.Lord().position); g.Put(g.player, g.Lord().position + to * 0.9f, g.Lord().position); return Command{}; };
        CHECK(Reach(s, 300, [&] { return s.swings.size() > before && s.swings.back().damage > 0; }, bars));
        CHECK(Reach(s, 60 * 20, [&] { s.Heal(); return s.Field().prop != 0 && s.Field().circle == 0; }, bars));
    }
}

// Drawn out of his circle he strikes in strings, one blow longer for every planting that nobody has cut down.
void StringsOutside() {
    for (int planted = 1; planted <= 4; ++planted) {
        int longest = 0, rows = 0;
        for (std::uint64_t seed = 1; seed <= 4; ++seed) {
            Grass s(1, seed);
            CHECK(Reach(s, 60 * 80, [&] { s.Heal(); return s.plantings == planted; }));
            const Vec2 out = Normalized(s.Field().at * -1.0f);
            int row = 0;
            s.boss.rest = s.Now();                                                                           // he has only just come to a blow: he does not run yet
            for (int i = 0; i < 1200 && s.plantings == planted && s.State() == "higaki_planted"; ++i) {
                s.Put(s.player, s.Field().at + out * (s.Field().circle + 3.2f), s.Lord().position);
                const std::size_t before = s.swings.size();
                s.Go({}); s.Heal();
                if (s.swings.empty() || s.InCircle(s.Lord().position)) { row = 0; continue; }
                const Swing& last = s.swings.back();
                if (s.swings.size() > before && last.damage > 0 && last.move != kCut2 && last.move != kCharge) ++row;
                if (s.Lord().phase == Phase::Recovery && last.move != kCut1 && last.recovered == 30 && row > 0) { longest = std::max(longest, row); ++rows; row = 0; }
            }
        }
        std::printf("  planting %d: %d strings outside of his circle, the longest of %d blows\n", planted, rows, longest);
        CHECK(rows >= 3 && longest == std::min(planted, static_cast<int>(Ticks("string_most"))));
    }
}

// The men fight for the player and he is far away: then he strikes at them. When the player is near he is after the player.
void AtTheMen() {
    int blows = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Grass s(0, seed);
        s.world.GiveField(FieldOwner::Player, 4);
        s.watch = [&](Meadow& m) { m.world.SetTransform(m.player, Normalized(m.Lord().position) * -9.0f, m.Lord().position); };
        for (int i = 0; i < 60 * 40; ++i) {
            s.Go({}); s.Heal();
            for (const CombatEvent& e : s.world.Events()) blows += e.attacker == s.bossId && s.IsMan(e.target) && e.moveId != kCharge && e.damage > 0;
        }
    }
    std::printf("  %d blows on foot at the men of the player\n", blows);
    CHECK(blows >= 6);
}

// What wants a dodge and what forbids one never fall together. His men have only plain blows today; with others he would wait for them.
void NotBoth() {
    int shoves = 0, theirs = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Grass s(1, seed);
        for (const FighterId id : s.men) for (MoveDef& move : s.world.FindMutable(id)->def.moves) if (move.damage > 0) move.telegraph = Telegraph::Undodgeable;
        std::map<FighterId, int> known;
        std::map<FighterId, Tick> began;
        std::vector<std::pair<Tick, Tick>> his, men;                                                        // from, and lands
        for (int i = 0; i < 60 * 70; ++i) {
            s.Go(Length(ToLord(s)) > 1.9f ? Run(ToLord(s)) : Command{}); s.Heal();
            for (const Fighter& f : s.world.Fighters()) {
                if (f.phase == Phase::Startup && f.phaseTick <= 1) began[f.id] = s.Now();
                if (f.team != Team::Enemy || f.phase != Phase::Active || known[f.id] == f.action.swing) continue;
                known[f.id] = f.action.swing;
                if (f.id == s.bossId && MoveOf(f)->id == "move_higaki_shoulder") his.push_back({began[f.id], s.Now()}); else if (s.IsMan(f.id)) men.push_back({began[f.id], s.Now()});
            }
        }
        // Theirs was on its way already when he began. The men themselves do not know here that their blows are others now.
        for (const auto& [from, lands] : his) for (const auto& [before, falls] : men) if (before < from) CHECK(std::abs(lands - falls) >= AttackTokens::kApart - 8);          // a hitstop in between holds one of them up
        shoves += static_cast<int>(his.size()); theirs += static_cast<int>(men.size());
    }
    std::printf("  %d shoves, %d blows of his men that forbid a dodge\n", shoves, theirs);
    CHECK(shoves >= 20 && theirs >= 60);
}

// Nobody waits this fight out. For 240 ticks he has not come to a blow: he runs at whoever keeps away. Into the horse behind which somebody hides he runs once, and from then on past it
// and to him; over it he strikes with his spear only.
void Hunts() {
    for (int phase = 1; phase < 3; ++phase) for (const bool hides : {true, false}) {
        Grass s(phase, static_cast<std::uint64_t>(phase * 2 + hides));
        const Way away = [&](Grass& g) {
            if (hides) return BehindTheHorse(g);
            const Vec2 from = Normalized(g.Lord().position) * -1.0f;                                       // always on the other side of the field
            g.Put(g.player, Meadow::Within(from * 10.5f, 0.5f), g.Lord().position);
            return Command{};
        };
        if (phase == 1) CHECK(Reach(s, 60 * 20, [&] { return s.plantings == 1; }));
        int ran = 0, over = 0; Tick last = 0, longest = 0;
        for (int i = 0; i < 60 * 60; ++i) {
            const std::size_t before = s.swings.size();
            s.Go(away(s)); s.Heal();
            if (s.swings.size() == before || s.swings.back().damage == 0) continue;
            CHECK(s.swings.back().move == kCharge || (hides && (s.swings.back().move == "move_higaki_sweep" || s.swings.back().move == "move_higaki_fall")));
            if (last > 0) longest = std::max(longest, s.Now() - last);
            last = s.Now(); (s.swings.back().move == kCharge ? ran : over) += 1;
        }
        std::printf("  phase %d, %s: %d runs in a minute, %d into the horse, %d blows over it, at most %d ticks between two, the hero loses %.0f\n", phase + 1, hides ? "behind the horse" : "far away", ran, Things(s), over, static_cast<int>(longest), static_cast<double>(s.Lasted()));
        CHECK(longest <= 900 && (hides ? over >= 9 && Things(s) <= 1 && s.Lasted() > 200 : ran >= 3 && s.heard.count("higaki_charge") == 1));
        CHECK(phase == 1 || s.State() == "higaki_alone" || s.State() == "higaki_charge" || s.State() == "higaki_halted");
    }
}

// A spear that is braced against such a run costs him what it always does, but it holds him up only for a moment; and then he is at the one who holds it, wherever that is, and strikes.
void HeldForAMoment() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const int phase : {1, 2}) {
        Grass s(phase, seed);
        const Way braces = [](Grass& g) -> Command {
            if (g.State() != "higaki_charge") { g.Put(g.player, Meadow::Within(Normalized(g.Lord().position) * -10.5f, 0.5f), g.Lord().position); return g.Hero().phase == Phase::Brace ? Lower() : Command{}; }
            return {CommandKind::Brace, ToLord(g), {}};
        };
        CHECK(Reach(s, 60 * 40, [&] { s.Heal(); return !s.runs.empty() && s.runs.back().braced; }, braces));
        s.Go({});
        CHECK(s.State() == "higaki_halted" && s.Lord().phase == Phase::Stagger && s.Lord().staggerTicks == Ticks("hunt_halt"));
        const Tick from = s.Now();
        CHECK(Reach(s, 200, [&] { return Attacking(s.Lord()); }) && MoveOf(s.Lord())->damage > 0 && MoveOf(s.Lord())->id != kCharge);
        CHECK(s.Now() - from <= Ticks("hunt_halt") + 40);
    }
}

// But in his circle he is at home again, however short he has been after him: it has stood there for long enough, and goes farther.
void AtHomeAgain() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const bool inside : {true, false}) {
        Grass s(1, seed);
        const Way braces = [](Grass& g) -> Command {
            if (g.State() != "higaki_charge") { g.Put(g.player, Meadow::Within(Normalized(g.Lord().position) * -10.5f, 0.5f), g.Lord().position); return g.Hero().phase == Phase::Brace ? Lower() : Command{}; }
            return {CommandKind::Brace, ToLord(g), {}};
        };
        CHECK(Reach(s, 60 * 40, [&] { s.Heal(); return !s.runs.empty() && s.runs.back().braced; }, braces));
        CHECK(Reach(s, 100, [&] { return s.State() == "higaki_planted"; }));
        const Vec2 pole = s.Field().at, inwards = Normalized(pole * -1.0f);
        const Tick from = s.Now();
        const Way beside = [&](Grass& g) { const Vec2 at = pole + inwards * (g.Field().circle + (inside ? -2.5f : 4.0f)); g.Put(g.bossId, at, at + inwards); g.Put(g.player, at + inwards * 1.8f, at); return Command{}; };
        CHECK(Reach(s, 500, [&] { s.Heal(); return s.State() != "higaki_planted"; }, beside));                 // he brings the blow that he is in to its end first
        CHECK(s.State() == "higaki_calls" && (inside ? s.Now() - from <= 10 : s.Now() - from >= Ticks("stays_ticks") - 10));
    }
}

// A step aside at the last moment gets anybody out of the way of a run, of one that bends after him as well.
void StepsOutOfIt() {
    int ran = 0, struck = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) for (const int phase : {1, 2}) {
        Grass s(phase, seed);
        const Way hero = [](Grass& g) -> Command {
            if (g.State() == "higaki_charge" || g.Hero().phase != Phase::Idle) return Matador(g);
            const Vec2 off = ToLord(g) * -1.0f;
            return Length(off) > 7.5f ? Command{} : Run(Length(g.Hero().position) > kRing - 1.5f ? Side(Normalized(g.Hero().position)) : Normalized(off));
        };
        for (int i = 0; i < 60 * 60; ++i) { s.Go(hero(s)); s.Heal(); }
        for (const Charge& run : s.runs) { ++ran; struck += run.landed; }
    }
    std::printf("  %d runs at somebody who steps aside at the last moment, %d struck him\n", ran, struck);
    CHECK(ran >= 60 && struck * 20 <= ran);
}

// The first run of a set goes to where somebody stands when he sets off, and whoever keeps running is not there any more. With the third one he has seen where he runs to; and when
// they have not come to a blow for a quarter of a minute he runs after him from the first one on, as he does later.
void LosesPatience() {
    enum { kFirstRun, kThirdRun, kLostIt };
    std::array<int, 3> runs{}, touched{};
    for (std::uint64_t seed = 1; seed <= 16; ++seed) for (const int which : {kFirstRun, kThirdRun, kLostIt}) {
        Grass s(0, seed);
        const auto since = [&] { s.boss.rest = s.Now() - (which == kLostIt ? 900 : 0); };
        CHECK(Reach(s, 60 * 30, [&] { since(); return s.runs.size() == (which == kThirdRun ? 3u : 1u); }, which == kThirdRun ? Way(Matador) : Way(Still)));
        const Vec2 along = Normalized(s.Lord().position * -1.0f), aside = Side(along) * (seed % 2 ? 1.0f : -1.0f);
        s.Put(s.player, s.Lord().position + along * 9.0f - aside * 5.0f, s.Lord().position);
        while (s.State() == "higaki_charge" && s.runs.back().strikes == 0 && s.runs.back().ended == 0) { since(); s.Go(Run(aside)); s.Heal(); }
        const std::size_t i = static_cast<std::size_t>(which);
        ++runs[i]; touched[i] += s.runs.back().strikes > 0;
    }
    std::printf("  runs at somebody who runs across: the first of a set touches him %d times of %d, the third one %d of %d, and when he has lost his patience %d of %d\n", touched[0], runs[0], touched[1], runs[1], touched[2], runs[2]);
    CHECK(touched[0] == 0 && touched[1] * 2 >= runs[1] && touched[2] * 10 >= runs[2] * 9);
}

// Such a run bends after somebody who turns round when he has set off: a degree in a tick and no more, and not in the last three metres.
void Bends() {
    int bent = 0, runs = 0, late = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const int phase : {1, 2}) {
        Grass s(phase, seed);
        const Way far = [](Grass& g) { g.Put(g.player, Meadow::Within(Normalized(g.Lord().position) * -10.5f, 0.5f), g.Lord().position); return Command{}; };
        CHECK(Reach(s, 60 * 40, [&] { s.Heal(); return s.State() == "higaki_charge" && s.Lord().phase == Phase::Active; }, far));
        const Vec2 aside = Side(s.Lord().facing) * (seed % 2 ? 1.0f : -1.0f), first = s.Lord().facing;
        ++runs;
        while (s.State() == "higaki_charge" && s.Lord().phase == Phase::Active) {
            const Vec2 before = s.Lord().facing;
            const float away = Length(ToLord(s));
            s.Go(Run(aside)); s.Heal();
            if (s.State() != "higaki_charge" || s.Lord().phase != Phase::Active) break;
            const float turn = std::fabs(before.x * s.Lord().facing.y - before.y * s.Lord().facing.x);
            CHECK(turn <= 0.0176f);
            if (away < 2.8f) { ++late; CHECK(turn < 0.0001f); }
        }
        bent += Dot(first, s.Lord().facing) < 0.98f;
    }
    std::printf("  %d of %d runs bent after somebody who ran aside; %d ticks near him without a turn\n", bent, runs, late);
    CHECK(bent * 2 >= runs && late >= 20);
}

// The second run goes through the banner, but not when the horse that he knows lies in the way there.
void NotThroughTheHorse() {
    for (const bool knows : {false, true}) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Grass s(0, seed);
        CHECK(Reach(s, 60 * 20, [&] { return s.runs.size() == 1 && s.State() == "higaki_turns"; }, Matador));
        if (knows) s.boss.count |= 32;
        const Vec2 beyond = Normalized(kHorseAt);
        s.Put(s.bossId, beyond * 11.4f, {});
        s.Put(s.player, Side(beyond) * 9.0f, s.Lord().position);
        CHECK(Reach(s, 400, [&] { return s.runs.size() == 2 && s.runs.back().ended > 0; }));
        CHECK(s.runs.back().thing == !knows && (!knows || Length(s.runs.back().to - s.runs.back().from) > 6.0f));          // nor does he stop before it
    }
}

// Only the horse teaches him the horse: a cart breaks, and he has learnt nothing from it.
void LearnsFromTheHorse() {
    Grass s;
    for (const Vec2 thing : {kCartAt[0], kHorseAt}) {
        const Vec2 in = Normalized(thing) * -1.0f, behind = Meadow::Within(thing - in * 1.9f, 0.5f);
        const std::size_t before = s.runs.size();
        s.Put(s.bossId, thing + in * 8.0f, thing);
        s.boss.step = 0;
        CHECK(Reach(s, 1200, [&] { return s.runs.size() > before && s.runs.back().thing; }, [&](Grass& g) { g.Put(g.player, behind, g.Lord().position); return Command{}; }));
        s.Go({});
        CHECK(((s.boss.count & 32) != 0) == (Length(thing - kHorseAt) < 0.1f));
        CHECK(Reach(s, 400, [&] { return s.Lord().phase == Phase::Idle; }));
    }
}

// A cart is gone after one run, however many shots it would have withstood. And if one ever did stand, it would teach him nothing about the horse.
void ThroughAnyCart() {
    for (const int hits : {1, 3, 99, 1000}) for (int what = 0; what < 2; ++what) {
        Grass s;
        for (const Vec2 at : kCartAt) {
            const auto cart = std::find_if(s.world.Props().begin(), s.world.Props().end(), [&](const Prop& prop) { return Length(prop.position - at) < 0.1f; });
            CHECK(cart != s.world.Props().end());
            PropDef other = cart->def;
            other.hits = hits;
            CHECK(s.world.RemoveProp(cart->id));
            s.world.AddProp(other);
        }
        const Vec2 thing = kCartAt[what], in = Normalized(thing) * -1.0f, behind = Meadow::Within(thing - in * 1.9f, 0.5f);
        s.Put(s.bossId, thing + in * 8.0f, thing);
        s.boss.step = 0;
        CHECK(Reach(s, 1200, [&] { return !s.runs.empty() && s.runs.back().thing; }, [&](Grass& g) { g.Put(g.player, behind, g.Lord().position); return Command{}; }));
        s.Go({});
        CHECK(s.State() == "higaki_halted" && s.Lord().staggerTicks == Ticks("halt_ticks"));
        CHECK(s.carts[static_cast<std::size_t>(what)] == (hits > 99) && s.carts[static_cast<std::size_t>(1 - what)] && (s.boss.count & 32) == 0);
    }
    CHECK(His(kCharge).breaks == 99 && His("move_higaki_shoulder").breaks == 99);
}

// Whoever stands before the horse that he knows, and steps aside at the last moment, has him stop short of it, and not run into it.
void ShortOfTheHorse() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Grass s(0, seed);
        s.boss.count |= 32;
        const Vec2 from = Vec2{kHorseAt.x, 4.5f}, stands = kHorseAt + Vec2{0, 2.4f};
        s.Put(s.bossId, from, stands);
        s.boss.timer = s.Now(); s.boss.step = 1;                                                            // he has walked for long enough: he runs from here
        CHECK(Reach(s, 300, [&] { return !s.runs.empty() && s.runs.back().ended > 0; }, [&](Grass& g) {
            if (g.runs.empty() || g.Lord().phase != Phase::Active) { g.Put(g.player, stands, g.Lord().position); return Command{}; }
            return Length(ToLord(g)) < 3.6f && g.Hero().phase == Phase::Idle ? Dodge(Vec2{seed % 2 ? 1.0f : -1.0f, 0}) : Command{};
        }));
        CHECK(!s.runs.back().thing && !s.runs.back().landed && Length(s.runs.back().to - kHorseAt) < 3.4f && s.State() != "higaki_halted");
    }
}

// Something in his way that the core does not know: he does not run on against it.
void HeldFast() {
    Grass s;
    CHECK(Reach(s, 900, [&] { return s.Lord().phase == Phase::Active && s.State() == "higaki_charge" && Length(s.Lord().position) < 9.0f; }, Matador));
    const Vec2 at = s.Lord().position, on = at + s.Lord().facing;
    int held = 0;
    while (s.Lord().phase == Phase::Active && held < 60) { s.Put(s.bossId, at, on); s.Go({}); ++held; }
    CHECK(held <= 8 && s.Lord().phase == Phase::Recovery);
}

// With the edge of the horse between them he could reach somebody with any of his blows, but his body does not go through it: only what goes over it.
void OverItsEdge() {
    int over = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Grass s(2, seed);
        s.boss.count |= 32;                                                                                 // he has run into it before
        for (int i = 0; i < 60 * 30; ++i) {
            const std::size_t before = s.swings.size();
            s.Put(s.player, kHorseAt + Vec2{1.3f, 1.25f}, kHorseAt + Vec2{-1.3f, 1.25f});
            if (!Attacking(s.Lord()) && s.Lord().phase != Phase::Recovery) s.Put(s.bossId, kHorseAt + Vec2{-1.3f, 1.25f}, s.Hero().position);
            s.Go({}); s.Heal();
            if (s.swings.size() == before || s.swings.back().damage == 0) continue;
            ++over;
            CHECK(s.swings.back().move != "move_higaki_shoulder" && s.swings.back().move != kCharge);
        }
    }
    std::printf("  %d blows over the edge of the horse\n", over);
    CHECK(over >= 40);
}

// Whoever runs round and round him, too fast to be caught on foot, and never strikes: he is run down, in every phase, and has not a quarter of a minute without a blow.
void RoundAndRound() {
    for (int phase = 0; phase < 3; ++phase) for (const float radius : {7.5f, 9.0f, 10.5f}) {
        int left = 0; Tick longest = 0, last = 0; float seconds = 0;
        const int fights = kSlowBuild ? 1 : 10;
        for (int seed = 1; seed <= fights; ++seed) {
            Meadow s(static_cast<std::uint64_t>(seed), Hero());
            s.Set(phase);
            const float turns = seed % 2 ? 1.0f : -1.0f;
            last = 0;
            int i = 0;
            for (; i < 60 * 420 && s.Hero().phase != Phase::Dead; ++i) {
                const Vec2 at = s.Hero().position, out = Normalized(at);
                s.Step(s.Hero().phase == Phase::Idle ? Run(Normalized(Side(out) * turns + out * ((radius - Length(at)) * 0.8f))) : Command{});
                if (Attacking(s.Lord()) && MoveOf(s.Lord())->damage > 0) last = s.world.Now();
                longest = std::max(longest, s.world.Now() - last);
            }
            left += s.Hero().phase != Phase::Dead; seconds += static_cast<float>(i) / 60.0f;
        }
        std::printf("  round and round, phase %d, %.1f m from the mound: %d of %d still run after seven minutes; %.0f s; at most %d ticks without a blow\n", phase + 1, static_cast<double>(radius), left, fights, static_cast<double>(seconds / static_cast<float>(fights)), static_cast<int>(longest));
        CHECK(left == 0 && longest <= 1200);
    }
}

// ---- Alone -----------------------------------------------------------------------------------------------------------------------------

// The men sit down at once, whoever they fought for. He puts the banner back on its mound, where nobody can win it any more, and there is no circle round it.
void AloneAtLast() {
    for (int whose = 0; whose < 3; ++whose) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Grass s(1, seed);
        const int planted = 1 + static_cast<int>(seed) % 3;
        CHECK(Reach(s, 60 * 60, [&] { s.Heal(); return s.plantings == planted; }));
        for (int i = 0; i < static_cast<int>(seed) * 97; ++i) { s.Go({}); s.Heal(); }                      // in the middle of whatever he is at
        if (whose == 1) { s.world.GiveField(FieldOwner::Player, 4); for (int i = 0; i < 70; ++i) s.Go({}); }
        s.Body().health = s.Lord().def.maxHealth * (Def().phases[2].healthBelow - 0.01f);
        if (whose == 2) s.Body().unhurt = 0;
        s.Go({}); s.Go({});
        CHECK(s.boss.bossPhase == 2 && s.State() == "higaki_alone" && s.Field().owner == FieldOwner::Nobody && !s.Field().open);
        CHECK(s.Standing(Team::Enemy) == 0 && s.Standing(Team::Player) == 0);
        CHECK(Reach(s, 60 * 40, [&] { s.Heal(); return s.Field().prop != 0 && Length(s.Field().at) < 0.01f; }, [](Grass& g) { return Run(Normalized(g.Lord().position) * -1.0f); }));
        CHECK(s.Field().circle == 0);
        for (int i = 0; i < 400; ++i) { s.Put(s.player, {0.8f, 0}, s.Lord().position); s.Go({}); s.Heal(); CHECK(s.Standing(Team::Enemy) + s.Standing(Team::Player) == 0); }
        CHECK(s.Field().owner == FieldOwner::Nobody && s.Field().progress == 0 && s.Lord().fieldShare == 1);
    }
}

// Whoever stays at him gets two blows before he is open, then three, then four, and never more. A string ends sooner when nobody is there any more. One blow is one entry here,
// the second cut included.
void Strings() {
    const auto count = [](Grass& s, int ticks, const Way& hero) {
        std::vector<int> rows; int row = 0;
        for (int i = 0; i < ticks; ++i) {
            const std::size_t before = s.swings.size();
            s.Go(hero(s)); s.Heal();
            if (s.swings.size() > before && s.swings.back().damage > 0 && s.swings.back().move != kCut2) ++row;
            if (s.Lord().phase == Phase::Recovery && s.swings.back().move != kCut1 && s.swings.back().recovered == 30 && row > 0) { rows.push_back(row); row = 0; }          // open
        }
        return rows;
    };
    const Way stays = [](Grass& g) { return Length(ToLord(g)) > 2.0f ? Run(ToLord(g)) : Command{}; };
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Grass s(2, seed);
        std::vector<int> rows = count(s, 60 * 45, stays);
        CHECK(rows.size() >= 5);
        if (rows.size() < 5) continue;
        CHECK(rows[0] == 2 && rows[1] == 3);
        for (std::size_t i = 2; i < rows.size(); ++i) CHECK(rows[i] <= Ticks("string_most") && rows[i] >= 2);
        CHECK(*std::max_element(rows.begin(), rows.end()) == Ticks("string_most"));
    }
    // Gone after the first blow: he does not strike the air three times, and lies open.
    Grass s(2, 9);
    CHECK(Reach(s, 900, [&] { return s.Lord().phase == Phase::Active; }, stays));
    const std::size_t before = s.swings.size();
    const Way leaves = [](Grass& g) { return Run(Normalized(ToLord(g)) * -1.0f); };
    CHECK(Reach(s, 200, [&] { return s.Lord().phase == Phase::Recovery && s.swings.back().recovered >= 30; }, [&](Grass& g) { g.Put(g.player, Meadow::Within(g.Lord().position - Normalized(g.Lord().position) * 6.0f, 0.5f), g.Lord().position); return leaves(g); }));
    CHECK(s.swings.size() <= before + 1);
}

// ---- What holds in every fight -----------------------------------------------------------------------------------------------------------

// In whole fights of all sorts of people: whose the men are is clear 60 ticks after the banner has changed hands; nobody gets up who has gone down; nobody is struck by his
// own; never more than six bodies; every blow is to be seen for long enough; and when he falls the fight is over.
void Watched(int part) {
    const Habits people[] = {BannerSeize(), Reacts(Leaves()), FirstTime(), Reacts(Ignores()), NoMechanic(), Reacts(Lures()), Hides(), Reacts(ByAccident())};
    std::set<std::string> heard;
    long steps = 0; int changes = 0, mine = 0, downs = 0;
    for (std::uint64_t seed = 1; seed <= (kSlowBuild ? 2u : 25u); ++seed) {
        const Habits& habits = people[part];
        Kitted kit = Prepared(seed + 700);
        Meadow s(seed + 700, kit.hero);
        BoonEffects effects(Four().content, kit.run);
        effects.EnterRoom(s.world, s.player);
        Soldier bot(habits, seed);
        std::set<FighterId> down;
        FieldOwner owner = s.Field().owner;
        Tick changed = -1000;
        for (int i = 0; i < 60 * 240 && !s.Down() && s.Hero().phase != Phase::Dead; ++i) {
            s.Step(bot(s));
            ++steps;
            const Tick now = s.world.Now();
            CHECK(s.world.Fighters().size() == 6);
            if (s.Field().owner != owner) { owner = s.Field().owner; changed = now; ++changes; }
            for (const FighterId id : s.men) {
                const Fighter& man = *s.world.Find(id);
                const bool stands = InFight(man);
                if (man.phase == Phase::Down || man.phase == Phase::Dead) downs += down.insert(id).second;
                if (down.count(id)) CHECK(!stands);
                if (stands && now - changed > 60) CHECK((man.team == Team::Player && owner == FieldOwner::Player) || (man.team == Team::Enemy && owner == FieldOwner::Enemy));
                if (stands && s.boss.bossPhase == 2) CHECK(now - changed <= 60);
            }
            for (const CombatEvent& e : s.world.Events()) {
                if (e.attacker < 0 || e.target < 0 || e.attacker == e.target) continue;
                const Fighter &from = *s.world.Find(e.attacker), &to = *s.world.Find(e.target);
                if (from.team == Team::Player && to.team == Team::Player) CHECK(false);
                mine += from.id == s.player && s.IsMan(to.id);
            }
        }
        if (s.Down()) { CHECK(s.Standing(Team::Enemy) == 0); for (int i = 0; i < 300; ++i) { s.Step({}); CHECK(s.Standing(Team::Enemy) == 0); } }
        for (const Charge& run : s.runs) if (run.strikes > 0) CHECK(run.strikes - run.began >= 60);
        heard.insert(s.heard.begin(), s.heard.end());
    }
    std::printf("  %-38s %ld ticks, the banner changed hands %d times, %d blows of the hero at his men, %d men went down\n", people[part].name, steps, changes, mine, downs);
    const std::set<std::string> all{"", "higaki_charge", "higaki_turns", "higaki_halted", "higaki_carry", "higaki_planted", "higaki_calls", "higaki_pole", "higaki_alone"};
    for (const std::string& state : heard) CHECK(all.count(state) == 1);
    if (part == 2 && !kSlowBuild) CHECK(heard == all);
    CHECK(changes > 0);
}

// The hero beside his own men, and cuts wherever he looks: nothing happens to them.
void OwnMen() {
    Grass s;
    s.world.GiveField(FieldOwner::Player, 4);
    for (int i = 0; i < 61; ++i) s.Go({});
    int blows = 0;
    s.watch = [&](Meadow& m) { for (std::size_t i = 0; i < 4; ++i) if (InFight(m.Man(i))) m.world.SetTransform(m.men[i], m.Hero().position + Vec2{1.0f, -0.9f + 0.6f * static_cast<float>(i)}, {1, 0}); };
    for (int i = 0; i < 300; ++i) {
        s.world.SetTransform(s.player, {-6, 5}, {1, 0});
        s.Body().hitstop = 5; s.world.SetTransform(s.bossId, {9, -5}, {-1, 0});                            // he is far away
        std::vector<float> health;
        for (const FighterId id : s.men) health.push_back(s.world.Find(id)->health);
        s.Go(i % 45 == 0 ? Cut({1, 0}, kHeavy) : Command{});
        blows += s.Hero().phase == Phase::Active;
        for (std::size_t k = 0; k < s.men.size(); ++k) CHECK(s.Man(k).health == health[k]);
    }
    CHECK(blows >= 12);
}

// A field without marks: he runs from ring to ring, and plants it round the mound.
void WithoutMarks() {
    Grass s(0, 3, Def(), false);
    for (int i = 0; i < 60 * 40; ++i) { s.Go(Matador(s)); s.Heal(); }
    CHECK(s.runs.size() >= 6);
    for (const Charge& run : s.runs) CHECK(Length(run.to) < kRing + 0.5f);
    Grass t(1, 3, Def(), false);
    for (int i = 0; i < 60 * 60; ++i) { t.Go({}); t.Heal(); }
    CHECK(t.plantings == 4 && std::fabs(Length(t.Field().at) - 7.0f) < 1.0f);
}

// One blow takes him past two phases, at any moment of the fight: he comes to the last one all the same, and the fight can be won.
void Skips() {
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Grass s(static_cast<int>(seed % 2), seed);
        for (int i = 0; i < 90 + static_cast<int>(seed) * 23; ++i) { s.Go({}); s.Heal(); }
        s.world.Inflict(s.player, s.bossId, s.Lord().health - s.Lord().def.maxHealth * 0.2f, 0, kKatana);
        s.Go({}); s.Go({});
        CHECK(s.boss.bossPhase == 2 && s.State() == "higaki_alone" && s.Field().owner == FieldOwner::Nobody);
        CHECK(Reach(s, 60 * 40, [&] { return s.Field().prop != 0 && Length(s.Field().at) < 0.01f && s.Field().circle == 0; }, [](Grass& g) { return Run(Normalized(g.Lord().position) * -1.0f); }));
        CHECK(Reach(s, 900, [&] { return Attacking(s.Lord()) && MoveOf(s.Lord())->damage > 0; }, [](Grass& g) { return Length(ToLord(g)) > 2.0f ? Run(ToLord(g)) : Command{}; }));
        s.world.Inflict(s.player, s.bossId, 5000, 0, kKatana); s.Go({});
        CHECK(s.Down() && s.Standing(Team::Enemy) == 0);
    }
}

std::uint64_t Trace(std::uint64_t seed, const Habits& habits) {
    Kitted kit = Prepared(seed);
    Meadow s(seed, kit.hero);
    BoonEffects effects(Four().content, kit.run);
    effects.EnterRoom(s.world, s.player);
    Soldier bot(habits, seed);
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
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const Habits& habits : {BannerSeize(), FirstTime(), Hides()}) {
        const std::uint64_t one = Trace(seed, habits);
        CHECK(one == Trace(seed, habits));
        different.insert(one);
    }
    CHECK(different.size() == 24);
}

// ---- Whole fights: DESIGN.md 4.5 -------------------------------------------------------------------------------------------------------------

constexpr int kFights = kSlowBuild ? 6 : 200;
constexpr float kPaper = 45 + 30 + 20;                          // seconds, DESIGN.md 4.3
const Tally& Answer() { static const Tally t = Fight(As(BannerSeize()), 1, kFights); return t; }

void WholeAnswer() {
    const Tally& t = Answer();
    Show("the answer: BannerSeize", t);
    ShowWhy(t);
    if (kSlowBuild) return;
    CHECK(t.Rate() >= 0.8f && t.endless == 0);
    CHECK(t.Won() >= kPaper * 0.7f && t.Won() <= kPaper * 1.3f);
    CHECK(t.braced * 10 >= t.fights * 9 && t.cut >= t.fights && t.taken * 10 >= t.fights * 9);           // it wins by his rules and not beside them
    CHECK(t.phaseSeconds[2] <= t.won * 0.4f);                                                             // from the end of the second phase on: with the way back to the mound
}
void PhaseAnswer(int phase, bool boons) {
    const Tally t = Fight(As(BannerSeize()), 1, kFights, {phase, boons});
    Show("  phase " + std::to_string(phase + 1) + (boons ? "" : ", without a boon"), t);
    if (!kSlowBuild) CHECK(t.Rate() >= (boons ? 0.9f : 0.8f) && (!boons || t.Lost() < 35));              // no phase asks for a boon
}
// The other answers to his runs and to his circle, and a human eye: all of them lead through.
void Others(const Habits& habits) {
    const Tally t = Fight(As(habits), 1, kFights);
    Show(std::string(habits.name) + ", " + habits.eyes.name, t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.8f && t.endless == 0);
}
void OneTrick(const char* name, Command (*bot)(Meadow&)) {
    const Tally t = Fight(Later(bot), 1, kSlowBuild ? kFights : 400);
    Show(std::string("only ") + name, t);
    CHECK(kSlowBuild || t.wins * 20 <= t.fights);
}
void Locked() {
    const Tally t = Fight(As(LockedOn()), 1, kFights), &answer = Answer();
    Show(LockedOn().name, t);
    CHECK(kSlowBuild || ((t.Rate() * 2 < answer.Rate() || t.Won() >= 1.4f * answer.Won()) && t.endless * 50 <= t.fights));
}
void FirstMeeting() {
    const Tally t = Fight(As(FirstTime()), 1, kSlowBuild ? 20 : 1600);
    Show("the first meeting", t);
    ShowWhy(t);
    CHECK(t.endless == 0);                                                                                  // somebody who stands beside him once made him stand there for ever
    if (!kSlowBuild) CHECK(t.Rate() >= 0.25f && t.Rate() <= 0.4f);
}
// Somebody of middling skill, who learns from each meeting. The first one is no wall and no gift, and nobody of them is stuck: the third one is better than the first.
void Meetings() {
    float rate[7] = {};
    for (const int number : {1, 2, 3, 4, 6}) {
        const Tally t = Fight(As(Meeting(number)), 20001, 20000 + (kSlowBuild ? 10 : 400));
        Show("meeting " + std::to_string(number), t);
        ShowWhy(t);
        CHECK(t.endless == 0);
        rate[number] = t.Rate();
    }
    if (!kSlowBuild) CHECK(rate[1] >= 0.2f && rate[1] <= 0.45f && rate[2] > rate[1] && rate[3] > rate[2] && rate[6] >= 0.8f);
}
void Without() {
    const Tally t = Fight(As(NoMechanic()), 1, kSlowBuild ? kFights : 800), &answer = Answer();
    Show(NoMechanic().name, t);
    ShowWhy(t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.1f && t.Rate() <= 0.4f && t.Won() >= 1.4f * answer.Won() && t.endless * 100 <= t.fights);
}
// Everything right, and neither the pole nor the way out of his circle, and he forces himself to it: he holds back a blow that would meet the pole too, and when a dodge has carried
// him out he goes back in at once.
void Ignored(const Habits& habits) {
    const Tally t = Fight(As(habits), 1, kSlowBuild ? kFights : 600);
    Show(std::string(habits.name) + ", " + habits.eyes.name, t);
    CHECK(kSlowBuild || t.wins * 10 <= t.fights);
}
// The same person without forcing himself: he never means to cut it or to leave, but he moves as he likes. A dodge carries him out now and then, Higaki comes after him for a string,
// and a blow may meet the pole. Who answers everything wins like that, and needs more than twice the time; who overlooks as much as anybody on his first evening does not.
void OnlyByAccident() {
    const Tally t = Fight(As(Reacts(ByAccident())), 1, kFights), first = Fight(As(Sees(ByAccident())), 1, kSlowBuild ? kFights : 400), &answer = Answer();
    Show(std::string(ByAccident().name) + ", 15-25 ticks", t);
    Show(std::string(ByAccident().name) + ", first meeting", first);
    if (!kSlowBuild) CHECK((t.wins == 0 || t.Won() >= 1.8f * answer.Won()) && t.endless * 50 <= t.fights && first.wins * 10 <= first.fights && first.endless == 0);
}
// Behind the horse and the carts, and out only for what is open: seven minutes, and it is over in nine fights of ten. Whoever answers each blow that comes over the horse wins, and
// needs more than twice the time; whoever does not is dead in four of five.
void Hidden(const Habits& habits, bool first) {
    const Tally t = Fight(As(habits), 1, first && !kSlowBuild ? 400 : kFights), &answer = Answer();
    Show(std::string(habits.name) + ", " + habits.eyes.name, t);
    ShowWhy(t);
    if (!kSlowBuild) CHECK(t.endless * 10 <= t.fights && (first ? t.wins * 5 <= t.fights : t.Won() >= 1.8f * answer.Won()));
}
// Eight metres away from him all the time, and a braced spear for each run: it goes on in the later phases, but he stays at whoever has held him up, and it is over in the end. It
// never beats the answer: with the same eyes it wins far more seldom, and it takes twice the time.
void KeptAway() {
    const Tally t = Fight(As(Reacts(Keeps())), 1, kFights), first = Fight(As(Sees(Keeps())), 1, kSlowBuild ? kFights : 400), honest = Fight(As(Sees(BannerSeize())), 1, kSlowBuild ? kFights : 400), &answer = Answer();
    Show(std::string(Keeps().name) + ", 15-25 ticks", t);
    Show(std::string(Keeps().name) + ", first meeting", first);
    Show("the answer, first meeting", honest);
    for (int phase = 1; phase < 3; ++phase) {
        const Tally part = Fight(As(Reacts(Keeps())), 1, kFights, {phase});
        Show("  phase " + std::to_string(phase + 1), part);
        CHECK(kSlowBuild || part.endless * 20 <= part.fights);
    }
    if (!kSlowBuild) CHECK(t.Won() >= 1.8f * answer.Won() && t.endless * 20 <= t.fights && first.endless * 20 <= first.fights && first.Rate() <= 0.55f && first.Rate() * 1.4f <= honest.Rate());
}
void AddWithNeeds(const std::string& id, std::vector<std::string>& all) {
    if (std::find(all.begin(), all.end(), id) != all.end()) return;
    for (const std::string& need : Boon(Four().content, id).requires_) AddWithNeeds(need, all);
    all.push_back(id);
}
// No boon wears him down in his circle in place of the player, whatever else he has found on his way. The best of them may help one in four, all together one in ten.
void WithBoons(const std::vector<std::vector<std::string>>& bags, int fights) {
    int wins = 0;
    std::vector<std::pair<int, std::string>> each;
    std::set<std::vector<std::string>> asked;
    for (const std::vector<std::string>& bag : bags) {
        Trial trial;
        for (const std::string& id : bag) AddWithNeeds(id, trial.extra);
        std::vector<std::string> sorted = trial.extra;
        std::sort(sorted.begin(), sorted.end());
        if (!asked.insert(sorted).second) continue;                                                      // the same in another order
        const Tally t = Fight(As(Reacts(Ignores())), 5001, 5000 + fights, trial);
        wins += t.wins;
        std::string names;
        for (const std::string& id : trial.extra) names += " " + id.substr(5);
        each.push_back({t.wins, names});
    }
    std::stable_sort(each.begin(), each.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    const int all = fights * static_cast<int>(asked.size());
    std::printf("  neither cuts nor leaves, with %zu bags of boons: %d of %d won; the best:", asked.size(), wins, all);
    for (std::size_t i = 0; i < std::min<std::size_t>(each.size(), 4); ++i) std::printf("%s %d,", each[i].second.c_str(), each[i].first);
    std::printf(" of %d\n", fights);
    CHECK(!asked.empty() && (kSlowBuild || (wins * 10 <= all && each[0].first * 4 <= fights)));
}
void EveryBoon(int part, int parts) {
    std::vector<std::vector<std::string>> bags;
    int at = 0;
    for (const BoonDef& boon : Four().content.boons) if (at++ % parts == part) bags.push_back({boon.id});
    WithBoons(bags, kSlowBuild ? 1 : 100);
}
// The trap, the shock after a brace, the fire and the shared wound strike without him (DESIGN.md 4.5), and so does the image with its trap. 借刃 beside them: it is the one that
// turns his parries into the posture of a boss.
void Pairs(int part) {
    const std::vector<std::string> alone{"boon_shadow_stitch", "boon_brace_shock", "boon_corpse_fire", "boon_shared_wound"};
    std::vector<std::vector<std::string>> bags;
    if (part == 0) { bags.push_back({"boon_afterimage", "boon_shadow_stitch"}); for (std::size_t i = 0; i < alone.size(); ++i) for (std::size_t k = i + 1; k < alone.size(); ++k) bags.push_back({alone[i], alone[k]}); }
    else for (const std::string& id : alone) bags.push_back({"boon_moon_debt", id});
    WithBoons(bags, kSlowBuild ? 1 : 200);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    std::vector<std::function<void()>> jobs{
        [] { Numbers(); Runs(); }, Seen, [] { Braced(); MeetsSomebody(); Thrown(); BesideTheMouth(); }, RunsInto, TheMen, WhereTo, Plants, [] { CutDown(); CutAnywhere(); }, [] { BrokenOff(); OnHisWay(); }, [] { Shut(); ComesCloser(); }, DrawnOut, Harder, PaysBack, NotShaken, InItsShade, InHisWay, StringsOutside, AtTheMen, NotBoth, Hunts, [] { HeldForAMoment(); StepsOutOfIt(); }, [] { LosesPatience(); Bends(); HeldFast(); OverItsEdge(); NotThroughTheHorse(); LearnsFromTheHorse(); ThroughAnyCart(); ShortOfTheHorse(); AtHomeAgain(); }, RoundAndRound, AloneAtLast, Strings, OwnMen, WithoutMarks, Skips, Same,
        [] { Watched(0); Watched(1); }, [] { Watched(2); Watched(3); }, [] { Watched(4); Watched(5); }, [] { Watched(6); Watched(7); },
        WholeAnswer, [] { for (int p = 0; p < 3; ++p) { PhaseAnswer(p, true); PhaseAnswer(p, false); } }, [] { Others(Reacts(BannerSeize())); Others(StepsAside()); }, [] { Others(Reacts(Lures())); Others(Reacts(Leaves())); },
        [] { OneTrick("dodge", OnlyDodge); OneTrick("guard", OnlyGuard); OneTrick("back away", OnlyBack); }, [] { OneTrick("strike", OnlyMash); OneTrick("strike hard", OnlyHeavy); OneTrick("thrust", OnlyThrust); },
        [] { OneTrick("brace", OnlyBrace); OneTrick("parry", OnlyParry); OneTrick("plant and stand", OnlyPlants); }, Locked, Without, FirstMeeting, Meetings,
        [] { Ignored(Ignores()); }, [] { Ignored(Reacts(Ignores())); }, [] { Hidden(Hides(), false); }, [] { Hidden(Reacts(Hides()), false); }, [] { Hidden(Sees(Hides()), true); }, OnlyByAccident, KeptAway, [] { Pairs(0); }, [] { Pairs(1); }};
    for (int part = 0; part < 4; ++part) jobs.push_back([part] { EveryBoon(part, 4); });
    for (int job = 0; job < static_cast<int>(jobs.size()); ++job) if (shard.Owns(job)) jobs[static_cast<std::size_t>(job)]();
    return Report("boss_higaki");
}
