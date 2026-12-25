#pragma once
// What boons do during a fight. Owner: combat branch, from chapter 2 on package W5.
// Plain stat changes are part of the fighter before the fight starts (RunDirector::ApplyBoons). The behaviours, and the four
// stats a FighterDef has no field for (HealOnKill, PerfectDodgeDamage, ParryPosture, BraceDamage), work through hooks here.
#include "Hata/Run.h"

namespace hata {

// The only list of behaviour ids that do something. Content that uses any other id must be rejected when it is loaded.
HATACORE_API const std::vector<std::string>& ImplementedBehaviours();

// One object serves a whole run. For each room: add the player and the enemies to the world, then call EnterRoom once. Enemies may
// join later. The content, the run and this object must outlive the world, or the world must be given SetHooks(nullptr).
// Harm done by a behaviour is reported in CombatWorld::Events() with the behaviour id in place of a move id. The fire of brace_fire is a
// circle in CombatWorld::Hazards() with that id as its cause; it harms enemies only, so it is no warning to the player.
class HATACORE_API BoonEffects final : public CombatHooks {
public:
    BoonEffects(const RunContent& content, RunState& run) : content_(content), run_(run) {}

    // Reads the boons the run owns, takes the player's health from it and starts what belongs to a room. From then on
    // RunState::health follows the player after every step.
    void EnterRoom(CombatWorld& world, FighterId player);

    // For the screen: where the afterimage stands (nullptr without one), who is marked, whether the ward still holds, and whether a shot
    // has just gone by, so that the next hit is stronger.
    const Vec2* Afterimage() const { return room_.imageUntil > 0 ? &room_.imageAt : nullptr; }
    FighterId Marked() const { return room_.mark; }
    bool Warded() const { return room_.ward; }
    bool Grazed() const { return room_.grazedUntil > 0; }
    // The same for the parry: the cut after one is still the stronger, he has been still for long enough that the next window is a wide one, and
    // he has walked far enough that the next hit does nothing; Paces() is how much of that way lies behind him, from 0 to 1. The way goes on
    // in the next room (RunState::paces). It stays at 0 when he has been spared twice in this one.
    bool Answers() const { return room_.answerUntil > 0; }
    bool Still() const { return room_.still; }
    bool PacedOut() const { return Paces() >= 1.0f; }
    float Paces() const;
    // And for the banner: how many names are on it, each of them a little more damage; for how many ticks more what he has pulled out helps him as much as if he
    // stood in its circle, before only half of that is left; whether he walks and breathes the easier because he has not planted it in this room; and whether
    // this enemy has struck at the banner that he has given up, and suffers more for it as long as that stands there.
    int Names() const { return room_.names; }
    Tick CarriedFor() const { return room_.carriedFor; }
    bool BannerFree() const;
    bool Baited(const Fighter& foe) const;
    // Whether his spear meets blows that are no charges just now: he is in a circle that helps him, or has it with him. Then it should be turned to them as well: DefenceAim(..., bracing && !Hedges()).
    bool Hedges() const;
    // And for the baton: whether 独行 helps him, because he still has every order that he can have and has given none in this room (where a boss is, only the second counts);
    // whether he is hurt less because his men are there; and whether the next order that he gives when he is badly hurt still heals him.
    bool WalksAlone(const CombatWorld& world) const;
    bool Attended(const CombatWorld& world) const;
    bool HearsHisName() const;

    void OnGuard(CombatWorld& world, const Fighter& self, Tick& window) override;
    void OnBanner(CombatWorld& world, const Fighter& self, BannerGains& gains) override;
    void OnStart(CombatWorld& world, const Fighter& self, Action& action) override;
    void OnContact(CombatWorld& world, Contact& contact) override;
    void AfterStep(CombatWorld& world, const std::vector<Contact>& contacts) override;
    void OnWorldEvent(CombatWorld& world, const WorldEvent& event) override;

private:
    // A tick called "...Until" is the last one on which something holds; 0 means it does not.
    // dead: he has been counted as a kill, or lost otherwise. Whoever gets up again and falls once more is not counted again.
    // baitSwing: the swing with which he went for the banner that had been given up, 0 = he has not; hedgeAgainFrom: of a boss, see kHedgeAgain.
    // parried: his guard was broken by a parry; owes: he was the first of the two men of parry_two_men and has not felt it yet.
    struct Foe { Tick slowUntil = 0, pinUntil = 0, pinAgainFrom = 0, trapAgainFrom = 0, burnAt = 0, hedgeAgainFrom = 0; int baitSwing = 0; bool dead = false, open = false, broken = false, parried = false, owes = false; };
    struct Room {
        bool ward = false, dodging = false, untouchable = false, trapSprung = false, secondDodge = false, mayDodgeTwice = false, wasDodging = false;
        bool rushWaits = false, wasPushed = false;
        bool wayIsClear = false, leans = false;   // on the last step: nobody near him was about to strike; he stood at a cover
        bool caughtOne = false;                   // a charge, on the braced spear
        bool still = false, calm = false, stake = false;        // see Still; calm: the guard that is up went up out of such a stillness; stake: his first break in this room is still to come
        int kills = 0, breaths = 0, walked = 0, counterSwing = 0, flowingSwing = 0, refundedSwing = 0, grazedSwing = 0, answerSwing = 0, sweepSwing = 0;
        FighterId mark = kNoFighter, blaster = kNoFighter, firstMan = kNoFighter;       // blaster: whose pot has gone off on the image on this step; firstMan: whom he has parried last, until secondUntil
        Tick markUntil = 0, counterUntil = 0, perfectUntil = 0, freeDodgeUntil = 0, graceUntil = 0, rushUntil = 0, riposteUntil = 0, safeUntil = 0, grazedUntil = 0, answerUntil = 0, secondUntil = 0;
        Tick lastDeed = 0;                        // the last tick of a blow or a dodge of his, or of a window that was a wide one
        Tick dodgeEnded = 0, lastMove = 0, imageSince = 0, imageUntil = 0;
        Vec2 imageAt, position;
        float braceStep = 0.0f;                   // metres the player was about to walk while bracing
        float breath = 0.0f;                      // the stamina he regains in a second away from every cover
        float stride = 0.0f;                      // metres that he was about to walk on his own feet
        bool planted = false, circled = false, fell = false, lies = false;     // his banner has stood in this room; this step began with him in a circle that helps him; the banner has fallen on it, at fellAt; and still lies there
        Vec2 fellAt;
        PropId decoy = 0;                         // his banner while it stands there given up, for banner_bait
        int names = 0;
        Tick carriedUntil = 0, carriedFor = 0;
        bool answered = false;                    // 应名 has healed him in this room
        int gaveBack = 0;                         // 叠盾: the how manieth order of this room it was that he has had back, the last time
    };
    struct Bonus { float add = 0.0f, mul = 1.0f; float On(float value) const { return (value + add) * mul; } };

    bool Owns(int behaviour) const { return (owned_ >> behaviour & 1u) != 0; }        // one bit for each behaviour, so there can be 64 of them
    Foe& FoeAt(FighterId id);
    void StartOwn(const CombatWorld& world, Fighter& me, Action& action);
    void Muster(OrdersDef& orders, bool boss) const;
    void GiveBack(CombatWorld& world);
    void EndDodge(Tick now);
    void Rush(Tick now, Fighter& me);
    void Parry(const CombatWorld& world, const Fighter& me, Contact& contact);
    void Defend(const CombatWorld& world, Fighter& me, Contact& contact);
    void MeetHedge(const CombatWorld& world, const Fighter& me, Contact& contact);
    void SaveFromBreak(const CombatWorld& world, Fighter& me, Contact& contact);
    void Strike(const CombatWorld& world, Fighter& me, const Fighter& target, Contact& contact);
    void Suffered(CombatWorld& world, const Contact& contact);
    void Dealt(CombatWorld& world, const Contact& contact);
    void Harm(CombatWorld& world, FighterId target, float damage, float posture, int behaviour, Tick stagger = 0);
    void SettleSecondMan(CombatWorld& world);
    bool BrokenByParry(const CombatWorld& world, const Fighter& foe) const;
    bool SweepsAt(const CombatWorld& world, const Fighter& me, const Action& action) const;
    void Killed(CombatWorld& world, FighterId target);
    void WriteName();
    void BannerTold(CombatWorld& world, const WorldEvent& event);
    void SpringTrap(CombatWorld& world, const Fighter& me);
    void Walked(Tick now, CombatWorld& world, Fighter& me);
    bool BrushedBy(const CombatWorld& world, const Fighter& me, const std::vector<Contact>& contacts);
    void LookAround(const CombatWorld& world, Fighter& me);

    const RunContent& content_;
    RunState& run_;
    FighterId player_ = kNoFighter;
    std::uint64_t owned_ = 0;
    int allOrders_ = 0;                           // as many as he can have in this chapter
    bool fourth_ = false;                         // the run is in chapter 4 or a later one: 走空 is no help where a boss is
    bool third_ = false;                          // the run is in chapter 3 or a later one: four of them have other numbers
    bool later_ = false;                          // the run is in a later chapter than the first: what boons multiply a blow by has a limit, and three of them have other numbers
    Bonus healOnKill_, perfectDodgeDamage_, parryPosture_, braceDamage_;
    Room room_;
    std::vector<Foe> foes_;                       // by fighter id
    std::vector<HazardId> through_;               // the volleys that went through him on the last step without touching him, for near_miss_damage
};

}  // namespace hata
