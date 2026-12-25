// Gensai: his map, his beat, his bait, the racks, the runner, the fire pot, the big gun, and whole fights. DESIGN.md 4.1 and 4.5.
// The fights at the end prove that his rules can be answered and cannot be got round. They say nothing about how the fight feels.
// Shards: 50
#include "BotsGensai.h"
#include "Hash.h"
#include <numeric>
#include <queue>
using namespace gensai;

namespace {

// The build with the sanitizers looks for errors of memory in fewer fights and proves no rate; the other one does.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_GENSAI_SLOW 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define HATA_GENSAI_SLOW 1
#endif
#if defined(HATA_GENSAI_SLOW)
constexpr bool kSlowBuild = true;
#else
constexpr bool kSlowBuild = false;
#endif

// ---- Tools ----------------------------------------------------------------------------------------------------------------------------

const FighterDef& Lasting() { static const FighterDef hero = HeroOf(Rank::Ashigaru, 1e6f); return hero; }           // a hero who outlives any test
Platform Room(std::uint64_t seed = 1, Vec2 hero = kHeroStart, Vec2 his = kGensaiStart) { return Platform(seed, Lasting(), hero, his); }
float Early(int phase) { return Def().fighter.maxHealth * Def().phases[static_cast<std::size_t>(phase)].healthBelow * (phase ? 0.98f : 1.0f); }     // his health when a phase has just begun
void Phase(Platform& s, int phase) { s.world.FindMutable(s.bossId)->health = Early(phase); s.boss.bossPhase = phase; }
Tick Ticks(const char* name) { return static_cast<Tick>(Number(name)); }
// Runs until it holds after a step; false when that takes longer than `limit`.
template <class Until, class Hero> bool Reach(Platform& s, int limit, const Until& until, const Hero& hero) { for (int i = 0; i < limit; ++i) { s.Step(hero(s)); if (until()) return true; } return false; }
template <class Until> bool Reach(Platform& s, int limit, const Until& until) { return Reach(s, limit, until, [](const Platform&) { return Command{}; }); }
bool Lit(const Hazard& h) { return h.def.lane && h.age < h.def.warn; }
std::vector<const Hazard*> Lanes(const Platform& s) { std::vector<const Hazard*> out; for (const Hazard& h : s.world.Hazards()) if (h.def.lane && h.age < h.def.warn + h.def.active) out.push_back(&h); return out; }
const Hazard* Under(const Platform& s, Vec2 at) { for (const Hazard* h : Lanes(s)) if (Lit(*h) && Covers(h->def, at, 0)) return h; return nullptr; }
int NumberOf(const Hazard& h) { int i = 0; for (const PointDef& p : PlatformPoints()) { if (p.id == "lane" && p.order % 2 == 0 && Length(p.at - h.def.from) < 0.01f) i = p.order / 2; } return i; }
const Prop* Rack(const Platform& s, int row) { for (const Prop& p : s.world.Props()) if (p.def.kind == PropKind::Rack && Length(p.position - Vec2{10.5f, 4.0f * static_cast<float>(row) - 4.0f}) < 0.5f) return &p; return nullptr; }
// One heavy blow at a rack, from beside it.
void Smash(Platform& s, int row) {
    s.world.SetTransform(s.player, Rack(s, row)->position + Vec2{-2.2f, 0}, {1, 0});
    CHECK(Reach(s, 90, [&] { return !Rack(s, row); }, [&](const Platform&) { return Cut({1, 0}, Kit(Rank::Ashigaru).heavy); }));
}
int Heard(const Platform& s, const char* what) { return static_cast<int>(std::count(s.path.begin(), s.path.end(), what)); }
// Whether a cover stands in the line between the two; `stone`: one that nothing breaks.
bool Between(const Platform& s, Vec2 a, Vec2 b, bool stone) {
    const Vec2 way = Normalized(b - a);
    return std::any_of(s.world.Props().begin(), s.world.Props().end(), [&](const Prop& p) {
        const float along = Dot(p.position - a, way);
        return p.def.kind == PropKind::Cover && (!stone || p.def.hits == 0) && along > 0 && along < Length(b - a) && std::fabs(Dot(p.position - a, Side(way))) < p.def.radius;
    });
}
void Swing(Platform& s, const char* move) { s.world.Submit(s.bossId, {CommandKind::Attack, s.Hero().position - s.Boss().position, move}); }

// ---- The map: there is always somewhere to go --------------------------------------------------------------------------------------------

// Every set of lanes that a row may fire down.
std::vector<std::vector<int>> Sets(int lanes) {
    std::set<std::vector<int>> sets;
    Rng rng(5);
    for (int i = 0; i < 4000; ++i) sets.insert(VolleyLanes(lanes, rng));
    return {sets.begin(), sets.end()};
}

void Rules() {
    const std::vector<std::vector<int>> three = Sets(3), two = Sets(2);
    CHECK((three == std::vector<std::vector<int>>{{0, 2, 3}, {0, 2, 4}, {1, 2, 4}}) && two.size() == 8);
    for (const auto& sets : {three, two}) for (const std::vector<int>& set : sets) {
        const auto fired = [&](int lane) { return std::find(set.begin(), set.end(), lane) != set.end(); };
        for (const int lane : set) CHECK((lane > 0 && !fired(lane - 1)) || (lane < 4 && !fired(lane + 1)));
        CHECK(static_cast<int>(set.size()) <= 3);
    }
}

// For every set of lanes and every place in the ring: how far it is, round everything solid, to a place that this volley does not reach. With the
// bundles of bamboo standing, and with all of them smashed: then they are neither in the way nor any shelter.
void Map() {
    constexpr float kStep = 0.25f, kBody = 0.35f;
    constexpr int kHalf = 48, kSide = kHalf * 2 + 1;
    const FighterDef hero = HeroOf(Rank::Ashigaru);
    float worst = 0;
    int places = 0;
    for (const bool bamboo : {true, false}) {
        Platform s(1, hero, kHeroStart, kGensaiStart, false);
        s.world.SetPoints(PlatformPoints());
        for (const Stand& stand : kStands) if (bamboo || stand.hits == 0) { PropDef p; p.at = stand.at; p.radius = stand.radius; p.hits = stand.hits; s.world.AddProp(p); }
        const auto solid = [&](Vec2 at) {
            return Length(at) > kRing - kBody || std::any_of(kStands.begin(), kStands.end(), [&](const Stand& t) { return (bamboo || t.hits == 0) && Length(at - t.at) < t.radius + kBody; })
                || std::any_of(s.world.Points().begin(), s.world.Points().end(), [&](const PointDef& p) { return p.id == "rack" && Length(at - p.at) < p.radius + kBody; });
        };
        std::vector<char> open(kSide * kSide, 0);
        const auto at = [&](int cell) { return Vec2{static_cast<float>(cell / kSide - kHalf) * kStep, static_cast<float>(cell % kSide - kHalf) * kStep}; };
        for (int c = 0; c < kSide * kSide; ++c) open[static_cast<std::size_t>(c)] = !solid(at(c));
        for (const int lanes : {3, 2}) for (const std::vector<int>& set : Sets(lanes)) {
            // The shortest ways from all safe places at once, in 32 directions: at most one hundredth longer than the true ones.
            struct Stop { float metres; int cell; bool operator<(const Stop& o) const { return metres > o.metres || (metres == o.metres && cell > o.cell); } };
            std::vector<float> way(kSide * kSide, 1e9f);
            std::priority_queue<Stop> queue;
            const std::vector<PointDef> points = PlatformPoints();
            int safe = 0;
            for (int c = 0; c < kSide * kSide; ++c) {
                if (!open[static_cast<std::size_t>(c)]) continue;
                bool fire = false;
                for (const int lane : set) {
                    HazardDef h; h.lane = true; h.from = points[static_cast<std::size_t>(lane) * 2].at; h.to = points[static_cast<std::size_t>(lane) * 2 + 1].at; h.radius = points[static_cast<std::size_t>(lane) * 2].radius;
                    fire = fire || Endangers(s.world, h, at(c), kBody);
                }
                if (!fire) { way[static_cast<std::size_t>(c)] = 0; queue.push({0, c}); ++safe; }
            }
            CHECK(safe > 0);
            while (!queue.empty()) {
                const Stop next = queue.top(); queue.pop();
                if (next.metres > way[static_cast<std::size_t>(next.cell)]) continue;
                const int x = next.cell / kSide, y = next.cell % kSide;
                for (int dx = -4; dx <= 4; ++dx) for (int dy = -4; dy <= 4; ++dy) {
                    if ((dx == 0 && dy == 0) || std::gcd(dx, dy) != 1 || x + dx < 0 || y + dy < 0 || x + dx >= kSide || y + dy >= kSide) continue;
                    const int there = (x + dx) * kSide + y + dy;
                    if (!open[static_cast<std::size_t>(there)] || solid((at(next.cell) + at(there)) * 0.5f)) continue;
                    const float metres = next.metres + Length(at(there) - at(next.cell));
                    if (metres < way[static_cast<std::size_t>(there)]) { way[static_cast<std::size_t>(there)] = metres; queue.push({metres, there}); }
                }
            }
            for (int c = 0; c < kSide * kSide; ++c) if (open[static_cast<std::size_t>(c)]) { ++places; worst = std::max(worst, way[static_cast<std::size_t>(c)]); }
        }
    }
    const float walk = worst / hero.moveSpeed * 60.0f, dodge = static_cast<float>(hero.dodgeTicks) + std::max(0.0f, worst - hero.dodgeDistance) / hero.moveSpeed * 60.0f;
    std::printf("  from %d places: the farthest way out is %.2f m, %.0f ticks at a walk and %.0f with one dodge, of %.0f\n", places, static_cast<double>(worst), static_cast<double>(walk), static_cast<double>(dodge), static_cast<double>(Number("ignite_ticks")));
    CHECK(places > 20000);
    CHECK(walk <= Number("ignite_ticks"));                                                     // even at a walk, for whoever sees it at once
    CHECK(dodge <= Number("ignite_ticks") - 20);                                               // with one dodge also for whoever needs a third of a second
    // The lanes lie side by side and leave nothing of the ring out: a place that no volley ever reaches would be the end of the fight.
    for (int c = 0; c < 4000; ++c) {
        Rng rng(static_cast<std::uint64_t>(c) + 1);
        const Vec2 spot{rng.Unit() * 24 - 12, rng.Unit() * 24 - 12};
        if (Length(spot) > kRing) continue;
        int covered = 0;
        const std::vector<PointDef> points = PlatformPoints();
        for (std::size_t lane = 0; lane < 5; ++lane) covered += std::fabs(spot.y - points[lane * 2].at.y) <= points[lane * 2].radius && std::fabs(spot.x) <= 13;
        CHECK(covered >= 1);
    }
}

// ---- The beat ---------------------------------------------------------------------------------------------------------------------------

// What must hold on every step of every fight, whoever fights.
struct Watchman {
    int volleys = 0, mostLanes = 0, blades = 0, early = 0;
    void operator()(const Platform& s) {
        const std::vector<const Hazard*> lanes = Lanes(s);
        std::set<int> fired;
        std::set<std::string> rows;
        for (const Hazard* h : lanes) { fired.insert(NumberOf(*h)); rows.insert(h->def.cause); }
        CHECK(fired.size() <= 3 && fired.size() == lanes.size());                               // two lanes are safe at every moment ...
        CHECK(rows.size() <= 1);                                                                // ... and the next row waits until the one before has done
        CHECK(s.boss.bossPhase < 2 || std::none_of(lanes.begin(), lanes.end(), [](const Hazard* h) { return Lit(*h); }));
        mostLanes = std::max(mostLanes, static_cast<int>(fired.size()));
        bool fresh = false, mine = false;
        for (const Hazard* h : lanes) if (h->age == 0) { fresh = true; mine = mine || Covers(h->def, s.Boss().position, 0.01f); }
        if (fresh) { ++volleys; CHECK(mine); }                                                  // where he stands they fire
        // While a lane burns no blade is out, and he leaves his own only when the line is final. He may be pushed out of it by a body in his way.
        const Hazard* here = Under(s, s.Boss().position);
        const bool burns = std::any_of(lanes.begin(), lanes.end(), [](const Hazard* h) { return Lit(*h) && h->age > 0; });
        const MoveDef* move = MoveOf(s.Boss());
        const bool strikes = move && (s.Boss().phase == Phase::Startup || s.Boss().phase == Phase::Active) && Harmful(*move);
        if (burns && strikes && move->id != "move_gensai_push") ++blades;
        if (here && here->age > 0) {
            if (s.Boss().phase == Phase::Dodge && s.Boss().phaseTick == 0 && here->def.warn - here->age > here->def.thick) ++early;
        }
        int alive = 0;
        for (const Fighter& f : s.world.Fighters()) alive += f.team == Team::Enemy && f.id != s.bossId && f.phase != Phase::Dead;
        CHECK(alive <= 1);
        // The query says the same as the lanes on the ground.
        const std::vector<GunRow> guns = GunRows(s.bossDef, s.boss, s.world);
        CHECK(guns.size() == (s.boss.bossPhase == 0 ? 1u : s.boss.bossPhase == 1 ? 3u : 0u));
        for (const Hazard* h : lanes) {
            if (!Lit(*h) || guns.empty()) continue;
            const GunRow& row = guns[guns.size() == 1 ? 0 : static_cast<std::size_t>(h->def.cause.back() - '1')];
            if (row.silent) { CHECK(h->def.warn - h->age <= h->def.thick); continue; }         // smashed when the line was final already
            CHECK(row.lights == s.world.Now() - h->age && row.fires == row.lights + h->def.warn && row.calls == 0);
        }
    }
};

// Whole fights under the eyes of the watchman, with everybody who fights differently.
void Watched(int job) {
    const std::vector<Habits> all{CoverCount(), Hugger(false), Hugger(true), NoMechanic(), FirstTime()};
    int volleys = 0;
    for (int seed = job * 50 + 1; seed <= job * 50 + 50; ++seed) for (const Habits& habits : all) {
        const Kitted kit = Prepared(static_cast<std::uint64_t>(seed));
        Platform s(static_cast<std::uint64_t>(seed), kit.hero);
        Watchman watchman;
        s.watch = [&](const Platform& p) { watchman(p); };
        Soldier bot(habits, static_cast<std::uint64_t>(seed));
        for (int i = 0; i < 60 * 90 && s.Boss().phase != Phase::Dead && s.Hero().phase != Phase::Dead; ++i) s.Step(bot(s));
        CHECK(watchman.volleys > 0 && watchman.blades == 0 && watchman.early == 0);
        volleys += watchman.volleys;
    }
    std::printf("  %d volleys watched\n", volleys);
}

void Beat() {
    Platform s = Room(3, {-11, -3});
    s.boss.nextThink = 1 << 20;                                 // he only stands and jumps
    std::map<std::string, std::vector<Tick>> changes;
    std::string before;
    std::vector<int> calls;
    for (int i = 0; i < 1500; ++i) {
        s.Step({});
        if (s.boss.mechanicState != before) changes[before = s.boss.mechanicState].push_back(s.world.Now());
        const std::vector<GunRow> rows = GunRows(s.bossDef, s.boss, s.world);
        CHECK(rows.size() == 1);
        if (calls.empty() || calls.back() != rows[0].calls) calls.push_back(rows[0].calls);
    }
    const Tick round = Ticks("ignite_ticks") + Ticks("volley_ticks") + Ticks("smoke_ticks") + 3 * Ticks("count_ticks");
    CHECK(round == 330);
    CHECK(changes["gensai_ignite"].size() >= 4 && changes["gensai_ignite"][0] == Ticks("lead_ticks") + 1);
    for (std::size_t i = 0; i + 1 < changes["gensai_ignite"].size(); ++i) {
        const Tick lights = changes["gensai_ignite"][i];
        CHECK(changes["gensai_ignite"][i + 1] - lights == round);
        CHECK(changes["gensai_volley"][i] - lights == Ticks("ignite_ticks"));
        CHECK(changes["gensai_count"][i] - lights == Ticks("ignite_ticks") + Ticks("volley_ticks") + Ticks("smoke_ticks"));
    }
    CHECK(calls.size() > 8);
    for (std::size_t i = 0; i < calls.size(); ++i) CHECK(calls[i] == static_cast<int>(i % 4));   // none, one, two, three, and it goes off
    // Without lanes in the room there are no volleys, and the fight goes on without them.
    Platform bare(3, Lasting(), {-3, 0}, kGensaiStart, false);
    for (int i = 0; i < 1200; ++i) { bare.Step({}); CHECK(bare.world.Hazards().empty() && GunRows(bare.bossDef, bare.boss, bare.world).empty()); }
    CHECK(bare.Hero().health < 1e6f && bare.heard.count("gensai_ignite") == 0);
    Phase(bare, 1);
    for (int i = 0; i < 1200; ++i) { bare.Step({}); CHECK(bare.world.Hazards().empty()); }
    // And no other boss has rows.
    CHECK(GunRows(Data().gonzo, BrainMemory{}, s.world).empty());
}

// Three rows, each a third of the round behind the one before, each with a number of its own that eyes and ears can go by.
void Rows() {
    Platform s = Room(4, {-11, -3});
    Phase(s, 1);
    s.boss.nextThink = 1 << 20;
    std::vector<std::pair<Tick, std::string>> fires;
    for (int i = 0; i < 1500; ++i) {
        s.Step({});
        for (const Hazard& h : s.world.Hazards()) if (h.def.lane && h.age == h.def.warn + 1 && (fires.empty() || fires.back().first != s.world.Now())) fires.push_back({s.world.Now(), h.def.cause});
    }
    CHECK(fires.size() >= 10);
    const char* const names[] = {"gensai_row_1", "gensai_row_2", "gensai_row_3"};
    for (std::size_t i = 0; i < fires.size(); ++i) CHECK(fires[i].second == names[i % 3] && (i == 0 || fires[i].first - fires[i - 1].first == Ticks("row_gap")));
}

// ---- The bait ----------------------------------------------------------------------------------------------------------------------------

struct Taken { float health = 0, posture = 0; Tick stagger = 0; bool jumped = false, broken = false; int late = 0; };
// He is stopped for `ticks` when `left` ticks remain until the volley; left < 0 = nobody touches him.
Taken Stop(int left, Tick ticks, std::uint64_t seed, bool broken = false, bool sheltered = false) {
    Platform s = Room(seed, {-11, -3}, sheltered ? Vec2{-6.8f, 0} : kGensaiStart);
    FighterDef hero = Lasting();
    s.boss.nextThink = 1 << 20;
    CHECK(Reach(s, 400, [&] { return Under(s, s.Boss().position) != nullptr; }));
    const int warn = Under(s, s.Boss().position)->def.warn;
    Taken out;
    float health = 0, posture = 0;
    for (int i = 0; i < 200; ++i) {
        const Hazard* here = nullptr;
        for (const Hazard* h : Lanes(s)) if (Covers(h->def, s.Boss().position, 0)) here = h;
        const int remains = here ? warn - here->age : -1;
        if (sheltered && here) s.world.SetTransform(s.bossId, {-6.8f, 0}, {-1, 0});              // held in the shadow of the stack
        if (here && remains == left) {
            if (broken) s.world.Break(s.player, s.bossId, ticks, "test"); else s.world.Inflict(s.player, s.bossId, 0, 0, "test", ticks);
        }
        if (here && remains == 0) { health = s.Boss().health; posture = s.Boss().posture; }
        s.Step({});
        out.jumped = out.jumped || (s.Boss().phase == Phase::Dodge && i < 100);
        if (s.Boss().phase == Phase::Stagger && s.Boss().staggerTicks > ticks) out.stagger = s.Boss().staggerTicks;
        for (const CombatEvent& e : s.world.Events()) if (e.moveId == "gensai_late") { ++out.late; out.posture = s.Boss().posture - posture; }
        for (const CombatEvent& e : s.world.Events()) if (e.target == s.bossId && std::string_view(e.moveId).substr(0, 11) == "gensai_row_") { out.health += health - s.Boss().health; health = s.Boss().health; }
        out.broken = s.Boss().phase == Phase::Broken;
        if (here && remains < -40) break;
    }
    return out;
}

void Late() {
    const Tick thick = Ticks("thick_ticks");
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        const Taken free = Stop(-1, 0, seed);
        CHECK(free.jumped && free.health == 0 && free.late == 0);
        // Stopped while the line can still move: he takes the volley, and it costs him sixty posture and a second in all.
        for (const int left : {60, 40, 25, thick + 2}) {
            const Taken late = Stop(left, 20, seed);
            CHECK(!late.jumped && late.health == Number("lane_damage") && late.late == 1 && late.stagger == Ticks("late_ticks"));
            CHECK(std::fabs(late.posture - Number("late_posture")) < 1.0f);
        }
        // Stopped only when he is about to jump or has jumped: that is a blow like any other.
        for (const int left : {thick - 2, 6}) CHECK(Stop(left, 20, seed).late == 0);
        // Broken in his lane: he is open for longer than any stagger, and nothing shortens that.
        const Taken broken = Stop(40, 200, seed, true);
        CHECK(!broken.jumped && broken.health == Number("lane_damage") && broken.late == 0);
        // A stack of stone in front of him keeps the volley from him as it does from anybody.
        CHECK(Stop(40, 20, seed, false, true).late == 0);
    }
}

// Nobody lifts a hand against him, wherever the player stands: then his own volleys do not catch him, however the stacks lie about him. Only a body can
// spoil his jump: the player's, when the two stand chest to chest, or that of the charging man, who may push him out of his place.
void Unprovoked() {
    int caught = 0, volleys = 0;
    for (int x = -10; x <= 10; x += 2) for (int y = -10; y <= 10; y += 2) for (int phase = 0; phase < 2; ++phase) {
        if (x * x + y * y > 121) continue;
        Platform s = Room(7, {static_cast<float>(x), static_cast<float>(y)});
        s.boss.bossPhase = phase;
        s.boss.nextThink = 1 << 20;
        for (int i = 0; i < 2000; ++i) {
            s.world.FindMutable(s.bossId)->health = Early(phase);
            s.Step({});
            for (const CombatEvent& e : s.world.Events()) if (e.target == s.bossId && e.damage > 0) { ++caught; CHECK(Length(s.Hero().position - s.Boss().position) < 4.0f || s.runners > 0); }
        }
        volleys += s.volleys;
    }
    std::printf("  caught by his own volley %d times in %d\n", caught, volleys);
    CHECK(volleys > 1500 && caught * 1000 <= volleys);
}

// The shove: only for whoever it leaves in the line, and only as long as there is time to jump after it. It moves the player three metres.
void Shove() {
    int shoved = 0, spared = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Platform s = Room(seed, {-2, -1});
        s.boss.nextThink = 1 << 20;
        CHECK(Reach(s, 600, [&] { return Under(s, s.Boss().position) != nullptr; }));
        const Vec2 sides[] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}, {0.7071f, 0.7071f}, {0.7071f, -0.7071f}};
        s.world.SetTransform(s.player, s.Boss().position + sides[seed % 6] * 1.2f, {1, 0});
        s.world.SetTransform(s.bossId, s.Boss().position, sides[seed % 6]);
        s.boss.nextThink = 0;
        const Tick lights = s.world.Now();
        bool began = false;
        Vec2 from, way;
        while (s.world.Now() < lights + 80) {
            const bool ready = s.Boss().phase != Phase::Startup;
            s.Step({});
            const MoveDef* move = MoveOf(s.Boss());
            if (ready && s.Boss().phase == Phase::Startup && move->id == "move_gensai_push" && !began) {
                began = true;
                from = s.Hero().position; way = Normalized(from - s.Boss().position);
                const Vec2 lands = from + way * move->push;
                bool stays = false;
                for (const Hazard* h : Lanes(s)) stays = stays || Endangers(s.world, h->def, lands, 0.7f);
                CHECK(stays);
                CHECK(s.world.Now() + s.Boss().action.startup + move->active + move->cancelFrom <= lights + Ticks("ignite_ticks") - Ticks("thick_ticks"));
            }
        }
        shoved += began; spared += !began;
        if (began) CHECK(s.Boss().phase != Phase::Broken);
    }
    std::printf("  with the player beside him: %d shoved while the match burned, %d not\n", shoved, spared);
    CHECK(shoved > 0 && spared > 0);
    Platform s = Room(2, {0, 0}, {1.3f, 0});
    s.world.SetTransform(s.bossId, {1.3f, 0}, {-1, 0});
    s.boss.nextThink = 1 << 20;
    Swing(s, "move_gensai_push");
    for (int i = 0; i < 70; ++i) s.world.Step(true);
    CHECK(std::fabs(s.Hero().position.x + 3.0f) < 0.05f);
}

// A shove that lands while the matches burn leaves a way out: whoever has been shoved, and was not in a blow of his own and not out of breath, can still
// get out of the fire when he can move again. It is tried with copies of the fight, in 24 directions, with the dodge after a longer or a shorter walk.
void ShoveAndOut() {
    int shoves = 0, lost = 0;
    for (std::uint64_t seed = 1; seed <= (kSlowBuild ? 12u : 400u); ++seed) for (const Habits& habits : {FirstTime(), Hugger(false)}) {
        const Kitted kit = Prepared(seed);
        Platform s(seed, kit.hero);
        Soldier bot(habits, seed);
        for (int i = 0; i < 60 * 90 && s.Boss().phase != Phase::Dead && s.Hero().phase != Phase::Dead; ++i) {
            s.Step(bot(s));
            int left = -1;
            for (const Hazard* h : Lanes(s)) if (Lit(*h)) left = h->def.warn - h->age;
            const bool shoved = std::any_of(s.world.Events().begin(), s.world.Events().end(), [&](const CombatEvent& e) { return e.target == s.player && e.moveId == "move_gensai_push" && e.outcome == HitOutcome::Hit; });
            if (left < 0 || !shoved || s.Hero().phase != Phase::Stagger || s.Hero().stamina < s.Hero().def.dodgeCost + 2) continue;
            ++shoves;
            bool out = false;
            for (int k = 0; k < 24 && !out; ++k) for (int walk = 0; walk < left && !out; walk += 3) {
                Platform copy = s;
                const Vec2 way{static_cast<float>(std::cos(k * 0.261799388)), static_cast<float>(std::sin(k * 0.261799388))};
                bool struck = false, dodged = false;
                int free = 0;
                for (int j = 0; j < left + 24 && !struck; ++j) {
                    const bool ready = copy.Hero().phase == Phase::Idle && copy.Hero().hitstop == 0;
                    const bool dodges = ready && !dodged && free >= walk;
                    free += ready;
                    dodged = dodged || dodges;
                    copy.Step(dodges ? Dodge(way) : copy.Fire(copy.Hero().position, 0.45f) < 0 && copy.Hero().phase != Phase::Dodge ? Command{} : Run(way));
                    for (const CombatEvent& e : copy.world.Events()) struck = struck || (e.target == copy.player && std::string_view(e.moveId).substr(0, 11) == "gensai_row_" && e.outcome != HitOutcome::Dodged && e.outcome != HitOutcome::PerfectDodge);
                }
                out = !struck;
            }
            lost += !out;
        }
    }
    std::printf("  shoved while the match burned: %d, of them without a way out: %d\n", shoves, lost);
    CHECK(shoves > (kSlowBuild ? 0 : 60));
    if (!kSlowBuild) CHECK(lost * 33 <= shoves);                                                   // not none: he may still move while the shove is on its way
}

// On foot: the ramrod keeps off what comes from the front. The string is for whoever leaves it alone or has got away, the pistol for whoever is far off.
void OnFoot() {
    // What he shows for the first time is slower by a quarter, once. The player follows him and does not lift a hand.
    Platform s = Room(5, {-2, -1});
    std::vector<int> strings, second;
    for (int i = 0; i < 60 * 40; ++i) {
        const int swing = s.Boss().action.swing;
        const Vec2 off = s.Boss().position - s.Hero().position;
        s.Step(Length(off) > 2.2f ? Run(off) : Command{});
        const MoveDef* move = MoveOf(s.Boss());
        if (s.Boss().action.swing == swing || !move) continue;
        if (move->id == "move_gensai_ramrod_1") strings.push_back(s.Boss().action.startup);
        if (move->id == "move_gensai_ramrod_2") second.push_back(s.Boss().action.startup);
    }
    CHECK(strings.size() >= 5 && second.size() == strings.size());                              // a string is always finished
    for (std::size_t i = 0; i < strings.size() && i < second.size(); ++i) CHECK(strings[i] == (i ? 36 : 45) && second[i] == (i ? 26 : 33));
    // Whoever only beats at the ramrod gets no string, no sign and no wound out of him.
    Platform mash = Room(6, {-2, -1});
    CHECK(Reach(mash, 400, [&] { return mash.Boss().phase == Phase::Guard && Length(mash.Hero().position - mash.Boss().position) < 2.8f; }, [&](Platform& p) { return Length(p.Hero().position - p.Boss().position) > 2.6f ? Run(p.Boss().position - p.Hero().position) : Command{}; }));
    int blocked = 0, hits = 0;
    for (int i = 0; i < 50; ++i) {
        mash.Step(OnlyMash(mash));
        for (const CombatEvent& e : mash.world.Events()) if (e.target == mash.bossId && e.attacker == mash.player) (e.outcome == HitOutcome::Blocked ? blocked : hits) += 1;
    }
    CHECK(blocked >= 2 && hits == 0);
    // The pistol: at five to seven metres, once a round, never through a stack and never when it would not be over before the lanes are lit.
    int shots = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Platform far = Room(seed, {-4, -6}, {2, -6});
        Tick lastLit = -1, lastShot = -1;
        for (int i = 0; i < 60 * 30; ++i) {
            const int swing = far.Boss().action.swing;
            const Vec2 off = far.Hero().position - far.Boss().position;
            far.Step(Length(off) < 5.6f ? Run(off) : Command{});
            for (const Hazard* h : Lanes(far)) if (h->age <= 1) lastLit = far.world.Now();
            const MoveDef* move = MoveOf(far.Boss());
            if (far.Boss().action.swing == swing || !move || move->id != "move_gensai_pistol") continue;
            ++shots;
            CHECK(lastShot < 0 || lastLit > lastShot);
            CHECK(Length(off) >= 4.8f && Length(off) <= 7.2f && far.NextVolley() - Ticks("ignite_ticks") >= 96);
            CHECK(!Between(far, far.Boss().position, far.Hero().position, false));
            lastShot = far.world.Now();
        }
    }
    std::printf("  %d shots of the pistol in ten minutes at a distance\n", shots);
    CHECK(shots > 5);
}

// Whether he stands with the ramrod down through the first third of a second of the next volley that he waits for in his lane. The player is put in
// front of him, near enough to be kept off. Before that he beats at the ramrod if `beats`.
bool Opens(Platform& s, bool beats, const char* row = "gensai_row_1") {
    const Hazard* mine = nullptr;
    CHECK(Reach(s, 1200, [&] { mine = Under(s, s.Boss().position); return mine && mine->age <= 1 && mine->def.cause == row; }, [&](Platform& p) {
        const Tick lights = p.NextVolley() - Ticks("ignite_ticks");
        if (!beats || lights > 70 || lights < 4 || !Lanes(p).empty()) return Command{};
        if (Length(p.Hero().position - p.Boss().position) > 2.4f) p.world.SetTransform(p.player, p.Boss().position + p.Boss().facing * 2.2f, p.Boss().facing * -1.0f);
        return OnlyMash(p);
    }));
    s.world.SetTransform(s.player, s.Boss().position + Vec2{-2.4f, 0}, {1, 0});
    const Vec2 stood = s.Boss().position;
    bool open = true;
    for (int i = 0; i < 20; ++i) { s.Step({}); if (i > 3) open = open && s.Boss().phase == Phase::Idle && Length(s.Boss().position - stood) < 0.05f; }
    return open;
}
// The sign to the platform: with the first row he lets the ramrod down. Not in the first round of a phase, not for whoever has just beaten at it, and
// not for the other rows.
void Sign() {
    int opened = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        for (const bool beats : {false, true}) {
            Platform s = Room(seed, {-2, -1});
            s.boss.nextThink = 1 << 20;
            CHECK(!Opens(s, false));                                                            // the first volley of the fight
            const bool open = Opens(s, beats);
            CHECK(!(beats && open));
            opened += open;
        }
        Platform s = Room(seed, {-2, -1});
        Phase(s, 1);
        s.boss.nextThink = 1 << 20;
        CHECK(!Opens(s, false));
        CHECK(!Opens(s, false, "gensai_row_2") && !Opens(s, false, "gensai_row_3"));
    }
    std::printf("  the sign was given %d times in 12\n", opened);
    CHECK(opened >= 10);                                                                        // unless he has far to walk to his place
}
// Behind a shove he hops away from whoever stayed with him through the volley, and stands for whoever went.
void Hop() {
    for (std::uint64_t seed = 1; seed <= 12; ++seed) for (const bool stayed : {true, false}) {
        Platform s = Room(seed, {-2, -1});
        s.boss.nextThink = 1 << 20;
        CHECK(Reach(s, 600, [&] { const Hazard* h = Under(s, s.Boss().position); return h && h->def.warn - h->age == Ticks("thick_ticks") + 2; }));
        const Vec2 away = s.Boss().position * (-1.0f / std::max(Length(s.Boss().position), 0.1f));
        s.world.SetTransform(s.player, s.Boss().position + away * (stayed ? 2.0f : 5.0f), away * -1.0f);
        CHECK(Reach(s, 200, [&] { return s.Is("gensai_count") && s.world.Hazards().empty() && (s.Boss().phase == Phase::Idle || s.Boss().phase == Phase::Guard); }));
        const Vec2 to = s.Boss().position * (-1.0f / std::max(Length(s.Boss().position), 0.1f));
        s.world.SetTransform(s.bossId, s.Boss().position, to);
        s.world.SetTransform(s.player, s.Boss().position + to * 1.2f, to * -1.0f);
        Swing(s, "move_gensai_push");
        bool hopped = false;
        for (int i = 0; i < 60; ++i) { s.Step({}); hopped = hopped || s.Boss().phase == Phase::Dodge; }
        CHECK(hopped == stayed);
        if (stayed) CHECK(Length(s.Hero().position - s.Boss().position) > 4.2f);
    }
}

// ---- Racks, runner, fire pot --------------------------------------------------------------------------------------------------------------

void Racks() {
    // They stand from the first step, three of them, and are put down once.
    Platform s = Room(7, {-11, -3});
    Phase(s, 1);
    s.boss.nextThink = 1 << 20;
    s.Step({});
    CHECK(Rack(s, 0) && Rack(s, 1) && Rack(s, 2) && Rack(s, 0)->def.posture == Number("rack_posture"));
    // Between two volleys the second row is silenced: from now on it leaves its beat empty.
    CHECK(Reach(s, 600, [&] { return s.Is("gensai_volley") && Lanes(s).empty(); }));
    Smash(s, 1);
    s.Step({});
    CHECK(GunRows(s.bossDef, s.boss, s.world)[1].silent && !GunRows(s.bossDef, s.boss, s.world)[0].silent);
    std::map<std::string, int> fired;
    const auto count = [&](int ticks) { fired.clear(); for (int i = 0; i < ticks; ++i) { s.Step({}); for (const Hazard& h : s.world.Hazards()) if (h.def.lane && h.age == h.def.warn + 1) ++fired[h.def.cause]; } };
    count(660);
    CHECK(fired["gensai_row_2"] == 0 && fired["gensai_row_1"] == 4 && fired["gensai_row_3"] == 4);
    // With the second one the first is put up again: at most one is broken.
    CHECK(Reach(s, 600, [&] { return !Lanes(s).empty() && Lanes(s)[0]->def.cause == "gensai_row_3"; }));
    CHECK(Reach(s, 600, [&] { return Lanes(s).empty(); }));
    Smash(s, 2);
    s.Step({}); s.Step({});
    CHECK(Rack(s, 1) && !Rack(s, 2));
    count(660);
    CHECK(fired["gensai_row_3"] == 0 && fired["gensai_row_1"] == 4 && fired["gensai_row_2"] == 4);
    // Smashed while its own lanes are lit: they go out, unless they are final. Then they are fired, and the row is silent afterwards.
    for (const bool final : {false, true}) {
        Platform t = Room(8, {8.3f, -4});
        Phase(t, 1);
        t.boss.nextThink = 1 << 20;
        CHECK(Reach(t, 600, [&] { const auto lanes = Lanes(t); return !lanes.empty() && lanes[0]->def.cause == "gensai_row_1" && lanes[0]->def.warn - lanes[0]->age == (final ? 30 : 60); }));
        Smash(t, 0);
        const bool lit = !Lanes(t).empty();
        CHECK(lit);                                                                             // his brain has not looked yet
        t.Step({});
        CHECK(Lanes(t).empty() == !final);
        CHECK(t.boss.mechanicState == (final ? "gensai_ignite" : "gensai_count"));
        const float health = t.Hero().health;
        for (int i = 0; i < 40; ++i) t.Step({});
        CHECK(final || t.Hero().health == health);
        CHECK(GunRows(t.bossDef, t.boss, t.world)[0].silent);
    }
    // In the first phase only one row fires. When its rack is gone the next one does it: smashing racks does not stop the guns.
    Platform one = Room(9, {-11, -3});
    one.boss.nextThink = 1 << 20;
    CHECK(Reach(one, 600, [&] { return one.Is("gensai_count"); }));
    CHECK(Heard(one, "gensai_volley") == 1);
    Smash(one, 0);
    CHECK(Reach(one, 400, [&] { return one.Is("gensai_ignite"); }));
    CHECK(Lanes(one).size() == 3 && Lanes(one)[0]->def.cause == "gensai_row_2" && !GunRows(one.bossDef, one.boss, one.world)[0].silent);
    // What was broken in the first phase stays broken in the second.
    one.world.FindMutable(one.bossId)->health = Early(1);
    one.Step({}); one.Step({});
    CHECK(one.boss.bossPhase == 1 && GunRows(one.bossDef, one.boss, one.world)[0].silent && !Rack(one, 0));
}

// The beat of a silent row: he has counted to three, nothing comes, and he looks round at the platform with his ramrod down. A heavy blow that lands then
// costs him what being late for a jump does. This is what a broken rack pays, beside the longer gap.
void EmptyBeat() {
    int struck = 0;
    for (const int broken : {-1, 0, 1, 2}) for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Platform s = Room(seed, {-2, -1});
        Phase(s, 1);
        s.Step({});
        if (broken >= 0) s.world.RemoveProp(Rack(s, broken)->id);
        int beats = 0, looks = 0;
        for (int i = 0; i < 60 * 30; ++i) {
            s.world.FindMutable(s.bossId)->health = Early(1);
            const Vec2 off = s.Boss().position - s.Hero().position;
            s.Step(Length(off) > 2.4f ? Run(off) : Command{});
            const int beat = s.EmptyBeat();
            CHECK((beat == 10000) == (broken < 0));
            beats += beat == -1;
            if (beat > -4 || beat == 10000) continue;
            // Nobody touches him: then he is open the whole second. No blade of his is out; at most he is still behind the last blow of a string.
            CHECK((s.Boss().phase == Phase::Idle && Length(s.Boss().desiredVelocity) < 0.01f) || (s.Boss().phase == Phase::Recovery && MoveOf(s.Boss())->id == "move_gensai_ramrod_2"));
            looks += Dot(s.Boss().facing, {1, 0}) > 0.9f;                                       // the guns stand in the north
        }
        CHECK(broken < 0 ? beats == 0 : beats >= 4 && looks >= beats * 20);
        if (broken < 0) continue;
        // The blow. One that comes a moment too late, behind the beat, meets the ramrod again.
        for (const int late : {0, 40}) {
            Platform t = Room(seed, {-2, -1});
            Phase(t, 1);
            t.Step({});
            t.world.RemoveProp(Rack(t, broken)->id);
            t.boss.nextThink = 1 << 20;
            CHECK(Reach(t, 900, [&] { return t.EmptyBeat() == -2; }));
            for (int i = 0; i < late; ++i) t.Step({});
            const Fighter& him = t.Boss();
            t.world.SetTransform(t.player, him.position + Vec2{-2.2f, 0}, {1, 0});
            const float posture = him.posture;
            bool hit = false, blocked = false;
            CHECK(Reach(t, 60, [&] {
                for (const CombatEvent& e : t.world.Events()) if (e.target == t.bossId && e.attacker == t.player) { hit = hit || e.outcome == HitOutcome::Hit; blocked = blocked || e.outcome == HitOutcome::Blocked; }
                return hit || blocked;
            }, [&](Platform&) { return Cut({1, 0}, Kit(Rank::Ashigaru).heavy); }));
            CHECK(hit == (late == 0) && blocked == (late != 0));
            for (int i = 0; i < 3; ++i) t.Step({});
            CHECK((t.late == 1) == hit);
            if (hit) { ++struck; CHECK(t.Boss().phase == Phase::Stagger && t.Boss().staggerTicks == Ticks("late_ticks") && t.Boss().posture > posture + 46 + 20); }
        }
    }
    CHECK(struck == 18);
}

// A new phase puts out what has not been fired, and in the last one nothing is lit any more.
void Phases() {
    for (const int phase : {1, 2}) {
        Platform s = Room(10, {-11, -3});
        Phase(s, phase - 1);
        s.boss.nextThink = 1 << 20;
        CHECK(Reach(s, 600, [&] { return !Lanes(s).empty() && Lanes(s)[0]->age > 30; }));
        s.world.FindMutable(s.bossId)->health = Early(phase);
        s.Step({});
        CHECK(s.boss.bossPhase == phase && Lanes(s).empty());
        bool lit = false;
        for (int i = 0; i < 900; ++i) { s.Step({}); lit = lit || !Lanes(s).empty(); }
        CHECK(lit == (phase == 1));
    }
    // He falls while his lanes are lit: nobody dies of them afterwards.
    Platform s = Room(11, {-11, -3});
    s.boss.nextThink = 1 << 20;
    CHECK(Reach(s, 600, [&] { return !Lanes(s).empty() && Lanes(s)[0]->age > 30; }));
    s.world.Inflict(s.player, s.bossId, 1e5f, 0, "test");
    s.Step({}); s.Step({});
    CHECK(s.Boss().phase == Phase::Dead && Lanes(s).empty() && s.boss.mechanicState.empty());
}

void Runner() {
    // The first after every row has fired once, then every fifteen seconds, and none as long as one is alive. A broken rack does not hold him up: a
    // charge that is due on the beat of a silent row comes with the next volley.
    for (const int broken : {-1, 0, 1, 2}) for (const bool kill : {true, false}) {
        Platform s = Room(12, {-11, -3});
        Phase(s, 1);
        s.boss.nextThink = 1 << 20;
        s.Step({});
        if (broken >= 0) s.world.RemoveProp(Rack(s, broken)->id);
        std::vector<Tick> came;
        for (int i = 0; i < 4000; ++i) {
            const int before = s.runners;
            s.Step({});
            if (s.runners != before) came.push_back(s.world.Now());
            for (const Actor& a : s.enemies) {
                if (kill && s.world.Find(a.id)->phase != Phase::Dead) s.world.Inflict(s.player, a.id, 1e5f, 0, "test");
                if (!kill) s.world.FindMutable(a.id)->health = 1e5f;                           // else the volleys would kill him: they make no difference
            }
        }
        CHECK(kill ? came.size() == 4 : came.size() == 1);
        CHECK(!came.empty() && came[0] >= Ticks("lead_ticks") + Ticks("runner_first"));
        for (std::size_t i = 1; i < came.size(); ++i) CHECK(std::abs(came[i] - came[i - 1] - Ticks("runner_every")) <= Ticks("row_gap") * (broken < 0 ? 1 : 2));     // always just after a volley
    }
    // Never in the first phase and never in the last.
    for (const int phase : {0, 2}) { Platform s = Room(13, {-11, -3}); Phase(s, phase); for (int i = 0; i < 3000; ++i) s.Step({}); CHECK(s.runners == 0); }
    // The braced spear stops him: this is what the chapter teaches.
    int braced = 0, came = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Platform s = Room(seed, {-11, -3});
        Phase(s, 1);
        s.boss.nextThink = 1 << 20;
        CHECK(Reach(s, 900, [&] { return s.runners > 0; }));
        const auto brace = [](Platform& p) {
            while (!p.world.Hazards().empty()) p.world.RemoveHazard(p.world.Hazards()[0].id);  // here it is only about him
            const Fighter& runner = *p.world.Find(p.enemies[0].id);
            return Attacking(runner) && MoveOf(runner)->telegraph == Telegraph::Charge ? Command{CommandKind::Brace, DefenceAim(p.world, p.player, runner.position - p.Hero().position, true), {}} : Lower();
        };
        ++came;
        braced += Reach(s, 600, [&] { return std::any_of(s.world.Events().begin(), s.world.Events().end(), [](const CombatEvent& e) { return e.outcome == HitOutcome::Braced; }); }, brace);
    }
    CHECK(came == 20 && braced >= 18);
}

void Hiding() {
    // Nobody can sit behind a cover for ever: not behind the stone that no volley breaks, with the guard up all the time.
    int pots = 0;
    for (const Stand& stand : kStands) for (std::uint64_t seed = 1; seed <= 3; ++seed) {
        const Vec2 lee = stand.at + Vec2{-(stand.radius + 0.4f), 0};
        Platform s(seed, HeroOf(Rank::Ashigaru, 110), lee);
        int i = 0;
        for (; i < 60 * 180 && s.Hero().phase != Phase::Dead; ++i) {
            const Vec2 back = lee - s.Hero().position;
            s.Step(Length(back) > 0.4f ? Run(back) : Guard(DefenceAim(s.world, s.player, s.Boss().position - s.Hero().position, false)));
        }
        CHECK(s.Hero().phase == Phase::Dead && s.Boss().health > Def().fighter.maxHealth * 0.5f);
        pots += s.pots;
    }
    CHECK(pots > 20);
    // Not one who jumps out from under every pot, comes back, and strikes at whoever lies open beside him: he is thrust out of his place.
    for (std::size_t stand = 4; stand < kStands.size(); ++stand) {
        const Tally t = Fight([&](std::uint64_t seed) { return Hider(kStands[stand], true, seed); }, 1, 40);
        Show("behind stone " + std::to_string(stand) + ", out from under every pot", t);
        CHECK(t.endless * 8 <= t.fights && t.wins * 5 <= t.fights);
    }
    // When: after ten seconds within three metres, and again and again as long as he stays. Whoever moves on in time never sees one.
    Platform still = Room(14, {-11, -3}, {6, 6});
    still.boss.nextThink = 1 << 20;
    std::vector<Tick> thrown;
    Tick settled = 0;
    for (int i = 0; i < 2400; ++i) {
        const int before = still.pots;
        still.world.SetTransform(still.bossId, {6, 6}, {-1, 0});
        still.Step({});
        if (still.pots == before) continue;
        thrown.push_back(still.world.Now());
        const Prop& pot = still.world.Props().back();
        CHECK(Length(pot.position - still.Hero().position) < 0.5f);
        const Hazard* circle = still.world.FindHazard(pot.circle);
        CHECK(circle && circle->def.owner == still.bossId && circle->def.warn - circle->age >= 60);             // more than a second to get up and go
    }
    CHECK(thrown.size() >= 5 && thrown[0] - settled >= Ticks("hide_ticks"));
    // The first again after four seconds, and each further one fifty ticks sooner, down to ninety.
    for (std::size_t i = 1; i < thrown.size(); ++i) {
        const Tick due = Ticks("hide_again") - std::min(static_cast<int>(i) - 1, 3) * Ticks("hide_sooner");
        CHECK(thrown[i] - thrown[i - 1] >= due && thrown[i] - thrown[i - 1] <= due + Ticks("ignite_ticks") + Ticks("volley_ticks"));      // later when he is about to jump
    }
    Platform walks = Room(15, {-11, -3}, {6, 6});
    walks.boss.nextThink = 1 << 20;
    for (int i = 0; i < 2400; ++i) { walks.world.SetTransform(walks.bossId, {6, 6}, {-1, 0}); walks.Step(Run({0, i / 100 % 2 ? 1.0f : -1.0f})); }
    CHECK(walks.pots == 0);
    // None where it would catch Gensai: he does not have himself blown up.
    Platform near = Room(16, {-2, -1});
    for (int i = 0; i < 3000; ++i) {
        const int before = near.pots;
        near.Step(Length(near.Hero().position - near.Boss().position) > 2 ? Run(near.Boss().position - near.Hero().position) : Guard(near.Boss().position - near.Hero().position));
        if (near.pots != before) CHECK(Length(near.Hero().position - near.Boss().position) >= 2.3f);
    }
}

// ---- The big gun ---------------------------------------------------------------------------------------------------------------------------

struct Gun { bool misfired = false, fired = false, white = false; float lost = 0; Tick broken = 0, recovers = 0; int whites = 0; };
// The big gun is loaded, and `posture` is done to him when the load has lasted `at` ticks. `scale`: how much slower this one is.
Gun Load(int at, float posture, float scale = 1.0f, float health = 200, int loads = 0) {
    Platform s = Room(20, {-2, 0}, {3, 0});
    Phase(s, 2);
    s.world.FindMutable(s.bossId)->health = health;
    s.boss.nextThink = 1 << 20;
    s.boss.timer = 1 << 20;
    s.Step({});
    s.boss.timer = 1 << 20;
    s.boss.count += loads * 16384;                              // so many shots before this one; BossGensai.cpp counts them there
    s.world.SetTransform(s.bossId, {3, 0}, {-1, 0});
    Command gun{CommandKind::Attack, {-1, 0}, "move_gensai_cannon"};
    gun.slow = scale;
    s.world.Submit(s.bossId, gun);
    s.world.Step(true);
    Gun out;
    const float before = s.Boss().health;
    for (int i = 0; i < 900; ++i) {
        s.world.FindMutable(s.player)->health = 1e6f;
        s.Step({});
        if (s.Boss().phase == Phase::Startup && s.Boss().phaseTick == at) s.world.Inflict(s.player, s.bossId, 0, posture, "test");
        out.whites += s.Is("gensai_white");
        out.white = out.white || s.Is("gensai_white");
        if (s.Is("gensai_misfire") && !out.misfired) { out.misfired = true; out.lost = before - s.Boss().health; }
        out.fired = out.fired || s.Is("gensai_fire");
        out.broken += s.Boss().phase == Phase::Broken;
        out.recovers += s.Boss().phase == Phase::Recovery && MoveOf(s.Boss())->id == "move_gensai_cannon";
        if ((out.misfired || out.fired) && s.boss.mechanicState.empty()) break;
    }
    return out;
}

void BigGun() {
    const int from = Ticks("white_from"), to = Ticks("white_to");
    for (const float scale : {1.0f, 1.25f, 1.5f}) {                                             // shown for the first time; loaded slower because of a lantern
        const auto at = [&](int tick) { return static_cast<int>(static_cast<float>(tick) * scale); };
        for (const int tick : {from + 1, (from + to) / 2, to - 2}) {
            const Gun gun = Load(at(tick), 46, scale);
            CHECK(gun.misfired && !gun.fired && gun.lost == Number("misfire_damage"));
            CHECK(std::abs(gun.broken - Ticks("misfire_broken_ticks")) <= 1);
            CHECK(!Load(at(tick), 34, scale).misfired);                                         // less than forty is not enough
        }
        for (const int tick : {4, from / 2, from - 3}) { const Gun gun = Load(at(tick), 46, scale); CHECK(!gun.misfired && gun.fired); }     // too early
        const Gun left = Load(-1, 0, scale);
        CHECK(left.fired && !left.misfired && left.white && left.recovers == 50);
        CHECK(std::abs(left.whites - static_cast<int>(static_cast<float>(to - from) * scale)) <= 2);
    }
    // Every shot that he got off puts in one measure more, up to three; and it never takes the last blow from the player.
    const float costs = Number("misfire_damage");
    CHECK(Load(70, 46, 1, 200, 1).lost == costs + 10 && Load(70, 46, 1, 200, 2).lost == costs + 20 && Load(70, 46, 1, 200, 9).lost == costs + 30);
    CHECK(Load(70, 46, 1, 30).lost == 29);
    // Two smaller blows while it is white do it as well. A spear does, with the hands of the player.
    Platform s = Room(21, {0, 0}, {3, 0});
    Phase(s, 2);
    int misfires = 0;
    for (int i = 0; i < 60 * 20 && !misfires; ++i) {
        const Fighter& g = s.Boss();
        const bool loads = g.phase == Phase::Startup && MoveOf(g)->id == "move_gensai_cannon";
        const Vec2 off = g.position - s.Hero().position;
        s.Step(!loads ? (Length(off) > 4 ? Run(off) : Command{}) : Length(off) > 2.7f ? Run(off) : s.Is("gensai_white") ? Cut(off, Kit(Rank::Ashigaru).light) : Command{});
        misfires = s.misfires;
    }
    CHECK(misfires == 1);
    // The shot: whoever stands behind stone is safe, and he does not shoot at stone. Bamboo is no shelter from it.
    for (const bool stone : {true, false}) {
        Platform t = Room(22, {-2, 0}, {4, 0});
        Phase(t, 2);
        t.boss.nextThink = t.boss.timer = 1 << 20;
        t.Step({});
        t.boss.timer = 1 << 20;
        PropDef cover; cover.at = {0, 0}; cover.radius = 1.0f; cover.hits = stone ? 0 : 6; cover.tag = "test";
        const PropId id = t.world.AddProp(cover);
        t.world.SetTransform(t.bossId, {4, 0}, {-1, 0});
        t.world.SetTransform(t.player, {-2, 0}, {1, 0});
        Swing(t, "move_gensai_cannon");
        for (int i = 0; i < Def().fighter.moves.back().startup + 14; ++i) t.Step({});
        CHECK((t.Hero().health == 1e6f) == stone && (t.world.FindProp(id) != nullptr) == stone);
    }
    int aimed = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Platform t = Room(seed, {-6.6f, 0});                                                    // behind the stack in the middle lane
        Phase(t, 2);
        for (int i = 0; i < 60 * 25; ++i) {
            const int swing = t.Boss().action.swing;
            const bool behind = Between(t, t.Boss().position, t.Hero().position, true);
            t.Step({});
            if (t.Boss().action.swing != swing && MoveOf(t.Boss())->id == "move_gensai_cannon") { ++aimed; CHECK(!behind); }
        }
    }
    CHECK(aimed >= 10);                                                                         // he walks round it
}

// He strikes so many ticks after he has seen the match turn white: with a human eye there is time for it, also when he knows the gun and loads it faster.
void ReactingToWhite() {
    for (const bool later : {false, true}) for (const int ticks : {0, 10, 20, 25}) for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Platform s = Room(seed, {-2, 0});
        Phase(s, 2);
        if (later) s.boss.count |= 8;                           // he has shown it before; BossGensai.cpp keeps that there
        int white = -1;
        for (int i = 0; i < 3000 && s.misfires + s.shots == 0; ++i) {
            const Vec2 to = s.Boss().position - s.Hero().position;
            white = s.Is("gensai_white") ? white + 1 : -1;
            s.Step(white == ticks ? Cut(to, Kit(Rank::Ashigaru).heavy) : white < 0 && Length(to) > 2.5f ? Run(to) : Command{});
        }
        CHECK(s.misfires == 1 && s.shots == 0);
    }
}

// The big gun, loaded by hand: the player stands before him, or steps to `at` from him in the last ticks, when the cone no longer follows. He strikes
// with `blow` when the load has lasted `ticks` ticks.
struct Shot { int fires = -1, struck = -1, whites = 0, burned = 0, misfires = 0, circles = 0, rings = 0; float lost = 0, his = 0; bool iron = true; std::set<std::string> by; };      // iron: every blow of the player before the shot met the barrel; his: what he lost by them
Shot Before(Vec2 at, const std::string& blow, int ticks, int again = -1, int fired = 0) {
    Platform s = Room(20, {-2, 0}, {3, 0});
    Phase(s, 2);
    s.boss.nextThink = 1 << 20;
    s.Step({});
    s.boss.timer = 1 << 20;
    s.world.SetTransform(s.bossId, {3, 0}, {-1, 0});
    s.world.SetTransform(s.player, {0.8f, 0}, {1, 0});
    s.boss.count += fired * 16384;                              // so many shots since the last misfire; BossGensai.cpp counts them there
    Swing(s, "move_gensai_cannon");
    s.world.Step(true);
    Shot out;
    const float health = s.Hero().health;
    for (int i = 0; i < 400 && s.Boss().phase != Phase::Idle; ++i) {
        if (MoveOf(s.Boss()) && s.Boss().phase == Phase::Startup && s.Boss().phaseTick == Def().fighter.moves.back().tracking) s.world.SetTransform(s.player, Vec2{3, 0} + at, at * (-1.0f / Length(at)));
        const Vec2 to = s.Boss().position - s.Hero().position;
        s.Step((i == ticks || i == again) && !blow.empty() ? Cut(to, blow) : Command{});
        const bool loads = s.Boss().phase == Phase::Startup;
        out.whites += s.Is("gensai_white");
        for (const CombatEvent& e : s.world.Events()) {
            if (e.target == s.bossId && e.attacker == s.player && out.struck < 0 && loads) out.struck = i;
            if (e.target == s.bossId && e.attacker == s.player && loads) { out.iron = out.iron && e.outcome == HitOutcome::Blocked; out.his += e.damage; }
            if (e.target == s.player) { out.by.insert(e.moveId); out.lost += e.damage; out.burned += e.damage > 0; }
        }
        int circles = 0;
        for (const Hazard& h : s.world.Hazards()) circles += !h.def.lane && h.def.cause == "move_gensai_cannon";
        out.circles += circles;
        out.rings = std::max(out.rings, circles);
        if (s.Is("gensai_fire") && out.fires < 0) out.fires = i;
        CHECK(loads || out.fires < 0 || circles == 0);                                          // it does not outlast the shot
    }
    CHECK(std::fabs(out.lost - (health - s.Hero().health)) < 0.01f);
    out.misfires = s.misfires;
    return out;
}
int Shots(int fired) { return std::min(fired, static_cast<int>(Number("flash_measures"))); }      // as far as they make the next one bigger
void EarlyBlow() {
    const std::string light = Kit(Rank::Ashigaru).light, heavy = Kit(Rank::Ashigaru).heavy;
    const Shot alone = Before({-2.2f, 0}, "", -1);
    CHECK(alone.fires > Ticks("white_to") - 4 && alone.whites > 50 && alone.misfires == 0);
    for (int fired = 0; fired <= 5; ++fired) for (const std::string& blow : {light, heavy}) for (const int at : {1, 10, 20}) {
        // Whoever strikes before the white meets the barrel and makes the gun go off: soon, and without any white. So nobody gets a misfire, nor any of his
        // health, out of beating at him blindly. With more powder in it, it takes a little longer; it never goes off later than it would have anyway.
        const Shot one = Before({-2.2f, 0}, blow, at, -1, fired), two = Before({-2.2f, 0}, light, at, at + 26, fired);
        const Tick burns = Ticks("early_ticks") + Shots(fired) * Ticks("early_later");
        CHECK(one.struck >= 0 && one.struck < Ticks("white_from") && one.whites == 0 && one.misfires == 0 && one.iron && one.his == 0);
        CHECK(one.fires >= std::min(one.struck + burns, alone.fires) && one.fires <= std::min(one.struck + burns, alone.fires) + 12);      // and both stand still when it lands
        CHECK(one.rings == 1 && std::abs(one.circles - (one.fires - one.struck)) <= 2);         // the fire shows from the blow on
        CHECK(two.fires >= 0 && two.fires <= std::min(two.struck + burns, alone.fires) + 24);   // the second blow does not put it off
        CHECK(two.iron && one.lost > 0);
    }
    const Shot answer = Before({-2.2f, 0}, heavy, Ticks("white_from") - 12);                    // begun before the white, landed in it: that is the answer
    CHECK(answer.misfires == 1 && !answer.iron && answer.his > 0);
}
// Whoever has struck too soon always finds a way out of the fire, however much powder there is in it, and a man has time to see it: he does nothing for `wait`
// ticks after his blow, and then he runs, dodges once or twice, or both. Only the first charge, which hardly burns, may catch who stands breast to breast with him.
void OutOfTheEarlyFire() {
    const std::string light = Kit(Rank::Ashigaru).light, heavy = Kit(Rank::Ashigaru).heavy;
    constexpr Tick wait = 22;
    int ways = 0;
    for (int fired = 0; fired <= 5; ++fired) for (const std::string& blow : {light, heavy}) for (const float away : {1.5f, 2.2f, 2.8f}) {
        Platform s = Room(20, {-2, 0}, {3, 0});
        Phase(s, 2);
        s.boss.nextThink = 1 << 20;
        s.Step({});
        s.boss.timer = 1 << 20;
        s.world.SetTransform(s.bossId, {3, 0}, {-1, 0});
        s.world.SetTransform(s.player, {3 - away, 0}, {1, 0});
        s.boss.count += fired * 16384;
        Swing(s, "move_gensai_cannon");
        s.world.Step(true);
        int i = 0;
        const bool lands = Reach(s, 60, [&] { return std::any_of(s.world.Events().begin(), s.world.Events().end(), [&](const CombatEvent& e) { return e.target == s.bossId && e.attacker == s.player; }); },
            [&](const Platform& p) { return i++ == 10 ? Cut(p.Boss().position - p.Hero().position, blow) : Command{}; });
        CHECK(lands);
        Platform until = s;
        int goes = 0;
        while (goes < 200 && !until.Is("gensai_fire")) { until.Step({}); ++goes; }
        CHECK(goes < 200);
        float least = 1e9f;
        for (int dir = 0; dir < 16 && least > 0; ++dir) for (Tick first = wait - 3; first <= goes && least > 0; first += 3) for (Tick second = first; second <= goes && least > 0; second += 3) for (int turn = 0; turn < (second > first ? 3 : 1) && least > 0; ++turn) {
            Platform p = s;                                     // first < wait: no dodge at all; second == first: one
            const Vec2 way{static_cast<float>(std::cos(dir * 0.392699081)), static_cast<float>(std::sin(dir * 0.392699081))};
            float lost = 0;
            int dodges = 0;
            for (Tick t = 0; t < goes + 4; ++t) {
                const bool dodged = p.Hero().phase == Phase::Dodge;
                const Vec2 out = Normalized(p.Hero().position - p.Boss().position);
                Command go = t < wait ? Command{} : Run(way);
                if (first >= wait && dodges == 0 && t >= first) go = Dodge(way);
                else if (dodges == 1 && second > first && t >= second && !dodged) go = Dodge(turn == 0 ? out : Side(out) * (turn == 1 ? 1.0f : -1.0f));
                p.Step(go);
                dodges += !dodged && p.Hero().phase == Phase::Dodge;
                for (const CombatEvent& e : p.world.Events()) if (e.target == p.player) lost += e.damage;
            }
            least = std::min(least, lost);
        }
        if (fired == 0 && away < 2.0f && blow == heavy) CHECK(least <= Number("flash_damage")); else CHECK(least == 0);
        ways += least == 0;
    }
    std::printf("  struck too soon: a way out in %d of 36 cases, for whoever does nothing for %d ticks\n", ways, wait);
}
// The gun goes off, and on that very step something stops him: the trap of an afterimage, or a blow. The shot was fired all the same, so the next charge is
// bigger and he takes his time with it. Once it was not counted, and whoever had such a trap could ignore the gun for ever.
struct StopsHim final : CombatHooks {
    FighterId him = kNoFighter; float posture = 0; bool done = false;
    void OnStart(CombatWorld&, const Fighter&, Action&) override {}
    void OnContact(CombatWorld&, Contact&) override {}
    void AfterStep(CombatWorld& world, const std::vector<Contact>&) override {
        const Fighter& f = *world.Find(him);
        if (done || f.phase != Phase::Active || !MoveOf(f) || MoveOf(f)->id != "move_gensai_cannon") return;
        done = true;
        world.Inflict(0, him, 15, posture, "afterimage_trap", 48);
    }
};
void EveryShotCounts() {
    for (const int fired : {0, 2}) for (const bool breaks : {false, true}) {
        Platform s = Room(20, {-6, 6}, {3, 0});
        Phase(s, 2);
        s.boss.nextThink = 1 << 20;
        s.Step({});
        s.boss.timer = 1 << 20;
        s.boss.count += fired * 16384;
        StopsHim hook;
        hook.him = s.bossId;
        hook.posture = breaks ? 1000.0f : 25.0f;
        s.world.SetHooks(&hook);
        Swing(s, "move_gensai_cannon");
        CHECK(Reach(s, 400, [&] { return hook.done; }));
        CHECK(s.Boss().phase == (breaks ? Phase::Broken : Phase::Stagger));
        s.Step({});
        CHECK(s.shots == 1 && s.misfires == 0 && s.boss.count / 16384 == fired + 1);
        CHECK(s.boss.timer - s.world.Now() >= Ticks("cannon_pause") - Shots(fired + 1) * Ticks("cannon_hurry"));
        for (int i = 0; i < 60; ++i) { s.Step({}); CHECK(!MoveOf(s.Boss()) || MoveOf(s.Boss())->id != "move_gensai_cannon"); }      // he does not begin again at once
        CHECK(s.shots == 1 && s.boss.count / 16384 == fired + 1);
        s.world.SetHooks(nullptr);
    }
}
void FlashOfTheGun() {
    const float burns = Number("flash_damage");
    // Beside him and behind him the shot does not reach, but the flash does, to its edge. It shows for half a second, and one of the two wounds, not both.
    for (const Vec2 way : {Vec2{0, 1}, Vec2{0, -1}, Vec2{1, 0}}) {
        const Shot near = Before(way * 1.6f, "", -1), far = Before(way * (Number("flash_metres") + 0.8f), "", -1);
        CHECK(near.lost == burns && near.burned == 1 && near.rings == 1);
        CHECK(std::abs(near.circles - Ticks("flash_ticks")) <= 2);
        CHECK(far.lost == 0 && far.rings == 1);
        // With every shot since the last misfire the charge is bigger, up to four times: whoever only gets out of its way is caught by the fire in the end.
        for (const int fired : {1, 2, 4, 9}) {
            const float more = static_cast<float>(std::min(fired, static_cast<int>(Number("flash_measures")))), edge = Number("flash_metres") + more * Number("flash_wider");
            const Shot by = Before(way * (edge - 0.3f), "", -1, -1, fired), out = Before(way * (edge + 0.8f), "", -1, -1, fired);
            CHECK(by.lost == burns + more * Number("flash_harder") && by.burned == 1 && out.lost == 0 && out.rings == 1);
            CHECK(std::abs(by.circles - Ticks("flash_ticks") - static_cast<int>(more) * Ticks("flash_sooner")) <= 2);
        }
    }
    // The bigger circle shows sooner by as much as it takes to get out of it, even for somebody who stands at his side.
    for (float more = 0; more <= Number("flash_measures"); ++more) {
        const float way = Number("flash_metres") + more * Number("flash_wider") - 1.5f, ticks = Number("flash_ticks") + more * Number("flash_sooner");
        CHECK(way <= 3.0f + (ticks - 18.0f) * 4.8f / 60.0f);                                    // one dodge and the rest at a run
    }
    // The gun is up again sooner after every shot, and a misfire takes all of it back.
    for (const int fired : {0, 1, 3, 9}) for (const bool strikes : {false, true}) {
        Platform s = Room(20, {-6, 6}, {3, 0});
        Phase(s, 2);
        s.boss.nextThink = 1 << 20;
        s.Step({});
        s.boss.timer = 1 << 20;
        s.boss.count += fired * 16384;
        Swing(s, "move_gensai_cannon");
        CHECK(Reach(s, 400, [&] {
            if (strikes && s.Is("gensai_white")) s.world.Inflict(s.player, s.bossId, 0, 46, "test");
            return s.Is(strikes ? "gensai_misfire" : "gensai_fire");
        }));
        const MoveDef& cannon = MoveNamed(Def().fighter, "move_gensai_cannon");
        if (strikes) CHECK(s.boss.count / 16384 == 0);
        else CHECK(s.boss.count / 16384 == fired + 1 && std::abs(s.boss.timer - s.world.Now() - (cannon.active + cannon.recovery + Ticks("cannon_pause") - std::min(fired + 1, static_cast<int>(Number("flash_measures"))) * Ticks("cannon_hurry"))) <= 1);
    }
    const Shot front = Before({-2.2f, 0}, "", -1);
    CHECK(front.lost >= MoveNamed(Def().fighter, "move_gensai_cannon").damage && front.by == std::set<std::string>{"move_gensai_cannon"});
    // Misfired, broken or dead: no shot and no flash.
    const Shot misfired = Before({-2.2f, 0}, Kit(Rank::Ashigaru).heavy, 78);
    CHECK(misfired.misfires == 1 && misfired.lost == 0 && misfired.fires < 0);
    for (const bool dies : {false, true}) {
        Platform s = Room(20, {-2, 0}, {3, 0});
        Phase(s, 2);
        CHECK(Reach(s, 900, [&] { return std::any_of(s.world.Hazards().begin(), s.world.Hazards().end(), [](const Hazard& h) { return h.def.cause == "move_gensai_cannon"; }); }, [](Platform& p) { return Length(p.Boss().position - p.Hero().position) > 2.4f ? Run(p.Boss().position - p.Hero().position) : Command{}; }));
        if (dies) s.world.Inflict(s.player, s.bossId, 1e5f, 0, "test"); else s.world.Break(s.player, s.bossId, 60, "test");
        s.Step({}); s.Step({});
        CHECK(std::none_of(s.world.Hazards().begin(), s.world.Hazards().end(), [](const Hazard& h) { return h.def.cause == "move_gensai_cannon"; }));
    }
}
// Whoever keeps a stone between the two is not safe in any phase. In the last one there are no volleys: there he throws his pots over it himself.
void Stones() {
    for (int phase = 0; phase < 3; ++phase) for (std::size_t stand = 4; stand < kStands.size(); ++stand) {
        const Tally t = Fight([&](std::uint64_t) { return Circler{kStands[stand]}; }, 1, kSlowBuild ? 2 : 12, phase, false, 300);
        CHECK(t.deaths == t.fights && (phase < 2 || t.pots >= t.fights * 2));
    }
    // His own pot flies from him, and he is out of its circle himself.
    Platform s = Room(5, kStands[4].at - Vec2{1.6f, 0});
    Phase(s, 2);
    Circler bot{kStands[4]};
    int thrown = 0;
    float health = s.Boss().health;
    for (int i = 0; i < 60 * 40; ++i) {
        const int before = s.pots;
        s.Step(bot(s));
        if (s.pots != before) {
            ++thrown;
            const Prop& pot = s.world.Props().back();
            CHECK(pot.def.carrier == s.bossId && Length(pot.def.at - s.Boss().position) > pot.def.blast.radius + s.Boss().def.radius);
        }
        CHECK(s.Boss().health == health);
    }
    CHECK(thrown >= 4);
}

// ---- States and sounds, and two runs that are the same --------------------------------------------------------------------------------------

void Sounds() {
    std::ifstream in(std::string(HATA_DATA_DIR) + "/../../SourceAudio/audio_events.json", std::ios::binary);
    CHECK(in.good());
    std::ostringstream text; text << in.rdbuf();
    const JsonValue events = Parse(text.str());
    const JsonValue* states = events.Find("mechanicState"), *bodies = events.Find("bodyMaterial");
    CHECK(states && bodies && bodies->Find("boss_gensai"));
    std::set<std::string> heard;
    for (const Habits& habits : {CoverCount(), NoMechanic(), Hugger(true)}) { const Tally t = Fight(As(habits), 1, 12, -1, true, 240); heard.insert(t.heard.begin(), t.heard.end()); }
    heard.erase("");
    for (const std::string& state : heard) if (!states->Find(state)) { std::printf("  no row for %s\n", state.c_str()); CHECK(false); }
    CHECK((heard == std::set<std::string>{"gensai_ignite", "gensai_volley", "gensai_count", "gensai_runner", "gensai_load", "gensai_white", "gensai_misfire", "gensai_fire"}));
}

std::uint64_t Trace(std::uint64_t seed, const Habits& habits) {
    Kitted kit = Prepared(seed);
    Platform s(seed, kit.hero);
    BoonEffects effects(Both(), kit.run);
    effects.EnterRoom(s.world, s.player);
    Soldier bot(habits, seed);
    Hash hash;
    for (int i = 0; i < 60 * 60 && s.Boss().phase != Phase::Dead && s.Hero().phase != Phase::Dead; ++i) {
        s.Step(bot(s));
        for (const Fighter& f : s.world.Fighters()) { hash.Add(f.position); hash.Add(f.facing); hash.Add(f.health); hash.Add(f.posture); hash.Add(f.stamina); hash.Add(static_cast<std::int32_t>(f.phase)); }
        for (const Hazard& h : s.world.Hazards()) { hash.Add(h.def.from); hash.Add(static_cast<std::int32_t>(h.age)); }
        hash.Add(s.boss.mechanicState);
    }
    return hash.value;
}
void Same() {
    std::set<std::uint64_t> different;
    for (std::uint64_t seed = 1; seed <= 8; ++seed) for (const Habits& habits : {CoverCount(), FirstTime()}) {
        const std::uint64_t one = Trace(seed, habits);
        CHECK(one == Trace(seed, habits));
        different.insert(one);
    }
    CHECK(different.size() == 16);
}

// ---- Whole fights: DESIGN.md 4.5 -------------------------------------------------------------------------------------------------------------

constexpr int kFights = 200;
constexpr float kPaper = 59.0f;                                 // seconds, DESIGN.md 4.1
const Tally& Answer() { static const Tally t = Fight(As(CoverCount()), 1, kFights); return t; }

void WholeAnswer() {
    const Tally& t = Answer();
    Show("the answer: CoverCount", t);
    CHECK(t.Rate() >= 0.8f && t.endless == 0);
    CHECK(t.won / static_cast<float>(t.wins) >= kPaper * 0.7f && t.won / static_cast<float>(t.wins) <= kPaper * 1.3f);
    CHECK(t.late > kFights / 2 && t.misfires >= t.wins * 3 / 4 && t.racks >= kFights * 3 / 4);     // it wins by his rules and not beside them
}
void PhaseAnswer(int phase) {
    const Tally t = Fight(As(CoverCount()), 1, kFights, phase);
    Show("  phase " + std::to_string(phase + 1), t);
    CHECK(t.Rate() >= 0.9f && t.lost / static_cast<float>(t.fights) < 35);
}
// No phase asks for a boon.
void Without(int phase) {
    const Tally t = Fight(As(CoverCount()), 1, kFights, phase, false);
    Show("  phase " + std::to_string(phase + 1) + ", without a boon", t);
    CHECK(t.Rate() >= 0.8f);
}
void Reacting() {
    Habits habits = CoverCount();
    habits.eyes = kHuman;
    const Tally t = Fight(As(habits), 1, kFights);
    Show("  the same with 15-25 ticks to react", t);
    CHECK(t.Rate() >= 0.8f);
}
void OneTrick(const char* name, Command (*bot)(Platform&)) {
    const Tally t = Fight(One(bot), 1, kFights);
    Show(std::string("only ") + name, t);
    CHECK(t.wins * 20 <= t.fights);
}
void Hug(bool guards) {
    const Tally t = Fight(As(Hugger(guards)), 1, kFights), &answer = Answer();
    Show(Hugger(guards).name, t);
    CHECK(t.wins > 0);                                                                          // allowed, but it does not pay
    CHECK(t.wins * 2 < answer.wins || (t.wins > 0 && t.won / static_cast<float>(t.wins) >= 1.4f * answer.won / static_cast<float>(answer.wins)));
}
void First() {
    const Tally t = Fight(As(FirstTime()), 1, kSlowBuild ? kFights : 1200);                      // near the lower bound, so there have to be enough of them
    Show("the first meeting", t);
    if (!kSlowBuild) CHECK(t.Rate() >= 0.25f && t.Rate() <= 0.4f);
}
// The last phase alone, without a boon. The answer is to go to him while the match is white: whoever treats the gun as something to get out of the way of,
// and whoever only ever presses one button, does not get through.
void GunAlone() {
    Habits human = CoverCount();
    human.eyes = kHuman;
    const Tally sharp = Fight(As(CoverCount()), 1, kFights, 2, false);
    Show("the big gun alone: the answer", sharp);
    for (const Eyes& eyes : {kHuman, Eyes{"25 ticks", 25, 25, 0.0f}, kFirstMeeting}) {
        Habits habits = CoverCount();
        habits.eyes = eyes;
        const Tally t = Fight(As(habits), 1, kFights, 2, false);
        Show(std::string("  ") + eyes.name, t);
        CHECK(t.Rate() >= 0.95f && t.lost / static_cast<float>(t.fights) < 10 && t.misfires >= t.fights);
    }
    CHECK(sharp.wins == sharp.fights && sharp.lost == 0);
    // Nobody gets through it who leaves the gun alone, not even with his health full and seeing everything at once: neither beside him nor by running from it.
    for (const Habits& habits : {IgnoresWhite(CoverCount()), IgnoresWhite(human), NoMechanic(), FleesTheGun(CoverCount()), FleesTheGun(human), StrikesTooSoon(CoverCount()), StrikesTooSoon(human)}) {
        const Tally t = Fight(As(habits), 1, kFights, 2, false);
        Show(std::string("  ") + habits.name, t);
        CHECK(t.wins * 50 <= t.fights && t.endless == 0 && t.misfires == 0);
    }
    struct Trick { const char* name; Command (*bot)(Platform&); float most; };
    for (const Trick& trick : {Trick{"strike hard", OnlyHeavy, 0.2f}, {"strike", OnlyMash, 0.05f}, {"thrust", OnlyThrust, 0.05f}, {"guard", OnlyGuard, 0.05f}, {"dodge", OnlyDodge, 0.05f}}) {
        const Tally t = Fight(Later(trick.bot), 1, kFights, 2, false);
        Show(std::string("  only ") + trick.name, t);
        CHECK(t.Rate() <= trick.most);
    }
}
// Smashing a rack is what the second phase asks for: whoever does it wins more often than whoever lets all three stand, with the eyes of a man at half the
// price. It does not save time.
void RacksPay() {
    for (const Eyes& eyes : {kSharp, kHuman}) for (const int phase : {1, -1}) {
        Habits breaks = CoverCount(), leaves = CoverCount();
        breaks.eyes = leaves.eyes = eyes;
        leaves.racks = false;
        const int fights = kSlowBuild ? 15 : kFights;
        const Tally with = Fight(As(breaks), 1, fights, phase, false), without = Fight(As(leaves), 1, fights, phase, false);
        const std::string what = std::string(phase < 0 ? "whole fight" : "phase 2") + ", no boon, " + eyes.name;
        Show("smashes a rack: " + what, with);
        Show("leaves them", without);
        if (kSlowBuild) continue;
        CHECK(with.racks >= with.fights * 9 / 10 && without.racks * 20 <= without.fights);     // now and then a blow at him meets one
        CHECK(with.wins >= without.wins && with.lost <= 1.1f * without.lost);
        if (phase == 1 && eyes.slowest > 0) CHECK(with.lost <= 0.7f * without.lost);
        CHECK(with.seconds / static_cast<float>(with.fights) <= 1.3f * without.seconds / static_cast<float>(without.fights));
    }
}
// Many more fights than above, only to see that every one of them ends. On these seeds three once did not: he and the player went round a stone for ever.
void Ends(int part) {
    const int each = kSlowBuild ? 10 : 250;
    for (const Eyes& eyes : {kSharp, kHuman}) {
        Habits habits = CoverCount();
        habits.eyes = eyes;
        const Tally t = Fight(As(habits), 70001 + part * 250, 70000 + part * 250 + each);
        CHECK(t.endless == 0);
        if (!kSlowBuild) CHECK(t.Rate() >= 0.9f);
    }
}
void Without() {
    // These fights last five minutes each.
    if (kSlowBuild) { CHECK(Fight(As(NoMechanic()), 1, 60, -1, true, 1200).fights == 60); return; }
    // To the end: a fight that is cut off would count as lost, and with a limit of four minutes half of them would be, which makes him look worse than he is.
    const Tally t = Fight(As(NoMechanic()), 1, kFights, -1, true, 1200), &answer = Answer();
    Show(NoMechanic().name, t);
    CHECK(t.endless <= kFights / 100);
    CHECK(t.Rate() <= 0.1f);                                                                    // DESIGN.md 4.5: of the bosses only he is lost by whoever leaves his mechanic alone
    CHECK(t.wins == 0 || t.won / static_cast<float>(t.wins) >= 1.4f * answer.won / static_cast<float>(answer.wins));
}
// Everything else done right, with the eyes of a man and all the boons of the way: whoever ignores the big gun loses. So does whoever strikes at it as soon as
// he loads it, and gets out of the way of the fire.
void Ignored(Habits (*how)(Habits)) {
    Habits human = CoverCount();
    human.eyes = kHuman;
    const Habits habits = how(human);
    const Tally t = Fight(As(habits), 1, kSlowBuild ? 20 : kFights);
    Show(habits.name, t);
    CHECK(t.wins * 10 <= t.fights && t.endless == 0 && t.misfires * 20 <= t.fights);            // a boon strikes on its own now and then, and into the white
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const std::vector<std::function<void()>> jobs{
        WholeAnswer, [] { PhaseAnswer(0); }, [] { PhaseAnswer(1); }, [] { PhaseAnswer(2); }, [] { Without(0); }, [] { Without(1); }, [] { Without(2); }, Reacting,
        [] { OneTrick("dodge", OnlyDodge); }, [] { OneTrick("guard", OnlyGuard); }, [] { OneTrick("back away", OnlyBack); }, [] { OneTrick("strike", OnlyMash); },
        [] { OneTrick("strike hard", OnlyHeavy); }, [] { OneTrick("thrust", OnlyThrust); }, [] { OneTrick("brace", OnlyBrace); },
        [] { Hug(false); }, [] { Hug(true); }, First, [] { Without(); },
        [] { Rules(); Map(); }, [] { Watched(0); }, [] { Watched(1); }, [] { Watched(2); }, [] { Watched(3); },
        [] { Beat(); Rows(); }, [] { Late(); Unprovoked(); }, Shove, [] { Sign(); Hop(); }, OnFoot, Racks, Phases, Runner, Hiding, BigGun, Sounds, Same,
        ShoveAndOut, EmptyBeat, [] { ReactingToWhite(); EarlyBlow(); EveryShotCounts(); FlashOfTheGun(); }, Stones, GunAlone, RacksPay, [] { Ends(0); }, [] { Ends(1); }, [] { Ends(2); }, [] { Ends(3); },
        [] { Ignored(IgnoresWhite); }, [] { Ignored(FleesTheGun); }, [] { Ignored(StrikesTooSoon); }, OutOfTheEarlyFire};
    for (int job = 0; job < static_cast<int>(jobs.size()); ++job) if (shard.Owns(job)) jobs[static_cast<std::size_t>(job)]();
    return Report("boss_gensai");
}
