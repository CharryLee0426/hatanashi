#include "HataAutoplayBrain.h"
#include <algorithm>
#include <cmath>

namespace hata::autoplay {
namespace {

constexpr int kHorizon = 54;                  // ticks an option is played forward
constexpr int kReflex = 6;                    // ticks before a blow at which a dodge still slips it
constexpr int kLate = 4;                      // a walk chosen now is kept up for so long before a second thought can take effect
constexpr float kSeated = 70.0f;              // what it is worth to have a man of the mound sit down
constexpr float kFelled = 120.0f;             // and what it costs to strike him down where he only gets up again: more than the blow of his that this saves
constexpr float kWellClear = 6.0f;            // metres to the one he is to leave alone, nearer than which he strikes at nobody. In the game a blow turns to whoever is
                                              // near (AHataCharacter::AttackDirection), and some of what boons set off reaches further than the blade

const MoveDef* MoveOf(const Fighter& f) { return f.moveIndex >= 0 ? &f.def.moves[static_cast<std::size_t>(f.moveIndex)] : nullptr; }
bool Alive(const Fighter& f) { return InFight(f) && f.health > 0.0f; }
Vec2 Side(Vec2 v) { return {-v.y, v.x}; }
float Cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
bool Swinging(const Fighter& f) {
    const MoveDef* m = MoveOf(f);
    return m && (m->damage > 0.0f || m->postureDamage > 0.0f) && (f.phase == Phase::Startup || f.phase == Phase::Active);
}
bool Open(const Fighter& f) { return f.phase == Phase::Recovery || f.phase == Phase::Stagger || f.phase == Phase::Broken; }
bool Ready(const Fighter& f) {
    if (f.hitstop > 0) return false;
    const MoveDef* m = MoveOf(f);
    return f.phase == Phase::Idle || f.phase == Phase::Guard || f.phase == Phase::Brace || (f.phase == Phase::Recovery && m && m->cancelFrom > 0 && RecoveryTick(f) + 1 >= m->cancelFrom);
}

// Ticks until this blow lands if I stay where I am; -1 when it will not.
int Eta(const Fighter& f, const Fighter& me) {
    const MoveDef* m = MoveOf(f);
    if (!Swinging(f) || m->projectileSpeed > 0.0f) return -1;
    const Vec2 to = me.position - f.position;
    const float along = Dot(to, f.facing), aside = std::fabs(Cross(f.facing, to)), distance = Length(to), reach = m->range + me.def.radius;
    const bool tracks = f.phase == Phase::Startup && f.phaseTick < f.action.tracking;
    if (!tracks) {
        const float half = m->arcDegrees * 0.5f + 12.0f;
        const float wide = m->telegraph == Telegraph::Charge ? 0.9f + me.def.radius : along * std::tan(std::min(half, 85.0f) * 0.01745329f) + me.def.radius;
        if (m->arcDegrees < 175.0f && (along < -me.def.radius || aside > wide)) return -1;
    }
    const float gap = std::max(0.0f, (m->telegraph == Telegraph::Charge ? along : distance) - reach);
    if (gap > m->lunge + 0.25f) return -1;
    const float speed = m->lunge / static_cast<float>(std::max(m->active, 1));
    return (f.phase == Phase::Startup ? std::max(0, f.action.startup - f.phaseTick) : 0) + (speed > 0.0f ? static_cast<int>(gap / speed) : 0);
}

int EtaShot(const Projectile& p, const Fighter& me) {
    const float speed = Length(p.velocity);
    const Vec2 way = Normalized(p.velocity), to = me.position - p.position;
    const float along = Dot(to, way);
    if (along < 0.0f || std::fabs(Cross(way, to)) > me.def.radius + 0.15f) return -1;
    return static_cast<int>(std::max(0.0f, along - me.def.radius) / (speed * kFixedDt));
}

// Whether something stands between him and the muzzle that takes the ball: a cover, or one of them.
bool Shielded(const CombatWorld& world, const Fighter& gunner, const Fighter& me) {
    const Vec2 to = me.position - gunner.position, way = Normalized(to);
    const float length = Length(to);
    const auto between = [&](Vec2 at, float radius) { const float along = Dot(at - gunner.position, way); return along > 0.0f && along < length && std::fabs(Cross(way, at - gunner.position)) < radius; };
    for (const Fighter& f : world.Fighters()) if (f.id != me.id && f.id != gunner.id && InFight(f) && between(f.position, f.def.radius)) return true;
    for (const Prop& p : world.Props()) if (p.def.kind == PropKind::Cover && between(p.position, p.def.radius)) return true;
    return false;
}

// A gun that is about to go off. An arrow can be seen coming, a ball cannot: the muzzle is all there is to go by.
int EtaGun(const CombatWorld& world, const Fighter& f, const Fighter& me) {
    const MoveDef* m = MoveOf(f);
    if (!m || !m->blockOnly || m->projectileSpeed <= 0.0f || f.phase != Phase::Startup) return -1;
    const Vec2 to = me.position - f.position;
    if (Dot(to, f.facing) < 0.0f || std::fabs(Cross(f.facing, to)) > 0.75f || Shielded(world, f, me)) return -1;
    return std::max(0, f.action.startup - f.phaseTick) + static_cast<int>(Length(to) / (m->projectileSpeed * kFixedDt));
}

// Ticks until burning ground, a lane or a circle strikes whoever stands at this place; -1 when nothing does.
int EtaGround(const CombatWorld& world, Vec2 at, float radius, const Hazard** which = nullptr) {
    int soonest = -1;
    for (const Hazard& h : world.Hazards()) {
        if (h.age >= h.def.warn + h.def.active || (h.def.damage <= 0.0f && h.def.postureDamage <= 0.0f) || h.def.harms == Harms::Enemies || !Endangers(world, h.def, at, radius)) continue;
        const int left = std::max(h.def.warn - h.age, 0);
        if (soonest < 0 || left < soonest) { soonest = left; if (which) *which = &h; }
    }
    return soonest;
}

struct Threat { int eta = 1000; Telegraph kind = Telegraph::None; Vec2 from, line; bool shot = false; };
Threat Soonest(const CombatWorld& world, const Fighter& me) {
    Threat worst;
    for (const Fighter& f : world.Fighters()) {
        if (f.team == me.team || !Alive(f)) continue;
        if (const MoveDef* m = MoveOf(f); m && m->blast.radius > 0.0f) continue;           // what he throws strikes where it lands
        if (const int eta = Eta(f, me); eta >= 0 && eta < worst.eta) worst = {eta, MoveOf(f)->telegraph, f.position, f.facing, false};
        if (const int eta = EtaGun(world, f, me); eta >= 0 && eta < worst.eta) worst = {eta, Telegraph::Projectile, f.position, f.facing, true};
    }
    const Hazard* ground = nullptr;
    if (const int eta = EtaGround(world, me.position, me.def.radius, &ground); eta >= 0 && eta < worst.eta) {
        const Vec2 out = Normalized(me.position - ground->def.from);
        worst = {eta, ground->def.telegraph, ground->def.from, ground->def.lane ? Normalized(ground->def.to - ground->def.from) : Side(out), true};
    }
    for (const Projectile& p : world.Projectiles()) if (const int eta = EtaShot(p, me); eta >= 0 && eta < worst.eta) worst = {eta, Telegraph::Projectile, p.position, Normalized(p.velocity), true};
    return worst;
}

float EdgeAt(const View& view, Vec2 at) {
    const Vec2 out = at - view.centre;
    const float turn = std::atan2(out.y, out.x) / 6.2831853f + 1.0f;
    return view.reach[static_cast<std::size_t>(turn * static_cast<float>(view.reach.size()) + 0.5f) % view.reach.size()];
}

Vec2 Inside(const View& view, Vec2 at, Vec2 wish) {          // bends a direction so that it does not press against the edge
    const Vec2 out = at - view.centre;
    if (Length(out) < EdgeAt(view, at) - 1.2f || Dot(out, wish) <= 0.0f) return wish;
    const Vec2 normal = Normalized(out);
    return wish - normal * Dot(wish, normal);
}

Vec2 DodgeWay(const View& view, const Fighter& me, const Threat& threat) {
    const Vec2 to = me.position - threat.from;
    const Vec2 side = Dot(to, Side(threat.line)) < 0.0f ? Side(threat.line) * -1.0f : Side(threat.line);
    const Vec2 past = Normalized(to) * -1.0f;
    const Vec2 way = threat.kind == Telegraph::Charge || threat.shot ? side : side * 0.6f + past * 0.8f;
    return Normalized(Inside(view, me.position, way));
}

// What the player does by habit while an option is played forward, and in the game when nothing better is found.
Command GuardFrom(const CombatWorld& world, const Fighter& me, const Threat& threat) { return {CommandKind::Guard, DefenceAim(world, me.id, threat.from - me.position, false), {}}; }
bool Reflex(const View& view, const CombatWorld& world, const Fighter& me, Command& out) {
    const Threat threat = Soonest(world, me);
    if (threat.eta > 14) return false;
    if (threat.kind == Telegraph::Undodgeable) { out = GuardFrom(world, me, threat); return threat.eta <= 12; }
    if (threat.eta > std::max(kReflex, view.batch + 2)) return false;           // the next chance to answer may be too late
    if (me.stamina < me.def.dodgeCost) {
        if (threat.kind == Telegraph::Unparryable) return false;
        out = GuardFrom(world, me, threat);
        return true;
    }
    out = {CommandKind::Dodge, DodgeWay(view, me, threat), {}};
    return true;
}

const Led* StakeOf(const View& view, FighterId man) { for (const Led& one : view.led) if (one.man == man) return &one; return nullptr; }
bool AtHisStake(const Led& led, const Fighter& f, float margin = 0.0f) { return Length(f.position - led.stake) <= led.radius - margin; }

// The man who runs to a bell strikes nobody, and anybody can see where he will be in a moment.
bool Runs(const View& view, const Fighter& f) { return f.id == view.first || f.id == view.spared; }

struct Option { Hands hands; Command command; int hold = 1; };         // hold: ticks for which a walk is kept up

// Wary: everybody who is near enough and free to strike does so at the worst moment that is still likely.
float Judge(const View& view, const Option& option, bool wary) {
    CombatWorld world = *view.world;
    world.SetHooks(nullptr);                  // boons belong to the real fight
    const Fighter before = *world.Find(view.me);
    float enemyHealth = 0.0f, enemyPosture = 0.0f;
    const auto total = [&](float& health, float& posture) {
        health = posture = 0.0f;
        for (const Fighter& f : world.Fighters()) {
            if (f.team == before.team || f.id == view.spared) continue;
            if (const Led* led = StakeOf(view, f.id); led && !AtHisStake(*led, f)) continue;      // what is done to him there is done for nothing
            const float worth = f.id == view.first ? 3.0f : 1.0f;
            health += (f.health + (Alive(f) ? 6.0f : 0.0f)) * worth; posture += Alive(f) ? f.posture / f.def.maxPosture : 1.0f;
        }
    };
    total(enemyHealth, enemyPosture);
    float lost = 0.0f, last = before.health, seated = 0.0f;
    bool guarding = before.phase == Phase::Guard || before.phase == Phase::Brace;
    Command kept{CommandKind::Move, {}, {}};
    for (int t = 0; t < kHorizon; ++t) {
        const Fighter& me = *world.Find(view.me);
        if (!Alive(me)) break;
        Command command{CommandKind::Move, {}, {}};
        const bool own = t < std::max(option.hold, option.command.kind == CommandKind::Move ? view.batch : 1);
        const bool decides = t % view.batch == 0;
        if (own) command = option.command;
        else if (!decides) command = kept;
        else if (Ready(me)) {
            Command habit;
            if (Reflex(view, world, me, habit)) command = habit;
            else if (me.phase == Phase::Guard || me.phase == Phase::Brace) command = {CommandKind::ReleaseGuard, {}, {}};
        }
        if (own && decides && t >= std::max(kLate, view.batch) && command.kind == CommandKind::Move && Ready(me)) { Command habit; if (Reflex(view, world, me, habit)) command = habit; }
        if (decides) kept = command.kind == CommandKind::Move || command.kind == CommandKind::Guard || command.kind == CommandKind::Brace ? command : Command{CommandKind::Move, {}, {}};
        if (command.kind == CommandKind::Guard || command.kind == CommandKind::Brace) guarding = true;
        world.Submit(view.me, command);
        if (guarding && command.kind != CommandKind::Guard && command.kind != CommandKind::Brace && (me.phase == Phase::Guard || me.phase == Phase::Brace)) world.Submit(view.me, {CommandKind::ReleaseGuard, {}, {}});
        for (const Fighter& f : world.Fighters()) {
            if (f.team == before.team || !Alive(f)) continue;
            if (Runs(view, f)) { if (f.phase == Phase::Idle) world.Submit(f.id, {CommandKind::Move, view.world->Find(f.id)->moveInput, {}}); continue; }
            const Vec2 to = me.position - f.position;
            if (f.phase == Phase::Startup && f.phaseTick < f.action.tracking) world.Submit(f.id, {CommandKind::Move, to * 0.01f, {}});
            if (!wary || t != 6 + static_cast<int>(f.id % 3) * 7 || (f.phase != Phase::Idle && f.phase != Phase::Guard)) continue;
            for (const MoveDef& m : f.def.moves) {
                if ((m.damage <= 0.0f && m.postureDamage <= 0.0f) || Length(to) > m.range + m.lunge + me.def.radius + 0.4f) continue;
                if (m.projectileSpeed > 0.0f || m.telegraph == Telegraph::Charge) continue;
                world.Submit(f.id, {CommandKind::Attack, to, m.id});
                break;
            }
        }
        std::vector<FighterId> stood;
        for (const Led& led : view.led) if (const Fighter* f = world.Find(led.man); f && Alive(*f)) stood.push_back(led.man);
        world.Step(true);
        for (const Led& led : view.led) {
            const Fighter* f = world.Find(led.man);
            if (!f || f->out) continue;
            if (AtHisStake(led, *f) && (f->phase == Phase::Stagger || f->phase == Phase::Broken || f->phase == Phase::Down)) { world.SitDown(led.man); seated += kSeated; }
            else if (f->phase == Phase::Down && std::find(stood.begin(), stood.end(), led.man) != stood.end()) seated -= kFelled;
        }
        const Fighter& after = *world.Find(view.me);
        lost += std::max(0.0f, last - after.health) * (1.0f + 0.004f * static_cast<float>(kHorizon - t));
        last = after.health;
    }
    const Fighter& me = *world.Find(view.me);
    float health = 0.0f, posture = 0.0f;
    total(health, posture);
    if (!view.led.empty()) { enemyHealth = health; posture = enemyPosture; }              // they walk in and out of their circles: only who sits counts
    float score = (enemyHealth - health) * 1.0f + (posture - enemyPosture) * 9.0f + seated - lost * 4.0f - (Alive(me) ? 0.0f : 500.0f);
    score -= std::max(0.0f, me.posture - before.posture) * 0.1f;
    if (me.stamina < 30.0f) score -= (30.0f - me.stamina) * 0.35f;       // the next dodge has to be paid for
    // Being crowded is dangerous even while nobody strikes.
    float crowd = 0.0f;
    for (const Fighter& f : world.Fighters()) {
        if (f.team == me.team || !Alive(f) || Open(f) || Runs(view, f)) continue;
        const float distance = Length(f.position - me.position);
        if (distance < 3.0f) crowd += (3.0f - distance) * (f.phase == Phase::Idle || f.phase == Phase::Guard ? 1.0f : 1.6f);
    }
    score -= crowd > 1.6f ? (crowd - 1.6f) * 2.2f : 0.0f;
    const float out = Length(me.position - view.centre) - (EdgeAt(view, me.position) - 1.0f);
    if (out > 0.0f && view.bossState.empty()) score -= out * 4.0f;
    // What burns or goes off after the last tick that was played forward.
    if (const int left = EtaGround(world, me.position, me.def.radius); left >= 0) score -= left < 20 ? 40.0f : 12.0f;
    return score;
}

const Fighter* Boss(const CombatWorld& world) {
    const Fighter* fallen = nullptr;                      // of a boss with two bodies the one who still stands
    for (const Fighter& f : world.Fighters()) {
        if (f.def.id.rfind("boss_", 0) != 0) continue;
        if (Alive(f)) return &f;
        fallen = fallen ? fallen : &f;
    }
    return fallen;
}

bool Shoots(const Fighter& f) { return std::any_of(f.def.moves.begin(), f.def.moves.end(), [](const MoveDef& m) { return m.projectileSpeed > 0.0f; }); }

const Fighter* PickTarget(const View& view, const Fighter& me) {
    if (const Fighter* first = view.world->Find(view.first); first && Alive(*first)) return first;
    const Fighter* best = nullptr;
    float least = 1.0e9f;
    for (const Fighter& f : view.world->Fighters()) {
        const Led* led = StakeOf(view, f.id);
        if (f.team == me.team || f.id == view.spared || !(Alive(f) || (led && f.phase == Phase::Down))) continue;
        if (led) {                                           // one at a time, and the one who has the shortest way; who lies there as well, to be in the right place when he gets up
            const float score = Length(f.position - led->stake) + 0.4f * Length(f.position - me.position) + (Shoots(f) ? 3.0f : 0.0f) + (f.phase == Phase::Down ? 4.0f : 0.0f) - 100.0f;
            if (score < least) { least = score; best = &f; }
            continue;
        }
        const Vec2 to = f.position - me.position;
        float score = Length(to) + f.health * 0.02f;
        if ((f.phase == Phase::Guard || f.coverHits > 0) && Dot(f.facing, to) < 0.0f) score += 3.0f;            // a raised guard that looks at me
        if (Open(f)) score -= 2.5f;
        for (const MoveDef& m : f.def.moves) if (m.projectileSpeed > 0.0f) score -= 2.0f;   // archers first
        if (score < least) { least = score; best = &f; }
    }
    return best;
}

// Where to stand so that this man goes to his stake by himself. Whoever strikes from close by follows me: I wait behind the stake, on the line from
// him through it and as far from it as his weapon reaches; nearer, and he begins his blow while he is still outside his circle. Whoever shoots runs
// from me, for he can jump away only twice: I go round him and stay close behind him, on the side away from the stake. With his back to the wall there
// is no such side: then I go far beyond the stake, and he comes after me.
Vec2 LeadFrom(const View& view, const Fighter& me, const Fighter& man, const Led& led) {
    const auto inside = [&](Vec2 at) { const Vec2 out = at - view.centre; const float most = EdgeAt(view, at) - 0.8f; return Length(out) > most ? view.centre + Normalized(out) * most : at; };
    const Vec2 way = Normalized(led.stake - man.position), behind = man.position - way * 1.8f;
    if (Shoots(man)) {
        if (Length(inside(behind) - behind) >= 0.9f) return inside(led.stake + way * 9.5f);
        const Vec2 from = me.position - man.position, side{-way.y, way.x};
        if (Dot(from, way) > 0.0f) return inside(man.position + side * (Dot(from, side) < 0.0f ? -4.0f : 4.0f) - way * 1.0f);      // round him, not straight at him
        return inside(behind);
    }
    float reach = 1.6f;
    for (const MoveDef& m : man.def.moves) if (m.damage > 0.0f) { reach = m.range; break; }
    return inside(led.stake + way * std::clamp(reach, 0.8f, 2.4f));
}

// The engine measures how far the place goes with rays, and a ray that meets a post ends there. In a fight that hardly matters. Whoever leads a man
// has to go everywhere: for him such a direction goes as far as the nearest ones beside it that meet nothing.
std::vector<float> PastThePosts(const View& view) {
    const std::size_t count = view.reach.size();
    std::vector<bool> stopped(count, false);
    for (std::size_t i = 0; i < count; ++i) {
        const float angle = static_cast<float>(i) * 6.2831853f / static_cast<float>(count);
        const Vec2 ray{std::cos(angle), std::sin(angle)};
        for (const Obstacle& post : view.posts) {
            const Vec2 to = post.at - view.centre;
            const float along = Dot(to, ray), beside = Length(to - ray * along);
            if (along > 0.0f && beside < post.radius + 0.5f && std::fabs(view.reach[i] - along) < post.radius + 1.0f) stopped[i] = true;
        }
    }
    std::vector<float> reach = view.reach;
    if (std::find(stopped.begin(), stopped.end(), false) == stopped.end()) return reach;
    for (std::size_t i = 0; i < count; ++i) {
        if (!stopped[i]) continue;
        std::size_t left = i, right = i;
        while (stopped[left]) left = (left + count - 1) % count;
        while (stopped[right]) right = (right + 1) % count;
        reach[i] = std::max(view.reach[i], std::min(view.reach[left], view.reach[right]));
    }
    return reach;
}

}  // namespace

Hands Fight(const View& given) {
    View past;
    if (!given.led.empty()) { past = given; past.reach = PastThePosts(given); }
    const View& view = given.led.empty() ? given : past;
    Hands idle;
    const Fighter* self = view.world ? view.world->Find(view.me) : nullptr;
    if (!self || !Alive(*self) || !view.kit || view.reach.empty()) return idle;
    const Fighter& me = *self;
    const Fighter* target = PickTarget(view, me);
    if (!target) return idle;
    const Fighter* boss = Boss(*view.world);
    idle.watch = boss && Alive(*boss) ? boss->id : target->id;
    const Threat threat = Soonest(*view.world, me);
    const Vec2 behindGuard = DefenceAim(*view.world, me.id, threat.from - me.position, false);
    if (me.phase == Phase::Guard && threat.eta <= 14 && threat.kind == Telegraph::Undodgeable) { idle.guard = true; idle.aim = behindGuard; return idle; }
    if (me.phase == Phase::Brace && threat.eta <= 30 && threat.kind == Telegraph::Charge) { idle.brace = true; idle.aim = DefenceAim(*view.world, me.id, threat.from - me.position, true); return idle; }
    if (!Ready(me)) return idle;

    std::vector<Option> options;
    const auto add = [&](Hands hands, Command command, int hold) { hands.watch = idle.watch; options.push_back({hands, std::move(command), hold}); };
    const auto walk = [&](Vec2 way, int hold) { Hands h; h.stick = way; add(h, {CommandKind::Move, way, {}}, hold); };
    walk({}, 8);

    // Blows: every button at everybody who is near enough. Whoever runs after a man has no time for the others: he slips past them. And whoever
    // lets one run keeps his blade still until that one is well clear of him.
    const Fighter* spared = view.world->Find(view.spared);
    const bool waits = spared && Alive(*spared) && Length(spared->position - me.position) < kWellClear;
    for (const Fighter& f : view.world->Fighters()) {
        if (waits || f.team == me.team || !Alive(f) || f.id == view.spared || (target->id == view.first && f.id != view.first)) continue;
        const Vec2 to = f.position - me.position;
        const auto swing = [&](Button button, const std::string& id) {
            for (const MoveDef& m : me.def.moves) {
                if (m.id != id || Length(to) > m.range + m.lunge + f.def.radius + 0.15f || me.stamina < m.staminaCost) continue;
                Hands h;
                h.press = button; h.aim = to; h.stick = Normalized(to) * 0.5f;
                add(h, {CommandKind::Attack, to, id}, 1);
            }
        };
        swing(Button::Light, view.kit->light);
        swing(Button::Thrust, view.kit->thrust);
        swing(Button::Heavy, view.kit->heavy);
    }
    // A pot that lies there: any light blow sends it on its way.
    for (const Prop& pot : view.world->Props()) {
        if (waits || pot.def.kind != PropKind::Pot || pot.def.blast.kick <= 0.0f || pot.lands > view.world->Now() + 12 || Length(pot.def.at - me.position) > 2.0f) continue;
        for (const Fighter& f : view.world->Fighters()) {
            if (f.team == me.team || !Alive(f) || Length(f.position - pot.def.at) > 8.0f) continue;
            Hands h;
            h.press = Button::Light; h.aim = Normalized(f.position - pot.def.at); h.stick = h.aim * 0.5f;
            add(h, {CommandKind::Attack, h.aim, view.kit->light}, 1);
        }
    }
    // Steps and dodges in eight directions, measured from the target.
    const Vec2 toward = Normalized(target->position - me.position);
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * 0.785398f;
        const Vec2 way = Normalized(Inside(view, me.position, toward * std::cos(angle) + Side(toward) * std::sin(angle)));
        walk(way, 12);
        if (me.stamina >= me.def.dodgeCost && threat.eta <= 12) { Hands h; h.press = Button::Dodge; h.stick = h.aim = way; add(h, {CommandKind::Dodge, way, {}}, 1); }
    }
    if (threat.eta <= 12) { Hands h; h.guard = true; h.aim = behindGuard; add(h, {CommandKind::Guard, h.aim, {}}, 14); }
    if (threat.eta <= 26 && threat.kind == Telegraph::Charge && me.def.canBrace) { Hands h; h.brace = true; h.aim = DefenceAim(*view.world, me.id, threat.from - me.position, true); add(h, {CommandKind::Brace, h.aim, {}}, threat.eta + 8); }

    // Where to be when nothing is urgent: close to an opening, beside a raised spear, or with a wall behind when a boss is about to run.
    Vec2 goal = target->position;
    float want = 2.0f;
    const bool stuck = view.bossState == "spear_stuck";
    if (boss && Alive(*boss) && !stuck && target == boss) {
        const bool runs = std::any_of(boss->def.moves.begin(), boss->def.moves.end(), [](const MoveDef& m) { return m.telegraph == Telegraph::Charge; });
        if (Open(*boss)) want = 1.6f;
        else if (!runs) want = 2.6f;
        else {
            // A post or the palisade at the back: a charge that misses ends in it.
            Vec2 back = view.centre + Normalized(me.position - view.centre) * (EdgeAt(view, me.position) - 1.6f);
            float nearest = Length(back - me.position);
            for (const Obstacle& post : view.posts) {
                const Vec2 before = post.at + Normalized(boss->position - post.at) * (post.radius + 1.1f);
                const float distance = Length(before - me.position) + (Length(boss->position - before) < 4.5f ? 6.0f : 0.0f);
                if (distance < nearest) { nearest = distance; back = before; }
            }
            goal = back; want = 0.0f;
        }
    } else if (target->phase == Phase::Guard && Dot(target->facing, target->position - me.position) < 0.35f * Length(target->position - me.position)) {
        const Vec2 from = Normalized(me.position - target->position), side = Dot(Side(target->facing), from) < 0.0f ? Side(from) * -1.0f : Side(from);
        goal = me.position + side * 1.5f + from * (1.5f - Length(me.position - target->position)); want = 0.0f;
    }

    if (waits) { goal = me.position + Normalized(me.position - spared->position) * 2.0f; want = 0.0f; }

    if (view.stay.radius > 0.0f && !waits && Length(view.stay.at - me.position) > view.stay.radius) { goal = view.stay.at; want = 0.0f; }

    bool leads = false;
    if (const Led* led = StakeOf(view, target->id); led && !AtHisStake(*led, *target, 0.2f)) { goal = LeadFrom(view, me, *target, *led); want = 0.0f; leads = true; }
    const Vec2 post = goal;

    // Out of a lane that is lit and out of a circle, to the nearest place that nothing reaches.
    if (EtaGround(*view.world, me.position, me.def.radius + 0.1f) >= 0) {
        for (int step = 1; step <= 72; ++step) {
            const float angle = static_cast<float>(step % 12) * 0.523599f;
            const Vec2 at = me.position + Vec2{std::cos(angle), std::sin(angle)} * (0.8f * static_cast<float>((step + 11) / 12));
            if (Length(at - view.centre) > EdgeAt(view, at) - 0.8f || EtaGround(*view.world, at, me.def.radius + 0.3f) >= 0) continue;
            if (std::any_of(view.world->Props().begin(), view.world->Props().end(), [&](const Prop& p) { return (p.def.kind == PropKind::Cover || p.def.kind == PropKind::Rack) && p.def.carrier == kNoFighter && Length(p.position - at) < p.def.radius + 0.4f; })) continue;
            goal = at; want = 0.0f; leads = false;
            break;
        }
    }

    const Option* best = nullptr;
    float most = -1.0e9f;
    for (const Option& option : options) {
        float score = 0.5f * Judge(view, option, false) + 0.5f * Judge(view, option, true);
        if (option.command.kind == CommandKind::Move) {
            const Vec2 then = me.position + option.command.direction * (me.def.moveSpeed * static_cast<float>(option.hold) * kFixedDt);
            score += (std::fabs(Length(me.position - goal) - want) - std::fabs(Length(then - goal) - want)) * 2.5f;
        }
        if (option.command.kind == CommandKind::Dodge) score -= 2.0f;
        if (score > most) { most = score; best = &option; }
    }
    Hands chosen = best ? best->hands : idle;
    chosen.leads = leads;
    chosen.post = post;
    return chosen;
}

bool Plants(const View& view, Bannerman& mind, Errand beside, bool keeps, Errand& stay) {
    constexpr Tick kPatience = 240, kNotAgain = 900, kFumbles = 20;
    const Fighter* self = view.world ? view.world->Find(view.me) : nullptr;
    stay = {};
    if (!self || !self->def.canPlant || !InFight(*self)) return false;
    const CombatWorld& world = *view.world;
    const Fighter& me = *self;
    const BannerDef& rule = me.def.banner;
    const Tick now = world.Now();
    const bool free = (me.phase == Phase::Idle || me.phase == Phase::Guard) && me.hitstop == 0;
    const auto near = [&](Vec2 at, float reach) { return static_cast<int>(std::count_if(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) { return f.team != me.team && Alive(f) && Length(f.position - at) <= reach; })); };
    const auto quiet = [&](int ticks) { return Soonest(world, me).eta >= ticks && world.Projectiles().empty(); };
    // Only the press takes it back, and there is none as long as the key is still down: whoever has held it for nothing lets go once.
    const auto press = [&] {
        mind.presses = now - mind.pressed > view.batch + 1 ? 1 : mind.presses + 1;
        mind.pressed = now;
        if (mind.presses <= kFumbles) return true;
        mind.presses = 0;
        mind.pressed = -100;
        return false;
    };
    const Prop* pole = world.BannerOf(me.id);
    if (!pole) {
        mind.giving = mind.useless = false;
        mind.stands = now;
        const bool there = beside.radius <= 0.0f || Length(beside.at - me.position) <= beside.radius;
        if (beside.radius > 0.0f) stay = {beside.at, beside.radius * 0.7f};
        return now >= mind.again && me.plant.wait == 0 && there && near(me.position, rule.feltWithin) >= (keeps ? 1 : 2) && quiet(30) && free && press();
    }
    if (pole->given) return false;
    const Vec2 home = pole->position - me.position;
    const float away = Length(home);
    const int around = near(pole->position, rule.feltWithin);
    if (mind.giving) { mind.giving = around > 0; return mind.giving; }
    if (!mind.useless && !keeps && now - std::max(mind.struck, mind.stands) > kPatience) { mind.useless = true; mind.again = now + kNotAgain; }
    if (!keeps && (around < rule.needs || mind.useless)) {
        if (away <= rule.reach && quiet(24) && free) return press();
        stay = {pole->position, rule.reach * 0.7f};
        return false;
    }
    if (pole->hitsLeft < rule.hits && away > rule.reach && near(pole->position, rule.decoyRadius) >= 2) { mind.giving = true; return true; }
    // Whoever stands right beside it has it cut down together with himself.
    Vec2 from{};
    for (const Fighter& f : world.Fighters()) if (f.team != me.team && Alive(f) && Length(f.position - pole->position) <= rule.feltWithin) from = from + f.position - pole->position;
    stay = {pole->position + Normalized(from) * 1.6f, rule.radius * 0.45f};
    return false;
}

namespace {

float Fears(const std::string& id) {
    static constexpr struct { const char* id; float worth; } kKnown[] = {{"enemy_duelist", 5}, {"enemy_monk", 5}, {"enemy_grappler", 3}, {"enemy_ambusher", 3}, {"enemy_musketeer", 2.5f},
        {"enemy_shield_bearer", 2}, {"enemy_spear_wall", 2}, {"enemy_bomber", 2}, {"enemy_charger", 2}};
    for (const auto& one : kKnown) if (id == one.id) return one.worth;
    return 1.0f;
}

// Whoever stands off and shoots is not reached by two men with their hands, and whoever charges runs them down.
bool CanBeHeld(const std::string& id) {
    for (const char* const no : {"enemy_musketeer", "enemy_archer", "enemy_charger", "enemy_bomber", "enemy_ambusher", "enemy_drummer"}) if (id == no) return false;
    return true;
}

bool Sheltered(const CombatWorld& world, Vec2 from, Vec2 there) {
    const Vec2 way = there - from;
    const float far = Length(way);
    return std::any_of(world.Props().begin(), world.Props().end(), [&](const Prop& p) {
        const Vec2 to = p.position - from;
        const float along = far > 0.0f ? Dot(to, way) / far : 0.0f;
        return p.def.kind == PropKind::Cover && along > 0.0f && along < far && std::fabs(Cross(way, to)) < p.def.radius * far;
    });
}

// Which one fits those who stand there; `danger`: how dangerous they are together; `reads`: it is meant for the one who reads his list.
OrderKind Fitting(const CombatWorld& world, const Fighter& me, Vec2& aim, float& danger, bool& reads) {
    constexpr float kFar = 14.0f, kCone = 0.87f, kWorthFearing = 2.0f;
    constexpr int kBalls = 3, kMostStanding = 3;
    int standing = 0, shooters = 0, close = 0;
    const Fighter *worst = nullptr, *monk = nullptr;
    Vec2 mean{};
    std::vector<const Fighter*> open;
    danger = 0.0f;
    reads = false;
    for (const Fighter& f : world.Fighters()) {
        if (f.team != Team::Enemy || !InFight(f) || f.unseen || f.out) continue;
        const Vec2 to = f.position - me.position;
        const float far = Length(to);
        const std::string& id = f.def.id;
        ++standing;
        close += far < 5.0f;
        danger += Fears(id);
        if (id == "enemy_musketeer" || id == "enemy_archer") { ++shooters; mean = mean + to; }
        if (id == "enemy_monk") monk = &f;
        if (id != "enemy_shield_bearer" && far < kFar && !Sheltered(world, me.position, f.position)) open.push_back(&f);
        if (CanBeHeld(id) && (!worst || Fears(id) > Fears(worst->def.id) || (Fears(id) == Fears(worst->def.id) && far < Length(worst->position - me.position)))) worst = &f;
    }
    const bool lies = std::any_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) { return world.Lies(f.id) == "man_lies"; });
    if (monk && lies && Length(monk->position - me.position) < kFar) { reads = true; aim = Normalized(monk->position - me.position); return OrderKind::Volley; }
    // Three balls want three who stand before him with nothing between. Whoever will not stand up after his ball counts for one and a half.
    int most = 0;
    Vec2 where;
    for (const Fighter* f : open) for (const Fighter* g : open) {
        const Vec2 way = Normalized(Normalized(f->position - me.position) + Normalized(g->position - me.position));
        int worth = 0;
        for (const Fighter* h : open) if (Dot(Normalized(h->position - me.position), way) > kCone) worth += h->health <= me.def.orders.volley.damage ? 3 : 2;
        if (worth > most) { most = worth; where = way; }
    }
    if (most >= 2 * kBalls) { aim = where; return OrderKind::Volley; }
    if (shooters >= 2 && close == 0) { aim = Normalized(mean); return OrderKind::Shield; }
    if (!worst || standing < 2 || standing > kMostStanding || Fears(worst->def.id) < kWorthFearing) return OrderKind::None;
    aim = Normalized(worst->position - me.position);
    return OrderKind::Charge;
}

}  // namespace

OrderKind Calls(const View& view, Orderly& mind, int fightsAfter, Vec2& aim) {
    constexpr int kInOneRoom = 3, kSoon = 24, kSoonAtHisOrder = 28;
    constexpr float kNeed = 7.0f;
    const Fighter* self = view.world ? view.world->Find(view.me) : nullptr;
    if (!self) return OrderKind::None;
    const CombatWorld& world = *view.world;
    const Fighter& me = *self;
    const Baton* baton = world.Orders();
    const std::string his = view.bossState.rfind("genkei_order_", 0) == 0 ? view.bossState.substr(13) : std::string();
    if (his.empty()) mind.answered.clear();
    if (!baton || baton->away || baton->kind != OrderKind::None || baton->left <= 0 || (me.phase != Phase::Idle && me.phase != Phase::Guard) || world.Now() < mind.again) return OrderKind::None;
    const int soonest = Soonest(world, me).eta;
    if (!his.empty()) {
        if (his == mind.answered || soonest < kSoonAtHisOrder) return OrderKind::None;
        const Fighter* lord = Boss(world);
        const OrderKind mine = his == "volley" ? OrderKind::Shield : his == "charge" ? OrderKind::Volley : OrderKind::Charge;
        if (!lord || world.WhyNot(view.me, mine) != OrderBar::None) return OrderKind::None;
        aim = Normalized(lord->position - me.position);
        for (const Hazard& h : world.Hazards()) if (mine == OrderKind::Shield && h.def.lane) { aim = Normalized(h.def.from - me.position); break; }
        return mine;
    }
    if (Boss(world) || soonest < kSoon || baton->men.empty()) return OrderKind::None;                     // before one who gives orders himself he keeps his
    float danger = 0.0f;
    bool reads = false;
    const OrderKind kind = Fitting(world, me, aim, danger, reads);
    if (baton->given >= kInOneRoom || (danger < kNeed && baton->left <= fightsAfter && !(reads && kind == OrderKind::Volley))) return OrderKind::None;
    return kind == OrderKind::None || world.WhyNot(view.me, kind) != OrderBar::None ? OrderKind::None : kind;
}

int PickDoor(const RunContent& content, const Profile& profile, const std::vector<RoomChoice>& doors, float maxHealth, std::string_view wants) {
    const RoomDef* found = nullptr;
    const auto roomOf = [&](const std::string& id) {
        found = nullptr;
        for (const ChapterDef& chapter : content.chapters) for (const RoomDef& room : chapter.rooms) if (room.id == id) found = &room;
        return found;
    };
    int best = -1;
    float most = -1.0e9f;
    const float health = profile.run.health, missing = maxHealth - health;
    for (std::size_t i = 0; i < doors.size(); ++i) {
        const RoomDef* room = roomOf(doors[i].roomId);
        if (!room) continue;
        float score = 0.0f;
        switch (room->kind) {
            case RoomKind::Rest: score = missing > 10.0f ? 20.0f + std::min(missing, 30.0f) : -5.0f; break;
            case RoomKind::Shop: score = profile.run.coins >= 30 ? 22.0f : 18.0f; break;                 // nobody fights there
            case RoomKind::Hidden: score = health > 0.5f * maxHealth ? 40.0f : 0.0f; break;
            case RoomKind::Elite: score = -1.0f * static_cast<float>(room->threatBudget) - 3.0f; break;
            case RoomKind::Combat: case RoomKind::Story: case RoomKind::Boss: score = -1.0f * static_cast<float>(room->threatBudget); break;
        }
        for (const std::string& clue : room->clueFlags) if (room->kind != RoomKind::Hidden && !profile.HasFlag(clue)) score += 60.0f;
        if (room->id == wants) score += 200.0f;
        if (score > most) { most = score; best = static_cast<int>(i); }
    }
    return best;
}

int PickBoon(const std::vector<BoonDef>& offers, const std::vector<int>& prices, int coins) {
    // What helps a patient fighter most, first. Those of the samurai stand where 80 ways of this very program through the rooms of chapter 3 have put them:
    // the one that counts his paces takes him two and a half rooms farther, the best of the parry half a room: he goes out of the way of most blows.
    // Those of the hatamoto stand by what they were measured at (DESIGN.md 2.6): the fire of a fallen banner nearly as much as the tip of the spear.
    static const char* const kOrder[] = {"boon_jizo_bib", "boon_ferry_coin", "boon_jizo_names", "boon_thirty_seven", "boon_harvest_step", "boon_powder_count", "boon_shadow_counter", "boon_backstab", "boon_follow_through", "boon_grudge_mark",
        "boon_spear_tip", "boon_fallen_fire", "boon_cover_breath", "boon_carried_banner", "boon_corpse_fire", "boon_name_thread", "boon_deep_pole", "boon_banner_hedge", "boon_wide_cloth", "boon_jizo_lantern", "boon_rooted", "boon_split_guard", "boon_last_ember", "boon_arrow_turn", "boon_moon_debt",
        "boon_sheath_breath", "boon_clean_edge", "boon_answering_cut", "boon_dust_veil", "boon_gap_runner", "boon_red_edge", "boon_still_water", "boon_moon_pair", "boon_shared_wound", "boon_brace_powder", "boon_return_fire", "boon_pinning", "boon_afterimage", "boon_skewer", "boon_shadow_stitch", "boon_half_moon", "boon_unplaned_stake",
        "boon_bait_cloth", "boon_no_banner"};       // the last of all is for whoever never plants it, and this one does
    int best = -1;
    std::size_t least = 1000;
    for (std::size_t i = 0; i < offers.size(); ++i) {
        if (i < prices.size() && prices[i] > coins) continue;
        std::size_t place = std::size(kOrder);
        for (std::size_t k = 0; k < std::size(kOrder); ++k) if (offers[i].id == kOrder[k]) place = k;
        if (place < least) { least = place; best = static_cast<int>(i); }
    }
    return best;
}

}  // namespace hata::autoplay
