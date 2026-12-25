// Ground on which it hurts to stand: lanes, circles, fire. Owner: package W1.
// Whom it hurts is settled here; what a guard or a dodge makes of it is settled in Step, together with the blows.
#include "CombatShared.h"

namespace hata {
namespace {

using namespace combat_detail;

constexpr int kVolleyHits = 2;                  // what one volley takes from the Cover that stops it

bool IsBurning(const Hazard& hazard) { return hazard.age >= hazard.def.warn && hazard.age < hazard.def.warn + hazard.def.active; }
bool DoesHarm(const HazardDef& def) { return def.damage > 0.0f || def.postureDamage > 0.0f; }
bool Concerns(const HazardDef& def, Team team) { return def.harms == Harms::All || (def.harms == Harms::Player) == (team == Team::Player); }

}  // namespace

HazardId CombatWorld::AddHazard(const HazardDef& def) {
    Hazard hazard;
    hazard.id = ++things_;
    hazard.def = def;
    hazard.def.warn = std::max(def.warn, 0);
    if (!Usable(def.from)) hazard.def.from = {};
    if (!Usable(def.to)) hazard.def.to = {};
    hazards_.push_back(std::move(hazard));
    return hazards_.back().id;
}

const Hazard* CombatWorld::FindHazard(HazardId id) const {
    for (const Hazard& hazard : hazards_) if (hazard.id == id) return &hazard;
    return nullptr;
}
Hazard* CombatWorld::FindHazardMutable(HazardId id) { return const_cast<Hazard*>(FindHazard(id)); }

bool CombatWorld::RemoveHazard(HazardId id) { return std::erase_if(hazards_, [&](const Hazard& hazard) { return hazard.id == id; }) > 0; }

bool Covers(const HazardDef& hazard, Vec2 centre, float radius) {
    const float reach = hazard.radius + radius;
    const Vec2 offset = centre - hazard.from;
    if (!hazard.lane) return DotOf(offset, offset) <= reach * reach && DotOf(offset, offset) >= hazard.innerRadius * hazard.innerRadius;
    const Vec2 line = hazard.to - hazard.from;
    const float length = LengthOf(line);
    const Vec2 way = UnitOr(line, {1.0f, 0.0f});
    const float along = DotOf(offset, way);
    return along >= -radius && along <= length + radius && std::fabs(CrossOf(way, offset)) <= reach;
}

bool Endangers(const CombatWorld& world, const HazardDef& hazard, Vec2 centre, float radius) {
    if (!Covers(hazard, centre, radius)) return false;
    if (!hazard.lane) return true;                                  // a circle goes off all round, also behind a wall
    const Vec2 back = UnitOr(hazard.from - hazard.to, {-1.0f, 0.0f});
    return !Sheltered(world.Props(), centre, back, DotOf(hazard.from - centre, back));       // as far as the end from which it is fired
}

std::vector<std::pair<HazardId, FighterId>> CombatWorld::Endangered() const {
    std::vector<std::pair<HazardId, FighterId>> found;
    for (const Hazard& hazard : hazards_) {
        if (!IsBurning(hazard) || !DoesHarm(hazard.def)) continue;
        for (const Fighter& f : fighters_) {
            if (!InFight(f) || !Concerns(hazard.def, f.team)) continue;
            const auto before = std::find_if(hazard.hurt.begin(), hazard.hurt.end(), [&](const Hazard::Touched& touched) { return touched.id == f.id; });
            if (before != hazard.hurt.end() && (hazard.def.every <= 0 || now_ < before->again)) continue;
            if (Endangers(*this, hazard.def, f.position, f.def.radius)) found.push_back({hazard.id, f.id});
        }
    }
    return found;
}

// By index, for a keg that catches fire here adds a hazard of its own: that one grows older on this step as well.
void CombatWorld::Age() {
    for (std::size_t i = 0; i < hazards_.size(); ++i) {
        const Tick age = hazards_[i].age, warn = hazards_[i].def.warn;
        const bool struck = age == warn && IsBurning(hazards_[i]), burning = IsBurning(hazards_[i]) && DoesHarm(hazards_[i].def);
        const bool blast = std::any_of(props_.begin(), props_.end(), [&](const Prop& prop) { return prop.circle == hazards_[i].id; });
        if (struck || (age == 1 && warn > 1 && !blast)) {
            const Hazard& told = hazards_[i];
            Tell(struck ? WorldEventKind::HazardStruck : WorldEventKind::HazardWarned, told.def.owner, told.id, told.def.from, told.def.cause, told.def.radius);
            worldEvents_.back().lane = told.def.lane;
            worldEvents_.back().harms = DoesHarm(told.def);
        }
        if (burning && !props_.empty()) { const Hazard copy = hazards_[i]; Scorch(copy); }
        ++hazards_[i].age;
    }
}

// Powder catches fire from everything. Beside it a blast harms whatever can break, a volley whatever shots harm except a banner, and fire nothing.
void CombatWorld::Scorch(const Hazard& hazard) {
    const HazardDef& def = hazard.def;
    const bool blast = std::any_of(props_.begin(), props_.end(), [&](const Prop& prop) { return prop.circle == hazard.id; });
    const Tick last = now_ + def.warn + def.active - hazard.age - 1;                    // the last step on which it hurts
    const Vec2 back = UnitOr(def.from - def.to, {-1.0f, 0.0f});
    std::vector<PropId> touched;                                                        // whom one Cover shelters does not depend on what becomes of another
    for (const Prop& prop : props_) {
        const PropKind kind = prop.def.kind;
        if (prop.circle == hazard.id || kind == PropKind::Pot || std::find(hazard.worn.begin(), hazard.worn.end(), prop.id) != hazard.worn.end()) continue;
        if (kind == PropKind::Banner && (!blast || prop.def.hits <= 0)) continue;       // balls go past a pole
        if (kind != PropKind::Keg && !blast && !(def.lane && (kind == PropKind::Cover || Feels(prop, def.owner)))) continue;
        if (!Covers(def, prop.position, prop.def.radius)) continue;
        if (def.lane && Sheltered(props_, prop.position, back, DotOf(def.from - prop.position, back))) continue;
        touched.push_back(prop.id);
    }
    if (Hazard* self = FindHazardMutable(hazard.id)) self->worn.insert(self->worn.end(), touched.begin(), touched.end());
    for (const PropId id : touched) {
        const Prop prop = *FindProp(id);
        if (prop.def.kind != PropKind::Cover) { HitProp(id, prop.def.kind == PropKind::Banner ? prop.def.wearBlast : 1, def.postureDamage, def.owner, prop.position); continue; }
        if (def.lane) { HitProp(id, kVolleyHits, def.postureDamage, def.owner, prop.position, last); continue; }
        if (prop.def.hits <= 0) continue;
        if (const Fighter* carrier = Find(prop.def.carrier)) Break(def.owner == carrier->id ? kNoFighter : def.owner, carrier->id, carrier->def.brokenTicks, def.cause);
        BreakProp(id, def.owner);
    }
}

void CombatWorld::Clear() {
    if (!hazards_.empty()) std::erase_if(hazards_, [](const Hazard& hazard) { return hazard.age >= hazard.def.warn + hazard.def.active; });
    if (!props_.empty()) std::erase_if(props_, [&](const Prop& prop) { return prop.circle >= 0 && !FindHazard(prop.circle); });
}

}  // namespace hata
