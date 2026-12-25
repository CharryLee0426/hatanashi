// Banners: the one that a bearer plants and the one that a whole field fights over; and the men who sit, stand up and change sides. Owner: package W0
// of chapter 4. DESIGN.md 2.5 and 4.3 have the numbers, ARCHITECTURE.md 13.2 says who calls what.
// Nothing here is done in a world that has none of them, and nothing draws a random number.
#include "CombatShared.h"

namespace hata {
namespace {

using namespace combat_detail;

constexpr float kPlantedAhead = 0.5f;           // metres from him to the pole that he drives in
constexpr const char* kBannerTag = "banner";
constexpr const char* kFieldTag = "field_banner";

// Where he drives it in: as far ahead as his arms reach, nearer when something stands there, at worst at his feet.
Vec2 PlaceFor(const std::vector<Prop>& props, const Fighter& f) {
    constexpr int kTries = 5;
    constexpr float kClear = 0.05f;             // metres between the pole and the thing
    for (int i = kTries; i > 0; --i) {
        const Vec2 at = f.position + f.facing * (kPlantedAhead * static_cast<float>(i) / static_cast<float>(kTries));
        if (std::none_of(props.begin(), props.end(), [&](const Prop& prop) { return prop.def.kind == PropKind::Cover && prop.def.carrier == kNoFighter && LengthOf(at - prop.position) < prop.def.radius + kClear; })) return at;
    }
    return f.position;
}

const char* NameOf(FieldOwner owner) { return owner == FieldOwner::Player ? "player" : owner == FieldOwner::Enemy ? "enemy" : "nobody"; }

}  // namespace

// ---- The banner of a bearer ----------------------------------------------------------------------------------------------------

const Prop* CombatWorld::BannerOf(FighterId id) const {
    const Fighter* f = Find(id);
    return f && f->plant.banner != 0 ? FindProp(f->plant.banner) : nullptr;
}

bool CombatWorld::InBanner(FighterId id) const {
    const Fighter* f = Find(id);
    const Prop* banner = BannerOf(id);
    if (!banner || banner->given || !InFight(*f) || LengthOf(f->position - banner->position) > f->def.banner.radius || BannersMeet()) return false;
    int near = 0;
    for (const Fighter& other : fighters_) if (other.team != f->team && InFight(other) && LengthOf(other.position - banner->position) <= f->def.banner.feltWithin) ++near;
    return near >= f->def.banner.needs;
}

bool CombatWorld::DrumSilent(Vec2 at) const {
    for (const Fighter& f : fighters_) {
        const Prop* banner = f.team == Team::Player ? BannerOf(f.id) : nullptr;
        if (banner && !banner->given && LengthOf(at - banner->position) <= f.def.banner.radius) return true;
    }
    return false;
}

void CombatWorld::Gain() {
    if (!field_.empty()) if (Fighter* lord = FindMutable(field_.front().lord)) {
        const FieldState& field = field_.front();
        lord->fieldRegen = field.prop != 0 && field.owner == FieldOwner::Enemy && field.circle > 0.0f && LengthOf(lord->position - field.at) <= field.circle && !BannersMeet() ? field.regen : 0.0f;
    }
    for (Fighter& f : fighters_) {
        if (!f.def.canPlant) continue;
        const BannerDef& def = f.def.banner;
        f.gains = InBanner(f.id) ? BannerGains{def.staminaRegen, def.guardShare, def.postureShare} : BannerGains{};
        if (hooks_) hooks_->OnBanner(*this, f, f.gains);
    }
}

// Like any other move it asks the hook, and takes the place of a stance. It never waits for a recovery: planting is no way out of a blow.
bool CombatWorld::BeginStill(Fighter& f, const std::string& moveId, CommandKind kind, Vec2 aim) {
    Action action;
    action.kind = kind;
    action.moveIndex = FindMove(f.def, moveId);
    const MoveDef* move = MoveAt(f.def, action.moveIndex);
    if (!move) return true;
    action.aim = aim;
    action.swing = swings_ + 1;
    action.staminaCost = move->staminaCost;
    action.startup = std::max(move->startup, 1);
    if (!Begin(f, action)) return action.refused;
    swings_ = action.swing;
    f.owed = 0;
    f.phase = Phase::Startup;
    f.phaseTick = 0;
    f.moveIndex = action.moveIndex;
    f.facing = action.aim;
    f.desiredVelocity = {};
    return true;
}

void CombatWorld::Bear() {
    for (Fighter& f : fighters_) {
        if (!f.def.canPlant) continue;
        const BannerDef& def = f.def.banner;
        Planting& plant = f.plant;
        const Prop* banner = BannerOf(f.id);
        if (!banner) plant.banner = 0;                                                  // somebody has taken it out of the world
        if (plant.wait > 0) --plant.wait;
        if (banner && banner->given && now_ >= plant.back) {
            const Vec2 at = banner->position;
            const PropId id = banner->id;
            RemoveProp(id);
            banner = nullptr;
            plant.banner = 0;
            plant.wait = def.decoyCooldown;
            Tell(WorldEventKind::BannerBack, f.id, id, at, kBannerTag);
        }
        const bool down = plant.asked == now_, pressed = down && !plant.down;
        plant.down = down;
        if (!InFight(f)) { plant.held = plant.until = 0; continue; }
        if (pressed) { plant.until = now_ + kInputBufferTicks; plant.far = banner && !banner->given; }
        if (f.hitstop > 0 && plant.until > 0) ++plant.until;                             // as with every other press

        const bool stands = banner && !banner->given, away = stands && LengthOf(f.position - banner->position) > def.reach;
        plant.held = down && plant.far && away ? plant.held + 1 : 0;                     // whoever plants and keeps the button down has not given up anything
        if (plant.held > 0 && plant.held >= def.holdTicks) {
            const auto mine = std::find_if(props_.begin(), props_.end(), [&](const Prop& prop) { return prop.id == plant.banner; });
            mine->given = true;
            plant.held = 0;
            plant.far = false;
            plant.back = now_ + def.decoyTicks;
            Tell(WorldEventKind::BannerLeft, f.id, mine->id, mine->position, kBannerTag);
            continue;
        }
        if (now_ < plant.until && CanBegin(f) && (stands ? !away : plant.banner == 0 && plant.wait == 0)) {
            if (BeginStill(f, stands ? def.pullMove : def.plantMove, CommandKind::Plant, f.facing)) plant.until = 0;
        }

        const MoveDef* move = MoveAt(f.def, f.moveIndex);
        if (f.action.kind != CommandKind::Plant || f.phase != Phase::Active || f.phaseTick != 0 || f.hitstop > 0 || !move || plant.landed == f.action.swing) continue;
        plant.landed = f.action.swing;                                                  // a blow on this tick freezes him on it: he comes by here again, and nothing more may happen
        if (move->id == def.pullMove) {
            if (!stands) continue;                                                      // it has fallen while he was at it
            const Vec2 at = banner->position;
            const PropId id = banner->id;
            RemoveProp(id);
            plant.banner = 0;
            plant.wait = def.pullCooldown;
            Tell(WorldEventKind::BannerPulled, f.id, id, at, kBannerTag);
        } else if (plant.banner == 0) {
            PropDef pole;
            pole.kind = PropKind::Banner;
            pole.at = PlaceFor(props_, f);
            pole.radius = def.poleRadius;
            pole.hits = def.hits;
            pole.wearHeavy = def.wearHeavy;
            pole.wearBlast = def.wearBlast;
            pole.side = f.team;
            pole.tag = kBannerTag;
            plant.banner = AddProp(pole);
            props_.back().by = f.id;
            Tell(WorldEventKind::BannerPlanted, f.id, plant.banner, props_.back().position, kBannerTag);
        }
    }
}

// What has been given up already costs him nothing more: it was to be struck. He has it back sooner than its time, and waits as long as he would have.
void CombatWorld::Topple(const Prop& banner, FighterId by) {
    const Prop fallen = banner;
    RemoveProp(fallen.id);
    if (!field_.empty() && field_.front().prop == fallen.id) {
        field_.front().prop = 0;
        field_.front().circle = 0.0f;
        Tell(WorldEventKind::FieldFallen, by, fallen.id, fallen.position, kFieldTag);
        GiveField(FieldOwner::Nobody, 0, field_.front().open, by);
        return;
    }
    for (Fighter& f : fighters_) {
        if (f.plant.banner != fallen.id) continue;
        f.plant.banner = 0;
        f.plant.wait = fallen.given ? f.def.banner.decoyCooldown : f.def.banner.fallCooldown;
        if (!fallen.given) f.stamina = std::max(0.0f, f.stamina - f.def.banner.fallStamina);
        Tell(WorldEventKind::BannerFallen, f.id, fallen.id, fallen.position, fallen.def.tag);
        return;
    }
    Tell(WorldEventKind::BannerFallen, kNoFighter, fallen.id, fallen.position, fallen.def.tag);
}

// ---- Men who sit, stand up and change sides -------------------------------------------------------------------------------------

std::string_view CombatWorld::Seated(FighterId id) const {
    const Fighter* f = Find(id);
    if (!f || !f->out || f->phase == Phase::Dead) return {};
    if (f->rising > 0) return f->seated && f->rising > kTurnTicks ? "man_rises" : "man_turns";
    return f->seated ? "man_sits" : "";
}

bool CombatWorld::Rise(FighterId id, Team team) {
    Fighter* f = FindMutable(id);
    if (!f || f->phase == Phase::Dead || f->phase == Phase::Down) return false;
    if (f->rising > 0 ? f->risesFor == team : f->out ? !f->seated : f->team == team) return false;
    if (!f->out) { SitDown(id); f->seated = false; }                                     // he drops what he is at, and stays on his feet
    f->rising = kRiseTicks;
    f->risesFor = team;
    Tell(WorldEventKind::Rises, id, -1, f->position, f->def.id);
    return true;
}

void CombatWorld::Turn() {
    for (Fighter& f : fighters_) {
        if (f.rising <= 0 || --f.rising > 0) continue;
        f.out = f.seated = false;
        if (f.team != f.risesFor) SetTeam(f.id, f.risesFor); else Tell(WorldEventKind::TeamChanged, f.id, -1, f.position, f.def.id);
    }
}

// Only of somebody who has a name to be read out: a man of the field, or one of the list, whose id says who he is.
void CombatWorld::Fallen(Fighter& f) {
    f.fellOn = now_;
    if (f.phase == Phase::Down) Tell(WorldEventKind::WentDown, f.id, -1, f.position, f.def.id);
    if (f.team == Team::Player && (!f.name.empty() || std::string_view(f.def.id).substr(0, 5) == "ally_")) Tell(WorldEventKind::AllyFell, f.id, -1, f.position, f.name.empty() ? f.def.id : f.name);
}

// ---- The banner of the field ---------------------------------------------------------------------------------------------------

void CombatWorld::RaiseField(const FieldDef& def, Vec2 at) {
    if (!field_.empty()) RemoveProp(field_.front().prop);
    field_.assign(1, FieldState{});
    field_.front().def = def;
    PlantField(at, 0);
}

void CombatWorld::PlantField(Vec2 at, int hits, float circle, float regen) {
    if (field_.empty()) return;
    FieldState& field = field_.front();
    RemoveProp(field.prop);
    PropDef pole;
    pole.kind = PropKind::Banner;
    pole.at = at;
    pole.hits = std::max(hits, 0);
    pole.side = Team::Enemy;
    pole.tag = kFieldTag;
    field.prop = AddProp(pole);
    field.at = props_.back().position;
    field.carried = false;
    field.circle = std::max(circle, 0.0f);
    field.regen = std::max(regen, 0.0f);
}

void CombatWorld::LiftField() {
    if (field_.empty()) return;
    RemoveProp(field_.front().prop);
    field_.front().prop = 0;
    field_.front().carried = true;
    field_.front().circle = 0.0f;
}

void CombatWorld::JoinField(FighterId id) {
    if (field_.empty() || !Find(id)) return;
    FieldState& field = field_.front();
    if (std::find(field.men.begin(), field.men.end(), id) == field.men.end()) field.men.push_back(id);
    if (field.owner != (Find(id)->team == Team::Player ? FieldOwner::Player : FieldOwner::Enemy)) SitDown(id);
}

void CombatWorld::FieldLord(FighterId id) {
    if (field_.empty()) return;
    FieldState& field = field_.front();
    if (Fighter* before = FindMutable(field.lord)) { before->fieldShare = 1.0f; before->fieldRegen = 0.0f; }
    field.lord = id;
    if (Fighter* lord = FindMutable(id)) lord->fieldShare = field.owner == FieldOwner::Enemy ? field.def.lordTakes : 1.0f;
}

void CombatWorld::GiveField(FieldOwner owner, int men, bool open, FighterId by) {
    if (field_.empty()) return;
    FieldState& field = field_.front();
    const bool changes = field.owner != owner;
    field.owner = owner;
    field.progress = 0;
    field.open = open;
    FieldLord(field.lord);
    if (changes) Tell(WorldEventKind::FieldTaken, by, field.prop, field.at, NameOf(owner));
    int left = owner == FieldOwner::Nobody ? 0 : men;
    for (const FighterId id : field.men) {
        Fighter& f = *FindMutable(id);
        if (f.phase == Phase::Dead || f.phase == Phase::Down) continue;
        if (left > 0) { --left; Rise(id, owner == FieldOwner::Player ? Team::Player : Team::Enemy); continue; }
        if (f.seated && f.rising == 0) continue;
        if (f.rising > 0) { f.rising = 0; f.seated = true; } else if (!SitDown(id)) continue;
        Tell(WorldEventKind::SatDown, id, -1, f.position, f.def.id);
    }
}

// Whoever stands near it and has not been struck for a while wins it bit by bit; so does his own banner beside it, wherever he is himself. Both
// together are no faster than one.
bool CombatWorld::Wins(const Fighter& f, Vec2 at, float radius, Tick quiet) const {
    if (!InFight(f)) return false;
    const Prop* own = BannerOf(f.id);
    if (own && !own->given && LengthOf(own->position - at) <= f.def.banner.radius) return true;
    return f.phase != Phase::Stagger && f.phase != Phase::Broken && f.phase != Phase::Held && f.unhurt >= quiet && LengthOf(f.position - at) <= radius;
}

// The men of the field cannot win it for him.
void CombatWorld::Contest() {
    if (field_.empty()) return;
    FieldState& field = field_.front();
    if (field.prop == 0 || !field.open || field.owner == FieldOwner::Player) return;
    for (const Fighter& f : fighters_) {
        if (f.team != Team::Player || std::find(field.men.begin(), field.men.end(), f.id) != field.men.end() || !Wins(f, field.at, field.def.radius, field.def.quiet)) continue;
        if (++field.progress >= field.def.ticks) GiveField(FieldOwner::Player, 1000, true, f.id);
        return;
    }
}

}  // namespace hata
