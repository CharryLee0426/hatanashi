#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hata/Ai.h"
#include "Hata/Boons.h"
#include "Hata/Encounter.h"
#include "Hata/Run.h"
#include "HataArenaGround.h"
#include "HataUnits.h"
#include "HataArena.generated.h"

class AHataCharacter;
class AHataFighter;
class FHataArenaThings;
class UHataSession;
class UStaticMeshComponent;

// Everything a listener may want to know about one combat event, already in world space.
struct FHataHit
{
	hata::CombatEvent Event;
	hata::Telegraph Telegraph = hata::Telegraph::Normal;
	FVector Where = FVector::ZeroVector;       // between the two fighters at chest height
	FVector Direction = FVector::ForwardVector;
	TWeakObjectPtr<AHataFighter> Attacker, Target;
	bool bPlayerHit = false, bPlayerAttacks = false;
};

// Who stands in a room, who comes later, and what is asked for besides a fight.
struct FHataFight
{
	hata::FightPlan Plan;
	hata::EncounterDef Goal;                    // kind None: nothing but the fight
	std::vector<std::string> Group;             // the enemies of a room with a goal: RunDirector::Spawns
	bool bReturning = false;                    // the room was entered before a restart
	bool bInSight = false;                      // those of the waves stand at the edge until it is their turn: RoomDef::alone
};

DECLARE_MULTICAST_DELEGATE_OneParam(FHataOnHit, const FHataHit&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FHataOnPhase, AHataFighter*, const hata::Fighter&);          // the phase or the move changed
DECLARE_MULTICAST_DELEGATE_TwoParams(FHataOnMechanic, AHataFighter*, const FString&);             // BrainMemory::mechanicState changed
DECLARE_MULTICAST_DELEGATE_TwoParams(FHataOnShot, const hata::Projectile&, bool /*bStopped*/);    // loosed, or stopped by cover
DECLARE_MULTICAST_DELEGATE(FHataOnQuiet);

// Runs one room's fight at a fixed 60 Hz: transforms in, brains, cover sweeps, Step, velocities out. Owner: feat/game.
UCLASS()
class HATANASHI_API AHataArena : public AActor
{
	GENERATED_BODY()

public:
	FHataOnHit OnHit;
	FHataOnPhase OnPhase;
	FHataOnMechanic OnMechanic;
	FHataOnShot OnShot;
	FHataOnQuiet OnQuiet;                       // the last enemy fell, or the room had none. From here on nothing harms the player any more

	const hata::CombatWorld* World() const { return Combat.Get(); }
	const hata::BoonEffects* Boons() const { return Effects.Get(); }
	// Somebody else's drum is in his ears now, by the rules: he strikes more often, and no cut stops his blow. The state of the drummer does not tell: it is over long before the beat is.
	bool HearsDrum(hata::FighterId Id) const { const hata::Fighter* F = Combat ? Combat->Find(Id) : nullptr; return F && Tokens.IsSet() && Tokens->Hears(Id, F->position, Combat->Now()); }
	const hata::Fighter* PlayerState() const { return Combat ? Combat->Find(PlayerId) : nullptr; }
	const hata::BossDef* Boss() const { return BossDef.IsSet() ? &BossDef.GetValue() : nullptr; }
	// Of a boss with several bodies the first one that still stands: its health and posture are those of all of them. nullptr once he has fallen.
	const hata::Fighter* BossStands() const { return Combat && BossDef.IsSet() ? hata::BossBody(*BossDef, *Combat) : nullptr; }
	const TArray<hata::FighterId>& BossBodies() const { return BossIds; }                 // in the order of BossDef::members, the fallen ones too
	hata::FighterId BossAtTheEnd() const;                                                 // the one who fought to the end, standing or beaten: the first body that has not left before. kNoFighter without a boss
	FString BossNamed() const { return Combat && BossDef.IsSet() ? HataUnits::ToText(std::string(hata::BossName(*BossDef, *Combat))) : FString(); }       // over his bar now, see hata::BossName
	const hata::BrainMemory* BossMemory() const;                                          // of the body that BossStands gives; for hata::GunRows
	// What the room asks for, nullptr when it is only a fight, and how far that has come. The points are those that an event of it names.
	const hata::EncounterDef* Goal() const { return bGoal ? &GoalDef : nullptr; }
	const hata::EncounterState& GoalState() const { return Director.State(); }
	const std::vector<hata::PointDef>& GoalPoints() const { return Points; }
	int32 PointOf(hata::FighterId Id) const { return Director.PointOf(Id); }              // the one among them that is his, or -1
	hata::FighterId Veteran() const { return VeteranId; }                                 // the one who knows the hero, or kNoFighter
	int32 StillToCome() const;                                                            // enemies of this fight who are not in the room yet
	// The world events of all steps of this frame, each of them in one frame only: CombatWorld keeps those of the latest step, a frame can have
	// four, and at a high frame rate many frames have none.
	const std::vector<hata::WorldEvent>& FrameEvents() const;
	// How many orders he can still give: in the fight what the world says, after it what the run says, for a room that has been won without one gives one back.
	// INDEX_NONE for whoever has no baton, or has put it away for good. Whom an order has called and why one cannot be given now: World()->Orders() and WhyNot().
	int32 OrdersLeft() const;
	const TArray<FString>& Lacks() const { return Missing; }                              // what the rules ask for and this map has no place for. Every program that plays fails on it
	const TArray<hata::FighterId>& MenOfTheField() const { return FieldMen; }              // of the banner of a boss, in the order of BossDef::men; whether they sit, and for whom they stand: World()
	TArray<AHataFighter*> Onlookers() const;                                              // who stands at the edge and waits for his turn: not in the world yet
	FVector EyeBehindHim() const;                                                         // where the camera is when he has just come in and has not looked round yet
	AHataFighter* BodyOf(hata::FighterId Id) const { const TWeakObjectPtr<AHataFighter>* Found = Bodies.Find(Id); return Found ? Found->Get() : nullptr; }
	const TMap<hata::FighterId, TWeakObjectPtr<AHataFighter>>& AllBodies() const { return Bodies; }

	// ---- For feat/game only -------------------------------------------------------------------------------------------------

	AHataArena();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// Puts the player, the enemies and the things on the markers of this map. Nothing moves until Hold(false).
	void Begin(UHataSession& InSession, AHataCharacter& InPlayer, const FHataFight& Fight);
	void Press(int32 Point, bool bDown) { Director.Press(Point, bDown); }                 // the player keeps the key pressed at this point of the goal
	void Order() { Director.Order(); }                                                    // at the ferry: he says who stays, and later that he goes himself
	void Leave() { Director.Leave(); }
	bool MayPress(int32 Point) const { return Director.Open(Point); }
	AHataFighter* Ready(const std::string& Id) const;                                     // the body of somebody who has not joined the fight yet. Whoever shows it before finds it again in the fight, at its place
	void ClearField();                          // while the picture is black, when nobody fights any more: whoever still stood there has gone, and so have those who fought for him
	bool GoalWell() const { return bGoalWell; }                                           // it is over, and went as well as possible
	void Heal(float Health);                                                              // the player, after a fight that was a risk
	void Hold(bool bOn) { bHeld = bOn; }
	bool Holding() const { return bHeld; }
	void RefreshPlayer();                       // after a boon was taken
	void LastWords(hata::FighterId Id, bool bOn);     // whoever has fallen is still on his knees and can speak
	bool Calm(bool bOn, bool bBossToo = false);         // nobody fights yet, or not any more: his swords are in their sheaths and he stands there at ease, and with the second so does the boss. False when they have no sheaths
	bool IsCalm() const { return bCalm; }
	// For a scene, before the fight or after it: he is seen doing that ("states" of his body), and there, when a place is given. The rules know nothing of it,
	// and with Unstage he is back where he was. Hands: whether he still holds his weapon; bAcross: it lies over his knees.
	void Stage(hata::FighterId Id, const FString& State, const TOptional<FTransform>& There, bool bArmed = false, bool bAcross = false);
	void Unstage(hata::FighterId Id);
	void Acts(const FString& State);                                // the player himself does that, and not what he would do of his own accord. Empty: that again
	bool IsStaged(hata::FighterId Id) const { return States.IsValidIndex(Id) && States[Id].bStaged; }
	// While the field is held and somebody has a word: the player is seen so far from those who speak that one sees them all, and whoever was in the middle of
	// a blow lowers his weapon. Only what is seen moves; StandAsBefore puts everybody back where the rules have had him all the time.
	void StandApart(const TArray<hata::FighterId>& Speak, double Centimetres);
	void StandAsBefore();
	bool AreApart() const { return !Apart.IsEmpty(); }
	void Shows(hata::FighterId Id, const FString& State, TOptional<double> Yaw = {});       // whoever is staged does that now, and turns there. While they stand apart the player too
	FVector RaiseTheirBanner();                                     // the banner of the field stands when all is over, wherever it was last; where that is
	void TakeTheirBanner();                                         // and he takes it along
	void HasHisBanner(bool bOn);                                    // his own stands nowhere any more: it is on his back, or he has laid it down and cannot plant it
	void StepBack(hata::FighterId From, double Centimetres);        // the player, until so much lies between the two
	// For what is told after a boss with several bodies, while the picture is black: whoever fought to the end is put beside the one who left before,
	// and the player in front of her, so near. False when there is no room for the three: then everybody has stayed where he was.
	bool Gather(hata::FighterId Speaks, double Centimetres);
	void PutPlayer(const FVector& Where, double Yaw);               // while the picture is black
	void Retire();                              // the run is over: boons let go of it, the bodies stay
	void SlowDown(float Rate, float Seconds);   // for the last blow of a fight; Seconds count in real time
	bool Quiet() const { return bQuiet; }
	int32 LivingEnemies() const;
	int32 BodiesNow() const { return Combat ? Standing() + Waiters.Num() : 0; }       // everybody who stands, waits or may get up again, he himself too
	FVector FeetOf(hata::FighterId Id) const;   // after the latest step, not interpolated
	FString MechanicOf(hata::FighterId Id) const;
	int64 StepsDone() const { return Steps; }
	FHataGround& Ground() { return Floor; }
	void FacePlayer(const FVector& Direction);  // while the fight is held
	void LookAtGround();                        // again, after somebody has taken a place in it

	TMulticastDelegate<void(std::string_view /*killer, a fighter id, or empty when nobody else was to blame*/)> OnPlayerDied;
	TMulticastDelegate<void(const hata::EncounterEvent&)> OnGoal;                         // everything the EncounterDirector says, right after the step
	TMulticastDelegate<void(int32 /*the phase that has ended, 0 for the first*/)> OnBossPhase;
	TMulticastDelegate<void(bool /*whether a horn calls them*/)> OnWave;                   // more of them are on their way

protected:
	TUniquePtr<hata::CombatWorld> Combat;
	TUniquePtr<hata::BoonEffects> Effects;
	TOptional<hata::BossDef> BossDef;
	TArray<hata::FighterId> BossIds;
	TMap<hata::FighterId, TWeakObjectPtr<AHataFighter>> Bodies;
	hata::FighterId PlayerId = hata::kNoFighter;

private:
	friend class UHataFlowCheck;                 // looks at those who wait and at those who sit
	friend class AHataUiTourArena;               // has a real drummer beat for its pictures
	// What the engine keeps about a fighter beside the core's own state. The array index is the fighter's id.
	struct FBody
	{
		TWeakObjectPtr<AHataFighter> Actor;
		const hata::EnemyDef* Enemy = nullptr;              // neither set: the player
		bool bBoss = false;
		hata::BrainMemory Memory;
		FString Mechanic;
		FHataGround::FFooting Footing;                      // after the latest step
		FHataGround::FFooting Free, Anchor;                 // where it could last walk on from; where it has been since
		int32 Tried = 0;                                    // steps in which it wanted to move without getting away from Anchor
		FVector FeetBefore = FVector::ZeroVector;
		double Lift = 0.0, LiftBefore = 0.0;                // how far the body is still drawn above or below its feet after a step
		TArray<FVector> Detour;                             // around what an enemy has run into
		int32 DetourAt = 0, HeldUp = 0;
		double Yaw = 0.0, YawBefore = 0.0;
		hata::Phase Phase = hata::Phase::Idle;
		int32 Move = -1, Swing = 0;
		bool bLastWords = false;
		bool bSat = false;                                  // the goal has made him sit down for good: nobody asks him any more
		bool bGoesBack = false;                             // he has come too far from the mound and is on his way back, see KeepsToTheMound
		FString Shows;                                      // a state that the goal gives him in place of that of his brain ...
		int32 ShowsFor = 0;                                 // ... for so many more steps, but not once he does something
		hata::FighterId Target = hata::kNoFighter;          // whom he went for last, see GoesFor
		bool bStaged = false;                               // see Stage
		FString Acts;
		TOptional<FTransform> Placed;
		FVector Post = FVector::ZeroVector;                 // where he came in: whoever fights for the player goes back there when nobody is left for him
		int32 WalkedOff = 0;                                // whom an order had called: steps since it was over for him, see SeeOrderedOff
	};

	void StepOnce();
	void DrawStaged(hata::FighterId Id);
	void ThinkAll();
	void SweepShots();
	void Report(const std::vector<hata::Projectile>& Before);
	void MoveAll();
	void KeepApart();
	void ReportPhases();
	bool PlayerDied();
	void AskGoal();
	void NextWave();
	void LetIn();
	void Rises(hata::FighterId Id);                      // one of the mound has come, or stands up again: he shows it
	void Prepare(std::string_view Id, int32 Count);
	// HataArenaOrders.cpp: those whom an order calls.
	void PrepareOrdered();
	FHataGround::FFooting ComesFrom(const FVector& Wanted, double Radius) const;
	void BringOrdered(const hata::WorldEvent& Event);
	void SeeOrderedOff();
	bool HasGone(hata::FighterId Id) const;                 // his body has been taken away; the rules still know his number
	void PrepareWaves(const std::vector<std::string>& Group);
	int32 Standing() const;                                 // bodies that can still move, his own too
	bool Decided() const;
	hata::FighterId GoesFor(hata::FighterId Id);
	void SeatTheMen();                                      // of a boss who has a banner and men sitting round it
	void SweepPots();
	void StandBeforeWalls(hata::WorldEvent& Planted);  // the banner that he has just driven in: on this side of whatever stands between him and the pole
	void Spare();                                           // the player, from everything that is still under way when the fight is over
	void PutUpThings();
	void PassThings();                                      // what flies does, see Overhead
	void Summon();
	// Where somebody comes in who was not there at the beginning: far from the player, or from the point that is his, and where nobody stands.
	FVector WayIn(bool bFarthest, const hata::PointDef* His = nullptr) const;
	// ForPoint: whom the goal has sent for one of its points, EncounterEvent::Comes.
	// Side: whoever fights for the player stands on that point at once and looks where it looks.
	void AddEnemy(std::string_view Id, const FVector& Feet, float Health = 1.0f, float Posture = 1.0f, int32 ForPoint = INDEX_NONE, hata::Team Side = hata::Team::Enemy);
	// HataArenaStage.cpp: who stands where without a fight's having brought him there.
	void Await(std::string_view Id);                        // he stands at the edge until his wave is called
	bool StepsForward(const std::string& Id);               // one of those: the fight begins for him where he stands. False when no such man waits
	void HoldAway();                                        // whoever is caught by a fork hangs at the end of its shaft
	void SettleDown(hata::FighterId Id, int32 Point);       // he has found his stake
	void TickSitting(float Seconds);
	void Carries(hata::FighterId Id, int32 Point);          // the thing at his belt that belongs on his stake
	hata::Command KeepsToTheMound(hata::FighterId Id, const hata::Command& Wish);       // the men of the mound do not leave their stakes: what he does instead once he has been driven too far
	const hata::PointDef* MiddleOfTheMound() const;         // the point "stand" of such a room, nullptr in any other
	void SetDown(int32 Id, const FHataGround::FFooting& At, double Yaw);
	bool CanStand(const FHataGround::FFooting& From, const FVector& To, double Radius, FHataGround::FFooting& Out) const;
	FVector Seeks(int32 Id) const;                          // where somebody wants to go: to the player, or where the goal leads him
	AHataFighter* BodyFor(const std::string& DefId, const FText& Name, float RadiusMetres, const FVector& Feet, double Yaw);
	AHataFighter* MakeBody(const FString& Id, const FText& Name, float RadiusMetres, const FVector& Middle, double Yaw);
	void Shift(FBody& Body, const FVector& Delta, double Radius) const;
	void FreeWhoIsCaught(FBody& Body, double Radius) const;
	FVector AroundCorners(int32 Id, const FVector& Wanted);  // the direction an enemy should walk in to get where he wants to go
	void WasHeldUp(int32 Id, const FVector& From, const FVector& Wanted);
	// Distance in centimetres to the first solid thing along a line, bodies left out; negative when the way is free.
	double DistanceToCover(const FVector& From, const FVector& Direction, double Length, double Radius, const FCollisionQueryParams& Passing) const;
	FVector OnGround(const FVector& Where) const;

	TArray<FBody> States;
	FHataGround Floor;
	struct FPost { FVector Centre; double Radius; };
	TArray<FPost> Posts;
	TArray<FVector> SpawnPoints;
	FCollisionQueryParams Ignoring;                         // every fighter of this arena
	FCollisionQueryParams Overhead;                         // these, and all that has a Cover marker: for what flies
	TSharedPtr<FHataArenaThings> Things;
	std::vector<hata::PointDef> Points;
	std::vector<hata::WorldEvent> Told;                     // see FrameEvents
	hata::EncounterDef GoalDef;
	hata::EncounterDirector Director;
	bool bGoal = false, bGoalWell = false;
	hata::FightPlan Plan;
	size_t NextOfPlan = 0;                                  // the wave that comes next
	hata::Tick HornFor = -1;                                // steps until it is there; -1 = it has not been called yet
	std::vector<std::string> Waiting;                       // have been called, and come in as soon as there is room for them
	struct FComing { int32 Point; std::string Id; hata::Team Side; };
	TArray<FComing> Coming;                                 // the same for those who belong to a point of the goal
	TArray<hata::FighterId> FieldMen;
	TArray<hata::FighterId> Apart;                          // see StandApart
	TArray<FString> Missing;
	TSet<FString> Worn;                                     // looks that somebody has here already
	TArray<TPair<FString, TWeakObjectPtr<AHataFighter>>> Reserve;       // bodies for those who come later, made while the picture is black
	struct FOnlooker { FString Kind; TWeakObjectPtr<AHataFighter> Body; FVector Feet; double Yaw; hata::Fighter Looks; };
	TArray<FOnlooker> Waiters;
	// Somebody who sits down before his stake: where it stands, where he kneels before it, and for how many ticks he has been at it.
	struct FSitting { hata::FighterId Id; FVector Stake, Place; float Ticks = 0.0f; bool bHung = false; };
	TArray<FSitting> Sitting;
	TMap<hata::FighterId, TWeakObjectPtr<UStaticMeshComponent>> Belongings;
	hata::FighterId VeteranId = hata::kNoFighter;
	int32 PhaseTold = 0;
	TOptional<hata::AttackTokens> Tokens;
	hata::Rng Random;
	TWeakObjectPtr<UHataSession> Session;
	TWeakObjectPtr<AHataCharacter> Player;
	TArray<hata::ProjectileId> Stopping;                    // shots that end in cover on this step
	double Pending = 0.0;                                   // time that has passed but was not stepped yet
	double SlowLeft = 0.0;
	float SlowRate = 1.0f;
	int64 Steps = 0;
	bool bHeld = true, bQuiet = false, bPlayerDead = false;
	bool bMayPlant = false;                                 // what his rank and the chapter give him, see HasHisBanner
	bool bCalm = false;                                     // his sword is in its sheath, see Calm
};
