// Things in the room that can be hit, hidden behind, thrown or planted. Owner: package W1.
// What a volley and a blast do to them is in Hazard.cpp.
#include "CombatShared.h"

namespace hata {
namespace {

using namespace combat_detail;

constexpr float kPotRadius = 0.35f;             // wide enough that a blade need not be aimed at it
constexpr Tick kKickTicks = 20;                 // a pot that has been kicked rolls for so long
constexpr Tick kBlastHitstop = 8;

bool IsCarried(const Prop& prop) { return prop.def.kind != PropKind::Pot && prop.def.carrier != kNoFighter; }
Vec2 InFrontOf(const Fighter& f) { return f.position + f.facing * (f.def.radius + kShieldAhead); }

HazardDef CircleOf(const PropDef& def, Tick warn, FighterId owner) {
    HazardDef circle;
    circle.from = circle.to = def.at;
    circle.radius = def.blast.radius;
    circle.warn = warn;
    circle.active = 1;
    circle.damage = def.damage;
    circle.postureDamage = def.postureDamage;
    circle.owner = owner;
    circle.cause = def.tag;
    circle.hitstop = kBlastHitstop;
    return circle;
}

}  // namespace

// ---- Putting down and taking away ----------------------------------------------------------------------------------------------

PropId CombatWorld::AddProp(const PropDef& def) {
    Prop prop;
    prop.id = ++things_;
    prop.def = def;
    if (!Usable(def.at)) prop.def.at = {};
    prop.position = prop.from = prop.def.at;
    prop.hitsLeft = def.hits;
    prop.since = Present();
    prop.by = def.carrier;
    if (def.kind == PropKind::Pot) {
        const Fighter* thrower = Find(def.carrier);
        const Tick flight = std::max(def.blast.flight, 0), warn = std::max(flight + std::max(def.blast.fuse, 0), 1);
        if (thrower && flight > 0) {
            prop.position = prop.from = thrower->position;
            prop.velocity = (prop.def.at - prop.position) * (static_cast<float>(kTicksPerSecond) / static_cast<float>(flight));
        }
        prop.lands = Present() + flight;
        if (def.blast.radius > 0.0f) {
            prop.fuseEnds = Present() + warn;
            prop.circle = AddHazard(CircleOf(prop.def, warn, def.carrier));
        }
    }
    props_.push_back(std::move(prop));
    return props_.back().id;
}

const Prop* CombatWorld::FindProp(PropId id) const {
    for (const Prop& prop : props_) if (prop.id == id) return &prop;
    return nullptr;
}

bool CombatWorld::RemoveProp(PropId id) {
    const Prop* prop = FindProp(id);
    if (!prop) return false;
    if (IsCarried(*prop)) if (Fighter* carrier = FindMutable(prop->def.carrier)) carrier->coverHits = 0;       // or he would take up another
    if (prop->circle >= 0) RemoveHazard(prop->circle);
    std::erase_if(props_, [&](const Prop& other) { return other.id == id; });
    return true;
}

void CombatWorld::BreakProp(PropId id, FighterId by) {
    const Prop* prop = FindProp(id);
    if (!prop) return;
    if (prop->def.kind == PropKind::Banner) { Topple(*prop, by); return; }
    const Vec2 at = prop->position;
    const std::string tag = prop->def.tag;
    RemoveProp(id);
    Tell(WorldEventKind::PropBroken, by, id, at, tag);
}

// ---- What is carried and what flies ------------------------------------------------------------------------------------------------

void CombatWorld::Carry() {
    if (!props_.empty()) std::erase_if(props_, [&](const Prop& prop) { const Fighter* f = Find(prop.def.carrier); return IsCarried(prop) && !(f && InFight(*f)); });
    for (const Fighter& f : fighters_) {
        if (f.def.cover.hits <= 0 || f.coverHits <= 0 || !InFight(f)) continue;
        if (std::any_of(props_.begin(), props_.end(), [&](const Prop& prop) { return IsCarried(prop) && prop.def.carrier == f.id; })) continue;
        PropDef shield;
        shield.at = InFrontOf(f);
        shield.radius = f.def.cover.radius;
        shield.hits = f.def.cover.hits;
        shield.side = f.team;
        shield.carrier = f.id;
        shield.tag = "shield";
        AddProp(shield);
        props_.back().hitsLeft = f.coverHits;
    }
    for (Prop& prop : props_) if (IsCarried(prop)) prop.position = prop.def.at = InFrontOf(*Find(prop.def.carrier));
}

void CombatWorld::Fly() {
    for (Prop& prop : props_) {
        if (prop.def.kind != PropKind::Pot) continue;
        if (now_ < prop.lands) { prop.position = prop.position + prop.velocity * kFixedDt; continue; }
        prop.position = prop.def.at;
        prop.velocity = {};
    }
}

void CombatWorld::LandProp(PropId id, Vec2 at) {
    const auto prop = std::find_if(props_.begin(), props_.end(), [&](const Prop& other) { return other.id == id; });
    if (prop == props_.end() || !Usable(at)) return;
    if (std::any_of(fighters_.begin(), fighters_.end(), [&](const Fighter& f) { return f.plant.banner == id; })) { prop->position = prop->def.at = at; return; }
    if (prop->def.kind != PropKind::Pot || prop->lands < Present()) return;
    prop->position = prop->def.at = at;
    prop->velocity = {};
    prop->lands = Present();
    if (Hazard* circle = FindHazardMutable(prop->circle)) circle->def.from = circle->def.to = at;
}

void CombatWorld::Throw(const Fighter& f, const MoveDef& move) {
    PropDef pot;
    pot.kind = PropKind::Pot;
    pot.at = f.position + f.facing * (f.action.distance > 0.0f ? std::min(f.action.distance, move.range) : move.range);
    pot.radius = kPotRadius;
    pot.side = f.team;
    pot.carrier = f.id;
    pot.blast = move.blast;
    pot.damage = move.damage;
    pot.postureDamage = move.postureDamage;
    pot.tag = move.id;
    AddProp(pot);
}

// ---- What is hit -------------------------------------------------------------------------------------------------------------------

bool CombatWorld::Feels(const Prop& prop, FighterId by) const {
    const Fighter* f = Find(by);
    return prop.def.kind == PropKind::Keg || !f || f->team != prop.def.side;
}

void CombatWorld::Sweep(const Fighter& f, const MoveDef& move) {
    std::vector<PropId>& swept = alreadySwept_[static_cast<std::size_t>(f.id)];
    const std::size_t before = swept.size();
    for (const Prop& prop : props_) {
        if ((IsCarried(prop) && prop.def.carrier == f.id) || (prop.def.kind == PropKind::Banner && prop.def.hits <= 0)) continue;
        const bool breaks = prop.def.kind == PropKind::Cover && move.breaks > 0, wears = prop.def.kind != PropKind::Cover || prop.def.posture > 0.0f;
        bool felt = breaks || (wears && Hurts(move) && (move.harmsAll || Feels(prop, f.id)));
        if (prop.def.kind == PropKind::Pot) felt = felt && prop.def.blast.kick > 0.0f && move.telegraph != Telegraph::Heavy && now_ >= prop.lands && now_ < prop.fuseEnds;
        if (!felt || std::find(swept.begin(), swept.end(), prop.id) != swept.end() || !SectorTouches(f.position, f.facing, move, prop.position, prop.def.radius, f.action.arcDegrees)) continue;
        swept.push_back(prop.id);
    }
    for (std::size_t i = before; i < swept.size(); ++i) {                              // whatever breaks leaves the list, so not while going through it
        const auto prop = std::find_if(props_.begin(), props_.end(), [&](const Prop& other) { return other.id == swept[i]; });
        if (prop->def.kind != PropKind::Pot) {
            const bool weighs = prop->def.kind == PropKind::Banner && (move.telegraph == Telegraph::Heavy || move.telegraph == Telegraph::Charge);
            HitProp(prop->id, prop->def.kind == PropKind::Cover ? move.breaks : weighs ? prop->def.wearHeavy : 1, move.postureDamage, f.id, prop->position);
            continue;
        }
        const Tick rolls = std::min(kKickTicks, prop->fuseEnds - now_);                // it may go off on its way
        prop->velocity = f.facing * (prop->def.blast.kick * static_cast<float>(kTicksPerSecond) / static_cast<float>(kKickTicks));
        prop->def.at = prop->position + prop->velocity * (static_cast<float>(rolls) * kFixedDt);
        prop->lands = now_ + rolls;
        prop->by = f.id;
        if (Hazard* circle = FindHazardMutable(prop->circle)) {
            circle->def.from = circle->def.to = prop->def.at;
            circle->def.owner = f.id;
        }
        Tell(WorldEventKind::PotKicked, f.id, prop->id, prop->position, prop->def.tag);
    }
}

// What is carried may have come to meet the shot since the last step: it counts where it was then as well.
PropId CombatWorld::Stops(const Projectile& shot, Vec2 direction, float length, float& at) const {
    const MoveDef* move = MoveAt(fighters_[static_cast<std::size_t>(shot.owner)].def, shot.moveIndex);
    PropId first = 0;
    for (const Prop& prop : props_) {
        if (prop.def.kind == PropKind::Pot || prop.def.kind == PropKind::Banner || (IsCarried(prop) && prop.def.carrier == shot.owner)) continue;
        if (prop.def.kind != PropKind::Cover && !(move && move->harmsAll) && !Feels(prop, shot.owner)) continue;
        const Vec2 offset = prop.position - shot.position;
        const float along = DotOf(offset, direction), level = std::max(along, 0.0f);
        if (DotOf(prop.from - shot.position, direction) < 0.0f || along > length || std::fabs(CrossOf(offset, direction)) > prop.def.radius) continue;
        if (first == 0 || level < at) { first = prop.id; at = level; }
    }
    return first;
}

void CombatWorld::HitProp(PropId id, int hits, float posture, FighterId by, Vec2 at, Tick falls) {
    const auto prop = std::find_if(props_.begin(), props_.end(), [&](const Prop& other) { return other.id == id; });
    if (prop == props_.end() || prop->falls > 0) return;
    if (prop->def.kind == PropKind::Keg) {
        if (prop->circle >= 0) return;
        Tell(WorldEventKind::PropHit, by, id, at, prop->def.tag);
        Light(id, by);
        return;
    }
    bool through = false;
    if (prop->def.posture > 0.0f && (prop->def.kind != PropKind::Cover || hits == 0)) {        // a Cover counts the shots, and wears down under blades beside that
        prop->worn = std::min(prop->def.posture, prop->worn + posture);
        through = prop->worn >= prop->def.posture;
    } else if (prop->def.hits > 0) {
        prop->hitsLeft = std::max(0, prop->hitsLeft - hits);
        through = prop->hitsLeft == 0;
        if (IsCarried(*prop)) if (Fighter* carrier = FindMutable(prop->def.carrier)) carrier->coverHits = std::max(prop->hitsLeft, 1);        // it is up until it falls
    }
    Tell(WorldEventKind::PropHit, by, id, at, prop->def.tag);
    if (!through) return;
    if (falls <= now_) { BreakProp(id, by); return; }
    prop->falls = falls;
    prop->by = by;
}

void CombatWorld::Light(PropId id, FighterId by) {
    const auto prop = std::find_if(props_.begin(), props_.end(), [&](const Prop& other) { return other.id == id; });
    if (prop == props_.end() || prop->circle >= 0) return;
    const Tick warn = std::max(prop->def.blast.fuse, 1);
    prop->hitsLeft = 0;
    prop->by = by;
    prop->fuseEnds = Present() + warn;
    prop->circle = AddHazard(CircleOf(prop->def, warn, by));
}

}  // namespace hata
