#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HataFlow.h"
#include "HataUnits.h"
#include "HataAutoplay.generated.h"

class UHataSession;

// Plays the real game without a person, through the same keys and sticks: -HataAutoplay=<script>.
// Build/Scripts/package.py starts it and reads its lines, which all begin with HATA_AUTOPLAY. Owner: feat/game.
//   slice                 chapter 1 from a new game to the promotion, with a death and the hidden well
//   boss, death           to the first boss without the rooms before him; through a death and the hub into the next run
//   save                  quits in a fight and after a reward and goes on: three launches, see -HataAutoplayPart
//   chN                   that chapter from the ferry to its boss, with a save that has cleared the ones before; it ends with FAIL and
//                         a plain word while there is no such chapter in the data
//   save_chN              the same as "save" in the rooms of that chapter, and then at the ferry: four launches
//   ferry_chN             beats the boss of that chapter, without the rooms before him and with more health than he has a right to, goes back
//                         to the ferry and chooses a chapter there: the next one, or when all have been told one of the old ones
//                         of the last chapter comes the ending first, all five steps of it, and the title
//   ending                all five steps of the ending, from the fall of the last boss to the title and back to the ferry; -HataSeed odd: he has met nobody at the ferry before
//   game                  the whole game in one sitting: a new save, every chapter, a death, the ferry, the ending and the record beside the save
//   damage                a save that is damaged in five ways: the backup is taken, and without that he begins anew; no file is lost
//   -HataAutoplayFast     fixed 60 Hz steps as fast as the machine can; on a Mac a window holds that back to the rate of the screen,
//                         so add -nullrhi, which gives no pictures
//   -HataAutoplayPart=N   for "save" and "save_chN", which are launched several times, each with the save of the one before
//   -HataSeed=N           the same rooms again
//   -HataAutoplayWants=   part of a room id, or "risk": takes such a door wherever there is one, instead of the easiest
//   -HataAutoplayBell=    "stop" goes for the man who runs to a bell, "let" leaves him alone; without it every other time, by the seed
//   -HataAutoplayFerry=   "stay" holds the ferry until everybody is on board, "leave" goes before them; without it every other time, by the seed
UCLASS()
class HATANASHI_API UHataAutoplay : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	enum class EKeysOrPad : uint8 { Keyboard, Pad };

	void BeginFrame();
	void Think();
	void HandleMilestone(const TCHAR* What, const FString& Detail);
	void AnswerScreen();
	void Write();
	bool bWrites = false;                        // on this page, and not leaves it to itself
	void PlayRoom();
	void Wander();                                               // from one usable thing to the next, once nobody fights
	void FightOn();
	bool DoWhatTheRoomAsks();
	bool StopsTheRunner() const;
	bool StaysToTheEnd() const;
	bool GivesOrder(struct FHataEyes& Eyes);
	bool Banner(struct FHataEyes& Eyes);                         // what he does with his banner on this step; true: the key is down, and nothing else
	void LookAround();
	void Go(const FVector& Where);
	double RayTo(const UWorld& World, const FVector& From, const FVector& Direction, const struct FCollisionQueryParams& Ignoring) const;
	void CheckSaved();
	FString Standing() const;
	void QuitHere(const FString& Where);
	bool ToTheBoss() const { return Kind == TEXT("boss") || (Kind == TEXT("ferry") && !bBossDown); }
	bool DamageTheSave();                                        // HataAutoplaySaves.cpp, like the next one
	void AfterTheDamage(bool bHub);
	void PretendCleared();
	bool PretendFallen();                                        // and the last boss has just fallen. False: he cannot have
	void Take(const hata::ChapterDef& One);                      // the chapter that is played now
	bool TimesAddUp();
	void EndingStep(const FString& Step);
	void AfterTheEnding();                                       // what has to be so when he is at the ferry again
	FString BossName() const { return HataUnits::ToText(Chapter.bossId); }

	// The hands. World directions go through the camera like a player's.
	void Stick(const FVector& WorldDirection);
	void Turn(double Yaw, bool bLetsGo = false);
	void Hold(FName Act, bool bDown);
	void Tap(FName Act);
	void Send(FName Act, bool bDown);
	void LetGo();

	void Picture(const FString& Name, int32 Settle);
	void UseKnownQuality();
	void KeepPicture(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	void CountFrame();
	void Line(const TCHAR* What, const FString& Text) const;
	void Finish(bool bPassed, const FString& Reason);

	UHataFlow* Flow() const;
	UHataSession* Session() const;

	FString Script, Kind;                                        // Kind: without the chapter that it names
	bool bLater = false;                                         // it does name one
	hata::ChapterDef Chapter;                                    // the one that is played: ch1 but for the scripts that are named after another
	FString BossRoom, Well;                                      // Well: its hidden room, empty when it has none
	int32 Part = 1;
	int32 Quality = 2;                                           // as in DefaultGameUserSettings.ini
	bool bFast = false, bDraws = false, bProfile = false, bFilmed = false, bKnownQuality = false, bOver = false, bGivesUp = false;
	EKeysOrPad Device = EKeysOrPad::Keyboard;
	TSet<FName> Down;
	TMap<FName, int32> Release;                                  // tapped keys and the frame on which they come up again
	FVector2D LeftStick = FVector2D::ZeroVector;
	int64 Frame = 0, LastMilestone = 0, LastStep = -1, StageSince = 0, AskSince = 0, LastPress = 0;
	double StepsPerLook = 1.0;                                   // steps of the fight between two decisions, the most in the last moments
	double Clock = 0.0;                                          // seconds of play
	double Played = 0.0;                                         // the same without the title, as long as it belongs to a chapter
	UHataFlow::EAsk LastAsk = UHataFlow::EAsk::None;
	int32 Pushes = 0, WantedChoice = 0;
	FString WantedId;

	// The room at hand.
	hata::Vec2 Centre;
	TArray<FVector> Way;
	FVector WayGoal = FVector::ZeroVector, LastSpot = FVector::ZeroVector;
	FVector Anchor = FVector::ZeroVector;                        // where it stood when it last got anywhere
	int64 AnchoredAt = 0, WalkedAt = 0;
	int32 WayAt = 0, WayTries = 0, StuckFor = 0, FightFrames = 0, IdleFight = 0;
	int64 ShakeUntil = 0;
	float LastEnemyHealth = 0.0f;
	std::vector<float> Reach;
	std::vector<std::pair<hata::Vec2, float>> Posts;
	TSet<FString> Used;
	int32 Talks = 0, Bells = 0, Ferries = 0;                     // Bells: rooms with one that have begun; and Ferries, at which somebody has to stay
	TSharedPtr<struct FHataBannerHand> Mind;                     // what he remembers about his banner in this room
	bool bPacing = false, bFell = false;                         // it has been at the stone and counts its steps; the ground has given way

	TArray<FString> StepsSeen;                                   // of the ending
	int32 RunsBefore = 0;                                        // in the chapters before this one
	std::string Chosen;                                          // at the ferry
	bool bHelped = false;                                        // in the fight before that
	int32 PagesSeen = 0;                                         // chapters to choose from there
	bool bToTitle = false;
	bool bAfterAll = false;                                      // he comes to the ferry for the first time after the ending
	TArray<uint8> Damaged;                                       // what stood in the save file when it was damaged

	// What has happened.
	TSet<FString> Seen;
	TArray<FString> MetGoals;                                      // the rooms with a goal that began, and the men a boss had with him
	TArray<FString> PlainPlaces;                                 // where a plain room stood in for a map
	int32 Deaths = 0, Runs = 0, Rooms = 0, BossTries = 0;
	int32 MostBodies = 0, MostWithBoss = 0;                      // at once, he himself among them: at most 7, and 6 with a boss
	bool bWell = false, bBossDown = false, bPromoted = false, bHubSeen = false, bHubAfterDeath = false, bHubAfterBoss = false, bRunAfterDeath = false;

	struct FWanted { FString Name; int64 Due; };
	TArray<FWanted> Pictures;
	FString Taking;
	TSet<FString> Taken;
	TArray<float> FrameMs;
	FVector Work = FVector::ZeroVector;                          // milliseconds of the game thread, the render thread and the graphics chip, added up
	TMap<FString, FVector> PlaceMs;                              // room or hub: milliseconds, frames, and by how many milliseconds each frame differed from the one before
	int32 LoadFrames = 0;
	int32 PackedFrames = 0;
};
