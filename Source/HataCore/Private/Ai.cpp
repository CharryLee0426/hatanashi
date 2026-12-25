// Attack tokens and what enemy and boss brains share.
#include "AiShared.h"
#include <tuple>

namespace hata {

// The ambusher stands beside the others: he fills none of their places, but he counts among the four who can be at it at all.
bool AttackTokens::HasRoom(Tick now, TurnKind kind) const {
    const int hidden = static_cast<int>(std::count_if(held_.begin(), held_.end(), [](const Held& held) { return held.kind == TurnKind::Ambusher; }));
    const bool drum = std::any_of(beats_.begin(), beats_.end(), [&](const Beat& beat) { return now < beat.until; });
    const int room = drum ? std::max(capacity_, std::min(capacity_ + 1, kMostAttackers)) : capacity_;
    if (kind == TurnKind::Ambusher) return hidden == 0 && InUse() < kMostAttackers;
    return InUse() - hidden < room && (hidden == 0 || InUse() < kMostAttackers);
}
bool AttackTokens::Hold(FighterId id, Tick now, Tick holdTicks, TurnKind kind) {
    Expire(now);
    const Tick until = now + std::max(holdTicks, 1);
    for (Held& held : held_) if (held.id == id) { held.until = std::max(held.until, until); return true; }
    if (id < 0 || !HasRoom(now, kind)) return false;
    held_.push_back({id, until, kind});
    return true;
}
bool AttackTokens::TryAcquire(FighterId id, Tick now, Tick holdTicks) { return Hold(id, now, holdTicks, TurnKind::Common); }
void AttackTokens::Release(FighterId id) {
    std::erase_if(held_, [&](const Held& held) { return held.id == id; });
    std::erase_if(booked_, [&](const Booked& booked) { return booked.id == id; });       // a blow that has fallen needs no more care: the next one has at least 30 ticks of warning
}
void AttackTokens::Expire(Tick now) {
    std::erase_if(held_, [&](const Held& held) { return held.until <= now; });
    std::erase_if(booked_, [&](const Booked& booked) { return booked.blow.to < now; });
    std::erase_if(called_, [&](const Called& one) { return one.lands + kStillOnTime < now; });
}
bool AttackTokens::Holds(FighterId id) const { return std::any_of(held_.begin(), held_.end(), [&](const Held& held) { return held.id == id; }); }

void AttackTokens::Drum(Tick until, FighterId who, Vec2 at, float within) {
    std::erase_if(beats_, [&](const Beat& beat) { return beat.who == who; });
    if (until > 0) beats_.push_back({who, until, at, within});
}
bool AttackTokens::Hears(FighterId id, Vec2 at, Tick now) const {
    return std::any_of(beats_.begin(), beats_.end(), [&](const Beat& beat) { return beat.who != id && now < beat.until && beat.within > 0.0f && combat_detail::LengthOf(at - beat.at) <= beat.within; });
}
void AttackTokens::Call(FighterId id, Tick lands) {
    std::erase_if(called_, [&](const Called& one) { return one.id == id; });
    if (lands > 0) called_.push_back({id, lands});
}
Tick AttackTokens::CalledFor(FighterId id, Tick now) const {
    for (const Called& one : called_) if (one.id == id && now <= one.lands + kStillOnTime) return one.lands;
    return 0;
}
bool AttackTokens::InTurn(Tick now) const { return std::any_of(called_.begin(), called_.end(), [&](const Called& one) { return now <= one.lands; }); }
void AttackTokens::Overhear(const AttackTokens& others) { beats_ = others.beats_; called_ = others.called_; }

void AttackTokens::Book(FighterId id, const std::vector<Blow>& blows) {
    std::erase_if(booked_, [&](const Booked& booked) { return booked.id == id; });
    for (const Blow& blow : blows) booked_.push_back({id, blow});
}

bool AttackTokens::TryAcquire(FighterId id, Tick now, Tick holdTicks, const std::vector<Blow>& blows, TurnKind kind) {
    Expire(now);
    if (kind != TurnKind::Common) for (const Held& held : held_) if (held.kind == kind && held.id != id) return false;
    for (const Booked& booked : booked_) for (const Blow& blow : blows) if (booked.id != id && ai_detail::TooClose(booked.blow, blow)) return false;
    if (!Hold(id, now, holdTicks, kind)) return false;
    for (Held& held : held_) if (held.id == id && kind != TurnKind::Common) held.kind = kind;
    Book(id, blows);
    return true;
}

bool AttackTokens::TryAcquire(FighterId id, Tick now, Tick holdTicks, const MoveDef& move, Tick lands) {
    const std::vector<Blow> one{{move.telegraph, now + lands, now + lands + std::max(move.active, 1) - 1}};
    return TryAcquire(id, now, holdTicks, one, move.hold > 0 || move.slow > 0);
}

void AttackTokens::Keep(FighterId id, Tick now, Tick holdTicks, const std::vector<Blow>& blows, TurnKind kind) {
    Hold(id, now, holdTicks, kind);
    Book(id, blows);
}

int AttackersAllowed(const CombatWorld& world, int extra) {
    const FieldState* field = world.Field();
    int allowed = !field || field->owner == FieldOwner::Nobody ? 2 : field->owner == FieldOwner::Player ? 1 : 3;
    allowed += std::clamp(extra, -AttackTokens::kMostAttackers, AttackTokens::kMostAttackers);
    for (const Prop& prop : world.Props()) if (prop.def.kind == PropKind::Banner && prop.def.side == Team::Player && !prop.given) { ++allowed; break; }
    return std::clamp(allowed, 1, AttackTokens::kMostAttackers);
}

FighterId ChooseTarget(const CombatWorld& world, FighterId self, FighterId player, const std::vector<FighterId>& taken, FighterId keep) {
    constexpr float kWorthTurning = 1.5f;       // metres that somebody else must be nearer
    const Fighter* me = world.Find(self);
    if (me && me->team == Team::Enemy) for (const Fighter& f : world.Fighters()) if (f.holding == self && f.team != me->team && ai_detail::Alive(f)) return f.id;
    if (!me || me->team == Team::Enemy) return player;
    const Fighter* best = nullptr;
    float nearest = 0.0f;
    for (const Fighter& other : world.Fighters()) {
        if (other.team == me->team || !ai_detail::Alive(other) || std::find(taken.begin(), taken.end(), other.id) != taken.end()) continue;
        const float distance = combat_detail::LengthOf(other.position - me->position) - (other.id == keep ? kWorthTurning : 0.0f);
        if (!best || distance < nearest) { best = &other; nearest = distance; }
    }
    return best ? best->id : kNoFighter;
}

namespace ai_detail {

namespace { Vec2 Shorten(Vec2 a, float longest) { const float l = LengthOf(a); return l > longest ? a * (longest / l) : a; } }

const Fighter* LivingFoe(const CombatWorld& world, const Fighter& me, FighterId target) {
    const Fighter* foe = world.Find(target);
    return foe && Alive(*foe) && foe->team != me.team ? foe : nullptr;
}

// The limit is checked before the cast, because converting an out-of-range float is undefined.
Tick ToTicks(float ticks) {
    constexpr Tick kLongest = 36000;
    return ticks < static_cast<float>(kLongest) ? static_cast<Tick>(std::max(ticks, 0.0f)) : kLongest;
}
Tick FlightTicks(const MoveDef& move, float distance) { return move.projectileSpeed > 0.0f ? ToTicks(distance / move.projectileSpeed * static_cast<float>(kTicksPerSecond)) : 0; }
Tick RunTicks(const MoveDef& move, float distance) { return ToTicks(distance / std::max(move.lunge, 0.1f) * static_cast<float>(move.active)); }

// Uses the startup of this very swing, which a boon may have changed.
Tick SwingTicksLeft(const Fighter& f) {
    const MoveDef* move = CurrentMove(f);
    if (!move) return 0;
    return f.hitstop + (f.phase == Phase::Startup ? f.action.startup + move->active - f.phaseTick : f.phase == Phase::Active ? move->active - f.phaseTick : 0);
}

// Farthest distance between the two centres at which the move still hits a target that stands still in front.
float ReachOf(const MoveDef& move, float targetRadius) {
    if (move.projectileSpeed > 0.0f) return move.range;
    const float active = static_cast<float>(std::max(move.active, 1));
    return move.range + move.lunge * (active - 1.0f) / active + targetRadius;     // the last contact test comes before the last step
}

// Direction to where the target will be if it keeps walking. A dodge or a lunge says nothing about where it will go next.
Vec2 Lead(const Fighter& me, const Fighter& foe, Tick ticks) {
    const bool walking = foe.phase == Phase::Idle || foe.phase == Phase::Guard;
    const Vec2 drift = walking ? Shorten(foe.desiredVelocity, foe.def.moveSpeed) * (static_cast<float>(ticks) * kFixedDt) : Vec2{};
    return UnitOr(foe.position + drift - me.position, me.facing);
}

// Keeps allies about an arm's length apart, so that their attacks can be told apart on screen.
Vec2 Separation(const CombatWorld& world, const Fighter& me) {
    constexpr float kRoom = 1.7f;
    Vec2 push;
    for (const Fighter& other : world.Fighters()) {
        if (other.id == me.id || other.team != me.team || !Alive(other)) continue;
        const Vec2 offset = me.position - other.position;
        const float distance = LengthOf(offset);
        if (distance >= kRoom) continue;
        const Vec2 apart = me.id < other.id ? Vec2{0.0f, 1.0f} : Vec2{0.0f, -1.0f};   // both on the same spot
        push = push + UnitOr(offset, apart) * ((kRoom - distance) / kRoom);
    }
    return push;
}

Command Walk(Vec2 wish) { return {CommandKind::Move, Shorten(wish, 1.0f), {}}; }
Command Face(Vec2 direction) { return {CommandKind::Move, direction * 0.001f, {}}; }   // turns on the spot
Command Stand(const Fighter& me) {
    if (me.phase == Phase::Guard || me.phase == Phase::Brace) return {CommandKind::ReleaseGuard, {}, {}};
    return {CommandKind::Move, {}, {}};
}

Vec2 SideSpot(const Fighter& me, const Fighter& foe, Vec2 front, float leastDegrees, float mostDegrees, float distance) {
    const Vec2 ahead = UnitOr(front - foe.position, foe.facing), mine = UnitOr(me.position - foe.position, ahead);
    const Rotation least = RotationOf(std::clamp(leastDegrees, 0.0f, 180.0f)), most = RotationOf(std::clamp(mostDegrees, 0.0f, 180.0f));
    const float now = DotOf(ahead, mine), side = CrossOf(ahead, mine);
    if (now <= least.cos && now >= most.cos) return foe.position + mine * distance;
    const Rotation wanted = now > least.cos ? least : most;                             // the nearer edge; the cosine falls as the angle grows
    const bool left = std::fabs(side) > 1e-4f ? side > 0.0f : me.id % 2 == 0;           // straight before or behind him both ways are as long
    const float sine = left ? wanted.sin : -wanted.sin;
    return foe.position + Vec2{ahead.x * wanted.cos - ahead.y * sine, ahead.x * sine + ahead.y * wanted.cos} * distance;
}

Vec2 TurnTowards(Vec2 from, Vec2 to, float degrees) { return TurnToward(UnitOr(from, {1.0f, 0.0f}), UnitOr(to, from), degrees); }

void EndSwing(CombatWorld& world, FighterId self) {
    Fighter* me = world.FindMutable(self);
    if (!me || (me->phase != Phase::Startup && me->phase != Phase::Active && me->phase != Phase::Recovery)) return;
    me->phase = Phase::Idle;
    me->phaseTick = 0;
    me->moveIndex = -1;
    me->desiredVelocity = {};
}

// ---- Strings and blows ----------------------------------------------------------------------------------------------------------

namespace {

bool WantsDodge(Telegraph t) { return t == Telegraph::Unparryable; }
bool ForbidsDodge(Telegraph t) { return t == Telegraph::Undodgeable; }
const MoveDef* After(const FighterDef& fighter, const MoveDef& move) { return move.next.empty() ? nullptr : MoveAt(fighter, FindMove(fighter, move.next)); }
Tick RecoveryInString(const MoveDef& move) { return move.cancelFrom > 0 ? move.cancelFrom : move.recovery; }       // how much of it is left when the next one follows

// What Command::slow makes of a startup, as in Combat.cpp.
Tick SlowStartup(const MoveDef& move, float slow) { return slow > 1.0f ? static_cast<Tick>(static_cast<float>(move.startup) * std::min(slow, 4.0f) + 0.5f) : move.startup; }

// From the end of the active ticks of `move` to those of the last move of its string.
Tick RestOfString(const FighterDef& fighter, const MoveDef& move) {
    Tick ticks = 0;
    const MoveDef* at = &move;
    for (std::size_t n = 1; n < fighter.moves.size(); ++n) {                            // a string that runs in a circle ends as well
        const MoveDef* next = After(fighter, *at);
        if (!next) break;
        ticks += at->hitstop + RecoveryInString(*at) + next->startup + next->active;
        at = next;
    }
    return ticks;
}
// One blow, if it is one that wants a dodge or forbids it. Its first active tick lies between `from` and `to`.
void AddBlow(std::vector<Blow>& blows, const MoveDef& move, Tick from, Tick to) {
    if (!Harmful(move) || !(WantsDodge(move.telegraph) || ForbidsDodge(move.telegraph))) return;
    const bool blast = move.blast.radius > 0.0f;                                       // what is thrown strikes when it goes off, all at once
    const Tick later = blast ? move.blast.flight + move.blast.fuse : 0;
    blows.push_back({move.telegraph, from + later, to + later + (blast ? 0 : std::max(move.active, 1) - 1)});
}
// The rest of a string, when the startup of `next` begins between those two ticks and all of it is between `least` and `most` times as slow.
void AddRest(std::vector<Blow>& blows, const FighterDef& fighter, const MoveDef* next, Tick from, Tick to, float least, float most) {
    for (std::size_t n = 1; next && n < fighter.moves.size(); ++n) {
        from += SlowStartup(*next, least);
        to += SlowStartup(*next, most);
        AddBlow(blows, *next, from, to);
        from += next->active + RecoveryInString(*next);
        to += next->active + RecoveryInString(*next) + next->hitstop;                   // a blow that strikes freezes whoever strikes it
        next = After(fighter, *next);
    }
}
// The blows that are still to come of the swing somebody is in, and of the string that goes on from it, also while he is between two of them.
// Counted anew on every tick, because a hit may have frozen him.
std::vector<Blow> BlowsLeft(const Fighter& f, const MoveDef& move, Tick now) {
    std::vector<Blow> blows;
    const bool between = f.phase == Phase::Recovery;
    const Tick starts = now + f.hitstop + std::max(f.action.startup - f.phaseTick, 1), struck = now + f.hitstop - f.phaseTick;      // as if he had begun to strike on time
    if (f.phase == Phase::Startup) AddBlow(blows, move, starts, starts);
    if (f.phase == Phase::Active) AddBlow(blows, move, move.blast.radius > 0.0f ? struck : std::min(now + 1, struck + std::max(move.active, 1) - 1), struck);
    const Tick pause = RecoveryInString(move) - (between ? f.phaseTick : 0), owed = f.owed;
    if (between && pause < 1 && owed == 0) return blows;                                // he has let it drop, see NextInString
    // Command::slow is written down nowhere, but it shows in the startup of this swing, to within the rounding, and holds for all of the string.
    const bool slow = f.action.moveIndex == f.moveIndex && f.action.startup > move.startup;
    const float usual = static_cast<float>(std::max(move.startup, 1)), took = static_cast<float>(f.action.startup);
    const Tick ends = now + SwingTicksLeft(f), least = std::max(pause - owed - (move.unbroken ? f.hitstop : 0), 1), most = std::max(pause, 1) + (between ? 0 : move.hitstop);
    AddRest(blows, f.def, After(f.def, move), ends + least, ends + most,
        slow ? (took - 0.5f) / usual : 1.0f, slow ? (took + 0.5f) / usual : 1.0f);
    return blows;
}

}  // namespace

bool TooClose(const Blow& a, const Blow& b) {
    if (!(WantsDodge(a.telegraph) && ForbidsDodge(b.telegraph)) && !(ForbidsDodge(a.telegraph) && WantsDodge(b.telegraph))) return false;
    return a.from < b.to + AttackTokens::kApart && b.from < a.to + AttackTokens::kApart;
}

std::vector<FighterId> MenAhead(const CombatWorld& world, const Fighter& me, float metres, float aside) {
    std::vector<std::pair<float, FighterId>> found;
    if (const FieldState* field = world.Field()) for (const FighterId id : field->men) {
        const Fighter& other = *world.Find(id);
        if (other.team == me.team || !Alive(other)) continue;
        const Vec2 offset = other.position - me.position;
        const float along = DotOf(offset, me.facing);
        if (along > 0.0f && along <= metres && std::fabs(CrossOf(me.facing, offset)) <= aside) found.push_back({along, other.id});
    }
    std::sort(found.begin(), found.end());
    std::vector<FighterId> men;
    for (const auto& one : found) men.push_back(one.second);
    return men;
}

std::vector<PointDef> HidingPlaces(const CombatWorld& world) {
    constexpr float kBehind = 1.0f;             // metres between the point and the middle of its shelf
    std::vector<PointDef> places;
    for (const PointDef& point : world.Points()) {
        const auto shelters = [&](const Prop& prop) { return prop.def.kind == PropKind::Cover && prop.def.tag == "shelf" && LengthOf(prop.position - point.at) <= kBehind; };
        if (point.id == "hide" || (point.id == "hide_shelf" && std::any_of(world.Props().begin(), world.Props().end(), shelters))) places.push_back(point);
    }
    return places;
}

const MoveDef* NextInString(const Fighter& me) {
    const MoveDef* move = CurrentMove(me);
    return move && MayFollow(me, RecoveryInString(*move)) ? After(me.def, *move) : nullptr;
}

std::vector<Blow> BlowsOf(const FighterDef& fighter, const MoveDef& first, Tick lands, float slow) {
    std::vector<Blow> blows;
    AddBlow(blows, first, lands, lands);
    const Tick ends = lands + first.active + RecoveryInString(first);
    AddRest(blows, fighter, After(fighter, first), ends, ends + first.hitstop, slow, slow);
    return blows;
}

bool Clashes(const CombatWorld& world, const Fighter& me, const std::vector<Blow>& blows) {
    if (blows.empty()) return false;
    std::vector<Blow> others;
    for (const Fighter& other : world.Fighters()) {
        const MoveDef* move = CurrentMove(other);
        if (other.id == me.id || other.team != me.team || !Alive(other) || !move) continue;                // only a swing has a move, and its recovery
        const std::vector<Blow> his = BlowsLeft(other, *move, world.Now());
        others.insert(others.end(), his.begin(), his.end());
    }
    for (const Hazard& hazard : world.Hazards()) {
        // Only what still has to go off. A fire that burns already is a place to keep out of, not a blow.
        if (hazard.def.harms == Harms::Enemies || hazard.age >= hazard.def.warn) continue;
        const Tick from = world.Now() + hazard.def.warn - hazard.age;
        others.push_back({hazard.def.telegraph, from, from});
    }
    for (const Blow& blow : blows) for (const Blow& other : others) if (TooClose(blow, other)) return true;
    return false;
}
bool Clashes(const CombatWorld& world, const Fighter& me, const MoveDef& first, float slow) { return Clashes(world, me, BlowsOf(me.def, first, world.Now() + 1 + SlowStartup(first, slow), slow)); }

// ---- What the brain of an ordinary enemy is built from -------------------------------------------------------------------------------

namespace {

constexpr Tick kRally = 1;                      // after a stagger an enemy decides at once: any later, and the same blow again beats its answer
constexpr Tick kStepsUpFor = 60;                // whoever has been called has so long to come near enough, before he has to begin the slowest of his blows

bool IsBossId(const Fighter& f) { return std::string_view(f.def.id).substr(0, 5) == "boss_"; }
bool IsLoosed(const MoveDef& move) { return move.projectileSpeed > 0.0f || move.blast.radius > 0.0f; }
// Whether something that he has loosed is still in the air, or lies there and has not gone off yet.
bool IsUnderWay(const CombatWorld& world, FighterId self) {
    return std::any_of(world.Projectiles().begin(), world.Projectiles().end(), [&](const Projectile& shot) { return shot.owner == self; })
        || std::any_of(world.Hazards().begin(), world.Hazards().end(), [&](const Hazard& hazard) { return hazard.def.owner == self && hazard.age < hazard.def.warn; });
}
// What a drum in his ears does to whoever is being struck, for the time between two blows is halved for him too: he gets over a cut in half the time, and a blow that he has
// begun is not cut short by hits. A parry, a brace and a broken posture stop him for as long as ever, and so does whatever holds somebody for a time of its own.
void Presses(Fighter& me) {
    me.drummed = true;                          // see MusterDef::breaks
    // While he strikes he is immune, see below, and on the tick on which a stagger begins that still shows: then it was no cut that stopped him.
    if (me.phase == Phase::Stagger && me.phaseTick == 0 && me.staggerImmune == 0 && me.staggerTicks == me.def.staggerTicks) me.staggerTicks = (me.def.staggerTicks + 1) / 2;
    const MoveDef* move = CurrentMove(me);
    if (move && Harmful(*move) && (me.phase == Phase::Startup || me.phase == Phase::Active)) me.staggerImmune = std::max(me.staggerImmune, 2);       // one of them goes before the hits of this tick are counted
}
// Any move that holds or slows makes him a grappler, whatever else he can do: DESIGN.md 3.2 allows one in a group to be at it.
TurnKind KindOf(const EnemyDef& def) {
    const auto& moves = def.fighter.moves;
    if (def.archetype == Archetype::Grappler || std::any_of(moves.begin(), moves.end(), [](const MoveDef& move) { return move.hold > 0 || move.slow > 0; })) return TurnKind::Grappler;
    return def.archetype == Archetype::Ambusher ? TurnKind::Ambusher : TurnKind::Common;
}

// ThinkBoss is given no tokens. A living boss therefore owns one for good and its helpers share the rest, so a room with a boss needs at least
// two. All bodies of a boss own that one together, in the name of the first, whether he still stands or not.
void KeepTokenOfBoss(const CombatWorld& world, Team team, AttackTokens& tokens) {
    const Fighter* first = nullptr;
    bool stands = false;
    for (const Fighter& f : world.Fighters()) {
        if (f.team != team || !IsBossId(f)) continue;
        if (!first) first = &f;
        stands = stands || Alive(f);
    }
    if (stands) tokens.TryAcquire(first->id, world.Now(), kTicksPerSecond);
}

}  // namespace

// An arrow in the air is still an attack the player has to read, so whoever loosed it keeps the token until it has gone by; and so is a pot on
// the ground until it has gone off.
Tick TokenTicks(const MoveDef& move, Tick swing, float distance) {
    return swing + kHoldSlack + (move.projectileSpeed > 0.0f ? FlightTicks(move, distance + 2.0f) + 2 : 0) + (move.blast.radius > 0.0f ? move.blast.flight + move.blast.fuse : 0);
}

Mind Attend(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m{def, memory, world, tokens, rng, world.Find(self), nullptr, world.Now(), {}, 0.0f, Moment::Gone};
    const auto forget = [&] { memory.step = 0; memory.mechanicState.clear(); };
    if (!m.me || !Alive(*m.me)) { tokens.Release(self); tokens.Drum(0, self); tokens.Call(self, 0); forget(); return m; }
    const Fighter& me = *m.me;
    KeepTokenOfBoss(world, me.team, tokens);
    if (memory.rest != memory.timer) { memory.rest = memory.timer; memory.heard = 0; }                       // another pause has begun, with the blow after which it comes
    if (tokens.Hears(self, me.position, m.now)) {
        ++memory.heard;
        Presses(*world.FindMutable(self));
    }

    m.foe = LivingFoe(world, me, target);
    m.toward = me.facing;
    if (m.foe) {
        const Vec2 offset = m.foe->position - me.position;
        m.toward = UnitOr(offset, me.facing);
        m.distance = LengthOf(offset);
    }
    const MoveDef* move = CurrentMove(me);
    if (move && (me.phase == Phase::Startup || me.phase == Phase::Active)) {
        if (Harmful(*move)) tokens.Keep(self, m.now, TokenTicks(*move, SwingTicksLeft(me) + RestOfString(me.def, *move), m.foe ? m.distance : move->range), BlowsLeft(me, *move, m.now), KindOf(def));
        m.moment = Moment::Swinging;
        return m;
    }
    if (!m.foe) { tokens.Release(self); forget(); m.moment = Moment::Alone; return m; }
    // Only what has left his hand keeps his token, and no longer than TokenTicks says. The archer of chapter 1 keeps it when he is struck before he
    // has loosed as well: that is how the chapter was tuned, and it must stay as it is.
    const bool looses = std::any_of(def.fighter.moves.begin(), def.fighter.moves.end(), IsLoosed), keeps = def.archetype == Archetype::Archer ? looses : looses && IsUnderWay(world, self);
    if (me.hitstop > 0 || (me.phase != Phase::Idle && me.phase != Phase::Guard && me.phase != Phase::Brace)) {
        const bool struck = me.phase == Phase::Stagger || me.phase == Phase::Broken;
        const bool string = me.phase == Phase::Recovery && move && After(me.def, *move);
        if (!keeps && !string) tokens.Release(self);
        if (struck) { forget(); tokens.Call(self, 0); memory.timer = memory.nextThink = m.now + kRally; }     // and nobody waits for a drum before he answers
        m.moment = Moment::Struck;
        return m;
    }
    if (memory.nextThink == 0) {                                // first call: nobody attacks on arrival or thinks in step with the others
        memory.nextThink = m.now + 1 + static_cast<Tick>(rng.Below(static_cast<std::uint32_t>(std::max(def.thinkInterval, 1))));
        memory.timer = m.now + (looses ? 0 : 8) + static_cast<Tick>(rng.Below(45));                        // a shot takes longer to prepare than a cut
    }
    if (!keeps && memory.step == 0) tokens.Release(self);
    m.moment = Moment::Free;
    return m;
}

namespace {
// From now to the tick on which this move reaches the foe where he stands, if it is submitted on this very tick.
Tick TicksTo(const Mind& m, const MoveDef& move) {
    const float skin = m.foe ? m.foe->def.radius : 0.0f, gap = std::max(m.distance - skin - (move.telegraph == Telegraph::Charge ? move.range : m.me->def.radius), 0.0f);
    return 1 + move.startup + (move.blast.radius > 0.0f ? move.blast.flight + move.blast.fuse : move.projectileSpeed > 0.0f ? 1 + FlightTicks(move, gap) : move.telegraph == Telegraph::Charge ? RunTicks(move, gap) : 0);
}
}  // namespace

// For a moment after a stagger nothing can stagger him again. He uses that to strike back at a player who just keeps swinging.
bool WantsTurn(Mind& m, float eagerness) {
    if (const Tick lands = m.tokens.CalledFor(m.me->id, m.now)) {
        Tick slowest = 0;
        for (const MoveDef& move : m.me->def.moves) if (Harmful(move)) slowest = std::max(slowest, TicksTo(m, move));
        return lands - m.now <= slowest + kStepsUpFor;
    }
    // He has had his, or has missed it. Whoever has been staggered answers all the same, and whoever is kept busy is no part of this.
    if (m.tokens.InTurn(m.now) && m.me->staggerImmune == 0 && !(m.foe && m.foe->holding == m.me->id)) return false;
    if (m.now < m.memory.nextThink) return false;
    m.memory.nextThink = m.now + (m.tokens.Hears(m.me->id, m.me->position, m.now) ? std::max(m.def.thinkInterval / 2, 1) : m.def.thinkInterval);
    if (m.me->staggerImmune > 0) eagerness = 1.0f;
    return m.now + m.memory.heard >= m.memory.timer && m.rng.Unit() < m.def.aggression + eagerness;          // what he has heard of it counts twice
}

bool OutOfTurn(const Mind& m, const MoveDef& move) {
    const Tick lands = m.tokens.CalledFor(m.me->id, m.now), there = m.now + TicksTo(m, move);
    return lands != 0 && (there < lands || there > lands + AttackTokens::kStillOnTime);
}

int CallInTurn(const Mind& m, float within, Tick first, Tick gap) {
    if (!m.me || !m.foe) return 0;
    struct Man { bool striking; float away; FighterId id; };
    std::vector<Man> men;
    for (const Fighter& other : m.world.Fighters()) {
        if (other.id == m.me->id || other.team != m.me->team || !Alive(other) || IsBossId(other) || LengthOf(other.position - m.me->position) > within) continue;
        const bool busy = std::any_of(m.world.Fighters().begin(), m.world.Fighters().end(), [&](const Fighter& f) { return f.holding == other.id && f.team != other.team && Alive(f); });
        if (!busy) men.push_back({CurrentMove(other) != nullptr, LengthOf(other.position - m.foe->position), other.id});
    }
    std::sort(men.begin(), men.end(), [](const Man& a, const Man& b) { return std::tie(a.striking, a.away, a.id) < std::tie(b.striking, b.away, b.id); });
    for (std::size_t i = 0; i < men.size(); ++i) m.tokens.Call(men[i].id, first + static_cast<Tick>(i) * gap);
    return static_cast<int>(men.size());
}

bool TakeTurn(Mind& m, const MoveDef& move) {
    if (!m.me || m.me->stamina < move.staminaCost || OutOfTurn(m, move)) return false;
    const std::vector<Blow> blows = BlowsOf(m.me->def, move, m.now + 1 + move.startup);
    if (Clashes(m.world, *m.me, blows)) return false;
    return m.tokens.TryAcquire(m.me->id, m.now, TokenTicks(move, move.startup + move.active + RestOfString(m.me->def, move), m.distance), blows, KindOf(m.def));
}

bool HoldTurn(Mind& m) { return m.me && m.tokens.TryAcquire(m.me->id, m.now, kHoldSlack, std::vector<Blow>{}, KindOf(m.def)); }

Vec2 Around(const Mind& m) {
    const Vec2 left{-m.toward.y, m.toward.x};
    float nearest = 3.0f;
    bool goLeft = (m.now / 180 + m.me->id) % 2 == 0;
    for (const Fighter& other : m.world.Fighters()) {
        if (other.id == m.me->id || other.team != m.me->team || !Alive(other)) continue;
        const Vec2 offset = other.position - m.me->position;
        const float distance = LengthOf(offset);
        if (distance < nearest) { nearest = distance; goLeft = DotOf(offset, left) < 0.0f; }
    }
    return goLeft ? left : left * -1.0f;
}

Command Prowl(const Mind& m, float slack, float drift) {
    const float off = m.distance - m.def.preferredRange;
    const Vec2 radial = off > slack ? m.toward : off < -slack ? m.toward * -1.0f : Vec2{};
    const Vec2 wish = radial + Around(m) * drift + Separation(m.world, *m.me);
    if (LengthOf(wish) < 0.05f) return Face(m.toward);
    return Walk(off > slack + 1.5f || off < -slack ? wish : UnitOr(wish, m.toward) * drift);
}

Command AnnounceCounter(const std::string& counterState, const Fighter* me, const Command& command, BrainMemory& memory) {
    if (counterState.empty()) return command;
    const bool braces = command.kind == CommandKind::Brace, letsGo = command.kind == CommandKind::ReleaseGuard || command.kind == CommandKind::Guard;
    const bool stands = me && me->phase == Phase::Brace, begins = braces && me && me->hitstop == 0 && (me->phase == Phase::Idle || me->phase == Phase::Guard);
    // The engine sounds a state when it changes. So this one goes as soon as the stance is over, and already on the tick on which he lets go of it: the
    // next stance may follow at once.
    if (begins) memory.mechanicState = counterState;
    else if (memory.mechanicState == counterState && (letsGo || !stands)) memory.mechanicState.clear();
    // In the buffer of the core the command would wait, and the stance begin some ticks later without a sound.
    return braces && !stands && !begins ? Command{} : command;
}

const EnemyBrainDef* BrainOf(Archetype archetype) {
    static const std::vector<EnemyBrainDef> brains = [] {
        std::vector<EnemyBrainDef> all = EnemyBrainsOfChapter2();
        for (EnemyBrainDef& brain : EnemyBrainsOfChapter3()) all.push_back(std::move(brain));
        for (EnemyBrainDef& brain : EnemyBrainsOfChapter4()) all.push_back(std::move(brain));
        for (EnemyBrainDef& brain : EnemyBrainsOfChapter5()) all.push_back(std::move(brain));       // later chapters add their list here
        for (EnemyBrainDef& brain : BrainsOfAllies()) all.push_back(std::move(brain));
        return all;
    }();
    for (const EnemyBrainDef& brain : brains) if (brain.archetype == archetype) return &brain;
    return nullptr;
}

}  // namespace ai_detail
}  // namespace hata
