#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Hata/Run.h"
#include <string>
#include <vector>
#include "HataScreens.generated.h"

class AHataArena;
class UHataSession;
namespace HataUi { class FHataUi; }

struct FHataLine { FString Speaker, Text; bool bBlankPage = false; };          // with it, the empty page of the register lies on screen
struct FHataCard { FString Id, Title, Body, School; int32 Rarity = 0, Price = 0; bool bAffordable = true; };     // a boon on offer
// A door, or a chapter at the ferry. DoorOf and ChapterOf below fill in all of it.
struct FHataDoor
{
	FString RoomId, Name, Reward;
	hata::RoomKind Kind = hata::RoomKind::Combat;
	FString Word;                                 // what stands above the name instead of the kind of room
	FString Risk;                                 // what the door warns of; empty: nothing
	FString Behind;                               // who stands behind it; of a chapter: how it has gone so far
	bool bDone = false;                           // a chapter that has been cleared
	FString Orders;                               // how many of his orders go in there with him; empty: all that he has, or he has none
};
enum class EHataPause : uint8 { Resume, AbandonRun, QuitToTitle, QuitGame };
enum class EHataTitle : uint8 { Continue, NewGame, QuitGame };

// All screens, built in C++ with UMG or Slate. Owner: feat/ui.
// Each Show call replaces the blocking screen before it, takes the input focus, works with keyboard, mouse and gamepad, and
// calls Done exactly once, on a later frame. While Blocking() is true the arena does not step.
UCLASS()
class HATANASHI_API UHataScreens : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UHataScreens();
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void ShowTitle(bool bHasSave, const FString& Problem, TFunction<void(EHataTitle)> Done, const FString& Record = FString());      // Record: what the first clear took, one line
	// The player can skip it. Began hears the index of every line that comes up, so that the picture can follow the speaker.
	void ShowDialogue(const TArray<FHataLine>& Lines, TFunction<void()> Done, TFunction<void(int32)> Began = {});
	void ShowCards(const TArray<FHataCard>& Cards, int32 Coins, bool bMayLeave, TFunction<void(int32)> Done);      // INDEX_NONE = left
	void ShowStart(const TArray<FHataCard>& Cards, bool bMayLeave, TFunction<void(int32)> Done);     // RunDirector::StartOffers, before the first door; INDEX_NONE = not yet
	void ShowDoors(const TArray<FHataDoor>& Doors, TFunction<void(int32)> Done);                     // -1 = stay for now
	void ShowChapters(const TArray<FHataDoor>& Chapters, TFunction<void(int32)> Done);               // at the ferry, made by ChapterOf; -1 = stay for now
	void ShowDeath(const hata::RunSummary& Summary, const FString& KillerName, TFunction<void()> Done);
	void ShowPromotion(const FString& OldRank, const FString& NewRank, const FString& NewDecision, TFunction<void()> Done);
	// After the last picture, over the black that is there already: whose work it was, in a few pages that go by themselves. Any key leads on.
	void ShowCredits(TFunction<void()> Done);
	void ShowPause(TFunction<void(EHataPause)> Done);
	// He writes something himself: the WritingDef with this id from UHataSession::Strokes. Nothing hangs on whether he does or skips it. Returns
	// false, and never calls Done, when there is no such writing: then the story goes on as if he had.
	bool ShowWriting(const std::string& Id, TFunction<void(bool /*skipped*/)> Done);
	bool WritingWants(FVector2D& Out) const;      // while he writes: the way his hand has to go now, x right, y down; {0, 0} between two strokes. For programs that play
	void ShowHud(AHataArena* Arena);              // nullptr hides it; it reads the arena every frame
	void ShowPrompt(const FString& Text, bool bHold = false);        // "press to talk"; empty hides it. bHold: the key has to be kept down, and ShowGoal says how far that is
	// What cannot be read off the arena. Both may be called on every frame, and hold until the next call or the next ShowHud.
	void ShowGoal(const hata::EncounterDef* Goal, const hata::EncounterState& State = {});           // what the room asks for; nullptr, or a State that does not run: nothing any more
	void ShowGuns(const std::vector<hata::GunRow>& Rows);            // hata::GunRows of the boss, for the marks under his bar; empty: none
	// A line that somebody says while the game goes on: nobody waits for a key, and it is gone after so many seconds, or when it is empty.
	// Over: it stands above him instead of low in the picture, as long as he can be seen.
	void ShowSaid(const FString& Speaker, const FString& Text, float Seconds, const AActor* Over = nullptr);
	void Fade(bool bToBlack, float Seconds, TFunction<void()> Done);
	bool Blocking() const { return bBlocking; }
	bool Writing() const;                         // a line of a conversation is being written just now; not while it draws breath at a mark
	float Darkness() const;                       // 0..1, how black the world is just now
	FString Lesson() const;                       // what is being taught just now, "dodge" for example, or nothing

	static FHataDoor DoorOf(const UHataSession& Session, const hata::RoomChoice& Choice);
	static FHataDoor ChapterOf(const UHataSession& Session, const std::string& ChapterId);

protected:
	bool bBlocking = false;

private:
	friend class HataUi::FHataUi;
	// Textures and font faces by asset name. The class defaults point to them, so the cooker packs them without any setting.
	UPROPERTY()
	TMap<FName, TObjectPtr<UObject>> Art;
	TSharedPtr<HataUi::FHataUi> Ui;
};
