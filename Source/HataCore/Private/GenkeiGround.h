#pragma once
// What the brain of 严景 (BossGenkei.cpp, package W4d) stands on. Owner: W0. DESIGN.md 4.4, ARCHITECTURE.md 14.2. None of it decides anything: when he does what is his brain's business.
//
// What is there already, and where:
//   a stance that gives back        FighterDef::counter with `from`, health, posture, halfAngle; the brain raises CommandKind::Brace and AnnounceCounter shows it. Slower to turn while he
//                                   stands like that: TurnsAt below
//   his spear in a pillar           MoveDef::caughtBy; on WorldEventKind::Caught (who is he) the brain calls GetStuck(def, memory, me, now, "genkei_stuck")
//   three blows with one key        Fighter::reading; CombatWorld::SameKeys for the point of the blade that comes round; WorldEventKind::KeysRead when the third has begun, and the parry
//                                   comes by itself
//   a circle                        the banner of the field: PlantBlack below; CombatWorld::BannersMeet; WorldEventKind::FieldFallen when it has been cut down
//   who lies and who gets up        FighterDef::downTicks, CombatWorld::Lies and Answer (Muster.cpp)
//   orders                          CombatWorld::Orders()->last and lastAt, Beats(mine, his), CombatWorld::PutAway and Reinforce (Orders.cpp)
//   whom he sends round a pillar    ShelterFrom and SendRound below
//   parts already beaten            Worn in Ai.h, before AddBoss
//   what he asks in the last part   `asks_ticks` of his tuning; BossFor has set it to 0 for whoever has never been at the mound of his son, and then he asks nothing
#include "AiShared.h"

namespace hata::ai_detail {

// The first `ticks` of the part that he is in: until then he shows only what is new in it. BrainMemory::phaseSince.
bool Learns(const BrainMemory& memory, Tick now, Tick ticks);
// He turns at so many degrees a second from now on, and at the pace of his def with 0.
void TurnsAt(const BossDef& def, Fighter& me, float degrees);

// ---- His men --------------------------------------------------------------------------------------------------------------------

// Those of `enemyId` on his side who stand in the fight, the nearest to the player first; and those who lie there and can still get up.
std::vector<FighterId> MenWhoStand(const CombatWorld& world, const BossDef& def, FighterId self, Vec2 player);
std::vector<FighterId> MenWhoLie(const CombatWorld& world, const BossDef& def, FighterId self);
// What everybody of them who stands does next: they run, or they stand behind their bundles. ThinkEnemy does it on the tick on which he is free. Returns how many have heard it.
int TellMen(CombatWorld& world, const BossDef& def, FighterId self, OrderKind kind);
// The player has called somebody by his name (WorldEventKind::OrderGiven): his men stop for so many ticks, unless they are running or stand behind their bundles already. A cut that has
// not fallen yet does not fall.
void HearNames(CombatWorld& world, const BossDef& def, FighterId self, Tick ticks);
// What stands between the player and `from`, for a lane its end from which it is fired: the PropDef::id by which FindProp knows it, 0 when nothing does. What somebody carries is not
// counted, for nobody can go round that.
PropId ShelterFrom(const CombatWorld& world, FighterId player, Vec2 from);
// The player has stood behind the same thing once too often: whoever of his men stands goes round it, one on each side of it, and strikes at him there, for so many ticks or until he has
// come out from behind it. An order to run or to shield goes first. Returns how many have heard it.
int SendRound(CombatWorld& world, const BossDef& def, FighterId self, PropId prop, Tick ticks);
// Whoever has lain there for `after` ticks gets up with this share of his health. Returns how many.
int CallMen(CombatWorld& world, const BossDef& def, FighterId self, Tick after, float share);

// ---- The black banner -----------------------------------------------------------------------------------------------------------

struct BlackBanner { float circle = 0.0f, share = 0.0f; };                                 // metres; and the share of their health with which his men get up while it stands
// How large it is this time: `unanswered` times it has been planted since the player last cut it down or met it with his own.
BlackBanner BlackBannerNow(const Tuning& tuning, int unanswered);
// It stands at `at` from now on. It is nobody's to win: it is cut down, or met.
void PlantBlack(CombatWorld& world, const BossDef& def, FighterId self, Vec2 at, const BlackBanner& banner);

// ---- Order against order -------------------------------------------------------------------------------------------------------

// What the player's order has come to since he began his own on tick `since`: Beaten = it was the one that beats his. An order of the player's that was still under way on that tick answers
// him as well; one that was over by then does not.
enum class Duel : std::uint8_t { Unanswered, Answered, Beaten };
Duel OrdersCross(const CombatWorld& world, OrderKind his, Tick since);

// ---- The last part ------------------------------------------------------------------------------------------------------------

// No banners, no orders, no men, on neither side, for the rest of the fight. His men walk off; whoever lies there is dead.
void PutEverythingAway(CombatWorld& world, const BossDef& def, FighterId self);

}  // namespace hata::ai_detail
