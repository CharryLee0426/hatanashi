#pragma once
#include "CoreMinimal.h"
#include <atomic>
#include "HataFlow.h"
#include "HataFlowCheck.generated.h"

namespace HataFlowKeys { void Focus(bool bHas); }                 // the window comes to the front, or another one does

// -HataFlowCheck: goes through what only happens to people, with real key events and in a save slot of its own: the game loses
// the focus, a gamepad is switched off, a key stays down, the disk is full, the game is closed in the middle of a scene. The
// last line in the log is HATA_FLOW_CHECK PASS or FAIL. -nullrhi will do, only the steps about the
// focus of the window are then no proof. With -HataFlowCheckLater as well it begins with what came with chapter 2, with
// -HataFlowCheckThird with chapter 3, with -HataFlowCheckFourth with chapter 4, with -HataFlowCheckFifth with chapter 5; with -HataFlowCheckStage it looks only at what one sees while somebody speaks (and with -HataFlowCheckOnly=<part> it does one part of these, see PlanThird). -HataFlowCheckPictures, without -nullrhi, keeps a picture of every good step in Saved/FlowCheck, and one of every line: then nothing that is said is skipped. Fights are ended by the check itself; it says nothing about them.
UCLASS()
class UHataFlowCheck : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	static bool Wanted();
	static bool FrontCounts();                                   // false while the check runs: another program that comes to the front must not pause it

private:
	struct FStep { FString What; TFunction<bool()> Done; int32 Patience = 60 * 60; };
	void Plan();
	void PlanLater();                                                              // HataFlowCheckLater.cpp: what came with chapter 2
	void PlanThird();                                                              // HataFlowCheckThird.cpp: what came with chapter 3
	void PlanFourth();                                                             // HataFlowCheckFourth.cpp: what came with chapter 4
	void PlanFifth();                                                              // HataFlowCheckFifth.cpp: what came with chapter 5
	void PlanTwins(const std::string& Chapter);
	void PlanStage();                                                              // HataFlowCheckStage.cpp: what one sees while somebody speaks
	void BeginsBefore(int32 Chapter);
	void ToTheBossOf(int32 Chapter);
	void PausesOf(int32 Chapter);
	void BeatenOf(int32 Chapter);
	void TalksOf(int32 Chapter);
	void JudgeLine();
	void GoesToHim();
	static const hata::RoomDef* RoomWith(const hata::ChapterDef& Chapter, TFunctionRef<bool(const hata::RoomDef&)> Good);
	void GoInto(const std::string& Chapter, const std::string& Room, int32 Depth, const std::string& Risk = {}, int32 Group = 0);
	void CloseAndGoOn(const FString& When, bool bKilled = false);                    // bKilled: only what the game itself has written is there afterwards
	std::string LineNow() const;                                                   // what is being said, or nothing
	AHataFighter* PersonHere(const FString& Name) const;                           // seen, and not one of those who fight
	void BeginFrame();
	void Always();
	void Picture(const FString& Name) const;
	void HearOut();                                                                // the next line, now and then
	void Fail(const FString& Why);
	void Finish();

	void Act(TFunction<void()> Do);
	void Look(const FString& What, TFunction<bool()> Good);
	void Until(const FString& What, TFunction<bool()> Good);
	void Tap(const FString& What, FKey Key, TFunction<bool()> Good);              // the key again and again
	static void Tap(FKey Key);                                                     // once, now
	void HoldKey(FKey Key, bool bDown);
	void Settle(const FString& What, TFunction<bool()> Good);                     // through every talk, until the game is in his hands
	void Press(const FString& What, FKey Key, TFunction<bool()> Good);            // the key once
	void Skip(const FString& What, TFunction<bool()> Good);                       // escape held as long as it takes, with its repeats
	void Learn(const TCHAR* Lesson, FKey Key, int32 Frames);                       // waits until it is taught, then does it with the key
	void Idle(int32 Frames);
	int32 Lasting(int32 Frames) const;                                             // frames of sixty in a second, as many as they are at the rate of this run
	int32 Hearing() const { return bPictures ? 60 * 60 * 5 : 60 * 60; }             // the patience of a step that goes through a talk
	double Seconds() const { return static_cast<double>(Frame) / Fps; }

	UHataFlow& Flow() const;
	class UHataSession& Session() const;
	float Darkness() const;
	FString Lesson() const;
	bool Knows(const TCHAR* Lesson) const;
	bool Playing() const;                                                          // the player has the game in his hands

	TArray<FStep> Steps;
	int32 At = 0, Age = 0, Passed = 0, Frame = 0;
	int32 Fps = 60;                                                                // -HataFlowCheckFps=: at a high rate many frames have no step, at a low one several
	bool bOver = false;
	bool bPictures = false;
	std::string Heeded;                                                            // the line that has been there for so many frames
	int32 HeededFor = 0;
	TMap<FString, FString> Said;                                                   // the last detail of every milestone
	TMap<FString, int32> Times;
	FString Noted;
	FRotator StickSeen = FRotator::ZeroRotator;                                    // where he looked when the field stopped
	int32 Counted = 0;
	float Health = 100.0f;                                                         // he is given this much in every frame; 0 = he is left alone
	bool bSlays = false;                                                           // whoever comes in falls at once
	TFunction<void()> AtPhase;                                                     // done once, in the very step in which a phase of the boss passes
	TWeakObjectPtr<const AHataArena> SeenArena;                                    // of the frame before: which arena, and how many steps it had done
	int64 SeenSteps = 0;
	bool bKeyHeld = false;
	bool bDragsHim = false;                                                        // the check itself takes him to another map, whatever is open: then the menu does not have to be gone before the map is
	int32 KeyFrames = 0;                                          // how long he has held it
	int32 Most = 0;                                                                // enemies in a room at the same time
	double Since = 0.0, Swung = 0.0, Went = 0.0;                                   // degrees: where the view looked, and where the stick pushed
	hata::Vec2 Where;
	TArray<FVector> Spots;                                                         // where somebody stood
	TSharedRef<std::atomic<float>> Heard = MakeShared<std::atomic<float>>(-1.0f);     // the volume that the engine really uses
};
