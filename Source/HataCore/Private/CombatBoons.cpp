// The behaviours in Content/Data/run/boons_*.json. Every number here is the one its description promises to the player.
//
// Nothing here can go on for ever: harm done by a behaviour goes through CombatWorld::Inflict, which asks no hook, and what a
// kill sets off waits for a later tick and happens once per enemy.
//
// A blow is what his own weapon does. A pot that he has kicked, a keg that he has lit and the fire of brace_fire harm in his name, so
// whoever dies of them is his kill, but what a description says of a hit is not meant for them: no pin, no pierce, no bonus. What comes
// from nobody (kNoFighter: his own pot, a volley without a master) harms him like anything else, but there is nobody to hold it against.
#include "CombatShared.h"
#include "Hata/Boons.h"

namespace hata {
namespace {

using namespace combat_detail;

enum Behaviour : int {
    kPerfectDodgeCounter, kBackHitPosture, kDodgeThroughSlow, kDodgeAfterimage, kDoubleDodge, kKillFreeDodge, kAfterimageTrap,
    kTipRangeDamage, kStandGround, kBrokenFirstHit, kTipPin, kLinePierce, kBlockedHitPressure, kBraceRiposte, kBraceAdvance, kBraceShockwave,
    kLowHealthBonus, kGrudgeMark, kCoinsCheatDeath, kHealthPaysStamina, kKillExplosion, kRoomStartRush, kMarkSharesDamage,
    kRoomWard, kSlowHeavyWindup, kKillGrace,
    kNearMissDamage, kGapRun, kCoverBreath, kBraceFire, kKickedPot,
    kParryWindow, kParryAnswer, kParryStamina, kParryTwoMen, kParryTurnsArrow, kParryStill, kParryDebt, kParryBreakSweep, kParryLowHealth,
    kStepsWard, kFirstBreak,
    kBannerWide, kBannerDeep, kBannerNone, kBannerBait, kBannerNames, kBannerCarried, kBannerFire, kBannerHedge,
    kOrderLong, kOrderShields, kOrderSecond, kOrderAnswer, kOrderSpare, kOrderAlone, kBehaviours         // new ones go to the end: what a seed offers in an earlier chapter depends on the order
};
constexpr const char* kNames[] = {
    "perfect_dodge_counter", "back_hit_posture", "dodge_through_slow", "dodge_afterimage", "double_dodge", "kill_free_dodge", "afterimage_trap",
    "tip_range_damage", "stand_ground", "broken_first_hit", "tip_pin", "line_pierce", "blocked_hit_pressure", "brace_riposte", "brace_advance", "brace_shockwave",
    "low_health_bonus", "grudge_mark", "coins_cheat_death", "health_pays_stamina", "kill_explosion", "room_start_rush", "mark_shares_damage",
    "room_ward", "slow_heavy_windup", "kill_grace",
    "near_miss_damage", "gap_run", "cover_breath", "brace_fire", "kicked_pot",
    "parry_window", "parry_answer", "parry_stamina", "parry_two_men", "parry_turns_arrow", "parry_after_stillness", "parry_debt", "parry_break_sweep", "parry_low_health",
    "steps_ward", "first_break_stamina",
    "banner_wide", "banner_deep", "banner_none", "banner_bait", "banner_names", "banner_carried", "banner_fire", "banner_hedge",
    "order_long", "order_shields", "order_second", "order_answer", "order_spare", "order_alone"};
static_assert(sizeof(kNames) / sizeof(kNames[0]) == kBehaviours && kBehaviours <= 64);

constexpr Tick Tenths(int tenths) { return tenths * kTicksPerSecond / 10; }

constexpr float kFar = 1.8f, kNear = 1.2f;      // metres between the two centres: 枪尖 and 钉足
constexpr float kCos20 = 0.9396926f, kCos45 = 0.70710678f, kCos60 = 0.5f;
constexpr float kGraze = 1.0f;                  // 数药: metres between the line of a shot and his centre
constexpr float kGapSight = 6.0f, kGapPace = 1.18f, kGapShots = 0.7f;                     // 走空; kGapShots: what is left of a ball or a blast while the way is clear
constexpr float kCoverSide = 1.2f, kCoverBreathing = 1.4f, kCoverHurts = 0.7f;           // 靠壁: metres from the edge of the cover to his centre
// Chapter 1 keeps the first number. In a room with six men and with a shop on the way 记仇 and 渡钱 were worth more than all others, and 回枪 nothing.
// With 共业 a boss paid half as much again for the worst that he can do, and his worst could be ignored.
struct FirstAndLater { float first, later; float For(bool isLater) const { return isLater ? later : first; } };
constexpr FirstAndLater kMarkBonus{1.3f, 1.15f}, kMarkHeals{5.0f, 3.0f}, kFerryCoins{60.0f, 120.0f}, kRiposteHeals{0.0f, 8.0f}, kShared{1.5f, 1.0f};
// And from chapter 3 on (third_): with the school of the blade there are four, and alone through that chapter 怨火 was the fastest by far, 镰影 the slowest.
// The last three keep the first number against a boss, or whoever never touches what a boss asks of him would win as often as all others.
constexpr FirstAndLater kEmber{0.10f, 0.07f}, kCounterDamage{1.6f, 2.0f}, kBackDamage{1.25f, 1.6f}, kFlowingDamage{1.25f, 1.5f};      // 余烬, 回身镰, 绕背, 二段步
constexpr Tick kTrapAgain = 600;                // 影缝: from chapter 2 on a boss is caught once in so many ticks. Else he stands still every other second, and whatever he does can be ignored
constexpr float kFireRadius = 1.5f, kFireDamage = 3.0f;                                  // 引火
constexpr Tick kFireTicks = 180, kFireEvery = 30;
constexpr float kPotWider = 0.6f, kPotDamage = 1.5f;                                     // 还火
constexpr Tick kWindowMore = 3, kWindowMost = 16;                                        // 净刃; kWindowMost: no boons together make a parry easier than this
constexpr Tick kStillFor = 45, kStillWindow = 15;                                        // 止水
constexpr float kEdgePosture = 10.0f, kStillPosture = 35.0f;                             // 净刃, 止水: beside what a parry costs whoever is no boss. Without it a sure hand had nothing from a longer window
constexpr Tick kDebtWindow = 8;                                                          // 借刃: whatever else he owns
constexpr float kDebtShare = 0.75f, kDebtBoss = 0.08f;                                   // of the whole bar, beside what every parry costs: together enough for every bar up to 140
constexpr Tick kAnswerWithin = 45, kSecondWithin = 90;                                   // 还刃, 分月
constexpr float kAnswerDamage = 1.5f, kSecondPosture = 40.0f, kParryBreath = 12.0f;      // 还刃, 分月, 纳息
constexpr int kBreaths = 4;                                                              // 纳息: so many times in a room a breath that he has no room for heals him
constexpr float kBreathHeals = 2.0f;
constexpr float kTurnedShare = 4.0f, kTurnedBoss = 1.0f;                                 // 回矢: of what the arrow does by itself; back at a boss
constexpr float kSweepArc = 180.0f, kSweepDamage = 2.0f;                                 // 半月; the blow is no stronger against a boss, or one break decides the whole fight
constexpr float kRedBelow = 0.35f, kRedPosture = 1.8f;                                   // 赤刃
constexpr float kPacesFor = 37.0f, kStakeStamina = 40.0f;                                // 三十七步: metres; 未刨之桩
constexpr int kWardsARoom = 2;                                                           // 三十七步: without a limit whoever walked round until the ward was there before every exchange could not lose
constexpr float kWideRadius = 6.0f;                                                      // 宽旗
constexpr int kWideNeeds = 1;
constexpr int kDeepHits = 5, kDeepWear = 2;                                              // 深桩
constexpr int kDeepPlant = 10, kDeepPull = 6, kDeepAfter = 2;                            // startup of the two moves, and their recovery: 13 and 9 ticks in place of 26 and 18
constexpr float kFreePace = 1.08f, kFreeBreathing = 1.2f, kFreePosture = 1.3f;           // 不举旗
constexpr Tick kBaitTicks = 240;                                                         // 饵旗
constexpr float kBaitDamage = 2.0f;
constexpr float kNameDamage = 0.08f, kNameInCircle = 0.16f, kNameBoss = 0.5f;            // 绣名, for each name; while he stands in the circle of his banner; what is left of either against a boss, whose fight goes on for long after his men have fallen
constexpr int kMostNames = 4;
constexpr Tick kCarriedTicks = 600;                                                      // 背旗
constexpr float kOnHisBack = 0.2f;                                                       // of what the circle gives, as long as he has it on his back
constexpr float kFallenReach = 3.0f, kFallenDamage = 30.0f, kFallenPosture = 40.0f;      // 倒旗火
constexpr float kHedgeShare = 0.75f;                                                     // 旗下枪列
constexpr Tick kHedgeAgain = 600;                                                        // a boss runs into it with a blow that is no charge once in so many ticks; else it would hold him where he is
constexpr Tick kLongCharge = 780;                                                        // 长鼓
constexpr int kDoubleHits = 4;                                                           // 叠盾: what each bundle withstands
constexpr Tick kDoubleTime = 450;                                                        // ... and how long it stands. Where a boss is, as long as always: longer ones beat Genkei for whoever has not learnt him yet
constexpr Tick kSecondRound = 40;                                                        // 二列
constexpr float kSecondShare = 0.5f;                                                     // a boss is out of its way, see Strike
constexpr float kCalledBelow = 0.4f, kCalledHeals = 15.0f, kCalledBoss = 8.0f;           // 应名; Boss, here and below: where one is
constexpr float kAttended = 0.75f, kAttendedBoss = 0.9f;                                 // 惜兵: what is left of the harm that comes to him as long as his men are there
constexpr float kAloneDamage = 1.35f, kAloneHurt = 0.85f, kAloneBoss = 1.1f;             // 独行: what his blows do, what is left of the harm that comes to him; where a boss is, only the blows, against everybody there. The order that he brings home is RunFights.cpp's
constexpr float kFullBonus = 6.0f, kBeyondCounts = 0.25f;                                // boons multiply with each other; what they make of a blow beyond six times counts a quarter, from chapter 2 on
constexpr Tick kPutOff = -1;                    // 尸火, in Foe::burnAt: not before he falls again

float Distance(const Fighter& a, const Fighter& b) { return LengthOf(b.position - a.position); }
bool Alive(const Fighter& f) { return InFight(f) && f.health > 0.0f; }                  // whoever lies down or has left the fight is out of reach of every boon
bool Fallen(const Fighter& f) { return f.phase == Phase::Dead || f.phase == Phase::Down || f.health <= 0.0f; }
bool IsBoss(const Fighter& f) { return std::string_view(f.def.id).substr(0, 5) == "boss_"; }
bool BossIn(const CombatWorld& world) { return std::any_of(world.Fighters().begin(), world.Fighters().end(), IsBoss); }        // also one who has fallen
bool Harmful(const MoveDef* move) { return move && (move->damage > 0.0f || move->postureDamage > 0.0f); }
// 饵旗: what somebody does with his hands. A boss does not fall for it: whatever he strikes at, it is not the pole.
bool TakesTheBait(const Fighter& f, const MoveDef* move) { return !IsBoss(f) && Harmful(move) && move->projectileSpeed <= 0.0f && move->blast.radius <= 0.0f; }
bool BigGun(const MoveDef* move) { return move && move->breaks > 0; }
bool Plain(Telegraph t) { return t == Telegraph::None || t == Telegraph::Normal; }
bool Special(Telegraph t) { return t == Telegraph::Heavy || t == Telegraph::Unparryable || t == Telegraph::Undodgeable || t == Telegraph::Charge; }
void Refill(Fighter& f, float stamina) { f.stamina = std::min(f.def.maxStamina, f.stamina + stamina); }

const Fighter* EnemyOf(const Fighter& me, const CombatWorld& world, FighterId id) { const Fighter* f = world.Find(id); return f && f->team != me.team ? f : nullptr; }

float DistanceToPath(Vec2 point, Vec2 from, Vec2 to) {
    const Vec2 path = to - from, offset = point - from;
    const float square = DotOf(path, path), share = square > 0.0f ? std::clamp(DotOf(offset, path) / square, 0.0f, 1.0f) : 0.0f;
    return LengthOf(offset - path * share);
}

}  // namespace

const std::vector<std::string>& ImplementedBehaviours() {
    static const std::vector<std::string> names(std::begin(kNames), std::end(kNames));
    return names;
}

BoonEffects::Foe& BoonEffects::FoeAt(FighterId id) {
    const std::size_t index = static_cast<std::size_t>(id);
    if (index >= foes_.size()) foes_.resize(index + 1);                               // enemies may join during a fight
    return foes_[index];
}

void BoonEffects::EnterRoom(CombatWorld& world, FighterId player) {
    world.SetHooks(this);
    player_ = player;
    room_ = Room{};
    foes_.clear();
    through_.clear();
    owned_ = 0;
    later_ = !run_.chapterId.empty() && !content_.chapters.empty() && run_.chapterId != content_.chapters.front().id;
    third_ = ReachedChapter(content_, run_.chapterId, "ch3");
    fourth_ = ReachedChapter(content_, run_.chapterId, "ch4");
    allOrders_ = 0;
    for (const ChapterDef& chapter : content_.chapters) if (chapter.id == run_.chapterId) allOrders_ = chapter.orders.most;
    healOnKill_ = perfectDodgeDamage_ = parryPosture_ = braceDamage_ = Bonus{};
    for (const BoonDef& boon : content_.boons) {
        if (std::find(run_.boons.begin(), run_.boons.end(), boon.id) == run_.boons.end()) continue;
        for (int i = 0; i < kBehaviours; ++i) if (boon.behaviour == kNames[i]) owned_ |= std::uint64_t{1} << i;
        for (const StatMod& mod : boon.mods) {
            Bonus* bonus = mod.stat == ModStat::HealOnKill ? &healOnKill_ : mod.stat == ModStat::PerfectDodgeDamage ? &perfectDodgeDamage_ : mod.stat == ModStat::ParryPosture ? &parryPosture_ : mod.stat == ModStat::BraceDamage ? &braceDamage_ : nullptr;
            if (bonus) { bonus->add += mod.add; bonus->mul *= mod.mul; }
        }
    }
    Fighter* me = world.FindMutable(player);
    if (!me) return;
    me->health = std::clamp(run_.health, 0.0f, me->def.maxHealth);
    me->braceSpeed = Owns(kBraceAdvance) ? 0.4f : 0.0f;
    BannerDef& banner = me->def.banner;                                                 // never less than he has without them
    if (Owns(kBannerWide)) { banner.radius = std::max(banner.radius, kWideRadius); banner.needs = std::min(banner.needs, kWideNeeds); }
    if (Owns(kBannerDeep)) {
        banner.hits = std::max(banner.hits, kDeepHits);
        banner.wearHeavy = std::min(banner.wearHeavy, kDeepWear);
        for (MoveDef& move : me->def.moves) {
            if (move.id != banner.plantMove && move.id != banner.pullMove) continue;
            move.startup = std::min(move.startup, move.id == banner.plantMove ? kDeepPlant : kDeepPull);
            move.recovery = std::min(move.recovery, kDeepAfter);
        }
    }
    if (Owns(kBannerBait)) banner.decoyTicks = std::max(banner.decoyTicks, kBaitTicks);
    Muster(me->def.orders, BossIn(world));
    room_.position = me->position;
    room_.lastMove = world.Now();
    room_.ward = Owns(kRoomWard);
    room_.stake = Owns(kFirstBreak);
    room_.lastDeed = world.Now();
    bool enemies = false;
    for (const Fighter& f : world.Fighters()) if (f.team != me->team) { if (Alive(f)) enemies = true; else if (!f.seated) FoeAt(f.id).dead = true; }      // who sits may still get up
    room_.rushWaits = Owns(kRoomStartRush);
    if (enemies && room_.rushWaits) Rush(world.Now(), *me);
    room_.breath = me->def.staminaRegenPerSecond;
    LookAround(world, *me);
    run_.health = me->health;
}

// What his orders do in this room. Nobody more comes, whatever he owns: a fight in chapter 5 has seven bodies, and two of them are his men (DESIGN.md 2.6).
void BoonEffects::Muster(OrdersDef& orders, bool boss) const {
    if (Owns(kOrderLong)) orders.charge.ticks = std::max(orders.charge.ticks, kLongCharge);
    if (Owns(kOrderShields)) { orders.shield.hits = std::max(orders.shield.hits, kDoubleHits); if (!boss) orders.shield.ticks = std::max(orders.shield.ticks, kDoubleTime); }
    if (Owns(kOrderSecond)) { orders.volley.again = kSecondRound; orders.volley.againShare = kSecondShare; }
    if (Owns(kOrderSpare)) orders.spares = true;
}

// With the first enemy, whether he stands there already or comes later.
void BoonEffects::Rush(Tick now, Fighter& me) {
    if (me.health > 1.0f) me.health = std::max(1.0f, me.health * 0.95f);
    room_.rushUntil = now + Tenths(120);
    room_.rushWaits = false;
}

// ---- As an action starts ----------------------------------------------------------------------------------------------

void BoonEffects::OnStart(CombatWorld& world, const Fighter& self, Action& action) {
    const Tick now = world.Now();
    Fighter* me = world.FindMutable(player_);
    if (!me || !Alive(*me) || action.kind == CommandKind::Plant || action.kind == CommandKind::Order) return;               // neither a blow nor a dodge
    if (self.id == player_) { StartOwn(world, *me, action); return; }
    if (self.team == me->team) return;
    if (action.kind == CommandKind::Dodge) {                                           // a pinned enemy may only turn and attack
        if (now <= FoeAt(self.id).pinUntil && !IsBoss(self)) action.refused = true;
        return;
    }
    const MoveDef& move = self.def.moves[static_cast<std::size_t>(action.moveIndex)];
    if (const Prop* bait = Owns(kBannerBait) ? world.BannerOf(player_) : nullptr; bait && bait->given && TakesTheBait(self, &move)) {
        MoveDef reach = move;
        reach.range += std::max(move.lunge, 0.0f);
        if (SectorTouches(self.position, action.aim, reach, bait->position, bait->def.radius)) FoeAt(self.id).baitSwing = action.swing;
    }
    if (Owns(kSlowHeavyWindup) && Special(move.telegraph) && Distance(*me, self) <= 6.0f) action.startup = (action.startup * 13 + 5) / 10;
    if (now > room_.imageSince && now <= room_.imageUntil && !IsBoss(self) && Harmful(&move)) {      // nobody loads his gun at an image
        action.aim = UnitOr(room_.imageAt - self.position, action.aim);
        action.tracking = 0;                                                          // it stays on the image, which does not move
        if (move.blast.radius > 0.0f) action.distance = std::max(LengthOf(room_.imageAt - self.position), 0.01f);       // 0 would be as far as he can throw
    }
}

void BoonEffects::EndDodge(Tick now) {
    room_.dodging = false;
    room_.dodgeEnded = now;
    room_.mayDodgeTwice = !room_.secondDodge;
}

// The window of a guard that is just being raised. What makes it longer adds up, but never beyond kWindowMost; a wide one is used up by raising
// the guard, whether anything comes or not.
void BoonEffects::OnGuard(CombatWorld& world, const Fighter& self, Tick& window) {
    if (self.id != player_) return;
    const Tick own = window;
    if (room_.still) window = std::max(window, kStillWindow);
    if (Owns(kParryWindow)) window += kWindowMore;
    window = std::min(window, std::max(own, kWindowMost));
    if (Owns(kParryDebt)) window = kDebtWindow;
    room_.calm = room_.still;
    if (room_.still) { room_.still = false; room_.lastDeed = world.Now(); }
}

// The two bodies of one boss break together, whichever of them was parried last.
bool BoonEffects::BrokenByParry(const CombatWorld& world, const Fighter& foe) const {
    if (foe.phase != Phase::Broken) return false;
    for (std::size_t i = 0; i < foes_.size(); ++i) if (foes_[i].parried && (world.Fighters()[i].id == foe.id || ShareABar(world.Fighters()[i], foe))) return true;
    return false;
}

// 半月: whether this is a heavy blow at a man whose guard has been broken by a parry. He must stand where the blow would reach him anyway.
bool BoonEffects::SweepsAt(const CombatWorld& world, const Fighter& me, const Action& action) const {
    const MoveDef& move = me.def.moves[static_cast<std::size_t>(action.moveIndex)];
    if (move.telegraph != Telegraph::Heavy) return false;
    MoveDef reach = move;
    reach.range += std::max(move.lunge, 0.0f);
    return std::any_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) {
        return f.team != me.team && Alive(f) && BrokenByParry(world, f) && SectorTouches(me.position, action.aim, reach, f.position, f.def.radius, 0.0f);
    });
}

// Whatever this action uses up is only marked as used at the end, when it is certain to start.
void BoonEffects::StartOwn(const CombatWorld& world, Fighter& me, Action& action) {
    const Tick now = world.Now();
    const bool attack = action.kind == CommandKind::Attack;
    if (room_.dodging && me.phase != Phase::Dodge) EndDodge(now);                       // it ended on this very tick
    const bool counter = attack && Owns(kPerfectDodgeCounter) && now <= room_.counterUntil;
    const bool riposte = attack && Owns(kBraceRiposte) && me.phase == Phase::Brace && now <= room_.riposteUntil;
    const bool flowing = Owns(kDoubleDodge) && room_.dodgeEnded > 0 && now - room_.dodgeEnded <= Tenths(5), second = flowing && !attack && room_.mayDodgeTwice;
    const bool untouchable = !attack && Owns(kKillFreeDodge) && now <= room_.freeDodgeUntil;
    if (second) action.staminaCost *= 0.5f;
    if (counter || riposte || untouchable) action.staminaCost = 0.0f;
    if (riposte) action.startup = 0;
    if (untouchable) { action.iFrameStart = 0; action.iFrames = me.def.dodgeTicks; }   // the perfect window stays where it is

    const float missing = action.staminaCost - me.stamina;
    if (missing > 0.0f) {
        if (!Owns(kHealthPaysStamina) || me.health <= 1.0f) return;                    // the core refuses it
        action.staminaCost = me.stamina;
        me.health = std::max(1.0f, me.health - missing * 0.5f);
    }
    if (counter) { room_.counterUntil = 0; room_.counterSwing = action.swing; }
    if (riposte) room_.riposteUntil = 0;
    if (attack && Owns(kParryAnswer) && now <= room_.answerUntil) { room_.answerUntil = 0; room_.answerSwing = action.swing; }
    if (attack && Owns(kParryBreakSweep) && SweepsAt(world, me, action)) { action.arcDegrees = kSweepArc; room_.sweepSwing = action.swing; }
    if (attack && flowing) room_.flowingSwing = action.swing;
    if (attack) return;
    if (untouchable) room_.freeDodgeUntil = 0;
    room_.dodging = true;
    room_.secondDodge = second;
    room_.untouchable = untouchable;
    if (Owns(kDodgeAfterimage)) { room_.imageAt = me.position; room_.imageSince = now; room_.imageUntil = now + Tenths(12); room_.trapSprung = false; }
}

// ---- As a contact is applied --------------------------------------------------------------------------------------------

void BoonEffects::OnContact(CombatWorld& world, Contact& contact) {
    Fighter* me = world.FindMutable(player_);
    if (!me) return;
    if (contact.target == player_) Defend(world, *me, contact);
    else if (contact.attacker == player_) if (const Fighter* target = EnemyOf(*me, world, contact.target)) Strike(world, *me, *target, contact);
}

// What a parry costs the one who has been parried. First what multiplies the parry itself, then what comes beside it, so that two boons never
// multiply with each other. An arrow has nobody at its other end, and what the core adds for nobody is never applied.
void BoonEffects::Parry(const CombatWorld& world, const Fighter& me, Contact& contact) {
    contact.counterPosture = parryPosture_.On(contact.counterPosture);
    const Fighter* foe = contact.ranged ? nullptr : EnemyOf(me, world, contact.attacker);
    if (!foe) return;
    if (Owns(kParryLowHealth) && me.health <= me.def.maxHealth * kRedBelow) contact.counterPosture *= kRedPosture;
    if (!IsBoss(*foe)) contact.counterPosture += ((Owns(kParryWindow) ? kEdgePosture : 0.0f) + (room_.calm ? kStillPosture : 0.0f)) * foe->parryTaken;
    if (Owns(kParryDebt)) contact.counterPosture += foe->def.maxPosture * (IsBoss(*foe) ? kDebtBoss : kDebtShare) * foe->parryTaken;
    if (!Owns(kParryTwoMen)) return;
    const Fighter* first = world.Now() <= room_.secondUntil ? world.Find(room_.firstMan) : nullptr;
    if (!first || first->id == foe->id) {                                                // he is the first, or the first once more
        room_.firstMan = foe->id;
        room_.secondUntil = world.Now() + kSecondWithin;
        return;
    }
    contact.counterPosture += kSecondPosture;
    if (!ShareABar(*first, *foe)) FoeAt(first->id).owes = true;
    room_.firstMan = kNoFighter;                                                        // both are paid for: the next two count from the beginning
    room_.secondUntil = 0;
}

// 未刨之桩. The core breaks him when the bar is full, and behind his guard also when there is no breath left. This asks the same questions one
// moment earlier and leaves him as he would be after the break, without the break. A boss who catches him in the middle of his own blow breaks him all
// the same: the last phase of the twins asks him not to strike into the empty beat, and no boon answers that for him.
void BoonEffects::SaveFromBreak(const CombatWorld& world, Fighter& me, Contact& contact) {
    if (!room_.stake || me.phase == Phase::Broken) return;
    const bool striking = me.phase == Phase::Startup || me.phase == Phase::Active || me.phase == Phase::Recovery;
    if (const Fighter* by = world.Find(contact.attacker); striking && by && IsBoss(*by)) return;
    const bool full = me.posture + contact.postureDamage * me.postureTaken >= me.def.maxPosture;
    const bool breathless = contact.outcome == HitOutcome::Blocked && contact.guardCost > 0.0f && me.stamina - contact.guardCost <= 0.0f;
    const bool holds = contact.outcome == HitOutcome::Blocked && contact.telegraph == Telegraph::Undodgeable;
    if (holds || !(full || breathless) || (contact.outcome != HitOutcome::Blocked && contact.damage >= me.health)) return;
    room_.stake = false;
    me.posture = 0.0f;
    me.stamina = std::max(0.0f, me.stamina - kStakeStamina);
    contact.postureDamage = contact.guardCost = 0.0f;
    contact.canStagger = false;
}

// 旗下枪列: the braced spear meets a blow that is no charge as well, with three quarters of what a charge gets. The spear has to be set and to point
// at him, as against a charge. What no guard stops and what no dodge avoids it does not stop either, and a shot has nobody at its other end.
void BoonEffects::MeetHedge(const CombatWorld& world, const Fighter& me, Contact& contact) {
    if (contact.outcome != HitOutcome::Hit || contact.hazard >= 0 || contact.ranged || me.phase != Phase::Brace || !(Plain(contact.telegraph) || contact.telegraph == Telegraph::Heavy)) return;
    const MoveDef* brace = MoveAt(me.def, FindMove(me.def, me.def.braceMove));
    const Fighter* foe = EnemyOf(me, world, contact.attacker);
    if (!brace || !foe || me.phaseTick < brace->startup || !room_.circled) return;
    if (DotOf(me.facing, UnitOr(foe->position - me.position, contact.direction * -1.0f)) < kCos45) return;
    if (IsBoss(*foe)) {
        if (world.Now() < FoeAt(foe->id).hedgeAgainFrom) return;
        for (const Fighter& f : world.Fighters()) if (f.id == foe->id || ShareABar(f, *foe)) FoeAt(f.id).hedgeAgainFrom = world.Now() + kHedgeAgain;
    }
    contact.outcome = HitOutcome::Braced;
    contact.counterDamage = brace->damage * kHedgeShare;
    contact.counterPosture = brace->postureDamage * me.gains.postureShare * kHedgeShare;
}

void BoonEffects::Defend(const CombatWorld& world, Fighter& me, Contact& contact) {
    const Tick now = world.Now();
    if (Owns(kBannerHedge)) MeetHedge(world, me, contact);
    const bool blocked = contact.outcome == HitOutcome::Blocked;
    if (room_.untouchable && me.phase == Phase::Dodge && contact.outcome == HitOutcome::Hit) contact.outcome = HitOutcome::Dodged;   // even what no other dodge avoids
    switch (contact.outcome) {
        case HitOutcome::Dodged: if (now <= room_.graceUntil) contact.outcome = HitOutcome::PerfectDodge; return;
        case HitOutcome::PerfectDodge: return;
        case HitOutcome::Parried: Parry(world, me, contact); return;
        case HitOutcome::Braced:
            contact.counterDamage = braceDamage_.On(contact.counterDamage);
            if (Marked() == contact.attacker) contact.counterDamage *= kMarkBonus.For(later_);
            return;
        default: break;
    }
    if (now <= room_.safeUntil) { contact.ignored = true; return; }
    const Fighter* attacker = contact.hazard < 0 ? world.Find(contact.attacker) : nullptr;
    const MoveDef* move = attacker ? MoveAt(attacker->def, contact.moveIndex) : nullptr;
    const bool moves = move && (move->push > 0.0f || (!blocked && (move->hold > 0 || move->slow > 0)));          // it shoves, holds or binds him: canStagger = false stops that as well
    if ((room_.ward || PacedOut()) && (contact.postureDamage > 0.0f || (!blocked && contact.damage > 0.0f) || moves)) {
        if (PacedOut()) { run_.paces = 0.0f; ++room_.walked; } else room_.ward = false; // the one that he can walk for again goes first
        contact.damage = contact.postureDamage = contact.guardCost = 0.0f;
        contact.canStagger = false;
        return;
    }
    const bool moving = LengthOf(me.moveInput) > 1e-5f || me.phase == Phase::Dodge;
    const bool rooted = Owns(kStandGround) && !moving && now - room_.lastMove >= Tenths(8), rushing = now <= room_.rushUntil;
    if (rooted) { contact.postureDamage *= 0.5f; contact.damage *= 0.8f; }
    if (Owns(kGapRun) && room_.wayIsClear) {                                             // a volley is to be left, not to be borne: with it whoever hides at Gensai's could wait for ever
        const Hazard* ground = contact.hazard >= 0 ? world.FindHazard(contact.hazard) : nullptr;
        if (ground ? !ground->def.lane : contact.ranged) contact.damage *= kGapShots;
    }
    if (Owns(kCoverBreath) && room_.leans) contact.damage *= kCoverHurts;
    if (Attended(world)) contact.damage *= BossIn(world) ? kAttendedBoss : kAttended;
    if (WalksAlone(world) && !BossIn(world)) contact.damage *= kAloneHurt;
    if ((rooted || rushing) && Plain(contact.telegraph)) contact.canStagger = false;
    if (rushing && contact.telegraph == Telegraph::Projectile) contact.canStagger = false;
    if (!blocked && Owns(kCoinsCheatDeath) && contact.damage >= me.health && static_cast<float>(run_.coins) >= kFerryCoins.For(later_)) {
        run_.coins = 0;
        me.health = std::max(me.health, 20.0f);
        contact.damage = me.health - 20.0f;
        contact.postureDamage = 0.0f;
        contact.canStagger = false;
        room_.safeUntil = now + Tenths(10);
    }
    SaveFromBreak(world, me, contact);
}

void BoonEffects::Strike(const CombatWorld& world, Fighter& me, const Fighter& target, Contact& contact) {
    const Tick now = world.Now();
    if (contact.hazard >= 0) {                                                          // no blow of his
        const auto kicked = [&](const Prop& prop) { return prop.def.kind == PropKind::Pot && prop.circle == contact.hazard && prop.by == player_; };
        if (Owns(kKickedPot) && std::any_of(world.Props().begin(), world.Props().end(), kicked)) contact.damage *= kPotDamage;
        return;
    }
    if (contact.ranged) {                                                               // an arrow that he has sent back, or a ball of a volley. A boss steps out of the second round of 二列: else three volleys were the answer to all that Genkei asks
        const Baton* baton = world.Orders();
        if (IsBoss(target) && baton && baton->who == player_ && baton->kind == OrderKind::Volley && baton->rounds > 1 && contact.moveIndex == FindMove(me.def, me.def.orders.volleyMove)) contact.outcome = HitOutcome::Dodged;
        return;
    }
    if (contact.outcome == HitOutcome::Blocked && Owns(kBlockedHitPressure)) {
        // A shield takes its share of the blow, but not of what is added.
        const float whole = me.def.moves[static_cast<std::size_t>(contact.moveIndex)].postureDamage;
        contact.postureDamage = contact.postureDamage == whole ? whole * 1.8f : contact.postureDamage + whole * 0.8f;
        if (contact.swing == me.action.swing && contact.swing != room_.refundedSwing) { room_.refundedSwing = contact.swing; Refill(me, me.action.staminaCost * 0.5f); }
    }
    if (contact.outcome != HitOutcome::Hit) return;
    const float whole = contact.damage;
    if (now <= room_.perfectUntil) contact.damage = perfectDodgeDamage_.On(contact.damage);
    if (contact.swing == room_.counterSwing) contact.damage *= kCounterDamage.For(third_ && !IsBoss(target));
    if (contact.swing == room_.answerSwing) contact.damage *= kAnswerDamage;
    if (contact.swing == room_.sweepSwing) contact.damage *= IsBoss(target) ? 1.0f : kSweepDamage;
    if (contact.swing == room_.flowingSwing) contact.damage *= kFlowingDamage.For(third_ && !IsBoss(target));
    if (Owns(kHealthPaysStamina) && me.stamina < me.def.maxStamina * 0.5f) contact.damage *= 1.25f;
    if (Owns(kTipRangeDamage)) { const float distance = Distance(me, target); contact.damage *= distance >= kFar ? 1.35f : distance < kNear ? 0.85f : 1.0f; }
    if (Marked() == contact.target) contact.damage *= kMarkBonus.For(later_);
    if (now <= room_.rushUntil) contact.damage *= 1.2f;
    if (WalksAlone(world)) contact.damage *= BossIn(world) ? kAloneBoss : kAloneDamage;
    if (Baited(target)) contact.damage *= kBaitDamage;
    contact.damage *= 1.0f + (room_.circled ? kNameInCircle : kNameDamage) * (IsBoss(target) ? kNameBoss : 1.0f) * static_cast<float>(room_.names);
    if (now <= room_.grazedUntil) { room_.grazedUntil = 0; room_.grazedSwing = contact.swing; }
    if (contact.swing == room_.grazedSwing) contact.damage *= 1.4f;
    if (Owns(kBrokenFirstHit) && target.phase == Phase::Broken) {
        Foe& foe = FoeAt(target.id);
        if (foe.open || !foe.broken) {                                                  // not seen broken yet: he has been broken since the last step, by himself or by a blast
            foe.open = false;
            foe.broken = true;
            contact.damage *= 2.0f;
            Refill(me, 25.0f);
        }
    }
    const Vec2 toMe = UnitOr(me.position - target.position, contact.direction * -1.0f);
    if (Owns(kBackHitPosture) && DotOf(target.facing, toMe) <= -kCos60) { contact.damage *= kBackDamage.For(third_ && !IsBoss(target)); contact.postureDamage *= 1.8f; }
    if (later_ && contact.damage > whole * kFullBonus) contact.damage = whole * (kFullBonus + (contact.damage / whole - kFullBonus) * kBeyondCounts);
}

// ---- Afterwards -----------------------------------------------------------------------------------------------------------

void BoonEffects::Harm(CombatWorld& world, FighterId target, float damage, float posture, int behaviour, Tick stagger) {
    const HitOutcome outcome = world.Inflict(player_, target, damage, posture, kNames[behaviour], stagger);
    if (outcome == HitOutcome::PostureBroken) FoeAt(target).open = true;
    if (outcome == HitOutcome::Killed) Killed(world, target);
}

// 分月: the first of the two men feels it when the second has been parried. It weighs on his guard and does nothing else: a man who is in the
// middle of a string goes on with it, as he would after the parry itself.
void BoonEffects::SettleSecondMan(CombatWorld& world) {
    for (std::size_t i = 0; i < foes_.size(); ++i) {
        if (!foes_[i].owes) continue;
        foes_[i].owes = false;
        Fighter& man = *world.FindMutable(world.Fighters()[i].id);
        if (!Alive(man) || man.phase == Phase::Broken) continue;
        const Tick immune = man.staggerImmune;
        man.staggerImmune = std::max(immune, 1);
        Harm(world, man.id, 0.0f, kSecondPosture, kParryTwoMen);
        if (man.phase == Phase::Broken) FoeAt(man.id).parried = true; else man.staggerImmune = immune;
    }
}

// An enemy killed by the player or by one of his boons.
void BoonEffects::Killed(CombatWorld& world, FighterId target) {
    const Tick now = world.Now();
    Foe& foe = FoeAt(target);
    if (foe.dead) return;
    foe.dead = true;
    WriteName();
    if (Owns(kKillExplosion)) foe.burnAt = now + Tenths(5);
    const bool marked = room_.mark == target;
    if (marked) room_.mark = kNoFighter;
    Fighter& me = *world.FindMutable(player_);
    if (!Alive(me)) return;
    const bool grace = Owns(kKillGrace) && ++room_.kills == 2;
    const float heal = std::max(0.0f, healOnKill_.On(0.0f)) + (marked ? kMarkHeals.For(later_) : 0.0f) + (grace ? 6.0f : 0.0f);
    me.health = std::max(me.health, std::min(me.def.maxHealth, me.health + heal));
    room_.freeDodgeUntil = now + Tenths(30);
    if (grace) {
        room_.kills = 0;
        me.stamina = me.def.maxStamina;
        room_.graceUntil = now + Tenths(30);
    }
}

// 绣名: somebody has fallen for the first time, whoever has felled him and wherever the banner is.
void BoonEffects::WriteName() { if (Owns(kBannerNames)) room_.names = std::min(room_.names + 1, kMostNames); }

// 饵旗: he strikes at the banner that has been given up, or has done so since it was: that he goes on to the player then does not help him before it is gone. The blow
// that he was at when it went he brings to its end.
bool BoonEffects::Baited(const Fighter& foe) const {
    const std::size_t index = static_cast<std::size_t>(foe.id);
    if (index >= foes_.size() || foes_[index].baitSwing == 0) return false;
    return room_.decoy != 0 || (foe.action.swing == foes_[index].baitSwing && (foe.phase == Phase::Startup || foe.phase == Phase::Active || foe.phase == Phase::Recovery));
}

// The player was the target.
void BoonEffects::Suffered(CombatWorld& world, const Contact& contact) {
    const Tick now = world.Now();
    if (contact.result == HitOutcome::PerfectDodge) room_.counterUntil = room_.perfectUntil = now + Tenths(15);
    if (contact.outcome == HitOutcome::Parried || contact.outcome == HitOutcome::Braced) {
        if (contact.result == HitOutcome::PostureBroken) { FoeAt(contact.attacker).open = true; FoeAt(contact.attacker).parried = contact.outcome == HitOutcome::Parried; }
        if (contact.result == HitOutcome::Killed) Killed(world, contact.attacker);
    }
    if (contact.outcome == HitOutcome::Parried) {
        // A guard that is let go stays up until its window has closed. What the boons have added to the window goes as soon as it has done its work,
        // or whoever parries well anyway would only stand there longer than without them. It ends no sooner than now: a parry late in a wide window is one,
        // and whoever draws him tells it from a block by this very number.
        if (Fighter& self = *world.FindMutable(player_); self.parryTicks > self.def.parryWindow) self.parryTicks = std::max(self.def.parryWindow, self.phaseTick);
        if (Owns(kParryAnswer)) room_.answerUntil = now + kAnswerWithin;
        if (Fighter& self = *world.FindMutable(player_); Owns(kParryStamina) && Alive(self)) {         // another blade of the same tick may have killed him
            if (self.stamina + kParryBreath > self.def.maxStamina && self.health < self.def.maxHealth && room_.breaths < kBreaths) { ++room_.breaths; self.health = std::min(self.def.maxHealth, self.health + kBreathHeals); }
            Refill(self, kParryBreath);
        }
        if (Owns(kParryTurnsArrow) && contact.shot != 0) {                                // a rope is parried as well, but there is nothing on it that could hurt anybody
            const Fighter& archer = *world.Find(contact.attacker);
            const MoveDef* flown = MoveAt(archer.def, contact.moveIndex);
            if (flown && flown->damage > 0.0f) world.TurnShot(contact.shot, player_, IsBoss(archer) ? kTurnedBoss : kTurnedShare);
        }
    }
    if (contact.outcome == HitOutcome::Braced) {
        room_.riposteUntil = now + Tenths(6);
        if (Fighter& self = *world.FindMutable(player_); Owns(kBraceRiposte) && !room_.caughtOne && Alive(self)) {         // once in a room: Gensai's runner comes as often as he likes
            room_.caughtOne = true;
            self.health = std::max(self.health, std::min(self.def.maxHealth, self.health + kRiposteHeals.For(later_)));
        }
        const bool charge = contact.telegraph == Telegraph::Charge;                     // and not another blow, which only 旗下枪列 catches: the cards of these two speak of a charge
        if (Owns(kBraceFire) && charge) {
            HazardDef fire;
            fire.from = fire.to = world.Find(contact.attacker)->position;
            fire.radius = kFireRadius;
            fire.active = kFireTicks;
            fire.every = kFireEvery;
            fire.damage = kFireDamage;
            fire.harms = Harms::Enemies;
            fire.owner = player_;
            fire.cause = kNames[kBraceFire];
            world.AddHazard(fire);
        }
        if (Owns(kBraceShockwave) && charge) {
            const Fighter& centre = *world.Find(contact.attacker), &me = *world.Find(player_);
            for (const Fighter& f : world.Fighters()) if (f.team != me.team && f.id != centre.id && Alive(f) && Distance(centre, f) <= 3.0f) Harm(world, f.id, 15.0f, 30.0f, kBraceShockwave, Tenths(5));
        }
    }
    if (contact.outcome != HitOutcome::Hit || contact.lost <= 0.0f || !EnemyOf(*world.Find(player_), world, contact.attacker)) return;      // his own pot is nobody's wrong
    if (Owns(kMarkSharesDamage) && room_.mark != kNoFighter) Harm(world, room_.mark, contact.lost * kShared.For(later_), 0.0f, kMarkSharesDamage);
    if (Owns(kGrudgeMark)) { room_.mark = contact.attacker; room_.markUntil = now + Tenths(80); }
}

// The player was the attacker.
void BoonEffects::Dealt(CombatWorld& world, const Contact& contact) {
    const Tick now = world.Now();
    if (contact.result == HitOutcome::PostureBroken && (contact.outcome == HitOutcome::Hit || contact.outcome == HitOutcome::Blocked)) FoeAt(contact.target).open = true;      // else it was he who broke
    if (contact.outcome != HitOutcome::Hit) return;
    if (contact.result == HitOutcome::Killed) Killed(world, contact.target);
    if (contact.hazard >= 0 || contact.ranged) return;                                  // no blow of his
    Fighter& target = *world.FindMutable(contact.target);
    const Fighter& me = *world.Find(player_);
    if (Owns(kTipPin) && Alive(target) && Distance(me, target) >= kFar && now >= FoeAt(target.id).pinAgainFrom) {
        FoeAt(target.id).pinUntil = now + Tenths(10);
        FoeAt(target.id).pinAgainFrom = now + Tenths(40);
        if (!IsBoss(target)) target.desiredVelocity = {};
    }
    if (Owns(kLinePierce)) for (const Fighter& f : world.Fighters()) {
        const Vec2 behind = f.position - target.position;
        const float distance = LengthOf(behind);
        if (f.team == me.team || f.id == target.id || !Alive(f) || distance > 2.5f || distance < 1e-5f || DotOf(behind, contact.direction) < kCos20 * distance) continue;
        Harm(world, f.id, contact.damage * 0.75f, contact.postureDamage * 0.75f, kLinePierce);
    }
    if (Owns(kLowHealthBonus) && Alive(target) && Alive(me) && me.health < me.def.maxHealth * 0.35f) Harm(world, target.id, (me.def.maxHealth - me.health) * kEmber.For(third_), 0.0f, kLowHealthBonus);
}

// The first enemy whose blade, shot or pot touches the image pays for it, and the image goes on drawing the others; on the same tick, the one
// with the lowest id. A volley springs nothing: those who fire it stand far away in a row, and whoever gave the sign has touched nobody. A big
// gun does not either, neither its shot nor the fire at its muzzle: what touches the image is powder, and nobody is at the other end of it. Nor
// does anybody who carries his bundle in front of him, until it is broken: he could be worn down behind it by dodging alone. A boss who has just been
// caught is wary of it for a while (kTrapAgain); the image stays, and whoever else touches it is caught.
void BoonEffects::SpringTrap(CombatWorld& world, const Fighter& me) {
    const auto wary = [&](const Fighter& f) { return later_ && IsBoss(f) && world.Now() < FoeAt(f.id).trapAgainFrom; };
    FighterId caught = room_.blaster != kNoFighter && wary(*world.Find(room_.blaster)) ? kNoFighter : room_.blaster;
    for (const Fighter& f : world.Fighters()) {
        const MoveDef* move = MoveAt(f.def, f.moveIndex);
        if (f.team == me.team || !Alive(f) || f.coverHits > 0 || !Harmful(move) || BigGun(move) || wary(f) || !SwingReaches(f, room_.imageAt, me.def.radius)) continue;
        if (caught == kNoFighter || f.id < caught) caught = f.id;
        break;
    }
    const auto shot = [&](const Projectile& p) {
        const Fighter& owner = *world.Find(p.owner);
        if (owner.team == me.team || !Harmful(MoveAt(owner.def, p.moveIndex)) || wary(owner) || DistanceToPath(room_.imageAt, p.from, p.position) > me.def.radius + kProjectileRadius) return;
        if (caught == kNoFighter || p.owner < caught) caught = p.owner;
    };
    for (const Projectile& p : world.Projectiles()) shot(p);
    // Those that have ended on this very step were there as well. Arrows only where things stand about: chapter 1, which has none, stays as it was.
    for (const Projectile& p : world.EndedShots()) if (const MoveDef* move = MoveAt(world.Find(p.owner)->def, p.moveIndex); !world.Props().empty() || (move && move->blockOnly)) shot(p);
    if (caught == kNoFighter) return;
    room_.trapSprung = true;
    for (const Fighter& f : world.Fighters()) if (f.id == caught || ShareABar(f, *world.Find(caught))) FoeAt(f.id).trapAgainFrom = world.Now() + kTrapAgain;      // two bodies, but one boss
    Harm(world, caught, 15.0f, 25.0f, kAfterimageTrap, Tenths(8));
}

// What the player's own movement since the last step did.
void BoonEffects::Walked(Tick now, CombatWorld& world, Fighter& me) {
    if (room_.wasDodging && Owns(kDodgeThroughSlow)) {
        for (const Fighter& f : world.Fighters()) if (f.team != me.team && Alive(f) && DistanceToPath(f.position, room_.position, me.position) <= f.def.radius) FoeAt(f.id).slowUntil = now + Tenths(20);
    }
    if (room_.braceStep > 0.0f) {                                                       // not when he was pushed, nor when a wall held him
        const float walked = std::min(LengthOf(me.position - room_.position), room_.braceStep);
        me.stamina -= walked * 6.0f;
        if (me.stamina <= 0.0f) {
            me.stamina = 0.0f;
            if (walked > 0.0f && me.phase == Phase::Brace) { me.phase = Phase::Idle; me.phaseTick = 0; me.desiredVelocity = {}; }
        }
    }
    float pace = LengthOf(me.desiredVelocity);
    if (room_.wasPushed) pace = std::min(pace, std::min(LengthOf(me.moveInput), 1.0f) * me.def.moveSpeed * me.braceSpeed * me.moveScale);      // he does not pay for the way he is shoved
    // 三十七步: neither a leap nor a push is a step, and in a room that has gone quiet nobody counts, or he would walk up and down there first. Nor does
    // anybody once the room has given what it gives.
    if (Owns(kStepsWard) && room_.walked < kWardsARoom && std::any_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) { return f.team != me.team && Alive(f); }))
        run_.paces = std::min(kPacesFor, run_.paces + std::min(LengthOf(me.position - room_.position), room_.stride));
    const bool afoot = me.phase == Phase::Idle || me.phase == Phase::Guard || me.phase == Phase::Brace;
    room_.stride = afoot ? std::min(LengthOf(me.desiredVelocity), std::min(LengthOf(me.moveInput), 1.0f) * me.def.moveSpeed * me.moveScale) * kFixedDt : 0.0f;
    room_.wasPushed = me.pushTicks > 0;
    room_.braceStep = me.phase == Phase::Brace ? pace * kFixedDt : 0.0f;
    room_.wasDodging = me.phase == Phase::Dodge;
    room_.position = me.position;
    if (LengthOf(me.moveInput) > 1e-5f || me.phase == Phase::Dodge) room_.lastMove = now;
    if (me.phase == Phase::Startup || me.phase == Phase::Active || me.phase == Phase::Recovery || me.phase == Phase::Dodge) room_.lastDeed = now;
    room_.still = Owns(kParryStill) && now - room_.lastDeed >= kStillFor;
}

float BoonEffects::Paces() const { return Owns(kStepsWard) ? run_.paces / kPacesFor : 0.0f; }

// 数药: whether a shot of the enemy came level with him on this step, close by and without touching him, before anything stopped it. One that he
// has dodged counts, and so does a volley: as long as it goes by beside him, and when it has gone through him while he dodged.
bool BoonEffects::BrushedBy(const CombatWorld& world, const Fighter& me, const std::vector<Contact>& contacts) {
    const auto level = [&](const Projectile& p) {
        const Vec2 way = UnitOr(p.velocity, {1.0f, 0.0f});
        return EnemyOf(me, world, p.owner) && DotOf(p.position - p.from, way) > 0.0f && DotOf(p.from - room_.position, way) < 0.0f && DotOf(p.position - me.position, way) >= 0.0f && std::fabs(CrossOf(p.position - me.position, way)) <= kGraze;
    };
    const auto struck = [&](const auto& by) { return std::any_of(contacts.begin(), contacts.end(), [&](const Contact& c) { return c.target == player_ && c.outcome != HitOutcome::Dodged && c.outcome != HitOutcome::PerfectDodge && by(c); }); };
    bool brushed = std::any_of(world.Projectiles().begin(), world.Projectiles().end(), level);
    for (const Projectile& p : world.EndedShots()) brushed = brushed || (level(p) && !struck([&](const Contact& c) { return c.hazard < 0 && c.attacker == p.owner && c.swing == p.swing; }));
    for (const HazardId id : through_) brushed = brushed || (!world.FindHazard(id) && !struck([&](const Contact& c) { return c.hazard == id; }));
    through_.clear();
    for (const Hazard& h : world.Hazards()) {
        if (!h.def.lane || h.age <= h.def.warn || h.def.damage <= 0.0f || h.def.harms == Harms::Enemies || (h.def.owner != kNoFighter && !EnemyOf(me, world, h.def.owner))) continue;
        if (std::any_of(h.hurt.begin(), h.hurt.end(), [&](const Hazard::Touched& touched) { return touched.id == player_; })) continue;
        HazardDef wider = h.def;
        wider.radius += kGraze - me.def.radius;
        if (!Endangers(world, wider, me.position, me.def.radius)) continue;             // behind a cover nothing goes by
        if (Covers(h.def, me.position, me.def.radius)) through_.push_back(h.id); else brushed = true;      // he is in it: whether it gets him is seen at its end
    }
    return brushed;
}

// What stands around him decides how fast he walks and breathes on the next step, and whether he has planted his banner in this room.
void BoonEffects::LookAround(const CombatWorld& world, Fighter& me) {
    const bool free = BannerFree();
    if (Owns(kGapRun)) {
        // From chapter 4 on it is over as long as a boss stands. What makes Higaki open is his run, and he only runs at somebody who is not at his heels: whoever was quicker with this was there
        // before he set off, and won one fight in fifty instead of one in seven (DESIGN.md 4.3). To take it away only near him does not mend that: it is on the way to him that he is too quick.
        const auto threatens = [&](const Fighter& f) {
            if (f.team == me.team || !Alive(f)) return false;
            return (fourth_ && IsBoss(f)) || (f.phase == Phase::Startup && Harmful(MoveAt(f.def, f.moveIndex)) && Distance(me, f) <= kGapSight);
        };
        room_.wayIsClear = std::none_of(world.Fighters().begin(), world.Fighters().end(), threatens);
    }
    if (Owns(kGapRun) || Owns(kBannerNone)) me.moveScale = (Owns(kGapRun) && room_.wayIsClear ? kGapPace : 1.0f) * (free ? kFreePace : 1.0f);
    if (Owns(kCoverBreath)) {
        const auto leans = [&](const Prop& prop) { return prop.def.kind == PropKind::Cover && !EnemyOf(me, world, prop.def.carrier) && LengthOf(prop.position - me.position) <= prop.def.radius + kCoverSide; };
        room_.leans = std::any_of(world.Props().begin(), world.Props().end(), leans);
    }
    if (Owns(kCoverBreath) || Owns(kBannerNone)) me.def.staminaRegenPerSecond = room_.breath * (Owns(kCoverBreath) && room_.leans ? kCoverBreathing : 1.0f) * (free ? kFreeBreathing : 1.0f);
}

bool BoonEffects::BannerFree() const { return Owns(kBannerNone) && !room_.planted; }
bool BoonEffects::Hedges() const { return Owns(kBannerHedge) && room_.circled; }
// 独行 is for whoever does without orders, and not for whoever has one to spare: he must still have all that he can have. A boss is met with fewer.
bool BoonEffects::WalksAlone(const CombatWorld& world) const {
    const Baton* baton = world.Orders();
    return Owns(kOrderAlone) && world.OrdersGiven(player_) == 0 && (!baton || baton->who != player_ || baton->left >= allOrders_ || BossIn(world));
}
// 惜兵: his men are in the room, from the moment they come in until they have gone or fallen. Who fires a volley is not.
bool BoonEffects::Attended(const CombatWorld& world) const {
    const Baton* baton = Owns(kOrderSpare) ? world.Orders() : nullptr;
    return baton && baton->who == player_ && std::any_of(baton->sent.begin(), baton->sent.end(), [](const OrderMan& man) { return man.body != kNoFighter && !man.back; });
}
bool BoonEffects::HearsHisName() const { return Owns(kOrderAnswer) && !room_.answered; }
// 叠盾: a bundle has stood to the end, so he has the order back, once for each. A bundle needs a man: he never has more orders again than there are men to hear them.
void BoonEffects::GiveBack(CombatWorld& world) {
    const Baton* baton = Owns(kOrderShields) && !BossIn(world) ? world.Orders() : nullptr;
    if (!baton || baton->who != player_ || baton->given == room_.gaveBack) return;
    room_.gaveBack = baton->given;
    world.Reinforce(player_, std::min(baton->left + 1, static_cast<int>(baton->men.size())), "");
}

// 背旗: half of what the circle gives goes with him as long as he has the banner on his back, and all of it when he has just pulled it out. One that has been
// cut down lies there, and he has it on his back again when he may plant it again.
void BoonEffects::OnBanner(CombatWorld& world, const Fighter& self, BannerGains& gains) {
    if (self.id != player_) return;
    const bool carried = room_.carriedUntil != 0 && world.Now() <= room_.carriedUntil;
    room_.circled = carried || world.InBanner(player_);                                 // at the beginning of the step: a heavy blow fells the pole first and meets him on the same tick
    if (self.plant.wait == 0) room_.lies = false;
    if (Owns(kBannerCarried) && self.plant.banner == 0 && !room_.lies) {
        const BannerDef& whole = self.def.banner;
        const float share = carried ? 1.0f : kOnHisBack;
        gains = {1.0f + (whole.staminaRegen - 1.0f) * share, 1.0f + (whole.guardShare - 1.0f) * share, 1.0f + (whole.postureShare - 1.0f) * share};
    }
    if (BannerFree()) gains.postureShare *= kFreePosture;                               // 不举旗: that he walks and breathes easier is seen to in LookAround
}

// What becomes of his own banner. That of a field is nobody's own and is told of in other words.
void BoonEffects::BannerTold(CombatWorld& world, const WorldEvent& event) {
    if (event.kind == WorldEventKind::PropHit && room_.decoy != 0 && event.thing == room_.decoy) if (const Fighter* by = world.Find(event.who); by && TakesTheBait(*by, MoveAt(by->def, by->moveIndex))) FoeAt(by->id).baitSwing = by->action.swing;
    if (event.who != player_) return;
    switch (event.kind) {
        case WorldEventKind::BannerPlanted: room_.planted = true; room_.carriedUntil = 0; break;
        case WorldEventKind::BannerPulled: if (Owns(kBannerCarried)) room_.carriedUntil = world.Now() + kCarriedTicks; break;
        case WorldEventKind::BannerLeft:
            if (!Owns(kBannerBait)) break;
            room_.decoy = event.thing;
            for (Foe& foe : foes_) foe.baitSwing = 0;                                   // that was another time
            break;
        case WorldEventKind::BannerBack: room_.decoy = 0; break;
        case WorldEventKind::BannerFallen:                                              // also when it was only the decoy: it is the same cloth
            room_.decoy = 0;
            room_.names = 0;
            room_.lies = true;
            if (Owns(kBannerFire)) { room_.fell = true; room_.fellAt = event.at; }
            break;
        default: break;
    }
}

void BoonEffects::OnWorldEvent(CombatWorld& world, const WorldEvent& event) {
    const Fighter* me = world.Find(player_);
    if (!me) return;
    BannerTold(world, event);
    if (event.kind == WorldEventKind::OrderGiven && event.who == player_ && HearsHisName())
        if (Fighter& self = *world.FindMutable(player_); Alive(self) && self.health <= self.def.maxHealth * kCalledBelow) {       // 应名: an order that heals nobody leaves the next one its chance
            room_.answered = true;
            self.health = std::min(self.def.maxHealth, self.health + (BossIn(world) ? kCalledBoss : kCalledHeals));
        }
    if (event.kind == WorldEventKind::ManGoes && Alive(*me)) if (const Fighter* man = world.Find(event.who); man && man->coverHits > 0) GiveBack(world);        // a broken one has none left
    if (event.kind == WorldEventKind::PotKicked && Owns(kKickedPot)) {                  // it is as wide as whoever kicked it last makes it, however often that was
        const Prop* pot = world.FindProp(event.thing);
        if (Hazard* circle = pot ? world.FindHazardMutable(pot->circle) : nullptr) circle->def.radius = pot->def.blast.radius + (event.who == player_ ? kPotWider : 0.0f);
    }
    if (event.kind == WorldEventKind::HazardStruck && Owns(kAfterimageTrap) && !world.FindHazard(event.thing)) {        // it is over already: a blast
        const Fighter* owner = event.lane || !event.harms ? nullptr : EnemyOf(*me, world, event.who);
        if (owner && Alive(*owner) && !BigGun(MoveAt(owner->def, FindMove(owner->def, event.id))) && LengthOf(event.at - room_.imageAt) <= event.radius + me->def.radius && (room_.blaster == kNoFighter || owner->id < room_.blaster)) room_.blaster = owner->id;
    }
    if (event.kind == WorldEventKind::TeamChanged && event.who != player_) if (Fighter* changed = world.FindMutable(event.who)) {       // nothing that he had against an enemy sticks to a friend
        Foe& foe = FoeAt(event.who);
        foe.slowUntil = foe.pinUntil = 0;
        changed->moveScale = changed->turnScale = 1.0f;
    }
}

void BoonEffects::AfterStep(CombatWorld& world, const std::vector<Contact>& contacts) {
    Fighter* me = world.FindMutable(player_);
    if (!me) return;
    const Tick now = world.Now();
    if (room_.rushWaits) for (const Fighter& f : world.Fighters()) if (f.team != me->team && Alive(f)) { Rush(now, *me); break; }
    if (room_.dodging && me->phase != Phase::Dodge) EndDodge(now);
    for (const Contact& c : contacts) {
        if (c.result == HitOutcome::Miss) continue;                                    // it was not applied
        if (c.target == player_) Suffered(world, c); else if (c.attacker == player_ && EnemyOf(*me, world, c.target)) Dealt(world, c);
    }
    SettleSecondMan(world);
    if (const Baton* baton = world.Orders(); baton && baton->kind == OrderKind::Shield && Alive(*me) && std::none_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) { return f.team != me->team && StillCounts(f); }))
        if (std::any_of(baton->sent.begin(), baton->sent.end(), [&](const OrderMan& man) { const Fighter* body = man.back ? nullptr : world.Find(man.body); return body && body->coverHits > 0; })) GiveBack(world);        // the fight has ended before they went
    if (now >= room_.answerUntil) room_.answerUntil = 0;
    if (now >= room_.grazedUntil) room_.grazedUntil = 0;
    if (Owns(kNearMissDamage) && BrushedBy(world, *me, contacts) && Alive(*me)) room_.grazedUntil = now + Tenths(15);
    if (Owns(kAfterimageTrap) && !room_.trapSprung && now > room_.imageSince && now <= room_.imageUntil) SpringTrap(world, *me);
    room_.blaster = kNoFighter;
    if (now >= room_.imageUntil) room_.imageUntil = 0;

    for (std::size_t i = 0; i < foes_.size(); ++i) {
        const Fighter& corpse = world.Fighters()[i];
        if (foes_[i].burnAt != now || !Fallen(corpse)) continue;
        foes_[i].burnAt = 0;
        for (const Fighter& f : world.Fighters()) if (f.team != me->team && Alive(f) && Distance(corpse, f) <= 2.5f) Harm(world, f.id, 15.0f, 20.0f, kKillExplosion);
    }
    if (room_.fell) {
        room_.fell = false;
        if (Alive(*me)) for (const Fighter& f : world.Fighters()) if (f.team != me->team && Alive(f) && LengthOf(f.position - room_.fellAt) <= kFallenReach) Harm(world, f.id, kFallenDamage, kFallenPosture, kBannerFire);
    }
    Walked(now, world, *me);
    for (const Fighter& f : world.Fighters()) {
        if (f.team == me->team) continue;
        Foe& foe = FoeAt(f.id);
        if (Fallen(f) && !foe.dead) { foe.dead = true; WriteName(); if (Owns(kKillExplosion)) foe.burnAt = now + Tenths(5); }   // a fall, for example
        if (foe.burnAt != 0 && !Fallen(f)) foe.burnAt = kPutOff;                        // he has been called up again before he burnt: he burns when he falls next
        else if (foe.burnAt == kPutOff) foe.burnAt = now + Tenths(5);
        if (f.phase == Phase::Broken && !foe.broken) foe.open = true;                    // whoever has done it
        foe.broken = f.phase == Phase::Broken;
        if (!foe.broken) foe.parried = false;
        const bool slowed = now < foe.slowUntil, pinned = now < foe.pinUntil;           // for the next step
        Fighter& changed = *world.FindMutable(f.id);
        changed.moveScale = (slowed ? 0.6f : 1.0f) * (!pinned ? 1.0f : IsBoss(f) ? 0.7f : 0.0f);
        changed.turnScale = slowed ? 0.6f : 1.0f;
    }
    if (const Fighter* marked = EnemyOf(*me, world, room_.mark); !marked || !Alive(*marked) || now >= room_.markUntil) room_.mark = kNoFighter;
    room_.carriedFor = std::max(room_.carriedUntil - now, 0);
    LookAround(world, *me);
    run_.health = me->health;
}

}  // namespace hata
