// The rules of a fight, step by step.
#include "CombatShared.h"

namespace hata {
namespace {

using namespace combat_detail;

constexpr Tick kReparryTicks = 12;              // gap before another parry window may open, so tapping Guard is not a defence
constexpr Tick kBraceSetTicks = 6;              // time to plant the weapon when the fighter has no brace move
constexpr float kGuardFrontCos = 0.25881905f;   // Guard covers the front 150 degrees
constexpr float kBraceFrontCos = 0.70710678f;   // Brace covers the front 90 degrees
constexpr float kStaggerHits = 10.0f;           // a hit staggers when its posture damage is at least 1/10 of the target's maximum
constexpr Tick kMaxProjectileTicks = 36000;
constexpr Tick kTornHold = 30;                  // a hold lasts no longer once its victim has torn at it
constexpr Tick kHoldImmunity = 90;              // after a hold or a rope, before the next can take
constexpr float kSlowPace = 0.6f;
constexpr Tick kPushTicks = 16;                 // shorter than the stagger that comes with most pushes: he does not act while he slides
constexpr Tick kUnbrokenHitstop = 3;
constexpr float kUndyingShare = 0.6f;
constexpr std::size_t kMostTold = 1000;         // in one step, to a hook that answers every event with another

// The attack button always sends the first move of its chain; this finds the link that comes after the current move.
int FollowUp(const FighterDef& def, int current, int requested) {
    const MoveDef* move = MoveAt(def, current);
    if (!move || move->next.empty()) return -1;
    const int next = FindMove(def, move->next);
    int link = requested;
    for (std::size_t steps = 0; link >= 0 && steps <= def.moves.size(); ++steps) {
        if (link == next || link == current) return next;
        link = FindMove(def, MoveAt(def, link)->next);
    }
    return -1;
}

void Enter(Fighter& f, Phase phase) {
    if (f.phase == Phase::Held && phase != Phase::Held) {                       // however he came free, he has a breath to use it
        f.holdImmune = kHoldImmunity;
        f.staggerImmune = std::max(f.staggerImmune, kHoldImmunity);
        f.heldBy = kNoFighter;
    }
    f.phase = phase;
    f.phaseTick = 0;
    if (phase != Phase::Startup && phase != Phase::Active && phase != Phase::Recovery) f.moveIndex = -1;
    if (phase == Phase::Stagger || phase == Phase::Broken || phase == Phase::Dead || phase == Phase::Held || phase == Phase::Down) f.desiredVelocity = {};
    if (phase == Phase::Dead || phase == Phase::Down) f.slowTicks = f.pushTicks = 0;
    if (phase == Phase::Stagger) f.staggerTicks = f.def.staggerTicks;
    if (phase == Phase::Broken) f.brokenTicks = f.def.brokenTicks;
}

void Freeze(Fighter& f, Tick ticks) {
    if (ticks <= 0) return;
    f.hitstop = std::max(f.hitstop, ticks);
    f.desiredVelocity = {};
}

// phaseTick is 0 during the first step of a phase, so a phase of n ticks shows 0..n-1.
void Advance(Fighter& f) {
    ++f.phaseTick;
    if (f.staggerImmune > 0) --f.staggerImmune;
    if (f.holdImmune > 0) --f.holdImmune;
    if (f.slowTicks > 0 && --f.slowTicks == 0) f.holdImmune = kHoldImmunity;
    const MoveDef* move = MoveAt(f.def, f.moveIndex);
    // A stagger is never followed by another at once: without a pause, a button that is quicker than the victim holds him for ever.
    const auto recover = [&f] { Enter(f, Phase::Idle); f.staggerImmune = f.def.staggerImmunity; };
    switch (f.phase) {
        case Phase::Startup: if (!move) Enter(f, Phase::Idle); else if (f.phaseTick >= f.action.startup) Enter(f, Phase::Active); break;
        case Phase::Active: if (!move) Enter(f, Phase::Idle); else if (f.phaseTick >= move->active) Enter(f, Phase::Recovery); break;
        case Phase::Recovery: if (!move || RecoveryTick(f) >= move->recovery) Enter(f, Phase::Idle); break;
        case Phase::Dodge: if (f.phaseTick >= f.def.dodgeTicks) Enter(f, Phase::Idle); break;
        case Phase::Stagger: if (f.phaseTick >= f.staggerTicks) recover(); break;
        case Phase::Broken: if (f.phaseTick >= f.brokenTicks) { f.posture = 0.0f; recover(); } break;
        case Phase::Held: if (f.phaseTick >= f.holdTicks) Enter(f, Phase::Idle); break;
        case Phase::Idle: case Phase::Guard: case Phase::Brace: case Phase::Dead: case Phase::Down: break;      // Step ends Down
    }
}

bool CanCancel(const Fighter& f) {
    const MoveDef* move = MoveAt(f.def, f.moveIndex);
    return f.phase == Phase::Recovery && move && move->cancelFrom > 0 && RecoveryTick(f) >= move->cancelFrom;
}

// Whether something is held between him and whatever comes from the front: the stance itself, or a move that keeps it up.
bool GuardIsUp(const Fighter& f) {
    if (f.def.cover.hits > 0 && f.coverHits <= 0) return false;
    if (f.phase == Phase::Guard) return true;
    const MoveDef* move = MoveAt(f.def, f.moveIndex);
    return move && move->keepsGuard && !f.action.open && (f.phase != Phase::Recovery || f.phaseTick >= move->guardOpen);
}

// `distance`: how far away the pot in his hand is to land, 0 = as before.
void UpdateMotion(Fighter& f, Vec2 wish, float distance) {
    const Vec2 dodge = f.desiredVelocity;       // a dodge keeps its direction in its own velocity
    f.desiredVelocity = {};
    f.moveInput = wish;
    const float push = std::min(LengthOf(wish), 1.0f), pace = f.moveScale * (f.slowTicks > 0 ? kSlowPace : 1.0f);
    if (f.phase == Phase::Startup && f.phaseTick < f.action.tracking && distance > 0.0f) f.action.distance = distance;
    if (f.phase == Phase::Idle && push > 1e-5f) {
        const Vec2 direction = UnitOr(wish, f.facing);
        f.facing = TurnToward(f.facing, direction, TurnStep(f));
        f.desiredVelocity = direction * (f.def.moveSpeed * push * pace);
    } else if (f.action.kind == CommandKind::Order && f.moveIndex >= 0) {                  // he points with one hand and walks on
        if (push > 1e-5f) f.desiredVelocity = UnitOr(wish, f.facing) * (f.def.moveSpeed * push * f.def.orders.walk * pace);
    } else if (f.phase == Phase::Startup && f.phaseTick < f.action.tracking && push > 1e-5f) {
        f.facing = TurnToward(f.facing, UnitOr(wish, f.facing), TurnStep(f));
    } else if (f.phase == Phase::Guard && push > 1e-5f) {
        f.desiredVelocity = UnitOr(wish, f.facing) * (f.def.moveSpeed * push * f.def.guardMoveScale * pace);
    } else if (f.phase == Phase::Brace && f.braceSpeed > 0.0f && push > 1e-5f) {
        f.desiredVelocity = UnitOr(wish, f.facing) * (f.def.moveSpeed * push * f.braceSpeed * pace);
    } else if (f.phase == Phase::Dodge) {       // fast start, soft landing; the steps add up to exactly dodgeDistance
        const float total = static_cast<float>(std::max(f.def.dodgeTicks, 1)), done = static_cast<float>(f.phaseTick);
        const float share = (total - done - 0.5f) * 2.0f / (total * total);
        f.desiredVelocity = UnitOr(dodge, f.facing) * (f.def.dodgeDistance * share * static_cast<float>(kTicksPerSecond));
    } else if (f.phase == Phase::Active) {
        if (const MoveDef* move = MoveAt(f.def, f.moveIndex)) f.desiredVelocity = f.facing * (move->lunge * static_cast<float>(kTicksPerSecond) / static_cast<float>(std::max(move->active, 1)));
    }
    if (f.pushTicks > 0) {                      // the same soft landing; the steps add up to exactly the whole way
        const float total = static_cast<float>(kPushTicks), share = (2.0f * static_cast<float>(f.pushTicks) - 1.0f) / (total * total);
        --f.pushTicks;
        if (f.phase == Phase::Dodge) f.pushTicks = 0;                                   // he is off already
        else f.desiredVelocity = f.desiredVelocity + f.push * (share * static_cast<float>(kTicksPerSecond));
    }
    if (f.moveScale <= 0.0f) f.desiredVelocity = {};
}

void Regenerate(Fighter& f) {
    const bool guarded = f.phase == Phase::Guard || GuardIsUp(f);
    const bool resting = f.phase == Phase::Idle || f.phase == Phase::Recovery || f.phase == Phase::Stagger || f.phase == Phase::Broken || f.phase == Phase::Held;
    if (resting && !guarded) f.stamina = std::min(f.def.maxStamina, f.stamina + f.def.staminaRegenPerSecond * f.gains.staminaRegen * kFixedDt);
    // Neither bar comes back behind a raised guard, so a guard that is only held is worn down.
    if (!guarded && f.phase != Phase::Stagger && f.phase != Phase::Broken) f.posture = std::max(0.0f, f.posture - (f.fieldRegen > 0.0f ? f.fieldRegen : f.def.postureRegenPerSecond) * kFixedDt);
}

const MoveDef* NamedMove(const FighterDef& def, const std::string& id) { return id.empty() ? nullptr : MoveAt(def, FindMove(def, id)); }

// What the target's current stance does to an attack arriving from the unit direction `toward`.
HitOutcome Judge(const Fighter& target, Telegraph telegraph, bool blockOnly, Vec2 toward) {
    const float front = DotOf(target.facing, toward);
    const Tick t = target.phaseTick;
    if (target.phase == Phase::Dodge && telegraph != Telegraph::Undodgeable) {
        const Action& dodge = target.action;
        const Tick perfect = t - dodge.perfectStart;
        if (t >= dodge.iFrameStart && t < dodge.iFrameStart + dodge.iFrames) return perfect >= 0 && perfect < dodge.perfectTicks ? HitOutcome::PerfectDodge : HitOutcome::Dodged;
    }
    if (telegraph != Telegraph::Unparryable && front >= kGuardFrontCos && GuardIsUp(target)) {
        return target.phase == Phase::Guard && !blockOnly && t < target.parryTicks ? HitOutcome::Parried : HitOutcome::Blocked;
    }
    if (target.phase == Phase::Brace && telegraph == Telegraph::Charge && front >= kBraceFrontCos) {
        const MoveDef* brace = NamedMove(target.def, target.def.braceMove);
        if (t >= (brace ? brace->startup : kBraceSetTicks)) return HitOutcome::Braced;
    }
    return HitOutcome::Hit;
}

// Whether his stance gives this swing back. What had already begun when he took the stance is not.
bool GivesBack(const Fighter& target, const Fighter& attacker, Vec2 toward) {
    const CounterDef& counter = target.def.counter;
    if (target.phase != Phase::Brace || counter.from <= 0 || target.phaseTick < counter.from || attacker.action.began < target.stanceSince) return false;
    return DotOf(target.facing, toward) >= RotationOf(std::clamp(counter.halfAngle, 0.0f, 180.0f)).cos;
}

// What a blocked blow of this weight costs him, as a share of its posture damage.
float GuardShare(const FighterDef& def, float posture) { return def.guardFullFrom > 0.0f && posture >= def.guardFullFrom ? 1.0f : def.guardPostureScale; }

// Specially telegraphed attacks are committed: a hit hurts the attacker but does not stop the swing.
bool Armoured(const Fighter& f) {
    const MoveDef* move = MoveAt(f.def, f.moveIndex);
    if (!move || (f.phase != Phase::Startup && f.phase != Phase::Active)) return false;
    return move->telegraph == Telegraph::Heavy || move->telegraph == Telegraph::Unparryable || move->telegraph == Telegraph::Undodgeable || move->telegraph == Telegraph::Charge;
}

struct Suffered { HitOutcome outcome = HitOutcome::Miss; float damage = 0.0f; };
enum class Impact : std::uint8_t { Normal, Deflect, Stop };   // Deflect ignores armour; Stop always staggers

// `from`: whose blow it is. The one who holds him by a hook does not shake him off it.
Suffered Strike(Fighter& f, float damage, float posture, Impact impact, FighterId from, bool canStagger = true) {
    if (!InFight(f)) return {};
    if (damage > 0.0f || posture > 0.0f) f.unhurt = 0;
    const float lost = std::min(damage, f.health);
    f.health -= lost;
    if (f.health <= 0.0f && f.retires) { f.health = 1.0f; f.posture = 0.0f; Enter(f, Phase::Idle); f.desiredVelocity = {}; f.out = true; return {HitOutcome::Hit, lost}; }      // see OrdersDef::spares
    if (f.health <= 0.0f) { f.health = 0.0f; Enter(f, LiesFor(f) > 0 ? Phase::Down : Phase::Dead); return {HitOutcome::Killed, lost}; }
    posture *= f.postureTaken * f.fieldShare;
    if (Reads(f)) {
        f.readFor += posture;
        if (f.drummed) { canStagger = false; if (impact == Impact::Stop) impact = Impact::Normal; }     // the drum carries him: only a broken posture ends it
        else if (f.readFor >= MoveAt(f.def, f.moveIndex)->muster.breaks) impact = Impact::Stop;
    }
    const bool gripped = f.phase == Phase::Held && f.heldBy == from;
    if (f.phase == Phase::Held && !gripped) Enter(f, Phase::Idle);
    if (f.phase == Phase::Broken) return {HitOutcome::Hit, lost};
    f.posture = std::min(f.def.maxPosture, f.posture + posture);
    if (f.posture >= f.def.maxPosture) { Enter(f, Phase::Broken); return {HitOutcome::PostureBroken, lost}; }
    // Immunity is for the victim of a flurry. Whoever runs into a parry or a brace has brought it on himself.
    if (impact == Impact::Normal && f.staggerImmune > 0) canStagger = false;
    const bool heavyEnough = posture * kStaggerHits >= f.def.maxPosture && (impact == Impact::Deflect || !Armoured(f));
    // A stagger is never restarted by later hits, so a group cannot hold anyone in place for ever.
    if (f.phase != Phase::Stagger && !gripped && (impact == Impact::Stop || (canStagger && (heavyEnough || f.phase == Phase::Dodge)))) Enter(f, Phase::Stagger);
    // The banner is not in the ground yet, or not out of it, or the order is not given yet: any blow that gets through sends him back to the beginning.
    if (f.unhurt == 0 && (f.action.kind == CommandKind::Plant || f.action.kind == CommandKind::Order) && f.phase == Phase::Startup) Enter(f, Phase::Idle);
    return {HitOutcome::Hit, lost};
}

// Command::slow. Whatever is no sensible number changes nothing.
Tick Slowed(Tick ticks, float slow) { return slow > 1.0f ? static_cast<Tick>(static_cast<float>(ticks) * std::min(slow, 4.0f) + 0.5f) : ticks; }

// What a hook or a rope does beside its damage to somebody who has been hit. Armour is no help against it.
void Seize(Fighter& f, const MoveDef& move, FighterId by) {
    if (!InFight(f) || f.phase == Phase::Broken || f.phase == Phase::Held || f.holdImmune > 0 || f.slowTicks > 0) return;
    if (move.hold > 0) { Enter(f, Phase::Held); f.holdTicks = move.hold; f.heldBy = by; }
    else if (move.slow > 0) f.slowTicks = move.slow;
}

bool IsAction(CommandKind kind) { return kind == CommandKind::Attack || kind == CommandKind::Dodge || kind == CommandKind::Guard || kind == CommandKind::Brace; }
bool IsStance(CommandKind kind) { return kind == CommandKind::Guard || kind == CommandKind::Brace; }

}  // namespace

bool SwingReaches(const Fighter& attacker, Vec2 centre, float radius) {
    const MoveDef* move = MoveAt(attacker.def, attacker.moveIndex);
    return attacker.phase == Phase::Active && move && attacker.action.kind != CommandKind::Plant && attacker.action.kind != CommandKind::Order && move->touches && move->projectileSpeed <= 0.0f && move->blast.radius <= 0.0f && !move->lane && SectorTouches(attacker.position, attacker.facing, *move, centre, radius, attacker.action.arcDegrees);
}

FighterId CombatWorld::Add(const FighterDef& def, Team team, Vec2 position, Vec2 facing) {
    Fighter f;
    f.id = static_cast<FighterId>(fighters_.size());
    f.team = team;
    f.position = Usable(position) ? position : Vec2{};
    f.facing = Usable(facing) ? UnitOr(facing, {1.0f, 0.0f}) : Vec2{1.0f, 0.0f};
    f.health = def.maxHealth;
    f.stamina = def.maxStamina;
    f.def = def;
    f.coverHits = def.cover.hits;
    alreadyHit_.emplace_back();
    alreadySwept_.emplace_back();
    fighters_.push_back(std::move(f));
    Carry();
    return fighters_.back().id;
}

const Fighter* CombatWorld::Find(FighterId id) const { return id >= 0 && id < static_cast<FighterId>(fighters_.size()) ? &fighters_[static_cast<std::size_t>(id)] : nullptr; }
Fighter* CombatWorld::FindMutable(FighterId id) { return const_cast<Fighter*>(Find(id)); }

void CombatWorld::SetTransform(FighterId id, Vec2 position, Vec2 facing) {
    Fighter* f = FindMutable(id);
    if (!f) return;
    if (Usable(position)) f->position = position;
    const bool same = facing.x == f->facing.x && facing.y == f->facing.y;               // rounding it again would make a paused fight drift
    if (Usable(facing) && !same) f->facing = UnitOr(facing, f->facing);
    Carry();
}

bool CombatWorld::HasMet(FighterId attacker, FighterId target) const {
    if (!Find(attacker)) return false;
    const std::vector<FighterId>& hit = alreadyHit_[static_cast<std::size_t>(attacker)];
    return std::find(hit.begin(), hit.end(), target) != hit.end();
}

// Each fighter has one movement slot and one action slot; the newest press wins. A release is queued behind the stance
// it belongs to, so a quick tap of Guard is never lost. Entries of kind None are internal: while one lives, a new Guard
// starts after its parry window.
void CombatWorld::Submit(FighterId id, const Command& command) {
    const Fighter* f = Find(id);
    const CommandKind kind = command.kind;
    if (!f || kind == CommandKind::None || (!InFight(*f) && !(f->out && kind == CommandKind::Move))) return;        // whoever has left the fight may still walk away
    if (kind == CommandKind::Order) {                                                     // the same: it waits beside the buffer, see Obey
        if (!baton_.empty() && baton_.front().who == id && command.order != OrderKind::None) {
            Baton& baton = baton_.front();
            baton.asked = command.order;
            baton.until = now_ + 1 + kInputBufferTicks;
            baton.askedAim = Usable(command.direction) ? command.direction : Vec2{};
        }
        return;
    }
    if (kind == CommandKind::Plant) { FindMutable(id)->plant.asked = now_ + 1; return; }  // a button that is down, and no command that could wait: see Bear
    // What a fighter cannot do must not push a waiting command out of the buffer.
    if (kind == CommandKind::Attack && (FindMove(f->def, command.moveId) < 0 || command.moveId == f->def.banner.plantMove || command.moveId == f->def.banner.pullMove || IsOrderMove(f->def.orders, command.moveId))) return;
    if (kind == CommandKind::Brace && !f->def.canBrace) return;

    std::size_t action = buffer_.size(), last = buffer_.size();
    for (std::size_t i = 0; i < buffer_.size(); ++i) {
        if (buffer_[i].id != id) continue;
        const CommandKind held = buffer_[i].command.kind;
        if (kind == CommandKind::Move && held == kind) { buffer_.erase(buffer_.begin() + static_cast<std::ptrdiff_t>(i)); break; }
        if (IsAction(held)) action = i;
        if (IsAction(held) || held == CommandKind::ReleaseGuard) last = i;
    }
    if (kind == CommandKind::ReleaseGuard && last < buffer_.size() && buffer_[last].command.kind == kind) return;
    if (IsAction(kind) && action < buffer_.size()) {
        const CommandKind held = buffer_[action].command.kind;
        const bool roped = f->slowTicks > 0;                                           // no dodge starts before a cut has freed him: it must neither keep one off nor push one out
        if (held == CommandKind::Dodge && kind == CommandKind::Attack && !roped) return;                // mashing attack must not eat an escape
        if (kind == CommandKind::Dodge && held != kind && roped) return;
        const bool holding = (kind == CommandKind::Guard && f->phase == Phase::Guard) || (kind == CommandKind::Brace && f->phase == Phase::Brace);
        if (holding && !IsStance(held)) return;                                        // aiming a held stance must not eat an action
        for (std::size_t i = buffer_.size(); i-- > action;) {
            if (buffer_[i].id == id && (i == action || buffer_[i].command.kind == CommandKind::ReleaseGuard)) buffer_.erase(buffer_.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }
    Buffered entry{id, command, now_ + kInputBufferTicks};
    if (!Usable(entry.command.direction)) entry.command.direction = {};
    buffer_.push_back(std::move(entry));
}

// Between two steps an event belongs to the step that comes, so that whoever reads the list after it sees everything once.
void CombatWorld::Report(HitOutcome outcome, FighterId from, FighterId to, std::string_view cause, float damage) {
    events_.push_back({stepping_ ? now_ : now_ + 1, outcome, from, to, std::string(cause), damage});
}

HitOutcome CombatWorld::Inflict(FighterId source, FighterId target, float damage, float postureDamage, std::string_view cause, Tick stagger) {
    Fighter* t = FindMutable(target);
    if (!t) return HitOutcome::Miss;
    const bool staggered = t->phase == Phase::Stagger;
    const Suffered result = Strike(*t, damage, postureDamage, stagger > 0 ? Impact::Stop : Impact::Normal, source, stagger >= 0);
    if (result.outcome == HitOutcome::Miss) return result.outcome;
    if (result.outcome == HitOutcome::Killed) Fallen(*t);
    if (stagger > 0 && t->phase == Phase::Stagger) t->staggerTicks = staggered ? std::max(t->staggerTicks, t->phaseTick + stagger) : stagger;
    Report(result.outcome, source, target, cause, result.damage);
    return result.outcome;
}

void CombatWorld::Break(FighterId source, FighterId target, Tick ticks, std::string_view cause) {
    Fighter* t = FindMutable(target);
    if (!t || !InFight(*t) || t->health <= 0.0f || ticks <= 0) return;
    t->posture = t->def.maxPosture;                                                     // Broken always means a full bar
    Enter(*t, Phase::Broken);
    t->brokenTicks = ticks;
    Report(HitOutcome::PostureBroken, source, target, cause, 0.0f);
}

// The last word on an action goes to the hook; what it costs is paid here.
bool CombatWorld::Begin(Fighter& f, Action& action) {
    if (hooks_) hooks_->OnStart(*this, f, action);
    if (action.wait || action.refused || f.stamina < action.staminaCost) return false;
    f.stamina -= action.staminaCost;
    action.began = now_;
    f.action = action;
    return true;
}

// Returns true when the command took effect or was dropped by a hook; otherwise it stays in the buffer until it expires.
bool CombatWorld::TryStart(Fighter& f, const Command& command, bool parryReady) {
    const bool ready = f.phase == Phase::Idle || f.phase == Phase::Guard || f.phase == Phase::Brace;
    Action action;
    action.kind = command.kind;
    action.aim = UnitOr(command.direction, f.facing);
    switch (command.kind) {
        case CommandKind::Attack: {
            action.moveIndex = FindMove(f.def, command.moveId);
            if (!ready) action.moveIndex = CanCancel(f) ? FollowUp(f.def, f.moveIndex, action.moveIndex) : -1;
            const MoveDef* move = MoveAt(f.def, action.moveIndex);
            if (!move) return false;
            action.swing = swings_ + 1;
            action.staminaCost = move->staminaCost;
            action.startup = Slowed(move->startup, command.slow);
            action.tracking = Slowed(move->tracking, command.slow);
            action.distance = command.distance;
            if (!Begin(f, action)) return action.refused;
            swings_ = action.swing;
            alreadyHit_[static_cast<std::size_t>(f.id)].clear();
            alreadySwept_[static_cast<std::size_t>(f.id)].clear();
            f.owed = 0;
            if (f.slowTicks > 0) { f.slowTicks = 0; f.holdImmune = kHoldImmunity; }     // the first swing cuts the rope
            f.facing = action.aim;
            Enter(f, action.startup > 0 ? Phase::Startup : Phase::Active);
            f.moveIndex = action.moveIndex;
            f.readFor = 0.0f;
            f.landed = false;
            f.caught = 0;
            return true;
        }
        case CommandKind::Dodge:
            if (f.phase == Phase::Held && f.holdTicks > kTornHold && f.stamina >= f.def.dodgeCost) {       // he tears at it; no hook is asked, for it is no dodge
                f.stamina -= f.def.dodgeCost;
                f.holdTicks = kTornHold;
                return true;
            }
            if ((!ready && !CanCancel(f)) || f.slowTicks > 0) return false;
            action.aim = UnitOr(command.direction, f.facing * -1.0f);                  // no direction means a hop backwards
            action.staminaCost = f.def.dodgeCost;
            action.iFrameStart = action.perfectStart = f.def.dodgeIFrameStart;
            action.iFrames = f.def.dodgeIFrames;
            action.perfectTicks = f.def.perfectDodgeWindow;
            if (!Begin(f, action)) return action.refused;
            f.desiredVelocity = action.aim;
            Enter(f, Phase::Dodge);
            return true;
        case CommandKind::Guard: case CommandKind::Brace: {
            const Phase stance = command.kind == CommandKind::Guard ? Phase::Guard : Phase::Brace;
            if (f.phase == stance) { f.facing = TurnToward(f.facing, action.aim, TurnStep(f)); return true; }
            if (!ready) return false;
            f.facing = action.aim;
            Enter(f, stance);
            f.stanceSince = now_;
            if (stance == Phase::Guard) {
                f.parryTicks = f.def.parryWindow;
                if (!parryReady) f.phaseTick = f.parryTicks;
                else if (hooks_ && f.parryTicks > 0) { hooks_->OnGuard(*this, f, f.parryTicks); f.parryTicks = std::max(f.parryTicks, 0); }
            }
            return true;
        }
        case CommandKind::None: case CommandKind::Move: case CommandKind::ReleaseGuard: case CommandKind::Plant: case CommandKind::Order: break;
    }
    return true;
}

void CombatWorld::Tell(WorldEventKind kind, FighterId who, std::int32_t thing, Vec2 at, std::string_view id, float radius) {
    worldEvents_.push_back({stepping_ ? now_ : now_ + 1, kind, who, thing, at, std::string(id), radius});
}

void CombatWorld::SetTeam(FighterId id, Team team) {
    Fighter* f = FindMutable(id);
    if (!f || f->team == team) return;
    f->team = team;
    std::erase_if(buffer_, [&](const Buffered& b) { return b.id == id; });
    alreadyHit_[static_cast<std::size_t>(id)].clear();
    if (f->phase == Phase::Startup || f->phase == Phase::Active || f->phase == Phase::Recovery) { Enter(*f, Phase::Idle); f->desiredVelocity = {}; }
    for (Fighter& other : fighters_) if (other.phase == Phase::Held && (other.id == id || other.heldBy == id)) Enter(other, Phase::Idle);
    std::erase_if(projectiles_, [&](const Projectile& p) { const MoveDef* move = MoveAt(f->def, p.moveIndex); return p.owner == id && !(move && move->harmsAll); });
    for (Prop& prop : props_) if (prop.def.kind != PropKind::Pot && prop.def.carrier == id) prop.def.side = team;
    Tell(WorldEventKind::TeamChanged, id, -1, f->position, f->def.id);
}

// ---- Lying down and getting up --------------------------------------------------------------------------------------------------

// The engine may drain health directly, for example after a fall.
void CombatWorld::Collapse(Fighter& f) {
    f.health = 0.0f;
    Enter(f, LiesFor(f) > 0 ? Phase::Down : Phase::Dead);
    Fallen(f);
}

void CombatWorld::Bury(Fighter& f) {
    const bool listed = f.lies > 0;                  // the others who lie there have never told of it, and chapters 1 to 4 hold to that
    f.health = 0.0f;
    f.answers = f.lies = 0;
    Enter(f, Phase::Dead);
    if (listed) Tell(WorldEventKind::Expired, f.id, -1, f.position, f.def.id);
}

void CombatWorld::StandUp(Fighter& f, float share) {
    f.health = std::max(1.0f, f.def.maxHealth * std::min(share, 1.0f));
    f.posture = 0.0f;
    f.hitstop = f.slowTicks = f.holdImmune = f.pushTicks = 0;
    Enter(f, Phase::Idle);
    f.staggerImmune = f.def.staggerImmunity;
    Tell(WorldEventKind::Raised, f.id, -1, f.position, f.def.id);
}

void CombatWorld::Raise(FighterId id, float share) {
    Fighter* f = FindMutable(id);
    if (f && f->phase == Phase::Down && share > 0.0f) StandUp(*f, share);
}

bool CombatWorld::SitDown(FighterId id) {
    Fighter* f = FindMutable(id);
    if (!f || f->out || f->phase == Phase::Dead) return false;
    std::erase_if(buffer_, [&](const Buffered& b) { return b.id == id; });
    f->health = std::max(1.0f, f->health);
    f->posture = 0.0f;
    f->hitstop = f->slowTicks = f->pushTicks = 0;
    f->undying = f->unseen = false;
    f->rising = 0;
    f->seated = true;
    Enter(*f, Phase::Idle);
    f->desiredVelocity = {};
    f->out = true;                                                                      // from here on LetGo frees whom he holds
    return true;
}

void CombatWorld::FallTogether(Team team) {
    for (Fighter& f : fighters_) {
        if (f.rising > 0 && f.risesFor == team) { f.rising = 0; f.seated = true; }
        if (f.team != team || f.out || f.phase == Phase::Dead) continue;
        f.health = 0.0f;
        Enter(f, Phase::Dead);
    }
}

// The end of whoever holds the hook, a blow that stops him included, frees its victim. Whom to let go is settled before anybody is, so
// that the order of the fighters cannot matter.
void CombatWorld::LetGo() {
    std::vector<FighterId> freed;
    for (const Fighter& f : fighters_) {
        if (f.phase != Phase::Held) continue;
        const Fighter* holder = Find(f.heldBy);
        if (!holder || !InFight(*holder) || holder->phase == Phase::Stagger || holder->phase == Phase::Broken || holder->phase == Phase::Held) freed.push_back(f.id);
    }
    for (const FighterId id : freed) Enter(fighters_[static_cast<std::size_t>(id)], Phase::Idle);
}

// ---- One step -------------------------------------------------------------------------------------------------------------------

bool CombatWorld::RemoveProjectile(ProjectileId id, float afterMetres) {
    const auto shot = std::find_if(projectiles_.begin(), projectiles_.end(), [&](const Projectile& p) { return p.id == id; });
    if (shot == projectiles_.end()) return false;
    if (afterMetres > 0.0f) shot->stopAfter = afterMetres; else projectiles_.erase(shot);
    return true;
}

ProjectileId CombatWorld::TurnShot(ProjectileId id, FighterId by, float share) {
    Fighter* turner = FindMutable(by);
    const auto shot = std::find_if(ended_.begin(), ended_.end(), [&](const Projectile& p) { return p.id == id; });
    if (!turner || shot == ended_.end() || shot->owner == by || !(share > 0.0f)) return 0;
    const Fighter& owner = *Find(shot->owner);
    const MoveDef* flown = MoveAt(owner.def, shot->moveIndex);
    if (!flown || flown->blockOnly || flown->projectileSpeed <= 0.0f) return 0;
    // A shot strikes with a move of its owner, so the one who turns it gets that move, weaker. No button of his names it.
    MoveDef move = *flown;
    move.damage *= share;
    move.postureDamage *= share;
    move.next.clear();
    int index = FindMove(turner->def, move.id);
    if (index < 0) { index = static_cast<int>(turner->def.moves.size()); turner->def.moves.emplace_back(); }
    turner->def.moves[static_cast<std::size_t>(index)] = move;
    const Vec2 way = UnitOr(owner.position - shot->position, UnitOr(shot->velocity * -1.0f, turner->facing));
    const float flight = std::min(move.range / move.projectileSpeed * static_cast<float>(kTicksPerSecond), static_cast<float>(kMaxProjectileTicks));
    projectiles_.push_back({++shots_, by, index, ++swings_, shot->position, shot->position, way * move.projectileSpeed, static_cast<Tick>(flight) + 1, -1.0f, {}});
    return shots_;
}

void CombatWorld::Step(bool integrateMovement) {
    ++now_;
    std::erase_if(events_, [&](const CombatEvent& e) { return e.tick < now_; });
    std::erase_if(worldEvents_, [&](const WorldEvent& e) { return e.tick < now_; });
    ended_.clear();
    stepping_ = true;
    aged_ = false;
    told_ = 0;
    LetGo();
    if (!props_.empty()) Fly();
    Gain();
    const std::size_t count = fighters_.size();
    // Asked anew on every step, for whoever puts a fighter into the world may give him another def afterwards. The dead count as well: those who lie there wait for somebody to say that it is over.
    const bool musters = std::any_of(fighters_.begin(), fighters_.end(), [](const Fighter& f) { return CallsTheRoll(f.def); }), catches = std::any_of(fighters_.begin(), fighters_.end(), [](const Fighter& f) { return CanBeCaught(f.def); });
    std::vector<bool> frozen(count, false);

    // 1. Clocks, input and motion. Nothing here reads another fighter, so the order of fighters cannot matter.
    for (std::size_t n = 0; n < count; ++n) {
        Fighter& f = fighters_[n];
        ++f.unhurt;
        if (f.hitstop > 0) {
            frozen[n] = true;
            --f.hitstop;
            if (const MoveDef* move = MoveAt(f.def, f.moveIndex); move && move->unbroken) ++f.owed;
            f.desiredVelocity = {};
            for (Buffered& b : buffer_) if (b.id == f.id) ++b.expires;                 // presses made during the freeze still count
            continue;
        }
        if (f.health <= 0.0f && f.phase != Phase::Dead && f.phase != Phase::Down && !f.out) Collapse(f);     // nothing befalls those who are out
        if (f.phase == Phase::Dead || f.phase == Phase::Down) {
            f.desiredVelocity = {};
            std::erase_if(buffer_, [&](const Buffered& b) { return b.id == f.id; });
            if (f.phase == Phase::Dead) continue;
            if (f.answers > 0) {                                                        // his name has been read
                if (--f.answers > 0) continue;
                f.answered = true;
                StandUp(f, f.answersWith);
            } else {
                if (++f.phaseTick < LiesFor(f)) continue;
                if (!f.undying || f.def.downTicks <= 0) { Bury(f); continue; }
                StandUp(f, kUndyingShare);
            }
        }
        if (f.out && f.phase != Phase::Idle && f.phase != Phase::Stagger && f.phase != Phase::Broken) Enter(f, Phase::Idle);         // no blow of his lands any more
        Advance(f);

        Vec2 wish;
        float distance = 0.0f;
        bool parryReady = true, stanceQueued = false, releaseQueued = false;
        for (std::size_t i = 0; i < buffer_.size();) {
            if (buffer_[i].id != f.id) { ++i; continue; }
            const Command& command = buffer_[i].command;
            const CommandKind kind = command.kind;
            bool done = false, opensParry = false;
            if (kind == CommandKind::None) {
                parryReady = false;
            } else if (kind == CommandKind::Move) {
                wish = command.direction;
                distance = command.distance;
            } else if (kind == CommandKind::ReleaseGuard) {
                // A tap still gives the whole parry window: the guard drops only once the window has closed.
                const bool parrying = f.phase == Phase::Guard && f.phaseTick < f.parryTicks;
                releaseQueued = parrying || stanceQueued;
                done = !releaseQueued;
                if (done && (f.phase == Phase::Guard || f.phase == Phase::Brace)) Enter(f, Phase::Idle);
            } else if (releaseQueued && IsStance(kind)) {
                stanceQueued = true;                                                   // pressed before the released guard has dropped
            } else {
                const bool wasGuarding = f.phase == Phase::Guard;
                done = TryStart(f, command, parryReady);
                stanceQueued = !done && IsStance(kind);
                opensParry = done && !wasGuarding && f.phase == Phase::Guard && parryReady && f.parryTicks > 0;
            }
            const bool expired = kind != CommandKind::ReleaseGuard && buffer_[i].expires <= now_;
            if (done || expired) buffer_.erase(buffer_.begin() + static_cast<std::ptrdiff_t>(i)); else ++i;
            if (opensParry) buffer_.push_back({f.id, {}, now_ + f.parryTicks + kReparryTicks - 1});
        }
        UpdateMotion(f, wish, distance);
        Regenerate(f);
    }
    Bear();
    if (!baton_.empty()) Obey();
    if (std::any_of(fighters_.begin(), fighters_.end(), [](const Fighter& f) { return f.reading.window > 0; })) ReadKeys();
    Turn();
    Contest();
    Carry();

    // 2. Find every contact before applying any, so two fighters who strike on the same tick trade blows whatever their ids.
    std::vector<Contact> contacts;
    const auto meet = [&](const Fighter& f, const Fighter& t, int moveIndex, int swing, bool ranged, Vec2 direction, Vec2 toward) {
        const MoveDef& move = f.def.moves[static_cast<std::size_t>(moveIndex)];
        Contact c;
        c.attacker = f.id; c.target = t.id; c.moveIndex = moveIndex; c.swing = swing; c.ranged = ranged; c.telegraph = move.telegraph; c.direction = direction;
        c.outcome = Judge(t, move.telegraph, move.blockOnly, toward);
        c.damage = move.damage; c.postureDamage = move.postureDamage * f.gains.postureShare; c.guardCost = move.postureDamage * t.def.guardStaminaPerPosture;
        if (!ranged && f.action.read && t.reading.window > 0 && t.phase != Phase::Stagger && t.phase != Phase::Broken && t.phase != Phase::Held) {
            c.outcome = HitOutcome::Parried;
            c.counterPosture = t.reading.posture * f.parryTaken;
        } else if (!ranged && c.outcome != HitOutcome::Braced && GivesBack(t, f, toward)) {
            c.outcome = HitOutcome::Braced;
            c.counterDamage = t.def.counter.health;
            c.counterPosture = t.def.counter.posture;
        } else if (c.outcome == HitOutcome::Blocked) {
            const float share = move.blockScale * GuardShare(t.def, move.postureDamage) * t.gains.guardShare;
            c.postureDamage *= share;
            c.guardCost *= share;
        } else if (c.outcome == HitOutcome::Parried) {
            const MoveDef* parry = NamedMove(t.def, t.def.parryMove);
            c.counterPosture = (parry ? parry->postureDamage : move.postureDamage) * (move.telegraph == Telegraph::Heavy ? t.def.heavyParry : 1.0f) * f.parryTaken * t.gains.postureShare;
        } else if (c.outcome == HitOutcome::Braced) {
            const MoveDef* brace = NamedMove(t.def, t.def.braceMove);
            c.counterDamage = brace ? brace->damage : move.damage;                     // without one, the charge's own force is turned back
            c.counterPosture = (brace ? brace->postureDamage : move.postureDamage) * t.gains.postureShare;
        }
        contacts.push_back(c);
        return c.outcome;
    };
    const auto meets = [&](const std::vector<FighterId>& hit, const Fighter& f, bool harmsAll, const Fighter& t) {
        return CanMeet(f, harmsAll, t) && std::find(hit.begin(), hit.end(), t.id) == hit.end();
    };
    std::vector<Projectile> loosed;
    for (std::size_t n = 0; n < count; ++n) {
        const Fighter& f = fighters_[n];
        const MoveDef* move = MoveAt(f.def, f.moveIndex);
        if (frozen[n] || f.phase != Phase::Active || !move || f.action.kind == CommandKind::Plant || f.action.kind == CommandKind::Order) continue;
        if (move->blast.radius > 0.0f) {
            if (f.phaseTick == 0) Throw(f, *move);
            continue;
        }
        if (move->projectileSpeed > 0.0f) {
            if (f.phaseTick != 0) continue;
            const float flight = std::min(move->range / move->projectileSpeed * static_cast<float>(kTicksPerSecond), static_cast<float>(kMaxProjectileTicks));
            const Vec2 muzzle = f.position + f.facing * f.def.radius;
            loosed.push_back({++shots_, f.id, f.moveIndex, f.action.swing, muzzle, muzzle, f.facing * move->projectileSpeed, static_cast<Tick>(flight) + 1, -1.0f, {}});
            continue;
        }
        if (move->lane || !move->touches) continue;
        if (!props_.empty()) Sweep(f, *move);                                          // things first: a Cover that does not withstand it shelters nobody
        float post = 0.0f;
        const bool posted = !move->caughtBy.empty() && PostBefore(f, *move, post);
        for (std::size_t m = 0; m < count; ++m) {
            const Fighter& t = fighters_[m];
            if (posted && DotOf(t.position - f.position, f.facing) > post) continue;    // the post has it
            if (!meets(alreadyHit_[n], f, move->harmsAll, t) || !SectorTouches(f.position, f.facing, *move, t.position, t.def.radius, f.action.arcDegrees)) continue;
            if (move->breaks > 0) {
                const Vec2 back = f.position - t.position;
                if (Sheltered(props_, t.position, UnitOr(back, {1.0f, 0.0f}), LengthOf(back), f.id)) continue;
            }
            alreadyHit_[n].push_back(t.id);
            meet(f, t, f.moveIndex, f.action.swing, false, f.facing, UnitOr(f.position - t.position, f.facing * -1.0f));
        }
    }
    for (std::size_t k = 0; k < projectiles_.size();) {
        Projectile& p = projectiles_[k];
        const Fighter& owner = fighters_[static_cast<std::size_t>(p.owner)];
        const MoveDef* move = MoveAt(owner.def, p.moveIndex);
        const Vec2 step = p.velocity * kFixedDt, direction = UnitOr(p.velocity, {1.0f, 0.0f});
        float length = LengthOf(step);
        const bool covered = p.stopAfter >= 0.0f && p.stopAfter <= length;
        if (covered) length = p.stopAfter; else if (p.stopAfter >= 0.0f) p.stopAfter -= length;
        bool spent = !move;
        float solidAt = 0.0f;
        const PropId solid = spent || props_.empty() ? 0 : Stops(p, direction, length + kBodyReach, solidAt);
        const bool stopped = solid != 0 && solidAt <= length;
        if (stopped) length = solidAt;
        while (!spent) {                        // whoever dodges lets the shot fly on to the next body in line
            std::size_t first = count;
            float firstAt = 0.0f;
            for (std::size_t m = 0; m < count; ++m) {
                const Fighter& t = fighters_[m];
                if (!meets(p.hit, owner, move->harmsAll, t)) continue;
                const Vec2 offset = t.position - p.position;
                const float along = DotOf(offset, direction), aside = CrossOf(offset, direction), radius = t.def.radius + kProjectileRadius;
                const float inside = radius * radius - aside * aside;
                if (inside < 0.0f) continue;
                const float half = std::sqrt(inside), enter = along - half;
                if (along + half < 0.0f || enter > length || (solid != 0 && along > solidAt)) continue;      // it would have to go through the cover to reach the middle of him
                if (first == count || enter < firstAt) { first = m; firstAt = enter; }
            }
            if (first == count) break;
            p.hit.push_back(fighters_[first].id);
            const HitOutcome outcome = meet(owner, fighters_[first], p.moveIndex, p.swing, true, direction, direction * -1.0f);
            contacts.back().shot = p.id;
            spent = outcome != HitOutcome::Dodged && outcome != HitOutcome::PerfectDodge;
            if (spent) length = std::max(firstAt, 0.0f);
        }
        if (!spent && stopped) {
            HitProp(solid, 1, move->postureDamage, owner.id, p.position + direction * std::max(solidAt, 0.0f));
            spent = true;
        }
        p.from = p.position;
        if (--p.ttl <= 0 || covered) spent = true;
        p.position = p.position + (spent ? direction * length : step);
        if (!spent) { ++k; continue; }
        ended_.push_back(std::move(p));
        projectiles_.erase(projectiles_.begin() + static_cast<std::ptrdiff_t>(k));
    }

    for (Projectile& p : loosed) projectiles_.push_back(std::move(p));                  // the engine sees a shot before it first moves
    for (Prop& prop : props_) prop.from = prop.position;

    for (const auto& [id, who] : Endangered()) {
        Hazard& hazard = *FindHazardMutable(id);
        const HazardDef& def = hazard.def;
        const Fighter& t = fighters_[static_cast<std::size_t>(who)];
        Contact c;
        c.attacker = def.owner != who && Find(def.owner) ? def.owner : kNoFighter;
        c.target = who; c.swing = -1; c.ranged = true; c.telegraph = def.telegraph; c.hazard = id;
        c.direction = def.lane ? UnitOr(def.to - def.from, {1.0f, 0.0f}) : UnitOr(t.position - def.from, t.facing * -1.0f);
        c.outcome = Judge(t, def.telegraph, def.blockOnly, c.direction * -1.0f);
        if (c.outcome == HitOutcome::Dodged || c.outcome == HitOutcome::PerfectDodge) {
            if (def.lane) continue;                                                     // he may still get out of it, and it may still get him
            c.outcome = HitOutcome::Hit;
        }
        if (c.outcome == HitOutcome::Braced) c.outcome = HitOutcome::Hit;                // there is no body on the other end of the spear
        c.canStagger = def.postureDamage > 0.0f;                                        // fire burns, but it does not trip
        c.damage = def.damage; c.postureDamage = def.postureDamage; c.guardCost = def.postureDamage * t.def.guardStaminaPerPosture;
        if (c.outcome == HitOutcome::Blocked) {
            const float share = def.blockScale * GuardShare(t.def, def.postureDamage) * t.gains.guardShare;
            c.postureDamage *= share;
            c.guardCost *= share;
        }
        contacts.push_back(c);
        const auto before = std::find_if(hazard.hurt.begin(), hazard.hurt.end(), [&, one = who](const Hazard::Touched& touched) { return touched.id == one; });
        if (before != hazard.hurt.end()) before->again = now_ + def.every; else hazard.hurt.push_back({who, now_ + def.every});
    }
    if (!baton_.empty()) VolleyContacts(contacts);
    if (!hazards_.empty()) Age();
    aged_ = true;
    if (!props_.empty()) for (std::size_t i = props_.size(); i-- > 0;) if (props_[i].falls > 0 && now_ >= props_[i].falls) BreakProp(props_[i].id, props_[i].by);

    // 3. Apply them one by one.
    for (Contact& c : contacts) {
        if (!InFight(fighters_[static_cast<std::size_t>(c.target)])) continue;          // killed by an earlier contact this tick
        if (!baton_.empty() && AtTheMen(c)) { c.ignored = true; continue; }
        if (hooks_) hooks_->OnContact(*this, c);
        if (!c.ignored) Apply(c);
        if (catches && !c.ranged && c.outcome != HitOutcome::Dodged && c.outcome != HitOutcome::PerfectDodge) fighters_[static_cast<std::size_t>(c.attacker)].landed = true;
    }
    if (catches) Catch();
    // Hooks take hold when every blow of the step has landed, and ropes after them: a blow frees only somebody who was Held before it, whatever
    // the ids. Of two hooks on the same tick the one with the lower id has him.
    for (const bool hooked : {true, false}) for (const Contact& c : contacts) {
        if (c.hazard >= 0 || !c.canStagger || c.result != HitOutcome::Hit || c.outcome == HitOutcome::Braced) continue;      // of a brace it is the attacker who was hit
        const MoveDef& move = fighters_[static_cast<std::size_t>(c.attacker)].def.moves[static_cast<std::size_t>(c.moveIndex)];
        if ((move.hold > 0) == hooked) Seize(fighters_[static_cast<std::size_t>(c.target)], move, c.attacker);
    }
    Clear();
    if (!baton_.empty()) Serve();
    if (musters) Muster();
    if (hooks_) {
        TellHooks();
        hooks_->AfterStep(*this, contacts);
        TellHooks();
    }

    if (integrateMovement) for (Fighter& f : fighters_) f.position = f.position + f.desiredVelocity * kFixedDt;
    Carry();
    stepping_ = false;
}

// By index and by copy: whoever listens may set off the next event.
void CombatWorld::TellHooks() {
    while (hooks_ && told_ < worldEvents_.size() && told_ < kMostTold) {
        const WorldEvent event = worldEvents_[told_++];
        hooks_->OnWorldEvent(*this, event);
    }
}

// HitOutcome::Miss is never reported: a swing that touches nobody has no target to name.
void CombatWorld::Apply(Contact& c) {
    const Hazard* hazard = c.hazard >= 0 ? FindHazard(c.hazard) : nullptr;
    if (c.hazard >= 0 && !hazard) return;                                              // a hook has just taken it away
    Fighter* const attacker = FindMutable(c.attacker);                                 // nobody, when it is nobody's fault
    Fighter& target = fighters_[static_cast<std::size_t>(c.target)];
    const MoveDef* const move = hazard ? nullptr : &attacker->def.moves[static_cast<std::size_t>(c.moveIndex)];
    const std::string& cause = hazard ? hazard->def.cause : move->id;
    const bool unbroken = move && move->unbroken;
    const auto stop = [&](const MoveDef* answer) {
        const Tick own = hazard ? hazard->def.hitstop : move->hitstop;
        return unbroken ? kUnbrokenHitstop : answer ? std::max(own, answer->hitstop) : own;
    };
    // A shot freezes only the body it reaches; its owner is not part of the clash.
    const auto freezeBoth = [&](Tick ticks) { Freeze(target, ticks); if (!c.ranged) Freeze(*attacker, ticks); };
    const auto settle = [&](Fighter& struck, Suffered suffered) {
        c.result = suffered.outcome;
        c.lost = suffered.damage;
        if (suffered.outcome == HitOutcome::Killed) Fallen(struck);
    };
    const auto shove = [&] {
        if (!move || move->push <= 0.0f || !c.canStagger || !InFight(target)) return;
        target.push = (c.ranged ? c.direction : UnitOr(target.position - attacker->position, c.direction)) * move->push;
        target.pushTicks = kPushTicks;
    };
    c.result = c.outcome;
    switch (c.outcome) {
        case HitOutcome::PerfectDodge:                                                 // gives back what the dodge cost
            target.stamina = std::min(target.def.maxStamina, target.stamina + target.action.staminaCost);
            Report(c.outcome, c.attacker, c.target, cause, 0.0f);
            break;
        case HitOutcome::Dodged:
            Report(c.outcome, c.attacker, c.target, cause, 0.0f);
            break;
        case HitOutcome::Blocked:
            if (target.phase != Phase::Broken) {
                // Guard is the only answer to an undodgeable attack besides distance, so it holds however little is left of either bar.
                const bool holds = c.telegraph == Telegraph::Undodgeable;
                const float limit = holds ? std::max(target.posture, target.def.maxPosture * 0.99f) : target.def.maxPosture;
                target.posture = std::min(limit, target.posture + c.postureDamage * target.postureTaken * target.fieldShare);
                target.stamina = std::max(0.0f, target.stamina - c.guardCost);
                if (!holds && (target.posture >= target.def.maxPosture || (c.guardCost > 0.0f && target.stamina <= 0.0f))) {
                    target.posture = target.def.maxPosture;                             // Broken always means a full bar
                    Enter(target, Phase::Broken);
                    c.result = HitOutcome::PostureBroken;
                }
            }
            shove();
            Report(c.result, c.attacker, c.target, cause, 0.0f);
            freezeBoth(stop(nullptr));
            break;
        case HitOutcome::Parried: {
            Report(c.outcome, c.attacker, c.target, cause, 0.0f);
            std::erase_if(buffer_, [&](const Buffered& b) { return b.id == target.id && b.command.kind == CommandKind::None; });
            const MoveDef* parry = NamedMove(target.def, target.def.parryMove);
            if (!c.ranged) {
                const Suffered suffered = Strike(*attacker, 0.0f, c.counterPosture, unbroken ? Impact::Normal : Impact::Deflect, c.target, !unbroken);
                if (suffered.outcome == HitOutcome::PostureBroken) { settle(*attacker, suffered); Report(c.result, c.target, c.attacker, parry ? parry->id : cause, 0.0f); }
            }
            freezeBoth(stop(parry));
            break;
        }
        case HitOutcome::Braced: {
            Report(c.outcome, c.attacker, c.target, cause, 0.0f);
            const MoveDef* brace = NamedMove(target.def, target.def.braceMove);
            if (!c.ranged) {
                const Suffered suffered = Strike(*attacker, c.counterDamage, c.counterPosture, Impact::Stop, c.target);
                if (suffered.outcome != HitOutcome::Miss) { settle(*attacker, suffered); Report(c.result, c.target, c.attacker, brace ? brace->id : cause, c.lost); }
            }
            freezeBoth(stop(brace));
            break;
        }
        case HitOutcome::Miss: case HitOutcome::Hit: case HitOutcome::Killed: case HitOutcome::PostureBroken:
            settle(target, Strike(target, c.damage, c.postureDamage, c.stops && (Charging(target) || !Armoured(target)) ? Impact::Stop : Impact::Normal, c.attacker, c.canStagger));
            shove();
            Report(c.result, c.attacker, c.target, cause, c.lost);
            freezeBoth(stop(nullptr));
            break;
    }
}

}  // namespace hata
