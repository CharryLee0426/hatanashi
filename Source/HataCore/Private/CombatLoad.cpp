// Reads fighters, the player's kits and the things that stand in the rooms.
#include "Hata/Combat.h"
#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string_view>

namespace hata {
namespace {

constexpr double kMaxTicks = 36000.0, kMaxReal = 1.0e6;
constexpr double kFarthestBack = 6.0;           // metres that a move may take him backwards
constexpr Tick kShortestFuse = 30;              // a circle that shows for less than this leaves nobody the time to walk out of it

constexpr std::string_view kRankNames[] = {"peasant", "ashigaru", "samurai", "hatamoto", "taisho"};

constexpr std::string_view kPropKinds[] = {"cover", "pot", "banner", "rack", "stake", "keg"};

struct TelegraphName { const char* name; Telegraph value; };
constexpr TelegraphName kTelegraphs[] = {
    {"none", Telegraph::None}, {"normal", Telegraph::Normal}, {"heavy", Telegraph::Heavy}, {"unparryable", Telegraph::Unparryable},
    {"undodgeable", Telegraph::Undodgeable}, {"charge", Telegraph::Charge}, {"projectile", Telegraph::Projectile}};

// Reads the members of one object and remembers the first problem. Absent members keep their defaults;
// a member of the wrong type is an error, because falling back silently would hide a typing mistake.
class Fields {
public:
    Fields(const JsonValue& json, std::string path) : json_(json), path_(std::move(path)) {}
    const std::string& Error() const { return error_; }
    void Fail(std::string_view key, const std::string& why) { if (error_.empty()) error_ = path_ + std::string(key) + ": " + why; }
    const JsonValue* Find(const char* key) { asked_.push_back(key); return json_.Find(key); }
    // To be called when everything has been read: a member that nobody has asked for, and that is not in `more`, is a typing mistake.
    void NothingElse(const std::vector<std::string_view>& more = {}) {
        const auto in = [](const std::vector<std::string_view>& names, std::string_view name) { return std::find(names.begin(), names.end(), name) != names.end(); };
        for (const auto& member : json_.object) if (!in(asked_, member.first) && !in(more, member.first)) Fail(member.first, "is not known here");
    }

    void Id(const char* key, std::string& out) {
        const JsonValue* v = Find(key);
        if (!v || v->kind != JsonValue::Kind::String || v->string.empty()) Fail(key, "must be a non-empty string"); else out = v->string;
    }
    void Text(const char* key, std::string& out) {
        const JsonValue* v = Find(key);
        if (!v) return;
        if (v->kind != JsonValue::Kind::String) Fail(key, "must be a string"); else out = v->string;
    }
    void Flag(const char* key, bool& out) {
        const JsonValue* v = Find(key);
        if (!v) return;
        if (v->kind != JsonValue::Kind::Bool) Fail(key, "must be true or false"); else out = v->boolean;
    }
    // The id of one of the fighter's moves. An absent or empty one is an error only when the move is needed.
    void Move(const char* key, const FighterDef& fighter, bool needed, std::string& out) {
        Text(key, out);
        if (out.empty()) { if (needed) Fail(key, "must name a move"); return; }
        for (const MoveDef& move : fighter.moves) if (move.id == out) return;
        Fail(key, "no move has the id '" + out + "'");
    }
    void Ticks(const char* key, Tick& out, int least) {
        const JsonValue* v = Find(key);
        if (!v) return;
        if (!Whole(*v, least)) Fail(key, "must be a whole number of ticks, at least " + std::to_string(least)); else out = static_cast<Tick>(v->number);
    }
    void Count(const char* key, int& out, int least) {
        const JsonValue* v = Find(key);
        if (!v) return;
        if (!Whole(*v, least)) Fail(key, "must be a whole number, at least " + std::to_string(least)); else out = static_cast<int>(v->number);
    }
    void Positive(const char* key, float& out) { Real(key, out, true); }
    void NotNegative(const char* key, float& out) { Real(key, out, false); }
    void Between(const char* key, float& out, double least, double most) {
        const JsonValue* v = Find(key);
        if (!v) return;
        if (v->kind != JsonValue::Kind::Number || !(v->number >= least && v->number <= most)) Fail(key, "must be a number from " + std::to_string(static_cast<int>(least)) + " to " + std::to_string(static_cast<int>(most)));
        else out = static_cast<float>(v->number);
    }
    // An object inside this one. Nothing else reads it, so it may hold nothing that `read` does not ask for.
    template <class Read> void Part(const char* key, const Read& read) {
        const JsonValue* v = Find(key);
        if (!v) return;
        if (v->kind != JsonValue::Kind::Object) { Fail(key, "must be an object"); return; }
        Fields part(*v, path_ + key + ".");
        read(part);
        part.NothingElse();
        if (error_.empty()) error_ = part.error_;
    }

private:
    const JsonValue& json_;
    std::string path_, error_;
    std::vector<std::string_view> asked_;

    // The range is checked before anybody casts: converting an out-of-range double is undefined.
    static bool Whole(const JsonValue& v, int least) { return v.kind == JsonValue::Kind::Number && v.number >= least && v.number <= kMaxTicks && std::floor(v.number) == v.number; }

    void Real(const char* key, float& out, bool positive) {
        const JsonValue* v = Find(key);
        if (!v) return;
        const float value = v->kind == JsonValue::Kind::Number && std::fabs(v->number) <= kMaxReal ? static_cast<float>(v->number) : -1.0f;
        if (positive ? !(value > 0.0f) : !(value >= 0.0f)) Fail(key, positive ? "must be a number above 0" : "must be a number, 0 or more");
        else out = value;
    }
};

void ReadBlast(Fields& in, BlastDef& out) {
    in.Part("blast", [&](Fields& blast) {
        blast.Positive("radius", out.radius);
        blast.Ticks("flight", out.flight, 0);
        blast.Ticks("fuse", out.fuse, 0);
        blast.NotNegative("kick", out.kick);
        if (!(out.radius > 0.0f)) blast.Fail("radius", "must be a number above 0");
    });
}

// `own`: what else may stand in a move; nullptr = anything.
std::string LoadMove(const JsonValue& json, const std::string& path, const std::vector<std::string_view>* own, MoveDef& out) {
    if (json.kind != JsonValue::Kind::Object) return path + ": must be an object";
    Fields in(json, path + ".");
    in.Id("id", out.id);
    in.Ticks("startup", out.startup, 1);
    in.Ticks("active", out.active, 1);
    in.Ticks("recovery", out.recovery, 1);
    in.Ticks("cancelFrom", out.cancelFrom, 0);
    in.Ticks("tracking", out.tracking, 0);
    in.Positive("range", out.range);
    in.Positive("arcDegrees", out.arcDegrees);
    in.Between("lunge", out.lunge, -kFarthestBack, kMaxReal);
    in.NotNegative("damage", out.damage);
    in.NotNegative("postureDamage", out.postureDamage);
    in.NotNegative("staminaCost", out.staminaCost);
    in.Ticks("hitstop", out.hitstop, 0);
    in.NotNegative("projectileSpeed", out.projectileSpeed);
    in.Text("next", out.next);
    in.Flag("blockOnly", out.blockOnly);
    in.NotNegative("blockScale", out.blockScale);
    in.Flag("unbroken", out.unbroken);
    in.Flag("harmsAll", out.harmsAll);
    in.Flag("lane", out.lane);
    in.NotNegative("innerRadius", out.innerRadius);
    in.NotNegative("push", out.push);
    in.Ticks("hold", out.hold, 0);
    in.Ticks("slow", out.slow, 0);
    in.Text("caughtBy", out.caughtBy);
    in.Flag("keepsGuard", out.keepsGuard);
    in.Ticks("guardOpen", out.guardOpen, 0);
    in.Count("breaks", out.breaks, 0);
    ReadBlast(in, out.blast);
    in.Part("muster", [&](Fields& muster) {
        muster.Ticks("lies", out.muster.lies, 1); muster.Positive("share", out.muster.share); muster.Positive("breaks", out.muster.breaks);
        if (out.muster.lies == 0 || !(out.muster.share > 0.0f && out.muster.share <= 1.0f) || !(out.muster.breaks > 0.0f)) muster.Fail("lies", "needs lies, a share of at most 1, and breaks");
    });
    const bool does = out.damage > 0.0f || out.postureDamage > 0.0f || out.hold > 0 || out.slow > 0 || out.push > 0.0f || out.blast.radius > 0.0f;
    out.touches = does || out.breaks > 0;
    if (out.lunge < 0.0f && does) in.Fail("lunge", "may be below 0 only in a move that does nothing to anybody");
    if (out.muster.lies > 0 && does) in.Fail("muster", "whoever reads the list strikes nobody with the same move");
    if (out.innerRadius >= out.range) in.Fail("innerRadius", "must be smaller than range");
    if (out.guardOpen > (out.keepsGuard ? out.recovery : 0)) in.Fail("guardOpen", "must not be longer than recovery, and needs keepsGuard");
    if (out.arcDegrees > 360.0f) in.Fail("arcDegrees", "must be at most 360");
    if (out.cancelFrom > out.recovery) in.Fail("cancelFrom", "must not be later than recovery (" + std::to_string(out.recovery) + ")");
    if (out.tracking > out.startup) in.Fail("tracking", "must not be longer than startup (" + std::to_string(out.startup) + ")");
    if (const JsonValue* v = in.Find("telegraph")) {
        std::string name = v->string;
        for (char& c : name) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        bool known = false;
        for (const TelegraphName& t : kTelegraphs) if (name == t.name) { out.telegraph = t.value; known = true; }
        if (!known) in.Fail("telegraph", "must be none, normal, heavy, unparryable, undodgeable, charge or projectile");
    }
    if (own) in.NothingElse(*own);
    return in.Error();
}

// Enemies, bosses and player kits keep their own data beside these fields; `own` says which. Without it whatever is unknown is passed over.
Result ReadFighter(const JsonValue& json, const OwnMembers* own, FighterDef& out) {
    if (json.kind != JsonValue::Kind::Object) return Result::Fail("fighter: must be an object");
    FighterDef def;
    Fields in(json, "");
    in.Id("id", def.id);
    in.Positive("maxHealth", def.maxHealth);
    in.Positive("maxPosture", def.maxPosture);
    in.NotNegative("maxStamina", def.maxStamina);
    in.NotNegative("moveSpeed", def.moveSpeed);
    in.Positive("radius", def.radius);
    in.NotNegative("turnDegreesPerSecond", def.turnDegreesPerSecond);
    in.NotNegative("postureRegenPerSecond", def.postureRegenPerSecond);
    in.NotNegative("staminaRegenPerSecond", def.staminaRegenPerSecond);
    in.Ticks("dodgeTicks", def.dodgeTicks, 1);
    in.Ticks("dodgeIFrameStart", def.dodgeIFrameStart, 0);
    in.Ticks("dodgeIFrames", def.dodgeIFrames, 1);
    in.Ticks("perfectDodgeWindow", def.perfectDodgeWindow, 0);
    in.Ticks("parryWindow", def.parryWindow, 0);        // 0: this fighter can block but has not learned to parry
    in.Ticks("staggerTicks", def.staggerTicks, 1);
    in.Ticks("staggerImmunity", def.staggerImmunity, 0);
    in.Ticks("brokenTicks", def.brokenTicks, 1);
    in.NotNegative("dodgeDistance", def.dodgeDistance);
    in.NotNegative("dodgeCost", def.dodgeCost);
    in.NotNegative("guardStaminaPerPosture", def.guardStaminaPerPosture);
    in.Flag("canBrace", def.canBrace);
    in.NotNegative("heavyParry", def.heavyParry);
    in.NotNegative("guardPostureScale", def.guardPostureScale);
    in.NotNegative("guardFullFrom", def.guardFullFrom);
    in.NotNegative("guardMoveScale", def.guardMoveScale);
    if (def.guardMoveScale > 1.0f) in.Fail("guardMoveScale", "must not be above 1: nobody is faster behind his guard");
    in.Ticks("downTicks", def.downTicks, 0);
    in.Part("counter", [&](Fields& counter) {
        counter.Ticks("from", def.counter.from, 1); counter.NotNegative("health", def.counter.health); counter.NotNegative("posture", def.counter.posture); counter.Positive("halfAngle", def.counter.halfAngle);
        std::string state;                      // what it is shown and heard by; the loaders of enemies and bosses ask for it, see CounterState
        counter.Text("state", state);
        if (def.counter.from == 0) counter.Fail("from", "must be a whole number of ticks, at least 1");
        if (!(def.counter.halfAngle > 0.0f && def.counter.halfAngle <= 180.0f)) counter.Fail("halfAngle", "must be above 0 and at most 180");
    });
    in.Part("cover", [&](Fields& cover) {
        cover.Positive("radius", def.cover.radius); cover.Count("hits", def.cover.hits, 1);
        if (!(def.cover.radius > 0.0f) || def.cover.hits == 0) cover.Fail("hits", "needs a radius above 0 and at least 1 hit");
    });
    if (!in.Error().empty()) return Result::Fail(in.Error());

    const JsonValue* moves = in.Find("moves");
    if (moves && moves->kind != JsonValue::Kind::Array) return Result::Fail("moves: must be an array");
    const std::size_t count = moves ? moves->array.size() : 0;
    const auto path = [](std::size_t i) { return "moves[" + std::to_string(i) + "]"; };
    for (std::size_t i = 0; i < count; ++i) {
        MoveDef move;
        const std::string error = LoadMove(moves->array[i], path(i), own ? &own->move : nullptr, move);
        if (!error.empty()) return Result::Fail(move.id.empty() ? error : error + " (" + move.id + ")");
        for (const MoveDef& earlier : def.moves) if (earlier.id == move.id) return Result::Fail(path(i) + ".id: duplicate move id '" + move.id + "'");
        def.moves.push_back(std::move(move));
    }
    for (std::size_t i = 0; i < count; ++i) {
        const std::string& next = def.moves[i].next;
        bool found = next.empty();
        for (const MoveDef& move : def.moves) found = found || move.id == next;
        if (!found) return Result::Fail(path(i) + ".next: no move has the id '" + next + "' (" + def.moves[i].id + ")");
    }
    in.Move("braceMove", def, false, def.braceMove);
    in.Move("parryMove", def, false, def.parryMove);
    if (own) in.NothingElse(own->fighter);
    if (!in.Error().empty()) return Result::Fail(in.Error());
    out = std::move(def);
    return {};
}

}  // namespace

Result LoadFighter(const JsonValue& json, FighterDef& out) { return ReadFighter(json, nullptr, out); }
Result LoadFighter(const JsonValue& json, const OwnMembers& own, FighterDef& out) { return ReadFighter(json, &own, out); }

Result LoadProps(const JsonValue& json, std::vector<PropDef>& out) {
    const JsonValue* list = json.Find("props");
    if (!list || list->kind != JsonValue::Kind::Array) return Result::Fail("props: must be an array");
    std::vector<PropDef> props;
    for (const JsonValue& item : list->array) {
        const std::string path = "props[" + std::to_string(props.size()) + "]";
        if (item.kind != JsonValue::Kind::Object) return Result::Fail(path + ": must be an object");
        PropDef prop;
        Fields in(item, path + ".");
        std::string kind;
        in.Id("tag", prop.tag);
        in.Id("kind", kind);
        const auto known = std::find(std::begin(kPropKinds), std::end(kPropKinds), kind);
        if (known == std::end(kPropKinds)) in.Fail("kind", "must be cover, pot, banner, rack, stake or keg");
        else prop.kind = static_cast<PropKind>(known - std::begin(kPropKinds));
        in.Positive("radius", prop.radius);
        in.Count("hits", prop.hits, 0);
        in.NotNegative("posture", prop.posture);
        ReadBlast(in, prop.blast);
        in.NotNegative("damage", prop.damage);
        in.NotNegative("postureDamage", prop.postureDamage);
        if ((prop.kind == PropKind::Keg || prop.kind == PropKind::Pot) != (prop.blast.radius > 0.0f)) in.Fail("blast", "belongs to a keg and a pot, and to nothing else");
        if (prop.blast.radius > 0.0f && prop.blast.flight + prop.blast.fuse < kShortestFuse) in.Fail("blast", "must burn for at least " + std::to_string(kShortestFuse) + " ticks");
        for (const PropDef& other : props) if (other.tag == prop.tag) in.Fail("tag", "is there twice");
        in.NothingElse();
        if (!in.Error().empty()) return Result::Fail(in.Error());
        props.push_back(std::move(prop));
    }
    out = std::move(props);
    return {};
}

namespace {

// A banner that lacks a number would be one that nobody has decided on, so every member has to be there.
void ReadBanner(Fields& in, const FighterDef& fighter, BannerDef& out) {
    for (const char* key : {"radius", "staminaRegen", "guardShare", "postureShare", "feltWithin", "needs", "hits", "wearHeavy", "wearBlast", "poleRadius", "reach", "holdTicks", "pullCooldown", "fallCooldown", "decoyCooldown", "fallStamina", "decoyTicks", "decoyRadius"})
        if (!in.Find(key)) in.Fail(key, "is missing");
    in.Id("fromChapterId", out.fromChapterId);
    in.Move("plantMove", fighter, true, out.plantMove);
    in.Move("pullMove", fighter, true, out.pullMove);
    in.Positive("radius", out.radius);
    in.Between("staminaRegen", out.staminaRegen, 1.0, 10.0);
    in.Between("guardShare", out.guardShare, 0.0, 1.0);
    in.Between("postureShare", out.postureShare, 1.0, 10.0);
    in.Positive("feltWithin", out.feltWithin);
    in.Count("needs", out.needs, 1);
    in.Count("hits", out.hits, 1);
    in.Count("wearHeavy", out.wearHeavy, 1);
    in.Count("wearBlast", out.wearBlast, 1);
    in.Positive("poleRadius", out.poleRadius);
    in.Positive("reach", out.reach);
    in.Ticks("holdTicks", out.holdTicks, 1);
    in.Ticks("pullCooldown", out.pullCooldown, 0);
    in.Ticks("fallCooldown", out.fallCooldown, 0);
    in.Ticks("decoyCooldown", out.decoyCooldown, 0);
    in.NotNegative("fallStamina", out.fallStamina);
    in.Ticks("decoyTicks", out.decoyTicks, 1);
    in.Positive("decoyRadius", out.decoyRadius);
    if (out.plantMove == out.pullMove) in.Fail("pullMove", "must not be the move with which he plants it");
    for (const MoveDef& move : fighter.moves) {
        if (move.id != out.plantMove && move.id != out.pullMove) continue;
        const bool idle = move.damage <= 0.0f && move.postureDamage <= 0.0f && move.telegraph == Telegraph::None && move.projectileSpeed <= 0.0f && move.blast.radius <= 0.0f && move.next.empty();
        if (!idle) in.Fail(move.id == out.plantMove ? "plantMove" : "pullMove", "must be a move that does nothing to anybody and leads to no other");
    }
}

// The same for the baton: a number that is missing is one that nobody has decided on.
void ReadOrders(Fields& in, const FighterDef& fighter, OrdersDef& out) {
    const auto all = [](Fields& part, std::initializer_list<const char*> keys) { for (const char* key : keys) if (!part.Find(key)) part.Fail(key, "is missing"); };
    all(in, {"walk", "from", "man", "volley", "charge", "shield"});
    in.Id("fromChapterId", out.fromChapterId);
    in.Move("volleyMove", fighter, true, out.volleyMove);
    in.Move("chargeMove", fighter, true, out.chargeMove);
    in.Move("shieldMove", fighter, true, out.shieldMove);
    in.Between("walk", out.walk, 0.0, 1.0);
    in.Between("from", out.from, 1.0, 20.0);
    in.Part("man", [&](Fields& man) {
        all(man, {"health", "posture", "speed", "radius"});
        man.Positive("health", out.man.health);
        man.Positive("posture", out.man.posture);
        man.Positive("speed", out.man.speed);
        man.Between("radius", out.man.radius, 0.1, 1.0);
    });
    in.Part("volley", [&](Fields& volley) {
        all(volley, {"men", "after", "halfAngle", "range", "damage", "posture"});
        volley.Count("men", out.volley.men, 1);
        volley.Ticks("after", out.volley.after, 1);
        volley.Between("halfAngle", out.volley.halfAngle, 1.0, 180.0);
        volley.Positive("range", out.volley.range);
        volley.NotNegative("damage", out.volley.damage);
        volley.Positive("posture", out.volley.posture);
    });
    in.Part("charge", [&](Fields& charge) {
        all(charge, {"men", "ticks", "pull", "pullTicks", "every", "posture"});
        charge.Count("men", out.charge.men, 1);
        charge.Ticks("ticks", out.charge.ticks, 1);
        charge.NotNegative("pull", out.charge.pull);
        charge.Ticks("pullTicks", out.charge.pullTicks, 1);
        charge.Ticks("every", out.charge.every, 1);
        charge.NotNegative("posture", out.charge.posture);
        if (out.charge.pullTicks > out.charge.ticks) charge.Fail("pullTicks", "must not be longer than ticks");
    });
    in.Part("shield", [&](Fields& shield) {
        all(shield, {"men", "ticks", "hits", "halfAngle", "radius"});
        shield.Count("men", out.shield.men, 1);
        shield.Ticks("ticks", out.shield.ticks, 1);
        shield.Count("hits", out.shield.hits, 1);
        shield.Between("halfAngle", out.shield.halfAngle, 1.0, 180.0);
        shield.Positive("radius", out.shield.radius);
    });
    if (out.volleyMove == out.chargeMove || out.volleyMove == out.shieldMove || out.chargeMove == out.shieldMove) in.Fail("volleyMove", "every order needs a move of its own");
    for (const MoveDef& move : fighter.moves) {
        if (move.id != out.volleyMove && move.id != out.chargeMove && move.id != out.shieldMove) continue;
        const bool idle = move.damage <= 0.0f && move.postureDamage <= 0.0f && move.telegraph == Telegraph::None && move.projectileSpeed <= 0.0f && move.blast.radius <= 0.0f && move.next.empty();
        if (!idle) in.Fail(move.id == out.volleyMove ? "volleyMove" : move.id == out.chargeMove ? "chargeMove" : "shieldMove", "must be a move that does nothing to anybody and leads to no other");
    }
}

}  // namespace

Result LoadKits(const JsonValue& json, const FighterDef& fighter, std::vector<KitDef>& out) {
    const JsonValue* list = json.Find("kits");
    if (!list || list->kind != JsonValue::Kind::Array || list->array.empty()) return Result::Fail("kits: must be a non-empty array");
    std::vector<KitDef> kits;
    for (const JsonValue& item : list->array) {
        const std::string path = "kits[" + std::to_string(kits.size()) + "]";
        if (item.kind != JsonValue::Kind::Object) return Result::Fail(path + ": must be an object");
        KitDef kit;
        Fields in(item, path + ".");
        std::string rank;
        in.Id("rank", rank);
        std::size_t index = 0;
        while (index < std::size(kRankNames) && kRankNames[index] != rank) ++index;
        if (index == std::size(kRankNames)) in.Fail("rank", "must be peasant, ashigaru, samurai, hatamoto or taisho");
        else kit.rank = static_cast<Rank>(index);
        if (kits.empty() ? kit.rank != Rank::Peasant : kit.rank <= kits.back().rank) in.Fail("rank", "kits must start with peasant and go up in rank");
        in.Flag("canBrace", kit.canBrace);
        in.Flag("canPlant", kit.canPlant);
        in.Flag("canOrder", kit.canOrder);
        in.Ticks("parryWindow", kit.parryWindow, 0);
        in.Positive("maxHealth", kit.maxHealth);
        in.Move("light", fighter, true, kit.light);
        in.Move("thrust", fighter, true, kit.thrust);
        in.Move("heavy", fighter, true, kit.heavy);
        in.Move("braceMove", fighter, kit.canBrace, kit.braceMove);
        in.Move("parryMove", fighter, kit.parryWindow > 0, kit.parryMove);
        in.Part("later", [&](Fields& then) {
            then.Id("fromChapterId", kit.later.fromChapterId);
            then.Ticks("parryWindow", kit.later.parryWindow, 1);
            if (kit.parryWindow <= 0) then.Fail("parryWindow", "belongs to a rank that has learned to parry");
            else if (kit.later.parryWindow <= kit.parryWindow) then.Fail("parryWindow", "must be longer than that of the chapters before");
        });
        in.Part("banner", [&](Fields& banner) { ReadBanner(banner, fighter, kit.banner); });
        if (kit.canPlant != (kit.banner.radius > 0.0f)) in.Fail("banner", "goes together with canPlant");
        in.Part("orders", [&](Fields& orders) { ReadOrders(orders, fighter, kit.orders); });
        if (kit.canOrder != !kit.orders.volleyMove.empty()) in.Fail("orders", "goes together with canOrder");
        if (const JsonValue* higher = in.Find("higher")) {
            if (higher->kind != JsonValue::Kind::Array || higher->array.empty()) in.Fail("higher", "must be a non-empty array");
            else for (const JsonValue& one : higher->array) {
                const std::string where = path + ".higher[" + std::to_string(kit.higher.size()) + "]";
                if (one.kind != JsonValue::Kind::Object) return Result::Fail(where + ": must be an object");
                KitDef::Higher up;
                Fields then(one, where + ".");
                std::string name;
                then.Id("rank", name);
                const std::size_t at = static_cast<std::size_t>(std::find(std::begin(kRankNames), std::end(kRankNames), name) - std::begin(kRankNames));
                if (at == std::size(kRankNames)) then.Fail("rank", "must be peasant, ashigaru, samurai, hatamoto or taisho");
                else up.rank = static_cast<Rank>(at);
                if (up.rank <= (kit.higher.empty() ? kit.rank : kit.higher.back().rank)) then.Fail("rank", "must be above the rank of the kit, and go up");
                then.Positive("maxHealth", up.maxHealth);
                if (up.maxHealth <= 0.0f) then.Fail("maxHealth", "is all that a higher rank gives");
                then.Part("orders", [&](Fields& orders) { ReadOrders(orders, fighter, up.orders); });
                then.NothingElse();
                if (!then.Error().empty()) return Result::Fail(then.Error());
                kit.higher.push_back(up);
            }
        }
        in.NothingElse();
        if (!in.Error().empty()) return Result::Fail(in.Error());
        if (!kits.empty() && !kits.back().higher.empty() && kits.back().higher.back().rank >= kit.rank) return Result::Fail(path + ".rank: the kit before says already what this rank gives, see its 'higher'");
        kits.push_back(std::move(kit));
    }
    out = std::move(kits);
    return {};
}

const KitDef* KitFor(const std::vector<KitDef>& kits, Rank rank) {
    const KitDef* best = nullptr;
    for (const KitDef& kit : kits) if (kit.rank <= rank && (!best || kit.rank > best->rank)) best = &kit;
    return best;
}

float KitHealth(const KitDef& kit, Rank rank) {
    float health = kit.maxHealth;
    for (const KitDef::Higher& up : kit.higher) if (up.rank <= rank) health = up.maxHealth;
    return health;
}

const OrdersDef* KitOrders(const KitDef& kit, Rank rank) {
    const OrdersDef* orders = kit.canOrder ? &kit.orders : nullptr;
    for (const KitDef::Higher& up : kit.higher) if (up.rank <= rank && !up.orders.volleyMove.empty()) orders = &up.orders;
    return orders;
}

FighterDef ApplyKit(const FighterDef& base, const KitDef& kit, bool later, Rank rank, bool withBanner, bool withOrders) {
    FighterDef out = base;
    out.canBrace = kit.canBrace;
    if (const float health = KitHealth(kit, rank); health > 0.0f) out.maxHealth = health;
    out.braceMove = kit.canBrace ? kit.braceMove : std::string();
    out.parryWindow = later && kit.later.parryWindow > 0 ? kit.later.parryWindow : kit.parryWindow;
    out.parryMove = kit.parryWindow > 0 ? kit.parryMove : std::string();
    out.canPlant = kit.canPlant && withBanner;
    out.banner = out.canPlant ? kit.banner : BannerDef{};
    const OrdersDef* orders = withOrders ? KitOrders(kit, rank) : nullptr;
    out.canOrder = orders != nullptr;
    out.orders = orders ? *orders : OrdersDef{};
    std::vector<bool> keep(base.moves.size(), false);
    const auto keepChain = [&](std::string id) {
        for (bool found = true; found && !id.empty();) {
            found = false;
            for (std::size_t i = 0; i < base.moves.size(); ++i) if (base.moves[i].id == id && !keep[i]) { keep[i] = found = true; id = base.moves[i].next; break; }
        }
    };
    for (const std::string& id : {kit.light, kit.thrust, kit.heavy, out.braceMove, out.parryMove, out.banner.plantMove, out.banner.pullMove, out.orders.volleyMove, out.orders.chargeMove, out.orders.shieldMove}) keepChain(id);
    out.moves.clear();
    for (std::size_t i = 0; i < base.moves.size(); ++i) if (keep[i]) out.moves.push_back(base.moves[i]);
    return out;
}

}  // namespace hata
