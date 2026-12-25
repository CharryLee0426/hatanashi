#pragma once
// The platform on which Gensai fights, as DESIGN.md 4.1 has it, and the programs that fight him there. The room of the engine is laid out from
// the same numbers. The programs prove that his rules work and that they can be answered; they say nothing about how the fight feels.
#include "Bots.h"
#include "Shipped2.h"
#include <array>
#include <map>

namespace gensai {
using namespace room;

// ---- The platform. North, where the guns are, is +x; east is +y ---------------------------------------------------------------------

constexpr float kRing = 12.0f;                                  // the fight is in a circle 24 metres wide
struct Stand { Vec2 at; float radius; int hits; };
inline const std::vector<Stand> kStands{
    {{3.5f, -4.3f}, 0.9f, 6}, {{3.5f, 4.3f}, 0.9f, 6}, {{4, 8.5f}, 0.9f, 6}, {{-6, 4}, 0.9f, 6},        // bundles of bamboo
    {{-5, 0}, 1.1f, 0}, {{-6.5f, -4.2f}, 1.1f, 0}, {{-3, 8.5f}, 1.1f, 0},                               // stacks of limestone
    {{-2.5f, -8.8f}, 1.8f, 0}};                                                                        // the ruined kiln
inline constexpr Vec2 kHeroStart{-9.5f, 0}, kGensaiStart{3, 0};
inline const std::vector<Vec2> kSpawns{{8.5f, -7}, {8.5f, 7}, {0, -11}, {0, 11}, {-8, -7.5f}, {-8, 7.5f}};

inline std::vector<PointDef> PlatformPoints() {
    struct Row { float y, half; };
    std::vector<PointDef> points;
    int order = 0;
    for (const Row& lane : {Row{-9, 3}, Row{-4, 2}, Row{0, 2}, Row{4, 2}, Row{9, 3}}) {                 // the outer two reach to the edge of the ring
        points.push_back({"lane", order++, {13, lane.y}, {-1, 0}, lane.half});
        points.push_back({"lane", order++, {-13, lane.y}, {-1, 0}, lane.half});
    }
    for (int i = 0; i < 3; ++i) points.push_back({"rack", i, {10.5f, 4.0f * static_cast<float>(i) - 4.0f}, {-1, 0}, 0.9f});
    return points;
}

inline const BossDef& Def() {
    static const BossDef def = [] { BossDef d; for (const JsonValue& json : List("bosses/chapter2.json", "bosses")) Good(LoadBoss(json, d)); return d; }();
    return def;
}
inline float Number(const char* name) { const float value = Tuned(Def().tuning, name, -1.0f); CHECK(value >= 0.0f); return value; }

struct Platform : Sim {
    std::set<std::string> heard;                                // every state he has shown
    std::vector<std::string> path;                              // the same in order, without repetitions
    std::map<std::string, float> hurt, dealt, caught;           // health lost by the player, and by Gensai, by what did it; and by what Gensai was at just then
    int runners = 0, pots = 0, late = 0, misfires = 0, shots = 0, volleys = 0, racksBroken = 0;
    std::function<void(const Platform&)> watch;                 // called after the brains have decided and before the step, if set

    explicit Platform(std::uint64_t seed, const FighterDef& hero, Vec2 at = kHeroStart, Vec2 his = kGensaiStart, bool map = true) : Sim(seed, 2, hero, at) {
        edge = kRing;
        bossDef = Def();
        bossId = world.Add(bossDef.fighter, Team::Enemy, his, {-1, 0});
        if (!map) return;
        world.SetPoints(PlatformPoints());
        for (const Stand& stand : kStands) { PropDef p; p.at = stand.at; p.radius = stand.radius; p.hits = stand.hits; p.tag = stand.hits ? "bamboo" : "stone"; world.AddProp(p); }
    }
    const Fighter& Boss() const { return *world.Find(bossId); }

    void Step(const Command& hero) {
        heroBefore = Hero().position;
        world.Submit(player, hero);
        for (Actor& a : enemies) world.Submit(a.id, ThinkEnemy(a.def, a.memory, world, a.id, player, tokens, rng));
        const std::size_t before = world.Props().size();
        static const char* const kNames[] = {"idle", "startup", "active", "recovery", "dodge", "guard", "brace", "stagger", "broken", "dead", "held", "down"};
        const std::string at = std::to_string(boss.bossPhase + 1) + " " + std::string(kNames[static_cast<int>(Boss().phase)]) + (MoveOf(Boss()) ? " " + MoveOf(Boss())->id : "");
        world.Submit(bossId, ThinkBoss(bossDef, boss, world, bossId, player, rng));
        for (std::size_t i = before; i < world.Props().size(); ++i) pots += world.Props()[i].def.kind == PropKind::Pot;
        if (boss.mechanicState != lastState) {
            heard.insert(boss.mechanicState);
            path.push_back(boss.mechanicState);
            misfires += Is("gensai_misfire"); shots += Is("gensai_fire"); volleys += Is("gensai_volley");
            if (Is("gensai_runner")) {
                ++runners;
                Vec2 far = kSpawns[0];
                for (const Vec2 at : kSpawns) if (Length(at - Hero().position) > Length(far - Hero().position)) far = at;
                for (int i = 0; i < bossDef.summon.count; ++i) AddEnemy(bossDef.summon.enemyId, far);
            }
            lastState = boss.mechanicState;
        }
        if (watch) watch(*this);
        posts.clear();
        for (const Prop& p : world.Props()) if (p.def.kind == PropKind::Cover || p.def.kind == PropKind::Rack) posts.push_back({p.position, p.def.radius});
        world.Step(true);
        for (const CombatEvent& e : world.Events()) {
            late += e.moveId == "gensai_late";
            if (e.target == player && e.damage > 0) hurt[e.moveId] += e.damage;
            if (e.target == bossId && e.damage > 0) { dealt[e.moveId] += e.damage; caught[at] += e.damage; }
        }
        for (const WorldEvent& e : world.WorldEvents()) racksBroken += e.kind == WorldEventKind::PropBroken && e.id == "rack";
        Collide();
        if (Boss().phase == Phase::Dead) world.FallTogether(Team::Enemy);
    }

    // Whether a body there would be struck by a lane that is lit or is being fired, and in how many ticks at the soonest; -1 = no.
    int Fire(Vec2 at, float radius = 0.35f) const {
        int soonest = -1;
        for (const Hazard& h : world.Hazards()) {
            if (h.age >= h.def.warn + h.def.active || !Endangers(world, h.def, at, radius)) continue;
            const int in = std::max(h.def.warn - h.age, 0) + 1;
            if (soonest < 0 || in < soonest) soonest = in;
        }
        return soonest;
    }
    // The beat of a row that has been silenced: above 0 the ticks until it falls, from 0 down the ticks since it fell, as long as he looks up at the
    // platform; 10000 = no row is silent.
    int EmptyBeat() const {
        for (const GunRow& row : GunRows(bossDef, boss, world)) {
            if (!row.silent) continue;
            const int in = static_cast<int>(row.lights - world.Now()), since = in - static_cast<int>(boss.beat.every);
            const bool fell = row.lights - boss.beat.every >= boss.beat.from;           // not before the first round
            return fell && -since < static_cast<int>(Number("empty_ticks")) ? since : in;
        }
        return 10000;
    }
    int NextVolley() const {                                    // ticks until the guns fire again, as far as anybody can count
        int least = 10000;
        for (const GunRow& row : GunRows(bossDef, boss, world)) if (!row.silent) least = std::min(least, static_cast<int>(row.fires - world.Now()) + 1);
        return least;
    }
};

// ---- What a program knows and what it does -----------------------------------------------------------------------------------------

struct Eyes { const char* name; Tick fastest, slowest; float overlooks; };      // ticks from a visible change to his answer; share of the blows that he never sees coming
inline constexpr Eyes kSharp{"at once", 0, 0, 0.0f}, kHuman{"15-25 ticks", 15, 25, 0.0f}, kFirstMeeting{"15-25 ticks, misses 1 in 7", 15, 25, 0.14f};

// What can be heard and seen of a row of gunners: the matches are lit, the lines go thick, the shot, and the three calls. No number, and nothing of
// what the rules know. He measures from one to the next with the feeling for time of a person, keeps what he has learnt, and counts on from the last
// of them that he has noticed. That one he answers only after his reaction time, but when it was he knows to a few ticks: that is how one keeps a beat.
enum Cue : int { kCueLit, kCueThick, kCueShot, kCueCall1, kCueCall2, kCueCall3, kCues };
class Ear {
public:
    Ear() = default;
    Ear(const Eyes& eyes, std::uint64_t seed, float slack = 0.08f) : eyes_(eyes), rng_(seed), slack_(slack) {}
    void Hear(int row, int cue, Tick now) {
        Heard& h = rows_[static_cast<std::size_t>(row)];
        const float when = static_cast<float>(now) + 3.0f * rng_.Unit();
        const std::size_t before = static_cast<std::size_t>((cue + kCues - 1) % kCues);
        if (h.last == static_cast<int>(before)) { sums_[before] += (when - h.when) * Felt(); ++times_[before]; }
        h.old = h.last; h.oldWhen = h.when; h.oldFelt = h.felt;
        h.last = cue; h.when = when; h.felt = Felt();
        h.known = now + eyes_.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(eyes_.slowest - eyes_.fastest + 1)));
    }
    void Forget() { rows_ = {}; }                                                       // another room, another round; what he has learnt stays
    float Gap(int cue) const { return times_[static_cast<std::size_t>(cue)] ? sums_[static_cast<std::size_t>(cue)] / static_cast<float>(times_[static_cast<std::size_t>(cue)]) : -1.0f; }
    bool Learnt() const { for (int cue = 0; cue < kCues; ++cue) if (Gap(cue) < 0) return false; return true; }
    // Ticks until this row comes to `cue` again, as he counts; at least 1. 10000 when he has nothing to count from.
    int Until(int row, int cue, Tick now) const {
        const Heard& h = rows_[static_cast<std::size_t>(row)];
        const bool fresh = now >= h.known;
        const int last = fresh ? h.last : h.old;
        if (last < 0 || !Learnt()) return 10000;
        float sum = 0;
        for (int i = last; i != cue || i == last; i = (i + 1) % kCues) { sum += Gap(i); if ((i + 1) % kCues == cue) break; }
        const float left = (fresh ? h.when : h.oldWhen) + sum * (fresh ? h.felt : h.oldFelt) - static_cast<float>(now);
        return std::max(1, static_cast<int>(left));
    }
    int Last(int row, Tick now) const { const Heard& h = rows_[static_cast<std::size_t>(row)]; return now >= h.known ? h.last : h.old; }

private:
    struct Heard { int last = -1, old = -1; float when = 0, oldWhen = 0, felt = 1, oldFelt = 1; Tick known = 0; };
    float Felt() { return 1.0f + slack_ * (2.0f * rng_.Unit() - 1.0f); }                 // nobody feels a second as long as it is
    Eyes eyes_ = kSharp;
    Rng rng_{1};
    float slack_ = 0.0f;
    std::array<Heard, 3> rows_;
    std::array<float, kCues> sums_{};
    std::array<int, kCues> times_{};
};

struct Habits {
    const char* name = "";
    Eyes eyes = kSharp;
    bool leaves = true;                                         // walks out of a lane that is lit; otherwise he stays by Gensai and dodges
    bool guards = false;                                        // ... or guards, when the volley comes
    bool parts = true;                                          // ... and away from Gensai, who then has to come after him
    bool counts = true;                                         // counts the three calls and is on his way when the lanes are lit
    bool ambush = true;                                         // ... or has a heavy blow ready that lands while his arm is up
    bool beats = false;                                         // strikes whenever there is time to, also at the raised ramrod; otherwise only at openings
    bool tires = false;                                         // ... but after one to three blows in vain he waits for one or two seconds and watches
    bool racks = true, white = true;                            // smashes a rack; strikes when the match burns white
    int learnsWhite = 0;                                        // ... only after so many shots of the big gun
    bool eager = false;                                         // ... and until then, or for ever without `white`, he strikes at him while he loads as at any other time
    bool flees = false;                                         // when the big gun is loaded, he is off at once, further than its fire reaches
    bool locked = false;                                        // keeps his eyes on Gensai and misses what comes from behind
    bool byEar = false;                                         // knows when the guns fire only from what he hears and sees, with the Ear that he is given
};

class Soldier {
public:
    Soldier(const Habits& habits, std::uint64_t seed) : habits_(habits), rng_(seed) {}
    Soldier(const Habits& habits, std::uint64_t seed, const Ear& ear) : habits_(habits), rng_(seed), ear_(ear) { habits_.byEar = true; ear_.Forget(); }

    Command operator()(Platform& s) {
        const Tick now = s.world.Now();
        const Fighter& me = s.Hero();
        Watch(s, now);
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Run({});

        const Fighter* threat = nullptr;
        int soonest = 1000;
        for (const Fighter& f : s.world.Fighters()) if (Knows(s, f, now)) if (const int eta = Arrives(s, f); eta >= 0 && eta < soonest) { threat = &f; soonest = eta; }
        if (threat) if (Command c; Defend(s, *threat, soonest, c)) return c;
        if (Command c; LeaveFire(s, now, c)) return c;
        if (me.phase == Phase::Guard || me.phase == Phase::Brace) return Lower();
        return Offend(s, now, threat, soonest);
    }

private:
    struct Look { int swing = 0; Phase phase = Phase::Idle; Tick from = 0, delay = 0; bool overlooked = false; int early = 0; };
    Tick Delay() { return habits_.eyes.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(habits_.eyes.slowest - habits_.eyes.fastest + 1))); }

    void Watch(const Platform& s, Tick now) {
        looks_.resize(s.world.Fighters().size());
        for (const Fighter& f : s.world.Fighters()) {
            Look& look = looks_[static_cast<std::size_t>(f.id)];
            const Phase phase = f.phase == Phase::Active ? Phase::Startup : f.phase;
            if (phase == look.phase && f.action.swing == look.swing) continue;
            const Tick delay = Delay();
            const bool overlooks = rng_.Unit() < habits_.eyes.overlooks;
            look = {f.action.swing, phase, now, delay, overlooks, habits_.eyes.slowest > 0 ? static_cast<int>(rng_.Below(5)) : 0};
        }
        for (const Hazard& h : s.world.Hazards()) if (!ground_.count(h.id)) ground_[h.id] = now + Delay();
        for (const CombatEvent& e : s.world.Events()) {
            if (e.attacker != s.player || e.target != s.bossId) continue;
            vain_ = e.outcome == HitOutcome::Blocked ? vain_ + 1 : 0;
            if (habits_.tires && vain_ > 0 && vain_ >= 3 - static_cast<int>(rng_.Below(3))) { vain_ = 0; waits_ = now + 60 + static_cast<Tick>(rng_.Below(60)); }
        }
        if (s.boss.mechanicState != state_) { state_ = s.boss.mechanicState; stateKnown_ = now + Delay(); }
        if (habits_.byEar) Listen(s, now);
    }
    static int RowOf(const Hazard& h) { return h.def.lane && std::string_view(h.def.cause).substr(0, 11) == "gensai_row_" ? h.def.cause[11] - '1' : -1; }
    void Listen(const Platform& s, Tick now) {
        const std::vector<GunRow> rows = GunRows(s.bossDef, s.boss, s.world);
        calls_.resize(3, 0);
        for (std::size_t row = 0; row < rows.size() && row < 3; ++row) {
            for (const Hazard& h : s.world.Hazards()) {
                if (RowOf(h) != static_cast<int>(row)) continue;
                const Tick left = h.def.warn - h.age;
                if (left == 0) ear_.Hear(static_cast<int>(row), kCueShot, now);
                else if (left == static_cast<Tick>(Number("thick_ticks"))) ear_.Hear(static_cast<int>(row), kCueThick, now);
                else if (lit_.insert(h.id).second) ear_.Hear(static_cast<int>(row), kCueLit, now);
                break;                                                                  // the lanes of a row are lit together
            }
            for (const Hazard& h : s.world.Hazards()) if (RowOf(h) == static_cast<int>(row)) lit_.insert(h.id);
            if (rows[row].calls > calls_[row]) ear_.Hear(static_cast<int>(row), kCueCall1 + rows[row].calls - 1, now);
            calls_[row] = rows[row].calls;
        }
    }
    // The three things that others read off the clock of the rules: when a lane fires, when the next one does, and when the silent row comes.
    int Left(const Hazard& h, Tick now) const {
        const int row = habits_.byEar ? RowOf(h) : -1;
        if (row < 0) return std::max(h.def.warn - h.age, 0) + 1;
        return ear_.Last(row, now) == kCueShot ? 1 : ear_.Until(row, kCueShot, now);
    }
    int Fire(const Platform& s, Vec2 at, float radius = 0.35f) const {
        if (!habits_.byEar) return s.Fire(at, radius);
        int soonest = -1;
        for (const Hazard& h : s.world.Hazards()) {
            if (h.age >= h.def.warn + h.def.active || !Endangers(s.world, h.def, at, radius)) continue;
            if (const int in = Left(h, s.world.Now()); soonest < 0 || in < soonest) soonest = in;
        }
        return soonest;
    }
    int NextVolley(const Platform& s) const {
        if (!habits_.byEar) return s.NextVolley();
        int least = 10000;
        const std::vector<GunRow> rows = GunRows(s.bossDef, s.boss, s.world);
        for (std::size_t row = 0; row < rows.size() && row < 3; ++row) if (!rows[row].silent) least = std::min(least, ear_.Until(static_cast<int>(row), kCueShot, s.world.Now()));
        return least;
    }
    int EmptyBeat(const Platform& s) const {
        if (!habits_.byEar) return s.EmptyBeat();
        const std::vector<GunRow> rows = GunRows(s.bossDef, s.boss, s.world);
        for (std::size_t row = 0; row < rows.size() && row < 3; ++row) {
            if (!rows[row].silent) continue;                                            // he sees which rack lies there
            if (s.Boss().phase == Phase::Idle && s.EmptyBeat() <= 0 && Noticed(s.Boss(), s.world.Now())) return s.EmptyBeat();      // and that Gensai looks round
            const int last = ear_.Last(static_cast<int>(row), s.world.Now());
            return last >= kCueCall1 ? ear_.Until(static_cast<int>(row), kCueLit, s.world.Now()) : 9999;
        }
        return 10000;
    }
    const Look& LookAt(const Fighter& f) const { return looks_[static_cast<std::size_t>(f.id)]; }
    bool Noticed(const Fighter& f, Tick now) const { return now - LookAt(f).from >= LookAt(f).delay; }
    bool Knows(const Platform& s, const Fighter& f, Tick now) const {
        if (f.team != Team::Enemy || !Attacking(f) || LookAt(f).overlooked || !Noticed(f, now)) return false;
        return !habits_.locked || f.id == s.bossId || Dot(f.position - s.Hero().position, s.Boss().position - s.Hero().position) > 0;
    }
    bool KnowsGround(const Hazard& h, Tick now) const { const auto at = ground_.find(h.id); return at != ground_.end() && now >= at->second; }
    bool Affords(const Platform& s, float cost) const { return s.Hero().stamina >= cost; }

    // As Eta, also for what flies and for the big gun, whose cone grows wider than a line.
    static int Arrives(const Platform& s, const Fighter& f) {
        const MoveDef* m = MoveOf(f);
        const Vec2 to = s.Hero().position - f.position;
        const float along = Dot(to, f.facing), aside = std::fabs(Dot(to, Side(f.facing)));
        const int starts = f.phase == Phase::Startup ? f.action.startup - f.phaseTick : 1;
        if (m->projectileSpeed > 0) return along < 0 || aside > 0.7f || f.phase != Phase::Startup ? -1 : starts + static_cast<int>(along / m->projectileSpeed * 60.0f);
        if (m->telegraph == Telegraph::Heavy) return along < 0 || Length(to) > m->range + 0.35f || aside > along * 0.27f + 0.5f ? -1 : starts;
        return Eta(s, f);
    }

    // Which way to dodge: not into fire, and not into something solid. `wish` when it is as good as any.
    Vec2 Clear(const Platform& s, Vec2 wish) const {
        Vec2 best = wish;
        float least = 1e9f;
        const Vec2 dirs[] = {{1, 0}, {0.7071f, 0.7071f}, {0, 1}, {-0.7071f, 0.7071f}, {-1, 0}, {-0.7071f, -0.7071f}, {0, -1}, {0.7071f, -0.7071f}};
        for (int i = -1; i < 8; ++i) {
            const Vec2 way = i < 0 ? Normalized(wish) : dirs[i], lands = s.Hero().position + way * s.Hero().def.dodgeDistance;
            const int fire = Fire(s, lands);
            float cost = 1.0f - Dot(way, Normalized(wish));
            if (fire >= 0) cost += fire < 26 ? 4.0f : 1.0f;
            if (Length(lands) > s.edge - 0.35f) cost += 1.0f;
            for (const Post& post : s.posts) if (Length(lands - post.at) < post.radius + 0.35f) cost += 1.0f;
            if (cost < least - 0.001f) { least = cost; best = way; }
        }
        return best;
    }

    bool Defend(const Platform& s, const Fighter& threat, int eta, Command& out) const {
        const Fighter& me = s.Hero();
        const MoveDef& move = *MoveOf(threat);
        const Telegraph kind = move.telegraph;
        const Vec2 from = me.position - threat.position, side = AwayFromLine(s, threat);
        const int early = LookAt(threat).early;
        if (kind == Telegraph::Charge && me.stamina > 0) { out = me.phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, DefenceAim(s.world, me.id, from * -1.0f, true), {}}; return eta <= 24; }
        if (kind == Telegraph::Heavy) {                                                 // the big gun: out of its cone, once it no longer follows
            if (WantsWhite(s)) return false;
            if (eta > threat.action.startup - threat.action.tracking + 2) return false;
            if (eta <= 6 + early && Affords(s, me.def.dodgeCost)) out = Dodge(Clear(s, side)); else out = Walk(s, me.position + side * 2.0f);
            return true;
        }
        if (!Affords(s, me.def.dodgeCost)) {
            if (kind == Telegraph::Unparryable) { out = Walk(s, me.position + Normalized(from) * 2.0f); return true; }
            out = Guard(DefenceAim(s.world, me.id, from * -1.0f, false)); return eta <= 14;
        }
        if (eta > 5 + early) return false;
        out = Dodge(Clear(s, kind == Telegraph::Projectile || kind == Telegraph::Charge ? side : side * 0.5f - Normalized(from) * 0.87f));
        return true;
    }

    // Round what stands in the way.
    Command Walk(const Platform& s, Vec2 goal) const {
        const Fighter& me = s.Hero();
        Vec2 way = Normalized(goal - me.position);
        const float far = Length(goal - me.position);
        for (const Post& post : s.posts) {
            const Vec2 to = post.at - me.position;
            const float along = Dot(to, way), aside = Dot(to, Side(way));
            if (along <= 0 || along > std::min(far, 2.0f) + post.radius || std::fabs(aside) >= post.radius + 0.5f) continue;
            way = Normalized(way * 0.3f + Side(way) * (aside > 0 ? -1.0f : 1.0f));
        }
        return Run(way);
    }

    // The nearest place that no lit lane and no circle reaches; of two as near the one nearer to Gensai, so that the fight goes on.
    bool Shelter(const Platform& s, Vec2 from, Vec2& spot, float* metres = nullptr) const {
        float least = 1e9f;
        for (int ring = 0; ring <= 9; ++ring) for (int i = 0; i < (ring ? 16 : 1); ++i) {
            static const std::vector<Vec2> dirs = [] { std::vector<Vec2> d; for (int k = 0; k < 16; ++k) d.push_back({static_cast<float>(std::cos(k * 0.392699081)), static_cast<float>(std::sin(k * 0.392699081))}); return d; }();
            const float reach = 0.75f * static_cast<float>(ring);
            const Vec2 at = from + dirs[static_cast<std::size_t>(i)] * reach;
            const float apart = Length(at - s.Boss().position);
            const float cost = reach + (habits_.parts && s.boss.bossPhase < 2 ? 2.0f * std::max(0.0f, 4.6f - apart) : 0.25f * std::fabs(apart - 2.0f));
            if (cost >= least || Length(at) > s.edge - 0.35f) continue;
            if (std::any_of(s.posts.begin(), s.posts.end(), [&](const Post& post) { return Length(at - post.at) < post.radius + 0.36f; })) continue;
            if (Fire(s, at, 0.5f) >= 0) continue;
            least = cost; spot = at;
            if (metres) *metres = reach;
        }
        return least < 1e8f;
    }

    // Lanes and circles that he has noticed and that would strike him where he stands.
    bool LeaveFire(Platform& s, Tick now, Command& out) {
        const Fighter& me = s.Hero();
        int in = 1000;
        bool lane = false;
        for (const Hazard& h : s.world.Hazards()) {
            if (h.age >= h.def.warn + h.def.active || !KnowsGround(h, now) || !Endangers(s.world, h.def, me.position, me.def.radius + 0.1f)) continue;
            const int left = Left(h, now);
            if (left < in) { in = left; lane = h.def.lane; }
        }
        if (in == 1000) return false;
        if (lane && !habits_.leaves) {                                                  // he stays: takes it on his guard, or dodges
            if (habits_.guards) { out = Guard(DefenceAim(s.world, me.id, {1, 0}, false)); return in <= 10; }
            if (in > 4 || !Affords(s, me.def.dodgeCost)) return false;
            out = Dodge(Clear(s, Normalized(s.Boss().position - me.position)));
            return true;
        }
        Vec2 spot;
        float metres = 0;
        if (!Shelter(s, me.position, spot, &metres)) return false;
        const float walk = metres / me.def.moveSpeed * 60.0f;
        // As long as there is time he may finish what he is at; how much he leaves himself is a matter of nerve.
        if (walk + 40.0f < static_cast<float>(in) && OpenFor(s, now) > 16) return false;
        if (walk > static_cast<float>(in) && in <= 12 && Affords(s, me.def.dodgeCost)) { out = Dodge(Clear(s, spot - me.position)); return true; }
        out = Walk(s, spot);
        return true;
    }

    bool WantsWhite(const Platform& s) const { return habits_.white && s.shots >= habits_.learnsWhite; }
    // Ticks for which Gensai stays defenceless, as far as one can see.
    int OpenFor(const Platform& s, Tick now) const {
        const Fighter& g = s.Boss();
        if (!Noticed(g, now)) return 0;
        if (g.phase == Phase::Broken) return g.brokenTicks - g.phaseTick;
        if (g.phase == Phase::Stagger) return g.staggerTicks - g.phaseTick;
        if (g.phase == Phase::Recovery && MoveOf(g) && MoveOf(g)->next.empty()) return MoveOf(g)->recovery - g.phaseTick;
        if (const int beat = EmptyBeat(s); g.phase == Phase::Idle && beat <= 0) return static_cast<int>(Number("empty_ticks")) + beat;      // he looks up at the platform
        return 0;
    }

    Command Strike(const Platform& s, const Fighter& foe, int open) const {
        const Fighter& me = s.Hero();
        const KitDef& kit = Kit(Rank::Ashigaru);
        const Vec2 to = foe.position - me.position;
        const MoveDef &heavy = MoveNamed(me.def, kit.heavy), &thrust = MoveNamed(me.def, kit.thrust);
        const auto reach = [&](const MoveDef& m) { return Length(to) <= m.range + foe.def.radius - 0.1f; };
        if (open > heavy.startup + 12 && Affords(s, heavy.staminaCost)) return reach(heavy) ? Cut(to, kit.heavy) : Walk(s, foe.position);
        if (Length(to) > 2.6f && open > thrust.startup + 4 && Affords(s, thrust.staminaCost) && Length(to) <= thrust.range + 0.6f) return Cut(to, kit.thrust);
        return reach(MoveNamed(me.def, kit.light)) ? Cut(to, kit.light) : Walk(s, foe.position);
    }

    Command Offend(Platform& s, Tick now, const Fighter* threat, int soonest) {
        const Fighter& me = s.Hero(), &g = s.Boss();
        const Vec2 to = g.position - me.position;
        const float distance = Length(to);
        const int open = OpenFor(s, now);

        // The big gun: stand by him while he loads, and strike so that the blow falls when the match is white.
        if (g.phase == Phase::Startup && MoveOf(g)->telegraph == Telegraph::Heavy && !LookAt(g).overlooked && Noticed(g, now)) {
            if (!WantsWhite(s) && habits_.eager) return threat && soonest < 22 ? Run({}) : Strike(s, g, 0);
            if (!WantsWhite(s) && habits_.flees) return distance < 7.8f ? Walk(s, me.position - Normalized(to) * 2.0f) : Run({});
            if (!WantsWhite(s)) return distance > 3.2f ? Walk(s, g.position) : Run({});     // near him, and out of the cone in time: Defend
            const MoveDef& heavy = MoveNamed(me.def, Kit(Rank::Ashigaru).heavy);
            const float scale = static_cast<float>(g.action.startup) / static_cast<float>(MoveOf(g)->startup);
            const int white = static_cast<int>(Number("white_from") * scale), ends = static_cast<int>(Number("white_to") * scale), lands = g.phaseTick + heavy.startup + 2;
            if (distance > heavy.range + 0.1f) return Walk(s, g.position);
            const bool sees = habits_.eyes.slowest == 0 ? lands > white : s.Is("gensai_white") && now >= stateKnown_;
            if (sees && lands < ends && Affords(s, heavy.staminaCost)) return Cut(to, heavy.id);
            return Run({});
        }
        const bool pressed = threat && soonest < 22;                                    // no time left to swing
        // Somebody else who is near and open, or in the way.
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team == Team::Player || f.id == s.bossId || f.phase == Phase::Dead || pressed) continue;
            const float near = Length(f.position - me.position);
            if ((Open(f) && near < 3.6f && Noticed(f, now)) || near < 2.0f) return Strike(s, f, f.phase == Phase::Broken ? f.brokenTicks - f.phaseTick : 0);
        }
        // One rack is enough: with the second the first would be mended.
        if (habits_.racks && s.boss.bossPhase == 1 && open < 40) {
            const Vec2* nearest = nullptr;
            int standing = 0;
            static const std::vector<PointDef> points = PlatformPoints();
            for (const PointDef& p : points) {
                if (p.id != "rack" || std::none_of(s.world.Props().begin(), s.world.Props().end(), [&](const Prop& prop) { return prop.def.kind == PropKind::Rack && Length(prop.position - p.at) < 0.5f; })) continue;
                ++standing;
                if (!nearest || Length(p.at - me.position) < Length(*nearest - me.position)) nearest = &p.at;
            }
            if (standing == 3 && !pressed) {
                const Vec2 there = *nearest - me.position;
                const KitDef& kit = Kit(Rank::Ashigaru);
                if (Length(there) > 3.2f) return Walk(s, *nearest);
                return Affords(s, 24) ? Cut(there, kit.heavy) : Cut(there, kit.light);
            }
        }
        if (pressed) return Run(Normalized(me.position - threat->position) * 0.3f);

        // Not after him into a lane that is lit or being fired.
        const Vec2 meet = distance > 2.7f ? g.position - Normalized(to) * 2.6f : me.position;
        const int there = Fire(s, meet);
        if (habits_.leaves && there >= 0 && static_cast<float>(there) < (distance - 2.6f) / me.def.moveSpeed * 120.0f + 40.0f) return Run({});
        const int next = NextVolley(s) - (habits_.byEar && ear_.Learnt() ? static_cast<int>(ear_.Gap(kCueLit) + ear_.Gap(kCueThick)) : static_cast<int>(Number("ignite_ticks")));       // ticks until lanes are lit
        if (habits_.ambush && s.boss.bossPhase < 2 && EmptyBeat(s) == 10000) {            // with a silent row there is a better moment, see below
            const MoveDef& heavy = MoveNamed(me.def, Kit(Rank::Ashigaru).heavy);
            const bool near = distance <= heavy.range + g.def.radius - 0.1f;
            if (open <= 0 && next > 0 && next < 60) return !near ? Walk(s, g.position) : distance < 2.1f ? Run(Normalized(to) * -1.0f) : next <= heavy.startup - 4 && Affords(s, heavy.staminaCost + 22) ? Cut(to, heavy.id) : Run({});
        }
        if (open > 6) return Strike(s, g, open);
        if (const int beat = EmptyBeat(s); habits_.ambush && beat > 0 && beat < 60) {      // nobody fires on this one: he is there with his spear when it comes
            const MoveDef& heavy = MoveNamed(me.def, Kit(Rank::Ashigaru).heavy);
            if (distance > heavy.range + g.def.radius - 0.1f) return Walk(s, g.position);
            return beat <= heavy.startup - 2 && Affords(s, heavy.staminaCost) ? Cut(to, heavy.id) : Run({});
        }
        if (habits_.beats && now >= waits_) return Strike(s, g, 0);
        // He waits where he can answer: near enough to run in, or away from him so that he comes.
        if (habits_.counts && next > 0 && next < 40) return Run({});
        const float keep = s.boss.bossPhase < 2 && habits_.parts ? 2.9f : 2.4f;
        return distance > keep + 0.2f && !(habits_.parts && Coming(s)) ? Walk(s, g.position) : distance < keep - 0.4f ? Run(Normalized(to) * -0.6f) : Run({});
    }
    static bool Coming(const Platform& s) { return Dot(s.Boss().desiredVelocity, s.Hero().position - s.Boss().position) > 0.5f; }

    Habits habits_;
    Rng rng_;
    std::vector<Look> looks_;
    std::map<HazardId, Tick> ground_;                           // when he notices it
    std::string state_;
    Tick stateKnown_ = 0, waits_ = 0;
    int vain_ = 0;
    Ear ear_;
    std::set<HazardId> lit_;
    std::vector<int> calls_;
};

// ---- Whole fights ---------------------------------------------------------------------------------------------------------------------

// The boons that somebody has when he comes to Gensai: he walks through the whole chapter and takes one of what he is offered each time.
struct Kitted { RunState run; FighterDef hero; };
inline Kitted Prepared(std::uint64_t seed) {
    Kitted out;
    Profile profile = Ashigaru();
    Rng dice(seed * 6151 + 11);
    RunDirector director(Both(), profile);
    director.SetBaseHealth(110);
    CHECK(director.Begin("ch2", dice.Next()).ok);
    const auto start = director.StartOffers();
    if (!start.empty()) CHECK(director.TakeStart(start[dice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
    for (int depth = 1; depth <= 12; ++depth) {
        const auto doors = director.Doors();
        const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
        CHECK(director.Enter(door.roomId).ok);
        if (door.kind == RoomKind::Boss) break;
        (void)director.FightWon(true);
        std::vector<BoonDef> offers = director.Offers();
        std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
        if (!offers.empty()) CHECK(director.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id).ok);
    }
    out.hero = director.ApplyBoons(HeroOf(Rank::Ashigaru, 110));
    out.run = profile.run;
    out.run.health = out.hero.maxHealth;
    return out;
}

struct Tally {
    int fights = 0, wins = 0, deaths = 0, endless = 0;
    float lost = 0, seconds = 0, won = 0, left = 0;             // per fight: health lost, length; `won`: length of the fights he won; `left`: health of Gensai in those he lost, as a share
    int late = 0, misfires = 0, shots = 0, runners = 0, pots = 0, racks = 0;
    std::set<std::string> heard;
    std::map<std::string, float> hurt, dealt, caught;           // health lost and taken, by what did it, and by what Gensai was at
    float Rate() const { return fights ? static_cast<float>(wins) / static_cast<float>(fights) : 0.0f; }
};

// phase -1: the whole fight; otherwise from the health at which this phase begins to the health at which the next one does.
template <class Make>
Tally Fight(const Make& make, int from, int to, int phase = -1, bool boons = true, float limit = 420) {
    Tally t;
    for (int seed = from; seed <= to; ++seed) {
        Kitted kit;
        if (boons) kit = Prepared(static_cast<std::uint64_t>(seed)); else { kit.hero = HeroOf(Rank::Ashigaru, 110); kit.run.health = 110; }
        Platform s(static_cast<std::uint64_t>(seed), kit.hero);
        BoonEffects effects(Both(), kit.run);
        effects.EnterRoom(s.world, s.player);
        const std::vector<BossPhaseDef>& phases = Def().phases;
        const float full = Def().fighter.maxHealth, before = s.Hero().health;
        float until = 0;
        if (phase >= 0) {
            s.world.FindMutable(s.bossId)->health = full * phases[static_cast<std::size_t>(phase)].healthBelow;
            s.boss.bossPhase = phase;
            if (phase + 1 < static_cast<int>(phases.size())) until = full * phases[static_cast<std::size_t>(phase) + 1].healthBelow;
        }
        auto bot = make(static_cast<std::uint64_t>(seed));
        int tick = 0;
        while (tick < static_cast<int>(limit * 60) && s.Boss().health > until && s.Hero().phase != Phase::Dead) { s.Step(bot(s)); ++tick; }
        const bool won = s.Boss().health <= until && s.Hero().phase != Phase::Dead;
        ++t.fights; t.wins += won; t.deaths += s.Hero().phase == Phase::Dead; t.endless += tick >= static_cast<int>(limit * 60);
        t.lost += std::max(before - s.Hero().health, 0.0f); t.seconds += static_cast<float>(tick) / 60.0f;
        if (won) t.won += static_cast<float>(tick) / 60.0f; else t.left += s.Boss().health / full;
        t.late += s.late; t.misfires += s.misfires; t.shots += s.shots; t.runners += s.runners; t.pots += s.pots; t.racks += s.racksBroken;
        t.heard.insert(s.heard.begin(), s.heard.end());
        for (const auto& [what, sum] : s.hurt) t.hurt[what] += sum;
        for (const auto& [what, sum] : s.dealt) t.dealt[what] += sum;
        for (const auto& [what, sum] : s.caught) t.caught[what] += sum;
    }
    return t;
}
inline void Show(const std::string& what, const Tally& t) {
    const auto each = [&](float sum) { return static_cast<double>(sum / static_cast<float>(std::max(t.fights, 1))); };
    std::printf("  %-34s %4d/%d %5.1f%%  lost %5.1f  %5.1f s, won in %5.1f s  left %3.0f%%  late %.1f misfire %.1f shot %.1f runner %.1f pot %.1f rack %.1f%s\n", what.c_str(), t.wins, t.fights, static_cast<double>(t.Rate() * 100),
        each(t.lost), each(t.seconds), static_cast<double>(t.won / static_cast<float>(std::max(t.wins, 1))), static_cast<double>(t.left * 100 / static_cast<float>(std::max(t.fights - t.wins, 1))),
        each(static_cast<float>(t.late)), each(static_cast<float>(t.misfires)), each(static_cast<float>(t.shots)), each(static_cast<float>(t.runners)), each(static_cast<float>(t.pots)), each(static_cast<float>(t.racks)),
        t.endless ? ("  endless " + std::to_string(t.endless)).c_str() : "");
}

inline void ShowWhy(const Tally& t) {
    for (const auto* list : {&t.hurt, &t.caught}) {
        std::printf("      %s", list == &t.hurt ? "he loses " : list == &t.dealt ? "he deals " : "while    ");
        for (const auto& [what, sum] : *list) if (sum >= static_cast<float>(t.fights) * 3) std::printf(" %s %.1f", what.c_str(), static_cast<double>(sum / static_cast<float>(t.fights)));
        std::printf("\n");
    }
}

inline Habits CoverCount() { Habits h; h.name = "CoverCount"; return h; }
inline Habits Hugger(bool guards) { Habits h; h.name = guards ? "stays by him, guards" : "stays by him, dodges"; h.leaves = h.parts = h.counts = h.ambush = h.racks = false; h.guards = guards; h.beats = true; return h; }
inline Habits NoMechanic() { Habits h; h.name = "never touches the mechanic"; h.eyes = kHuman; h.counts = h.ambush = h.parts = h.racks = h.white = false; return h; }
inline Habits FirstTime() { Habits h; h.name = "first meeting"; h.eyes = kFirstMeeting; h.counts = h.ambush = false; h.parts = false; h.racks = false; h.learnsWhite = 1; h.locked = h.beats = true; h.tires = true; return h; }

inline Habits IgnoresWhite(Habits h) { h.name = "ignores the white"; h.white = false; return h; }      // the big gun is only something to get out of the way of
inline Habits FleesTheGun(Habits h) { h.name = "runs from the big gun"; h.white = false; h.flees = true; return h; }
inline Habits StrikesTooSoon(Habits h) { h.name = "strikes as soon as he loads it"; h.white = false; h.eager = true; return h; }

inline auto As(const Habits& habits) { return [habits](std::uint64_t seed) { return Soldier(habits, seed); }; }
inline auto One(Command (*bot)(Platform&)) { return [bot](std::uint64_t) { return bot; }; }

// Those who know one thing. Each strikes at every opening as well, or he could not win at all.
inline bool Opening(const Platform& s, Command& out) {
    const Fighter* open = Nearest(s, Open);
    if (!open || Length(open->position - s.Hero().position) > 3.4f) return false;
    out = Assault(s, *open, Kit(Rank::Ashigaru).light);
    return true;
}
inline Command OnlyDodge(Platform& s) { Command c; return Opening(s, c) ? c : Dodge(Side(s.Boss().position - s.Hero().position)); }
inline Command OnlyGuard(Platform& s) { Command c; return Opening(s, c) ? c : Guard(DefenceAim(s.world, s.player, s.Boss().position - s.Hero().position, false)); }
inline Command OnlyBack(Platform& s) { Command c; return Opening(s, c) ? c : Run(Normalized(s.Hero().position - s.Boss().position)); }
inline Command OnlyMash(Platform& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe, Kit(Rank::Ashigaru).light) : Command{}; }
inline Command OnlyHeavy(Platform& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe, Kit(Rank::Ashigaru).heavy) : Command{}; }
inline Command OnlyThrust(Platform& s) { const Fighter* foe = Nearest(s); return foe ? Assault(s, *foe, Kit(Rank::Ashigaru).thrust) : Command{}; }
inline Command OnlyBrace(Platform& s) {
    Command c;
    if (Opening(s, c)) return c;
    return {CommandKind::Brace, DefenceAim(s.world, s.player, s.Boss().position - s.Hero().position, true), {}};
}

// The same with a start of their own for every seed: they decide nothing by chance, and alone in one phase all fights would be the same one.
inline auto Later(Command (*bot)(Platform&)) { return [bot](std::uint64_t seed) { return [bot, waits = static_cast<int>(seed * 7 % 61)](Platform& s) mutable { return waits-- > 0 ? Command{} : bot(s); }; }; }

// Never strikes, and walks round a stone so that it is always between the two.
struct Circler {
    Stand stand;
    Command operator()(const Platform& s) const {
        const Vec2 at = s.Hero().position - stand.at, off = stand.at + Normalized(stand.at - s.Boss().position) * (stand.radius + 0.5f) - s.Hero().position;
        if (Length(off) <= 0.15f) return Run({});
        return Run(Length(off) > 1.0f ? Side(Normalized(at)) * (Dot(Side(at), off) > 0 ? 1.0f : -1.0f) + off * 0.3f : off);
    }
};

// Lives behind a stone and has quick eyes: jumps out from under every pot and out of the way of every blow, comes back, and strikes at whoever lies open
// beside him. `strikes` false: he does not even do that. One blow in `misses` he does not see coming; 0 = he sees them all.
class Hider {
public:
    Hider(const Stand& stand, bool strikes, std::uint64_t seed, int misses = 0) : lee_(stand.at - Vec2{stand.radius + 0.4f, 0}), strikes_(strikes), misses_(misses), rng_(seed) {}
    Command operator()(const Platform& s) {
        const Fighter& me = s.Hero(), &g = s.Boss();
        if (g.action.swing != swing_) { swing_ = g.action.swing; sees_ = misses_ == 0 || rng_.Below(static_cast<std::uint32_t>(misses_)) != 0; }
        if (me.phase == Phase::Dodge) return {};
        for (const Hazard& h : s.world.Hazards()) {
            if (h.def.lane || !Covers(h.def, me.position, 0.5f)) continue;
            const Vec2 out = Length(me.position - h.def.from) < 0.1f ? Vec2{-1, 0.2f} : me.position - h.def.from;
            const int left = h.def.warn - h.age;
            return left < 22 ? Dodge(out) : left < 50 ? Run(out) : Run({});
        }
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team != Team::Enemy || !Attacking(f) || (f.id == g.id && !sees_)) continue;
            const Telegraph kind = MoveOf(f)->telegraph;
            const Vec2 off = me.position - f.position;
            const float along = Dot(off, f.facing), aside = std::fabs(Dot(off, Side(f.facing)));
            const int starts = f.action.startup - f.phaseTick;
            const int eta = kind == Telegraph::Projectile ? (f.phase == Phase::Startup && along > 0 && aside < 0.7f ? starts + static_cast<int>(along) : -1)
                : kind == Telegraph::Heavy ? (f.phase == Phase::Startup && Length(off) < 10.4f && aside < along * 0.36f + 0.6f ? starts : -1) : Eta(s, f);
            if (eta >= 0 && eta <= 5) return Dodge(AwayFromLine(s, f));
        }
        const Vec2 to = g.position - me.position, home = lee_ - me.position;
        if (const int fire = s.Fire(me.position, 0.45f); fire > 0 && fire < 70) return Run(home);
        if (strikes_) {
            const bool gun = MoveOf(g) && MoveOf(g)->telegraph == Telegraph::Heavy && g.phase == Phase::Startup;
            const int open = g.phase == Phase::Broken ? g.brokenTicks - g.phaseTick : g.phase == Phase::Stagger ? g.staggerTicks - g.phaseTick
                : g.phase == Phase::Recovery && MoveOf(g) && MoveOf(g)->next.empty() ? MoveOf(g)->recovery - g.phaseTick : s.Is("gensai_white") ? 60 : 0;
            if (open > 6 && (gun || (Length(to) < 3.6f && s.Fire(g.position - Normalized(to) * 2.0f, 0.45f) < 0))) {
                const KitDef& kit = Kit(Rank::Ashigaru);
                const MoveDef& blow = MoveNamed(me.def, open > 40 && me.stamina > 25 ? kit.heavy : kit.light);
                return Length(to) <= blow.range + g.def.radius - 0.1f ? Cut(to, blow.id) : Run(to);
            }
            if (gun) return Length(to) > 2.4f ? Run(to) : Run({});
        }
        return Length(home) > 0.3f ? Run(home) : Run({});
    }

private:
    Vec2 lee_;
    bool strikes_, sees_ = true;
    int misses_, swing_ = -1;
    Rng rng_;
};

}  // namespace gensai
