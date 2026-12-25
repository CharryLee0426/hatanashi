#pragma once
#include "CoreMinimal.h"
#include "HataArena.h"
#include "HataFxTour.generated.h"

class ACameraActor;
class AHataFxDirector;

// An arena that the tour moves by hand: the rules are the real ones, only the decisions come from a script.
UCLASS(NotPlaceable, Transient)
class AHataFxTourArena : public AHataArena
{
	GENERATED_BODY()

public:
	void Clear();
	hata::FighterId Add(const hata::FighterDef& Def, hata::Team Team, hata::Vec2 At, hata::Vec2 Facing, bool bPlayer);
	void Own(const TArray<std::string>& BoonIds);          // before EnterRoom, that is before the first step
	void Lead(const hata::BossDef& Def, int32 Phase, hata::Vec2 At);    // a boss with all his bodies, as the arena has one
	void State(hata::FighterId Id, const TCHAR* Name);     // what a brain would report
	void Step();
	hata::CombatWorld& Rules() { return *Combat; }
	hata::FighterId Me() const { return PlayerId; }
	float CoverX = 1.0e6f;                                  // metres: shots stop here
	hata::BrainMemory Memory;                               // of that boss; the director reads it as if it were his

	// Things and dangerous ground. The rules of W1 move them: pots fly, ground grows older and strikes, a volley wears cover down. As long as
	// CombatWorld::Step does not, the tour does it by hand, in the same order and on the same ticks, so that the pictures stay the same.
	hata::PropId Throw(hata::FighterId Who, hata::Vec2 At, const hata::PropDef& Pot);
	void Wear(hata::PropId Id, int32 Hits, float Posture = 0.0f);      // by hand only: what a blow or a volley does to it
	void Kick(hata::PropId Id, hata::Vec2 Way);
	void Light(hata::PropId Id);                            // a keg
	bool MovesThings() const { return bMoves; }             // the world does it all itself

private:
	AHataFighter* Embody(const hata::Fighter& F);
	struct FSeen { hata::Phase Phase = hata::Phase::Idle; int32 Move = -1, Swing = 0; };
	TMap<hata::FighterId, FSeen> Seen;
	TMap<hata::FighterId, FString> States;
	TSet<hata::ProjectileId> Flying;
	hata::RunContent Content;
	hata::RunState Run;
	bool bEntered = false, bMoves = false;
	std::vector<hata::Prop>& Things() { return const_cast<std::vector<hata::Prop>&>(Combat->Props()); }
	std::vector<hata::Hazard>& Grounds() { return const_cast<std::vector<hata::Hazard>&>(Combat->Hazards()); }
	void MoveThings();
	TMap<hata::PropId, hata::Tick> Lands;
};

namespace HataFxTour
{
	void FixedStep(bool bOn);                                // one frame is one tick from now on, or as long as it takes
}

// -HataFxTour: shows every effect once in a scripted fight, saves pictures to Saved/HataFxTour, measures the worst case and
// quits. -HataFxTour=<text> runs only the scenes whose name contains the text, or one of several with + between them; -HataFxTourEvery=<ticks> takes a
// picture that often instead of at the moments that a scene names. Development builds only.
UCLASS(NotPlaceable, Transient)
class AHataFxTour : public AActor
{
	GENERATED_BODY()

public:
	AHataFxTour();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FScene
	{
		FString Name;
		TFunction<void()> Set;
		TMap<int32, TFunction<void()>> At;                  // by tick
		TFunction<void()> Each;                             // on every tick, also on those before it
		TArray<int32> Pictures;
		int32 Length = 60, Settle = 50;                      // Settle: ticks before it, for old particles to go
		bool bNight = false, bLive = false;                  // live: in real time, with the sound recorded
	};
	void Plan();
	void PlanGround();                                       // guns, lanes, pots, bamboo, fire
	void PlanTown();                                         // chapter 3, in HataFxTourTown.cpp
	void PlanRed();                                          // chapter 4, in HataFxTourRed.cpp
	void Presses(FScene& One, int32 First, int32 Ticks);     // the key of the banner
	void Field(hata::FieldOwner Owner, float Circle, bool bLord);
	bool MeasureAlone(float DeltaSeconds);                   // -HataFxTour=alone; false once all of them have been measured
	void Twins(int32 Phase, float X);
	void Again(hata::Vec2 HisPlace, float Taken, hata::FighterId Who);
	void GuardFrom(FScene& One, int32 First, int32 Ticks);
	void Tell(hata::EncounterEvent::Kind What, int32 Count, hata::Vec2 At);
	int32 Startup(const char* Who, const char* Move) const;
	hata::HazardId AimLane(int32 Number, int32 Row);
	void Load();
	void Dress(AHataFighter* Body, const FString& Weapon, hata::Rank Rank = hata::Rank::Samurai);
	void Light(bool bNight);
	void Look(const FVector& From, const FVector& At, float Fov = 80.0f);
	void Behind(float Back = 430.0f, float Up = 190.0f, float Side = 60.0f);   // about where the game's camera stands
	void AsPlayer(float X = 0.0f);                           // exactly where it stands, behind a player so many metres from the middle who looks along X
	void AsLocked(hata::FighterId Foe);                      // where it stands while he looks at this one; the cloth of a banner turns and opens for it as in a fight
	void Arm();
	void Measure();
	void CountLost(const FString& Where);                    // reports particles that a full sheet has cut short
	void Finish(const FString& Problem);
	hata::FighterDef Kit(hata::Rank Rank, bool bBanner = false) const;
	const hata::FighterDef& Enemy(const char* Id) const;
	void Attack(hata::FighterId Who, const char* Move);
	void Stand(hata::Rank Rank, const TCHAR* Weapon);        // the player, in the middle
	hata::FighterId Against(const hata::FighterDef& Def, float X, float Y, const TCHAR* Weapon = TEXT("SM_AshigaruSpear_A"));
	hata::PropId Put(const hata::PropDef& Def, const TCHAR* Mesh, float Scale = 1.0f, float Yaw = 0.0f);       // a thing with something to look at in its place
	void Lay(class UMaterialInterface* Look, double Up);
	void Whiten();                                           // a floor of burnt lime, as bright as that of the range and of Gensai's platform

	UPROPERTY(Transient) TObjectPtr<AHataFxTourArena> Arena;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> Eye;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Props;
	TMap<hata::PropId, TWeakObjectPtr<AActor>> Shown;       // of Props, those that stand for a thing of the world
	UPROPERTY(Transient) TMap<TObjectPtr<AHataFighter>, TObjectPtr<UStaticMeshComponent>> Weapons;

	AHataFxDirector* Fx = nullptr;
	hata::FighterDef Base;
	std::vector<hata::KitDef> Kits;
	TArray<hata::FighterDef> Foes;
	TArray<hata::BossDef> Bosses;
	TArray<FScene> Scenes;
	FString Filter, Folder;
	int32 Scene = -1, Tick60 = 0, Wait = 0, Shots = 0;
	int32 LostBefore[16] = {};
	bool bHere = false;                                      // -HataFxTourHere: the map keeps its own light and floor
	float Owed = 0.0f;                                      // ticks of the rules that a live scene still has to run
	hata::FighterId A = hata::kNoFighter, B = hata::kNoFighter;     // the first two fighters after the player
	hata::PropId Thing = 0;
	hata::HazardId Danger = 0;

	// The worst case: blocks of frames with and without the feedback, in turns, so that other programs disturb both alike.
	int32 MeasuredFrame = -1, AloneBlock = 0;
	bool bRecording = false, bGuns = false;                 // the second of the two measurements is running
	TArray<float> Costs[4][5];                              // the variants in HataFxTour.cpp; game thread, render thread, GPU, own tick, and for one effect alone the whole frame
	TArray<FVector2f> Worst;                                // the slowest own frame of each round: milliseconds and the tick
};
