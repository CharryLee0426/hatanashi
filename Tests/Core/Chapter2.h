#pragma once
// Plays the whole of chapter 2 without the engine: ferry, the choice before the first door, nine rooms, the shop, the fire, Gensai, death and
// the next run, until the chapter is cleared. The rooms are the plans below, made from DESIGN.md 5.1; as soon as SourceArt/rooms has the room
// itself, that one is read instead. The player is a program with a level of skill. What he knows about an enemy, and how a person's time
// follows from a program's, are assumptions and stand here as numbers. A program is not a player: all this is a model. It compares rooms,
// groups and boons with each other and shows where runs end; how hard the chapter is for a person, and how it feels, it cannot tell.
#include "BotsCh2.h"
#include "BotsGensai.h"
#include <array>
#include <filesystem>

namespace career {
using namespace room;

inline bool Has(const std::vector<std::string>& items, std::string_view item) { return std::find(items.begin(), items.end(), item) != items.end(); }
inline const ChapterDef& Second() { return Both().chapters.at(1); }

// ---- The rooms -------------------------------------------------------------------------------------------------------------------------
// The player comes in from -x and the way out lies at +x. Metres.

struct Stone { Vec2 at; float radius; int hits; };                   // a cover; hits 0 = no ball breaks it
struct Place {
    float edge = 10.0f;
    Vec2 start{-8.5f, 0};
    std::vector<Stone> covers;
    std::vector<Post> posts;                                          // too thin to hide behind
    std::vector<Vec2> kegs, spawns;
    std::vector<PointDef> points;
    bool built = false;                                               // read from the room of the game
    int unknown = 0;                                                  // covers whose mesh nobody knows: they count as big as a bundle
};

constexpr float kBundle = 0.9f, kStack = 1.1f, kKiln = 1.8f;
constexpr int kBundleHits = 6;

inline std::vector<Vec2> Ring(float edge) {
    std::vector<Vec2> at{{6.5f, 0}, {5, 4.5f}, {5, -4.5f}, {1, 7.5f}, {1, -7.5f}, {8.5f, 2.5f}, {8.5f, -2.5f}, {-3, 8}};
    for (Vec2& one : at) one = one * (edge / 10.0f);
    return at;
}
inline std::vector<PointDef> Doors(float edge) {                      // five houses round the square, and a stack of wood beside each
    std::vector<PointDef> points;
    const Vec2 ways[] = {{-0.35f, 0.94f}, {0.4f, 0.92f}, {0.95f, 0.3f}, {0.4f, -0.92f}, {-0.35f, -0.94f}};
    int order = 0;
    for (const Vec2 way : ways) {
        points.push_back({"door", order, way * (edge - 1.2f), way * -1.0f, 1.6f});
        points.push_back({"stack", order++, way * (edge - 2.5f) + Side(way) * 2.2f, way, 0.8f});
    }
    return points;
}

// What DESIGN.md 5.1, 5.7 and 2.3 say about each room, put into numbers.
inline Place Plan(const std::string& id) {
    static const std::map<std::string, float> across = {{"march_road", 18}, {"drill_yard", 20}, {"lime_slope", 20}, {"kiln_row", 20}, {"saltpeter_shed", 18}, {"cart_pass", 20}, {"copy_house", 16}, {"powder_store", 18},
        {"bundle_trench", 22}, {"range", 24}, {"night_ford", 20}, {"cedar_pass", 18}, {"sugino_gate", 18}, {"sugino", 22}};
    const std::string name = id.substr(std::string("room_ch2_").size());
    Place place;
    const auto found = across.find(name);
    CHECK(found != across.end());
    if (found != across.end()) place.edge = found->second / 2;
    place.start = {1.5f - place.edge, 0};
    place.spawns = Ring(place.edge);
    const auto stone = [&](float x, float y, float radius) { place.covers.push_back({{x, y}, radius, 0}); };
    const auto bundle = [&](float x, float y) { place.covers.push_back({{x, y}, kBundle, kBundleHits}); };
    if (name == "lime_slope") { stone(-3, 3.4f, kStack); stone(1.5f, -2.8f, kStack); stone(3.8f, 3, kStack); stone(-3.5f, -5, kStack); bundle(6, -5); }
    if (name == "kiln_row") { stone(-1.5f, 4.6f, kKiln); stone(2.6f, -4.4f, kKiln); stone(-4.4f, -3.2f, kKiln); }
    if (name == "saltpeter_shed") { stone(-2.5f, 3, kStack); stone(3, 3.6f, kStack); stone(0.5f, -3.6f, kStack); place.kegs = {{5.2f, -2.6f}, {-4.5f, -4}}; }
    if (name == "cart_pass") { stone(0.5f, 3.4f, 1.5f); stone(1, -3.4f, 1.5f); bundle(5.8f, 4.6f); }
    if (name == "copy_house") for (const float x : {-2.7f, 2.7f}) for (const float y : {-2.7f, 2.7f}) place.posts.push_back({{x, y}, 0.2f});
    if (name == "powder_store") { place.kegs = {{-1.5f, 2.2f}, {2, -2.2f}, {4.2f, 3.4f}, {-4, -3.6f}}; stone(1.2f, 4.8f, kStack); stone(-1.2f, -4.8f, kStack); bundle(5, 0); }
    if (name == "bundle_trench") { for (const float y : {-5.2f, 0.0f, 5.2f}) { bundle(-3, y); bundle(3.6f, y); } stone(0.4f, 8, kStack); stone(0.4f, -8, kStack); }
    if (name == "range") {                                            // the player stands at the end from which the guns fire
        for (const PointDef& p : gensai::PlatformPoints()) if (p.id == "lane") place.points.push_back(p);
        place.points.push_back({"stand", 0, {-5.5f, 6.2f}, {1, 0}, 3});
        for (const gensai::Stand& stand : gensai::kStands) if (stand.hits) place.covers.push_back({stand.at, stand.radius, stand.hits});
        stone(-1.5f, -6.4f, kStack);
    }
    if (name == "night_ford") for (const float x : {-6.0f, -2.0f, 2.0f, 6.0f}) for (const float y : {-3.0f, 3.0f}) stone(x, y, 0.9f);
    if (name == "cedar_pass") for (const Vec2 at : {Vec2{-4, 2.6f}, {-1.8f, -2.4f}, {0.8f, 3.4f}, {2.4f, -3.6f}, {4.6f, 1.2f}, {-4.6f, -5}, {-0.6f, 6.6f}, {5.4f, -5.4f}}) stone(at.x, at.y, 0.5f);
    if (name == "sugino_gate") { place.posts = {{{-0.5f, 2.2f}, 0.25f}, {{-0.5f, -2.2f}, 0.25f}}; stone(-0.5f, 4.2f, 1.2f); stone(-0.5f, -4.2f, 1.2f); bundle(4.6f, 2.8f); }
    if (name == "sugino") { place.points = Doors(place.edge); stone(0, 0, 0.9f); stone(5, 3.6f, 1.3f); stone(-3.6f, -4.6f, 1.3f); }
    return place;
}

// The same from a room of the game: SourceArt/rooms/<id>.json, whose fields room_plan.py explains. The circle of "fight" becomes the room.
inline std::filesystem::path RoomFolder() { return std::filesystem::path(HATA_DATA_DIR).parent_path().parent_path() / "SourceArt" / "rooms"; }
inline std::string TextOf(const std::filesystem::path& path) { std::ifstream in(path, std::ios::binary); std::ostringstream text; text << in.rdbuf(); return text.str(); }
struct Footprint { Vec2 middle, half; };                              // of a mesh on the ground, seen from its pivot
inline const std::map<std::string, Footprint>& Meshes() {
    static const std::map<std::string, Footprint> all = [] {
        std::map<std::string, Footprint> read;
        const auto take = [&](const std::filesystem::path& file) {
            const JsonValue json = Parse(TextOf(file));
            for (const auto& [name, mesh] : json.object) if (const JsonValue *size = mesh.Find("size_m"), *low = mesh.Find("min_m"); size && low) {
                const auto half = [&](std::size_t axis) { return static_cast<float>(size->array.at(axis).number) / 2; };
                read[name] = {{static_cast<float>(low->array.at(0).number) + half(0), -static_cast<float>(low->array.at(1).number) - half(1)}, {half(0), half(1)}};
            }
        };
        take(RoomFolder().parent_path() / "asset_manifest.json");                                         // trees, rocks and what else is older than the kits
        for (const auto& kit : std::filesystem::directory_iterator(RoomFolder() / "kits")) if (kit.path().extension() == ".json") take(kit.path());     // every kit there is, also those that come later
        return read;
    }();
    return all;
}
// The short names that a room may use, as `full` in room_plan.py.
inline const Footprint* MeshNamed(const std::string& name) {
    for (const std::string& candidate : {name, "SM_" + name, "SM_" + name + "_A", "SM_Room" + name + "_A", "SM_Room" + name}) if (const auto found = Meshes().find(candidate); found != Meshes().end()) return &found->second;
    return nullptr;
}
inline Place Read(const JsonValue& json) {
    Place place;
    place.built = true;
    const auto pair = [](const JsonValue& at) { return Vec2{static_cast<float>(at.array.at(0).number), static_cast<float>(at.array.at(1).number)}; };
    const auto number = [](const JsonValue& of, std::string_view key, float otherwise) { const JsonValue* v = of.Find(key); return v && v->kind == JsonValue::Kind::Number ? static_cast<float>(v->number) : otherwise; };
    const JsonValue& fight = *json.Find("fight");
    const Vec2 middle = pair(fight);
    place.edge = static_cast<float>(fight.array.at(2).number);
    const auto inside = [&](Vec2 at, float rim) { at = at - middle; return Length(at) > place.edge - rim ? Normalized(at) * (place.edge - rim) : at; };
    if (const JsonValue* things = json.Find("things")) for (const JsonValue& thing : things->array) {
        const Vec2 at = pair(*thing.Find("at")) - middle;
        Vec2 size{1, 1};
        if (const JsonValue* s = thing.Find("s")) size = s->kind == JsonValue::Kind::Array ? pair(*s) : Vec2{static_cast<float>(s->number), static_cast<float>(s->number)};
        if (Length(at) > place.edge + 1.0f) continue;
        if (const JsonValue* cover = thing.Find("cover")) {
            const Footprint* mesh = MeshNamed(thing.Find("m")->string);
            place.unknown += !mesh;
            const Footprint print = mesh ? *mesh : Footprint{{0, 0}, {kBundle, kBundle}};
            const float turn = (thing.Find("face") ? number(thing, "face", 0) - 90.0f : number(thing, "yaw", 0)) * 3.14159265f / 180.0f;
            const Vec2 ahead{std::cos(turn), std::sin(turn)}, off{print.middle.x * size.x, print.middle.y * size.y};
            place.covers.push_back({at + ahead * off.x + Side(ahead) * off.y, number(thing, "r", std::max(print.half.x * size.x, print.half.y * size.y)), static_cast<int>(cover->number)});
        } else if (const JsonValue* post = thing.Find("post"); post && post->kind == JsonValue::Kind::Number && post->number > 0) place.posts.push_back({at, static_cast<float>(post->number) * std::max(size.x, size.y)});
    }
    const JsonValue& markers = *json.Find("markers");
    place.start = inside(pair(*markers.Find("start")), 1.5f);
    if (const JsonValue* enemies = markers.Find("enemies")) for (const JsonValue& one : enemies->array) place.spawns.push_back(inside(pair(one), 0.8f));
    if (const JsonValue* points = markers.Find("points")) for (const JsonValue& one : points->array) {
        const std::string id = one.Find("id")->string;
        const Vec2 at = pair(*one.Find("at")) - middle;
        if (id == "keg") { place.kegs.push_back(at); continue; }
        place.points.push_back({id, static_cast<int>(number(one, "order", 0)), at, {-1, 0}, number(one, "r", 1.6f)});
    }
    return place;
}
// The plan of a room (size, covers, posts) with the way in and the markers of a room that exists, turned so that he comes in from -x. Nobody knows
// yet where the people will stand in a room that has no map: this shows how much hangs on it.
inline Place Planned(const std::string& id, const Place& markers) {
    Place place = Plan(id);
    const Vec2 ahead = Normalized(markers.start * -1.0f), left = Side(ahead);
    const auto turned = [&](Vec2 at) { return Vec2{Dot(at, ahead), Dot(at, left)} * (place.edge / markers.edge); };
    place.start = turned(markers.start);
    std::erase_if(place.covers, [&](const Stone& stone) { return Length(stone.at - place.start) < stone.radius + 1.2f; });
    place.spawns.clear();
    for (const Vec2 from : markers.spawns) {
        Vec2 at = turned(from);
        for (const Stone& stone : place.covers) if (const Vec2 off = at - stone.at; Length(off) < stone.radius + 0.7f) at = stone.at + (Length(off) > 0.05f ? Normalized(off) : Vec2{1, 0}) * (stone.radius + 0.7f);
        place.spawns.push_back(at);
    }
    place.built = true;                                               // the markers go by the order in which the people are named, as in the game
    return place;
}
inline const Place& PlaceOf(const std::string& id) {
    static std::map<std::string, Place> all;
    if (const auto known = all.find(id); known != all.end()) return known->second;
    const std::filesystem::path file = RoomFolder() / (id + ".json");
    return all[id] = std::filesystem::exists(file) ? Read(Parse(TextOf(file))) : Plan(id);
}

// ---- The player ------------------------------------------------------------------------------------------------------------------------

// How somebody plays. wrong: how often he has a wrong idea about a bundle or a pot, when he is no longer new to it; forgets: how often he does not
// think of the gun. He thinks anew every four seconds. Both grow by half in the first fight against somebody, and like what he overlooks they
// shrink by 7 % with every run, as DESIGN.md 1.2 assumes of deaths.
struct Level {
    const char* name;
    Tick fastest, slowest;
    float overlooks, wrong, forgets;
    float leaves;                                                     // share of those who walk away from the post at the range
    float judges;                                                     // how often he picks the boon that is worth most, and not just any
    int bossLessons;                                                  // so much about Gensai he has understood before he meets him
    float grasps = 1.0f;                                              // lessons he takes from one meeting with him; nothing but a guess, and the long tail hangs on it
};
inline constexpr Level kCareful{"careful", 15, 25, 0.04f, 0.08f, 0.05f, 0.1f, 1.0f, 3}, kAverage{"average", 20, 30, 0.14f, 0.35f, 0.30f, 0.3f, 0.5f, 0}, kWeakest{"weak", 25, 35, 0.28f, 0.60f, 0.55f, 0.5f, 0.0f, 0};
inline constexpr Level kSlowToLearn{"weak, and learns Gensai half as fast", 25, 35, 0.28f, 0.60f, 0.55f, 0.5f, 0.0f, 0, 0.5f};
constexpr float kPerRun = 0.93f, kNewToHim = 1.5f;

struct Past { int runs = 0, bossTries = 0; std::map<std::string, int> fought; };        // runs before this one; fights by kind of enemy

class Person {
public:
    Person(const Level& level, const Past& past, std::uint64_t seed) : level_(level), past_(past), rng_(seed), soldier_(rng_.Next(), {}, {level.fastest, level.slowest, level.overlooks * Practice()}) {}
    Command operator()(Sim& s) {
        if (s.world.Now() >= thinks_) { thinks_ = s.world.Now() + 240; soldier_.Think(Ideas()); }
        return soldier_(s);
    }
private:
    float Practice() const { float share = 1.0f; for (int i = 0; i < past_.runs; ++i) share *= kPerRun; return share; }
    bool Errs(float share, const std::string& kind) { const auto known = past_.fought.find(kind); return rng_.Unit() < std::min(0.95f, share * Practice() * (known == past_.fought.end() ? kNewToHim : 1.0f)); }
    ch2::Ideas Ideas() {
        ch2::Ideas ideas;
        if (Errs(level_.wrong, ch2::kBearer)) ideas.shield = std::array{ch2::ShieldIdea::Circle, ch2::ShieldIdea::AfterHisBlow, ch2::ShieldIdea::Chip}[rng_.Below(3)];
        if (Errs(level_.wrong, ch2::kBomber)) ideas.pot = std::array{ch2::PotIdea::StandAndGuard, ch2::PotIdea::DodgeOnTheSpot}[rng_.Below(2)];
        if (Errs(level_.forgets, ch2::kGunner)) ideas.gun = std::array{ch2::GunIdea::RushIn, ch2::GunIdea::TradeBlows, ch2::GunIdea::Overlook}[rng_.Below(3)];
        return ideas;
    }
    const Level& level_;
    const Past& past_;
    Rng rng_;
    ch2::Soldier soldier_;
    Tick thinks_ = 0;
};

// Somebody who has learned nothing about this chapter: he goes for whoever is nearest, strikes light blows as long as he has breath, and dodges what
// he sees coming, 20 ticks after it shows, also a ball and a pot. A group that he often beats needs no answer yet; one that he hardly ever beats
// must not be the place where somebody meets its people for the first time.
class Plain {
public:
    explicit Plain(std::uint64_t seed) : eyes_(seed, {20, 20}) {}
    Command operator()(Sim& s) {
        eyes_.Watch(s);
        const Fighter& me = s.Hero();
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Run({});
        if (Command c; Escapes(s, c)) return c;
        if (me.phase == Phase::Guard) return Lower();
        const Fighter* foe = Nearest(s);
        return foe && me.stamina > 28 ? Assault(s, *foe, Kit(Rank::Ashigaru).light) : Run({});
    }
private:
    bool Escapes(const Sim& s, Command& out) const {
        const Fighter& me = s.Hero();
        const bool breath = me.stamina >= me.def.dodgeCost;
        for (const Fighter& f : s.world.Fighters()) {
            const MoveDef* m = MoveOf(f);
            if (!eyes_.Sees(f) || !m) continue;
            const Vec2 from = me.position - f.position, side = AwayFromLine(s, f);
            if (m->projectileSpeed > 0) {
                if (f.phase != Phase::Startup || Dot(from, f.facing) < 0 || std::fabs(Dot(from, Side(f.facing))) > 0.8f || (!m->blockOnly && f.action.startup - f.phaseTick > 12)) continue;
                out = breath ? Dodge(side) : Run(side);
                return true;
            }
            const int eta = ch2::EtaOf(s, f);
            if (eta < 0 || eta > 6) continue;
            out = !breath ? Guard(from * -1.0f) : Dodge(m->telegraph == Telegraph::Charge ? side : side * 0.7f + Normalized(from) * -0.7f);
            return true;
        }
        for (const Hazard& h : s.world.Hazards()) {
            const Vec2 off = me.position - h.def.from;
            const float deep = h.def.radius + me.def.radius + 0.15f - Length(off);
            if (h.def.lane || deep < 0 || !eyes_.Sees(h)) continue;
            const Vec2 way = Length(off) > 0.05f ? Normalized(off) : Vec2{1, 0};
            out = static_cast<float>(h.def.warn - h.age) < deep / (me.def.moveSpeed * kFixedDt) + 4 && breath ? Dodge(way) : Run(way);
            return true;
        }
        return false;
    }
    ch2::Eyes eyes_;
};

// What he has understood of Gensai, a lesson with every fight: first he is the one of "first meeting" (DESIGN.md 4.5). The hint on the screen of
// death tells him to count and to strike when the match burns white; then he finds the racks, keeps away and looks around him, waits with a blow
// for the arm to go up, and in the end strikes only when it is worth it.
inline gensai::Habits HabitsOf(const Level& level, const Past& past) {
    gensai::Habits h = gensai::FirstTime();
    const int learned = static_cast<int>(static_cast<float>(past.bossTries) * level.grasps), lessons = level.bossLessons + learned;
    float overlooks = level.overlooks;
    for (int i = 0; i < learned; ++i) overlooks *= 0.8f;
    h.eyes = {level.name, level.fastest, level.slowest, overlooks};
    if (lessons >= 1) { h.learnsWhite = 0; h.counts = true; }
    if (lessons >= 2) h.racks = true;
    if (lessons >= 3) { h.parts = true; h.locked = false; }
    if (lessons >= 4) h.ambush = true;
    if (lessons >= 5) h.beats = false;
    return h;
}

// ---- One room ----------------------------------------------------------------------------------------------------------------------------

struct Fought {
    bool won = false, endless = false, came = false, well = false;    // came: somebody was there to fight; well: as the encounter wanted it
    int ticks = 0, calm = 0;                                          // with enemies on the field, and without
    float lost = 0, bossLeft = 0;
    int phase = 0;                                                    // of the boss, the last one
    std::string killer;                                               // the enemy of whom he died
};
constexpr int kEndless = 5 * 60 * 60;

struct Field : Sim {
    const Place& place;
    Rng dice;
    std::vector<Vec2> free;                                           // markers on which nobody has come in yet
    Field(const Place& where, std::uint64_t seed, const FighterDef& hero, int attackers) : Sim(seed, attackers, hero, where.start), place(where), dice(seed * 7919 + 3), free(where.spawns) {
        edge = where.edge;
        posts = where.posts;
        world.SetPoints(where.points);
        for (const Stone& stone : where.covers) ch2::PutCover(*this, stone.at, stone.radius, stone.hits);
        static const PropDef keg = [] { std::vector<PropDef> read; Good(LoadProps(Parse(ReadData("combat/props.json")), read)); for (const PropDef& p : read) if (p.tag == "keg") return p; CHECK(false); return PropDef(); }();
        for (const Vec2 at : where.kegs) { PropDef one = keg; one.at = at; world.AddProp(one); }
        // In a room of the game the first one named takes the first marker. Which marker a plan would have first is anybody's guess, and much hangs on it.
        for (std::size_t i = free.size(); i > 1 && !where.built; --i) std::swap(free[i - 1], free[dice.Below(static_cast<std::uint32_t>(i))]);
    }
    // Those who stand there from the beginning take the markers as they come; whoever comes later enters by the farthest one.
    void Enter(const std::string& id, bool late, float health = 1.0f, float posture = 1.0f) {
        if (free.empty()) free = place.spawns;
        std::size_t best = 0;
        for (std::size_t i = 1; i < free.size() && late; ++i) if (Length(free[i] - Hero().position) > Length(free[best] - Hero().position)) best = i;
        if (!late) while (best + 1 < free.size() && Length(free[best] - Hero().position) < 6.0f) ++best;
        const Vec2 at = free[best] + Vec2{dice.Unit() - 0.5f, dice.Unit() - 0.5f};
        free.erase(free.begin() + static_cast<std::ptrdiff_t>(best));
        EnemyDef def = ch2::Foe(id);
        def.fighter.maxHealth *= health; def.fighter.maxPosture *= posture;
        enemies.push_back({world.Add(def.fighter, Team::Enemy, at, Hero().position - at), def, {}});
    }
};

// He walks and gets nowhere: between a stone and the wall, or first round one side of it and then round the other. A person sees that after three
// seconds and goes along the wall for a while, the next time the other way.
struct GetsLoose {
    Vec2 from;
    Tick since = 0, until = 0;
    float side = 1;
    Command operator()(const Sim& s, Command c) {
        const Tick now = s.world.Now();
        const Vec2 at = s.Hero().position;
        const bool walks = c.kind == CommandKind::Move && Length(c.direction) > 0.1f;
        if (!walks || Length(at - from) > 0.5f) { from = at; since = now; }
        else if (now - since >= 180) { since = now; until = now + 60; side = -side; }
        return walks && now < until && Length(at) > 0.5f ? Run(Side(Normalized(at)) * side) : c;
    }
};

// What he does while nobody is there: he goes to the post and stays, or from door to door.
inline Command AtEase(const Field& s, EncounterDirector& encounter, const EncounterDef& def, bool leaves, Tick until) {
    const Fighter& me = s.Hero();
    encounter.Press(-1, false);
    if (def.kind == EncounterKind::StandGuard) {
        for (const PointDef& p : s.place.points) if (p.id == "stand") {
            const Vec2 to = p.at - me.position;
            if (leaves && s.world.Now() > until) return Run(to * -1.0f);
            return Length(to) > def.radius * 0.5f ? Run(to) : Command{};
        }
        return {};
    }
    int best = -1;
    for (std::size_t i = 0; i < s.place.points.size(); ++i) if (encounter.Open(static_cast<int>(i)) && (best < 0 || Length(s.place.points[i].at - me.position) < Length(s.place.points[static_cast<std::size_t>(best)].at - me.position))) best = static_cast<int>(i);
    if (best < 0) return {};
    const PointDef& door = s.place.points[static_cast<std::size_t>(best)];
    if (Length(door.at - me.position) > door.radius * 0.7f) return Run(door.at - me.position);
    encounter.Press(best, true);
    return {};
}

template <class Hands>
Fought FightRoom(const Place& place, const RoomDef& room, const FightPlan& plan, const std::vector<std::string>& group, const FighterDef& hero, BoonEffects* boons, const Level& level, Hands& hands, std::uint64_t seed) {
    Fought out;
    Rng rng(seed);
    Field s(place, rng.Next(), hero, AttackersAllowed(CombatWorld(), plan.extraAttackers));
    EncounterDirector encounter;
    encounter.Start(room.encounter, place.points, group, Both().threatCosts, rng.Next());
    const bool asked = encounter.State().running;
    if (!asked) for (std::size_t i = 0; i < plan.enemies.size(); ++i) { const bool knows = static_cast<int>(i) == plan.veteran; s.Enter(plan.enemies[i], false, knows ? plan.veteranHealth : 1.0f, knows ? plan.veteranPosture : 1.0f); }
    if (boons) boons->EnterRoom(s.world, s.player);
    const float before = s.Hero().health;
    const bool leaves = rng.Unit() < level.leaves;
    const Tick until = 120 + static_cast<Tick>(rng.Below(900));
    std::string lastBlow = plan.enemies.empty() ? std::string() : plan.enemies.front();
    std::size_t wave = 0;
    Tick quiet = 0;
    GetsLoose loose;
    while (s.Hero().phase != Phase::Dead) {
        const int living = Living(s);
        if (asked) {
            if (!encounter.State().running && living == 0) break;
        } else {
            if (wave < plan.waves.size() && living <= plan.waves[wave].whenLeft && ++quiet > plan.waves[wave].after) { for (const std::string& id : plan.waves[wave].enemies) s.Enter(id, true); ++wave; quiet = 0; }
            else if (living == 0 && wave == plan.waves.size()) break;
        }
        s.tokens.SetCapacity(AttackersAllowed(s.world, plan.extraAttackers));
        out.came = out.came || living > 0;
        ++(living > 0 ? out.ticks : out.calm);
        ch2::StepRoom(s, living > 0 || !asked ? loose(s, hands(s)) : AtEase(s, encounter, room.encounter, leaves, until));
        for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0 && e.attacker != kNoFighter && e.attacker != s.player) lastBlow = s.world.Find(e.attacker)->def.id;
        if (asked) for (const EncounterEvent& e : encounter.Step(s.world, s.player)) {
            if (e.kind == EncounterEvent::Kind::Wave) for (const std::string& id : e.enemies) s.Enter(id, true);
            if (e.kind == EncounterEvent::Kind::Done) out.well = e.well;
        }
        if (out.ticks + out.calm > kEndless) { out.endless = true; break; }
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost = before - s.Hero().health;
    if (!out.won) out.killer = lastBlow;
    return out;
}

inline Fought FightGensai(RunDirector& director, const FighterDef& hero, BoonEffects& boons, const gensai::Habits& habits, std::uint64_t seed) {
    Fought out;
    Rng rng(seed);
    gensai::Platform s(rng.Next(), hero);
    boons.EnterRoom(s.world, s.player);
    gensai::Soldier bot(habits, rng.Next());
    const float before = s.Hero().health;
    out.came = true;
    while (s.Boss().phase != Phase::Dead && s.Hero().phase != Phase::Dead && !out.endless) {
        s.Step(bot(s));
        while (out.phase < s.boss.bossPhase) director.PassBossPhase(out.phase++);
        out.endless = ++out.ticks > kEndless;
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost = before - s.Hero().health;
    out.bossLeft = s.Boss().health / s.Boss().def.maxHealth;
    if (!out.won) out.killer = s.bossDef.fighter.id;
    return out;
}

// ---- One player, from his first visit to the ferry until he has cleared the chapter --------------------------------------------------------

// A person's time from that of the program, DESIGN.md 1.2.
constexpr double kHuman = 1.9, kAroundRoom = 36, kLoading = 6, kNewRoom = 22, kAtTheFire = 34, kInTheShop = 40, kAtTheFerry = 85, kStoryLeft = 118;       // kStoryLeft: of the 470 seconds that are told once, those outside the rooms

struct Visit {
    std::string room, risk;
    RoomKind kind = RoomKind::Combat;
    int depth = 0, group = -1;
    std::vector<std::string> enemies;
    int strangers = 0;                                                // kinds among them that he has never beaten
    bool veteran = false, first = false, known = false;               // first: he has never been in this room; known: he has fought this group in this room
    float health = 0;                                                 // when he came in
    Fought fight;
};
struct RunLog { std::vector<Visit> visits; std::vector<std::string> boons; bool cleared = false; std::string killer; int depth = 0; double seconds = 0, fighting = 0; float help = 0; };

inline std::string GroupName(const RoomDef& room, int group) {
    const int own = static_cast<int>(room.groups.size());
    return group < 0 ? room.id.substr(9) : group < own ? room.id.substr(9) + " " + std::to_string(group + 1) : "deck " + std::to_string(group - own + 1);
}

// What a player goes for. By default nothing in particular: the doors and the boons as Choose and Best have it.
struct Taste {
    int hard = 0;                                                     // elite rooms and doors with a risk: 1 = he takes every one of them, -1 = none as long as there is another door
    float brave = 0.5f;                                               // ... with at least so much of his health
    std::string school = {};                                          // any boon of this school, and the doors that promise it; "any" = whatever comes, by lot
};

class Career {
public:
    Career(const Level& level, std::uint64_t seed) : profile(Ashigaru()), level_(level), rng_(seed) {}
    Profile profile;
    std::string given;                                                // he begins every run with this boon, and not with one of three
    bool helped = true;                                               // whether he lets himself be helped (DESIGN.md 1.4)
    Taste taste;

    // As if he had been here before, so often and so often with Gensai, and knew everybody.
    void Practised(int runs, int bossTries) {
        past_.runs = runs; past_.bossTries = bossTries;
        for (const RoomDef& room : Second().rooms) if (room.beat) { profile.seenRooms.push_back(room.id); rooms_.insert(room.id); }
        for (const std::string& id : {ch2::kBearer, ch2::kGunner, ch2::kBomber}) { ++past_.fought[id]; profile.metEnemies.push_back(id); }
    }

    RunLog PlayRun() {
        RunLog log;
        RunDirector director(Both(), profile);
        const float health = Kit(Rank::Ashigaru).maxHealth;
        log.help = helped ? HelpingHand(Both(), profile, "ch2") : 0.0f;
        director.SetBaseHealth(health, log.help);
        CHECK(director.Begin("ch2", rng_.Next()).ok);
        if (!given.empty()) {
            profile.run.boons.push_back(given);
            profile.run.health = director.ApplyBoons(HeroOf(Rank::Ashigaru, health + log.help)).maxHealth;
        } else if (const auto start = director.StartOffers(); !start.empty()) CHECK(director.TakeStart(Best(start).id).ok);
        BoonEffects boons(Both(), profile.run);
        log.seconds += past_.runs ? kAtTheFerry : 0;
        for (;;) {
            const std::vector<RoomChoice> doors = director.Doors();
            CHECK(!doors.empty());
            if (doors.empty()) return log;
            const RoomChoice door = Choose(doors, health + log.help);
            CHECK(director.Enter(door.roomId).ok);
            const RoomDef& room = RoomIn(Both(), 1, door.roomId);
            Visit visit;
            visit.room = room.id; visit.kind = room.kind; visit.risk = profile.run.risk; visit.depth = profile.run.depth; visit.group = director.Group(); visit.health = profile.run.health;
            visit.first = rooms_.insert(room.id).second;
            const FighterDef hero = director.ApplyBoons(HeroOf(Rank::Ashigaru, health + log.help));
            if (room.kind == RoomKind::Boss) {
                visit.fight = FightGensai(director, hero, boons, HabitsOf(level_, past_), rng_.Next());
                ++past_.bossTries;
            } else {
                const FightPlan plan = director.Plan();
                visit.enemies = plan.enemies; visit.veteran = plan.veteran >= 0;
                for (const WaveDef& wave : plan.waves) visit.enemies.insert(visit.enemies.end(), wave.enemies.begin(), wave.enemies.end());
                std::set<std::string> kinds(visit.enemies.begin(), visit.enemies.end());
                for (const std::string& id : kinds) visit.strangers += (id == ch2::kBearer || id == ch2::kGunner || id == ch2::kBomber) && !Has(profile.metEnemies, id);
                if (plan.enemies.empty()) visit.fight.won = true;
                else {
                    std::string same = room.id;                       // by who is in it: the deck may have a group that some room has as well
                    std::vector<std::string> sorted = director.Spawns();
                    std::sort(sorted.begin(), sorted.end());
                    for (const std::string& id : sorted) same += " " + id;
                    visit.known = groups_.count(same) > 0;
                    Person person(level_, past_, rng_.Next());
                    visit.fight = FightRoom(PlaceOf(room.id), room, plan, director.Spawns(), hero, &boons, level_, person, rng_.Next());
                    if (visit.fight.came) { groups_.insert(same); for (const std::string& id : kinds) ++past_.fought[id]; }
                }
            }
            const Fought& fight = visit.fight;
            log.fighting += fight.ticks / 60.0;
            log.seconds += fight.ticks / 60.0 * kHuman + fight.calm / 60.0 + kLoading + (room.kind == RoomKind::Rest ? kAtTheFire : room.kind == RoomKind::Shop ? kInTheShop : kAroundRoom) + (visit.first ? kNewRoom : 0);
            log.visits.push_back(visit);
            if (!fight.won || room.kind == RoomKind::Boss) {
                log.cleared = fight.won; log.depth = profile.run.depth; log.boons = profile.run.boons; log.killer = fight.killer;
                if (fight.won) { director.DefeatBoss(); log.seconds += kStoryLeft; } else director.Die(fight.killer);
                ++past_.runs;
                return log;
            }
            if (fight.came || fight.well) {
                if (room.encounter.kind != EncounterKind::None) director.EncounterDone(fight.well);
                profile.run.health = std::min(profile.run.health + director.FightWon(fight.came), director.ApplyBoons(HeroOf(Rank::Ashigaru, health + log.help)).maxHealth);
            }
            for (int choice = 0; choice < 2; ++choice) {              // a warned village gives a second one
                std::vector<BoonDef> offers = director.Offers();
                std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
                if (offers.empty()) break;
                CHECK(director.Take(Best(offers).id).ok);
            }
        }
    }

private:
    // Whoever is hurt goes to the fire if there is one, and keeps out of the way of an elite and of a door that warns him. Otherwise any door.
    const RoomChoice& Choose(const std::vector<RoomChoice>& doors, float full) {
        const float share = profile.run.health / full;
        std::vector<const RoomChoice*> open;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Rest && share < 0.6f) return door;
        if (taste.hard) {
            const auto hard = [](const RoomChoice& door) { return door.kind == RoomKind::Elite || !door.risk.empty(); };
            const bool goes = taste.hard > 0 && share >= taste.brave;
            for (const bool wants : {goes, false}) if (open.empty()) for (const RoomChoice& door : doors) if (hard(door) == wants) open.push_back(&door);
        } else if (!taste.school.empty()) for (const RoomChoice& door : doors) if (door.rewardPreview.find(taste.school) != std::string::npos && (share >= 0.5f || (door.kind != RoomKind::Elite && door.risk.empty()))) open.push_back(&door);
        if (!open.empty()) return *open[rng_.Below(static_cast<std::uint32_t>(open.size()))];
        for (const RoomChoice& door : doors) if (share >= 0.5f || (door.kind != RoomKind::Elite && door.risk.empty())) open.push_back(&door);
        if (open.empty()) for (const RoomChoice& door : doors) open.push_back(&door);
        return *open[rng_.Below(static_cast<std::uint32_t>(open.size()))];
    }
    // What test_combat_boon_worth.cpp found to be worth most, the best first.
    const BoonDef& Best(const std::vector<BoonDef>& offers) {
        static const std::vector<std::string> order{"boon_jizo_bib", "boon_afterimage", "boon_blood_rush", "boon_grudge_mark", "boon_spear_tip", "boon_ferry_coin", "boon_shadow_stitch", "boon_borrowed_breath", "boon_corpse_fire", "boon_last_ember"};
        if (!taste.school.empty()) {
            std::vector<const BoonDef*> own;
            for (const BoonDef& b : offers) if (b.school == taste.school) own.push_back(&b);
            if (own.empty()) for (const BoonDef& b : offers) own.push_back(&b);
            return *own[rng_.Below(static_cast<std::uint32_t>(own.size()))];
        }
        if (rng_.Unit() < level_.judges) for (const std::string& id : order) for (const BoonDef& b : offers) if (b.id == id) return b;
        return offers[rng_.Below(static_cast<std::uint32_t>(offers.size()))];
    }

    const Level& level_;
    Rng rng_;
    Past past_;
    std::set<std::string> rooms_, groups_;
};

}  // namespace career
