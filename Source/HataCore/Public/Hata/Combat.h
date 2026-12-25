#pragma once
// Fixed-step combat rules. Owner: combat branch, from chapter 2 on package W1.
// The engine moves the capsules: each tick call SetTransform with the real position, Submit commands, then Step.
//
// Whatever came after chapter 1 starts with a value that changes nothing, and chapter 1 uses none of it. Docs/ARCHITECTURE.md, section 11, lists
// it all; section 13.2 has the banner, the men who sit and the banner of the field, all of them in Banner.cpp; section 14.2 the baton of command
// (Orders.cpp) and those who lie there and are called by their names (Muster.cpp).
#include "Hata/Json.h"
#include <array>
#include <utility>

namespace hata {

// New values go to the end: replays and sounds know the old ones by number and by name.
// Held: a hook has caught him; he can only tear at it, see MoveDef::hold. Down: no health left, but he can still be called up again.
enum class Phase : std::uint8_t { Idle, Startup, Active, Recovery, Dodge, Guard, Brace, Stagger, Broken, Dead, Held, Down };
enum class Telegraph : std::uint8_t { None, Normal, Heavy, Unparryable, Undodgeable, Charge, Projectile };
enum class Team : std::uint8_t { Player, Enemy };
enum class HitOutcome : std::uint8_t { Miss, Hit, Dodged, PerfectDodge, Blocked, Parried, Braced, Killed, PostureBroken };

// Something thrown or lit that goes off by itself. It hurts everybody in the circle, whatever side he is on, and only where he stands
// counts: neither a guard nor the i-frames of a dodge help. It smashes every Cover in the circle that can break at all, breaks the posture
// of whoever carried one, wears down what else stands there and lights every Keg.
// A move with a blast makes two things, tied by Prop::circle: a Pot, which is what flies, lies there and can be kicked, and a circle hazard
// with warn = flight + fuse and active = 1, which is where it goes off. See PropDef.
struct BlastDef {
    float radius = 0.0f;                  // 0 = no blast
    Tick flight = 0, fuse = 0;            // ticks in the air, then ticks on the ground
    float kick = 0.0f;                    // so many metres along the aim any blow that is not Heavy sends it once it lies there, its fuse still burning; 0 = it cannot be kicked
};

// 点卯, see Muster.cpp. On its first active tick the last of his side who has fallen within `range` metres is called and stands up, once each. A move with
// this strikes nobody.
struct MusterDef {
    Tick lies = 0;                        // while he who has this move is in the fight, whoever falls on his side lies Down for so long before he is Dead; 0 = no muster
    float share = 0.0f;                   // of his health, with which he stands up
    float breaks = 0.0f;                  // so much posture damage, taken since he began to read, stops him in the startup; not while he hears a drum
};

struct MoveDef {
    std::string id;
    Tick startup = 12, active = 4, recovery = 18;
    Tick cancelFrom = 0;                  // first recovery tick that may cancel into dodge or the next combo move; 0 = never. The next combo move is `next` and no other: without
                                          // `next` only a dodge cancels, and a brain that wants the same blow again sooner ends the swing itself, see EndSwing in AiShared.h
    Tick tracking = 0;                    // for this many startup ticks Move commands still turn the attacker, at his turn rate
    float range = 2.0f, arcDegrees = 90.0f;
    float lunge = 0.0f;                   // metres along his facing during the active ticks. Below 0, at most 6 metres: he jumps back; only in a move that does nothing to anybody
    float damage = 10.0f, postureDamage = 10.0f, staminaCost = 0.0f;
    Tick hitstop = 4;
    Telegraph telegraph = Telegraph::Normal;
    float projectileSpeed = 0.0f;         // > 0 spawns a projectile on the first active tick
    std::string next;                     // combo follow-up move id
    // What chapter 2 and later need. The member in the data has the same name.
    bool blockOnly = false;               // inside the parry window it is still only blocked: a ball, a volley
    float blockScale = 1.0f;              // blocking costs this many times its posture damage in stamina and in posture
    bool unbroken = false;                // a parry adds posture but does not stop the attacker, short of breaking him. Whatever it meets, both stand still for 3 ticks only,
                                          // and the ticks he stands still come off his recovery, of which one always remains: his next blow falls on the tick it would have
                                          // had anyway. It comes later by what does not fit in, when he suffers blows himself, and a blow that he suffers in a startup delays
                                          // the very swing. Whoever strikes him stands still for just as long. A brain orders the next blow of a string when MayFollow says so
    bool harmsAll = false;                // hits the attacker's own side as well; a shot stops at the first body in its line
    float innerRadius = 0.0f;             // whoever stands closer than this is not hit (measured to his centre)
    float push = 0.0f;                    // metres whoever is hit or blocks it is moved away after the hitstop, as part of desiredVelocity: the engine keeps him out of walls
    // Whoever is hit is Held for so many ticks, or walks at 0.6 and cannot dodge. Held: a dodge pressed once costs its stamina and shortens the
    // whole of it to 30 ticks, and a blow of anybody but the holder on a later tick, or the end of the holder himself, frees him. Slow: his own
    // next attack cuts it, and a dodge pressed meanwhile is never in its way. After either nothing holds or slows him for 90 ticks, and after
    // being Held nothing staggers him for as long.
    Tick hold = 0, slow = 0;
    bool keepsGuard = false;              // the raised guard stays up during the whole move ...
    Tick guardOpen = 0;                   // ... except for the first ticks of the recovery
    int breaks = 0;                       // so many hits it takes from every Cover it sweeps, whatever its side. 0 = a swing: it harms no Cover and none stops it.
                                          // Above 0 = a shot of a big gun: whoever stands behind a Cover that withstands it is safe, as in a lane
    BlastDef blast;                       // the move throws or drops this on its first active tick instead of striking; damage and postureDamage are those of the blast
    MusterDef muster;
    std::string caughtBy;                 // the point of a spear: the first Cover with this tag in its line shelters whoever stands behind it, and has it when the blow has struck nobody.
                                          // WorldEventKind::Caught; the brain ends the swing, see GetStuck in AiShared.h
    bool lane = false;                    // the order of a volley: he strikes nobody himself, his brain lays the lanes with AddHazard
    bool touches = true;                  // false: it is seen or heard as far as `range` and meets nobody, as a drum. No hit, no dodge that a boon would count. Not in the data:
                                          // LoadMove says it of every move that does nothing to anybody
};

// A Brace that gives any blow from the front back to whoever strikes it, a shot excepted. A swing that had begun before he took the
// stance is not given back: it hits him. Reported like a braced charge.
struct CounterDef { Tick from = 0; float health = 0.0f, posture = 0.0f, halfAngle = 0.0f; };       // from: first tick of a Brace that counters, 0 = none; degrees to either side
// A shield that is carried in front and stops shots for everybody behind it. CombatWorld::Add makes it a Prop. Once it is broken his
// guard stops nothing any more.
struct CoverDef { float radius = 0.0f; int hits = 0; };                                            // hits 0 = carries none; see PropDef::hits

// The banner of whoever has one: the member "banner" of his kit. He plants it and fights better round it, for as long as at least `needs` enemies
// are near it who are in the fight; the price is that one more of them may attack at once (AttackersAllowed).
struct BannerDef {
    std::string fromChapterId;            // the first chapter in which he has it
    std::string plantMove, pullMove;      // two moves that do nothing to anybody. On the first active tick the banner stands, or is back in his hands
    float radius = 0.0f;                  // of the circle, from the pole
    float staminaRegen = 1.0f, guardShare = 1.0f, postureShare = 1.0f;      // inside it: see BannerGains
    float feltWithin = 0.0f; int needs = 0;                                 // so many enemies so near to the pole, or the circle gives nothing
    int hits = 0;                         // what the pole withstands. A blow that sweeps over it takes 1 ...
    int wearHeavy = 1, wearBlast = 1;     // ... or so many when it is Heavy or a Charge, or when it is a blast. Shots and lanes pass it by
    float poleRadius = 0.0f;
    float reach = 0.0f;                   // from so near he takes it back; from farther away he can only give it up
    Tick holdTicks = 0;                   // ... by asking for so many ticks without a pause
    Tick pullCooldown = 0, fallCooldown = 0, decoyCooldown = 0;             // until he may plant it again: after he took it back, after it fell, after he gave it up
    float fallStamina = 0.0f;             // what he loses at once when it falls
    Tick decoyTicks = 0;                  // so long does a banner that has been given up stand, and enemies this near to it go for it and not for him
    float decoyRadius = 0.0f;
};

// The baton of command: the member "orders" of a rank. DESIGN.md 2.6 has the numbers, Orders.cpp the rules. He has so many orders for a whole run and nine
// men who answer them, the next ones first; one order at a time.
struct OrdersDef {
    std::string fromChapterId;            // the first chapter in which he has it
    std::string volleyMove, chargeMove, shieldMove;       // three moves that do nothing to anybody. On the first active tick the order is given; a blow before that costs nothing
    float walk = 0.5f;                    // share of his pace at which he walks meanwhile
    float from = 5.0f;                    // metres behind him, from where they come running
    struct Man { float health = 0.0f, posture = 0.0f, speed = 0.0f, radius = 0.35f; } man;              // whoever comes has these, whoever he is
    // Shots from off the screen, `after` ticks after the order: the nearest so many within the fan get one each. `again` ticks later a second round, 0 = none.
    struct Volley { int men = 0; Tick after = 0; float halfAngle = 0.0f, range = 0.0f, damage = 0.0f, posture = 0.0f; Tick again = 0; float againShare = 0.0f; } volley;
    // Each of them takes hold of one enemy, drags him `pull` metres away in `pullTicks` and keeps him busy; `posture` every so many ticks.
    struct Charge { int men = 0; Tick ticks = 0, pullTicks = 0, every = 0; float pull = 0.0f, posture = 0.0f; } charge;
    // They carry bundles before him that shelter him to `halfAngle` on either side; each bundle withstands `hits`.
    struct Shield { int men = 0; Tick ticks = 0; int hits = 0; float halfAngle = 0.0f, radius = 0.0f; } shield;
    bool spares = false;                  // whoever would fall goes back instead, see WorldEventKind::ManRetires. Not in the data: a boon says so
};

struct FighterDef {
    std::string id;
    float maxHealth = 100.0f, maxPosture = 100.0f, maxStamina = 100.0f;
    float moveSpeed = 4.5f, radius = 0.4f, turnDegreesPerSecond = 540.0f;
    float postureRegenPerSecond = 12.0f, staminaRegenPerSecond = 30.0f;
    Tick dodgeTicks = 26, dodgeIFrameStart = 3, dodgeIFrames = 13, perfectDodgeWindow = 6;
    float guardStaminaPerPosture = 1.0f;  // a blocked hit costs this much stamina per point of its posture damage
    Tick parryWindow = 9, staggerTicks = 22, brokenTicks = 120;
    Tick staggerImmunity = 60;            // after a stagger or a break, hits do not stagger for this long
    float dodgeDistance = 3.6f, dodgeCost = 22.0f;
    bool canBrace = false;                // without it the core ignores Brace commands
    std::string braceMove, parryMove;     // what a charge suffers when braced and an attack when parried; empty = its own force
    float heavyParry = 1.0f;              // a Heavy blow that he parries costs its attacker so many times that posture
    std::vector<MoveDef> moves;
    float guardPostureScale = 1.0f;       // a blocked blow costs only this share of stamina and posture ...
    float guardFullFrom = 0.0f;           // ... unless the posture damage of the move is at least this much; 0 = every blow is scaled
    float guardMoveScale = 0.4f;          // share of moveSpeed at which he walks behind a raised guard
    CounterDef counter;
    CoverDef cover;
    Tick downTicks = 0;                   // > 0: without health he lies Down for so long before he is Dead. Set to 0 while he lies there, he is Dead on the next step, also when he is undying
    bool canPlant = false;                // without it the core ignores Plant commands
    BannerDef banner;                     // what he plants; a boon may change it
    bool canOrder = false;                // without it, or without CombatWorld::TakeBaton, the core ignores Order commands
    OrdersDef orders;                     // what his orders do; a boon may change it
};

// What one rank gives the player: a move for each attack button, and which defences have been learned.
struct KitDef {
    Rank rank = Rank::Peasant;
    std::string light, thrust, heavy, braceMove, parryMove;
    bool canBrace = false;
    Tick parryWindow = 0;
    float maxHealth = 0.0f;               // health this rank has without boons; 0 = that of the fighter. RunDirector::SetBaseHealth must be told the same
    bool canPlant = false;                // has a banner, see `banner`
    bool canOrder = false;                // has the baton of command, see `orders`. No shipped kit says so: it comes with a higher rank, see Higher
    // The member "later": what is different from this chapter on, and in every chapter after it. The first chapters keep the numbers they were
    // measured with. Whoever calls ApplyKit asks ReachedChapter (Run.h) whether it is time.
    struct Later { std::string fromChapterId; Tick parryWindow = 0; } later;      // empty: nothing is
    // The member "higher": whoever has been promoted beyond the last kit keeps it. What his new rank gives him all the same is his health, and the baton.
    struct Higher { Rank rank = Rank::Peasant; float maxHealth = 0.0f; OrdersDef orders; };
    std::vector<Higher> higher;           // going up in rank; see KitHealth
    BannerDef banner;                     // he has it from BannerDef::fromChapterId on, and ApplyKit has to be told; HeroFor (Run.h) does
    OrdersDef orders;                     // the same with OrdersDef::fromChapterId, see KitOrders
};

// Plant sets up, takes back or gives up the banner. Whoever holds the button down submits it on every tick: the first one is the press, which plants
// or takes back, and holding it far from the banner gives it up. It keeps no other command out of the buffer. Order gives Command::order, `direction` says which
// way he points; it is submitted once for each press, waits for kInputBufferTicks beside the buffer, and keeps no other command out of it either.
enum class CommandKind : std::uint8_t { None, Move, Attack, Dodge, Guard, Brace, ReleaseGuard, Plant, Order };
enum class OrderKind : std::uint8_t { None, Volley, Charge, Shield };
struct Command {
    CommandKind kind = CommandKind::None;
    Vec2 direction;                       // move or dodge direction, or attack facing
    std::string moveId;                   // for Attack
    OrderKind order = OrderKind::None;    // for Order
    float distance = 0.0f;                // for a move with a blast: how far away it lands, never farther than its range; 0 = the range. A Move with a distance changes it while the move still tracks
    float slow = 1.0f;                    // for Attack: startup and tracking take this many times as long, 1 to 4. A boss gives 1.25 to every move of a string he shows for the first time
};

// One attack or dodge with its final numbers: copied from the definitions when it starts, then open to a hook.
struct Action {
    CommandKind kind = CommandKind::None; // Attack, Dodge, Plant or Order
    int moveIndex = -1, swing = 0;        // swing numbers the attacks of a world, so that a hook can recognise one again
    Vec2 aim{1.0f, 0.0f};                 // unit vector
    float staminaCost = 0.0f;
    Tick startup = 0, tracking = 0;       // a startup of 0 strikes on the tick it starts
    Tick iFrameStart = 0, iFrames = 0, perfectStart = 0, perfectTicks = 0;
    bool wait = false, refused = false;   // set by a hook: not yet, the command stays buffered; or not at all, it is dropped
    float distance = 0.0f;                // see Command::distance
    bool open = false;                    // the guard that a move keeps (MoveDef::keepsGuard) is down for the time being: a brain sets and clears it
    Tick began = 0;                       // the tick on which it started
    bool read = false;                    // the third blow with the same key: whoever is reading parries it, see Reading
    float arcDegrees = 0.0f;              // above 0: the swing sweeps so many degrees and not those of its move. A hook sets it in OnStart
};

// What the circle of a banner makes of its bearer, all of them factors. CombatHooks::OnBanner may change them.
struct BannerGains {
    float staminaRegen = 1.0f;            // his stamina comes back so many times as fast
    float guardShare = 1.0f;              // a blow that he blocks costs only this share, of stamina and of posture
    float postureShare = 1.0f;            // his blows, parries and braces do so many times their posture damage
};
// He reads the hands of the other side: the third blow with one key inside `window` ticks is parried, whichever way he looks, and costs the striker `posture`. Light, thrust and heavy
// blow are a key each, whatever they are the how manieth of a string. While he himself recovers or reels he counts nothing.
struct Reading { Tick window = 0; float posture = 0.0f; };                   // window 0: he reads nothing
// How it stands with his banner. The screen reads `wait` and `held`; the rest belongs to Banner.cpp. See CombatWorld::BannerOf.
struct Planting {
    std::int32_t banner = 0;              // the Prop, also while it is a decoy; 0 = he has it with him
    Tick wait = 0;                        // ticks until he may plant it again
    Tick held = 0;                        // for so many ticks has he asked to give it up, of BannerDef::holdTicks
    Tick asked = 0, until = 0, back = 0;  // the step for which the button was last down; how long a press waits for him to be free; when a decoy is back with him
    bool down = false, far = false;       // the button is down; it was pressed while the banner stood
    int landed = 0;                       // the swing number of the latest planting or taking back that has come to its end, so that a freeze on that tick does not repeat it
};

struct Fighter {
    FighterId id = kNoFighter;
    Team team = Team::Enemy;
    Vec2 position, facing{1.0f, 0.0f}, desiredVelocity;
    Vec2 moveInput;                       // movement asked for this tick, also while the phase does not allow any
    float health = 0.0f, posture = 0.0f, stamina = 0.0f;   // posture counts up; at maxPosture the fighter is Broken
    Phase phase = Phase::Idle;
    Tick phaseTick = 0, hitstop = 0;
    int moveIndex = -1;                   // into def.moves, or -1
    Action action;                        // the latest attack or dodge; its startup can differ from the move's
    Tick staggerTicks = 0;                // length of the latest stagger
    Tick brokenTicks = 0;                 // length of the latest break: that of the def, unless CombatWorld::Break said otherwise
    Tick staggerImmune = 0;               // ticks left in which hits do not stagger; a brace, a parry or a posture break still stops the fighter
    float moveScale = 1.0f, turnScale = 1.0f;   // for hooks: slows walking and turning; a moveScale of 0 pins the fighter to the spot
    float braceSpeed = 0.0f;              // for hooks: share of moveSpeed that can be walked while bracing
    FighterDef def;
    bool out = false;                     // has left the fight but not the picture: sat down, or walked off. See InFight
    bool undying = false;                 // stands up by himself, with 0.6 of his health, when his time on the ground is over
    Tick holdTicks = 0, slowTicks = 0;    // length of the present Held; ticks left in which he is slow
    Tick holdImmune = 0;                  // ticks left in which nothing can hold or slow him again
    FighterId heldBy = kNoFighter;        // whose hook it is
    Vec2 push;                            // what MoveDef::push does to him: the whole way ...
    Tick pushTicks = 0;                   // ... and the ticks that are left of it
    Tick owed = 0;                        // ticks he has stood still in a move that is unbroken; his recovery is that much shorter
    Tick stanceSince = 0;                 // the tick on which he last raised his guard or braced
    int coverHits = 0;                    // what the shield of FighterDef::cover still withstands; 0 = he has none, or it is broken
    float postureTaken = 1.0f, parryTaken = 1.0f;   // for his brain: his share of all posture damage, and beside it of what a parry gives back
    float volleyTaken = 1.0f;             // for his brain: his share of what a volley of the player's does to him
    Tick parryTicks = 0;                  // the parry window of the guard that he holds now: that of the def, unless CombatHooks::OnGuard said otherwise
    bool unseen = false;                  // for his brain: he hides. The screen shows no bar and no marks for him and nobody can lock on to him; a blow finds him all the same
    FighterId sharesWith = kNoFighter;    // of a boss with several bodies: the first of them, for the first one as well. Nobody else has it. See ShareABar
    Planting plant;                       // his banner, if FighterDef::canPlant
    BannerGains gains;                    // of the step that is under way or was the last
    Tick unhurt = 36000;                  // ticks since a blow last got through to him. What he blocks does not
    float fieldShare = 1.0f;              // his share of all posture damage because the banner of the field is his, see CombatWorld::FieldLord
    float fieldRegen = 0.0f;              // above 0: his posture comes back so much a second and not as his def says, because he stands in its circle, see CombatWorld::PlantField
    bool seated = false;                  // he is `out` because he sits. See CombatWorld::Seated for what he does meanwhile
    Tick rising = 0;                      // ticks left until he, who sits or turns round, is in the fight ...
    Team risesFor = Team::Enemy;          // ... on this side
    std::string name;                     // what is shown when he falls on the player's side, see AllyFell; empty = his def.id, and nobody is told unless that begins with "ally_"
    FighterId holding = kNoFighter;       // for his brain: he fights for the player and keeps this one busy, see ChooseTarget
    bool boss = false;                    // AddBoss says so: no man can take hold of him
    bool ordered = false;                 // an order has called him, see CombatWorld::AddOrdered: his brain does what the order says. Once it is over he is `out` and walks off
    Tick lies = 0;                        // so long he would lie before he is Dead if he fell now, because somebody could still call him: see MusterDef. 0 = what def.downTicks says
    Tick fellOn = 0;                      // the tick on which he last fell
    Tick answers = 0;                     // > 0: he has been called and is getting up, ticks left. Still Down: nobody can touch him, and he strikes nobody ...
    float answersWith = 0.0f;             // ... and then he stands there with this share of his health
    bool answered = false;                // has been called once. Nobody calls him again, but for those who lie there by def.downTicks: when he falls he is dead
    float readFor = 0.0f;                 // the posture damage that he has taken since he began his present move
    Reading reading;                      // for his brain
    struct Keys { int key = -1, count = 0; std::array<Tick, 2> at{}; };
    Keys keys;                            // the blows with one key that somebody has counted, see CombatWorld::SameKeys
    bool landed = false;                  // his present swing has met somebody who did not slip through
    std::int32_t caught = 0;              // the post in which the weapon of his present swing is caught
    Tick halts = 0;                       // for his brain: until this tick he has heard the name of one of his own, and does nothing
    OrderKind told = OrderKind::None;     // for his brain: what his leader has ordered him to do, until he has begun it
    std::int32_t round = 0;               // for his brain: the thing round which he has been sent to fetch somebody out from behind it, 0 = none ...
    bool roundLeft = false;               // ... on this side of it, seen from his leader ...
    Tick roundUntil = 0;                  // ... and for so long
    bool drummed = false;                 // for his brain, before every step: he hears a drum
    bool retires = false;                 // of whoever has been ordered: the blow that would have killed him sends him back, see OrdersDef::spares
};
// Can be struck, counts as an enemy in the room, may hold an attack token.
inline bool InFight(const Fighter& f) { return f.phase != Phase::Dead && f.phase != Phase::Down && !f.out; }
// Whether the fight goes on because of him: he stands, or he lies there and somebody may still call him up. Whoever counts who is left, for the next wave, for the end of a fight or for the
// bodies on the screen, asks this one and not InFight.
inline bool StillCounts(const Fighter& f) { return f.phase != Phase::Dead && !f.out; }
// Two bodies of one boss: two men to parry and to turn to, but whatever is done to the bar of both must be done once.
inline bool ShareABar(const Fighter& a, const Fighter& b) { return a.sharesWith != kNoFighter && a.sharesWith == b.sharesWith && a.id != b.id; }
// How far his recovery has come. MoveDef::recovery and cancelFrom are measured with this one: whoever is unbroken has caught up with the
// ticks that he stood still, so a brain that waits for cancelFrom must not read phaseTick.
inline Tick RecoveryTick(const Fighter& f) { return f.phaseTick + f.owed; }
// Whether now, before the coming step, is the time to order what follows at `tick` of his recovery, cancelFrom or its end: the next blow of a
// string then starts without a gap. Every brain asks this one. Ticks that he has stood still in a move that is unbroken can carry him past
// `tick`, even before the first step of his recovery, so for him it stays true from there on. For everybody else it is true only once: a string
// that he has let drop stays dropped.
inline bool MayFollow(const Fighter& f, Tick tick) {
    const Tick left = tick - RecoveryTick(f);
    return f.phase == Phase::Recovery && f.hitstop == 0 && (left == 1 || (left < 1 && f.owed > 0));
}

struct CombatEvent { Tick tick = 0; HitOutcome outcome = HitOutcome::Miss; FighterId attacker = kNoFighter, target = kNoFighter; std::string moveId; float damage = 0.0f; };

// An attack that has met a target. The first part may be changed by a hook, the last two members are filled in afterwards.
struct Contact {
    FighterId attacker = kNoFighter, target = kNoFighter;
    int moveIndex = -1, swing = 0;        // of the attacker
    bool ranged = false;
    Telegraph telegraph = Telegraph::Normal;
    Vec2 direction;                       // unit vector: the way the attack travels
    HitOutcome outcome = HitOutcome::Miss;   // what the target's stance makes of it
    float damage = 0.0f, postureDamage = 0.0f, guardCost = 0.0f;   // guardCost: stamina it takes to block
    float counterDamage = 0.0f, counterPosture = 0.0f;   // what the attacker suffers when parried or braced
    bool canStagger = true;               // false: it cannot interrupt the target, short of breaking its posture
    bool stops = false;                   // it cuts short whatever the target is at that has no armour, and a charge, whatever he has just suffered: the shots of a volley that he has ordered
    bool ignored = false;                 // true: it has no effect at all and is not reported
    HitOutcome result = HitOutcome::Miss; // what became of whoever was struck: the target, or the attacker when parried or braced
    float lost = 0.0f;                    // health that fighter lost
    std::int32_t hazard = -1;             // >= 0: it comes from this hazard or blast and not from a move: moveIndex and swing are -1, and there is no attacker when nobody
                                          // is to blame, or when it is the target's own
    std::int32_t shot = -1;               // >= 0: the Projectile that met him. In AfterStep one that has been parried can be turned round, see CombatWorld::TurnShot
};

using ProjectileId = std::int32_t;        // never used twice in one world
struct Projectile {
    ProjectileId id = 0;
    FighterId owner = kNoFighter;
    int moveIndex = -1, swing = 0;        // of the owner
    Vec2 from, position, velocity;        // `from` is where the latest step began
    Tick ttl = 0;                         // steps left to fly
    float stopAfter = -1.0f;              // metres left to a piece of cover; below 0 = none known
    std::vector<FighterId> hit;
};

// ---- Things in the room --------------------------------------------------------------------------------------------------------

// A HataMarker of the kind Point as the core sees it. The ids are fixed: "lane" (order 2n and 2n+1 are the two ends of lane n), "rack",
// "stake", "keg", "bell", "door", "banner", "stand", "boat", "stack", "hide" (where an ambusher can crouch; he looks out along `facing`),
// "hide_shelf" (the same behind a shelf: only as long as it stands, see HidingPlaces in AiShared.h), "pace" (the stone from which steps are
// counted, along `facing`), and those of chapter 4, ARCHITECTURE.md 13.1: "drum", "post", "queue", "man", "plant", "run". Order tells several
// of one kind apart.
struct PointDef { std::string id; int order = 0; Vec2 at, facing{1.0f, 0.0f}; float radius = 0.0f; };

// Cover: stops shots and lanes; also a cart, a shelf, a stack of stones. Pot: a thrown fire pot, see BlastDef. Banner: that of a bearer, whom it
// helps, or that of the field (CombatWorld::Field); shots, balls and lanes pass it by. With hits 0 it feels nothing at all. Rack: holds the matches of a row of gunners. Stake: nobody uses it yet. Keg: once it is hit it gets a circle and
// a fuse like a pot, but it stays where it is, and it feels the blows of both sides.
//
// A thing counts as thin: a shot stops where it is level with the centre, so that whoever stands close in front of a Cover is hit all the
// same. A shot ends at a Cover, at a Keg, and at whatever else feels it; it passes over a Pot.
//
// What is a Cover here is a Cover for the core alone: the engine's sweep (Projectiles, below) leaves its mesh out, or the ball would be
// gone before the core has counted the hit. Everything else that is solid is the engine's business, and the core knows nothing of it.
enum class PropKind : std::uint8_t { Cover, Pot, Banner, Rack, Stake, Keg };
using PropId = std::int32_t;              // never used twice in one world
using HazardId = std::int32_t;            // the same
struct PropDef {
    PropKind kind = PropKind::Cover;
    Vec2 at;                              // where it stands, or where a pot lands; Prop::position is where it is now
    float radius = 0.6f;                  // of a Cover from a marker: the radius of the marker
    int hits = 0;                         // what it withstands; 0 = never breaks. From a Cover an arrow or a ball takes 1, a volley 2, a blast everything, a blow what
                                          // MoveDef::breaks says. From anything else every hit takes 1, a blow as well. A volley that wears a Cover through is still
                                          // stopped by it to its end; then it falls
    float posture = 0.0f;                 // > 0: the posture damage of blows wears it down instead, as with the racks of Gensai (40). Of a Cover: beside `hits`, whichever is
                                          // used up first; without it no blade harms a Cover. So the player can cut a shelf to pieces (90), but not a bundle of bamboo
    Team side = Team::Enemy;              // whose blows and shots it does not feel; shots of both sides stop at a Cover, from in front and from behind
    FighterId carrier = kNoFighter;       // moves with him and stands in front of him; it is gone, without an event, while he is out of the fight. Of a Pot: who throws it, from where he stands
    BlastDef blast;                       // of a Pot or a Keg
    float damage = 0.0f, postureDamage = 0.0f;    // of that blast
    std::string tag;                      // the Id of its marker or a name of its own: for events, pictures and sounds
    int wearHeavy = 1, wearBlast = 1;     // of a Banner: see BannerDef
};
struct Prop {
    PropId id = 0;
    PropDef def;
    Vec2 position, velocity;
    int hitsLeft = 0;
    float worn = 0.0f;
    Tick since = 0, fuseEnds = 0;         // when it was put down; the tick on which it goes off, 0 = it is not lit
    FighterId by = kNoFighter;            // who threw, kicked, lit or planted it, or wore it through
    HazardId circle = -1;                 // of a Pot, and of a Keg that has been hit: where it goes off. It always lies where that will be, also while the pot still flies there
    Tick lands = 0;                       // of a Pot: the tick on which it lies still
    Tick falls = 0;                       // > 0: a volley has worn it through, and it falls on this tick
    Vec2 from;                            // where it was when the shots of the step before were judged
    bool given = false;                   // of a Banner: its bearer has given it up. It helps nobody any more and draws his enemies to it, see ThinkEnemy
};

// Ground on which it hurts to stand: the lane of a volley, the circle of a fuse, fire. First `warn` ticks in which it only shows,
// then `active` ticks in which it hurts: once for everybody, or again after `every` ticks. Cover stops a lane, not a circle.
enum class Harms : std::uint8_t { All, Player, Enemies };
struct HazardDef {
    bool lane = false;                    // false: a circle around `from`; true: a lane from `from` to `to`, 2 * radius wide
    Vec2 from, to;
    float radius = 1.0f, innerRadius = 0.0f;                            // innerRadius: of a circle, as in MoveDef
    Tick warn = 0, active = 0, every = 0;
    Tick thick = 0;                       // for the picture: in so many last ticks of the warning it is drawn thick, because now it is final
    float damage = 0.0f, postureDamage = 0.0f, blockScale = 1.0f;       // blockScale and blockOnly as in MoveDef
    bool blockOnly = false;
    Telegraph telegraph = Telegraph::Unparryable;                       // what the answer is: Projectile for a lane, Unparryable for a circle
    Harms harms = Harms::All;
    FighterId owner = kNoFighter;         // who is to blame when somebody dies of it
    std::string cause;                    // reported in place of a move id
    Tick hitstop = 0;                     // of whoever it hurts; a blast has 8
};
// The i-frames of a dodge let a body through a lane for as long as they last, which is less than a volley: he has to be out of it by then.
// In a circle they are no help. Without damage and posture damage it touches nobody and nothing.
struct Hazard {
    HazardId id = 0;
    HazardDef def;
    Tick age = 0;                         // steps it has lived through. It begins to hurt on step number warn + 1, and on that very step with warn = 0
    struct Touched { FighterId id; Tick again; };     // `again`: from this tick on it hurts him once more, if `every` is set
    std::vector<Touched> hurt;
    std::vector<PropId> worn;             // the things that it has hit
};
HATACORE_API bool Covers(const HazardDef& hazard, Vec2 centre, float radius);     // whether a body there touches the shape, whatever stands in the room
// Whether a body there would be hit. The core, the picture, the brains and the test players all ask this one. In a lane a Cover shelters
// whoever stands behind it: the line from the centre of the body along the lane, towards `from`, meets the circle of the Cover.
HATACORE_API bool Endangers(const class CombatWorld& world, const HazardDef& hazard, Vec2 centre, float radius);

// What happens beside the blows that CombatEvent tells of. The lists are apart because a thing is no fighter: whoever reads
// Events() may go on expecting an attacker and a target.
enum class WorldEventKind : std::uint8_t {
    PropHit, PropBroken, PotKicked,       // thing: the prop; who: whose blow or shot it was
    HazardWarned, HazardStruck,           // thing: the hazard; who: its owner. It shows (told on the second step of its life, if it does not hurt by then), it begins to hurt.
                                          // A pot or a keg that goes off is told of by HazardStruck alone
    BannerPlanted, BannerFallen, BannerLeft,      // thing: the prop; who: the bearer. It fell under blows (who struck it: the PropHit of the same step), or he has given it up
    OrderGiven, OrderWasted, AllyFell,    // who: the one who gave it, the one who fell; id: volley, charge or shield, or the name of the man
    TeamChanged, WentDown, Raised,        // who. Somebody who has risen and turned round is told of by TeamChanged on the step on which he is in the fight, also when his side is the old one
    BannerPulled, BannerBack,             // as above: he has taken it back, or the time of the decoy is over and he has it with him again
    FieldTaken, FieldFallen,              // the banner of the field. id: nobody, player or enemy, whose it is from now on; who: the one who won it or cut it down, if anybody did
    SatDown, Rises,                       // who: one of the men of the field
    // Orders.cpp. ManComes: id is a man whom an order has called, `thing` the how manieth he is, `at` where he comes in, five metres behind his leader (`who`): the engine puts him
    // into the world with AddOrdered. ManGoes: his time is over, he walks off (who, id). ManRetires: he would have fallen, and went back instead.
    ManComes, ManGoes, ManRetires,
    KeysRead,                             // who: the one who reads; thing: the fighter whose third blow with one key has just begun; id: the first move of that key
    Caught,                               // who: his weapon is caught; thing: the post; at: where; id: its tag
    Named,                                // who: he has fallen, his name has been read out, and he is getting up: CombatWorld::kAnswerTicks later comes Raised
    Expired                               // who: he lay there because of a list (MusterDef) and is dead now: nobody has called him in time, or nobody can any more. That he fell was told
                                          // when he fell, as HitOutcome::Killed. Whoever is dead at once, lies there by his own FighterDef::downTicks or goes with FallTogether has no Expired: see his phase
};
struct WorldEvent {
    Tick tick = 0;
    WorldEventKind kind = WorldEventKind::PropHit;
    FighterId who = kNoFighter;
    std::int32_t thing = -1;
    Vec2 at;
    std::string id = {};                  // the tag of the prop, the cause of the hazard
    float radius = 0.0f;                  // of the hazard: a blast is over and gone from Hazards() by the time anybody reads of it ...
    bool lane = false, harms = false;     // ... so this says as well whether it was a lane or a circle, and whether it does any harm at all
};

// Lets an outside rule, such as a boon, take part in a fight. Hooks may change fighters but must not add any.
class HATACORE_API CombatHooks {
public:
    virtual ~CombatHooks() = default;
    // An attack or dodge is possible and about to start; `self` is still in its previous phase. A hook can
    // drop it. One that has to wait, or costs more stamina than is left, is offered again while its command is buffered.
    virtual void OnStart(class CombatWorld& world, const Fighter& self, Action& action) = 0;
    // He has just raised his guard, and no tick of its parry window is over yet. `window` is that of the def; what is left in it is that of this
    // one guard (Fighter::parryTicks). Not asked for a guard that cannot parry at all: too soon after the last one, or he has never learned it.
    virtual void OnGuard(CombatWorld&, const Fighter& self, Tick& window) { (void)self; (void)window; }
    // What his banner gives to its bearer on this step, before anything else happens. Asked for everybody who can plant one, also when he stands
    // outside the circle and all three are 1.
    virtual void OnBanner(CombatWorld&, const Fighter& self, BannerGains& gains) { (void)self; (void)gains; }
    virtual void OnContact(CombatWorld& world, Contact& contact) = 0;      // right before this contact is applied
    // After every contact of the step has been applied and before anybody moves. Runs on every step.
    virtual void AfterStep(CombatWorld& world, const std::vector<Contact>& contacts) = 0;
    // For every entry of WorldEvents(), before AfterStep: a banner that falls, a pot that is kicked, a man who goes down. What AfterStep
    // itself sets off is told of right after it.
    virtual void OnWorldEvent(CombatWorld&, const WorldEvent&) {}
};

// ---- The banner of the field ---------------------------------------------------------------------------------------------------

// One banner that belongs to nobody, to the player's side or to the other, and the men round it who fight for whoever has it. The rules count and
// change sides; what the boss does about it is his brain's business.
enum class FieldOwner : std::uint8_t { Nobody, Player, Enemy };
struct FieldDef {
    float radius = 2.0f;                  // how near to it he wins it, who fights for the player
    Tick ticks = 90;                      // so long, in all; a blow stops the count and does not set it back
    Tick quiet = 30;                      // for so long after a blow nothing counts
    float lordTakes = 0.5f;               // see CombatWorld::FieldLord
    bool meets = false;                   // a banner of the player inside its circle takes away what either is good for, see CombatWorld::BannersMeet
};
struct FieldState {
    FieldDef def;
    FieldOwner owner = FieldOwner::Nobody;
    Tick progress = 0;                    // of def.ticks
    Vec2 at;                              // where it stands, or where it was last put down
    std::int32_t prop = 0;                // 0 = it does not stand: carried, or cut down
    bool carried = false;
    float circle = 0.0f, regen = 0.0f;    // metres round it, 0 = it has none: in there its lord gets so much posture back a second, while it is the enemy's. The screen draws it
    bool open = true;                     // whether it can be won by standing there
    std::vector<FighterId> men;           // in the order in which they joined
    FighterId lord = kNoFighter;
};

// ---- The baton of command ------------------------------------------------------------------------------------------------------

// One of those whom an order has called.
struct OrderMan {
    std::string id;
    FighterId body = kNoFighter;          // of a volley nobody is seen; otherwise he has one once the engine has called AddOrdered
    FighterId whom = kNoFighter;          // charge: whom he goes for, or holds
    Tick since = 0;                       // the tick on which he came in, 0 = not yet ...
    Tick busy = 0;                        // ... on which he took hold, or stood in his place with his bundle, 0 = not yet
    Tick first = 0;                       // charge: on which he took hold for the first time. His time runs from then: when the one he holds falls, he gives the rest of it to the next
    Vec2 way, mark;                       // charge: which way he drags him; where that one was a moment ago
    bool back = false, fell = false;      // he is no longer at it
};
struct Baton {
    FighterId who = kNoFighter;
    int left = 0, given = 0;              // orders that he still has; how many he has given in this room
    int book = 0;                         // by which RunDirector knows it for the one that it has handed out in this room; it means nothing here
    bool away = false;                    // put away for good, see CombatWorld::PutAway
    std::vector<std::string> men;         // who waits to be called, the next ones first. Whoever comes back goes to the end
    std::vector<std::string> fallen;      // who has fallen in this room
    OrderKind kind = OrderKind::None;     // the order that is under way
    Tick since = 0;                       // the tick on which it was given
    Vec2 at, aim{1.0f, 0.0f};             // where he stood then, and which way he pointed
    std::vector<OrderMan> sent;           // whom it has called
    bool worked = false;                  // it has done something: a shot has met somebody, somebody is held, a bundle has stopped a blow
    int rounds = 0;                       // of a volley: fired so far
    OrderKind last = OrderKind::None;     // the latest order, also when it is over, and the tick on which it was given: for a boss who gives orders himself
    Tick lastAt = 0, over = 0;            // ... and on which the latest one that has come to its end did so
    // The rest belongs to Orders.cpp: the press that waits, the planting of the baton that has come to its end, and which swings a bundle has stopped.
    OrderKind asked = OrderKind::None;
    Tick until = 0;
    Vec2 askedAim;
    int landed = 0;
    struct Stopped { FighterId by; int swing; FighterId man; };
    std::vector<Stopped> stopped;
};
// Why he cannot give an order now. Busy is not among them: a press waits a little for him to be free.
// NoFoe: nobody is there against whom he could give one, neither standing nor lying there: at a rest, in a shop, when a room has gone quiet. It costs nothing then.
enum class OrderBar : std::uint8_t { None, NotHis, Away, UnderWay, Spent, NoMen, NoFoe };
HATACORE_API const char* NameOf(OrderKind kind);          // "volley", "charge", "shield", or "" for none
// Shield beats volley, volley beats charge, charge beats shield: two leaders who give orders against each other (DESIGN.md 4.4).
HATACORE_API bool Beats(OrderKind mine, OrderKind his);

class HATACORE_API CombatWorld {
public:
    FighterId Add(const FighterDef& def, Team team, Vec2 position, Vec2 facing);
    void SetTransform(FighterId id, Vec2 position, Vec2 facing);
    void Submit(FighterId id, const Command& command);     // buffered for kInputBufferTicks
    void Step(bool integrateMovement);                     // true in tests and the simulator, false inside Unreal
    void SetHooks(CombatHooks* hooks) { hooks_ = hooks; }  // not owned; nullptr for none
    // Harm that no attack carries: for hooks during AfterStep, and between two steps for a brain that harms its own body. It is reported
    // with `cause` in place of a move id, between two steps among the events of the step that comes. Hooks are not asked about it, so one
    // effect cannot set off another without end. A stagger above 0 lasts that many ticks and ignores armour; with 0 the usual rules
    // decide, and below 0 it staggers nobody, short of breaking his posture. Returns Miss for a dead target.
    HitOutcome Inflict(FighterId source, FighterId target, float damage, float postureDamage, std::string_view cause, Tick stagger = 0);
    // Breaks his posture for exactly so many ticks, whatever brokenTicks says, and also when he is broken already. For the same callers and
    // reported in the same way, as PostureBroken. Does nothing to anybody who is no longer in the fight.
    void Break(FighterId source, FighterId target, Tick ticks, std::string_view cause);
    // Shots in the air. A new one is listed after the step that looses it and starts to fly on the next. Before each Step the
    // engine sweeps every shot from position to position + velocity * kFixedDt. When something solid that is no Cover is in the way it calls
    // RemoveProjectile with the distance to it: the shot still hits whoever stands in front of the cover, and nobody behind.
    // A distance of 0 removes it at once. Returns false when the shot is already gone.
    const std::vector<Projectile>& Projectiles() const { return projectiles_; }
    // Those that ended on the latest step: in somebody, at a thing or a wall, or because they had flown their way. `position` is where that was.
    const std::vector<Projectile>& EndedShots() const { return ended_; }
    bool RemoveProjectile(ProjectileId id, float afterMetres = 0.0f);
    // For hooks during AfterStep: a shot that has ended on this very step flies back from there to where its owner stands now, as a shot of
    // `by` with this share of its harm. It is a new one with a new swing; whoever it kills has been killed by `by`, with the move id of the shot. Returns 0 when there is
    // no such shot, when it was his own or when it is a ball (MoveDef::blockOnly), which nothing turns.
    ProjectileId TurnShot(ProjectileId ended, FighterId by, float share);
    const Fighter* Find(FighterId id) const;
    Fighter* FindMutable(FighterId id);
    const std::vector<Fighter>& Fighters() const { return fighters_; }
    const std::vector<CombatEvent>& Events() const { return events_; }   // from the latest Step only, with what was inflicted since the one before
    Tick Now() const { return now_; }
    static constexpr Tick kInputBufferTicks = 9;

    // Whether the swing that he is in has already met this target: it will not meet him again.
    bool HasMet(FighterId attacker, FighterId target) const;

    // The Point markers of the map. The engine tells them once, before the first Step; the brain of Gensai lays his lanes and racks by them.
    void SetPoints(std::vector<PointDef> points) { points_ = std::move(points); }
    const std::vector<PointDef>& Points() const { return points_; }

    // Things and dangerous ground. Between two steps they begin with the step that comes. A Pot is thrown by being added: it brings its circle.
    PropId AddProp(const PropDef& def);
    HazardId AddHazard(const HazardDef& def);
    const std::vector<Prop>& Props() const { return props_; }
    const std::vector<Hazard>& Hazards() const { return hazards_; }
    const Prop* FindProp(PropId id) const;                 // nullptr once it is broken or gone
    const Hazard* FindHazard(HazardId id) const;           // nullptr once it is over
    Hazard* FindHazardMutable(HazardId id);                // for hooks: a pot that has been kicked may burn wider
    bool RemoveProp(PropId id);                            // without an event, and with its circle; false when it is gone already
    bool RemoveHazard(HazardId id);
    // Something solid that is no business of the core stands in the way of a pot: it drops there, and its circle with it. The engine sweeps
    // a pot like a shot, from position to position + velocity * kFixedDt. Does nothing to a pot that lies still. The same for the banner of a bearer: on
    // BannerPlanted the engine looks from him to the pole, and where a wall is in between it stands in front of that.
    void LandProp(PropId id, Vec2 at);
    const std::vector<WorldEvent>& WorldEvents() const { return worldEvents_; }     // from the latest Step only
    // He fights for the other side from now on. His buffered commands, the swing he is in and his shots in the air are dropped, or an old
    // blow would hit new friends, or old ones. What hurts both sides anyway goes on: a ball, a pot, a lane.
    void SetTeam(FighterId id, Team team);
    // Somebody who lies Down stands up again with this share of his health. Does nothing for anybody else.
    void Raise(FighterId id, float share);
    // The same, but as somebody who has heard his name: he gets up for kAnswerTicks, in which nobody can touch him, and he does it once in his life. False for whoever does
    // not lie there or has been called before.
    bool Answer(FighterId id, float share);
    static constexpr Tick kAnswerTicks = 40;
    // The last of this side who has fallen within so many metres and can still answer; nullptr when there is nobody.
    const Fighter* LastFallen(Team team, Vec2 at, float within) const;
    // What tells somebody who may get up again from a dead man, as a mechanicState: "man_lies" as long as somebody can still call him, "man_answers" while he gets up. Empty
    // for the dead, for whoever stands, and for one who lies there for the second time.
    std::string_view Lies(FighterId id) const;
    // How many blows with one key somebody who is Reading has counted: 1 or 2, and 0 again when `window` ticks have passed since the last one.
    int SameKeys(FighterId id) const;
    // A banner of the player stands in the circle of the enemy's banner of the field, and FieldDef::meets: while both stand neither gives anything to anybody.
    bool BannersMeet() const;
    // He has had enough, or has not begun yet, and sits: out of the fight and alive, and nothing but Rise brings him back. What he has in his hands is
    // dropped, whom he holds is free; what he has loosed flies on. Somebody who lies Down sits up. Returns false for the dead and for whoever is out already.
    bool SitDown(FighterId id);
    // Somebody who sits stands up, and somebody who stands on the other side turns round: kRiseTicks later he is in the fight for this side. Until
    // then he is out of it and nobody can touch him. Asked again for another side he begins anew. Returns false for whoever has nothing to change, has
    // fallen, or has walked off.
    bool Rise(FighterId id, Team team);
    static constexpr Tick kRiseTicks = 60, kTurnTicks = 24;                 // the last kTurnTicks of it he has stood up and turns to his new foes
    // What he does who is not in the fight for now, as a mechanicState: "man_sits", "man_rises" or "man_turns". Empty for everybody else. Nobody asks
    // his brain while it is not empty.
    std::string_view Seated(FighterId id) const;

    // ---- The banners. Banner.cpp has the rules ----
    const Prop* BannerOf(FighterId id) const;              // his banner, which stands or is a decoy (Prop::given); nullptr while he has it with him
    bool InBanner(FighterId id) const;                     // he is in the circle of his banner, and there are enough enemies near it
    bool DrumSilent(Vec2 at) const;                        // a drum that is beaten here makes no sound: a banner of the player's side stands near
    // Whether he is winning a banner that stands at `at` this tick: within `radius` and not struck for `quiet` ticks, or his own banner has it in its circle.
    bool Wins(const Fighter& f, Vec2 at, float radius, Tick quiet) const;
    // The banner of the field: one in a world at most. It stands from now on, belongs to nobody and cannot be cut down.
    void RaiseField(const FieldDef& def, Vec2 at);
    const FieldState* Field() const { return field_.empty() ? nullptr : &field_.front(); }
    void JoinField(FighterId id);                          // one of its men. He sits down, unless it belongs to the side on which he stands
    void FieldLord(FighterId id);                          // while it belongs to the enemy, this one takes only FieldDef::lordTakes of all posture damage
    // Whose it is from now on. The first `men` of its men who can stand fight for him, the others sit; nobody's: all of them sit. The count begins
    // anew. `open`: whether the player's side can win it by standing there, which it never can while it has it already or while it is carried.
    void GiveField(FieldOwner owner, int men = 1000, bool open = true, FighterId by = kNoFighter);
    void LiftField();                                      // somebody carries it: it stands nowhere
    void PlantField(Vec2 at, int hits, float circle = 0.0f, float regen = 0.0f);       // and here it stands again. hits: so many blows of the player's side, of any weight, cut it
                                                           // down; 0 = none does. Once it has been cut down it lies there and is nobody's until it is planted again. circle, regen: see FieldState
    // The leader has fallen and nobody fights on without him: everybody of this side who is in the fight or lies Down is Dead at once, without
    // an event. Whoever is out stays as he is, and whoever was about to stand up for this side sits down again.
    void FallTogether(Team team);

    // ---- The baton of command. Orders.cpp has the rules ----
    // Before the first step: this one has so many orders left, and these men answer them, the next ones first. RunDirector::HandBaton knows both, and
    // RunDirector::KeepOrders writes back what has become of them after every step. `book`: see Baton.
    void TakeBaton(FighterId id, int orders, std::vector<std::string> men, int book = 0);
    const Baton* Orders() const { return baton_.empty() ? nullptr : &baton_.front(); }         // nullptr: nobody here gives orders
    OrderBar WhyNot(FighterId id, OrderKind kind) const;   // for the screen, and for whoever is told that no order is left
    int OrdersGiven(FighterId id) const;                   // in this room
    // Puts the man of a ManComes event into the world, `man` is its `thing`. His numbers are those of OrdersDef::man, his bundle that of the order; the def gives him his id and
    // his moves. Returns kNoFighter when the order is over by now. Whoever has not come in after 3 seconds is not waited for.
    FighterId AddOrdered(const FighterDef& def, int man, Vec2 at);
    const OrderMan* OrderOf(FighterId body) const;         // what the order asks of him; nullptr when he is not under one, or no longer
    // He has no orders and no banner any more, whatever he has left: the last part of Genkei. The order that is under way ends, a banner that stands is gone, without a word.
    void PutAway(FighterId id);
    // The fourth part of Genkei: he has at least so many orders again, and at least as many men wait. Those who are missing are nobody's names: `stranger`, as often as it takes.
    void Reinforce(FighterId id, int orders, std::string_view stranger);

private:
    struct Buffered { FighterId id; Command command; Tick expires; };
    bool Begin(Fighter& f, Action& action);
    bool TryStart(Fighter& f, const Command& command, bool parryReady);
    void Apply(Contact& contact);
    void LetGo();                                          // of whoever is Held by somebody who can no longer hold him
    void Collapse(Fighter& f);
    void StandUp(Fighter& f, float share);
    void Bury(Fighter& f);
    Tick Present() const { return stepping_ && !aged_ ? now_ : now_ + 1; }       // the first step in the life of whatever is put down now
    // Props.cpp
    void Carry();                                          // puts what is carried in front of its carrier
    void Fly();                                            // moves the pots in the air
    void Throw(const Fighter& f, const MoveDef& move);
    void Sweep(const Fighter& f, const MoveDef& move);     // what a swing does to the things that it touches
    PropId Stops(const Projectile& shot, Vec2 direction, float length, float& at) const;       // the first thing at which a shot ends within `length` metres; 0 = none
    void HitProp(PropId id, int hits, float posture, FighterId by, Vec2 at, Tick falls = 0);   // falls: if this wears it through, it stands until that tick
    void BreakProp(PropId id, FighterId by);
    void Light(PropId id, FighterId by);
    bool Feels(const Prop& prop, FighterId by) const;
    // Banner.cpp
    void Gain();                                           // what every bearer has from his banner on this step
    void Bear();                                           // planting, taking back, giving up
    bool BeginStill(Fighter& f, const std::string& moveId, CommandKind kind, Vec2 aim);        // a move that does nothing to anybody and is no Attack
    void Topple(const Prop& banner, FighterId by);         // it has been cut down
    void Contest();                                        // the banner of the field
    void Turn();                                           // whoever rises
    void Fallen(Fighter& f);                               // tells of somebody who has just lost all his health
    // Orders.cpp
    void Obey();                                           // the press, the order, who comes; how those who hold and those who are held move on this step
    void Serve();                                          // after the blows: what an order does, and who is done
    void Give(Fighter& f, OrderKind kind);
    void Dismiss(OrderMan& man);
    void CloseOrder();
    void VolleyContacts(std::vector<Contact>& contacts);
    bool AtTheMen(Contact& contact);                       // what a blow does to whoever stands under an order, and to whoever stands behind a bundle. True: the bundle has it
    FighterId WhomToHold(const OrderMan& man) const;
    void ReadKeys();                                       // Answers.cpp
    const Prop* PostBefore(const Fighter& f, const MoveDef& move, float& along) const;
    void Catch();
    void Muster();                                         // Muster.cpp: who is called, and who lies there for nothing
    // Hazard.cpp
    std::vector<std::pair<HazardId, FighterId>> Endangered() const;    // whom each hazard would hurt on this step
    void Age();                                            // what hazards do to things; then they are one tick older
    void Scorch(const Hazard& hazard);                     // what this one does to them
    void Clear();                                          // of hazards that are over, and of pots and kegs that have gone off
    void Report(HitOutcome outcome, FighterId from, FighterId to, std::string_view cause, float damage);
    void TellHooks();
    void Tell(WorldEventKind kind, FighterId who, std::int32_t thing, Vec2 at, std::string_view id, float radius = 0.0f);
    std::vector<Fighter> fighters_;
    std::vector<Projectile> projectiles_, ended_;
    std::vector<Buffered> buffer_;
    std::vector<std::vector<FighterId>> alreadyHit_;       // by each fighter's current swing
    std::vector<std::vector<PropId>> alreadySwept_;        // the same of things
    std::vector<CombatEvent> events_;
    CombatHooks* hooks_ = nullptr;
    std::vector<Prop> props_;
    std::vector<Hazard> hazards_;
    std::vector<WorldEvent> worldEvents_;
    std::vector<PointDef> points_;
    std::vector<FieldState> field_;                        // none or one
    std::vector<Baton> baton_;                             // none or one
    int swings_ = 0, things_ = 0;
    std::size_t told_ = 0;                                 // so many of worldEvents_ have been passed to the hooks
    bool stepping_ = false, aged_ = false;                 // aged_: the hazards have had their turn in this step
    ProjectileId shots_ = 0;
    Tick now_ = 0;
};

// Where to turn a raised guard or a braced spear: at the blow, the shot or the lane that will reach this fighter first within 45 ticks if
// everybody stays where he is, or at `fallback` when nothing will. What no guard stops does not count, nor what a Cover takes that withstands
// it, nor a shot that meets somebody else first; with `charges` only charges do, as for a braced spear. The engine and the test players use
// the same one, so that a blow from behind a locked enemy can be answered.
HATACORE_API Vec2 DefenceAim(const CombatWorld& world, FighterId self, Vec2 fallback, bool charges);

// True while the attacker's blade is out and touches a circle.
HATACORE_API bool SwingReaches(const Fighter& attacker, Vec2 centre, float radius);

HATACORE_API Result LoadFighter(const JsonValue& json, FighterDef& out);        // passes over members that it does not know
// The same, but a member that is neither known here nor named in `own` is a typing mistake and an error. `own`: what the caller reads by
// himself beside the fighter, and beside each of its moves. Whoever loads data of the game uses this one.
struct OwnMembers { std::vector<std::string_view> fighter, move; };
HATACORE_API Result LoadFighter(const JsonValue& json, const OwnMembers& own, FighterDef& out);
// The "props" of Content/Data/combat/props.json and props_chapter3.json: the numbers of the things that a marker of the map names, by their
// tag. Whoever puts one down adds where, on whose side and in whose hands.
HATACORE_API Result LoadProps(const JsonValue& json, std::vector<PropDef>& out);
// Reads the "kits" beside a fighter and checks them against its moves. Kits come in rank order, starting with the first rank.
HATACORE_API Result LoadKits(const JsonValue& json, const FighterDef& fighter, std::vector<KitDef>& out);
HATACORE_API const KitDef* KitFor(const std::vector<KitDef>& kits, Rank rank);   // a rank without a kit keeps the one below it
// The fighter with this kit's moves and defences only. Call it before RunDirector::ApplyBoons, which adds to the result. `later`: with what
// KitDef::later says; ReachedChapter(content, chapter of this run, kit.later.fromChapterId).
// `rank`: of whoever wears the kit, for KitHealth and KitOrders. `withBanner`, `withOrders`: whether the banner and the baton are his already. Whoever plays the game or a
// chapter of it calls HeroFor in Run.h, which knows every answer.
HATACORE_API FighterDef ApplyKit(const FighterDef& base, const KitDef& kit, bool later = false, Rank rank = Rank::Peasant, bool withBanner = false, bool withOrders = false);
// The health of this rank with this kit, which is that of KitFor(kits, rank): KitDef::maxHealth, or what `higher` says. 0 = that of the fighter.
HATACORE_API float KitHealth(const KitDef& kit, Rank rank);
// The baton that somebody of this rank has with this kit: its own, or that of a `higher` rank. nullptr = he has none.
HATACORE_API const OrdersDef* KitOrders(const KitDef& kit, Rank rank);

}  // namespace hata
