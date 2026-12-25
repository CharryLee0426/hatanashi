// See GenkeiGround.h.
#include "GenkeiGround.h"

namespace hata {

using namespace ai_detail;

namespace {
constexpr const char* kWornShare = "worn_share";
}  // namespace

// The parts are worth what they were worth before, but for those that he has once come through: they are shorter, and the part after them begins with as much health as always.
BossDef Worn(const BossDef& def, int passed) {
    BossDef worn = def;
    const float share = std::clamp(Tuned(def.tuning, kWornShare, 1.0f), 0.0f, 1.0f);
    const std::size_t count = def.phases.size(), done = std::min(static_cast<std::size_t>(std::max(passed, 0)), count == 0 ? 0 : count - 1);      // of the last part nobody has come through
    if (share >= 1.0f || done == 0) return worn;
    std::vector<float> parts(count);
    float whole = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
        const float ends = i + 1 < count ? def.phases[i + 1].healthBelow : 0.0f, begins = i == 0 ? 1.0f : def.phases[i].healthBelow;
        parts[i] = (begins - ends) * def.fighter.maxHealth * (i < done ? share : 1.0f);
        whole += parts[i];
    }
    float left = whole;
    for (std::size_t i = 0; i < count; ++i) { if (i > 0) worn.phases[i].healthBelow = left / whole; left -= parts[i]; }
    worn.fighter.maxHealth = whole;
    for (BossMember& member : worn.members) member.fighter.maxHealth = whole;
    return worn;
}

namespace ai_detail {

bool Learns(const BrainMemory& memory, Tick now, Tick ticks) { return now - memory.phaseSince < ticks; }
void TurnsAt(const BossDef& def, Fighter& me, float degrees) { me.def.turnDegreesPerSecond = degrees > 0.0f ? degrees : def.fighter.turnDegreesPerSecond; }

namespace {
bool IsHisMan(const BossDef& def, const Fighter& me, const Fighter& f) { return f.id != me.id && f.team == me.team && f.def.id == def.summon.enemyId; }
}  // namespace

std::vector<FighterId> MenWhoStand(const CombatWorld& world, const BossDef& def, FighterId self, Vec2 player) {
    std::vector<FighterId> men;
    const Fighter* me = world.Find(self);
    if (me) for (const Fighter& f : world.Fighters()) if (IsHisMan(def, *me, f) && Alive(f)) men.push_back(f.id);
    std::stable_sort(men.begin(), men.end(), [&](FighterId a, FighterId b) { return LengthOf(world.Find(a)->position - player) < LengthOf(world.Find(b)->position - player); });
    return men;
}
std::vector<FighterId> MenWhoLie(const CombatWorld& world, const BossDef& def, FighterId self) {
    std::vector<FighterId> men;
    const Fighter* me = world.Find(self);
    if (me) for (const Fighter& f : world.Fighters()) if (IsHisMan(def, *me, f) && world.Lies(f.id) == "man_lies") men.push_back(f.id);
    return men;
}

int TellMen(CombatWorld& world, const BossDef& def, FighterId self, OrderKind kind) {
    const std::vector<FighterId> men = MenWhoStand(world, def, self, {});
    for (const FighterId id : men) { Fighter& man = *world.FindMutable(id); man.told = kind; man.halts = 0; }
    return static_cast<int>(men.size());
}

void HearNames(CombatWorld& world, const BossDef& def, FighterId self, Tick ticks) {
    for (const FighterId id : MenWhoStand(world, def, self, {})) {
        Fighter& man = *world.FindMutable(id);
        const MoveDef* move = CurrentMove(man);
        if (move && man.phase != Phase::Recovery && (move->telegraph == Telegraph::Charge || move->keepsGuard)) continue;
        man.halts = world.Now() + 1 + ticks;                                              // the brains of this tick may have been asked already
        if (move && man.phase == Phase::Startup) EndSwing(world, id);
    }
}

PropId ShelterFrom(const CombatWorld& world, FighterId player, Vec2 from) {
    const Fighter* f = world.Find(player);
    if (!f) return 0;
    const Vec2 back = from - f->position;
    for (const Prop& prop : world.Props()) if (prop.def.carrier == kNoFighter && Shelters(prop, f->position, UnitOr(back, {1.0f, 0.0f}), LengthOf(back))) return prop.id;
    return 0;
}

int SendRound(CombatWorld& world, const BossDef& def, FighterId self, PropId prop, Tick ticks) {
    if (prop == 0 || !world.FindProp(prop)) return 0;
    const Vec2 at = world.FindProp(prop)->position, way = UnitOr(at - world.Find(self)->position, world.Find(self)->facing), left{-way.y, way.x};
    std::vector<FighterId> men = MenWhoStand(world, def, self, at);
    // Each goes on the side that is his already, and never both on one.
    std::stable_sort(men.begin(), men.end(), [&](FighterId a, FighterId b) { return DotOf(world.Find(a)->position - at, left) > DotOf(world.Find(b)->position - at, left); });
    const bool alone = men.size() == 1 && DotOf(world.Find(men[0])->position - at, left) < 0.0f;
    for (std::size_t i = 0; i < men.size(); ++i) {
        Fighter& man = *world.FindMutable(men[i]);
        man.round = prop;
        man.roundLeft = !alone && i < (men.size() + 1) / 2;
        man.roundUntil = world.Now() + ticks;
    }
    return static_cast<int>(men.size());
}

int CallMen(CombatWorld& world, const BossDef& def, FighterId self, Tick after, float share) {
    int called = 0;
    for (const FighterId id : MenWhoLie(world, def, self)) called += world.Now() - world.Find(id)->fellOn >= after && world.Answer(id, share);
    return called;
}

BlackBanner BlackBannerNow(const Tuning& tuning, int unanswered) {
    const float times = static_cast<float>(std::max(unanswered, 0));
    return {Tuned(tuning, "circle", 5.0f) + times * Tuned(tuning, "circle_step", 1.0f), std::min(Tuned(tuning, "rise_share", 0.4f) + times * Tuned(tuning, "rise_step", 0.2f), 1.0f)};
}

void PlantBlack(CombatWorld& world, const BossDef& def, FighterId self, Vec2 at, const BlackBanner& banner) {
    FieldDef field;
    field.meets = true;
    field.lordTakes = 1.0f;                                                               // it gives him his posture back, and shields him from nothing
    world.RaiseField(field, at);
    world.FieldLord(self);
    world.GiveField(FieldOwner::Enemy, 0, false, self);
    world.PlantField(at, ToTicks(Tuned(def.tuning, "pole_hits", 3)), banner.circle, Tuned(def.tuning, "circle_regen", 28.0f));
}

Duel OrdersCross(const CombatWorld& world, OrderKind his, Tick since) {
    const Baton* baton = world.Orders();
    if (!baton || baton->last == OrderKind::None || (baton->lastAt < since && baton->kind == OrderKind::None && baton->over < since)) return Duel::Unanswered;
    return Beats(baton->last, his) ? Duel::Beaten : Duel::Answered;
}

void PutEverythingAway(CombatWorld& world, const BossDef& def, FighterId self) {
    const Fighter* me = world.Find(self);
    if (!me) return;
    world.LiftField();
    const Team team = me->team;
    std::vector<FighterId> others;
    for (const Fighter& f : world.Fighters()) if (f.team != team && (f.def.canPlant || f.def.canOrder)) others.push_back(f.id);
    for (const FighterId id : others) world.PutAway(id);
    for (std::size_t i = 0; i < world.Fighters().size(); ++i) {
        const Fighter& f = world.Fighters()[i];
        if (!IsHisMan(def, *world.Find(self), f) || f.phase == Phase::Dead) continue;
        Fighter& man = *world.FindMutable(f.id);
        man.told = OrderKind::None;
        if (man.phase == Phase::Down) { man.def.downTicks = 0; man.answers = 0; man.lies = 0; continue; }      // dead on the next step
        EndSwing(world, f.id);
        man.posture = 0.0f;
        man.halts = 0;
        man.out = true;                                                                  // his brain walks him to the door
    }
}

}  // namespace ai_detail
}  // namespace hata
