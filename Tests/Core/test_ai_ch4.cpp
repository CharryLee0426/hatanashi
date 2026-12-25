// The two enemies of chapter 4 in the simulated room: what each of them does and never does, that the right answer of DESIGN.md 3.3 beats him while the wrong ones and the
// ways of the enemies he resembles do not, what a drum is worth, and how every group of the chapter with one of them in it plays out.
// Shards: 6
//
// The programs that fight here notice a change after 15 to 30 ticks and know one idea. They say nothing about how it feels to play against them.
#include "BotsCh4.h"
#include "Hash.h"
using namespace ch4;

namespace {

constexpr float kTough = 1.0e6f;
const Bot kNobody = [](Sim&) { return Command{}; };

// A flat yard of ten metres, the player where the test wants him.
Field Yard(std::uint64_t seed, Vec2 hero = {}, int capacity = 2, float health = kTough, FighterDef who = Old4()) {
    static const career::Place place = [] { career::Place p; p.edge = 10; p.start = {-7.5f, 0}; p.spawns = career::Ring(10); return p; }();
    who.maxHealth = health;
    Field s(place, seed, who, capacity);
    s.world.SetTransform(s.player, hero, {1, 0});
    return s;
}
const Fighter& Of(const Sim& s, FighterId id) { return *s.world.Find(id); }
Fighter& Change(Sim& s, FighterId id) { return *s.world.FindMutable(id); }
BrainMemory& Mind(Sim& s, FighterId id) { for (Actor& a : s.enemies) if (a.id == id) return a.memory; std::abort(); }
bool Does(const Fighter& f, const std::string& move) { const MoveDef* m = MoveOf(f); return m && m->id == move; }
bool Begins(const Fighter& f) { return MoveOf(f) && f.phase == Phase::Startup && f.phaseTick == 0 && f.hitstop == 0; }
bool Begins(const Fighter& f, const std::string& move) { return Does(f, move) && Begins(f); }
bool Hears(const Sim& s, FighterId id) { return s.tokens.Hears(id, Of(s, id).position, s.world.Now()); }
void Tough(Sim& s, FighterId id) { Change(s, id).def.maxHealth = Change(s, id).health = kTough; }
void Tune(Sim& s, FighterId id, const std::string& what, float value) { for (Actor& a : s.enemies) if (a.id == id) for (auto& [name, number] : a.def.tuning) if (name == what) number = value; }
float Struck(const Sim& s, FighterId by, const std::string& move = {}) { float n = 0; for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.attacker == by && (move.empty() || e.moveId == move)) n += e.damage; return n; }
// Steps until something is true; -1 when it does not come true in time.
template <class Until> int Steps(Sim& s, const Bot& hero, int most, Until until) {
    for (int i = 1; i <= most; ++i) { StepRoom(s, hero(s)); if (until()) return i; }
    return -1;
}
void Marks(Sim& s, const std::vector<Vec2>& at) {
    std::vector<PointDef> points;
    for (const Vec2 one : at) points.push_back({"drum", static_cast<int>(points.size()), one, Normalized(one) * -1.0f, 0.5f});
    s.world.SetPoints(points);
}
const std::string kWide = "move_monk_sweep_1", kBack = "move_monk_sweep_2", kDrop = "move_monk_drop", kButt = "move_monk_butt";
const std::string kBeat = "move_drummer_beat", kStrokes = "move_drummer_signal", kStick = "move_drummer_stick";
const MoveDef& MoveOfHis(const std::string& who, const std::string& move) { return MoveNamed(Foe(who).fighter, move); }
// Walks to him and stays at his chest, or at any other distance.
Bot Keeps(FighterId at, float metres, float slack = 0.15f) {
    return [=](Sim& s) { const Vec2 to = Of(s, at).position - s.Hero().position; const float off = Length(to) - metres; return std::fabs(off) < slack ? Command{} : Run(Normalized(to) * (off > 0 ? 1.0f : -1.0f)); };
}
// A banner that nothing cuts down, planted where he stands.
FighterDef WithPole() { FighterDef hero = Old4(); hero.banner.hits = 1 << 20; return hero; }
bool Plants(Sim& s) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return Steps(s, kNobody, 120, [&] { return s.world.BannerOf(s.player) != nullptr; }) > 0; }

// ---- What is true of both ----------------------------------------------------------------------------------------------------------------

void NobodyThere() {
    for (const std::string& id : {kMonk, kDrummer}) {
        const EnemyDef& def = Foe(id);
        for (const FighterId target : {kNoFighter, 99, 0, 1}) {                     // nobody, nobody any more, himself, a comrade
            CombatWorld w; AttackTokens tokens(2); Rng rng(5); BrainMemory memory;
            const FighterId self = w.Add(def.fighter, Team::Enemy, {}, {1, 0}); w.Add(def.fighter, Team::Enemy, {1, 0}, {1, 0});
            for (int i = 0; i < 400; ++i) {
                const Command c = ThinkEnemy(def, memory, w, self, target, tokens, rng);
                CHECK(c.kind != CommandKind::Attack && tokens.InUse() == 0 && memory.mechanicState.empty());
                w.Submit(self, c); w.Step(true);
            }
            CHECK(Length(w.Find(self)->position) == 0 && w.Find(self)->phase == Phase::Idle);
        }
        // The hero dies, or he does, at any moment: the turn is given back, nothing is shown any more, no drum is heard and nobody strikes the dead.
        for (const bool heroDies : {true, false}) for (int when = 40; when < 640; when += 37) {
            Field s = Yard(7, {}, 1);
            const FighterId self = s.Join(id, {4, 0}), other = s.Join(kSpear, {-9, 0});
            for (int i = 0; i < when; ++i) StepRoom(s, {});
            Fighter& dies = Change(s, heroDies ? s.player : self);
            dies.health = 0; dies.phase = Phase::Dead; dies.moveIndex = -1;
            StepRoom(s, {});
            if (!heroDies) CHECK(!Hears(s, other));
            for (int i = 0; i < 240; ++i) { StepRoom(s, {}); CHECK(!Starts(Of(s, self)) || i == 0); }
            CHECK(!s.tokens.Holds(self) && Mind(s, self).mechanicState.empty());
        }
    }
}

// No more of them strike than may, every blow is announced long enough and fixed in time, and none begins out of reach.
void Rules() {
    const std::vector<std::vector<std::string>> groups = {{kMonk}, {kMonk, kMonk, kSpear}, {kMonk, kDrummer, kSwarmer, kSwarmer}, {kDrummer, kDrummer, kMonk, kMonk}, {kDrummer, kSpear, kSwarmer}};
    std::set<std::string> seen;
    int oneMore = 0;
    for (const auto& ids : groups) for (std::uint64_t seed = 1; seed <= 10; ++seed) for (const int capacity : {1, 2, 4}) {
        Field s = Yard(seed, {}, capacity);
        for (std::size_t i = 0; i < ids.size(); ++i) s.Join(ids[i], {i % 2 == 0 ? 7.0f : -7.0f, static_cast<float>(i) * 2.0f - 3.0f});
        for (const Actor& a : s.enemies) Tough(s, a.id);
        const Bot hero = With(Thinks(seed % 2 ? SweepIdea::Parry : SweepIdea::StepsIn))(seed);
        std::map<FighterId, Vec2> facing;
        int drummed = -10000;
        for (int i = 0; i < 1800; ++i) {
            StepRoom(s, hero(s));
            int striking = 0;
            for (const Actor& a : s.enemies) {
                const Fighter& f = Of(s, a.id);
                const MoveDef* m = MoveOf(f);
                if (f.def.id != kDrummer && Hears(s, a.id)) drummed = i;
                striking += Attacking(f) && m->damage > 0;
                if (IsOurs(f.def.id) && Begins(f)) {
                    seen.insert(m->id);
                    if (m->damage > 0) CHECK(f.action.startup >= (m->telegraph == Telegraph::Normal ? 20 : 36));
                    if (m->damage > 0 && m->id != kBack) CHECK(Length(s.heroBefore - f.position) <= m->range + m->lunge + s.Hero().def.radius);
                }
                const bool fixed = IsOurs(f.def.id) && Attacking(f) && f.phaseTick > 0 && f.hitstop == 0 && (f.phase == Phase::Active || f.phaseTick >= f.action.tracking);
                if (fixed) CHECK(Dot(f.facing, facing[f.id]) > 0.9999f);
                facing[f.id] = f.facing;
            }
            CHECK(striking <= std::min(capacity + (i - drummed < 150 ? 1 : 0), AttackTokens::kMostAttackers));      // whoever has begun while it was heard may end what he began
            oneMore += striking > capacity;
        }
    }
    CHECK(oneMore > 0);                                                             // the drum lets one more of them come
    for (const std::string& move : {kWide, kBack, kDrop, kButt, kBeat, kStrokes, kStick}) {
        CHECK(seen.count(move) == 1);
        if (seen.count(move) == 0) std::printf("  nobody has used %s\n", move.c_str());
    }
}

// One button, pressed for ever, does not hold the monk in place. The drummer it does: a struck drummer beats no drum, and that is what one goes to him for.
void NobodyIsHeldInPlace() {
    for (const std::string& button : {Kit(Rank::Hatamoto).light, Kit(Rank::Hatamoto).thrust, Kit(Rank::Hatamoto).heavy}) {
        int longest = 0;
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            Field s = Yard(seed);
            const FighterId self = s.Join(kMonk, {2, 0});
            Tough(s, self);
            const Bot press = Press(button);
            for (int i = 0, last = 0; i < 40 * 60; ++i) {
                StepRoom(s, press(s));
                if (Starts(Of(s, self)) || Of(s, self).phase == Phase::Broken) last = i;
                longest = std::max(longest, i - last);
            }
        }
        CHECK(longest < 5 * 60);
        if (longest >= 5 * 60) std::printf("  %s: %.1f s without an attack\n", button.c_str(), longest / 60.0);
    }
}

// Whoever is struck while he steps in, swings or beats gives up his turn on the next tick and shows nothing any more; and he fights on.
void StruckInTheMiddle() {
    for (const std::string& id : {kMonk, kDrummer}) for (const Phase how : {Phase::Stagger, Phase::Broken}) for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        Field s = Yard(seed, {}, 1);
        const FighterId self = s.Join(id, {4, 0});
        s.Join(kSpear, {-9, 0});
        const std::string state = seed % 2 ? (id == kMonk ? "monk_wide" : "drum_beat") : (id == kMonk ? "monk_high" : "drum_signal");
        CHECK(Steps(s, kNobody, 3000, [&] { return StateOf(s, self) == state && Of(s, self).phase == Phase::Startup && Of(s, self).phaseTick == static_cast<int>(seed); }) > 0);
        Fighter& f = Change(s, self);
        f.phase = how; f.phaseTick = 0; f.moveIndex = -1;
        StepRoom(s, {});
        CHECK(!s.tokens.Holds(self) && StateOf(s, self).empty());
        CHECK(Steps(s, kNobody, 900, [&] { return Begins(Of(s, self)); }) > 0);
    }
}

// Whoever stands where something is about to go off gets out of there, whatever he is doing, as long as he can walk at all. The drummer who has just begun a beat cannot.
void OutOfTheFire() {
    int tried = 0;
    for (const std::string& id : {kMonk, kDrummer}) for (int when = 30; when < 1600; when += 9) {
        Field s = Yard(static_cast<std::uint64_t>(when), {});
        const FighterId self = s.Join(id, {4, 0});
        s.Join(kSpear, {-9, 0});
        Tough(s, self);
        for (int i = 0; i < when; ++i) StepRoom(s, {});
        // He is free now, or his blow has just gone by: until it goes off he has time enough.
        const Fighter& f = Of(s, self);
        if (f.phase != Phase::Idle && !(f.phase == Phase::Recovery && f.phaseTick + 24 > MoveOf(f)->recovery)) continue;
        HazardDef fire;
        fire.from = f.position + Vec2{0.4f, 0.3f}; fire.radius = 1.5f; fire.warn = 100; fire.active = 1; fire.damage = 5; fire.cause = "test_fire";
        s.world.AddHazard(fire);
        bool burnt = false;
        for (int i = 0; i < 105; ++i) { StepRoom(s, {}); burnt = burnt || std::any_of(s.world.Events().begin(), s.world.Events().end(), [&](const CombatEvent& e) { return e.target == self && e.moveId == "test_fire"; }); }
        ++tried;
        CHECK(!burnt);
        if (burnt) std::printf("  %s burns, from tick %d\n", id.c_str(), when);
    }
    CHECK(tried >= 30);
}

void SameSeedSameFight() {
    const auto fight = [](std::uint64_t seed) {
        Field s = Yard(seed, {-6, 0}, 2, 130);
        for (const std::string& id : {kMonk, kDrummer, kMonk, kSpear, kDrummer}) s.Join(id, {6, static_cast<float>(s.enemies.size()) * 2 - 4});
        const Bot hero = With({})(seed);
        Hash hash;
        for (int i = 0; i < 1800; ++i) {
            StepRoom(s, hero(s));
            for (const Fighter& f : s.world.Fighters()) { hash.Add(f.position); hash.Add(f.health); hash.Add(f.posture); hash.Add(static_cast<std::int32_t>(f.phase)); }
            for (const Actor& a : s.enemies) hash.Add(a.memory.mechanicState);
        }
        return hash.value;
    };
    CHECK(fight(4) == fight(4) && fight(4) != fight(5));
}

// Numbers that nobody would write must not hang or kill the game.
void AbsurdNumbers() {
    for (const std::string& id : {kMonk, kDrummer}) for (const float number : {0.0f, -5.0f, 1.0e6f, 1.0e30f}) for (const bool two : {false, true}) {
        Field s = Yard(2);
        Marks(s, {{8, 0}});
        s.Join(id, {3, 0});
        if (two) { s.Join(id, {-3, 0}); s.Join(id == kMonk ? kDrummer : kMonk, {0, 5}); }
        for (Actor& a : s.enemies) { for (auto& [name, value] : a.def.tuning) value = number; a.def.thinkInterval = 0; a.def.preferredRange = number; }
        for (int i = 0; i < 1200; ++i) StepRoom(s, {});
        for (const Actor& a : s.enemies) CHECK(std::isfinite(Of(s, a.id).position.x) && std::isfinite(Of(s, a.id).facing.x));
        CHECK(s.tokens.InUse() <= 4);
    }
    // One of his blows is missing: he stands there, and nothing falls over.
    for (const auto& [id, move] : std::vector<std::pair<std::string, std::string>>{{kMonk, kWide}, {kMonk, kDrop}, {kMonk, kButt}, {kDrummer, kBeat}, {kDrummer, kStrokes}, {kDrummer, kStick}}) {
        EnemyDef def = Foe(id);
        std::erase_if(def.fighter.moves, [&](const MoveDef& m) { return m.id == move; });
        CombatWorld w; AttackTokens tokens(2); Rng rng(5); BrainMemory memory;
        const FighterId self = w.Add(def.fighter, Team::Enemy, {}, {1, 0}), foe = w.Add(Old4(), Team::Player, {2, 0}, {-1, 0});
        for (int i = 0; i < 300; ++i) { w.Submit(self, ThinkEnemy(def, memory, w, self, foe, tokens, rng)); w.Step(true); CHECK(!Attacking(*w.Find(self))); }
    }
}

// ---- 薙刀僧 ------------------------------------------------------------------------------------------------------------------------------

// The hero stands still until the first sweep comes, and does one thing so many ticks before the blade falls. True when it has hurt him.
struct Answer { bool hurt = false, parried = false, came = false; float distance = 0; };
Answer AnswersTheSweep(std::uint64_t seed, int before, const std::function<Command(Vec2 towards)>& answer, bool once = true) {
    Field s = Yard(seed);
    const FighterId monk = s.Join(kMonk, {6, 0});
    Answer result;
    if (Steps(s, kNobody, 900, [&] { return Begins(Of(s, monk), kWide); }) < 0) return result;
    result.came = true;
    result.distance = Length(Of(s, monk).position - s.Hero().position);
    for (int i = 0; i < 70 && Does(Of(s, monk), kWide); ++i) {
        const Fighter& f = Of(s, monk);
        const bool now = f.phase == Phase::Startup && (once ? f.action.startup - f.phaseTick == before : f.action.startup - f.phaseTick <= before);
        StepRoom(s, now ? answer(Normalized(f.position - s.Hero().position)) : Command{});
        result.hurt = result.hurt || Struck(s, monk, kWide) > 0;
        for (const CombatEvent& e : s.world.Events()) result.parried = result.parried || (e.target == s.player && e.outcome == HitOutcome::Parried);
    }
    return result;
}
// His question. The jump to the side that has answered three chapters is hit, whenever it begins; a jump in, a jump back and the parry are not.
void TheSweepAndItsAnswers() {
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        for (const float side : {-1.0f, 1.0f}) for (int before = 1; before <= 40; ++before) {
            const Answer aside = AnswersTheSweep(seed, before, [&](Vec2 to) { return ::room::Dodge(Side(to) * side); });
            CHECK(aside.came && aside.hurt);
        }
        for (int before = 6; before <= 14; ++before) CHECK(!AnswersTheSweep(seed, before, [](Vec2 to) { return ::room::Dodge(to); }).hurt);
        for (int before = 6; before <= 24; ++before) CHECK(!AnswersTheSweep(seed, before, [](Vec2 to) { return ::room::Dodge(to * -1.0f); }).hurt);
        for (int before = 2; before <= 6; ++before) { const Answer parry = AnswersTheSweep(seed, before, [](Vec2 to) { return Guard(to); }, false); CHECK(parry.parried && !parry.hurt); }
        CHECK(AnswersTheSweep(seed, 0, [](Vec2) { return Command{}; }).hurt);
        // Whoever sees it after 20 ticks and walks is inside the ring in time.
        const int ticks = MoveOfHis(kMonk, kWide).startup - 20;
        const Answer walks = AnswersTheSweep(seed, ticks, [](Vec2 to) { return Run(to); }, false);
        CHECK(!walks.hurt);
        if (walks.hurt) std::printf("  seed %d: walked in from %.2f m and was hit\n", static_cast<int>(seed), static_cast<double>(walks.distance));
    }
}

// The first blow is a sweep, the one that comes back follows by itself, and after every blow from above there is a sweep again. What the screen shows begins with the blow.
void HisBlowsInOrder() {
    int drops = 0, strings = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Field s = Yard(seed);
        const FighterId monk = s.Join(kMonk, {7, 0});
        const Bot outside = Keeps(monk, 3.0f);
        std::string last;
        for (int i = 0; i < 60 * 60; ++i) {
            StepRoom(s, outside(s));
            const Fighter& f = Of(s, monk);
            if (!Begins(f)) continue;
            const std::string now = MoveOf(f)->id;
            if (now == kButt && s.Hero().phase == Phase::Broken) continue;            // see TheRaisedGuard
            CHECK(!last.empty() || now == kWide);
            CHECK((now == kBack) == (last == kWide));
            CHECK(!(now == kDrop && last == kDrop) && now != kButt);                  // nobody has been inside his ring
            CHECK(StateOf(s, monk) == (now == kWide ? "monk_wide" : now == kBack ? "monk_back" : "monk_high"));
            drops += now == kDrop; strings += now == kWide;
            last = now;
        }
    }
    CHECK(drops * 5 >= strings && drops <= strings);
}

// Whoever gets out of reach after the first blade finds that the second does not come, and nobody standing there open either.
void LetsGoOfWhoeverStepsBack() {
    for (std::uint64_t seed = 1; seed <= 12; ++seed) for (const bool leaves : {true, false}) {
        Field s = Yard(seed);
        const FighterId monk = s.Join(kMonk, {6, 0});
        CHECK(Steps(s, kNobody, 900, [&] { return Does(Of(s, monk), kWide) && Of(s, monk).phase == Phase::Recovery; }) > 0);
        const Vec2 at = Of(s, monk).position, away = Normalized(s.Hero().position - at);
        if (leaves) s.world.SetTransform(s.player, at + away * 6.0f, away * -1.0f);
        const int back = Steps(s, kNobody, 20, [&] { return Begins(Of(s, monk), kBack); });
        CHECK((back > 0) == !leaves);
        if (leaves) CHECK(StateOf(s, monk).empty() && !s.tokens.Holds(monk));
    }
    // Nor does he run after somebody who never lets him come near: after a second and a half he thinks again.
    Field s = Yard(3);
    const FighterId monk = s.Join(kMonk, {5, 0});
    int longest = 0, walks = 0, times = 0;
    for (int i = 0; i < 2400; ++i) {
        s.world.SetTransform(s.player, Of(s, monk).position + Normalized(Of(s, monk).position * -1.0f) * 4.0f, {1, 0});
        StepRoom(s, {});
        times += Mind(s, monk).step != 0 && walks == 0;
        walks = Mind(s, monk).step != 0 ? walks + 1 : 0; longest = std::max(longest, walks);
        CHECK(!Attacking(Of(s, monk)));
    }
    CHECK(longest <= 91 && times >= 5);
}

// Who stands at his chest gets the wrong end of the shaft: only after he has come in there so many times, or whole strings have gone over him, and then soon.
void TheOtherEnd() {
    for (const int after : {2, 4}) for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Field s = Yard(seed, {-3, 0});
        const FighterId monk = s.Join(kMonk, {3, 0});
        Tune(s, monk, "butt_after", static_cast<float>(after));
        Tough(s, monk);
        const float ring = MoveOfHis(kMonk, kWide).innerRadius;
        const Bot clings = Keeps(monk, 1.0f);
        int came = 0, waits = 0, butts = 0;
        bool inside = false;
        for (int i = 0; i < 50 * 60; ++i) {
            StepRoom(s, clings(s));
            const Fighter& f = Of(s, monk);
            const float away = Length(f.position - s.Hero().position);
            if (Begins(f, kButt)) { CHECK(came >= after || s.Hero().phase == Phase::Broken); ++butts; came = 0; waits = 0; CHECK(away < ring + 0.1f); }
            // One tick later than he, who looks before the bodies move: so it may be one less here, never one more.
            if (away < ring && !inside) ++came;
            inside = away < ring + (inside ? 0.4f : 0.0f);
            if ((Does(f, kBack) || Does(f, kDrop)) && f.phase == Phase::Recovery && f.phaseTick == 0 && f.hitstop == 0 && away < ring) ++came;
            waits = came > after ? waits + 1 : 0;
            CHECK(waits < 240);
        }
        CHECK(butts >= 4);
    }
    // It is the coming in that counts, whether a blow has gone by or not; but whoever sways on the edge of the ring has come in once.
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const bool leaves : {true, false}) {
        Field s = Yard(seed, {-3, 0});
        const FighterId monk = s.Join(kMonk, {3, 0});
        CHECK(Steps(s, Keeps(monk, 2.6f), 900, [&] { return Does(Of(s, monk), kBack) && Of(s, monk).phase == Phase::Recovery && Of(s, monk).phaseTick == 3; }) > 0);
        const Vec2 at = Of(s, monk).position, way = Normalized(s.Hero().position - at);
        Mind(s, monk).count = 0; Mind(s, monk).chargeLanded = false;                       // his own blows may have carried him to the player before
        for (int i = 0; i < 3; ++i) for (const float metres : {leaves ? 2.4f : 1.7f, 1.2f}) { s.world.SetTransform(s.player, at + way * metres, way * -1.0f); StepRoom(s, {}); }
        std::string blow;
        CHECK(Steps(s, kNobody, 200, [&] { if (Begins(Of(s, monk))) blow = MoveOf(Of(s, monk))->id; return !blow.empty(); }) > 0);
        CHECK(blow == (leaves ? kButt : kDrop));
    }
    // Called by the drum he does not put the butt in the place of his second sweep, when it would fall before his turn: the string goes on as it began.
    for (const bool called : {true, false}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Field s = Yard(seed, {-3, 0});
        const FighterId monk = s.Join(kMonk, {3, 0});
        CHECK(Steps(s, kNobody, 900, [&] { return Does(Of(s, monk), kWide) && Of(s, monk).phase == Phase::Recovery; }) > 0);
        const Vec2 at = Of(s, monk).position, way = Normalized(s.Hero().position - at);
        s.world.SetTransform(s.player, at + way * 1.2f, way * -1.0f);
        Mind(s, monk).count = 5;
        if (called) s.tokens.Call(monk, s.world.Now() + 120);
        std::string blow;
        CHECK(Steps(s, kNobody, 60, [&] { if (Begins(Of(s, monk))) blow = MoveOf(Of(s, monk))->id; return !blow.empty(); }) > 0);
        CHECK(blow == (called ? kBack : kButt));
    }
    // Whoever never comes in never gets it.
    Field s = Yard(3);
    const FighterId monk = s.Join(kMonk, {5, 0});
    const Bot outside = Keeps(monk, 2.6f);
    for (int i = 0; i < 60 * 60; ++i) { StepRoom(s, outside(s)); CHECK(!Begins(Of(s, monk), kButt)); }
}

// Behind a raised guard nobody sits it out: the sweeps wear it down, the blow from above breaks it, and the shaft finds whoever stands there with empty hands.
void TheRaisedGuard() {
    int broken = 0, hit = 0, turned = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Field s = Yard(seed);
        const FighterId monk = s.Join(kMonk, {5, 0});
        const Bot holds = [&](Sim& x) { return Guard(Of(x, monk).position - x.Hero().position); };
        int since = 0;                                                              // ticks from the end of the blow from above, those left out in which both stand still
        for (int i = 0; i < 60 * 60; ++i) {
            StepRoom(s, holds(s));
            const Fighter& f = Of(s, monk);
            if (Begins(f, kButt) && s.Hero().phase == Phase::Broken) { ++turned; CHECK(since >= 6); }                  // he turns the shaft round first
            since = Does(f, kDrop) && f.phase == Phase::Recovery ? since + (f.hitstop == 0) : 0;
            for (const CombatEvent& e : s.world.Events()) broken += e.target == s.player && e.outcome == HitOutcome::PostureBroken;
            hit += Struck(s, monk) > 0;
        }
    }
    CHECK(broken >= 12 && hit * 2 >= broken && turned >= 6);
}

// He stands between the drummer and the player, and goes no farther from him. Whoever comes to him gets the blade; one monk covers one drummer; without the drummer he comes.
void StandsBeforeTheDrummer() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const float turn : {0.0f, 2.1f, 4.0f}) {
        const Vec2 place{std::cos(turn) * 6, std::sin(turn) * 6};
        Field s = Yard(seed, place * -0.6f);
        const FighterId drummer = s.Join(kDrummer, place), monk = s.Join(kMonk, {place.y, -place.x * 0.5f}), man = s.Join(kSpear, place * -1.2f);      // one who strikes, or he would come himself: see HeEndsTheWaiting
        Tough(s, drummer); Tough(s, monk); Tough(s, man);
        CHECK(Steps(s, kNobody, 600, [&] { return StateOf(s, monk) == "monk_stands"; }) > 0);
        for (int i = 0; i < 1200; ++i) {
            StepRoom(s, {});
            const Vec2 ward = Of(s, drummer).position, ahead = Normalized(s.Hero().position - ward), his = Of(s, monk).position - ward;
            CHECK(!Attacking(Of(s, monk)) && StateOf(s, monk) == "monk_stands");
            CHECK(Length(his) < 3.0f + 0.6f && Dot(his, ahead) > 2.0f && std::fabs(Dot(his, Side(ahead))) < 0.8f);
        }
        const Bot comes = [&](Sim& x) { return Run(Normalized(Of(x, drummer).position - x.Hero().position)); };
        if (seed % 2) CHECK(Steps(s, comes, 240, [&] { return Begins(Of(s, monk), kWide); }) > 0);
        else { Change(s, drummer).health = 0; Change(s, drummer).phase = Phase::Dead; CHECK(Steps(s, kNobody, 600, [&] { return Begins(Of(s, monk), kWide); }) > 0); }
    }
    // Two of them and one drummer: the one who is nearer to him stays, the other one comes.
    Field s = Yard(5, {-6, 0});
    const FighterId drummer = s.Join(kDrummer, {6, 0}), stays = s.Join(kMonk, {5, 2}), goes = s.Join(kMonk, {0, -7});
    for (const FighterId id : {drummer, stays, goes}) Tough(s, id);
    int blows = 0;
    for (int i = 0; i < 1800; ++i) { StepRoom(s, {}); blows += Begins(Of(s, goes), kWide); CHECK(!Attacking(Of(s, stays))); }
    CHECK(blows >= 3 && StateOf(s, stays) == "monk_stands");
    // Equally near, and still only one of them.
    Field even = Yard(5, {-6, 0});
    Tough(even, even.Join(kDrummer, {6, 0}));
    const FighterId left = even.Join(kMonk, {5, 2}), right = even.Join(kMonk, {5, -2});
    Tough(even, left); Tough(even, right);
    int both = 0, one = 0;
    for (int i = 0; i < 300; ++i) { StepRoom(even, {}); const int stand = (StateOf(even, left) == "monk_stands") + (StateOf(even, right) == "monk_stands"); both += stand == 2; one += stand == 1; }
    CHECK(both == 0 && one >= 200);
}

// Those two alone, and somebody who does not come: they do not stand there for ever. After three beats without a blow he goes out, strikes one string, and goes back; and again.
void HeEndsTheWaiting() {
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const bool another : {false, true}) {
        Field s = Yard(seed, {-6, 0});
        for (int i = 0; another && i < 900; ++i) StepRoom(s, {});                                  // and he waits from his own coming in, not from that of the player
        const FighterId drummer = s.Join(kDrummer, {7, 0}), monk = s.Join(kMonk, {4, 1});
        const Tick came = s.world.Now();
        if (another) { const FighterId man = s.Join(kSpear, {-9, 9}); Change(s, man).def.moveSpeed = 0.01f; }        // it is the striking that counts, not the being there
        Tough(s, drummer); Tough(s, monk);
        int strings = 0, others = 0, stood = 0, quiet = 0, longest = 0, returns = 0;
        bool away = false;
        for (int i = 0; i < 90 * 60; ++i) {
            StepRoom(s, {});
            const Fighter& f = Of(s, monk);
            if (s.world.Now() - came < 360) CHECK(!Attacking(f) && Length(f.position - Of(s, drummer).position) < 4);
            strings += Begins(f, kWide); others += Begins(f, kDrop) || Begins(f, kButt);
            quiet = Attacking(f) ? 0 : quiet + 1; longest = std::max(longest, quiet);
            const bool stands = StateOf(s, monk) == "monk_stands";
            stood += stands; returns += stands && away;
            away = Begins(f, kWide) || (away && !stands);
        }
        CHECK(strings >= 4 && returns >= 3 && longest <= 12 * 60 && stood >= 15 * 60);
        if (!(strings >= 4 && returns >= 3 && longest <= 12 * 60 && stood >= 15 * 60)) std::printf("  seed %d: %d strings, %d other blows, back %d times, %.1f s without a blow, on his post for %.1f s\n", static_cast<int>(seed), strings, others, returns, longest / 60.0, stood / 60.0);
    }
}

// Called by the three strokes he strikes once, from above, and it lands on his tick: two sweeps would fall into the turn of the next one. From the drummer no call takes him away.
void CalledByTheDrum() {
    int landed = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Field s = Yard(seed);
        const FighterId monk = s.Join(kMonk, {5, 0});
        Tough(s, monk);
        const Bot outside = Keeps(monk, 3.0f);
        for (int i = 0; i < 100 + static_cast<int>(seed) * 9; ++i) StepRoom(s, outside(s));
        if (MoveOf(Of(s, monk))) continue;                     // what he has begun he ends first
        const Tick lands = s.world.Now() + 130;
        s.tokens.Call(monk, lands);
        std::string blow;
        const int fell = Steps(s, kNobody, 160, [&] { const Fighter& f = Of(s, monk); if (Begins(f)) blow = MoveOf(f)->id; return Attacking(f) && f.phase == Phase::Active; });
        CHECK(fell > 0 && blow == kDrop);
        landed += fell > 0 && s.world.Now() == lands;
        if (fell > 0) CHECK(s.world.Now() == lands);
    }
    CHECK(landed >= 8);
    Field s = Yard(4, {-4, 0});
    const FighterId drummer = s.Join(kDrummer, {6, 0}), monk = s.Join(kMonk, {3, 0});
    Tough(s, drummer);
    CHECK(Steps(s, kNobody, 300, [&] { return StateOf(s, monk) == "monk_stands"; }) > 0);
    s.tokens.Call(monk, s.world.Now() + 130);
    for (int i = 0; i < 200; ++i) { StepRoom(s, {}); CHECK(StateOf(s, monk) == "monk_stands" && !Attacking(Of(s, monk))); }
}

// Round a banner he keeps to the sweep, which reaches everybody in the circle. Away from it, or without one, he strikes from above as well.
void SweepsRoundTheBanner() {
    int with = 0, without = 0, sweeps = 0;
    for (std::uint64_t seed = 1; seed <= 4; ++seed) for (const float off : {0.0f, 4.0f, 5.0f}) {        // so far from it he stands: the circle has four metres and a half
        const bool banner = off < 4.5f;
        Field s = Yard(seed, {}, 2, kTough, WithPole());
        CHECK(Plants(s));
        s.world.SetTransform(s.player, s.world.BannerOf(s.player)->position + Vec2{0, off}, {1, 0});
        const FighterId monk = s.Join(kMonk, {7, 0});
        // The blows carry him forward. He is put back, so that the player is never inside his ring.
        for (int i = 0; i < 40 * 60; ++i) { if (!MoveOf(Of(s, monk))) s.world.SetTransform(monk, s.Hero().position + Vec2{2.4f, 0}, {-1, 0}); StepRoom(s, {}); (banner ? with : without) += Begins(Of(s, monk), kDrop); sweeps += banner && Begins(Of(s, monk), kWide); }
    }
    CHECK(with == 0 && without >= 8 && sweeps >= 32);
    if (!(with == 0 && without >= 8 && sweeps >= 32)) std::printf("  blows from above: %d beside the banner, %d without; %d sweeps\n", with, without, sweeps);
}

// ---- 阵太鼓 ------------------------------------------------------------------------------------------------------------------------------

// Left in peace: a beat every two seconds to the tick, after every third the strokes, and whoever is on his feet strikes in his turn, forty ticks apart.
void KeepsTheTime() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Field s = Yard(seed, {-3, 0}, 4);
        const FighterId drummer = s.Join(kDrummer, {6, 0});
        std::vector<FighterId> men{s.Join(kSwarmer, {0, 3}), s.Join(kSpear, {0, -3}), s.Join(kMonk, {5, 5})};
        std::vector<Tick> falls;
        std::string order;
        bool heard = false;
        Tick due = 0;
        for (int i = 0; i < 60 * 60; ++i) {
            StepRoom(s, {});
            const Fighter& f = Of(s, drummer);
            if (Begins(f)) { CHECK(StateOf(s, drummer) == (Does(f, kBeat) ? "drum_beat" : "drum_signal")); CHECK(!Does(f, kStick)); }
            for (const FighterId man : men) if (heard) CHECK(Hears(s, man));                 // from the first beat on there is never a gap
            const bool falling = StateOf(s, drummer) == "drum_on" && Mind(s, drummer).timer != due;
            due = Mind(s, drummer).timer;
            if (falling) {
                falls.push_back(s.world.Now());
                order += Does(f, kBeat) ? 'b' : 'S';
                heard = true;
                if (Does(f, kStrokes)) {
                    std::vector<Tick> lands;
                    for (const FighterId man : men) if (const Tick at = s.tokens.CalledFor(man, s.world.Now())) lands.push_back(at);
                    std::sort(lands.begin(), lands.end());
                    CHECK(lands.size() == men.size());
                    for (std::size_t n = 1; n < lands.size(); ++n) CHECK(lands[n] - lands[n - 1] == 40);
                }
            }
        }
        CHECK(falls.size() >= 27);
        for (std::size_t n = 1; n < falls.size(); ++n) CHECK(falls[n] - falls[n - 1] == (order[n] == 'S' ? 132 : 120));       // the strokes take twelve ticks longer to begin
        for (std::size_t n = 0; n < order.size(); ++n) CHECK((order[n] == 'S') == (n % 4 == 3));
        CHECK(falls.front() <= 130);                                                // the first one at once, wherever he comes in: so one knows that he is there
    }
}

// He would like to have eight metres between himself and the player, and goes for them; but no longer than a second and a half. Then he beats, and stands there for two
// seconds. So whoever runs after him has him, from wherever he comes, and nobody has to: for whoever stands still he keeps his distance.
void CannotBeChasedForEver() {
    int latest = 0, away = 0;
    for (std::uint64_t seed = 1; seed <= 24; ++seed) {
        const float turn = static_cast<float>(seed) * 0.8f;
        Field s = Yard(seed, {std::cos(turn) * -8, std::sin(turn) * -8});
        const FighterId drummer = s.Join(kDrummer, {std::cos(turn) * 3, std::sin(turn) * 3}), man = s.Join(kSpear, {9, 9});
        Change(s, man).def.moveSpeed = 0.01f;
        Tough(s, drummer);
        const Bot runs = [&](Sim& x) { return Run(Normalized(Of(x, drummer).position - x.Hero().position)); };
        const int there = Steps(s, runs, 900, [&] { away += StateOf(s, drummer) == "drum_away"; return Length(Of(s, drummer).position - s.Hero().position) < 1.5f; });
        CHECK(there > 0);
        latest = std::max(latest, there);
        // From then on, with somebody at his side, he is on his feet for no more than ninety ticks at a time.
        int walks = 0;
        for (int i = 0; i < 1200; ++i) { StepRoom(s, runs(s)); walks = StateOf(s, drummer) == "drum_away" ? walks + 1 : 0; CHECK(walks <= 91); }
    }
    CHECK(latest <= 7 * 60 && away > 0);
    std::printf("  whoever runs after the drummer is beside him after %.1f s at the latest\n", latest / 60.0);
    // Somebody who comes near and stands there: he goes, until he has his eight metres.
    Field s = Yard(9, {-8, 0});
    const FighterId drummer = s.Join(kDrummer, {-3, 0});
    s.Join(kSpear, {9, 9});
    CHECK(Steps(s, kNobody, 900, [&] { return Length(Of(s, drummer).position - s.Hero().position) >= 7.9f; }) > 0);
}

// With a wall, a stone or a comrade behind him he does not walk on the spot: he beats.
void WithHisBackToTheWall() {
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Field s = Yard(seed, {5, 0});
        const FighterId drummer = s.Join(kDrummer, {9.3f, 0});
        const FighterId man = s.Join(kSpear, {-9, 0});
        Change(s, man).def.moveSpeed = 0.01f;
        int still = 0, beats = 0;
        Vec2 last = Of(s, drummer).position;
        for (int i = 0; i < 1200; ++i) {
            StepRoom(s, {});
            const Fighter& f = Of(s, drummer);
            still = f.phase == Phase::Idle && StateOf(s, drummer) == "drum_away" && Length(f.position - last) * 60 < 0.3f ? still + 1 : 0;
            CHECK(still <= 20);
            last = f.position;
            beats += Begins(f, kBeat) || Begins(f, kStrokes);
        }
        CHECK(beats >= 6);
    }
}

// Where the room has a place for him he goes there first, never past the player; and a second drummer takes the second place.
void GoesToHisPlace() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Field s = Yard(seed, {-4, 0});
        Marks(s, {{8, 4}, {8, -4}, {-2, 1}});                                                   // the last one lies beside the player
        const FighterId one = s.Join(kDrummer, {5, 2}), two = s.Join(kDrummer, {5, 1});
        const FighterId man = s.Join(kSpear, {0, 0});
        Change(s, man).def.moveSpeed = 0.01f;
        CHECK(Steps(s, kNobody, 65, [&] { return Begins(Of(s, one), kBeat); }) > 0);               // the first beat waits for no walk: that would take ninety
        for (int i = 0; i < 700; ++i) StepRoom(s, {});
        const Vec2 a = Of(s, one).position, b = Of(s, two).position;
        CHECK(std::min(Length(a - Vec2{8, 4}), Length(a - Vec2{8, -4})) < 0.6f && std::min(Length(b - Vec2{8, 4}), Length(b - Vec2{8, -4})) < 0.6f && Length(a - b) > 4);
    }
    // A place too near the player is none, though it is the nearest to him and nothing bars the way.
    {
        Field s = Yard(1, {-4, 0});
        Marks(s, {{0.5f, 5}, {8, 4}});
        const FighterId drummer = s.Join(kDrummer, {3.5f, 5}), man = s.Join(kSpear, {0, -4});
        Change(s, man).def.moveSpeed = 0.01f;
        for (int i = 0; i < 600; ++i) StepRoom(s, {});
        CHECK(Length(Of(s, drummer).position - Vec2{8, 4}) < 0.6f);
    }
    // Nor does he go past the player to one that lies beyond him, not even two metres beside him: he gives ground instead.
    for (const float aside : {0.0f, 2.0f}) {
        Field s = Yard(1, {0, 0});
        Marks(s, {{-9, aside}});
        const FighterId drummer = s.Join(kDrummer, {4, aside}), man = s.Join(kSpear, {0, -8});
        Change(s, man).def.moveSpeed = 0.01f;
        for (int i = 0; i < 900; ++i) { StepRoom(s, {}); CHECK(Length(Of(s, drummer).position) > 3.8f); }
        CHECK(Of(s, drummer).position.x > 6);
    }
}

// A drum is worth something where it is heard. He does not beat it where the player's banner stands, though that is the place which the room has for him; and when the fight
// is farther away than it carries, he comes nearer, however good the place is where he stands.
void WhereItIsHeard() {
    for (const Vec2 away : {Vec2{0.5f, 0}, Vec2{-2, 1}, Vec2{0, -3}}) {                             // of the banner, from the place
        Field s = Yard(1, Vec2{8, 0} + away, 2, kTough, WithPole());
        Marks(s, {{8, 0}});
        CHECK(Plants(s));
        s.world.SetTransform(s.player, {-3, 3}, {1, 0});
        const FighterId drummer = s.Join(kDrummer, {3.0f, -8.5f}), man = s.Join(kSpear, {-3, -6});
        Change(s, man).def.moveSpeed = 0.01f;
        int beats = 0, dead = 0;
        for (int i = 0; i < 60 * 60; ++i) { StepRoom(s, {}); const Fighter& f = Of(s, drummer); const bool fell = f.phase == Phase::Recovery && f.phaseTick == 0 && f.hitstop == 0; beats += fell; dead += fell && s.world.DrumSilent(f.position); }
        CHECK(beats >= 25 && dead == 0);
        if (!(beats >= 25 && dead == 0)) std::printf("  %d of %d beats beside the banner\n", dead, beats);
    }
    {   // Of two places he takes the one where it is heard, though the other one is nearer.
        Field s = Yard(1, {7.5f, 0}, 2, kTough, WithPole());
        Marks(s, {{8, 0}, {3, -8}});
        CHECK(Plants(s));
        s.world.SetTransform(s.player, {0, 3}, {1, 0});
        const FighterId drummer = s.Join(kDrummer, {9, -5}), man = s.Join(kSpear, {-6, -3});
        Change(s, man).def.moveSpeed = 0.01f;
        for (int i = 0; i < 700; ++i) StepRoom(s, {});
        CHECK(Length(Of(s, drummer).position - Vec2{3, -8}) < 0.6f);
    }
    for (const Vec2 place : {Vec2{9, 0}, Vec2{7, 6}}) for (const bool marked : {true, false}) {
        Field s = Yard(1, Normalized(place) * -8.5f);
        if (marked) Marks(s, {place});
        const FighterId drummer = s.Join(kDrummer, place), man = s.Join(kSwarmer, Normalized(place) * -6.0f);
        int heard = 0;
        for (int i = 0; i < 40 * 60; ++i) { StepRoom(s, {}); heard += i >= 600 && Hears(s, man); }
        CHECK(heard >= 1700);                                                                        // of the last thirty seconds
        CHECK(Length(Of(s, drummer).position - s.Hero().position) >= 7.8f);
    }
}

// Where the room has no place for him he goes to that side on which one of his own stands, and to men who are too far away to hear him.
void KeepsToHisMen() {
    for (const float side : {1.0f, -1.0f}) {
        Field s = Yard(1);
        const FighterId drummer = s.Join(kDrummer, {3.5f, 0}), man = s.Join(kSpear, {2, side});
        Change(s, man).def.moveSpeed = 0.01f;
        CHECK(Steps(s, kNobody, 300, [&] { return Length(Of(s, drummer).position) > 6; }) > 0);
        CHECK(Of(s, drummer).position.y * side > 0.8f);
    }
    Field s = Yard(1, {0, 9});
    const FighterId drummer = s.Join(kDrummer, {-9, 0}), man = s.Join(kSpear, {9, 0});
    Change(s, man).def.moveSpeed = 0.01f;
    CHECK(!Hears(s, man));
    for (int i = 0; i < 1200; ++i) { StepRoom(s, {}); CHECK(Length(Of(s, drummer).position - s.Hero().position) > 7.8f); }
    CHECK(Hears(s, man) && Length(Of(s, drummer).position - Of(s, man).position) <= 14);
}

// What the drum does to those who are being struck: they get over a cut in half the time, and a blow that they have begun is not cut short. What a parry or a broken posture
// does to them, and what holds them for a time of its own, stays as it is; and so does everything out of its reach.
void WhoHearsItPressesOn() {
    int landed = 0;
    for (const std::string& id : {kSwarmer, kSpear, kArcher, kCharger, kMonk}) for (const float away : {0.0f, 13.0f, 15.0f, -1.0f}) for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        const bool hears = away >= 0 && away <= 14;
        const auto beaten = [&](Sim& s, FighterId man) { if (away >= 0) s.tokens.Drum(s.world.Now() + 5, 99, Of(s, man).position + Vec2{0, away}, 14); };
        const auto room = [&](FighterId& man) { Field s = Yard(seed, {}, 2, kTough); man = s.Join(id, {3, 0}); Tough(s, man); return s; };
        // How long he is out of it, when he is struck on his feet and when he has run into a parry. The third time it is something that holds him for 60 ticks.
        const auto lasts = [&](int how) {
            FighterId man; Field s = room(man);
            const Tick usual = Of(s, man).def.staggerTicks;
            const auto step = [&](const Command& c) { beaten(s, man); StepRoom(s, c); };
            bool ready = false;
            for (int i = 0; i < 1500 && !ready; ++i) { step({}); ready = how == 1 ? Attacking(Of(s, man)) && MoveOf(Of(s, man))->projectileSpeed <= 0 && Of(s, man).phaseTick == 5 : Of(s, man).phase == Phase::Idle && Of(s, man).staggerImmune == 0; }
            if (!ready) return Tick{-1};                                                         // nothing of his can be parried
            Change(s, man).posture = 0;
            if (how == 1) { s.world.Inflict(s.player, man, 0, 0, "test_parry", usual); Change(s, man).staggerTicks = usual; }
            else s.world.Inflict(s.player, man, 1, 30, "test_cut", how == 2 ? 60 : usual);
            CHECK(Of(s, man).phase == Phase::Stagger);
            Tick ticks = 0;
            for (; ticks < 200 && Of(s, man).phase == Phase::Stagger; ++ticks) step({});
            return how == 2 ? ticks == 60 ? usual : 0 : ticks;
        };
        const Tick usual = Foe(id).fighter.staggerTicks;
        CHECK(lasts(0) == (hears ? (usual + 1) / 2 : usual));
        CHECK(lasts(2) == usual);
        if (const Tick parried = lasts(1); parried >= 0) CHECK(parried == usual);
        // Struck hard enough for a stagger while he is drawing back for a blow of his own.
        FighterId man; Field s = room(man);
        bool begun = false;
        for (int i = 0; i < 1500 && !begun; ++i) { beaten(s, man); StepRoom(s, {}); const Fighter& f = Of(s, man); begun = Attacking(f) && f.phaseTick == 5 && MoveOf(f)->telegraph == Telegraph::Normal; }
        if (!begun) continue;                                                                    // nothing but blows that no cut stops anyway
        const int swing = Of(s, man).action.swing;
        Change(s, man).posture = 0;
        s.world.Inflict(s.player, man, 1, Of(s, man).def.maxPosture * 0.4f, "test_cut");
        for (int i = 0; i < 90 && Attacking(Of(s, man)) && Of(s, man).action.swing == swing; ++i) { beaten(s, man); StepRoom(s, {}); }
        const bool went = Of(s, man).phase == Phase::Recovery;
        ++landed;
        CHECK(went == hears);
        if (went != hears) std::printf("  %s, the drum %.0f m away: struck while he drew back, and his blow %s\n", id.c_str(), static_cast<double>(away), went ? "came" : "did not come");
    }
    CHECK(landed >= 40);
    // A real parry stops him as ever, and so does a broken posture; and he who beats the drum has no such help from another drum, or nobody could go to him.
    for (const bool drum : {true, false}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Field s = Yard(seed);
        const FighterId man = s.Join(kSpear, {3, 0});
        Tough(s, man);
        const auto beaten = [&] { if (drum) s.tokens.Drum(s.world.Now() + 5, 99, Of(s, man).position, 14); };
        const auto parries = [&](Sim& x) { const Fighter& f = Of(x, man); const int eta = Attacking(f) ? Eta(x, f) : -1; return eta >= 0 && eta <= 4 ? Guard(f.position - x.Hero().position) : x.Hero().phase == Phase::Guard ? Lower() : Command{}; };
        CHECK(Steps(s, [&](Sim& x) { beaten(); return parries(x); }, 1200, [&] { return Of(s, man).phase == Phase::Stagger || Of(s, man).phase == Phase::Broken; }) > 0);
        if (Of(s, man).phase == Phase::Stagger) { int ticks = 0; while (ticks < 100 && Of(s, man).phase == Phase::Stagger) { beaten(); StepRoom(s, {}); ticks += Of(s, man).hitstop == 0; } CHECK(std::abs(ticks - Of(s, man).def.staggerTicks) <= 1); }
        CHECK(Steps(s, [&](Sim&) { beaten(); return Command{}; }, 1200, [&] { return Attacking(Of(s, man)); }) > 0);
        s.world.Inflict(s.player, man, 0, kTough, "test_break");
        CHECK(Of(s, man).phase == Phase::Broken);
        const FighterId drummer = s.Join(kDrummer, {0, 6});
        Tough(s, drummer);
        CHECK(Steps(s, [&](Sim&) { if (drum) s.tokens.Drum(s.world.Now() + 5, 99, Of(s, drummer).position, 14); return Command{}; }, 600, [&] { return Does(Of(s, drummer), kBeat) && Of(s, drummer).phase == Phase::Startup && Of(s, drummer).phaseTick == 20; }) > 0);
        s.world.Inflict(s.player, drummer, 1, 30, "test_cut");
        CHECK(Of(s, drummer).phase == Phase::Stagger);
    }
}

// The player's banner within reach of him: the beat falls and nobody hears it. He looks at the drum, tries once more, and carries it out of the circle.
void TheDeadDrum() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const bool wall : {true, false}) {
        Field s = Yard(seed, {wall ? 5.5f : -1.0f, 0}, 2, kTough, WithPole());
        const FighterId drummer = s.Join(kDrummer, {wall ? 8.0f : 1.0f, 0}), man = s.Join(kSpear, {-3, 5});
        Change(s, man).def.moveSpeed = 0.01f;
        Tough(s, drummer);
        CHECK(Steps(s, kNobody, 400, [&] { return Hears(s, man); }) > 0);
        CHECK(Plants(s));
        s.world.SetTransform(s.player, {wall ? -3.0f : -9.5f, 0}, {1, 0});                       // he goes and leaves it there: the banner does it alone
        if (!s.world.DrumSilent(Of(s, drummer).position)) { s.world.SetTransform(drummer, s.world.BannerOf(s.player)->position + Vec2{2, 0}, {-1, 0}); }
        int dead = 0, shown = 0, longest = 0;
        const int silent = Steps(s, kNobody, 400, [&] { return StateOf(s, drummer) == "drum_dead"; });
        CHECK(silent > 0 && !Hears(s, man));
        CHECK(s.tokens.CalledFor(man, s.world.Now()) == 0);
        // It shows for a second. Nobody hears anything until he is out of the circle, and then they do again.
        const int again = Steps(s, kNobody, 1500, [&] {
            const Fighter& f = Of(s, drummer);
            const bool shows = StateOf(s, drummer) == "drum_dead";
            shown = shows ? shown + 1 : 0; longest = std::max(longest, shown);
            dead += f.phase == Phase::Recovery && f.phaseTick == 0 && f.hitstop == 0 && s.world.DrumSilent(f.position);
            if (Hears(s, man)) CHECK(!s.world.DrumSilent(f.position));
            return Hears(s, man);
        });
        // With the wall behind him the way straight out is barred, and he needs two more of them to find the way along it.
        CHECK(again > 0 && dead <= (wall ? 4 : 2) && longest >= 55 && longest <= 62);
        if (!(again > 0 && dead <= (wall ? 4 : 2) && longest >= 55 && longest <= 62)) std::printf("  seed %d: heard again after %d ticks, %d dead beats, shown for %d\n", static_cast<int>(seed), again, dead, longest);
    }
}

// What nobody has heard does not count: after the banner the three strokes come when three beats have been heard, and not before.
void OnlyHeardOnesCount() {
    Field s = Yard(2, {4, 0}, 2, kTough, WithPole());
    CHECK(Plants(s));
    const Vec2 there = s.world.BannerOf(s.player)->position + Vec2{1, 0};
    s.world.SetTransform(s.player, {-6, 0}, {1, 0});
    const FighterId drummer = s.Join(kDrummer, there), man = s.Join(kSpear, {0, 9});
    Change(s, man).def.moveSpeed = 0.01f; Change(s, drummer).def.moveSpeed = 0.0f;                   // he cannot carry it away
    int dead = 0;
    for (int i = 0; i < 1800; ++i) { StepRoom(s, {}); dead += Begins(Of(s, drummer), kBeat); CHECK(!Begins(Of(s, drummer), kStrokes)); }
    CHECK(dead >= 10 && Mind(s, drummer).count == 0);
    s.world.FindMutable(s.player)->def.banner.radius = 0.1f;                                          // now it can be heard
    int beats = 0;
    CHECK(Steps(s, kNobody, 900, [&] { beats += Begins(Of(s, drummer), kBeat); return Begins(Of(s, drummer), kStrokes); }) > 0);
    CHECK(beats >= 2 && beats <= 4);
}

// When nobody is left for whom he could beat it he does not run any more: the end of a room is no chase.
void AloneHeStands() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) for (const int drummers : {1, 2}) {
        Field s = Yard(seed, {-7, 0});
        std::vector<FighterId> all;
        for (int i = 0; i < drummers; ++i) all.push_back(s.Join(kDrummer, {2, static_cast<float>(i) * 3}));
        std::vector<Vec2> at;
        for (const FighterId id : all) { Tough(s, id); at.push_back(Of(s, id).position); }
        const Bot comes = Keeps(all[0], 1.0f);
        for (int i = 0; i < 1200; ++i) { StepRoom(s, comes(s)); for (const FighterId id : all) CHECK(StateOf(s, id) != "drum_away"); }
        for (std::size_t i = 0; i < all.size(); ++i) CHECK(Length(Of(s, all[i]).position - at[i]) < 2.0f);
        const Bot man = With({})(seed);
        for (const FighterId id : all) { Change(s, id).health = 60; }
        CHECK(Steps(s, man, 900, [&] { return Living(s) == 0; }) > 0);
    }
}

// A drum that is not beaten to the end is not beaten: struck while his sticks are up he makes no sound, and what was heard ends with the beat that is due.
void StruckBeforeItFalls() {
    int tried = 0;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) {
        Field s = Yard(seed, {-6, 0});
        const FighterId drummer = s.Join(kDrummer, {6, 0}), man = s.Join(kSpear, {0, 8});
        CHECK(Steps(s, kNobody, 900, [&] { return Hears(s, man) && Begins(Of(s, drummer), kBeat); }) > 0);
        for (int i = 0; i < 1 + static_cast<int>(seed) * 5; ++i) StepRoom(s, {});
        s.world.SetTransform(s.player, Of(s, drummer).position + Vec2{-1.2f, 0}, {1, 0});
        bool raised = false;                                                                       // his sticks were still up when he was struck
        CHECK(Steps(s, [&](Sim& x) { raised = Does(Of(x, drummer), kBeat) && Of(x, drummer).phase == Phase::Startup; return Assault(x, Of(x, drummer), Kit(Rank::Hatamoto).light); }, 40, [&] { return Of(s, drummer).phase == Phase::Stagger; }) > 0 || seed >= 7);
        if (Of(s, drummer).phase != Phase::Stagger || !raised) continue;
        ++tried;
        s.world.SetTransform(s.player, {-6, 0}, {1, 0});
        CHECK(StateOf(s, drummer).empty() || StateOf(s, drummer) == "drum_beat");
        CHECK(Steps(s, kNobody, 60, [&] { return !Hears(s, man); }) > 0);
        CHECK(Steps(s, kNobody, 400, [&] { return Hears(s, man); }) > 0);
    }
    CHECK(tried >= 4);
}

// He is never the one who kills. The stick is for whoever stands at his chest, and between two of them he goes back to his drum.
void NeverDangerousHimself() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Field s = Yard(seed);
        const FighterId drummer = s.Join(kDrummer, {3, 0});
        s.Join(kSpear, {-9.5f, 9.5f});
        Change(s, 2).def.moveSpeed = 0.01f;
        Tough(s, drummer);
        const Bot clings = Keeps(drummer, 0.9f);
        float lost = 0;
        int sticks = 0, beats = 0;
        for (int i = 0; i < 60 * 60; ++i) {
            StepRoom(s, clings(s));
            lost += Struck(s, drummer);
            const Fighter& f = Of(s, drummer);
            sticks += Begins(f, kStick); beats += Begins(f, kBeat) || Begins(f, kStrokes);
            if (Begins(f, kStick)) CHECK(Length(f.position - s.Hero().position) < 1.9f);
        }
        CHECK(sticks >= 3 && beats >= 8 && lost > 0 && lost <= 110);                             // in a whole minute less than one life, of somebody who does nothing against it
        if (!(sticks >= 3 && beats >= 8 && lost <= 110)) std::printf("  seed %d: %d sticks, %d beats, %.0f health in a minute\n", static_cast<int>(seed), sticks, beats, static_cast<double>(lost));
    }
}

// ---- The right answer and the others, row W3 of DESIGN.md 8.4 -----------------------------------------------------------------------------------

constexpr int kFights = 240;                    // of every program
constexpr float kLimit = 90.0f;                 // seconds; whoever has not won by then has not won
struct Outcome { Score score; std::map<std::string, float> from; float blows = 0; };         // from: health lost to each of them, on average. blows: begun by the others, not by the drummer

// They come from anywhere at least seven metres away. Muted: the drummer stands there and beats, and nobody minds.
Outcome Fights(const std::vector<std::string>& ids, const Maker& maker, bool muted = false) {
    Outcome result;
    static const FighterDef hero = Old4();
    for (int seed = 1; seed <= kFights; ++seed) {
        Field s = Yard(static_cast<std::uint64_t>(seed), {-7.5f, 0}, 2, hero.maxHealth, hero);
        Rng place(static_cast<std::uint64_t>(seed) * 77);
        float total = 0, left = 0;
        for (const std::string& id : ids) {
            Vec2 at;
            do at = {place.Unit() * 20 - 10, place.Unit() * 20 - 10}; while (Length(at) > 9 || Length(at - s.Hero().position) < 7 || std::any_of(s.enemies.begin(), s.enemies.end(), [&](const Actor& a) { return Length(Of(s, a.id).position - at) < 1.2f; }));
            s.Join(id, at);
            total += s.enemies.back().def.fighter.maxHealth;
        }
        const Bot bot = maker(static_cast<std::uint64_t>(seed) * 31 + 5);
        int tick = 0;
        while (tick < static_cast<int>(kLimit * 60) && Living(s) > 0 && s.Hero().phase != Phase::Dead) {
            s.tokens.SetCapacity(AttackersAllowed(s.world, 0));
            StepRoom(s, bot(s));
            ++tick;
            if (muted) for (const Actor& a : s.enemies) { s.tokens.Drum(0, a.id); s.tokens.Call(a.id, 0); }
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0 && e.attacker != kNoFighter) result.from[Of(s, e.attacker).def.id.substr(6)] += e.damage / static_cast<float>(kFights);
            for (const Actor& a : s.enemies) result.blows += static_cast<float>(Starts(Of(s, a.id)) && a.def.fighter.id != kDrummer) / static_cast<float>(kFights);
        }
        for (const Actor& a : s.enemies) left += Of(s, a.id).health;
        Count(result.score, s, Living(s) == 0, tick, total - left);
    }
    Average(result.score);
    return result;
}
void Tell(const std::string& name, const Outcome& r) {
    Show(name, r.score);
    std::printf("  %-44s ", "    lost to");
    for (const auto& [who, health] : r.from) std::printf(" %s %.1f", who.c_str(), static_cast<double>(health));
    std::puts(r.from.empty() ? " nobody" : "");
}
// How a wrong answer has to fail: by winning less than half as often, or that or by costing one and a half times the health, and `least` at least.
// Printed: it need not, and is only shown to be honest about it.
enum class Fails { ByWins, ByWinsOrHealth, Printed };
struct Way { std::string name; Maker maker; Fails how = Fails::ByWinsOrHealth; float least = 8.0f; };
struct Trial { std::string title; std::vector<std::string> ids; std::vector<Way> right, wrong; };

std::vector<Trial> Trials() {
    using ch3::Old;
    return {
        {"monk", {kMonk}, {{"parries both sweeps", With(Thinks(SweepIdea::Parry))}, {"steps into the ring", With(Thinks(SweepIdea::StepsIn))}, {"jumps into the ring", With(Thinks(SweepIdea::DodgesIn))}},
            {{"jumps to the side", With(Thinks(SweepIdea::DodgesAside)), Fails::ByWinsOrHealth, 20}, {"jumps back", With(Thinks(SweepIdea::DodgesBack)), Fails::ByWinsOrHealth, 20}, {"runs round him", With(Thinks(SweepIdea::Circles)), Fails::ByWinsOrHealth, 20},
             {"spear wall: TakeFlank", Old(TakeFlank)}, {"spear wall: GuardAndPunish", Old(GuardAndPunish), Fails::ByWinsOrHealth, 20}, {"swarmer: DodgeWell", Old(DodgeWell), Fails::ByWinsOrHealth, 20}, {"charger: BraceForIt", Old(BraceForIt), Fails::ByWins},
             {"two cuts, and away", ch3::CutsAndRuns(2, 90), Fails::ByWinsOrHealth, 20}, {"one cut, and away", ch3::CutsAndRuns(1, 60), Fails::ByWinsOrHealth, 20}, {"only the heavy blow", ch3::OnlyHeavy()}, {"dodges, and the heavy blow", ch3::DodgesAndHeavy()},
             // He is one man with 130 health, and a chain staggers him: whoever stands at his chest and strikes on and on is through in five seconds and pays with one blow.
             {"(light cuts for ever)", Old(Mash), Fails::Printed}}},
        {"drummer + two spears", {kDrummer, kSpear, kSpear}, {{"goes through, to him first", With(Thinks(DrumIdea::GoesThrough))}, {"plants the banner beside him", With(Thinks(DrumIdea::Plants))}},
            // It costs more, but not one and a half times as much: see TheDrumAndTheRoom.
            {{"(clears the front first)", With(Thinks(DrumIdea::FrontFirst)), Fails::Printed}, {"archer: CloseBetweenShots", Old(CloseBetweenShots), Fails::ByWinsOrHealth, 15},
             {"spear wall: GuardAndPunish", Old(GuardAndPunish), Fails::ByWins}, {"swarmer: DodgeWell", Old(DodgeWell), Fails::ByWins}, {"charger: BraceForIt", Old(BraceForIt), Fails::ByWins}, {"(spear wall: TakeFlank)", Old(TakeFlank), Fails::Printed}}}};
}
void TheRightAnswerPays(const Trial& t) {
    std::printf("%s\n", t.title.c_str());
    int wins = kFights;
    float lost = 0;
    for (const Way& way : t.right) {
        const Outcome result = Fights(t.ids, way.maker);
        Tell("right: " + way.name, result);
        CHECK(result.score.fights >= 200 && result.score.wins * 10 >= result.score.fights * 9);
        wins = std::min(wins, result.score.wins); lost = std::max(lost, result.score.lost);              // the others are held against the worst of the right ones
    }
    for (const Way& way : t.wrong) {
        const Outcome result = Fights(t.ids, way.maker);
        Tell(way.name, result);
        const bool fewer = result.score.wins * 2 < wins, health = result.score.lost >= 1.5f * lost && result.score.lost >= way.least;
        std::printf("  %-44s  %s\n", "    fails by", fewer ? "the win rate" : health ? "the health it costs" : "nothing");
        CHECK(way.how == Fails::Printed || fewer || (way.how == Fails::ByWinsOrHealth && health));
    }
}

// Forty seconds against people whom nothing kills, for somebody who strikes nobody.
struct Held { float lost = 0, blows = 0; };
Held Holds(const std::vector<std::string>& ids, const Maker& maker, bool muted) {
    constexpr int kTimes = 60;
    Held sum;
    for (int seed = 1; seed <= kTimes; ++seed) {
        Field s = Yard(static_cast<std::uint64_t>(seed));
        for (std::size_t i = 0; i < ids.size(); ++i) { const float turn = static_cast<float>(i) * 1.9f + static_cast<float>(seed); s.Join(ids[i], {std::cos(turn) * 8, std::sin(turn) * 8}); }
        for (const Actor& a : s.enemies) Tough(s, a.id);
        const Bot man = maker(static_cast<std::uint64_t>(seed) * 31 + 5);
        for (int i = 0; i < 40 * 60; ++i) {
            const Command c = man(s);
            StepRoom(s, c.kind == CommandKind::Attack ? Run({}) : c);
            if (muted) for (const Actor& a : s.enemies) { s.tokens.Drum(0, a.id); s.tokens.Call(a.id, 0); }
            for (const Actor& a : s.enemies) sum.blows += static_cast<float>(Starts(Of(s, a.id)) && a.def.fighter.id != kDrummer) / kTimes;
        }
        sum.lost += (kTough - s.Hero().health) / kTimes;
    }
    return sum;
}
// What the drum does to a room: with it, and with a drummer whom nobody hears, which is what a room is without him. First for those who only defend themselves, then for somebody
// who wants to be done with them: the drummer first, the drummer last, and last with nobody hearing him.
void TheDrumAndTheRoom() {
    const std::vector<std::vector<std::string>> rooms{{kDrummer, kSpear, kSpear}, {kDrummer, kSpear, kSwarmer, kSwarmer}, {kDrummer, kSwarmer, kSwarmer, kSwarmer}, {kDrummer, kCharger, kSpear}};
    const auto names = [](const std::vector<std::string>& ids) { std::string all; for (const std::string& id : ids) if (id != kDrummer) all += " " + id.substr(6); return all; };
    const std::vector<std::pair<const char*, Maker>> waiting{{"stands there", ch2::OnlyStands()}, {"holds his guard", ch3::OnlyGuards()}, {"dodges everything", ch3::Old(DodgeWell)}};
    for (const auto& [name, maker] : waiting) {
        std::printf("What a drum does in forty seconds to somebody who %s\n", name);
        Held all, none;
        for (const auto& ids : rooms) {
            const Held loud = Holds(ids, maker, false), quiet = Holds(ids, maker, true);
            std::printf("  %-52s blows %5.1f, unheard %5.1f    health lost %6.1f, unheard %6.1f\n", names(ids).c_str(), static_cast<double>(loud.blows), static_cast<double>(quiet.blows), static_cast<double>(loud.lost), static_cast<double>(quiet.lost));
            all.lost += loud.lost; all.blows += loud.blows; none.lost += quiet.lost; none.blows += quiet.blows;
        }
        const std::string who = name;
        // More blows for everybody. It is the guard that does not get over it: the posture has no time to come back between two of them. Whoever dodges every one of them does not mind.
        CHECK(all.blows >= 1.2f * none.blows);
        if (who == "stands there") CHECK(all.blows >= 1.5f * none.blows && all.lost >= 1.4f * none.lost);
        if (who == "holds his guard") CHECK(all.blows >= 1.4f * none.blows && all.lost >= 2.0f * none.lost);
    }
    std::puts("What it does to somebody who fights");
    float heard = 0, unheard = 0;
    for (const auto& ids : rooms) {
        const Outcome first = Fights(ids, With(Thinks(DrumIdea::GoesThrough))), last = Fights(ids, With(Thinks(DrumIdea::FrontFirst))), quiet = Fights(ids, With(Thinks(DrumIdea::FrontFirst)), true);
        std::printf("  %-52s him first: health lost %5.1f, %4.1f s    him last: %5.1f, %4.1f s    him last, unheard: %5.1f, %4.1f s\n", names(ids).c_str(), static_cast<double>(first.score.lost), static_cast<double>(first.score.seconds),
            static_cast<double>(last.score.lost), static_cast<double>(last.score.seconds), static_cast<double>(quiet.score.lost), static_cast<double>(quiet.score.seconds));
        // Between two spears, the smallest group in which he is met, it is worth going to him first; where a charger waits for whoever runs past him it is not.
        if (&ids == &rooms.front()) CHECK(last.score.lost >= 1.2f * first.score.lost && last.score.lost >= 1.2f * quiet.score.lost);
        heard += last.blows; unheard += quiet.blows;
    }
    CHECK(heard > 1.05f * unheard);
}

// ---- Every group of the chapter with one of the two in it --------------------------------------------------------------------------------------

struct Group { std::string name; std::vector<std::string> ids, rooms; float budget; };      // rooms: where it can be met. budget: seconds that a program should need, DESIGN.md 1.2
const ChapterDef& Chapter4() { return Four().content.chapters.at(3); }
std::vector<Group> AllGroups() {
    std::vector<Group> all;
    const auto ours = [](const std::vector<std::string>& ids) { return std::any_of(ids.begin(), ids.end(), IsOurs); };
    const auto fits = [](const RoomDef& r, const std::string& id) { const std::string& ground = Foe(id).ground; return ground.empty() || Has(r.ground, ground); };
    for (const RoomDef& r : Chapter4().rooms) for (std::size_t i = 0; i < r.groups.size(); ++i) if (ours(r.groups[i])) all.push_back({r.id.substr(9) + " " + std::to_string(i + 1), r.groups[i], {r.id}, r.kind == RoomKind::Elite ? 27.0f : 20.0f});
    for (std::size_t i = 0; i < Chapter4().deck.size(); ++i) {
        if (!ours(Chapter4().deck[i])) continue;
        Group g{"deck " + std::to_string(i + 1), Chapter4().deck[i], {}, 20.0f};
        for (const RoomDef& r : Chapter4().rooms) if (r.kind == RoomKind::Combat && std::all_of(g.ids.begin(), g.ids.end(), [&](const std::string& id) { return fits(r, id); })) g.rooms.push_back(r.id);
        CHECK(!g.rooms.empty());
        if (!g.rooms.empty()) all.push_back(g);
    }
    return all;
}
// The room as in FieldCh4.h, with the places for a drummer that ARCHITECTURE.md 13.4 asks for in it. The fight alone: what the red camp and the ferry ask for beside it is in test_ch4_encounter and test_ch4_walk.
const career::Place& RoomFor(const std::string& id) {
    static std::map<std::string, career::Place> places;
    const auto known = places.find(id);
    if (known != places.end()) return known->second;
    career::Place place = PlaceFor(id);
    if (Has({"room_ch4_fallen_camp", "room_ch4_dyke", "room_ch4_bamboo_line", "room_ch4_red_camp", "room_ch4_red_guard"}, id)) { place.points.push_back({"drum", 0, {8.5f, 3}, {-1, 0}, 0.5f}); place.points.push_back({"drum", 1, {8.5f, -3}, {-1, 0}, 0.5f}); }
    return places[id] = place;
}
// What it costs to let him drum, over every group that has one: to him first, to him last, and last with nobody hearing him. Fought by somebody plain, for whoever answers every
// blow loses nothing to any of them.
void InEveryGroupItIsFelt() {
    constexpr int kTimes = 100;
    std::puts("What a drum costs in every group that has one, health lost: him first / him last / him last and unheard");
    for (const bool parries : {true, false}) {
        float all[3] = {}, free[3] = {}, covered[3] = {};
        int groups = 0, felt = 0;
        for (const Group& g : AllGroups()) {
            if (!Has(g.ids, kDrummer)) continue;
            float lost[3] = {};
            for (int how = 0; how < 3; ++how) for (int seed = 1; seed <= kTimes; ++seed) {
                Field s(RoomFor(g.rooms[static_cast<std::size_t>(seed) % g.rooms.size()]), static_cast<std::uint64_t>(seed) * 31, Old4(), 2);
                for (const std::string& id : g.ids) s.Enter(id, false);
                Plain man(static_cast<std::uint64_t>(seed) * 7 + 1, how == 0 ? DrumIdea::GoesThrough : DrumIdea::FrontFirst, parries);
                career::GetsLoose loose;
                for (int tick = 0; tick < 7200 && Living(s) > 0 && s.Hero().phase != Phase::Dead; ++tick) {
                    s.tokens.SetCapacity(AttackersAllowed(s.world, 0));
                    StepRoom(s, loose(s, man(s)));
                    if (how == 2) for (const Actor& a : s.enemies) { s.tokens.Drum(0, a.id); s.tokens.Call(a.id, 0); }
                }
                lost[how] += (s.Hero().def.maxHealth - std::max(s.Hero().health, 0.0f)) / kTimes;
            }
            std::printf("  %-11s%-16s %5.1f / %5.1f / %5.1f%s\n", parries ? "parries" : "jumps back", g.name.c_str(), static_cast<double>(lost[0]), static_cast<double>(lost[1]), static_cast<double>(lost[2]), Has(g.ids, kMonk) ? "   a monk covers him" : "");
            for (int how = 0; how < 3; ++how) { all[how] += lost[how]; (Has(g.ids, kMonk) ? covered : free)[how] += lost[how]; }
            ++groups; felt += lost[1] >= 1.05f * lost[2];
        }
        std::printf("  %-11s%-16s %5.1f / %5.1f / %5.1f: unheard he costs %.2f times less, and in %d of %d groups it is felt\n", "", "on average", static_cast<double>(all[0] / static_cast<float>(groups)), static_cast<double>(all[1] / static_cast<float>(groups)), static_cast<double>(all[2] / static_cast<float>(groups)), static_cast<double>(all[1] / all[2]), felt, groups);
        CHECK(all[1] >= 1.12f * all[2] && felt * 4 >= groups * 3);
        // To go to him first is a way like the other where nobody stands before him, and the wrong one where a monk does. The hint in the data says so.
        CHECK(free[0] <= 1.15f * free[1] && free[1] <= 1.3f * free[0]);
        CHECK(covered[0] >= 1.4f * covered[1]);
    }
}
struct Log { int fights = 0, wins = 0, longIdle = 0; float lost = 0, seconds = 0, longest = 0, idle = 0, against = 0, quiet = 0; std::string idler, pusher; };
// idle: of the two, standing about with nothing in hand. Who stands before the drummer, or beats, is not idle. against: he walks and does not come on. quiet: nobody
// of them strikes, whatever they show, though a monk is there. Without one it is not asked: a drummer alone is no danger, and the spears of chapter 1 stay behind their
// guard for as long as somebody runs round them.
void Watch(const Group& g, int seed, const Bot& person, float health, float limit, Log& log) {
    Field s(RoomFor(g.rooms[static_cast<std::size_t>(seed) % g.rooms.size()]), static_cast<std::uint64_t>(seed) * 31, Old4(health), 2);
    for (const std::string& id : g.ids) s.Enter(id, false);
    struct Man { Vec2 at; int still = 0; Vec2 was; int pushes = 0; };
    std::map<FighterId, Man> men;
    career::GetsLoose loose;
    int tick = 0, struckAt = 0;
    float stood = 0;
    while (tick < static_cast<int>(limit * 60) && Living(s) > 0 && s.Hero().phase != Phase::Dead) {
        s.tokens.SetCapacity(AttackersAllowed(s.world, 0));
        StepRoom(s, loose(s, person(s)));
        ++tick;
        const bool monk = std::any_of(s.enemies.begin(), s.enemies.end(), [&](const Actor& a) { return a.def.fighter.id == kMonk && InFight(Of(s, a.id)); });
        if (!monk || std::any_of(s.enemies.begin(), s.enemies.end(), [&](const Actor& a) { const Fighter& f = Of(s, a.id); return InFight(f) && Attacking(f) && MoveOf(f)->touches; })) struckAt = tick;
        log.quiet = std::max(log.quiet, static_cast<float>(tick - struckAt) / 60.0f);
        for (const Actor& a : s.enemies) {
            const Fighter& f = Of(s, a.id);
            if (!IsOurs(f.def.id)) continue;
            Man& man = men[a.id];
            const bool busy = !InFight(f) || f.phase != Phase::Idle || !a.memory.mechanicState.empty();
            if (busy || Length(f.position - man.at) > 0.4f) { man.at = f.position; man.still = 0; } else ++man.still;
            const float wants = f.phase == Phase::Idle ? Length(f.desiredVelocity) : 0.0f;
            man.pushes = wants > 1.0f && Length(f.position - man.was) * 60 < 0.15f * wants ? man.pushes + 1 : std::max(man.pushes - 3, 0);
            man.was = f.position;
            if (const float pushes = static_cast<float>(man.pushes) / 60.0f; pushes > log.against) { log.against = pushes; log.pusher = f.def.id.substr(6); }
            const float idle = static_cast<float>(man.still) / 60.0f;
            stood = std::max(stood, idle);
            if (idle > log.idle) { log.idle = idle; log.idler = f.def.id.substr(6); }
        }
    }
    const float seconds = static_cast<float>(tick) / 60.0f;
    ++log.fights; log.wins += Living(s) == 0; log.longIdle += stood > 8; log.lost += s.Hero().def.maxHealth - std::max(s.Hero().health, 0.0f); log.seconds += seconds; log.longest = std::max(log.longest, seconds);
}
void EveryGroup(const Group& g) {
    constexpr int kTimes = 60;
    const std::vector<std::vector<std::string>> hard{{"enemy_musketeer", kSpear, kMonk, kSwarmer, kSwarmer}};
    const bool waits = std::find(hard.begin(), hard.end(), g.ids) != hard.end();
    std::string who;
    for (const std::string& id : g.ids) who += " " + id.substr(6);
    std::printf("  %-16s%s\n", g.name.c_str(), who.c_str());
    for (const bool knows : {false, true}) {
        std::printf("    %-22s", knows ? "knows them" : "first time");
        bool below = false;
        for (const BannerUse use : {BannerUse::Well, BannerUse::Badly, BannerUse::Never}) {
            Log log;
            for (int seed = 1; seed <= kTimes; ++seed) {
                const std::uint64_t dice = static_cast<std::uint64_t>(seed) * 7 + 1;
                Watch(g, seed, knows ? Bears(Regular(career::kAverage, 8, dice), use) : Bears(Newcomer(dice), use), 0, 120, log);
            }
            std::printf("  %s %3.0f %% -%5.1f %5.1f s", use == BannerUse::Well ? "banner well" : use == BannerUse::Badly ? "  badly" : "  never", 100.0 * log.wins / log.fights, static_cast<double>(log.lost / kTimes), static_cast<double>(log.seconds / kTimes));
            below = below || log.wins * 10 < kTimes * (knows ? 9 : 7);
            // The lines of the plan are 70 and 90 of 100. The groups belong to the run data, so whatever misses them is printed. It is a failure when a group falls clearly below them;
            // one does, that of the ferry, where in the game two begin and the others follow two at a time (test_ch4_groups has it so): only when hardly anybody comes through any more.
            CHECK(log.wins * 100 >= kTimes * (waits ? knows ? 55 : 35 : knows ? 85 : 65));
            CHECK(log.seconds / kTimes <= 2.5f * g.budget && log.longest < 120);                      // and no room stays open for ever
        }
        std::puts(below ? knows ? "   BELOW 90" : "   BELOW 70" : "");
    }
    // Against somebody who waits nobody falls asleep, wherever the stones are.
    const std::vector<std::pair<const char*, Maker>> waiting = {{"only dodges", ch3::OnlyDodges()}, {"only guards", ch3::OnlyGuards()}, {"stands there", ch2::OnlyStands()}, {"has his back to the wall", ch3::BackToTheWall()}};
    for (const auto& [name, maker] : waiting) {
        Log log;
        for (int seed = 1; seed <= 20; ++seed) Watch(g, seed, maker(static_cast<std::uint64_t>(seed) * 31 + 5), kTough, 45, log);
        const bool lively = log.idle <= 10 && log.longIdle <= 1;
        CHECK(lively);
        if (!lively) std::printf("    the hero %s: idle %.1f s (%s), %d fights over 8 s\n", name, static_cast<double>(log.idle), log.idler.c_str(), log.longIdle);
        CHECK(log.quiet <= 12);
        if (log.quiet > 12) std::printf("    the hero %s: %.1f s without a blow from anybody\n", name, static_cast<double>(log.quiet));
        CHECK(log.against <= 2.5f);
        if (log.against > 2.5f) std::printf("    the hero %s: %s walks against something for %.1f s\n", name, log.pusher.c_str(), static_cast<double>(log.against));
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    void (*const rules[])() = {NobodyThere, Rules, NobodyIsHeldInPlace, StruckInTheMiddle, OutOfTheFire, SameSeedSameFight, AbsurdNumbers, TheSweepAndItsAnswers, HisBlowsInOrder, LetsGoOfWhoeverStepsBack, TheOtherEnd, TheRaisedGuard, StandsBeforeTheDrummer, HeEndsTheWaiting, CalledByTheDrum, SweepsRoundTheBanner,
        KeepsTheTime, CannotBeChasedForEver, WithHisBackToTheWall, GoesToHisPlace, WhereItIsHeard, KeepsToHisMen, WhoHearsItPressesOn, TheDeadDrum, OnlyHeardOnesCount, AloneHeStands, StruckBeforeItFalls, NeverDangerousHimself, TheDrumAndTheRoom, InEveryGroupItIsFelt};
    int job = 0;
    for (const auto rule : rules) if (shard.Owns(job++)) rule();
    for (const Trial& t : Trials()) if (shard.Owns(job++)) TheRightAnswerPays(t);
    for (const Group& g : AllGroups()) if (shard.Owns(job++)) EveryGroup(g);
    return Report("ai_ch4");
}
