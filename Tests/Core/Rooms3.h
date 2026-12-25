#pragma once
// The rooms of chapter 3 as they stand in the game: SourceArt/rooms/room_ch3_*.json, the file from which the map is built. Unlike the drawings in
// BotsCh3.h they have their real walls (the outline "walk", which may turn corners), everything one cannot walk through, the shelves that a blade cuts
// down, the places to hide, the bell, the stakes, the start and the markers in their order. Whoever is named first in a group stands on the first marker;
// whoever comes later comes by the way in that the engine would choose (AHataArena::WayIn). Brains know nothing of walls and walk straight at the player;
// whoever is held up for a third of a second goes round the corner, as in the engine. Metres; the middle of "fight" is the origin.
#include "BoonsCh3.h"
#include <array>

namespace built {
using namespace room;

struct Ground : ch3::Plan {
    std::string id;
    std::vector<Vec2> walls;                                          // the outline, a closed line
    std::vector<Vec2> corners;                                        // where a way round something may turn: inside, next to every corner that juts into the room
    std::vector<std::vector<float>> far;                              // from corner to corner on foot
};

// ---- Walls -------------------------------------------------------------------------------------------------------------------------------

inline Vec2 NearestOn(Vec2 a, Vec2 b, Vec2 at) {
    const Vec2 along = b - a;
    const float whole = Dot(along, along), share = whole > 0.0f ? std::clamp(Dot(at - a, along) / whole, 0.0f, 1.0f) : 0.0f;
    return a + along * share;
}
inline float Cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline bool Inside(const std::vector<Vec2>& walls, Vec2 at) {
    bool in = false;
    for (std::size_t i = 0, j = walls.size() - 1; i < walls.size(); j = i++)
        if ((walls[i].y > at.y) != (walls[j].y > at.y) && at.x < (walls[j].x - walls[i].x) * (at.y - walls[i].y) / (walls[j].y - walls[i].y) + walls[i].x) in = !in;
    return in;
}
// The place next to `at` where a body of this size fits between the walls.
inline Vec2 Held(const std::vector<Vec2>& walls, Vec2 at, float radius) {
    for (int again = 0; again < 4; ++again) {
        Vec2 nearest, along;
        float least = 1e9f;
        for (std::size_t i = 0, j = walls.size() - 1; i < walls.size(); j = i++) if (const Vec2 on = NearestOn(walls[j], walls[i], at); Length(at - on) < least) { least = Length(at - on); nearest = on; along = walls[i] - walls[j]; }
        const bool in = Inside(walls, at);
        if (in && least >= radius - 0.001f) return at;
        Vec2 inward = Side(Normalized(along));
        if (!Inside(walls, nearest + inward * 0.02f)) inward = inward * -1.0f;
        if (in && least > 0.01f) inward = Normalized(at - nearest);
        at = nearest + inward * radius;
    }
    return at;
}
// Whether one can walk straight from here to there.
inline bool Free(const std::vector<Vec2>& walls, Vec2 from, Vec2 to) {
    for (std::size_t i = 0, j = walls.size() - 1; i < walls.size(); j = i++) {
        const Vec2 a = walls[j], b = walls[i], way = to - from, wall = b - a;
        if ((Cross(way, a - from) > 0) != (Cross(way, b - from) > 0) && (Cross(wall, from - a) > 0) != (Cross(wall, to - a) > 0)) return false;
    }
    return true;
}
// The first corner on the shortest way from here to there; `to` itself when nothing is between.
inline Vec2 WayTo(const Ground& g, Vec2 from, Vec2 to) {
    if (g.corners.empty() || Free(g.walls, from, to)) return to;
    Vec2 best = to;
    float least = 1e9f;
    for (std::size_t i = 0; i < g.corners.size(); ++i) {
        if (Length(g.corners[i] - from) < 0.4f || !Free(g.walls, from, g.corners[i])) continue;
        for (std::size_t j = 0; j < g.corners.size(); ++j) if (Free(g.walls, g.corners[j], to)) if (const float whole = Length(g.corners[i] - from) + g.far[i][j] + Length(to - g.corners[j]); whole < least) { least = whole; best = g.corners[i]; }
    }
    return best;
}

// ---- Reading a room -----------------------------------------------------------------------------------------------------------------------

inline Ground Read(const std::string& id) {
    using career::MeshNamed;
    Ground g;
    g.id = id;
    g.built = true;
    const JsonValue json = Parse(career::TextOf(career::RoomFolder() / (id + ".json")));
    const auto pair = [](const JsonValue& at) { return Vec2{static_cast<float>(at.array.at(0).number), static_cast<float>(at.array.at(1).number)}; };
    const auto number = [](const JsonValue& of, std::string_view key, float otherwise) { const JsonValue* v = of.Find(key); return v && v->kind == JsonValue::Kind::Number ? static_cast<float>(v->number) : otherwise; };
    const auto list = [](const JsonValue& of, std::string_view key) -> const std::vector<JsonValue>& { static const std::vector<JsonValue> none; const JsonValue* v = of.Find(key); return v ? v->array : none; };
    const Vec2 middle = pair(*json.Find("fight"));
    for (const JsonValue& one : list(json, "walk")) g.walls.push_back(pair(one) - middle);
    CHECK(g.walls.size() >= 4);
    for (const Vec2 at : g.walls) g.edge = std::max(g.edge, Length(at));
    const auto stands = [&](Vec2 at, float radius) { return Inside(g.walls, at) || Length(Held(g.walls, at, 0.0f) - at) < radius + 0.4f; };
    const auto post = [&](Vec2 at, float radius) { if (stands(at, radius)) g.posts.push_back({at, radius}); };

    // Every mesh with several uprights says where they are.
    static const std::map<std::string, std::vector<std::array<float, 3>>> uprights = [] {
        std::map<std::string, std::vector<std::array<float, 3>>> read;
        for (const auto& kit : std::filesystem::directory_iterator(career::RoomFolder() / "kits")) if (kit.path().extension() == ".json") {
            const JsonValue all = Parse(career::TextOf(kit.path()));
            for (const auto& [name, mesh] : all.object) if (const JsonValue* posts = mesh.Find("posts")) for (const JsonValue& p : posts->array) read[name].push_back({static_cast<float>(p.array.at(0).number), static_cast<float>(p.array.at(1).number), static_cast<float>(p.array.at(2).number)});
        }
        return read;
    }();
    for (const JsonValue& thing : list(json, "things")) {
        const Vec2 at = pair(*thing.Find("at")) - middle;
        const std::string& name = thing.Find("m")->string;
        Vec2 size{1, 1};
        if (const JsonValue* s = thing.Find("s")) size = s->kind == JsonValue::Kind::Array ? pair(*s) : Vec2{static_cast<float>(s->number), static_cast<float>(s->number)};
        const float turn = (thing.Find("face") ? number(thing, "face", 0) - 90.0f : number(thing, "yaw", 0)) * 3.14159265f / 180.0f;
        const Vec2 ahead{std::cos(turn), std::sin(turn)};
        if (const JsonValue* cover = thing.Find("cover")) {
            const JsonValue* tag = thing.Find("tag");
            if (tag && tag->string == "shelf") { g.shelves.push_back(at); continue; }
            const career::Footprint* mesh = MeshNamed(name);
            g.unknown += !mesh;
            const career::Footprint print = mesh ? *mesh : career::Footprint{{0, 0}, {career::kBundle, career::kBundle}};
            const Vec2 off{print.middle.x * size.x, print.middle.y * size.y};
            g.covers.push_back({at + ahead * off.x + Side(ahead) * off.y, number(thing, "r", std::max(print.half.x * size.x, print.half.y * size.y)), static_cast<int>(cover->number)});
        } else if (const float radius = number(thing, "post", 0); radius > 0) {
            const std::vector<std::array<float, 3>>* many = nullptr;
            for (const std::string& known : {name, "SM_" + name, "SM_" + name + "_A", "SM_Room" + name + "_A", "SM_Room" + name}) if (const auto found = uprights.find(known); found != uprights.end()) { many = &found->second; break; }
            if (many && many->size() > 1 && !thing.Find("pitch") && !thing.Find("roll")) for (const auto& [x, y, r] : *many) post(at + ahead * (x * size.x) + Side(ahead) * (-y * size.y), r * std::max(size.x, size.y));
            else post(at, radius * std::max(size.x, size.y));
        }
    }
    for (const JsonValue& one : list(json, "people")) if (const float radius = number(one, "post", 0); radius > 0) post(pair(*one.Find("at")) - middle, radius);
    for (const JsonValue& row : list(json, "rows")) {
        const JsonValue *posts = row.Find("post"), *solid = row.Find("solid");
        if ((posts && !posts->boolean) || (solid && !solid->boolean)) continue;
        const std::vector<JsonValue>& points = list(row, "pts");
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            const Vec2 from = pair(points[i]), way = pair(points[i + 1]) - from;
            const int count = std::max(1, static_cast<int>(std::lround(Length(way) / number(row, "step", 1))));
            for (int k = 0; k < count; ++k) post(from + way * ((static_cast<float>(k) + 0.5f) / static_cast<float>(count)) - middle, 0.35f);
        }
    }
    const JsonValue& markers = *json.Find("markers");
    g.start = pair(*markers.Find("start")) - middle;
    for (const JsonValue& one : list(markers, "enemies")) g.spawns.push_back(pair(one) - middle);
    for (const JsonValue& one : list(markers, "points")) g.points.push_back({one.Find("id")->string, static_cast<int>(number(one, "order", 0)), pair(*one.Find("at")) - middle, {-1, 0}, number(one, "r", 0.9f)});
    std::stable_sort(g.points.begin(), g.points.end(), [](const PointDef& a, const PointDef& b) { return a.id != b.id ? a.id < b.id : a.order < b.order; });       // as the engine sorts them

    // The way down to the mound is a walk of 37 steps and no fight: here he stands below already, where the ground lets him fall.
    if (std::any_of(g.points.begin(), g.points.end(), [](const PointDef& p) { return p.id == "pace"; })) {
        for (const PointDef& p : g.points) if (p.id == "stand") g.start = p.at;
        std::erase_if(g.points, [](const PointDef& p) { return p.id == "pace"; });
    }

    // The corners that jut into the room, half a metre away from the wall.
    const std::size_t n = g.walls.size();
    for (std::size_t i = 0; i < n; ++i) {
        const Vec2 before = Normalized(g.walls[(i + n - 1) % n] - g.walls[i]), after = Normalized(g.walls[(i + 1) % n] - g.walls[i]), between = Normalized(before + after);
        if (Length(before + after) < 0.05f || Inside(g.walls, g.walls[i] + between * 0.05f)) continue;             // straight on, or a corner that one stands in
        g.corners.push_back(Held(g.walls, g.walls[i] - between * 0.7f, 0.45f));
    }
    const std::size_t m = g.corners.size();
    g.far.assign(m, std::vector<float>(m, 1e6f));
    for (std::size_t i = 0; i < m; ++i) for (std::size_t j = 0; j < m; ++j) if (i == j) g.far[i][j] = 0; else if (Free(g.walls, g.corners[i], g.corners[j])) g.far[i][j] = Length(g.corners[i] - g.corners[j]);
    for (std::size_t k = 0; k < m; ++k) for (std::size_t i = 0; i < m; ++i) for (std::size_t j = 0; j < m; ++j) g.far[i][j] = std::min(g.far[i][j], g.far[i][k] + g.far[k][j]);
    return g;
}
inline const Ground& GroundOf(const std::string& id) {
    static std::map<std::string, Ground> all;
    if (const auto known = all.find(id); known != all.end()) return known->second;
    return all[id] = Read(id);
}

// ---- A fight there --------------------------------------------------------------------------------------------------------------------------

struct Field : Sim {
    const Ground& ground;
    std::size_t taken = 0;                                            // markers of those who stand there from the beginning
    Field(const Ground& where, std::uint64_t seed, const FighterDef& hero, int attackers) : Sim(seed, attackers, hero, where.start), ground(where) {
        edge = where.edge;
        posts = where.posts;
        world.SetPoints(where.points);
        for (const career::Stone& stone : where.covers) ch2::PutCover(*this, stone.at, stone.radius, stone.hits);
        for (const Vec2 at : where.shelves) { PropDef shelf = ch3::Shelf(at); shelf.radius = 0.9f; posts.push_back({at, shelf.radius * 0.8f}); world.AddProp(shelf); }
    }
    // AHataArena::WayIn: a marker on which nobody stands, up to nine metres from him, or as far from the point as it can be.
    Vec2 WayIn(const PointDef* his = nullptr) const {
        const Vec2 from = his ? his->at : Hero().position;
        Vec2 best = from + Vec2{8, 0};
        float most = -1.0f;
        for (const Vec2 at : ground.spawns) {
            float nearest = 1000.0f;
            for (const Fighter& f : world.Fighters()) if (InFight(f)) nearest = std::min(nearest, Length(f.position - at));
            const float score = (nearest > 1.5f ? 1.0e6f : 0.0f) + (his ? Length(from - at) : std::min(Length(from - at), 9.0f)) + std::min(nearest, 3.0f) * 0.1f;
            if (score > most) { most = score; best = at; }
        }
        return best;
    }
    FighterId Join(const std::string& id, Vec2 at, float health = 1.0f, float posture = 1.0f, const std::function<void(FighterDef&)>& shape = nullptr) {
        EnemyDef def = ch3::Foe(id);
        def.fighter.maxHealth *= health; def.fighter.maxPosture *= posture;
        FighterDef body = def.fighter;
        if (shape) shape(body);
        enemies.push_back({world.Add(body, Team::Enemy, at, Hero().position - at), def, {}});
        return enemies.back().id;
    }
    FighterId Stand(const std::string& id, float health = 1.0f, float posture = 1.0f) { return Join(id, ground.spawns[taken++ % ground.spawns.size()], health, posture); }

    // What the engine does in one step. `leads`: whom something other than his brain moves, and where to.
    using Leads = std::function<bool(FighterId, Command&, Vec2&)>;
    void Advance(const Command& hero, const Leads& leads = nullptr) {
        LandPots();
        world.Submit(player, hero);
        aims_.resize(world.Fighters().size());
        for (const Fighter& f : world.Fighters()) aims_[Index(f.id)] = Hero().position;
        for (Actor& a : enemies) {
            Command c;
            if (leads && leads(a.id, c, aims_[Index(a.id)])) world.Submit(a.id, c);
            else world.Submit(a.id, ThinkEnemy(a.def, a.memory, world, a.id, player, tokens, rng));
        }
        if (const Fighter* foe = Nearest(*this, [](const Fighter& f) { return !f.unseen; })) aims_[Index(player)] = foe->position;
        world.Step(false);
        MoveAll();
        Collide();
        for (const WorldEvent& e : world.WorldEvents()) if (e.kind == WorldEventKind::PropBroken) std::erase_if(posts, [&](const Post& post) { return Length(post.at - e.at) < 0.01f; });
    }

private:
    struct Way { Vec2 before, node; int held = 0; bool round = false; };
    static std::size_t Index(FighterId id) { return static_cast<std::size_t>(id); }
    void LandPots() {
        std::vector<std::pair<PropId, Vec2>> landed;
        for (const Prop& p : world.Props()) if (p.def.kind == PropKind::Pot && p.lands > world.Now()) if (const Vec2 next = p.position + p.velocity * kFixedDt; !Inside(ground.walls, next)) landed.push_back({p.id, Held(ground.walls, next, 0.2f)});
        for (const auto& [id, at] : landed) world.LandProp(id, at);
        std::vector<ProjectileId> gone;
        for (const Projectile& p : world.Projectiles()) if (!Inside(ground.walls, p.position)) gone.push_back(p.id);
        for (const ProjectileId id : gone) world.RemoveProjectile(id);
    }
    // AHataArena::MoveAll with AroundCorners and WasHeldUp. A person sees the corner sooner than after a third of a second.
    void MoveAll() {
        ways_.resize(world.Fighters().size());
        for (std::size_t i = 0; i < world.Fighters().size(); ++i) {
            const Fighter& f = world.Fighters()[i];
            Way& way = ways_[i];
            Vec2 step = f.desiredVelocity * kFixedDt;
            const float length = Length(step);
            if (length < 1.0e-6f) continue;
            const Vec2 aim = aims_[i], toward = Normalized(aim - f.position);
            const bool walks = f.phase == Phase::Idle, thither = Dot(step, toward) > 0.3f * length;
            if (walks && way.round) {
                if (!thither || Free(ground.walls, f.position, aim)) way.round = false;
                else { if (Length(way.node - f.position) < 0.5f) way.node = WayTo(ground, f.position, aim); step = Normalized(way.node - f.position) * length; }
            }
            const Vec2 from = f.position, to = Held(ground.walls, from + step, f.def.radius);
            world.SetTransform(f.id, to, f.facing);
            if (!walks || way.round) continue;
            const bool stopped = Dot(from - way.before, Normalized(step)) < length * 0.3f;                              // since the last time, with everything that pushed him
            way.before = from;
            way.held = stopped ? way.held + 1 : std::max(0, way.held - 2);
            if (way.held < (f.id == player ? 10 : 20) || !thither || Length(aim - f.position) < 1.8f || Free(ground.walls, f.position, aim)) continue;
            way.held = 0; way.round = true; way.node = WayTo(ground, f.position, aim);
        }
    }
    void Collide() {
        Sim::Collide();
        for (std::size_t i = 0; i < world.Fighters().size(); ++i) if (const Fighter& f = world.Fighters()[i]; f.phase != Phase::Dead) if (const Vec2 at = Held(ground.walls, f.position, f.def.radius); Length(at - f.position) > 0.001f) world.SetTransform(f.id, at, f.facing);
    }
    std::vector<Vec2> aims_;
    std::vector<Way> ways_;
};

// What the room asks for beside the fight, as the hands learn of it: the man who runs for the bell, and those who have a stake of their own.
struct Goal {
    struct Led { FighterId who; Vec2 to; float radius; };
    FighterId runner = kNoFighter;
    std::vector<Led> led;
};
constexpr int kEndless = 5 * 60 * 60;

struct Fought {
    bool won = false, endless = false, came = false, well = false;    // came: somebody was there to fight; well: as the encounter wanted it
    int ticks = 0, parried = 0;
    float lost = 0;
    std::string killer;                                               // the enemy of whom he died
    std::map<std::string, float> hurt;                                // health lost to each kind
};

// A whole room. Hands are called with the field; whoever wants to know what the room asks for has a function Hears(const Goal&).
template <class Hands>
Fought FightRoom(const Ground& ground, const RoomDef* room, const FightPlan& plan, const std::vector<std::string>& group, const FighterDef& hero, BoonEffects* boons, Hands& hands, std::uint64_t seed) {
    Fought out;
    Rng rng(seed);
    Field s(ground, rng.Next(), hero, AttackersAllowed(CombatWorld(), plan.extraAttackers));
    EncounterDirector encounter;
    if (room) encounter.Start(room->encounter, ground.points, group, Three().content.threatCosts, rng.Next());
    const bool asked = encounter.State().running;
    if (!asked || !ReplacesPlan(room->encounter.kind)) for (std::size_t i = 0; i < plan.enemies.size(); ++i) { const bool knows = static_cast<int>(i) == plan.veteran; s.Stand(plan.enemies[i], knows ? plan.veteranHealth : 1.0f, knows ? plan.veteranPosture : 1.0f); }
    if (boons) boons->EnterRoom(s.world, s.player);
    const float before = s.Hero().health;
    std::string lastBlow = plan.enemies.empty() ? std::string() : plan.enemies.front();
    std::vector<std::pair<int, std::string>> coming;
    std::set<FighterId> sits;
    std::size_t wave = 0;
    Tick quiet = 0;
    career::GetsLoose loose;
    const auto still = [&] { return std::any_of(s.world.Fighters().begin(), s.world.Fighters().end(), [](const Fighter& f) { return f.team == Team::Enemy && f.phase != Phase::Dead && !f.out; }); };        // whoever lies on the ground may get up again
    const Field::Leads leads = [&](FighterId id, Command& c, Vec2& aim) {
        if (sits.count(id)) { c = {}; return true; }
        if (!encounter.Leads(id)) return false;
        c = encounter.Lead(s.world, id);
        if (const int point = encounter.PointOf(id); point >= 0) aim = ground.points[static_cast<std::size_t>(point)].at;
        return true;
    };
    while (s.Hero().phase != Phase::Dead) {
        if (!encounter.State().running && coming.empty() && wave < plan.waves.size() && Living(s) <= plan.waves[wave].whenLeft && ++quiet > plan.waves[wave].after) { for (const std::string& id : plan.waves[wave].enemies) s.Join(id, s.WayIn()); ++wave; quiet = 0; }
        if (!encounter.State().running && coming.empty() && wave == plan.waves.size() && !still()) break;
        s.tokens.SetCapacity(AttackersAllowed(s.world, plan.extraAttackers + (asked && encounter.Calms() ? -1 : 0)));
        if constexpr (requires { hands.Hears(Goal()); }) {
            Goal goal;
            if (asked) for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) {
                if (encounter.Leads(f.id)) goal.runner = f.id;
                else if (const int point = encounter.PointOf(f.id); point >= 0) goal.led.push_back({f.id, ground.points[static_cast<std::size_t>(point)].at, room->encounter.radius});
            }
            hands.Hears(goal);
        }
        s.Advance(loose(s, hands(s)), leads);
        out.came = out.came || Living(s) > 0;
        for (const CombatEvent& e : s.world.Events()) {
            out.parried += e.target == s.player && e.outcome == HitOutcome::Parried;
            if (e.target != s.player || e.damage <= 0 || e.attacker == kNoFighter || e.attacker == s.player) continue;
            lastBlow = s.world.Find(e.attacker)->def.id;
            out.hurt[lastBlow] += e.damage;
        }
        if (asked) for (const EncounterEvent& e : encounter.Step(s.world, s.player)) {
            if (e.kind == EncounterEvent::Kind::Comes) coming.emplace_back(e.point, e.enemies.at(0));
            if (e.kind == EncounterEvent::Kind::Wave) for (const std::string& id : e.enemies) s.Join(id, s.WayIn());
            if (e.kind == EncounterEvent::Kind::Settled && s.world.SitDown(e.who)) sits.insert(e.who);
            if (e.kind == EncounterEvent::Kind::Done) out.well = e.well;
        }
        for (; !coming.empty(); coming.erase(coming.begin())) {
            const auto& [point, id] = coming.front();
            const bool his = point >= 0 && point < static_cast<int>(ground.points.size());
            const FighterId who = s.Join(id, s.WayIn(his ? &ground.points[static_cast<std::size_t>(point)] : nullptr), 1.0f, 1.0f, [&](FighterDef& body) { if (his) encounter.Shape(body); });
            if (his) encounter.Joined(s.world, who, point);
        }
        if (++out.ticks > kEndless) { out.endless = true; break; }
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost = before - s.Hero().health;
    if (!out.won) out.killer = lastBlow;
    return out;
}

// ---- Groups ---------------------------------------------------------------------------------------------------------------------------------

// Every fight that somebody can meet: each group of a room in that room, and each of the deck in every room that takes groups of the deck, has the ground for it and
// comes at a depth at which it is neither too dear nor too cheap (DrawGroup and the doors have the rules). group: as RunState::group has it.
struct Meeting { const RoomDef* room; int group; const std::vector<std::string>* ids; bool own; };
inline std::vector<Meeting> Meetings() {
    const RunContent& content = Three().content;
    const ChapterDef& chapter = content.chapters.at(2);
    std::vector<Meeting> all;
    for (const RoomDef& room : chapter.rooms) {
        const int own = static_cast<int>(room.groups.size());
        for (int g = 0; g < own; ++g) all.push_back({&room, g, &room.groups[static_cast<std::size_t>(g)], true});
        if ((room.kind != RoomKind::Combat && room.kind != RoomKind::Story) || own == 0) continue;
        const bool roams = room.kind == RoomKind::Combat;             // once he knows it, a plain fight comes anywhere in its half of the chapter
        const int half = chapter.halfDepth, from = !roams ? room.depthMin : room.depthMin <= half ? 1 : half + 1, to = !roams ? room.depthMax : room.depthMin > half ? chapter.roomsBeforeBoss : std::max(half, room.depthMax);
        for (std::size_t g = 0; g < chapter.deck.size(); ++g) {
            const std::vector<std::string>& ids = chapter.deck[g];
            int cost = 0;
            for (const std::string& id : ids) for (const auto& [who, one] : content.threatCosts) if (who == id) cost += one;
            const bool fits = std::all_of(content.needsGround.begin(), content.needsGround.end(), [&](const auto& need) { return !moon::Has(ids, need.first) || moon::Has(room.ground, need.second); });
            bool comes = false;
            for (int depth = from; depth <= to; ++depth) { const int budget = chapter.budgets.at(static_cast<std::size_t>(depth - 1)); comes = comes || (cost <= budget && cost >= budget - 3); }
            if (fits && comes) all.push_back({&room, own + static_cast<int>(g), &ids, false});
        }
    }
    return all;
}
// As it begins without a risk and without anybody who knows him.
inline FightPlan PlanFor(const Meeting& m) {
    FightPlan plan;
    const std::size_t alone = static_cast<std::size_t>(std::max(m.room->alone, 0)), first = alone > 0 ? 1 : m.ids->size();
    plan.enemies.assign(m.ids->begin(), m.ids->begin() + static_cast<std::ptrdiff_t>(first));
    for (std::size_t i = first; i < alone; ++i) plan.waves.push_back({{(*m.ids)[i]}, 0, 0});
    if (alone > 0) plan.waves.push_back({{m.ids->begin() + static_cast<std::ptrdiff_t>(alone), m.ids->end()}, 0, 0});
    return plan;
}
inline std::string NameOf(const Meeting& m) { return m.room->id.substr(9) + (m.own ? " " + std::to_string(m.group + 1) : " deck " + std::to_string(m.group - static_cast<int>(m.room->groups.size()) + 1)); }

}  // namespace built
