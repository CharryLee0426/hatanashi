// Decisions of the bosses. ThinkBoss must be called once per simulation tick for each of his bodies, after SetTransform and before Step. It
// keeps the bars of several bodies equal, moves on to the next phase and hands over to the brain of the mechanic that this phase names. The common brain below is Gonzo's; a boss with a file of its own brings others.
//
// BrainMemory.mechanicState tells the engine what to show. Gonzo's values:
//   ""                nothing special
//   "make_room"       he hops back because a charge follows
//   "feint"           he levels the spear but will stop short
//   "charge_windup"   the spear follows the player
//   "charge_locked"   the direction is final; the last moment to leave the line
//   "charge"          he is running
//   "spear_stuck"     the spear is caught in whatever stopped him; also kept when he dies like that
//   "calling"         he raises the spear to call for help; staggering him now stops it
//   "call_ashigaru"   his summon.state: on the change to this value the engine adds BossDef::summon.count enemies of summon.enemyId
// The core knows nothing about walls. While he is in "charge" the engine stops his capsule as soon as the spear tip, the
// move's range ahead of him, meets something solid; the spear counts as caught when he is held like that. A charge that has
// already struck the player or his guard is never caught: the opening is the reward for getting out of its way.
#include "AiShared.h"
#include <deque>

namespace hata {
namespace {

using namespace ai_detail;

constexpr Tick kBlockedTicks = 3;               // held in place for this long: caught, not just one uneven physics step
constexpr float kBlockedShare = 0.7f;           // slower than this counts as held; it lets him graze a wall but not run into one
constexpr float kChargeRoom = 4.0f;             // he wants to see the player this far away before he charges
constexpr float kKiteRange = 6.0f;              // walking away from him does not work: beyond this he charges at once
constexpr int kCallAgain = 12;                  // actions between two calls, if nobody he called is left
constexpr float kFacingCos = 0.9f, kFollowUpCos = 0.5f;   // he turns first and strikes after, so his back is a real opening

BossRole RoleOf(const BossDef& def, const Fighter& me, std::size_t move) {
    const std::vector<BossRole>& roles = RolesOf(def, me);
    return move < roles.size() ? roles[move] : BossRole::Strike;
}
bool IsRun(BossRole role) { return role == BossRole::Charge || role == BossRole::FeintedCharge; }
bool Lists(const BossPhaseDef& phase, std::string_view id) { return std::find(phase.moves.begin(), phase.moves.end(), id) != phase.moves.end(); }

const MoveDef* WithRole(const BossDef& def, const Fighter& me, const BossPhaseDef& phase, BossRole role) {
    for (std::size_t i = 0; i < me.def.moves.size(); ++i) if (RoleOf(def, me, i) == role && Lists(phase, me.def.moves[i].id)) return &me.def.moves[i];
    return nullptr;
}

// A body in the way holds him up as well, but a spear does not get caught in a man.
bool BodyAhead(const CombatWorld& world, const Fighter& me) {
    for (const Fighter& other : world.Fighters()) {
        if (other.id == me.id || !Alive(other)) continue;
        const Vec2 offset = other.position - me.position;
        const float touch = me.def.radius + other.def.radius;
        if (DotOf(offset, me.facing) > 0.0f && LengthOf(offset) <= touch + 0.25f && std::fabs(CrossOf(me.facing, offset)) < touch) return true;
    }
    return false;
}

int LivingAllies(const CombatWorld& world, const Fighter& me) {
    int count = 0;
    for (const Fighter& other : world.Fighters()) count += other.id != me.id && other.team == me.team && Alive(other);
    return count;
}

// True when the latest step reported a contact of this move that the player did not slip through.
bool Landed(const CombatWorld& world, const Fighter& me, const MoveDef& move) {
    for (const CombatEvent& e : world.Events()) if (e.attacker == me.id && e.moveId == move.id && e.outcome != HitOutcome::Dodged && e.outcome != HitOutcome::PerfectDodge) return true;
    return false;
}

void CatchSpear(const BossDef& def, BrainMemory& memory, Fighter& me, Tick now) { GetStuck(def, memory, me, now, "spear_stuck"); }

// The two halves of a charge: follow the player for as long as the move tracks, then watch for whatever stops the run.
Command GuideCharge(const BossDef& def, BrainMemory& memory, const CombatWorld& world, Fighter& me, const Fighter* foe, const MoveDef& move) {
    const Tick now = world.Now();
    std::string& state = memory.mechanicState;
    if (me.phase == Phase::Startup) {
        memory.chargeLanded = false;
        const bool follows = StillTracking(me);
        state = follows ? "charge_windup" : "charge_locked";
        if (!follows || !foe) return {};
        return Face(Lead(me, *foe, me.action.startup - me.phaseTick + RunTicks(move, LengthOf(foe->position - me.position))));
    }
    // While he runs, nextThink holds the last tick on which he still moved freely.
    const float expected = DotOf(me.desiredVelocity, me.facing) * kFixedDt, moved = DotOf(me.position - memory.lastPosition, me.facing);
    const bool free = state != "charge" || expected < 0.001f || moved >= expected * kBlockedShare || BodyAhead(world, me);
    state = "charge";
    memory.chargeLanded = memory.chargeLanded || Landed(world, me, move);
    memory.lastPosition = me.position;
    if (free || memory.chargeLanded) memory.nextThink = now;
    else if (now - memory.nextThink >= kBlockedTicks) CatchSpear(def, memory, me, now);
    return {};
}

// memory.step counts the actions started in the current phase; memory.nextThink is when he may start the next one. A member of a boss who has no
// brain of his own yet plays like this as well, each for himself.
Command ThinkCommon(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng) {
    const Tick now = world.Now();
    std::string& state = memory.mechanicState;
    Fighter* me = world.FindMutable(self);
    if (!me || !Alive(*me)) { if (state != "spear_stuck") state.clear(); return {}; }
    if (def.phases.empty()) return {};

    const BossPhaseDef& phase = def.phases[static_cast<std::size_t>(memory.bossPhase)];
    const float tempo = std::max(phase.tempo, 0.1f);
    const auto pause = [&](int ticks) { return static_cast<Tick>(static_cast<float>(ticks + static_cast<int>(rng.Below(20))) / tempo); };

    const Fighter* foe = LivingFoe(world, *me, target);
    const MoveDef* move = CurrentMove(*me);
    const BossRole role = move ? RoleOf(def, *me, static_cast<std::size_t>(me->moveIndex)) : BossRole::Strike;
    const bool swinging = move && (me->phase == Phase::Startup || me->phase == Phase::Active);
    if (swinging && IsRun(role)) return GuideCharge(def, memory, world, *me, foe, *move);
    if (state == "charge" || state == "charge_windup" || state == "charge_locked") {               // the run has just ended
        const bool caught = state == "charge" && me->phase == Phase::Recovery && now - memory.nextThink >= 2;       // held for the last ticks
        state.clear();
        memory.nextThink = now + (move && me->phase == Phase::Recovery ? move->recovery : 0) + pause(20);
        if (caught) CatchSpear(def, memory, *me, now);
        return {};
    }
    if (state == "spear_stuck") {
        if (now < memory.timer || me->phase != Phase::Idle || me->hitstop > 0) return {};
        state.clear();
        memory.nextThink = now + pause(15);
    }
    if (swinging) {
        if (state == "calling" && me->phase == Phase::Active) state = "call_ashigaru";         // the loader leaves summon.state at this for everybody with a move that calls
        if (!foe || !StillTracking(*me)) return {};
        // An ordinary attack is aimed at where the player is going, so strolling along does not avoid it. A special one follows
        // where he is, so it can be left behind on foot.
        return Face(move->telegraph == Telegraph::Normal ? Lead(*me, *foe, me->action.startup - me->phaseTick) : foe->position - me->position);
    }
    if (!foe) { state.clear(); return Stand(*me); }

    const Vec2 offset = foe->position - me->position, toward = UnitOr(offset, me->facing);
    const float distance = LengthOf(offset), front = DotOf(me->facing, toward);
    const auto reaches = [&](const MoveDef& m) { return distance <= ReachOf(m, foe->def.radius) - kReachMargin; };
    const auto attack = [&](const MoveDef& m, const char* newState, int rest) {
        state = newState;
        memory.nextThink = now + Total(m) + pause(rest);
        return Command{CommandKind::Attack, m.tracking > 0 ? me->facing : toward, m.id};           // a move that tracks turns him by itself
    };

    if (move && move->cancelFrom > 0 && MayFollow(*me, move->cancelFrom)) {
        const int next = FindMove(me->def, move->next);
        const MoveDef* followUp = MoveAt(me->def, next);
        if (followUp && Lists(phase, followUp->id) && front >= kFollowUpCos && reaches(*followUp)) return attack(*followUp, "", 35);
    }
    if (me->phase != Phase::Idle || me->hitstop > 0) {
        if (me->phase == Phase::Stagger || me->phase == Phase::Broken) { state.clear(); memory.nextThink = std::max(memory.nextThink, now + 12); }
        return {};
    }

    const auto withRole = [&](BossRole wanted) { return WithRole(def, *me, phase, wanted); };
    if (const MoveDef* run = state == "feint" ? withRole(BossRole::FeintedCharge) : nullptr; run && reaches(*run)) return attack(*run, "charge_windup", 30);
    const bool madeRoom = state == "make_room";
    state.clear();
    if (now < memory.nextThink) return distance > 4.2f ? Walk(toward * 0.7f) : Face(toward);

    const MoveDef* feint = withRole(BossRole::Feint), *call = withRole(BossRole::Call), *charge = withRole(BossRole::Charge);
    const bool opening = memory.step == 0;
    if (call && LivingAllies(world, *me) == 0 && ((opening && phase.mechanic == "call_ashigaru") || (memory.step > 0 && memory.step % kCallAgain == 0))) {
        ++memory.step;
        return attack(*call, "calling", 10);
    }
    if (charge && (opening || madeRoom || distance > kKiteRange || (memory.step + (call ? 2 : 0)) % 3 == 0)) {
        if (!reaches(*charge)) return Walk(toward);
        if (front < kFollowUpCos) return Face(toward);
        if (distance < kChargeRoom && !madeRoom) { state = "make_room"; return {CommandKind::Dodge, toward * -1.0f, {}}; }   // his face stays towards the player
        const bool feints = feint && ((opening && phase.mechanic == "charge_feint") || rng.Below(2) == 0);
        ++memory.step;
        return feints ? attack(*feint, "feint", 0) : attack(*charge, "charge_windup", 30);
    }

    // Anything that reaches the player, but not the same attack twice in a row. Standing behind a raised guard invites the
    // attack that a guard does not stop.
    std::vector<const MoveDef*> usable;
    const MoveDef* guardBreaker = nullptr;
    float longest = 0.0f;
    for (std::size_t i = 0; i < me->def.moves.size(); ++i) {
        const MoveDef& m = me->def.moves[i];
        if (RoleOf(def, *me, i) != BossRole::Strike || !Harmful(m) || !Lists(phase, m.id)) continue;
        longest = std::max(longest, ReachOf(m, foe->def.radius) - kReachMargin);
        if (!reaches(m) || (front < kFacingCos && m.arcDegrees < 180.0f)) continue;
        usable.push_back(&m);
        if (m.telegraph == Telegraph::Unparryable) guardBreaker = &m;
    }
    if (usable.size() > 1) std::erase(usable, MoveAt(me->def, me->action.moveIndex));
    if (!usable.empty()) {
        ++memory.step;
        const bool guarded = guardBreaker && foe->phase == Phase::Guard && rng.Below(2) == 0;
        return attack(guarded ? *guardBreaker : *usable[rng.Below(static_cast<std::uint32_t>(usable.size()))], "", 45);
    }
    return distance > std::min(2.2f, longest) ? Walk(toward) : Face(toward);               // whoever has a shorter weapon comes closer
}

// Every body of a boss that the world has, also those that have fallen.
std::vector<Fighter*> BodiesOf(const BossDef& def, CombatWorld& world) {
    std::vector<Fighter*> bodies;
    for (const Fighter& f : world.Fighters()) if (MemberOf(def, f) >= 0) bodies.push_back(world.FindMutable(f.id));
    return bodies;
}

void Lay(Fighter& f, Phase phase) {
    f.phase = phase;
    f.phaseTick = 0;
    f.moveIndex = -1;
    f.desiredVelocity = {};
}

// Several bodies, one bar of health and one of posture. Between two steps every body has the same in both. A step takes something from one of
// them or from several, and this gives all of them the sum, before anybody decides. The bar comes back as fast as that of one man, however many
// they are; posture breaks for all at once and for the same time, also when a blow freezes one of them meanwhile; and when the health is gone they
// fall together. Whoever was struck has been reported by the core; the others fall and break without an event of their own. One sweep that ends
// two of them at once has still been reported for each: whether a boss has fallen is what BossBody says, and not a count of Killed.
void ShareBars(const BossDef& def, BrainMemory& memory, CombatWorld& world) {
    std::vector<Fighter*> bodies = BodiesOf(def, world);
    std::erase_if(bodies, [](const Fighter* f) { return f->out; });                      // see LeaveFight
    if (bodies.empty()) return;
    const float mostPosture = def.fighter.maxPosture;
    if (memory.sharedHealth < 0.0f) {                                                     // the first call: whatever he comes in with counts once
        memory.sharedHealth = bodies[0]->health;
        for (const Fighter* f : bodies) memory.sharedHealth = std::min(memory.sharedHealth, f->health);
        for (Fighter* f : bodies) f->health = memory.sharedHealth;
    }
    if (memory.sharedHealth <= 0.0f) return;                                              // fallen for good

    float health = memory.sharedHealth, more = 0.0f, less = 0.0f;
    Fighter* worst = bodies[0];                                                           // who has lost most, and who has the longest break before him
    Fighter* broken = nullptr;
    const auto left = [](const Fighter& f) { return f.brokenTicks - f.phaseTick + f.hitstop; };
    bool killed = false;
    for (Fighter* f : bodies) {
        health -= memory.sharedHealth - f->health;
        const float change = f->posture - memory.sharedPosture;
        if (change > 0.0f) more += change; else less = std::min(less, change);
        if (f->health < worst->health) worst = f;
        if (f->phase == Phase::Broken && (!broken || left(*f) > left(*broken))) broken = f;
        killed = killed || f->phase == Phase::Dead;
    }
    // Two blows of one step can together do what neither has done alone: then the core has not seen it, and it is reported here, once.
    // What a step has done carries its tick, what was done between two steps that of the next one.
    const auto blame = [&](const Fighter& f, FighterId& by, std::string& cause) {
        by = kNoFighter;
        for (const CombatEvent& e : world.Events()) if (e.target == f.id && e.tick >= world.Now()) { by = e.attacker; cause = e.moveId; }
    };
    FighterId by = kNoFighter;
    std::string cause;
    if (health <= 0.0f) {
        memory.sharedHealth = 0.0f;
        if (!killed) { blame(*worst, by, cause); world.Inflict(by, worst->id, worst->health, 0.0f, cause); }
        for (Fighter* f : bodies) { f->health = 0.0f; if (f->phase != Phase::Dead) Lay(*f, Phase::Dead); }
        return;
    }
    const float posture = std::max(0.0f, memory.sharedPosture + (more > 0.0f ? more : less));
    if (!broken && posture >= mostPosture) {
        for (Fighter* f : bodies) if (f->posture > worst->posture) worst = f;
        blame(*worst, by, cause);
        world.Break(by, worst->id, def.fighter.brokenTicks, cause);
        broken = worst;
    }
    memory.sharedHealth = health;
    memory.sharedPosture = broken ? mostPosture : posture;
    for (Fighter* f : bodies) {
        f->health = memory.sharedHealth;
        f->posture = memory.sharedPosture;
        if (!broken || f == broken) continue;
        if (f->phase != Phase::Broken) Lay(*f, Phase::Broken);
        f->phaseTick = broken->phaseTick;
        f->brokenTicks = broken->brokenTicks;
        f->hitstop = broken->hitstop;
    }
}

// Moves on to the next phase once his health has fallen far enough, by one phase on every tick.
void NextPhase(const BossDef& def, BrainMemory& memory, const Fighter& me, Tick now) {
    if (memory.phaseSince < 0) memory.phaseSince = now;
    const int last = static_cast<int>(def.phases.size()) - 1;
    memory.bossPhase = std::clamp(memory.bossPhase, 0, std::max(last, 0));
    if (memory.bossPhase >= last || me.health > def.phases[static_cast<std::size_t>(memory.bossPhase) + 1].healthBelow * me.def.maxHealth) return;
    ++memory.bossPhase;
    memory.phaseSince = now;
    memory.step = 0;                            // the next thing he does shows what is new
}

// A deque, because FindMechanic hands out pointers and a later RegisterMechanic must not move what they point to.
std::deque<MechanicDef>& Mechanics() {
    static std::deque<MechanicDef> mechanics = [] {
        std::deque<MechanicDef> all{
            {"spear_stuck", nullptr, {BossRole::Charge}, {BossRole::Stuck}, {}, {}},
            {"charge_feint", nullptr, {BossRole::Charge, BossRole::Feint}, {BossRole::Stuck}, {}, {}},
            {"call_ashigaru", nullptr, {BossRole::Charge, BossRole::Call}, {BossRole::Stuck}, {}, {}}};
        for (MechanicDef& mechanic : MechanicsOfGensai()) all.push_back(std::move(mechanic));
        for (MechanicDef& mechanic : MechanicsOfTwins()) all.push_back(std::move(mechanic));
        for (MechanicDef& mechanic : MechanicsOfHigaki()) all.push_back(std::move(mechanic));
        for (MechanicDef& mechanic : MechanicsOfGenkei()) all.push_back(std::move(mechanic));             // later bosses add their list here
        return all;
    }();
    return mechanics;
}

}  // namespace

const MechanicDef* FindMechanic(std::string_view name) {
    for (const MechanicDef& mechanic : Mechanics()) if (mechanic.name == name) return &mechanic;
    return nullptr;
}

bool RegisterMechanic(MechanicDef mechanic) {
    if (mechanic.name.empty() || FindMechanic(mechanic.name)) return false;
    Mechanics().push_back(std::move(mechanic));
    return true;
}

Command ThinkBoss(const BossDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, Rng& rng) {
    if (!def.members.empty()) {
        const std::vector<Fighter*> bodies = BodiesOf(def, world);
        if (!bodies.empty() && bodies[0]->id == self) ShareBars(def, memory, world);     // the first one keeps the books for all
    }
    const Fighter* me = world.Find(self);
    if (me && Alive(*me)) NextPhase(def, memory, *me, world.Now());
    const int member = me ? MemberOf(def, *me) : -1;
    if (member >= 0) if (const BossMember& one = def.members[static_cast<std::size_t>(member)]; one.leavesIn > 0 && memory.bossPhase + 1 >= one.leavesIn && me->health > 0.0f) {
        LeaveFight(world, self);
        memory.mechanicState = one.leaveState;
    }
    if (me && me->out) return {};                                                         // he keeps the state in which he has gone
    const int phase = memory.bossPhase, count = static_cast<int>(def.phases.size());
    const MechanicDef* mechanic = phase >= 0 && phase < count ? FindMechanic(def.phases[static_cast<std::size_t>(phase)].mechanic) : nullptr;
    const Command command = (mechanic && mechanic->think ? mechanic->think : ThinkCommon)(def, memory, world, self, target, rng);
    return AnnounceCounter(member < 0 ? def.counterState : def.members[static_cast<std::size_t>(member)].counterState, world.Find(self), command, memory);
}

std::vector<FighterId> AddBoss(CombatWorld& world, const BossDef& def, Vec2 at, Vec2 facing) {
    const auto named = [&world](FighterId id) { world.FindMutable(id)->boss = true; return id; };
    if (def.members.empty()) return {named(world.Add(def.fighter, Team::Enemy, at, facing))};
    const Vec2 ahead = UnitOr(facing, {1.0f, 0.0f}), left{-ahead.y, ahead.x};
    std::vector<FighterId> ids;
    for (const BossMember& member : def.members) ids.push_back(named(world.Add(member.fighter, Team::Enemy, at + ahead * member.beside.x + left * member.beside.y, ahead)));
    for (const FighterId id : ids) if (Fighter* body = world.FindMutable(id)) body->sharesWith = ids.front();
    return ids;
}

void SeatField(CombatWorld& world, const BossDef& def, FighterId lord, const std::vector<FighterId>& men) {
    constexpr Tick kLiesLong = 36000;           // whoever has been struck down may be called up again, see CombatWorld::Raise
    for (const PointDef& point : world.Points()) {
        if (point.id != "banner" || point.order != 0) continue;
        world.RaiseField({}, point.at);
        world.FieldLord(lord);
        for (std::size_t i = 0; i < men.size(); ++i) {
            Fighter* man = world.FindMutable(men[i]);
            if (!man) continue;
            man->def.downTicks = kLiesLong;
            if (i < def.men.size()) man->name = def.men[i].name;
            world.JoinField(man->id);
        }
        return;
    }
}

const Fighter* BossBody(const BossDef& def, const CombatWorld& world) {
    for (const Fighter& f : world.Fighters()) if (Alive(f) && (def.members.empty() ? f.def.id == def.fighter.id : MemberOf(def, f) >= 0)) return &f;
    return nullptr;
}

std::string_view BossName(const BossDef& def, const CombatWorld& world) {
    if (!BossBody(def, world)) return {};
    for (const BossMember& member : def.members) {
        if (member.displayName != def.displayName) continue;
        for (const Fighter& f : world.Fighters()) if (f.def.id == member.fighter.id && f.out) return {};
    }
    return def.displayName;
}

namespace ai_detail {

bool GetStuck(const BossDef& def, BrainMemory& memory, Fighter& me, Tick now, const char* state) {
    std::size_t stuck = 0;
    while (stuck < me.def.moves.size() && RoleOf(def, me, stuck) != BossRole::Stuck) ++stuck;
    if (stuck == me.def.moves.size()) return false;
    me.phase = Phase::Recovery;
    me.phaseTick = 0;
    me.moveIndex = static_cast<int>(stuck);
    me.desiredVelocity = {};
    memory.mechanicState = state;
    memory.timer = now + me.def.moves[stuck].recovery;
    return true;
}

int MemberOf(const BossDef& def, const Fighter& me) {
    for (std::size_t i = 0; i < def.members.size(); ++i) if (def.members[i].fighter.id == me.def.id) return static_cast<int>(i);
    return -1;
}
const std::vector<BossRole>& RolesOf(const BossDef& def, const Fighter& me) {
    const int member = MemberOf(def, me);
    return member < 0 ? def.roles : def.members[static_cast<std::size_t>(member)].roles;
}

void LeaveFight(CombatWorld& world, FighterId self) {
    Fighter* me = world.FindMutable(self);
    if (!me || !Alive(*me)) return;
    me->out = true;
    me->health = 0.0f;
    me->hitstop = me->slowTicks = me->pushTicks = 0;                                      // nothing holds him any more; the engine shows no movement while hitstop runs
    Lay(*me, Phase::Dead);
}

}  // namespace ai_detail
}  // namespace hata
