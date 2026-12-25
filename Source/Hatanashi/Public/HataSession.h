#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Pipe.h"
#include "Hata/Ai.h"
#include "Hata/Narrative.h"
#include "Hata/RunLog.h"
#include "Hata/Writing.h"
#include "HataSession.generated.h"

// Content, profile, run and save file; it outlives the maps. Owner: feat/game. The UI reads it. All it ever
// writes is which lessons have been learned.
UCLASS(Config = Game)
class HATANASHI_API UHataSession : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FString& ContentError() const { return Error; }        // empty when all data loaded
	const hata::RunContent& Content() const { return RunContent; }
	const hata::Profile& Profile() const { return Saved; }
	const TArray<hata::EnemyDef>& Enemies() const { return EnemyDefs; }
	const TArray<hata::BossDef>& Bosses() const { return BossDefs; }
	const hata::FighterDef& PlayerBase() const { return PlayerDef; }
	const std::vector<hata::KitDef>& Kits() const { return PlayerKits; }
	const std::vector<hata::ChapterStory>& Stories() const { return ChapterStories; }
	const hata::ChapterStory* StoryOf(std::string_view ChapterId) const;       // nullptr for a chapter without a "story" in its lines
	const hata::ChapterDef* FindChapter(std::string_view ChapterId) const;
	const hata::ChapterDef* ChapterOfRoom(std::string_view RoomId) const;
	bool Cleared(std::string_view ChapterId) const;

	// ---- For feat/game only; everything below may change the profile or the save file --------------------------------------

	hata::Profile& Edit() { return Saved; }
	hata::RunDirector& Director();                               // it knows the health of the present rank, and the help this run began with
	void MakeReady(hata::RunDirector& Rules, std::string_view ChapterId) const;      // before Begin: the health of the rank, and HelpingHand if the player wants it
	float RankHealth() const;
	const std::vector<hata::LineDef>& Script() const { return Lines; }
	const hata::RoomDef* CurrentRoom() const;                    // nullptr outside a run
	const hata::EnemyDef* FindEnemy(std::string_view Id) const;  // as he is in the chapter of this run: some of them learn something later on (hata::LaterEnemy)
	const hata::BossDef* FindBoss(std::string_view Id) const;
	const hata::BossDef* BossOf(std::string_view FighterId) const;               // whose body that is: the boss himself or one of BossDef::members; nullptr for everybody else
	const hata::StrokeBook& Strokes() const { return StrokesKnown; }             // Content/Data/story: what he can write himself. Empty as long as there is no such file
	const std::vector<hata::PropDef>& Things() const { return PropDefs; }        // combat/props*.json: a keg and what else a marker may name, by their tag
	FString NameOf(std::string_view FighterId) const;            // what the player calls an enemy; empty when unknown
	hata::FighterDef BuildPlayer() const;                        // the base fighter with the kit of the rank, then the boons
	void TickClock(double Seconds, bool bAnyInput, bool bPlaying);

	// One line for every room goes into run_log.jsonl beside the save file: what took how long, what it cost, who was too strong.
	// It never leaves this machine. bRunLog=False under [/Script/Hatanashi.HataSession] in Game.ini turns it off.
	hata::RunLogger& Log() { return RoomLog; }
	void EndRoomLog(std::string_view How, std::string_view KilledBy = {});       // writes the line of the room that is open, if there is one

	// Notes about the room the player is in, which RunState has no fields for. They are kept as flags of the profile, so they
	// reach the save file, and are dropped when the player leaves the room.
	// Told: everything that was to be said in it has been said. Fled: and somebody has run away from it.
	enum class ENote : uint8 { Entered, WardHeld, Won, IntroDue, HubTalkDue, VictoryDue, PromotionDue, Told, Fled };
	bool Noted(ENote Note) const;
	void SetNote(ENote Note, bool bOn);
	void ForgetRoom();
	// The boons as they apply to a room entered for the second time after a restart: no new ward unless it was still held,
	// and 血誓 is not paid again.
	const hata::RunContent& ContentForReturn();

	bool HasSave() const { return bHasSave; }
	const FString& SaveProblem() const { return Problem; }       // what went wrong with the save file, in Chinese; empty when nothing did
	const FString& WriteProblem() const { return Unwritten; }    // why the last attempt to write failed; empty when it worked
	const FString& SaveFile() const { return SavePath; }
	FString RecordLine() const;                                  // the same for the title, in plain words. Empty until the ending has been told
	FString RecordFile() const;                                  // beside the save file, one line: what the first clear took (hata::RecordText)
	void StartNewGame();                                         // the old save file is kept beside the new one, and so is its record
	void ReloadSave();
	bool WriteSave();                                            // waits until the disk has it
	void SaveSoon();                                             // the same without waiting, for while he plays: a disk may take a tenth of a second
	void FinishSaving();                                         // waits for what is still on its way to the disk; WriteProblem() then says what came of it

protected:
	FString Error;
	hata::RunContent RunContent;
	hata::Profile Saved;
	hata::FighterDef PlayerDef;
	std::vector<hata::KitDef> PlayerKits;
	std::vector<hata::PropDef> PropDefs;
	std::vector<hata::LineDef> Lines;
	std::vector<hata::ChapterStory> ChapterStories;
	hata::StrokeBook StrokesKnown;
	TArray<hata::EnemyDef> EnemyDefs;
	std::vector<hata::LaterEnemy> LaterDefs;
	TArray<hata::BossDef> BossDefs;

private:
	hata::Result LoadContent();
	void TakeResult();

	TUniquePtr<hata::RunDirector> RunRules;
	hata::PlayClock Clock;
	hata::RunLogger RoomLog;
	UPROPERTY(Config)
	bool bRunLog = true;
	hata::RunContent ReturnContent;
	FString SavePath, Problem, Unwritten;
	bool bHasSave = false;
	bool bTouched = false;                                       // the profile may differ from the file

	// What stands on the disk. While something is on its way there it belongs to the thread that writes; here it is touched only after FinishSaving.
	struct FDisk { bool bMainDamaged = false, bBackupDamaged = false; };     // never overwritten: set aside under another name first
	TSharedRef<FDisk> Disk = MakeShared<FDisk>();
	UE::Tasks::FPipe Writing{TEXT("HataSave")};                  // one after the other, in the order in which they were asked for
	UE::Tasks::TTask<bool> LastSave;
};
