#pragma once
// What the picture tour puts behind the screens: a session with the real data and a fight that stands still.
#include "CoreMinimal.h"
#include "HataArena.h"
#include "HataSession.h"
#include "HataUiTourStage.generated.h"

// Loads the shipped data by itself and never touches a save file.
UCLASS(Transient)
class UHataUiTourSession final : public UHataSession
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject*) const override { return false; }      // only the tour makes one
	virtual void Initialize(FSubsystemCollectionBase&) override {}
	virtual void Deinitialize() override {}
	FString Load();                                              // empty when everything was read
	hata::Profile& Edit() { return Saved; }
	hata::RunState& Run() { return Saved.run; }
	const std::vector<hata::LineDef>& Script() const { return Lines; }
};

struct FHataUiTourFoe
{
	const hata::FighterDef* Def = nullptr;
	double Ahead = 4.0, Aside = 0.0;                             // metres from the hero
	const char* Move = nullptr;                                  // what he is winding up
	int32 After = 0;                                             // the tick on which he starts
	float Health = 1.0f, Posture = 0.0f;                         // 0..1
	bool bHeavy = false;                                         // chapter 1 has no Heavy attack yet; this turns one into it
	bool bBroken = false;
	hata::Team Side = hata::Team::Enemy;                         // from chapter 4 on some stand on his
};

UCLASS(Transient, NotPlaceable)
class AHataUiTourArena final : public AHataArena
{
	GENERATED_BODY()

public:
	AHataUiTourArena() { PrimaryActorTick.bCanEverTick = false; }
	virtual void Tick(float) override {}
	// Feet and Yaw: where the hero stands and looks. The fight is stepped Ticks times by the real rules.
	void Stage(UHataUiTourSession& Session, const FVector& Feet, double Yaw, TConstArrayView<FHataUiTourFoe> Foes, int32 Ticks, const hata::BossDef* InBoss);
	hata::CombatWorld* Field() { return Combat.Get(); }
	// These by their own brains, and the others as they were put there, for so many ticks or until Each says that it is enough.
	void Live(TConstArrayView<TPair<hata::FighterId, const hata::EnemyDef*>> Minds, int32 Ticks, TFunctionRef<bool()> Each);
	FString StateOf(hata::FighterId Id) const { const hata::BrainMemory* Memory = Memories.Find(Id); return Memory ? HataUnits::ToText(Memory->mechanicState) : FString(); }
	hata::Fighter* Hero() { return Combat ? Combat->FindMutable(PlayerId) : nullptr; }
	hata::CombatWorld* Fight() { return Combat.Get(); }
	void GiveBaton(UHataUiTourSession& From, int32 Left, const std::vector<std::string>& Men);      // the baton of chapter 5, right after Stage
	void Does(hata::FighterId Id, const TCHAR* What);            // what his brain would say of him, see AHataArena::MechanicOf
	void AllFall();                                              // whoever is still there, and with that the fight is over

private:
	TMap<hata::FighterId, hata::BrainMemory> Memories;
	hata::Rng Dice;
};
