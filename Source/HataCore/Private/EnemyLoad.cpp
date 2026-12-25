// Reads enemies, and refuses what a player could not read or answer. Owner: package W1b.
#include "AiLoadShared.h"

namespace hata {
namespace {

using namespace ai_detail;

constexpr Tick kNormalTelegraph = 18, kSpecialTelegraph = 30;   // the shortest warnings a player can still answer
constexpr Tick kFinalDirection = 10;            // an attack stops following the player at least this long before it lands
constexpr float kSlowestShot = 1.0f;            // metres per second

// Playable: Enemy.cpp has a behaviour for it. The others become playable once their brain is listed, see BrainOf.
struct ArchetypeName { std::string_view name; Archetype value; bool playable; };
constexpr ArchetypeName kArchetypes[] = {
    {"swarmer", Archetype::Swarmer, true}, {"spear_wall", Archetype::SpearWall, true}, {"charger", Archetype::Charger, true}, {"archer", Archetype::Archer, true},
    {"shield_bearer", Archetype::ShieldBearer, false}, {"duelist", Archetype::Duelist, false}, {"bomber", Archetype::Bomber, false}, {"drummer", Archetype::Drummer, false},
    {"ambusher", Archetype::Ambusher, false}, {"grappler", Archetype::Grappler, false}, {"musketeer", Archetype::Musketeer, false}, {"monk", Archetype::Monk, false},
    {"attendant", Archetype::Attendant, false}, {"ally_hold", Archetype::AllyHold, false}, {"ally_shield", Archetype::AllyShield, false}};

// The same promise for every enemy and boss: nothing hurts the player without a readable warning. LoadFighter has read the moves already.
std::string CheckMoves(const FighterDef& fighter) {
    bool harmful = false;
    for (std::size_t i = 0; i < fighter.moves.size(); ++i) {
        const MoveDef& move = fighter.moves[i];
        const std::string at = "moves[" + std::to_string(i) + "].", who = " (" + move.id + ")";
        const bool lane = move.lane, blast = move.blast.radius > 0.0f, hurts = move.damage > 0.0f || move.postureDamage > 0.0f;
        if (lane && (!hurts || move.telegraph != Telegraph::Projectile || move.projectileSpeed > 0.0f)) return at + "lane: needs damage and the projectile telegraph, and no projectileSpeed" + who;
        if (!Harmful(move)) continue;                                                  // also what only holds, slows or pushes him needs a warning
        harmful = harmful || hurts;
        if (move.telegraph == Telegraph::None) return at + "telegraph: an attack that hurts must announce itself" + who;
        if (!lane && (move.telegraph == Telegraph::Projectile) != (move.projectileSpeed > 0.0f)) return at + "projectileSpeed: must go together with the projectile telegraph" + who + "; a move that lands as lanes says \"lane\": true";
        if (blast && move.telegraph != Telegraph::Unparryable) return at + "telegraph: a blast lands as a circle, which nobody can block or parry: it must be unparryable" + who;
        if (blast && move.blast.flight + move.blast.fuse < kSpecialTelegraph) return at + "blast: the circle must show for at least " + std::to_string(kSpecialTelegraph) + " ticks before it goes off" + who;
        const bool plain = move.telegraph == Telegraph::Normal || (move.telegraph == Telegraph::Projectile && !lane);       // out of a lane one has to walk
        const Tick least = plain ? kNormalTelegraph : kSpecialTelegraph;
        if (move.startup < least) return at + "startup: this telegraph needs at least " + std::to_string(least) + " ticks" + who;
        if (move.tracking > move.startup - kFinalDirection) return at + "tracking: must end at least " + std::to_string(kFinalDirection) + " ticks before the attack lands" + who;
        if (move.projectileSpeed > 0.0f && move.projectileSpeed < kSlowestShot) return at + "projectileSpeed: must be at least 1 metre per second" + who;
    }
    return harmful ? std::string() : "moves: needs at least one attack that hurts";
}

// A stance that gives blows back looks like any other guard until it is too late. So it has to be heard from its first tick on.
std::string CheckCounter(const JsonValue& json, const FighterDef& fighter) {
    if (fighter.counter.from == 0) return {};
    if (!fighter.canBrace) return "counter: only works in a Brace, so it needs canBrace";
    return CounterState(json).empty() ? "counter.state: must name the mechanicState whose sound begins with the stance" : "";
}

}  // namespace

namespace ai_detail {

std::string ReadNumber(const JsonValue& json, const char* key, double least, double most, double& out) {
    const JsonValue* v = json.Find(key);
    if (!v) return {};
    if (v->kind != JsonValue::Kind::Number || !(v->number >= least && v->number <= most)) return std::string(key) + ": must be a number from " + std::to_string(least) + " to " + std::to_string(most);
    out = v->number;
    return {};
}
std::string ReadText(const JsonValue& json, const char* key, std::string& out) {
    out = json.Str(key, "");
    return out.empty() ? std::string(key) + ": must be a non-empty string" : std::string();
}

std::string ReadTuning(const JsonValue& json, const std::vector<std::string>& known, Tuning& out) {
    const JsonValue* v = json.Find("tuning");
    if (!v) return {};
    if (v->kind != JsonValue::Kind::Object) return "tuning: must be an object";
    for (const auto& [name, value] : v->object) {
        if (std::find(known.begin(), known.end(), name) == known.end()) return "tuning: nothing reads " + Quote(name);
        double number = 0.0;
        const std::string error = ReadNumber(*v, name.c_str(), -1.0e6, 1.0e6, number);
        if (!error.empty()) return "tuning." + error;
        out.emplace_back(name, static_cast<float>(number));
    }
    return {};
}

std::string MissingMove(const FighterDef& fighter, const std::vector<std::string>& moves) {
    for (const std::string& id : moves) if (FindMove(fighter, id) < 0) return id;
    return {};
}

std::string UnknownMember(const JsonValue& json, std::initializer_list<std::string_view> known) {
    for (const auto& member : json.object) if (std::find(known.begin(), known.end(), member.first) == known.end()) return member.first + ": is not known here";
    return {};
}

std::string CounterState(const JsonValue& json) {
    const JsonValue* counter = json.Find("counter");
    return counter ? counter->Str("state", "") : std::string();
}

Result LoadBody(const JsonValue& json, const OwnMembers& own, FighterDef& out) {
    const Result loaded = LoadFighter(json, own, out);
    if (!loaded.ok) return loaded;
    if (!json.Find("parryWindow")) out.parryWindow = 0;         // the default is the player's; with it every raised guard would parry
    std::string error = CheckMoves(out);
    if (error.empty()) error = CheckCounter(json, out);
    return error.empty() ? Result{} : Result::Fail(error);
}

}  // namespace ai_detail

Result LoadEnemy(const JsonValue& json, EnemyDef& out) {
    EnemyDef def;
    static const OwnMembers own{{"displayName", "counterHint", "archetype", "preferredRange", "aggression", "thinkInterval", "threatCost", "ground", "tuning"}, {}};
    const Result body = LoadBody(json, own, def.fighter);
    if (!body.ok) return body;

    std::string archetype, error = ReadText(json, "archetype", archetype);
    if (!error.empty()) return Result::Fail(error);
    const ArchetypeName* known = nullptr;
    for (const ArchetypeName& a : kArchetypes) if (a.name == archetype) known = &a;
    if (!known) return Result::Fail("archetype: unknown name " + Quote(archetype));
    const EnemyBrainDef* brain = BrainOf(known->value);
    if (!known->playable && !brain) return Result::Fail("archetype: " + Quote(archetype) + " has no behaviour yet");
    def.archetype = known->value;
    def.counterState = CounterState(json);

    double range = static_cast<double>(def.preferredRange), aggression = static_cast<double>(def.aggression), think = def.thinkInterval, cost = def.threatCost;
    error = ReadNumber(json, "preferredRange", 0.5, 100.0, range);
    if (error.empty()) error = ReadNumber(json, "aggression", 0.01, 1.0, aggression);
    if (error.empty()) error = ReadNumber(json, "thinkInterval", 1.0, 600.0, think);
    const bool comes = def.archetype == Archetype::AllyHold || def.archetype == Archetype::AllyShield || def.archetype == Archetype::Attendant;        // with somebody: no room pays for one, and none is ever drawn
    if (comes) cost = 0.0;
    if (error.empty()) error = ReadNumber(json, "threatCost", comes ? 0.0 : 1.0, comes ? 0.0 : 100.0, cost);
    if (error.empty()) error = ReadText(json, "displayName", def.displayName);
    if (error.empty()) error = ReadText(json, "counterHint", def.counterHint);
    if (error.empty() && json.Find("ground")) error = ReadText(json, "ground", def.ground);
    if (error.empty() && !def.ground.empty() && def.ground != "lane" && def.ground != "cover" && def.ground != "hide") error = "ground: must be lane, cover or hide";
    if (error.empty()) error = ReadTuning(json, brain ? brain->tuning : std::vector<std::string>{}, def.tuning);
    if (!error.empty()) return Result::Fail(error);
    def.preferredRange = static_cast<float>(range);
    def.aggression = static_cast<float>(aggression);
    def.thinkInterval = static_cast<Tick>(think);
    def.threatCost = static_cast<int>(cost);

    bool charge = false, shot = false, blow = false;
    for (const MoveDef& move : def.fighter.moves) {
        if (!Harmful(move)) continue;
        (move.telegraph == Telegraph::Charge ? charge : move.telegraph == Telegraph::Projectile ? shot : blow) = true;
    }
    if (def.archetype == Archetype::Charger && !charge) return Result::Fail("moves: a charger needs a move with the charge telegraph");
    if (def.archetype == Archetype::Archer && !shot) return Result::Fail("moves: an archer needs a move with the projectile telegraph");
    if (const std::string missing = brain ? MissingMove(def.fighter, brain->moves) : std::string(); !missing.empty()) return Result::Fail("moves: a " + archetype + " needs the move " + missing);
    if ((def.archetype == Archetype::Swarmer || def.archetype == Archetype::SpearWall) && !blow) return Result::Fail("moves: needs a melee attack");
    out = std::move(def);
    return {};
}

// His new moves are read as those of a man of his own, and then he goes through the same checks as before.
Result LoadLaterEnemy(const JsonValue& json, const EnemyDef& known, LaterEnemy& out) {
    if (json.kind != JsonValue::Kind::Object) return Result::Fail("must be an object");
    if (const std::string unknown = UnknownMember(json, {"id", "fromChapterId", "moves", "tuning"}); !unknown.empty()) return Result::Fail(unknown);
    LaterEnemy later;
    later.def = known;
    FighterDef more;
    static const OwnMembers own{{"fromChapterId", "tuning"}, {}};
    if (const Result read = LoadFighter(json, own, more); !read.ok) return read;
    if (more.id != known.fighter.id) return Result::Fail("id: must be that of the enemy who learns it");
    std::string error = ReadText(json, "fromChapterId", later.fromChapterId);
    if (error.empty() && more.moves.empty()) error = "moves: must list what he has learned";
    for (MoveDef& move : more.moves) {
        if (FindMove(later.def.fighter, move.id) >= 0) return Result::Fail("moves: he has the move " + Quote(move.id) + " already");
        later.def.fighter.moves.push_back(std::move(move));
    }
    if (error.empty()) error = CheckMoves(later.def.fighter);
    const EnemyBrainDef* brain = BrainOf(known.archetype);
    if (error.empty()) error = ReadTuning(json, brain ? brain->tuning : std::vector<std::string>{}, later.def.tuning);
    if (!error.empty()) return Result::Fail(error);
    out = std::move(later);
    return {};
}

}  // namespace hata
