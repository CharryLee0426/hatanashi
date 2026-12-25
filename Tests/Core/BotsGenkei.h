#pragma once
// The room under the keep where 严景 waits, as DESIGN.md 4.4 and ARCHITECTURE.md 14.1 have it, and the programs that fight him there. They prove that his rules work and that they can be
// answered; they say nothing about how the fight feels.
#include "../../Source/HataCore/Private/GenkeiGround.h"
#include "Bots.h"
#include "BotsOrders.h"
#include "Chapter5.h"
#include "Hata/Boons.h"
#include <array>
#include <map>

namespace genkei {
using namespace room;

inline const BossDef& Def() { return Five().genkei; }
inline float Number(const char* name) { return Tuned(Def().tuning, name, -1000.0f); }
inline Tick Ticks(const char* name) { return static_cast<Tick>(Number(name)); }
constexpr std::size_t kParts = 5;

// ---- The room. Nobody has built it yet: these are the marks that ARCHITECTURE.md 14.1 asks for ----------------------------------------------------------------

constexpr float kWall = 11.0f, kPillar = 0.5f;
inline constexpr Vec2 kHeroStart{-8.5f, 0}, kLordStart{2.5f, 0};
inline constexpr Vec2 kPillars[] = {{4.24f, 4.24f}, {-4.24f, 4.24f}, {-4.24f, -4.24f}, {4.24f, -4.24f}};
inline const std::vector<PointDef>& Marks() {
    static const std::vector<PointDef> marks{{"window", 0, {-4.6f, 9.9f}, {0.42f, -0.9f}, 0.5f}, {"window", 1, {0, 10.9f}, {0, -1}, 0.5f}, {"window", 2, {4.6f, 9.9f}, {-0.42f, -0.9f}, 0.5f},
        {"plant", 0, {0, 4.2f}, {0, -1}, 0.4f}, {"plant", 1, {-3.64f, -2.1f}, {1, 0}, 0.4f}, {"plant", 2, {3.64f, -2.1f}, {-1, 0}, 0.4f},
        {"attendant", 0, {10.0f, -2.5f}, {-1, 0}, 0.5f}, {"attendant", 1, {-10.0f, -2.5f}, {1, 0}, 0.5f}};
    return marks;
}

struct OrderSeen { OrderKind kind = OrderKind::None; Tick began = 0; int startup = 0; std::string became; };
struct Tower : Sim {
    struct Body { FighterId id; EnemyDef def; BrainMemory memory; };
    std::vector<Body> folk;                                                         // his attendants, and the men of the player
    std::vector<FighterId> attendants;
    std::map<FighterId, FighterId> goesFor;
    std::map<std::string, float> hurt, dealt, when;                                 // by what the player loses health; with what he takes it, and what the other one was at
    std::set<std::string> heard;
    std::vector<std::string> shown;                                                 // every state, in order
    std::vector<OrderSeen> orders;
    std::string state;
    int returned = 0, stuck = 0, read = 0, braced = 0, plantings = 0, cut = 0, met = 0, called = 0, answered = 0, beaten = 0, slow = 0, flanked = 0, breaks = 0, bodiesMost = 0, given = 0;
    float widest = 0;
    std::function<void(Tower&)> watch;                                              // called when the brains have decided and the rules have not stepped yet

    Tower(std::uint64_t seed, const FighterDef& hero, const BossDef& def = Def(), bool marks = true, int ordersLeft = 3) : Sim(seed, 2, hero, kHeroStart) {
        edge = kWall;
        bossDef = def;
        bossId = AddBoss(world, bossDef, kLordStart, Vec2{-1, 0}).at(0);
        if (marks) {
            world.SetPoints(Marks());
            for (const Vec2 at : kPillars) { posts.push_back({at, kPillar}); PropDef cover; cover.at = at; cover.radius = kPillar; cover.hits = 0; cover.tag = "pillar"; world.AddProp(cover); }
        }
        if (ordersLeft >= 0) world.TakeBaton(player, ordersLeft, orders::Nine());
    }
    const Fighter& Lord() const { return *world.Find(bossId); }
    const FieldState* Pole() const { const FieldState* field = world.Field(); return field && field->prop != 0 && field->owner == FieldOwner::Enemy && field->circle > 0.0f ? field : nullptr; }
    void Set(int part, float share = 1.0f) { world.FindMutable(bossId)->health = bossDef.fighter.maxHealth * bossDef.phases[static_cast<std::size_t>(part)].healthBelow * share; boss.bossPhase = part; }
    bool Down() const { return Lord().phase == Phase::Dead; }
    float Left() const { return Lord().health / Lord().def.maxHealth; }
    int Part() const { return std::clamp(boss.bossPhase, 0, static_cast<int>(kParts) - 1); }
    bool IsAttendant(FighterId id) const { return std::find(attendants.begin(), attendants.end(), id) != attendants.end(); }
    int Standing() const { int n = 0; for (const FighterId id : attendants) n += InFight(*world.Find(id)); return n; }
    int Bodies() const { int n = 0; for (const Fighter& f : world.Fighters()) n += f.phase != Phase::Dead && !f.out; return n; }
    std::vector<Hazard> Lanes() const { std::vector<Hazard> lanes; for (const Hazard& h : world.Hazards()) if (h.def.lane && h.def.owner == bossId) lanes.push_back(h); return lanes; }

    // The order of the engine: who may strike, whom everybody goes for, the brains, the rules, the bodies.
    void Step(const Command& hero) {
        world.Submit(player, hero);
        tokens.SetCapacity(AttackersAllowed(world, 0));
        for (Body& one : folk) {
            const Fighter& me = *world.Find(one.id);
            std::vector<FighterId> taken;
            if (me.team == Team::Player) for (const auto& [who, whom] : goesFor) if (who != one.id && world.Find(who)->team == Team::Player && InFight(*world.Find(who))) taken.push_back(whom);
            FighterId& target = goesFor.try_emplace(one.id, kNoFighter).first->second;
            target = ChooseTarget(world, one.id, player, taken, target);
            world.Submit(one.id, ThinkEnemy(one.def, one.memory, world, one.id, target, tokens, rng));
        }
        world.Submit(bossId, ThinkBoss(bossDef, boss, world, bossId, player, rng));
        if (boss.mechanicState != state) {
            state = boss.mechanicState;
            heard.insert(state);
            shown.push_back(state);
            called += state == "genkei_calls"; answered += state == "genkei_answered"; flanked += state == "genkei_flank";
            if (state == bossDef.summon.state) for (int i = 0; i < bossDef.summon.count; ++i) attendants.push_back(Join(Attendant(), Team::Enemy, DoorOf(i)));
        }
        if (watch) watch(*this);
        was_ = What(Lord());
        world.Step(true);
        Write();
        Collide();
    }

private:
    Vec2 DoorOf(int i) const { for (const PointDef& p : world.Points()) if (p.id == "attendant" && p.order == i) return p.at; return Vec2{9.5f, i == 0 ? -2.0f : 2.0f}; }
    FighterId Join(const EnemyDef& def, Team side, Vec2 at) { const FighterId id = world.Add(def.fighter, side, at, Hero().position - at); folk.push_back({id, def, {}}); return id; }
    void Write() {
        const Tick now = world.Now();
        const Fighter& lord = Lord();
        if (const MoveDef* move = MoveOf(lord); move && lord.phase == Phase::Startup && lord.phaseTick == 0) {
            const OrderKind kind = move->id == "move_genkei_volley" ? OrderKind::Volley : move->id == "move_genkei_rush" ? OrderKind::Charge : move->id == "move_genkei_guard" ? OrderKind::Shield : OrderKind::None;
            if (kind != OrderKind::None) orders.push_back({kind, now, lord.action.startup, {}});
        }
        if (!orders.empty() && orders.back().became.empty() && lord.phase == Phase::Stagger && lord.phaseTick <= 1 && state == "genkei_beaten") {
            const bool full = lord.staggerTicks >= Ticks("beaten_ticks");
            orders.back().became = full ? "beaten" : "slow"; beaten += full; slow += !full;
        }
        for (const CombatEvent& e : world.Events()) {
            if (e.attacker == player && e.target == bossId && e.outcome == HitOutcome::Braced) ++returned;
            if (e.attacker == bossId && e.target == player && e.outcome == HitOutcome::Braced) ++braced;
            if (e.target == player && e.damage > 0) hurt[e.moveId] += e.damage;
            if (e.target == bossId && e.damage > 0) when[std::to_string(Part() + 1) + " " + was_] += e.damage;
            if (e.target == bossId && e.damage > 0) dealt[e.attacker == player ? e.moveId : "men"] += e.damage;
            breaks += e.target == bossId && e.outcome == HitOutcome::PostureBroken;
        }
        for (const WorldEvent& e : world.WorldEvents()) {
            stuck += e.kind == WorldEventKind::Caught && e.who == bossId;
            read += e.kind == WorldEventKind::KeysRead;
            cut += e.kind == WorldEventKind::FieldFallen;
            given += e.kind == WorldEventKind::OrderGiven;
            if (e.kind != WorldEventKind::ManComes) continue;
            Vec2 at = e.at;
            if (Length(at) > edge - 0.5f) at = Normalized(at) * (edge - 0.5f);
            const EnemyDef& def = Enemy4(e.id);
            if (const FighterId id = world.AddOrdered(def.fighter, e.thing, at); id != kNoFighter) folk.push_back({id, def, {}});
        }
        const FieldState* pole = Pole();
        if (pole && pole->prop != pole_) { ++plantings; pole_ = pole->prop; }
        met += pole && world.BannersMeet();
        if (pole) widest = std::max(widest, pole->circle);
        bodiesMost = std::max(bodiesMost, Bodies());
    }
    // Bodies keep each other apart, a dodge goes through them, whoever walks off is in nobody's way.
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
            if (Length(f.position) > edge - f.def.radius) place(f, Normalized(f.position) * (edge - f.def.radius));
        }
    }
    std::string What(const Fighter& lord) const {
        if (lord.phase == Phase::Broken) return "broken";
        if (state == "genkei_open" || state == "genkei_stuck" || state == "genkei_pole" || state == "genkei_beaten" || state == "genkei_answered" || state == "genkei_asks") return state.substr(7);
        return lord.phase == Phase::Stagger ? "stagger" : lord.phase == Phase::Startup ? "startup" : lord.phase == Phase::Active ? "active" : lord.phase == Phase::Recovery ? "recovery" : lord.phase == Phase::Dodge ? "leap" : lord.phase == Phase::Guard ? "guard" : lord.phase == Phase::Brace ? "brace" : "idle";
    }
    PropId pole_ = 0;
    std::string was_;
};

// ---- What a program knows and what it does -----------------------------------------------------------------------------------------------------------------

struct Eyes { const char* name; Tick fastest, slowest; float overlooks; int shaky; };        // as in BotsTwins.h
inline constexpr Eyes kSharp{"at once", 0, 0, 0.0f, 0}, kHuman{"15-25 ticks", 15, 25, 0.0f, 3}, kFirstMeeting{"15-25 ticks, misses 1 in 7", 15, 25, 0.14f, 6};

enum class With : std::uint8_t { Parry, Guard, Dodge };                             // an ordinary or a heavy blow
enum class Stance : std::uint8_t { Waits, Flanks, Lures, Strikes };                 // his spear on the ground: until it is up; round his side; behind a pillar; right into it
enum class Circle : std::uint8_t { Cuts, Plants, Leaves, Stays };                   // his banner: to the pole; the own one into the circle; out of it, so that he comes after him; fights him in it as anywhere else
enum class Command4 : std::uint8_t { Orders, Slowly, Pillars, Steps };              // his orders: the one that beats it; pillar, spear, heavy blow; a pillar for all three; out of the way
struct Habits {
    const char* name = "";
    Eyes eyes = kSharp;
    With answer = With::Parry;
    Stance stance = Stance::Waits;
    bool braces = true;                                         // a run, his and that of his men; otherwise he goes out of its line
    bool varies = true;                                         // never three with one key while he reads
    bool patient = false;                                       // strikes only at what is open
    Circle circle = Circle::Cuts;
    Command4 orders = Command4::Orders;
    bool sees5 = true;                                          // answers each of the four as its sign asks; otherwise all of them with `answer`
    int hits = 3;                                               // so many blows at one opening
    int learnsStance = 0;                                       // strikes into it until so many have come back
    int learnsReads = 0;                                        // three with one key until so many have been parried
    int learnsPole = 0;                                         // so many plantings he fights in the circle before he does something about it
    int learnsOrders = 0;                                       // so many orders he only steps aside
    int learnsRun = 0;                                          // so many runs he steps aside before he braces
    bool locked = false;                                        // looks at him only, and sees his men when they are before him
    bool hides = false;                                         // stays behind the pillars, and comes out only for what is open
    bool banner = false;                                        // plants his own at once and stays beside it
    bool spares = false;                                        // holds back a blow that would meet the pole as well, and goes back into the circle at once: he does neither, not even by accident
    // What somebody does who looks for a way round a question. Found by those who looked for one: each of them has won far too often once.
    std::array<OrderKind, 3> early{};                           // gives such an order in each of the first three parts: in the fourth he has all of them again
    OrderKind same = OrderKind::None;                           // this order against each of his, whatever that is
    bool guesses = false;                                       // any order against each of his, before anything can be seen of it
    bool behind = false;                                        // goes round him while he gives an order, and cuts his back
    bool through = false;                                       // dodges through him where he has his guard before him, and cuts his back
    bool menFirst = false;                                      // in the third part he goes for the men as long as one of them is up, and for him only after that
    std::string mash5 = {};                                     // in the fifth part nothing but this one key
};

class General {
public:
    General(const Habits& habits, std::uint64_t seed) : habits_(habits), rng_(seed) {}

    Command operator()(Tower& s) {
        const Command c = Decide(s);
        return habits_.spares && c.kind == CommandKind::Attack && MeetsPole(s, c) ? Command{CommandKind::Move, c.direction * 0.0005f, {}} : c;
    }

private:
    static bool MeetsPole(const Tower& s, const Command& c) {
        const FieldState* field = s.Pole();
        const Prop* pole = field ? s.world.FindProp(field->prop) : nullptr;
        if (!pole) return false;
        const Vec2 off = pole->position - s.Hero().position;
        const MoveDef& move = MoveNamed(s.Hero().def, c.moveId);
        return Length(off) <= move.range + move.lunge + pole->def.radius + 0.3f && Dot(Normalized(off), Normalized(c.direction)) > 0.0f;
    }
    Command Decide(Tower& s) {
        now_ = s.world.Now();
        const Fighter& me = s.Hero();
        Watch(s);
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Run({});
        const Fighter* threat = nullptr;
        int soonest = 1000;
        for (const Fighter& f : s.world.Fighters()) if (Knows(s, f)) if (const int eta = Eta(s, f); eta >= 0 && eta < soonest) { threat = &f; soonest = eta; }
        if (!habits_.mash5.empty() && s.Part() == 4) return Mashes(s);
        GivesEarly(s, soonest);
        if (Command c; Volley(s, threat ? soonest : 1000, c)) return c;
        if (threat) if (Command c; Defend(s, *threat, soonest, c)) return c;
        if (me.phase == Phase::Guard || me.phase == Phase::Brace) return Lower();
        GivesBlindly(s, soonest);
        if (Command c; WayRound(s, soonest, c)) return c;
        return Offend(s, threat ? soonest : 1000);
    }

    // ---- Those who look for a way round
    Command Mashes(const Tower& s) const {
        const Vec2 to = s.Lord().position - s.Hero().position;
        return Length(to) <= MoveNamed(s.Hero().def, habits_.mash5).range + 0.25f ? Cut(to, habits_.mash5) : Run(Round(s, to));
    }
    void GivesEarly(Tower& s, int soonest) {
        if (s.given > given_) { given_ = s.given; part_ = s.Part(); }                            // one in each part, and the next one when it has gone out
        if (s.Part() >= 3 || part_ == s.Part() || s.Hero().phase != Phase::Idle || soonest <= 28 || s.boss.phaseSince + 60 >= now_) return;
        const OrderKind mine = habits_.early[static_cast<std::size_t>(s.Part())];
        const Vec2 to = s.Lord().position - s.Hero().position;
        if (mine != OrderKind::None && Length(to) < 9 && s.world.WhyNot(s.player, mine) == OrderBar::None) s.world.Submit(s.player, orders::Orders(mine, Normalized(to)));
    }
    bool SeesAnOrder() const { return Sees("genkei_order_volley") || Sees("genkei_order_charge") || Sees("genkei_order_shield"); }
    static bool Orders(const Tower& s) { return s.state.rfind("genkei_order", 0) == 0; }
    void GivesBlindly(Tower& s, int soonest) {
        if ((!habits_.guesses && habits_.same == OrderKind::None) || s.Part() != 3 || !Orders(s) || blindly_ == s.orders.size() || s.Hero().phase != Phase::Idle) return;
        if (!habits_.guesses && (!SeesAnOrder() || soonest <= 24)) return;
        const OrderKind mine = habits_.guesses ? static_cast<OrderKind>(1 + rng_.Below(3)) : habits_.same;
        if (s.world.WhyNot(s.player, mine) != OrderBar::None) return;
        s.world.Submit(s.player, orders::Orders(mine, Normalized(s.Lord().position - s.Hero().position)));
        blindly_ = s.orders.size();
    }
    static Command RoundTo(const Tower& s, Vec2 at, Vec2 looks, float distance) {                // to the back of whoever stands there and looks there
        const Vec2 out = s.Hero().position - at, u = Normalized(out);
        return Run(Round(s, Normalized(Side(u) * (Cross(looks, u) >= 0 ? 1.0f : -1.0f) + u * ((distance - Length(out)) * 1.2f))));
    }
    bool WayRound(const Tower& s, int soonest, Command& out) const {
        const Fighter& lord = s.Lord();
        const Vec2 to = lord.position - s.Hero().position;
        const MoveDef& light = MoveNamed(s.Hero().def, Kit(Rank::Hatamoto).light);
        const float front = Dot(lord.facing, Normalized(to) * -1.0f);
        if (habits_.behind && s.Part() == 3 && Orders(s) && SeesAnOrder()) {
            out = front > -0.25f ? RoundTo(s, lord.position, lord.facing, 1.45f) : Reaches(s, light, lord.position, lord.def.radius) ? Cut(to, light.id) : Run(to);
            return true;
        }
        if (habits_.menFirst && s.Part() == 2 && soonest > 24) {
            const Fighter* man = nullptr;
            for (const FighterId id : s.attendants) if (const Fighter& f = *s.world.Find(id); InFight(f) && (!man || Length(f.position - s.Hero().position) < Length(man->position - s.Hero().position))) man = &f;
            if (man) { out = Reaches(s, light, man->position, man->def.radius) ? Cut(man->position - s.Hero().position, light.id) : Run(Round(s, man->position - s.Hero().position)); return true; }
        }
        if (habits_.through && (s.Part() == 2 || s.Part() == 3) && soonest >= 20) {
            const bool shut = lord.phase == Phase::Guard || lord.phase == Phase::Brace || (s.Pole() && Length(lord.position - s.Pole()->at) <= s.Pole()->circle);
            if (!shut) return false;
            if (front < 0.35f && Reaches(s, light, lord.position, lord.def.radius)) out = Cut(to, light.id);
            else if (Length(to) < 1.9f && Affords(s, 30) && front > 0.5f) out = Dodge(to);
            else out = Length(to) > 1.4f ? Run(Round(s, to)) : RoundTo(s, lord.position, lord.facing, 1.45f);
            return true;
        }
        return false;
    }

    struct Look { int swing = 0; Phase phase = Phase::Idle; Tick from = 0, delay = 0; bool overlooked = false; int early = 0; };

    Tick Delay() { return habits_.eyes.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(habits_.eyes.slowest - habits_.eyes.fastest + 1))); }
    void Watch(const Tower& s) {
        looks_.resize(s.world.Fighters().size());
        for (const Fighter& f : s.world.Fighters()) {
            Look& look = looks_[static_cast<std::size_t>(f.id)];
            const Phase phase = f.phase == Phase::Active ? Phase::Startup : f.phase;
            if (phase == look.phase && f.action.swing == look.swing) continue;
            const Tick delay = Delay();
            const bool overlooks = rng_.Unit() < habits_.eyes.overlooks;
            const int shaky = habits_.eyes.shaky;
            look = {f.action.swing, phase, now_, delay, overlooks, shaky > 0 ? static_cast<int>(rng_.Below(static_cast<std::uint32_t>(2 * shaky + 1))) - shaky : 0};
        }
        for (const CombatEvent& e : s.world.Events()) if (e.attacker == s.player && e.target == s.bossId && e.outcome == HitOutcome::Hit) ++row_;
        if (Attacking(s.Lord())) row_ = 0;
        if (s.state != sign_) { sign_ = s.state; signAt_ = now_ + Delay(); }
        if (!s.orders.empty() && s.orders.size() != ordersSeen_) { ordersSeen_ = s.orders.size(); gave_ = false; pillar_ = -1; }
        runs_ += s.state == "genkei_charge" && before_ != "genkei_charge";
        before_ = s.state;
    }
    bool Sees(const char* state) const { return sign_ == state && now_ >= signAt_; }
    const Look& At(const Fighter& f) const { return looks_[static_cast<std::size_t>(f.id)]; }
    bool Noticed(const Fighter& f) const { return now_ - At(f).from >= At(f).delay; }
    bool Knows(const Tower& s, const Fighter& f) const {
        if (f.team == Team::Player || !InFight(f) || !Attacking(f) || At(f).overlooked || !Noticed(f)) return false;
        return !habits_.locked || f.id == s.bossId || Dot(f.position - s.Hero().position, s.Lord().position - s.Hero().position) > 0.0f;
    }
    static bool Affords(const Tower& s, float cost) { return s.Hero().stamina >= cost; }

    bool Defend(const Tower& s, const Fighter& threat, int eta, Command& out) {
        const Fighter& me = s.Hero();
        const Telegraph kind = MoveOf(threat)->telegraph;
        const Vec2 from = me.position - threat.position, side = AwayFromLine(s, threat);
        const int early = At(threat).early;
        if (kind == Telegraph::Charge) {
            if (habits_.stance == Stance::Lures && threat.id == s.bossId) return false;                    // he stands behind a pillar for this
            if (habits_.braces && (threat.id != s.bossId || runs_ > habits_.learnsRun)) {
                out = me.phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, DefenceAim(s.world, me.id, from * -1.0f, true), {}};
                if (me.phase == Phase::Brace && Dot(me.facing, Normalized(from) * -1.0f) < 0.9f) out = Lower();
                return eta <= 26 + early;
            }
            if (threat.phase == Phase::Startup && !Affords(s, me.def.dodgeCost)) { out = Run(side); return true; }
            out = Dodge(side);
            return eta <= 6 + early;
        }
        if (kind == Telegraph::Unparryable && habits_.sees5) {
            if (eta <= 6 + early && Affords(s, me.def.dodgeCost)) { out = Dodge(side * 0.8f + Normalized(from) * 0.6f); return true; }
            if (me.phase == Phase::Guard || me.phase == Phase::Brace) { out = Lower(); return true; }
            return false;
        }
        With answer = habits_.answer;
        if (answer == With::Guard && habits_.sees5 && me.posture > 45.0f && Affords(s, me.def.dodgeCost)) answer = With::Dodge;           // behind his guard as long as it holds
        if (kind == Telegraph::Undodgeable && answer == With::Dodge && habits_.sees5) answer = With::Guard;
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
    int OpenFor(const Tower& s, const Fighter& f) const {
        if (!InFight(f)) return 0;
        if (f.id == s.bossId && f.phase == Phase::Idle && Sees("genkei_open")) return s.boss.timer - now_;
        if (!Noticed(f)) return 0;
        if (f.phase == Phase::Broken) return f.brokenTicks - f.phaseTick;
        if (f.phase == Phase::Stagger) return f.staggerTicks - f.phaseTick;
        if (f.phase == Phase::Recovery && MoveOf(f)) return MoveOf(f)->next.empty() ? MoveOf(f)->recovery - f.phaseTick : 0;
        return 0;
    }
    static bool Reaches(const Tower& s, const MoveDef& move, Vec2 at, float radius) { return Length(at - s.Hero().position) <= move.range + radius - 0.1f; }
    // A blow at him: heavy when there is time for it, and never the third with one key while he reads and is not at the end of something.
    Command Strike(const Tower& s, const Fighter& foe, int time) const {
        const Fighter& me = s.Hero();
        const KitDef& kit = Kit(Rank::Hatamoto);
        const Vec2 to = foe.position - me.position;
        const MoveDef &heavy = MoveNamed(me.def, kit.heavy), &light = MoveNamed(me.def, kit.light), &thrust = MoveNamed(me.def, kit.thrust);
        const bool fresh = me.phase == Phase::Idle;
        const bool still = foe.phase == Phase::Broken || foe.phase == Phase::Stagger || foe.phase == Phase::Recovery;
        const bool reads = foe.id == s.bossId && foe.reading.window > 0 && !(still && time > light.startup + 2) && habits_.varies && s.read >= habits_.learnsReads;
        if (reads && s.world.SameKeys(s.player) >= 2) {
            const MoveDef& other = time > heavy.startup + 2 && time < 1000 && Affords(s, heavy.staminaCost) ? heavy : thrust;
            const std::string key = s.world.Find(s.player)->keys.key >= 0 ? me.def.moves[static_cast<std::size_t>(me.keys.key)].id : std::string();
            const MoveDef& use = key == other.id ? light : other;
            return Reaches(s, use, foe.position, foe.def.radius) ? Cut(to, use.id) : Goes(s, foe.position, 0.5f);
        }
        if (fresh && time > heavy.startup + 6 && time < 1000 && still && Affords(s, heavy.staminaCost)) return Reaches(s, heavy, foe.position, foe.def.radius) ? Cut(to, kit.heavy) : Goes(s, foe.position, 0.5f);
        return Reaches(s, light, foe.position, foe.def.radius) ? Cut(to, kit.light) : Goes(s, foe.position, 0.5f);
    }
    Command Goes(const Tower& s, Vec2 goal, float near) const {
        const Vec2 to = goal - s.Hero().position;
        if (Length(to) <= near) return Command{CommandKind::Move, (s.Lord().position - s.Hero().position) * 0.0005f, {}};
        return Run(Round(s, to));
    }
    static Vec2 Round(const Tower& s, Vec2 to) {
        Vec2 way = Normalized(to);
        for (const Post& post : s.posts) {
            const Vec2 off = post.at - s.Hero().position;
            const float along = Dot(off, way), aside = way.x * off.y - way.y * off.x;
            if (along > 0 && along < std::min(Length(to), 2.0f) + post.radius && std::fabs(aside) < post.radius + 0.5f) way = Normalized(way * 0.3f + (aside > 0 ? Vec2{way.y, -way.x} : Vec2{-way.y, way.x}));
        }
        return way;
    }
    // Behind which pillar, seen from there; `not_`: the one that has been used last.
    static int PillarFrom(const Tower& s, Vec2 from, int not_, Vec2& spot) {
        float least = 1000;
        int best = -1;
        for (std::size_t i = 0; i < s.posts.size(); ++i) {
            const Vec2 behind = s.posts[i].at + Normalized(s.posts[i].at - from) * (s.posts[i].radius + 0.45f);
            const float way = Length(behind - s.Hero().position) + (static_cast<int>(i) == not_ ? 100.0f : 0.0f);
            if (Length(behind) < kWall - 0.4f && way < least) { least = way; best = static_cast<int>(i); spot = behind; }
        }
        return best;
    }

    // An order of his: what he does until it has come to an end. False: whatever he would do otherwise.
    bool Volley(Tower& s, int soonest, Command& out) {
        const Fighter& me = s.Hero();
        const bool volley = Sees("genkei_order_volley"), charge = Sees("genkei_order_charge"), shield = Sees("genkei_order_shield");
        if (!volley && !charge && !shield) return false;
        Command4 how = habits_.orders;
        if (static_cast<int>(s.orders.size()) <= habits_.learnsOrders) how = Command4::Steps;
        const std::vector<Hazard> lanes = s.Lanes();
        const int fires = lanes.empty() ? 1000 : lanes[0].def.warn - lanes[0].age;
        if (how == Command4::Orders && !gave_) {
            const OrderKind mine = volley ? OrderKind::Shield : charge ? OrderKind::Volley : OrderKind::Charge;
            const Baton* baton = s.world.Orders();
            if (baton && s.world.WhyNot(s.player, mine) == OrderBar::None) {
                if (soonest > 28 && (me.phase == Phase::Idle || me.phase == Phase::Guard)) {
                    s.world.Submit(s.player, orders::Orders(mine, Normalized((volley && !lanes.empty() ? lanes[0].def.from : s.Lord().position) - me.position)));
                    gave_ = true;
                    out = Command{CommandKind::Move, (s.Lord().position - me.position) * 0.0005f, {}};
                    return true;
                }
                return false;
            }
            how = Command4::Slowly;                                                             // he has none left, or the last one is still under way
        }
        if (gave_) return false;
        const bool pillars = how == Command4::Pillars || (how == Command4::Slowly && volley);
        if (pillars) {
            const Vec2 from = lanes.empty() ? s.Lord().position : lanes[0].def.from;
            Vec2 spot;
            if (pillar_ < 0) pillar_ = PillarFrom(s, from, how == Command4::Slowly ? lastPillar_ : -1, spot);
            if (pillar_ < 0) return false;
            lastPillar_ = pillar_;
            const Post& post = s.posts[static_cast<std::size_t>(pillar_)];
            spot = post.at + Normalized(post.at - from) * (post.radius + 0.45f);
            if (soonest <= 20) return false;                                                    // somebody has come round it
            if (Length(spot - me.position) < 0.25f) { out = Run({}); return fires > -20 || how == Command4::Pillars; }
            out = Run(Length(spot - me.position) < 0.8f ? Normalized(spot - me.position) * 0.6f : Round(s, spot - me.position));
            return true;
        }
        if (volley && how == Command4::Steps && fires <= 6 + shakes_ && fires > -20) {                 // out of the lanes, at the last moment
            shakes_ = habits_.eyes.shaky > 0 ? static_cast<int>(rng_.Below(static_cast<std::uint32_t>(2 * habits_.eyes.shaky + 1))) - habits_.eyes.shaky : 0;
            const Vec2 along = lanes.empty() ? Vec2{1, 0} : Normalized(lanes[0].def.to - lanes[0].def.from);
            if (me.phase == Phase::Idle && Affords(s, me.def.dodgeCost)) { out = Dodge(Dot(Side(along), me.position) > 0 ? Side(along) * -1.0f : Side(along)); return true; }
        }
        return false;
    }

    Command Offend(Tower& s, int soonest) {
        const Fighter& me = s.Hero();
        const Fighter& lord = s.Lord();
        const MoveDef &light = MoveNamed(me.def, Kit(Rank::Hatamoto).light), &heavy = MoveNamed(me.def, Kit(Rank::Hatamoto).heavy);
        const FieldState* pole = s.Pole();
        const Vec2 to = lord.position - me.position;
        const float distance = Length(to);
        const int cut = light.startup + light.active + light.cancelFrom + 8;                 // a cut, and the guard up again
        const bool time = soonest > cut;
        const bool front = Dot(lord.facing, to) < -0.7f * distance;
        const bool braced = lord.phase == Phase::Brace, knows = habits_.stance != Stance::Strikes && s.returned >= habits_.learnsStance;
        const bool shielded = lord.phase == Phase::Guard && Dot(lord.facing, to) < 0.0f;
        const int open = OpenFor(s, lord);
        const bool busy = me.phase != Phase::Idle;                                           // his own last cut still has to come back
        const float near = 1.2f + 0.08f * static_cast<float>(open) + light.range;

        if (s.state == "genkei_asks" && Sees("genkei_asks")) return Command{CommandKind::Move, to * 0.0005f, {}};      // he listens
        if (habits_.banner && s.world.BannerOf(s.player) == nullptr && me.plant.wait == 0 && me.phase == Phase::Idle) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return {}; }
        if (time && open > light.startup + (busy ? 16 : 3) && distance < near) if (row_ < habits_.hits || open > cut + 20) return Strike(s, lord, open);

        // Those who stand by him, when they are nearer: they go first, while nothing of his is open.
        const Fighter* man = nullptr;
        for (const FighterId id : s.attendants) if (const Fighter& f = *s.world.Find(id); InFight(f) && Length(f.position - me.position) < (man ? Length(man->position - me.position) : 3.2f)) man = &f;
        if (man && time) {
            const MoveDef* his = MoveOf(*man);
            const bool behind = his && his->keepsGuard && man->phase != Phase::Recovery && !man->action.open;       // his bundle: only what is heavy
            if (!behind) return Strike(s, *man, OpenFor(s, *man));
            if (habits_.orders == Command4::Slowly || (habits_.orders == Command4::Orders && !gave_)) return Reaches(s, heavy, man->position, man->def.radius) ? (Affords(s, heavy.staminaCost) ? Cut(man->position - me.position, heavy.id) : Run({})) : Goes(s, man->position, 0.5f);
        }
        if (habits_.hides) { Vec2 spot; if (PillarFrom(s, lord.position, -1, spot) >= 0) return Goes(s, spot, 0.2f); }

        if (s.Part() == 0) {
            if (braced && knows) {
                if (habits_.stance == Stance::Flanks) {
                    if (time && Dot(lord.facing, to) > -0.4f * distance && Reaches(s, light, lord.position, lord.def.radius)) return Cut(to, light.id);
                    const Vec2 out = me.position - lord.position, side = Side(Normalized(out)) * (Cross(lord.facing, out) >= 0 ? 1.0f : -1.0f);
                    return Run(Round(s, side + Normalized(to) * (distance - 1.5f)));
                }
                if (habits_.stance == Stance::Waits) return distance < 2.0f ? Run(Normalized(to) * -1.0f) : Goes(s, lord.position, 2.3f);
            }
            if (habits_.stance == Stance::Lures) { Vec2 spot; if (PillarFrom(s, lord.position, -1, spot) >= 0) return Goes(s, spot, 0.2f); }
        }
        if (pole) {
            const Circle circle = s.plantings <= habits_.learnsPole ? Circle::Stays : habits_.circle;
            const Prop* it = s.world.FindProp(pole->prop);
            if (circle == Circle::Cuts && time && it) return Reaches(s, light, it->position, it->def.radius) ? Cut(it->position - me.position, light.id) : Goes(s, pole->at, 0.5f);
            if (circle == Circle::Plants && s.world.BannerOf(s.player) == nullptr) {
                if (Length(me.position - pole->at) > pole->circle - 1.0f) return Goes(s, pole->at, 0.5f);
                if (me.plant.wait == 0 && time && me.phase == Phase::Idle) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return {}; }
                if (me.plant.wait != 0 && time && it) return Reaches(s, light, it->position, it->def.radius) ? Cut(it->position - me.position, light.id) : Goes(s, pole->at, 0.5f);     // it cannot be planted yet
            }
            if (circle == Circle::Stays && habits_.spares && Length(me.position - pole->at) > pole->circle - 0.8f) return Goes(s, pole->at, 0.5f);
            if (circle == Circle::Leaves && Length(lord.position - pole->at) <= pole->circle) {
                const Vec2 out = me.position - pole->at;
                if (Length(out) >= pole->circle + 1.2f) return Command{CommandKind::Move, to * 0.0005f, {}};
                return Run(Round(s, Normalized(out) + (Length(me.position) > kWall - 1.5f ? Side(Normalized(out)) * 1.5f : Vec2{})));
            }
        }
        // Whatever else: near him, and a cut whenever nothing is coming and he does not hold anything before him.
        const bool bars = (braced && front && knows) || shielded;
        if (!habits_.patient && time && Reaches(s, light, lord.position, lord.def.radius) && !Attacking(lord) && !bars && row_ < habits_.hits) return Strike(s, lord, 0);
        if (Attacking(lord) && Noticed(lord) && distance < 3.4f) return Command{CommandKind::Move, to * 0.0005f, {}};
        return Goes(s, lord.position, habits_.patient ? 2.9f : 2.3f);
    }
    static float Cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

    Habits habits_;
    Rng rng_;
    Tick now_ = 0;
    std::vector<Look> looks_;
    int row_ = 0, runs_ = 0, shakes_ = 0;
    std::string sign_, before_;
    Tick signAt_ = 0;
    std::size_t ordersSeen_ = 0;
    bool gave_ = false;
    int pillar_ = -1, lastPillar_ = -1;
    int given_ = 0, part_ = -1;                                                         // the orders that he has given, and the part in which he gave the last one
    std::size_t blindly_ = 0;
};

// ---- Whole fights ------------------------------------------------------------------------------------------------------------------------------------------------

inline FighterDef Hero(float health = 140.0f) { FighterDef hero = HeroIn(Five().content, "ch5", Rank::Taisho); hero.maxHealth = health; return hero; }

// The boons that somebody has when he comes to him: he walks through the whole chapter and takes one of what he is offered each time, as in BotsHigaki.h.
struct Kitted { RunState run; FighterDef hero; };
inline Kitted Prepared(std::uint64_t seed) {
    Kitted out;
    Profile profile = Taisho();
    Rng dice(seed * 6151 + 11);
    const RunContent& content = Five().content;
    RunDirector director(content, profile);
    director.SetBaseHealth(140);
    CHECK(director.Begin("ch5", dice.Next()).ok);
    const auto start = director.StartOffers();
    if (!start.empty()) CHECK(director.TakeStart(start[dice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
    for (int depth = 1; depth <= content.chapters.at(4).roomsBeforeBoss + 1; ++depth) {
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
    float lost = 0, seconds = 0, won = 0, left = 0;             // health; of all of them; of those that were won; what he had left, of those that were not
    int returned = 0, stuck = 0, read = 0, braced = 0, plantings = 0, cut = 0, called = 0, beaten = 0, slow = 0, orders = 0, flanked = 0, answered = 0, breaks = 0, bodiesMost = 0;
    float widest = 0;
    std::array<int, kParts> diedIn{};
    std::array<float, kParts> partSeconds{}, partLost{};        // of the fights that were won; of all of them
    std::set<std::string> heard;
    std::map<std::string, float> hurt, dealt, when;
    std::map<std::string, int> killers;
    float Rate() const { return fights ? static_cast<float>(wins) / static_cast<float>(fights) : 0.0f; }
    float Lost() const { return fights ? lost / static_cast<float>(fights) : 0.0f; }
    float Won() const { return wins ? won / static_cast<float>(wins) : 0.0f; }
    void Add(const Tally& o) {
        fights += o.fights; wins += o.wins; deaths += o.deaths; endless += o.endless; lost += o.lost; seconds += o.seconds; won += o.won; left += o.left;
        returned += o.returned; stuck += o.stuck; read += o.read; braced += o.braced; plantings += o.plantings; cut += o.cut; called += o.called; beaten += o.beaten; slow += o.slow; orders += o.orders; flanked += o.flanked;
        answered += o.answered; breaks += o.breaks; bodiesMost = std::max(bodiesMost, o.bodiesMost); widest += o.widest;
        for (std::size_t i = 0; i < kParts; ++i) { diedIn[i] += o.diedIn[i]; partSeconds[i] += o.partSeconds[i]; partLost[i] += o.partLost[i]; }
        heard.insert(o.heard.begin(), o.heard.end());
        for (const auto& [k, v] : o.hurt) hurt[k] += v;
        for (const auto& [k, v] : o.dealt) dealt[k] += v;
        for (const auto& [k, v] : o.when) when[k] += v;
        for (const auto& [k, v] : o.killers) killers[k] += v;
    }
};

// part -1: the whole fight; otherwise from the health at which this part begins to the health at which the next one does.
struct Trial { int part = -1; bool boons = true; float limit = 420; const BossDef* def = nullptr; std::vector<std::string> extra = {}; int ordersLeft = 3; float health = 0; };          // health: so much instead of his own, to see what a fight costs
template <class Make>
Tally Fight(const Make& make, int from, int to, const Trial& trial = {}) {
    Tally t;
    const BossDef& def = trial.def ? *trial.def : Def();
    for (int seed = from; seed <= to; ++seed) {
        Kitted kit;
        if (trial.boons) kit = Prepared(static_cast<std::uint64_t>(seed)); else { kit.hero = Hero(); kit.run.health = 140; }
        for (const std::string& id : trial.extra) if (std::find(kit.run.boons.begin(), kit.run.boons.end(), id) == kit.run.boons.end()) kit.run.boons.push_back(id);
        if (trial.health > 0) kit.hero.maxHealth = kit.run.health = trial.health;
        Tower s(static_cast<std::uint64_t>(seed), kit.hero, def, true, trial.ordersLeft);
        BoonEffects effects(Five().content, kit.run);
        effects.EnterRoom(s.world, s.player);
        const float full = def.fighter.maxHealth, before = s.Hero().health;
        float until = 0;
        if (trial.part >= 0) {
            const std::size_t part = static_cast<std::size_t>(trial.part);
            s.Set(trial.part);
            if (part + 1 < def.phases.size()) until = full * def.phases[part + 1].healthBelow;
        }
        auto bot = make(static_cast<std::uint64_t>(seed));
        int tick = 0;
        const int most = static_cast<int>(trial.limit * 60);
        std::array<float, kParts> spent{}, bled{};
        while (tick < most && s.Left() * full > until && s.Hero().phase != Phase::Dead) {
            const std::size_t part = static_cast<std::size_t>(s.Part());
            const float health = s.Hero().health;
            s.Step(bot(s));
            ++tick;
            spent[part] += 1.0f / 60.0f;
            bled[part] += std::max(health - s.Hero().health, 0.0f);
        }
        const bool won = s.Left() * full <= until && s.Hero().phase != Phase::Dead;
        ++t.fights; t.wins += won; t.deaths += s.Hero().phase == Phase::Dead; t.endless += tick >= most;
        t.lost += std::max(before - s.Hero().health, 0.0f); t.seconds += static_cast<float>(tick) / 60.0f;
        if (won) { t.won += static_cast<float>(tick) / 60.0f; for (std::size_t i = 0; i < kParts; ++i) t.partSeconds[i] += spent[i]; } else t.left += s.Left();
        for (std::size_t i = 0; i < kParts; ++i) t.partLost[i] += bled[i];
        if (s.Hero().phase == Phase::Dead) {
            ++t.diedIn[static_cast<std::size_t>(s.Part())];
            std::string by;
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.outcome == HitOutcome::Killed) by = e.moveId;
            ++t.killers[std::to_string(s.Part() + 1) + " " + by];
        }
        t.returned += s.returned; t.stuck += s.stuck; t.read += s.read; t.braced += s.braced; t.plantings += s.plantings; t.cut += s.cut; t.called += s.called; t.beaten += s.beaten; t.slow += s.slow; t.orders += static_cast<int>(s.orders.size());
        t.flanked += s.flanked; t.answered += s.answered; t.breaks += s.breaks; t.bodiesMost = std::max(t.bodiesMost, s.bodiesMost); t.widest += s.widest;
        t.heard.insert(s.heard.begin(), s.heard.end());
        for (const auto& [what, sum] : s.hurt) t.hurt[what] += sum;
        for (const auto& [what, sum] : s.dealt) t.dealt[what] += sum;
        for (const auto& [what, sum] : s.when) t.when[what] += sum;
    }
    return t;
}
inline void Show(const std::string& what, const Tally& t) {
    const auto each = [&](float sum) { return static_cast<double>(sum / static_cast<float>(std::max(t.fights, 1))); };
    const auto count = [&](int sum) { return each(static_cast<float>(sum)); };
    std::string lost, spent, died;
    for (std::size_t i = 0; i < kParts; ++i) {
        char text[64];
        std::snprintf(text, sizeof text, "%s%.0f", i ? "+" : "", each(t.partLost[i])); lost += text;
        std::snprintf(text, sizeof text, "%s%.0f", i ? "+" : "", static_cast<double>(t.partSeconds[i] / static_cast<float>(std::max(t.wins, 1)))); spent += text;
        std::snprintf(text, sizeof text, "%s%d", i ? "/" : "", t.diedIn[i]); died += text;
    }
    std::printf("  %-34s %4d/%d %5.1f%%  lost %5.1f (%s)  won in %5.1f s (%s)  left %3.0f%%  died in %s%s\n      returned %.1f stuck %.1f braced %.1f read %.1f | planted %.1f cut %.1f to %.1f m, called %.1f | orders %.1f beaten %.1f slow %.1f flank %.1f | answered %.1f break %.1f bodies %d\n",
        what.c_str(), t.wins, t.fights, static_cast<double>(t.Rate() * 100), each(t.lost), lost.c_str(), static_cast<double>(t.Won()), spent.c_str(), static_cast<double>(t.left * 100 / static_cast<float>(std::max(t.fights - t.wins, 1))), died.c_str(),
        t.endless ? ("  endless " + std::to_string(t.endless)).c_str() : "", count(t.returned), count(t.stuck), count(t.braced), count(t.read), count(t.plantings), count(t.cut), each(t.widest), count(t.called), count(t.orders), count(t.beaten), count(t.slow), count(t.flanked), count(t.answered), count(t.breaks), t.bodiesMost);
}
inline void ShowWhy(const Tally& t) {
    for (const auto* list : {&t.hurt, &t.dealt, &t.when}) {
        std::printf("      %s", list == &t.hurt ? "he loses " : list == &t.dealt ? "he deals " : "while    ");
        for (const auto& [what, sum] : *list) if (sum >= static_cast<float>(t.fights)) std::printf(" %s %.1f", what.c_str(), static_cast<double>(sum / static_cast<float>(t.fights)));
        std::printf("\n");
    }
    if (!t.killers.empty()) { std::printf("      killed by"); for (const auto& [what, n] : t.killers) std::printf("  %s x%d", what.c_str(), n); std::printf("\n"); }
}

// ---- The people of DESIGN.md 4.5 -------------------------------------------------------------------------------------------------------------------------------

inline Habits FiveAnswers() { Habits h; h.name = "FiveAnswers"; return h; }
inline Habits Reacts(Habits h) { h.eyes = kHuman; return h; }
inline Habits Sees(Habits h) { h.eyes = kFirstMeeting; return h; }
// No banner, no order, no parry: none of what is new in a part.
inline Habits SlowAnswers() { Habits h; h.name = "SlowAnswers"; h.answer = With::Guard; h.stance = Stance::Flanks; h.patient = true; h.circle = Circle::Leaves; h.orders = Command4::Slowly; return h; }
inline Habits Lures() { Habits h = SlowAnswers(); h.name = "SlowAnswers, lures"; h.stance = Stance::Lures; return h; }
inline Habits PlantsOwn() { Habits h; h.name = "meets it with his own"; h.circle = Circle::Plants; return h; }
inline Habits IgnoresBanner() { Habits h; h.name = "ignores the black banner"; h.circle = Circle::Stays; h.spares = true; return h; }
inline Habits ByAccident() { Habits h; h.name = "cuts the pole by accident only"; h.circle = Circle::Stays; return h; }
inline Habits AlwaysPillar() { Habits h; h.name = "a pillar for every order"; h.orders = Command4::Pillars; return h; }
inline Habits Hides() { Habits h; h.name = "hides behind the pillars"; h.hides = true; h.stance = Stance::Lures; h.circle = Circle::Stays; h.orders = Command4::Pillars; h.patient = true; return h; }
// Everything right but one thing, and in its place what somebody would do who has found out that it works as well.
inline Habits Knowing(const char* name) { Habits h = FiveAnswers(); h.name = name; return h; }
inline Habits CutsBacks() { Habits h = Knowing("cuts his back for every order"); h.orders = Command4::Steps; h.behind = true; return h; }
inline Habits GoesThrough() { Habits h = Knowing("dodges through him for every order"); h.orders = Command4::Steps; h.through = true; return h; }
inline Habits AlwaysSame(OrderKind kind) { Habits h = Knowing(kind == OrderKind::Volley ? "always the volley" : kind == OrderKind::Charge ? "always the charge" : "always the shields"); h.orders = Command4::Steps; h.same = kind; return h; }
inline Habits Guesses() { Habits h = Knowing("any order for any of his"); h.orders = Command4::Steps; h.guesses = true; return h; }
inline Habits GivesNone() { Habits h = Knowing("no order at all"); h.orders = Command4::Slowly; return h; }
inline Habits Mashes5(bool heavy) { Habits h = Knowing(heavy ? "mashes the heavy key in part five" : "mashes in part five"); h.mash5 = heavy ? Kit(Rank::Hatamoto).heavy : Kit(Rank::Hatamoto).light; return h; }
inline Habits ParriesAll() { Habits h = Knowing("parries all four"); h.sees5 = false; return h; }
inline Habits MenBeforePole() { Habits h = IgnoresBanner(); h.name = "his men first, never the pole"; h.menFirst = h.through = true; return h; }
// Four of the five at once: into his spear, three with one key, his back for every order, one key in the fifth. Only his banner he cuts down.
inline Habits IgnoresFour(bool guards) { Habits h = CutsBacks(); h.name = guards ? "ignores four of five, guards" : "ignores four of five"; h.learnsStance = h.learnsReads = 9999; h.mash5 = Kit(Rank::Hatamoto).light; if (guards) h.answer = With::Guard; return h; }
inline Habits NoMechanic() { Habits h; h.name = "no mechanic"; h.eyes = kHuman; h.answer = With::Dodge; h.stance = Stance::Waits; h.braces = false; h.patient = true; h.circle = Circle::Stays; h.orders = Command4::Steps; return h; }
inline Habits FirstTime() {
    Habits h;
    h.name = "first meeting"; h.eyes = kFirstMeeting; h.locked = true; h.hits = 4; h.learnsStance = 3; h.learnsReads = 3; h.learnsPole = 2; h.learnsOrders = 3; h.learnsRun = 1;
    return h;
}
// The first meeting of somebody who does not keep his orders for the fourth part.
inline Habits Spends(OrderKind one, OrderKind two, OrderKind three) { Habits h = FirstTime(); h.name = "first meeting, orders spent early"; h.early = {one, two, three}; return h; }
// Somebody of middling skill who meets him for the so-manieth time in this save: as in BotsHigaki.h he takes one lesson from each meeting, and overlooks a fifth less than before. A guess, like the one there.
// He never learns to strike only three times at an opening: nothing here pays anybody back for the fourth.
inline Habits Meeting(int number) {
    Habits h = FirstTime();
    const int lessons = number - 1;
    h.eyes = {"20-30 ticks", 20, 30, 0.14f, 6};
    for (int i = 0; i < lessons; ++i) h.eyes.overlooks *= 0.8f;
    if (lessons >= 1) { h.learnsStance = 1; h.learnsPole = 1; }
    if (lessons >= 2) { h.learnsReads = 1; h.learnsOrders = 1; h.learnsRun = 0; }
    if (lessons >= 3) { h.learnsStance = 0; h.learnsPole = 0; h.locked = false; }
    if (lessons >= 4) { h.learnsReads = 0; h.learnsOrders = 0; }
    return h;
}
inline auto As(const Habits& habits) { return [habits](std::uint64_t seed) { return General(habits, seed); }; }

// Those who know one thing. Each strikes at every opening as well, or he could not win at all.
inline bool Opening(const Tower& s, Command& out) {
    const Fighter* open = Nearest(s, [](const Fighter& f) { return InFight(f) && Open(f); });
    if (!open || Length(open->position - s.Hero().position) > 3.4f) return false;
    out = Assault(s, *open, Kit(Rank::Hatamoto).light);
    return true;
}
inline const Fighter* NearestFoe(const Tower& s) { return Nearest(s, [](const Fighter& f) { return InFight(f); }); }
inline Vec2 ToNearest(const Tower& s) { const Fighter* foe = NearestFoe(s); return foe ? foe->position - s.Hero().position : Vec2{1, 0}; }
inline Command OnlyDodge(Tower& s) { Command c; return Opening(s, c) ? c : Dodge(Side(ToNearest(s))); }
inline Command OnlyGuard(Tower& s) { Command c; return Opening(s, c) ? c : Guard(DefenceAim(s.world, s.player, ToNearest(s), false)); }
inline Command OnlyBack(Tower& s) { Command c; return Opening(s, c) ? c : Run(Normalized(ToNearest(s)) * -1.0f); }
inline Command OnlyMash(Tower& s) { const Fighter* foe = NearestFoe(s); return foe ? Assault(s, *foe, Kit(Rank::Hatamoto).light) : Command{}; }
inline Command OnlyHeavy(Tower& s) { const Fighter* foe = NearestFoe(s); return foe ? Assault(s, *foe, Kit(Rank::Hatamoto).heavy) : Command{}; }
inline Command OnlyThrust(Tower& s) { const Fighter* foe = NearestFoe(s); return foe ? Assault(s, *foe, Kit(Rank::Hatamoto).thrust) : Command{}; }
inline Command OnlyBrace(Tower& s) { Command c; return Opening(s, c) ? c : Command{CommandKind::Brace, DefenceAim(s.world, s.player, ToNearest(s), true), {}}; }
inline Command OnlyParry(Tower& s) {
    if (Command c; Opening(s, c)) return c;
    const Fighter& me = s.Hero();
    if (me.phase == Phase::Guard && me.phaseTick >= me.parryTicks - 1) return Lower();
    return Guard(DefenceAim(s.world, s.player, ToNearest(s), false));
}
// "Plants his own banner as soon as they meet, and stands there": beside the pole, his guard up, and he strikes at whatever is open.
inline Command OnlyPlants(Tower& s) {
    if (Command c; Opening(s, c)) return c;
    const Prop* pole = s.world.BannerOf(s.player);
    if (!pole && s.Hero().plant.wait == 0 && s.Hero().phase == Phase::Idle && s.Hero().def.canPlant) { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); return {}; }
    if (pole && Length(pole->position - s.Hero().position) > 1.4f) return s.Hero().phase == Phase::Guard ? Lower() : Run(Normalized(pole->position - s.Hero().position));
    return Guard(DefenceAim(s.world, s.player, ToNearest(s), false));
}
// The same with a start of their own for every seed: they decide nothing by chance, and all fights would be the same one.
inline auto Later(Command (*bot)(Tower&)) { return [bot](std::uint64_t seed) { return [bot, waits = static_cast<int>(seed * 7 % 61)](Tower& s) mutable { return waits-- > 0 ? Command{} : bot(s); }; }; }

}  // namespace genkei
