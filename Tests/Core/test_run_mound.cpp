// The nameless mound played through, and the bell chased, by the program that plays the game unattended (HataAutoplayBrain) and by one that only
// strikes men down. DESIGN.md 6: whoever only does that is not through in 7200 ticks; whoever leads each of them to his stake wins nine of ten.
// 5.7: whoever goes for the runner and nobody else silences the bell in most fights; whoever stays clear of him hears it. The engine turns a blow
// to whoever is near, and boons set off more than the blade: neither is played here, but it is why the program keeps so far from him.
// The place is the empty ground that the engine makes when a room has no map. What a program can do says nothing about how it feels.
// Shards: 4
#include "../../Source/Hatanashi/Private/HataAutoplayBrain.cpp"
#include "BotsCh2.h"
#include "Chapter3.h"
#include <map>
using namespace room;

namespace {

using Goal = EncounterEvent::Kind;
constexpr Tick kPatience = 7200;
constexpr float kEdge = 11.5f;
const Vec2 kWaysIn[] = {{5, 1.8f}, {5, -1.8f}, {3, 6.4f}, {3, -6.4f}, {8.5f, 2.6f}, {8.5f, -2.6f}, {-1, 8.5f}, {-1, -8.5f}};

enum class Play { Leads, StrikesDown };

struct Room3 {
    Sim s;
    EncounterDirector director;
    std::vector<PointDef> points;
    const RoomDef& room;
    std::vector<std::pair<int, std::string>> coming;
    std::map<Goal, int> told;
    std::set<FighterId> sits;
    bool well = false, raised = false;
    int falls = 0;
    FighterId rings = kNoFighter;

    Room3(const char* id, std::uint64_t seed, float health) : s(seed, 2, HeroIn(Three().content, "ch3", Rank::Samurai), {-8.5f, 0}), room(RoomIn(Three().content, 2, id)) {
        s.edge = kEdge;
        s.world.FindMutable(s.player)->def.maxHealth = s.world.FindMutable(s.player)->health = health;
        for (const Vec2 post : {Vec2{1.5f, 4.2f}, Vec2{1.5f, -4.2f}, Vec2{-4.2f, 3.3f}, Vec2{-4.2f, -3.3f}, Vec2{6.2f, 0}}) s.posts.push_back({post, 0.18f});
        if (room.encounter.kind == EncounterKind::Settle) {
            const Vec2 around[] = {{0.8660254f, 0.5f}, {0, 1}, {-0.8660254f, 0.5f}, {-0.8660254f, -0.5f}, {0, -1}, {0.8660254f, -0.5f}};
            points.push_back({"stand", 0, {-8.5f, 0}, {1, 0}, 1.5f});
            for (int i = 0; i < 7; ++i) points.push_back({"stake", i, i == 6 ? Vec2{10.2f, 0} : around[i] * 5.6f, {-1, 0}, 0.15f});
        } else {
            points.push_back({"bell", 0, {3, 9.5f}, {0, -1}, 1.0f});
        }
        const std::vector<std::string>& group = room.groups[seed % room.groups.size()];
        director.Start(room.encounter, points, group, Three().content.threatCosts, seed);
        CHECK(director.State().running);
        if (!ReplacesPlan(room.encounter.kind)) for (std::size_t i = 0; i < group.size(); ++i) Add(group[i], kWaysIn[i], -1);
    }
    static const EnemyDef& Def(const std::string& id) { for (const EnemyDef& def : Three().enemies) if (def.fighter.id == id) return def; return ch2::Foe(id); }
    void Add(const std::string& id, Vec2 at, int point) {
        const EnemyDef& def = Def(id);
        FighterDef body = def.fighter;
        if (point >= 0) director.Shape(body);
        s.enemies.push_back({s.world.Add(body, Team::Enemy, at, s.Hero().position - at), def, {}});
        if (point >= 0) director.Joined(s.world, s.enemies.back().id, point);
    }
    // As the engine does it: far from his point, or from the hero, and where nobody stands.
    Vec2 WayIn(int point) const {
        const Vec2 from = point >= 0 ? points[static_cast<std::size_t>(point)].at : s.Hero().position;
        Vec2 best;
        float most = -1.0f;
        for (const Vec2 way : kWaysIn) {
            float nearest = 1000.0f;
            for (const Fighter& f : s.world.Fighters()) if (InFight(f)) nearest = std::min(nearest, Length(f.position - way));
            const float score = (nearest > 1.5f ? 1000.0f : 0.0f) + (point >= 0 ? Length(from - way) : std::min(Length(from - way), 9.0f));
            if (score > most) { most = score; best = way; }
        }
        return best;
    }
    void Press(const autoplay::Hands& hands, const KitDef& kit) {
        CombatWorld& world = s.world;
        world.Submit(s.player, {CommandKind::Move, hands.guard ? hands.aim : hands.stick, {}});
        switch (hands.press) {
            case autoplay::Button::None: break;
            case autoplay::Button::Light: world.Submit(s.player, {CommandKind::Attack, hands.aim, kit.light}); break;
            case autoplay::Button::Thrust: world.Submit(s.player, {CommandKind::Attack, hands.aim, kit.thrust}); break;
            case autoplay::Button::Heavy: world.Submit(s.player, {CommandKind::Attack, hands.aim, kit.heavy}); break;
            case autoplay::Button::Dodge: world.Submit(s.player, {CommandKind::Dodge, hands.stick, {}}); break;
        }
        if (hands.guard || hands.brace) { world.Submit(s.player, {hands.brace ? CommandKind::Brace : CommandKind::Guard, hands.aim, {}}); raised = true; }
        else if (raised) { world.Submit(s.player, {CommandKind::ReleaseGuard, {}, {}}); raised = false; }
    }
    void Step(const autoplay::Hands& hands, const KitDef& kit) {
        CombatWorld& world = s.world;
        Press(hands, kit);
        s.tokens.SetCapacity(AttackersAllowed(world, director.Calms() ? -1 : 0));
        for (Actor& a : s.enemies) {
            if (sits.count(a.id)) continue;
            world.Submit(a.id, director.Leads(a.id) ? director.Lead(world, a.id) : ThinkEnemy(a.def, a.memory, world, a.id, s.player, s.tokens, s.rng));
        }
        world.Step(true);
        for (const WorldEvent& e : world.WorldEvents()) falls += e.kind == WorldEventKind::WentDown;
        s.Collide();
        for (const EncounterEvent& e : director.Step(world, s.player)) {
            ++told[e.kind];
            if (e.kind == Goal::Comes) coming.emplace_back(e.point, e.enemies.at(0));
            if (e.kind == Goal::Wave) for (const std::string& id : e.enemies) coming.emplace_back(-1, id);
            if (e.kind == Goal::Settled) { CHECK(world.SitDown(e.who)); sits.insert(e.who); }
            if (e.kind == Goal::Bell) rings = e.who;
            well |= e.kind == Goal::Done && e.well;
        }
        for (; !coming.empty(); coming.erase(coming.begin())) Add(coming.front().second, WayIn(coming.front().first), coming.front().first);
    }
    bool Over() const { return !director.State().running && coming.empty() && std::none_of(s.world.Fighters().begin(), s.world.Fighters().end(), [](const Fighter& f) { return f.team == Team::Enemy && !f.out && f.phase != Phase::Dead; }); }
    autoplay::View See(const KitDef& kit) const {
        autoplay::View view;
        view.world = &s.world;
        view.me = s.player;
        view.kit = &kit;
        // As UHataAutoplay::LookAround measures it: from the middle of the ways in, with rays that end at a post as well as at the wall.
        for (const Vec2 way : kWaysIn) view.centre = view.centre + way * (1.0f / static_cast<float>(std::size(kWaysIn)));
        view.reach.clear();
        for (int i = 0; i < 24; ++i) {
            const float angle = 6.2831853f * static_cast<float>(i) / 24.0f;
            const Vec2 ray{std::cos(angle), std::sin(angle)};
            const float ahead = Dot(view.centre, ray);
            float far = std::sqrt(ahead * ahead + kEdge * kEdge - Dot(view.centre, view.centre)) - ahead;
            for (const Post& post : s.posts) {
                const Vec2 to = post.at - view.centre;
                const float along = Dot(to, ray), beside = Length(to - ray * along), thick = post.radius + 0.35f;
                if (along > 0.0f && beside < thick) far = std::min(far, along - std::sqrt(thick * thick - beside * beside) + 0.3f);
            }
            view.reach.push_back(std::max(2.5f, far));
        }
        for (const Post& post : s.posts) view.posts.push_back({post.at, post.radius});
        return view;
    }
};

struct Tally3 { int fights = 0, won = 0, lost = 0, open = 0, falls = 0, seated = 0; long ticks = 0; float health = 0.0f; };

void Mound(Play play, std::uint64_t seed, float health, Tally3& tally) {
    Room3 r("room_ch3_nameless_mound", seed, health);
    const KitDef& kit = *KitFor(Data().kits, Rank::Samurai);
    Tick tick = 0;
    for (; tick < kPatience && !r.Over() && InFight(r.s.Hero()); ++tick) {
        autoplay::View view = r.See(kit);
        if (play == Play::Leads) for (const Fighter& f : r.s.world.Fighters()) if (const int point = r.director.PointOf(f.id); point >= 0) view.led.push_back({f.id, r.points[static_cast<std::size_t>(point)].at, r.room.encounter.radius});
        r.Step(autoplay::Fight(view), kit);
    }
    ++tally.fights;
    tally.won += r.Over() && InFight(r.s.Hero());
    tally.lost += !InFight(r.s.Hero());
    tally.open += tick == kPatience;
    tally.falls += r.falls;
    tally.seated += r.told[Goal::Settled];
    tally.ticks += tick;
    tally.health += health - std::max(0.0f, r.s.Hero().health);
    if (r.Over()) CHECK(r.well && r.told[Goal::Settled] == 6 && r.told[Goal::Comes] == 6 && r.told[Goal::Done] == 1);
}
void Tell(const char* who, const Tally3& t) {
    std::printf("  %s: %d fights, won %d, died in %d, not through in two minutes %d; on average %.0f s, %.1f of six sit, %.1f times down, %.0f health lost\n", who, t.fights, t.won, t.lost, t.open,
        static_cast<double>(t.ticks) / t.fights / 60.0, static_cast<double>(t.seated) / t.fights, static_cast<double>(t.falls) / t.fights, static_cast<double>(t.health / static_cast<float>(t.fights)));
}

// The guards of the outer gallery stand there, and one man runs. The program goes for him, or it lets him run and strikes at the others
// only while he is far away. A ball that one of his own fires can fell him as well: that is counted, and it is nobody's fault.
struct Bells { int fights = 0, silent = 0, rung = 0, byHim = 0, byHero = 0, won = 0, lost = 0; long ticks = 0; };
void Bell(bool chases, std::uint64_t seed, Bells& tally) {
    Room3 r("room_ch3_ledger_outer", seed, 400.0f);
    const KitDef& kit = *KitFor(Data().kits, Rank::Samurai);
    Tick tick = 0, over = 0;
    FighterId runner = kNoFighter;
    for (; tick < kPatience && !r.Over() && InFight(r.s.Hero()); ++tick) {
        autoplay::View view = r.See(kit);
        for (const Fighter& f : r.s.world.Fighters()) if (r.director.Leads(f.id)) runner = (chases ? view.first : view.spared) = f.id;
        r.Step(autoplay::Fight(view), kit);
        if (!over && r.well) for (const CombatEvent& e : r.s.world.Events()) if (e.target == runner && e.attacker == r.s.player && e.damage > 0.0f) { ++tally.byHero; break; }
        if (!over && r.told[Goal::Done]) over = tick;
    }
    ++tally.fights;
    tally.silent += r.well;
    tally.rung += r.told[Goal::Bell];
    tally.byHim += r.rings != kNoFighter;
    tally.won += r.Over();
    tally.lost += !InFight(r.s.Hero());
    tally.ticks += over;
    CHECK(r.told[Goal::Done] <= 1 && r.told[Goal::Bell] == r.told[Goal::Wave] && (!r.told[Goal::Bell] || !r.well));
}
void Tell(const char* who, const Bells& t) { std::printf("  %s: %d fights, the bell silent in %d (he fell by the hero's hand in %d), rung in %d (by himself in %d) after %.1f s on average; won %d, died in %d\n", who, t.fights, t.silent, t.byHero, t.rung, t.byHim, static_cast<double>(t.ticks) / t.fights / 60.0, t.won, t.lost); }

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int seeds = argc >= 4 ? std::atoi(argv[3]) : 40;
    Tally3 leads, down;
    for (int seed = 1; seed <= seeds; ++seed) if (shard.Owns(seed)) Mound(Play::Leads, static_cast<std::uint64_t>(seed), 120.0f, leads);
    for (int seed = 1; seed <= seeds / 2; ++seed) if (shard.Owns(seed)) Mound(Play::StrikesDown, static_cast<std::uint64_t>(seed), 100000.0f, down);
    if (leads.fights) Tell("leads them to their stakes", leads);
    if (down.fights) Tell("only strikes them down, and cannot die", down);
    Bells stops, lets;
    for (int seed = 1; seed <= seeds; ++seed) if (shard.Owns(seed)) { Bell(true, static_cast<std::uint64_t>(seed), stops); Bell(false, static_cast<std::uint64_t>(seed), lets); }
    if (stops.fights) { Tell("goes for the runner", stops); Tell("lets him run", lets); }
    CHECK(leads.won * 10 >= leads.fights * 9);
    CHECK(down.won == 0);
    // Measured over 120 seeds with the brains of chapter 3 and without them: the first silences it in 119 and 120, the second hears it in 120 and 120.
    CHECK(stops.silent * 5 >= stops.fights * 4);
    CHECK(lets.rung * 10 >= lets.fights * 9 && lets.byHero == 0);
    return Report("run_mound");
}
