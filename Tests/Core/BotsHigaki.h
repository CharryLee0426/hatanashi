#pragma once
// The field on which Higaki fights for his banner, as DESIGN.md 4.3 has it, and the programs that fight him there. They prove that his rules work and that
// they can be answered; they say nothing about how the fight feels.
#include "../../Source/HataCore/Private/AiShared.h"
#include "Bots.h"
#include "Chapter4.h"
#include "Hata/Boons.h"
#include <array>
#include <map>

namespace higaki {
using namespace room;

inline const BossDef& Def() { return Four().higaki; }
inline float Number(const char* name) { return Tuned(Def().tuning, name, -1000.0f); }
inline Tick Ticks(const char* name) { return static_cast<Tick>(Number(name)); }

// ---- The field. Nobody has built the room yet: these are the marks that ARCHITECTURE.md 13.1 asks for, and the room is to have them like this ------------------

constexpr float kRing = 12.0f, kLaneHalf = 2.5f, kLaneEnd = 16.0f;     // the lane runs along x, and goes on beyond the ring on both sides
constexpr float kHorse = 1.15f, kCart = 1.15f;                          // radius of what stops him
inline constexpr Vec2 kHeroStart{-9.0f, 0}, kLordStart{4.5f, -1.5f}, kHorseAt{0.5f, -6.0f};
inline constexpr Vec2 kCartAt[] = {{-6.5f, 8.1f}, {7.5f, 7.3f}};
inline const std::vector<PointDef>& Marks() {
    static const std::vector<PointDef> marks{{"banner", 0, {0, 0}, {-1, 0}, 0.3f},
        {"man", 0, {-1.8f, 2.4f}, {0.6f, -0.8f}, 0.5f}, {"man", 1, {1.8f, 2.4f}, {-0.6f, -0.8f}, 0.5f}, {"man", 2, {-2.4f, -2.0f}, {0.77f, 0.64f}, 0.5f}, {"man", 3, {2.6f, -1.8f}, {-0.82f, 0.57f}, 0.5f},
        {"plant", 0, {-6.0f, -4.0f}, {1, 0}, 0.4f}, {"plant", 1, {6.5f, -2.5f}, {-1, 0}, 0.4f}, {"plant", 2, {0.5f, 6.8f}, {0, -1}, 0.4f},
        {"run", 0, {-15, 0}, {1, 0}, 1.0f}, {"run", 1, {15, 0}, {-1, 0}, 1.0f}};
    return marks;
}

struct Charge { Tick began = 0, strikes = 0, ended = 0; Vec2 from, to; int startup = 0; bool braced = false, thing = false, men = false, landed = false; };      // strikes: when it first touched the player, 0 = never
struct Meadow : Sim {
    std::vector<FighterId> men;
    std::map<FighterId, FighterId> goesFor;
    std::map<FighterId, BrainMemory> minds;
    std::vector<Charge> runs;
    std::set<std::string> heard;
    std::map<std::string, float> hurt, dealt;
    std::string shown;
    int plantings = 0, cut = 0, clangs = 0, taken = 0, fallen = 0, breaks = 0, risen = 0;       // clangs: blows of the player on his spear; fallen: men who went down; risen: men who got up for Higaki
    float widest = 0, byMen = 0;                                                    // health that he has lost to his own men
    std::array<bool, 2> carts{true, true};
    bool horse = true;                                                              // it has not held him up yet; it does so once
    std::function<void(Meadow&)> watch;                                             // called when the brains have decided and the rules have not stepped yet

    Meadow(std::uint64_t seed, const FighterDef& hero, const BossDef& def = Def(), bool marks = true) : Sim(seed, 2, hero, kHeroStart) {
        edge = kRing;
        bossDef = def;
        bossId = AddBoss(world, bossDef, kLordStart, Normalized(kHeroStart - kLordStart)).at(0);
        const std::vector<PointDef>& all = Marks();
        for (std::size_t i = 0; i < bossDef.men.size(); ++i) for (const PointDef& mark : all) if (mark.id == "man" && mark.order == static_cast<int>(i)) men.push_back(world.Add(SoldierOf(i).fighter, Team::Enemy, mark.at, mark.facing));
        if (marks) world.SetPoints(all);
        else world.SetPoints({all.front()});
        Put(kHorseAt, kHorse, 0, "horse");
        for (const Vec2 at : kCartAt) Put(at, kCart, 1, "cart");
        SeatField(world, bossDef, bossId, men);
    }
    const EnemyDef& SoldierOf(std::size_t man) const { return shipped::Enemy(bossDef.men[man].enemyId); }
    const Fighter& Lord() const { return *world.Find(bossId); }
    const FieldState& Field() const { return *world.Field(); }
    const Fighter& Man(std::size_t i) const { return *world.Find(men[i]); }
    void Set(int phase, float share = 1.0f) { world.FindMutable(bossId)->health = bossDef.fighter.maxHealth * bossDef.phases[static_cast<std::size_t>(phase)].healthBelow * share; boss.bossPhase = phase; }
    bool Down() const { return Lord().phase == Phase::Dead; }
    float Left() const { return Lord().health / Lord().def.maxHealth; }
    int Standing(Team team) const { int n = 0; for (const FighterId id : men) n += world.Find(id)->team == team && InFight(*world.Find(id)); return n; }
    bool IsMan(FighterId id) const { return std::find(men.begin(), men.end(), id) != men.end(); }

    // The order of the engine: who may strike, whom everybody goes for, the brains, the rules, the bodies.
    void Step(const Command& hero) {
        world.Submit(player, hero);
        tokens.SetCapacity(AttackersAllowed(world, 0));
        for (std::size_t i = 0; i < men.size(); ++i) {
            const FighterId id = men[i];
            const Fighter& me = *world.Find(id);
            if (!world.Seated(id).empty()) { minds[id] = {}; continue; }
            std::vector<FighterId> gone;
            for (const auto& [who, whom] : goesFor) if (who != id && me.team == Team::Player && world.Find(who)->team == Team::Player && InFight(*world.Find(who))) gone.push_back(whom);
            FighterId& target = goesFor.try_emplace(id, kNoFighter).first->second;
            target = ChooseTarget(world, id, player, gone, target);
            if (target == kNoFighter && me.team == Team::Player) target = bossId;         // there is only one to go for
            world.Submit(id, ThinkEnemy(SoldierOf(i), minds[id], world, id, target, tokens, rng));
        }
        world.Submit(bossId, ThinkBoss(bossDef, boss, world, bossId, player, rng));
        if (boss.mechanicState != shown) { shown = boss.mechanicState; heard.insert(shown); }
        if (watch) watch(*this);
        const FieldOwner before = Field().owner;
        world.Step(true);
        Write(before);
        Collide();
        if (Down()) world.FallTogether(Team::Enemy);
    }

private:
    void Put(Vec2 at, float radius, int hits, const char* tag) {
        posts.push_back({at, radius});
        PropDef cover;
        cover.at = at; cover.radius = radius; cover.hits = hits; cover.tag = tag;
        world.AddProp(cover);
    }
    void Write(FieldOwner) {
        const Tick now = world.Now();
        const Fighter& lord = Lord();
        const MoveDef* move = MoveOf(lord);
        const bool runs_ = move && move->telegraph == Telegraph::Charge && (lord.phase == Phase::Startup || lord.phase == Phase::Active);
        if (runs_ && (runs.empty() || runs.back().ended > 0)) { Charge run; run.began = now; run.from = lord.position; run.startup = lord.action.startup; runs.push_back(run); }
        for (const CombatEvent& e : world.Events()) {
            const bool ran = e.attacker == bossId && e.moveId == "move_higaki_charge" && !runs.empty();
            if (ran && e.target == player && runs.back().strikes == 0) { runs.back().strikes = now; runs.back().braced = e.outcome == HitOutcome::Braced; runs.back().landed = e.outcome != HitOutcome::Dodged && e.outcome != HitOutcome::PerfectDodge && !runs.back().braced; }
            if (e.moveId == "higaki_ran_into" && !runs.empty()) { runs.back().thing = true; horse = horse && Length(lord.position - kHorseAt) > kHorse + 1.0f; }
            if (e.moveId == "higaki_stopped" && !runs.empty()) runs.back().men = true;
            if (e.target == player && e.damage > 0) hurt[IsMan(e.attacker) ? "man" : e.moveId] += e.damage;
            if (e.target == bossId && e.damage > 0) { dealt[e.attacker == player ? e.moveId : "man"] += e.damage; if (IsMan(e.attacker)) byMen += e.damage; }
            if (e.target == bossId && e.attacker == player && e.outcome == HitOutcome::Blocked) ++clangs;
            breaks += e.target == bossId && e.outcome == HitOutcome::PostureBroken;
        }
        if (!runs_ && !runs.empty() && runs.back().ended == 0) { runs.back().ended = now; runs.back().to = lord.position; }
        for (const WorldEvent& e : world.WorldEvents()) {
            if (e.kind == WorldEventKind::PropBroken && e.id == "cart") { std::erase_if(posts, [&](const Post& post) { return Length(post.at - e.at) < 0.01f; }); carts[Length(e.at - kCartAt[0]) < 0.1f ? 0 : 1] = false; }
            cut += e.kind == WorldEventKind::FieldFallen;
            taken += e.kind == WorldEventKind::FieldTaken && e.id == "player";
            fallen += e.kind == WorldEventKind::WentDown && IsMan(e.who);
            risen += e.kind == WorldEventKind::TeamChanged && IsMan(e.who) && world.Find(e.who)->team == Team::Enemy;
        }
        const bool his = Field().prop != 0 && Field().circle > 0.0f;
        if (his && !stood_) ++plantings;
        stood_ = his;
        widest = std::max(widest, Field().circle);
    }
    // Bodies keep each other apart, a dodge goes through them, whoever sits is in nobody's way. The ring is a wall, but for the two mouths of the lane.
    void Collide() {
        const std::size_t count = world.Fighters().size();
        const auto place = [&](const Fighter& f, Vec2 at) { world.SetTransform(f.id, at, f.facing); };
        const auto solid = [](const Fighter& f) { return InFight(f) && f.phase != Phase::Dodge; };
        for (std::size_t i = 0; i < count; ++i) for (std::size_t j = i + 1; j < count; ++j) {
            const Fighter& a = world.Fighters()[i], &b = world.Fighters()[j];
            if (!solid(a) || !solid(b)) continue;
            const Vec2 gap = b.position - a.position;
            const float overlap = a.def.radius + b.def.radius - Length(gap);
            if (overlap <= 0) continue;
            const Vec2 push = Normalized(gap) * (overlap * 0.5f);
            place(a, a.position - push); place(b, b.position + push);
        }
        for (std::size_t i = 0; i < count; ++i) {
            const Fighter& f = world.Fighters()[i];
            for (const Post& post : posts) if (Length(f.position - post.at) < post.radius + f.def.radius) place(f, post.at + Normalized(f.position - post.at) * (post.radius + f.def.radius));
            place(f, Within(f.position, f.def.radius));
        }
    }
    bool stood_ = false;

public:
    static Vec2 Within(Vec2 at, float radius) {
        const float side = kLaneHalf - radius;
        if (std::fabs(at.y) <= side && std::fabs(at.x) > kRing - 1.0f) return {std::clamp(at.x, radius - kLaneEnd, kLaneEnd - radius), at.y};
        if (Length(at) <= kRing - radius) return at;
        const Vec2 in = Normalized(at) * (kRing - radius);
        if (std::fabs(at.x) > kRing - 0.5f && std::fabs(at.y) < kLaneHalf + 0.5f) return {std::clamp(at.x, radius - kLaneEnd, kLaneEnd - radius), std::clamp(at.y, -side, side)};             // the wall of the lane
        return in;
    }
};

// ---- What a program knows and what it does -----------------------------------------------------------------------------------------------

struct Eyes { const char* name; Tick fastest, slowest; float overlooks; int shaky; };        // as in BotsTwins.h
inline constexpr Eyes kSharp{"at once", 0, 0, 0.0f, 0}, kHuman{"15-25 ticks", 15, 25, 0.0f, 3}, kFirstMeeting{"15-25 ticks, misses 1 in 7", 15, 25, 0.14f, 6};

enum class With : std::uint8_t { Parry, Guard, Dodge };                             // an ordinary or a heavy blow
enum class Versus : std::uint8_t { Brace, Aside, Lure, Guard };                     // a run: into the spear; out of its line; into the horse, a cart, or out of its line when there is none; behind the guard
enum class Where : std::uint8_t { Cuts, Leaves, Stays };                            // his circle: to the pole; out of it, so that he comes after him; fights him in it as anywhere else
struct Habits {
    const char* name = "";
    Eyes eyes = kSharp;
    With answer = With::Parry;
    Versus run = Versus::Brace;
    Where circle = Where::Cuts;
    bool takes = true;                                          // goes and stands at the banner when it is nobody's and no run can come for a while
    int hits = 3;                                               // so many blows at one opening
    bool greedy = false;                                        // strikes whenever nothing is coming that he has seen, also at a raised spear
    int learnsSpear = 0;                                        // ... until it has clanged so often
    int learnsPole = 0;                                         // so many plantings he fights in the circle before he goes for the pole
    int learnsBrace = 0;                                        // so many runs he steps aside before he braces
    int learnsBanner = 0;                                       // so many runs before he thinks of the banner
    bool locked = false;                                        // looks at Higaki only, and sees his men when they are before him
    bool hides = false;                                         // stays behind the horse and the carts, and comes out only for what is open
    bool banner = false;                                        // plants his own at once and stays beside it
    float keeps = 0;                                            // stays so many metres away from him, and comes only when a run has been held up; stands still for that
    bool spares = false;                                        // holds back a blow that would meet the pole as well, and goes back into the circle at once: he does neither, not even by accident
};

class Soldier {
public:
    Soldier(const Habits& habits, std::uint64_t seed) : habits_(habits), rng_(seed) {}

    Command operator()(Meadow& s) {
        const Command c = Decide(s);
        return habits_.spares && c.kind == CommandKind::Attack && MeetsPole(s, c) ? Command{CommandKind::Move, c.direction * 0.0005f, {}} : c;
    }

private:
    static bool MeetsPole(const Meadow& s, const Command& c) {
        const Prop* pole = s.world.FindProp(s.Field().prop);
        if (!pole || s.Field().owner != FieldOwner::Enemy) return false;
        const Vec2 off = pole->position - s.Hero().position;
        const MoveDef& move = MoveNamed(s.Hero().def, c.moveId);
        return Length(off) <= move.range + move.lunge + pole->def.radius + 0.3f && Dot(Normalized(off), Normalized(c.direction)) > 0.0f;
    }
    Command Decide(Meadow& s) {
        now_ = s.world.Now();
        const Fighter& me = s.Hero();
        Watch(s);
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Run({});
        const Fighter* threat = nullptr;
        int soonest = 1000;
        for (const Fighter& f : s.world.Fighters()) if (Knows(s, f)) if (const int eta = Eta(s, f); eta >= 0 && eta < soonest) { threat = &f; soonest = eta; }
        if (threat) if (Command c; Defend(s, *threat, soonest, c)) return c;
        if (me.phase == Phase::Guard || me.phase == Phase::Brace) return Lower();
        return Offend(s, threat ? soonest : 1000);
    }

    struct Look { int swing = 0; Phase phase = Phase::Idle; Tick from = 0, delay = 0; bool overlooked = false; int early = 0; };

    void Watch(const Meadow& s) {
        looks_.resize(s.world.Fighters().size());
        for (const Fighter& f : s.world.Fighters()) {
            Look& look = looks_[static_cast<std::size_t>(f.id)];
            const Phase phase = f.phase == Phase::Active ? Phase::Startup : f.phase;
            if (phase == look.phase && f.action.swing == look.swing) continue;
            const Tick delay = habits_.eyes.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(habits_.eyes.slowest - habits_.eyes.fastest + 1)));
            const bool overlooks = rng_.Unit() < habits_.eyes.overlooks;
            const int shaky = habits_.eyes.shaky;
            look = {f.action.swing, phase, now_, delay, overlooks, shaky > 0 ? static_cast<int>(rng_.Below(static_cast<std::uint32_t>(2 * shaky + 1))) - shaky : 0};
        }
        for (const CombatEvent& e : s.world.Events()) if (e.attacker == s.player && e.target == s.bossId && e.outcome == HitOutcome::Hit) ++row_;
        if (Attacking(s.Lord())) row_ = 0;
    }
    const Look& At(const Fighter& f) const { return looks_[static_cast<std::size_t>(f.id)]; }
    bool Noticed(const Fighter& f) const { return now_ - At(f).from >= At(f).delay; }
    bool Knows(const Meadow& s, const Fighter& f) const {
        if (f.team == Team::Player || !InFight(f) || !Attacking(f) || At(f).overlooked || !Noticed(f)) return false;
        return !habits_.locked || f.id == s.bossId || Dot(f.position - s.Hero().position, s.Lord().position - s.Hero().position) > 0.0f;
    }
    static bool Affords(const Meadow& s, float cost) { return s.Hero().stamina >= cost; }

    bool Defend(const Meadow& s, const Fighter& threat, int eta, Command& out) {
        const Fighter& me = s.Hero();
        const Telegraph kind = MoveOf(threat)->telegraph;
        const Vec2 from = me.position - threat.position, side = AwayFromLine(s, threat);
        const int early = At(threat).early;
        if (kind == Telegraph::Charge) {
            const bool braces = habits_.run == Versus::Brace && static_cast<int>(s.runs.size()) > habits_.learnsBrace;
            if (braces) {
                out = me.phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, DefenceAim(s.world, me.id, from * -1.0f, true), {}};
                if (me.phase == Phase::Brace && Dot(me.facing, Normalized(from) * -1.0f) < 0.9f) out = Lower();
                return eta <= 26 + early;
            }
            if (habits_.run == Versus::Guard) { out = Guard(DefenceAim(s.world, me.id, from * -1.0f, false)); return eta <= 12; }
            if (threat.phase == Phase::Startup && !Affords(s, me.def.dodgeCost)) { out = Run(side); return true; }
            out = Dodge(side);
            return eta <= 6 + early;
        }
        if (kind == Telegraph::Unparryable) {
            if (eta <= 6 + early && Affords(s, me.def.dodgeCost)) { out = Dodge(side * 0.8f + Normalized(from) * 0.6f); return true; }
            if (me.phase == Phase::Guard || me.phase == Phase::Brace) { out = Lower(); return true; }
            return false;
        }
        With answer = habits_.answer;
        if (kind == Telegraph::Undodgeable && answer == With::Dodge) answer = With::Guard;
        switch (answer) {
            case With::Parry:
                if (me.phase == Phase::Guard && me.phaseTick >= me.parryTicks && eta > 6) { out = Lower(); return true; }
                out = Guard(DefenceAim(s.world, me.id, from * -1.0f, false));
                return me.phase == Phase::Guard || eta <= 5 + early;
            case With::Guard: out = Guard(DefenceAim(s.world, me.id, from * -1.0f, false)); return eta <= 12;
            case With::Dodge: out = Dodge(side * 0.5f - Normalized(from) * 0.87f); return eta <= 5 + early && Affords(s, me.def.dodgeCost);
        }
        return false;
    }

    // Ticks for which he lies open, as far as one can see.
    int OpenFor(const Fighter& f) const {
        if (!InFight(f) || !Noticed(f)) return 0;
        if (f.phase == Phase::Broken) return f.brokenTicks - f.phaseTick;
        if (f.phase == Phase::Stagger) return f.staggerTicks - f.phaseTick;
        if (f.phase == Phase::Recovery && MoveOf(f)) return MoveOf(f)->next.empty() ? MoveOf(f)->recovery - f.phaseTick : 0;
        return 0;
    }
    static bool Reaches(const Meadow& s, const MoveDef& move, Vec2 at, float radius) { return Length(at - s.Hero().position) <= move.range + radius - 0.1f; }
    Command Strike(const Meadow& s, const Fighter& foe, int time) const {
        const Fighter& me = s.Hero();
        const KitDef& kit = Kit(Rank::Hatamoto);
        const Vec2 to = foe.position - me.position;
        const MoveDef &heavy = MoveNamed(me.def, kit.heavy), &light = MoveNamed(me.def, kit.light);
        if (time > heavy.startup + 6 && time < 1000 && (foe.phase == Phase::Broken || foe.phase == Phase::Stagger) && Affords(s, heavy.staminaCost)) return Reaches(s, heavy, foe.position, foe.def.radius) ? Cut(to, kit.heavy) : Goes(s, foe.position, 0.5f);
        return Reaches(s, light, foe.position, foe.def.radius) ? Cut(to, kit.light) : Goes(s, foe.position, 0.5f);
    }
    Command Goes(const Meadow& s, Vec2 goal, float near) const {
        const Vec2 to = goal - s.Hero().position;
        if (Length(to) <= near) return Command{CommandKind::Move, (s.Lord().position - s.Hero().position) * 0.0005f, {}};
        Vec2 way = Normalized(to);
        for (const Post& post : s.posts) {
            const Vec2 off = post.at - s.Hero().position;
            const float along = Dot(off, way), aside = way.x * off.y - way.y * off.x;
            if (along > 0 && along < std::min(Length(to), 2.0f) + post.radius && std::fabs(aside) < post.radius + 0.55f) way = Normalized(way * 0.3f + (aside > 0 ? Vec2{way.y, -way.x} : Vec2{-way.y, way.x}));
        }
        return Run(way);
    }
    // Behind the horse or a cart, seen from him.
    bool Hide(const Meadow& s, Vec2& spot) const {
        float least = 1000;
        const auto offer = [&](Vec2 at, float radius) { const Vec2 behind = at + Normalized(at - s.Lord().position) * (radius + 1.0f); const float way = Length(behind - s.Hero().position); if (way < least) { least = way; spot = Meadow::Within(behind, 0.5f); } };
        if (s.horse || habits_.hides) offer(kHorseAt, kHorse);                               // whoever wants to lure him goes to what still holds him; whoever only hides goes behind anything
        for (std::size_t i = 0; i < 2; ++i) if (s.carts[i]) offer(kCartAt[i], kCart);
        return least < (habits_.hides ? 40.0f : 8.0f);
    }

    // Away from him, and along the wall when there is one behind him.
    static Command Away(const Meadow& s, float metres) {
        const Vec2 me = s.Hero().position, off = me - s.Lord().position;
        if (Length(off) >= metres) return Command{CommandKind::Move, off * -0.0005f, {}};
        Vec2 way = Normalized(off);
        if (Length(me) > kRing - 1.6f && Dot(way, me) > 0) { const Vec2 along = Side(Normalized(me)); way = Normalized(along * (Dot(along, off) > 0 ? 1.0f : -1.0f) - Normalized(me) * 0.15f); }
        for (const Post& post : s.posts) {
            const Vec2 to = post.at - me;
            const float along = Dot(to, way), aside = way.x * to.y - way.y * to.x;
            if (along > 0 && along < 2.0f + post.radius && std::fabs(aside) < post.radius + 0.55f) way = Normalized(way * 0.3f + (aside > 0 ? Vec2{way.y, -way.x} : Vec2{-way.y, way.x}));
        }
        return Run(way);
    }

    Command Offend(Meadow& s, int soonest) {
        const Fighter& me = s.Hero();
        const Fighter& lord = s.Lord();
        const MoveDef& light = MoveNamed(me.def, Kit(Rank::Hatamoto).light);
        const FieldState& field = s.Field();
        const Vec2 to = lord.position - me.position;
        const float distance = Length(to);
        const int cut = light.startup + light.active + light.cancelFrom + 8;                 // a cut, and the guard up again
        const bool time = soonest > cut;
        const std::string& state = s.boss.mechanicState;
        const bool runs = s.boss.bossPhase == 0, his = field.owner == FieldOwner::Enemy, stands = field.prop != 0;
        const bool shielded = lord.phase == Phase::Guard && Dot(lord.facing, to) < 0.0f;

        // A man who fights for Higaki, and is nearer: he goes first, while Higaki has nothing open.
        const int open = OpenFor(lord);
        const Fighter* man = nullptr;
        for (const FighterId id : s.men) if (const Fighter& f = *s.world.Find(id); f.team == Team::Enemy && InFight(f) && Length(f.position - me.position) < (man ? Length(man->position - me.position) : 3.2f)) man = &f;

        if (habits_.banner && s.world.BannerOf(s.player) == nullptr && me.plant.wait == 0 && me.phase == Phase::Idle) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return {}; }
        if (habits_.spares && his && stands && Length(me.position - field.at) > field.circle - 0.5f) return Goes(s, field.at, 0.5f);          // a dodge has carried him out: back in
        if (habits_.keeps > 0) {
            const bool held = lord.phase == Phase::Stagger || lord.phase == Phase::Broken, comes = Attacking(lord) && MoveOf(lord)->telegraph == Telegraph::Charge && Noticed(lord);
            if (time && held && open > 10 && distance < 1.2f + 0.08f * static_cast<float>(open) + light.range) return Strike(s, lord, open);
            if (man && time) return Strike(s, *man, OpenFor(*man));
            return comes ? Command{CommandKind::Move, to * 0.0005f, {}} : Away(s, habits_.keeps);
        }
        const bool busy = me.phase != Phase::Idle;                                           // his own last cut still has to come back
        if (time && open > light.startup + (busy ? 16 : 3) && distance < 1.2f + 0.08f * static_cast<float>(open) + light.range) if (row_ < habits_.hits || open > cut + 20) return Strike(s, lord, open);
        if (man && time) return Strike(s, *man, OpenFor(*man));
        if (habits_.hides) if (Vec2 spot; Hide(s, spot)) return Goes(s, spot, 0.3f);

        if (runs) {
            const bool charges = state == "higaki_charge";
            const bool learnt = static_cast<int>(s.runs.size()) >= habits_.learnsBanner;
            if (habits_.takes && learnt && field.owner == FieldOwner::Nobody && !charges) return Goes(s, field.at, 1.3f);
            if (habits_.run == Versus::Lure && (charges || state == "higaki_turns")) if (Vec2 spot; Hide(s, spot)) return Goes(s, spot, 0.3f);
        } else if (his && stands && field.circle > 0) {
            const Where circle = habits_.circle == Where::Cuts && s.plantings <= habits_.learnsPole ? Where::Stays : habits_.circle;
            if (circle == Where::Cuts && time) {
                const Prop* pole = s.world.FindProp(field.prop);
                return pole && Reaches(s, light, pole->position, pole->def.radius) ? Cut(pole->position - me.position, light.id) : Goes(s, field.at, 0.5f);
            }
            if (circle == Where::Leaves) {
                const Vec2 out = me.position - field.at;
                if (Length(lord.position - field.at) <= field.circle) return Length(out) < field.circle + 2.4f ? Run(Normalized(Normalized(out) + (Length(me.position) > kRing - 1.5f ? Side(Normalized(out)) * 1.5f : Vec2{}))) : Command{CommandKind::Move, to * 0.0005f, {}};
            }
        }
        // Whatever else: near him, and a cut whenever he shows his side and nothing is coming.
        const bool knows = s.clangs >= habits_.learnsSpear;
        if (time && Reaches(s, light, lord.position, lord.def.radius) && !Attacking(lord) && (habits_.greedy ? !shielded || !knows : !shielded) && row_ < habits_.hits) return Cut(to, light.id);
        if (Attacking(lord) && Noticed(lord) && distance < 3.4f) return Command{CommandKind::Move, to * 0.0005f, {}};
        return Goes(s, lord.position, 2.5f);
    }

    Habits habits_;
    Rng rng_;
    Tick now_ = 0;
    std::vector<Look> looks_;
    int row_ = 0;
};

// ---- Whole fights ---------------------------------------------------------------------------------------------------------------------

inline FighterDef Hero(float health = 130.0f) { FighterDef hero = HeroIn(Four().content, "ch4", Rank::Hatamoto); hero.maxHealth = health; return hero; }

// The boons that somebody has when he comes to the field: he walks through the whole chapter and takes one of what he is offered each time. Those of chapter 4 are
// being written; what is offered here are those of the chapters before, and whatever else Content/Data has by now.
struct Kitted { RunState run; FighterDef hero; };
inline Kitted Prepared(std::uint64_t seed) {
    Kitted out;
    Profile profile = Hatamoto();
    Rng dice(seed * 6151 + 11);
    const RunContent& content = Four().content;
    RunDirector director(content, profile);
    director.SetBaseHealth(130);
    CHECK(director.Begin("ch4", dice.Next()).ok);
    const auto start = director.StartOffers();
    if (!start.empty()) CHECK(director.TakeStart(start[dice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
    for (int depth = 1; depth <= content.chapters.at(3).roomsBeforeBoss + 1; ++depth) {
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
    float lost = 0, seconds = 0, won = 0, left = 0;             // as in BotsTwins.h
    int braced = 0, things = 0, stopped = 0, taken = 0, plantings = 0, cut = 0, clangs = 0, risen = 0, breaks = 0;
    float widest = 0, byMen = 0;
    std::array<int, 3> diedIn{};
    std::array<float, 3> phaseSeconds{}, phaseLost{};           // of the fights that were won; of all of them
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
        if (trial.boons) kit = Prepared(static_cast<std::uint64_t>(seed)); else { kit.hero = Hero(); kit.run.health = 130; }
        for (const std::string& id : trial.extra) if (std::find(kit.run.boons.begin(), kit.run.boons.end(), id) == kit.run.boons.end()) kit.run.boons.push_back(id);
        Meadow s(static_cast<std::uint64_t>(seed), kit.hero, def);
        BoonEffects effects(Four().content, kit.run);
        effects.EnterRoom(s.world, s.player);
        const float full = def.fighter.maxHealth, before = s.Hero().health;
        float until = 0;
        if (trial.phase >= 0) {
            const std::size_t phase = static_cast<std::size_t>(trial.phase);
            s.Set(trial.phase);
            if (phase + 1 < def.phases.size()) until = full * def.phases[phase + 1].healthBelow;
        }
        auto bot = make(static_cast<std::uint64_t>(seed));
        int tick = 0;
        std::array<float, 3> spent{}, bled{};
        while (tick < static_cast<int>(trial.limit * 60) && s.Left() * full > until && s.Hero().phase != Phase::Dead) {
            const std::size_t stage = static_cast<std::size_t>(std::clamp(s.boss.bossPhase, 0, 2));
            const float health = s.Hero().health;
            s.Step(bot(s));
            ++tick;
            spent[stage] += 1.0f / 60.0f;
            bled[stage] += std::max(health - s.Hero().health, 0.0f);
        }
        const bool won = s.Left() * full <= until && s.Hero().phase != Phase::Dead;
        ++t.fights; t.wins += won; t.deaths += s.Hero().phase == Phase::Dead; t.endless += tick >= static_cast<int>(trial.limit * 60);
        t.lost += std::max(before - s.Hero().health, 0.0f); t.seconds += static_cast<float>(tick) / 60.0f;
        if (won) { t.won += static_cast<float>(tick) / 60.0f; for (std::size_t i = 0; i < 3; ++i) t.phaseSeconds[i] += spent[i]; } else t.left += s.Left();
        for (std::size_t i = 0; i < 3; ++i) t.phaseLost[i] += bled[i];
        if (s.Hero().phase == Phase::Dead) {
            ++t.diedIn[static_cast<std::size_t>(std::clamp(s.boss.bossPhase, 0, 2))];
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.outcome == HitOutcome::Killed) ++t.killers[std::to_string(s.boss.bossPhase + 1) + " " + (s.IsMan(e.attacker) ? "man" : e.moveId)];
        }
        for (const Charge& run : s.runs) { t.braced += run.braced; t.things += run.thing; t.stopped += run.men; }
        t.taken += s.taken; t.plantings += s.plantings; t.cut += s.cut; t.clangs += s.clangs; t.risen += s.risen; t.breaks += s.breaks; t.byMen += s.byMen; t.widest += s.widest;
        t.heard.insert(s.heard.begin(), s.heard.end());
        for (const auto& [what, sum] : s.hurt) t.hurt[what] += sum;
        for (const auto& [what, sum] : s.dealt) t.dealt[what] += sum;
    }
    return t;
}
inline void Show(const std::string& what, const Tally& t) {
    const auto each = [&](float sum) { return static_cast<double>(sum / static_cast<float>(std::max(t.fights, 1))); };
    const auto count = [&](int sum) { return each(static_cast<float>(sum)); };
    const auto phase = [&](std::size_t i) { return static_cast<double>(t.phaseSeconds[i] / static_cast<float>(std::max(t.wins, 1))); };
    std::printf("  %-44s %4d/%d %5.1f%%  lost %5.1f (%.0f+%.0f+%.0f)  won in %5.1f s (%.0f+%.0f+%.0f)  left %3.0f%%  braced %.1f thing %.1f men %.1f taken %.1f  planted %.1f cut %.1f to %.1f m, risen %.1f  clang %.1f break %.1f  by men %.0f  died in %d/%d/%d%s\n", what.c_str(), t.wins, t.fights, static_cast<double>(t.Rate() * 100),
        each(t.lost), each(t.phaseLost[0]), each(t.phaseLost[1]), each(t.phaseLost[2]), static_cast<double>(t.Won()), phase(0), phase(1), phase(2), static_cast<double>(t.left * 100 / static_cast<float>(std::max(t.fights - t.wins, 1))), count(t.braced), count(t.things), count(t.stopped), count(t.taken), count(t.plantings), count(t.cut),
        each(t.widest), count(t.risen), count(t.clangs), count(t.breaks), each(t.byMen), t.diedIn[0], t.diedIn[1], t.diedIn[2], t.endless ? ("  endless " + std::to_string(t.endless)).c_str() : "");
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

inline Habits BannerSeize() { Habits h; h.name = "BannerSeize"; return h; }        // the answer: takes the banner, braces, cuts the pole, answers each blow
inline Habits Reacts(Habits h) { h.eyes = kHuman; return h; }
inline Habits Ignores() { Habits h; h.name = "neither cuts nor leaves"; h.circle = Where::Stays; h.spares = true; return h; }
inline Habits ByAccident() { Habits h; h.name = "cuts it by accident only"; h.circle = Where::Stays; return h; }
inline Habits Leaves() { Habits h; h.name = "leaves the circle"; h.circle = Where::Leaves; return h; }
inline Habits NoMechanic() { Habits h; h.name = "no mechanic"; h.eyes = kHuman; h.answer = With::Dodge; h.takes = false; h.run = Versus::Aside; h.circle = Where::Stays; return h; }
inline Habits DrawsAndDodges() { Habits h = NoMechanic(); h.name = "draws him out, dodges"; h.circle = Where::Leaves; return h; }
inline Habits LockedOn() { Habits h; h.name = "locked on him, never at the banner"; h.takes = false; h.circle = Where::Stays; h.locked = true; h.run = Versus::Aside; return h; }
inline Habits FirstTime() {
    Habits h;
    h.name = "first meeting"; h.eyes = kFirstMeeting; h.locked = h.greedy = true; h.hits = 4; h.learnsSpear = 6; h.learnsPole = 2; h.learnsBrace = 2; h.learnsBanner = 3;
    return h;
}
inline Habits StepsAside() { Habits h; h.name = "takes it, and steps aside"; h.run = Versus::Aside; return h; }
inline Habits Lures() { Habits h; h.name = "lures him into the horse and the carts"; h.run = Versus::Lure; return h; }
inline Habits Hides() { Habits h; h.name = "hides behind the horse and the carts"; h.takes = false; h.run = Versus::Aside; h.circle = Where::Stays; h.hides = true; return h; }
inline Habits Keeps() { Habits h; h.name = "keeps away and braces"; h.takes = false; h.keeps = 8; return h; }
inline Habits Sees(Habits h) { h.eyes = kFirstMeeting; return h; }                 // does the same, and overlooks as much as somebody who meets him for the first time
// Somebody of middling skill who meets him for the so-manieth time in this save: as in Chapter2.h he takes one lesson from each meeting, and overlooks a fifth
// less than before. A guess, like the one there.
inline Habits Meeting(int number) {
    Habits h = FirstTime();
    const int lessons = number - 1;
    h.eyes = {"20-30 ticks", 20, 30, 0.14f, 6};
    for (int i = 0; i < lessons; ++i) h.eyes.overlooks *= 0.8f;
    if (lessons >= 1) { h.learnsPole = 1; h.learnsSpear = 3; }
    if (lessons >= 2) { h.learnsPole = 0; h.learnsBanner = 0; }
    if (lessons >= 3) { h.learnsBrace = 0; h.locked = false; }
    if (lessons >= 4) { h.learnsSpear = 0; h.hits = 3; }
    if (lessons >= 5) h.greedy = false;
    return h;
}
inline auto As(const Habits& habits) { return [habits](std::uint64_t seed) { return Soldier(habits, seed); }; }

// Those who know one thing. Each strikes at every opening as well, or he could not win at all.
inline bool Opening(const Meadow& s, Command& out) {
    const Fighter* open = Nearest(s, [](const Fighter& f) { return InFight(f) && Open(f); });
    if (!open || Length(open->position - s.Hero().position) > 3.4f) return false;
    out = Assault(s, *open, Kit(Rank::Hatamoto).light);
    return true;
}
inline const Fighter* NearestFoe(const Meadow& s) { return Nearest(s, [](const Fighter& f) { return InFight(f); }); }
inline Vec2 ToNearest(const Meadow& s) { const Fighter* foe = NearestFoe(s); return foe ? foe->position - s.Hero().position : Vec2{1, 0}; }
inline Command OnlyDodge(Meadow& s) { Command c; return Opening(s, c) ? c : Dodge(Side(ToNearest(s))); }
inline Command OnlyGuard(Meadow& s) { Command c; return Opening(s, c) ? c : Guard(DefenceAim(s.world, s.player, ToNearest(s), false)); }
inline Command OnlyBack(Meadow& s) { Command c; return Opening(s, c) ? c : Run(Normalized(ToNearest(s)) * -1.0f); }
inline Command OnlyMash(Meadow& s) { const Fighter* foe = NearestFoe(s); return foe ? Assault(s, *foe, Kit(Rank::Hatamoto).light) : Command{}; }
inline Command OnlyHeavy(Meadow& s) { const Fighter* foe = NearestFoe(s); return foe ? Assault(s, *foe, Kit(Rank::Hatamoto).heavy) : Command{}; }
inline Command OnlyThrust(Meadow& s) { const Fighter* foe = NearestFoe(s); return foe ? Assault(s, *foe, Kit(Rank::Hatamoto).thrust) : Command{}; }
inline Command OnlyBrace(Meadow& s) { Command c; return Opening(s, c) ? c : Command{CommandKind::Brace, DefenceAim(s.world, s.player, ToNearest(s), true), {}}; }
inline Command OnlyParry(Meadow& s) {
    if (Command c; Opening(s, c)) return c;
    const Fighter& me = s.Hero();
    if (me.phase == Phase::Guard && me.phaseTick >= me.parryTicks - 1) return Lower();
    return Guard(DefenceAim(s.world, s.player, ToNearest(s), false));
}
// "Plants his own banner as soon as they meet, and stands there": beside the pole, his guard up, and he strikes at whatever is open.
inline Command OnlyPlants(Meadow& s) {
    if (Command c; Opening(s, c)) return c;
    const Prop* pole = s.world.BannerOf(s.player);
    if (!pole && s.Hero().plant.wait == 0 && s.Hero().phase == Phase::Idle) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return {}; }
    if (pole && Length(pole->position - s.Hero().position) > 1.4f) return s.Hero().phase == Phase::Guard ? Lower() : Run(Normalized(pole->position - s.Hero().position));
    return Guard(DefenceAim(s.world, s.player, ToNearest(s), false));
}
// The same with a start of their own for every seed: they decide nothing by chance, and all fights would be the same one.
inline auto Later(Command (*bot)(Meadow&)) { return [bot](std::uint64_t seed) { return [bot, waits = static_cast<int>(seed * 7 % 61)](Meadow& s) mutable { return waits-- > 0 ? Command{} : bot(s); }; }; }

}  // namespace higaki
