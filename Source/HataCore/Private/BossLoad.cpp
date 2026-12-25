// Reads bosses, and refuses what a player could not read or answer. Owner: package W1b.
#include "AiLoadShared.h"

namespace hata {
namespace {

using namespace ai_detail;

// Special is checked by nobody but the brain that uses it.
struct RoleName { std::string_view name; BossRole value; bool hurts, looksLikeCharge; };
constexpr RoleName kRoles[] = {
    {"strike", BossRole::Strike, true, false}, {"follow_up", BossRole::FollowUp, true, false},
    {"charge", BossRole::Charge, true, true}, {"feinted_charge", BossRole::FeintedCharge, true, true}, {"feint", BossRole::Feint, false, true},
    {"stuck", BossRole::Stuck, false, false}, {"call", BossRole::Call, false, false}, {"special", BossRole::Special, false, false}};
std::string NameOf(BossRole role) { for (const RoleName& r : kRoles) if (r.value == role) return std::string(r.name); return {}; }

// LoadFighter has already checked that "moves" is an array of objects with ids.
std::string LoadRoles(const JsonValue& json, const FighterDef& fighter, std::vector<BossRole>& out) {
    const JsonValue* list = json.Find("moves");
    for (std::size_t i = 0; i < fighter.moves.size(); ++i) {
        const MoveDef& move = fighter.moves[i];
        const std::string at = "moves[" + std::to_string(i) + "].role: ", name = list->array[i].Str("role", ""), who = " (" + move.id + ")";
        const RoleName* role = nullptr;
        for (const RoleName& r : kRoles) if (r.name == name) role = &r;
        if (!role) return at + "must be strike, follow_up, charge, feinted_charge, feint, stuck or call" + who + "; or special, for a move that only the brain of its phase knows";
        if (role->value == BossRole::Special) { out.push_back(role->value); continue; }
        if (Harmful(move) != role->hurts) return at + Quote(name) + (role->hurts ? " needs damage" : " must not hurt") + who;
        if ((move.telegraph == Telegraph::Charge) != role->looksLikeCharge) return at + Quote(name) + (role->looksLikeCharge ? " needs" : " must not have") + " the charge telegraph" + who;
        bool follows = false;
        for (const MoveDef& other : fighter.moves) follows = follows || other.next == move.id;
        if (role->value == BossRole::FollowUp && !follows) return at + "no move names this follow-up as its next" + who;
        if (role->value != BossRole::Strike && role->value != BossRole::FollowUp) for (const BossRole earlier : out) if (earlier == role->value) return at + "there is already a move with the role " + Quote(name) + who;
        out.push_back(role->value);
    }
    return {};
}
bool Has(const std::vector<BossRole>& roles, BossRole role) { return std::find(roles.begin(), roles.end(), role) != roles.end(); }
bool HasRole(const BossDef& def, BossRole role) {
    return Has(def.roles, role) || std::any_of(def.members.begin(), def.members.end(), [&](const BossMember& member) { return Has(member.roles, role); });
}
// What the move is for, whichever of his bodies has it; nullptr when none has.
const BossRole* RoleNamed(const BossDef& def, std::string_view move) {
    if (const int found = combat_detail::FindMove(def.fighter, move); found >= 0) return &def.roles[static_cast<std::size_t>(found)];
    for (const BossMember& member : def.members) if (const int found = combat_detail::FindMove(member.fighter, move); found >= 0) return &member.roles[static_cast<std::size_t>(found)];
    return nullptr;
}

const OwnMembers kOfBoss{{"displayName", "title", "counterHint", "summon", "members", "men", "phases", "tuning"}, {"role"}};
// What several bodies have in common because they share one bar: a member that said something else would not be believed.
constexpr std::string_view kShared[] = {"maxHealth", "maxPosture", "postureRegenPerSecond", "brokenTicks", "downTicks"};
constexpr std::size_t kFewestBodies = 2, kMostBodies = 4, kMostMen = 4;
constexpr double kFarthestBeside = 10.0;

// A member is the boss once more, with some things different and some moves more. So his JSON is that of the boss with his own laid over it, and
// it goes through the same checks.
std::string LoadMember(const JsonValue& boss, const JsonValue& json, const BossDef& def, BossMember& out) {
    if (json.kind != JsonValue::Kind::Object) return "must be an object";
    for (const std::string_view key : kShared) if (json.Find(key)) return std::string(key) + ": is that of the boss, all his bodies share it";
    JsonValue whole;
    whole.kind = JsonValue::Kind::Object;
    for (const auto& [key, value] : boss.object) {
        const bool ofBoss = std::find(kOfBoss.fighter.begin(), kOfBoss.fighter.end(), key) != kOfBoss.fighter.end();
        if (!ofBoss && (key == "moves" || !json.Find(key))) whole.object.push_back({key, value});
    }
    if (const JsonValue* moves = json.Find("moves")) {
        if (moves->kind != JsonValue::Kind::Array) return "moves: must be an array";
        for (auto& [key, value] : whole.object) if (key == "moves") value.array.insert(value.array.end(), moves->array.begin(), moves->array.end());
    }
    for (const auto& [key, value] : json.object) if (key != "moves") whole.object.push_back({key, value});

    static const OwnMembers own{{"displayName", "beside", "leavesIn", "leaveState"}, {"role"}};
    const Result body = LoadBody(whole, own, out.fighter);
    std::string error = body.error;
    if (error.empty() && !json.Find("id")) error = "id: must be a non-empty string";
    if (error.empty() && out.fighter.id.substr(0, 5) != "boss_") error = "id: must start with boss_";
    if (error.empty()) error = ReadText(json, "displayName", out.displayName);
    if (error.empty()) error = LoadRoles(whole, out.fighter, out.roles);
    const JsonValue* beside = json.Find("beside");
    if (error.empty() && (!beside || beside->kind != JsonValue::Kind::Array || beside->array.size() != 2)) error = "beside: must be two numbers, metres ahead of the marker and to its left";
    if (!error.empty()) return error;
    float* const places[] = {&out.beside.x, &out.beside.y};
    for (std::size_t i = 0; i < 2; ++i) {
        const JsonValue& v = beside->array[i];
        if (v.kind != JsonValue::Kind::Number || !(std::fabs(v.number) <= kFarthestBeside)) return "beside: must be two numbers, metres ahead of the marker and to its left";
        *places[i] = static_cast<float>(v.number);
    }
    out.counterState = CounterState(whole);
    if (const JsonValue* leaves = json.Find("leavesIn")) {
        if (leaves->kind != JsonValue::Kind::Number || leaves->number < 2.0 || leaves->number > 100.0 || std::floor(leaves->number) != leaves->number) return "leavesIn: must be the number of a phase after the first, counted from 1";
        out.leavesIn = static_cast<int>(leaves->number);
    }
    out.leaveState = json.Str("leaveState", "");
    if (out.leaveState.empty() != (out.leavesIn == 0)) return "leaveState: goes with leavesIn, and says how he leaves";
    if (out.fighter.id == def.fighter.id) return "id: the boss himself has it already";
    for (const BossMember& other : def.members) {
        if (other.fighter.id == out.fighter.id) return "id: another member has it already";
        if (combat_detail::LengthOf(other.beside - out.beside) < other.fighter.radius + out.fighter.radius) return "beside: stands on the spot of " + other.fighter.id;
    }
    return {};
}

std::string LoadMembers(const JsonValue& json, BossDef& out) {
    const JsonValue* list = json.Find("members");
    if (!list) return {};
    if (list->kind != JsonValue::Kind::Array || list->array.size() < kFewestBodies || list->array.size() > kMostBodies) return "members: must be an array of " + std::to_string(kFewestBodies) + " to " + std::to_string(kMostBodies) + " bodies";
    if (out.fighter.downTicks > 0) return "downTicks: several bodies with one bar fall for good";
    for (std::size_t i = 0; i < list->array.size(); ++i) {
        BossMember member;
        const std::string error = LoadMember(json, list->array[i], out, member);
        if (!error.empty()) return "members[" + std::to_string(i) + "]." + error;
        out.members.push_back(std::move(member));
    }
    return {};
}

std::string LoadSummon(const JsonValue& json, BossDef& out) {
    const JsonValue* v = json.Find("summon");
    // Without a state of its own the call is a move, which the player can interrupt.
    const std::string state = v && v->kind == JsonValue::Kind::Object ? v->Str("state", "") : std::string();
    if (!v) return HasRole(out, BossRole::Call) ? "summon: a move with the role 'call' needs to know whom it calls" : "";
    if (v->kind != JsonValue::Kind::Object) return "summon: must be an object";
    if (const std::string unknown = UnknownMember(*v, {"enemyId", "count", "state"}); !unknown.empty()) return "summon." + unknown;
    if (state.empty() ? v->Find("state") != nullptr : HasRole(out, BossRole::Call)) return "summon.state: must be a non-empty text, and only goes without a move with the role 'call'";
    if (state.empty() && !HasRole(out, BossRole::Call)) return "summon: no move has the role 'call'";
    double count = 0.0;
    std::string error = ReadText(*v, "enemyId", out.summon.enemyId);
    if (error.empty() && out.summon.enemyId.substr(0, 6) != "enemy_") error = "enemyId: must be the id of an enemy";
    if (error.empty()) error = ReadNumber(*v, "count", 1.0, 6.0, count);
    if (error.empty() && (count == 0.0 || std::floor(count) != count)) error = "count: must be a whole number from 1 to 6";
    out.summon.count = static_cast<int>(count);
    if (!state.empty()) out.summon.state = state;
    return error.empty() ? error : "summon." + error;
}

std::string LoadMen(const JsonValue& json, BossDef& out) {
    const JsonValue* list = json.Find("men");
    if (!list) return {};
    if (list->kind != JsonValue::Kind::Array || list->array.empty() || list->array.size() > kMostMen) return "men: must be an array of 1 to " + std::to_string(kMostMen) + " men";
    for (const JsonValue& one : list->array) {
        const std::string at = "men[" + std::to_string(out.men.size()) + "]";
        BossMan man;
        if (one.kind != JsonValue::Kind::Object) return at + ": must be an object";
        std::string error = UnknownMember(one, {"enemy", "name"});
        if (error.empty()) error = ReadText(one, "enemy", man.enemyId);
        if (error.empty() && man.enemyId.substr(0, 6) != "enemy_") error = "enemy: must be the id of an enemy";
        if (error.empty()) error = ReadText(one, "name", man.name);
        for (const BossMan& other : out.men) if (error.empty() && other.name == man.name) error = "name: another of them has it already";
        if (!error.empty()) return at + "." + error;
        out.men.push_back(std::move(man));
    }
    return {};
}

std::string LoadPhase(const JsonValue& json, const BossDef& def, BossPhaseDef& out) {
    if (json.kind != JsonValue::Kind::Object) return "must be an object";
    double below = 1.0, tempo = 1.0;
    std::string error = UnknownMember(json, {"healthBelow", "mechanic", "tempo", "moves"});
    if (error.empty()) error = ReadNumber(json, "healthBelow", 0.01, 1.0, below);
    if (error.empty()) error = ReadNumber(json, "tempo", 0.25, 4.0, tempo);
    if (error.empty()) error = ReadText(json, "mechanic", out.mechanic);
    if (!error.empty()) return error;
    out.healthBelow = static_cast<float>(below);
    out.tempo = static_cast<float>(tempo);

    out.moves = json.StrList("moves");
    const JsonValue* list = json.Find("moves");
    if (out.moves.empty() || list->array.size() != out.moves.size()) return "moves: must list the ids of this phase's moves";
    std::vector<BossRole> roles;
    for (const std::string& id : out.moves) {
        const BossRole* role = RoleNamed(def, id);
        if (!role) return "moves: this fighter has no move " + Quote(id);
        roles.push_back(*role);
    }
    const auto has = [&](BossRole role) { return Has(roles, role); };
    if (!has(BossRole::Strike)) return "moves: needs a move with the role 'strike'";
    if (has(BossRole::Feint) != has(BossRole::FeintedCharge)) return "moves: 'feint' and 'feinted_charge' only work together";
    const MechanicDef* mechanic = FindMechanic(out.mechanic);
    if (!mechanic) return "mechanic: " + Quote(out.mechanic) + " is not implemented";
    for (const BossRole role : mechanic->phaseNeeds) if (!has(role)) return "mechanic: " + Quote(out.mechanic) + " needs a move with the role " + Quote(NameOf(role)) + " in this phase";
    for (const BossRole role : mechanic->bossNeeds) if (!HasRole(def, role)) return "mechanic: " + Quote(out.mechanic) + " needs a move with the role " + Quote(NameOf(role));
    for (const std::string& id : mechanic->moves) if (std::find(out.moves.begin(), out.moves.end(), id) == out.moves.end()) return "mechanic: " + Quote(out.mechanic) + " needs the move " + id + " in this phase";
    return {};
}

}  // namespace

Result LoadBoss(const JsonValue& json, BossDef& out) {
    BossDef def;
    const Result body = LoadBody(json, kOfBoss, def.fighter);
    if (!body.ok) return body;
    std::string error = ReadText(json, "displayName", def.displayName);
    if (error.empty()) error = ReadText(json, "title", def.title);
    if (error.empty()) error = ReadText(json, "counterHint", def.counterHint);
    if (error.empty()) error = LoadRoles(json, def.fighter, def.roles);
    if (error.empty()) error = LoadMembers(json, def);
    if (error.empty()) error = LoadSummon(json, def);
    if (error.empty()) error = LoadMen(json, def);
    if (!error.empty()) return Result::Fail(error);
    def.counterState = CounterState(json);

    const JsonValue* phases = json.Find("phases");
    if (!phases || phases->kind != JsonValue::Kind::Array || phases->array.empty()) return Result::Fail("phases: must be a non-empty array");
    for (std::size_t i = 0; i < phases->array.size(); ++i) {
        const std::string at = "phases[" + std::to_string(i) + "].";
        BossPhaseDef phase;
        error = LoadPhase(phases->array[i], def, phase);
        if (!error.empty()) return Result::Fail(at + error);
        if (i == 0 && phase.healthBelow != 1.0f) return Result::Fail(at + "healthBelow: the first phase must start at 1");
        if (i > 0 && !(phase.healthBelow < def.phases.back().healthBelow)) return Result::Fail(at + "healthBelow: must be lower than in the phase before");
        def.phases.push_back(std::move(phase));
    }
    bool stays = def.members.empty();
    for (std::size_t i = 0; i < def.members.size(); ++i) {
        if (def.members[i].leavesIn > static_cast<int>(def.phases.size())) return Result::Fail("members[" + std::to_string(i) + "].leavesIn: there are only " + std::to_string(def.phases.size()) + " phases");
        stays = stays || !def.members[i].leavesIn;
    }
    if (!stays) return Result::Fail("members: one of them must stay to the end");
    std::vector<std::string> tuning;                // whatever one of his phases reads
    for (const BossPhaseDef& phase : def.phases) for (const std::string& name : FindMechanic(phase.mechanic)->tuning) tuning.push_back(name);
    error = ReadTuning(json, tuning, def.tuning);
    if (!error.empty()) return Result::Fail(error);
    out = std::move(def);
    return {};
}

}  // namespace hata
