#include "HataSession.h"
#include "Hata/Boons.h"
#include "HataData.h"
#include "HataUiSettings.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	constexpr const char* NoteFlags[] = {"flag_room_entered", "flag_room_ward_held", "flag_room_won", "flag_run_intro_due", "flag_hub_talk_due", "flag_victory_due", "flag_promotion_due", "flag_room_told", "flag_room_fled"};
	const TCHAR* const WriteFailed = TEXT("存档写入失败，请检查磁盘空间和文件夹权限。");

	// Raw bytes in both directions: a save carries a checksum of its bytes, so no text conversion may touch it.
	bool ReadSaveBytes(const FString& Path, std::string& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			return false;
		}
		Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
		return true;
	}

	bool WriteSaveBytes(const FString& Path, const std::string& Text)
	{
		return FFileHelper::SaveArrayToFile(TArrayView64<const uint8>(reinterpret_cast<const uint8*>(Text.data()), static_cast<int64>(Text.size())), *Path);
	}

	// What the first way through the game took, beside the save. It goes along with it until the ending has been told, and stays as it is from then on. The game never reads it for
	// itself, so nothing hangs on whether it can be written. It needs nothing but what it is given, so that it can be done wherever the save is written.
	void KeepRecord(const FString& Path, const std::string& Text, bool bTold)
	{
		std::string There;
		if (bTold && ReadSaveBytes(Path, There) && There.find("\"complete\":true") != std::string::npos)
		{
			return;
		}
		const bool bWritten = WriteSaveBytes(Path, Text);            // not inside the line below: a Shipping build leaves the whole line out, and the record was never written
		UE_CLOG(!bWritten, LogHata, Warning, TEXT("Could not write %s"), *Path);
	}

	void SetAside(const FString& Path, const TCHAR* Reason)
	{
		const FString Kept = FString::Printf(TEXT("%s.%s-%s"), *Path, Reason, *FDateTime::UtcNow().ToString(TEXT("%Y%m%dT%H%M%S")));
		if (!IFileManager::Get().Move(*Kept, *Path, true, true, false, true))
		{
			UE_LOG(LogHata, Error, TEXT("Could not keep %s as %s"), *Path, *Kept);
		}
	}
}

void UHataSession::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const hata::Result Loaded = LoadContent();
	Error = HataUnits::ToText(Loaded.error);
	if (!Loaded.ok)
	{
		UE_LOG(LogHata, Error, TEXT("Content: %s"), *Error);
	}
	RunRules = MakeUnique<hata::RunDirector>(RunContent, Saved);

	// Unattended runs play in a slot of their own, so they can never touch the save of a person.
	FString Slot;
	FParse::Value(FCommandLine::Get(), TEXT("-HataSaveSlot="), Slot);
	FString Script;
	if (Slot.IsEmpty() && FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplay="), Script))
	{
		Slot = TEXT("autoplay_") + Script;
	}
	Slot = FPaths::MakeValidFileName(Slot);
	SavePath = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot.IsEmpty() ? TEXT("HataSave.json") : *FString::Printf(TEXT("HataSave_%s.json"), *Slot));
	ReloadSave();
}

void UHataSession::Deinitialize()
{
	EndRoomLog("quit");
	FinishSaving();
	if (bTouched)
	{
		WriteSave();
	}
	Super::Deinitialize();
}

hata::Result UHataSession::LoadContent()
{
	hata::RunCatalog Catalog;
	Catalog.behaviours = hata::ImplementedBehaviours();

	hata::Result Result = HataData::ForEach(TEXT("enemies"), [&](const hata::JsonValue& Json)
	{
		const hata::JsonValue* Items = Json.Find("enemies");
		for (size_t i = 0; Items && i < Items->array.size(); ++i)
		{
			hata::EnemyDef Def;
			if (const hata::Result Read = hata::LoadEnemy(Items->array[i], Def); !Read.ok)
			{
				return Read;
			}
			Catalog.Add(Def);
			EnemyDefs.Add(MoveTemp(Def));
		}
		return Items ? hata::Result{} : hata::Result::Fail("no enemies");
	});
	if (Result.ok)
	{
		// Only now: whoever learns something can stand in a file that comes after this one.
		Result = HataData::ForEach(TEXT("enemies"), [&](const hata::JsonValue& Json)
		{
			const hata::JsonValue* Items = Json.Find("later");
			for (size_t i = 0; Items && i < Items->array.size(); ++i)
			{
				const std::string Id = Items->array[i].Str("id", "");
				const hata::EnemyDef* Known = EnemyDefs.FindByPredicate([&Id](const hata::EnemyDef& Def) { return Def.fighter.id == Id; });
				const hata::Result Read = Known ? hata::LoadLaterEnemy(Items->array[i], *Known, LaterDefs.emplace_back()) : hata::Result::Fail("later: nobody is called '" + Id + "'");
				if (!Read.ok)
				{
					return Read;
				}
			}
			return hata::Result{};
		});
	}
	if (Result.ok)
	{
		Result = HataData::ForEach(TEXT("bosses"), [&](const hata::JsonValue& Json)
		{
			const hata::JsonValue* Items = Json.Find("bosses");
			for (size_t i = 0; Items && i < Items->array.size(); ++i)
			{
				hata::BossDef Def;
				if (const hata::Result Read = hata::LoadBoss(Items->array[i], Def); !Read.ok)
				{
					return Read;
				}
				BossDefs.Add(MoveTemp(Def));
			}
			return Items ? hata::Result{} : hata::Result::Fail("no bosses");
		});
	}
	if (Result.ok)
	{
		Result = HataData::ForEach(TEXT("narrative"), [&](const hata::JsonValue& Json) 
		{
			const hata::Result Read = hata::LoadLines(Json, Lines);
			return Read.ok ? hata::LoadChapterStory(Json, ChapterStories) : Read;
		});
		if (Result.ok) { hata::LeaveOutTheGone(Lines, ChapterStories); }       // before anybody sorts them: UHataFlow does when it begins
	}
	if (Result.ok) { Result = HataData::ForEach(TEXT("story"), [&](const hata::JsonValue& Json) { return hata::LoadStrokes(Json, StrokesKnown); }, false); }
	hata::JsonValue Player;
	if (Result.ok) { Result = HataData::Read(TEXT("combat/player_moves.json"), Player); }
	if (Result.ok) { Result = hata::LoadFighter(Player, hata::OwnMembers{{"kits"}, {}}, PlayerDef); }
	if (Result.ok) { Result = hata::LoadKits(Player, PlayerDef, PlayerKits); }
	for (const TCHAR* File : {TEXT("combat/props.json"), TEXT("combat/props_chapter3.json")})
	{
		hata::JsonValue Things;
		std::vector<hata::PropDef> More;
		if (Result.ok) { Result = HataData::Read(File, Things); }
		if (Result.ok) { Result = hata::LoadProps(Things, More); }
		PropDefs.insert(PropDefs.end(), More.begin(), More.end());
	}
	if (Result.ok) { Result = HataData::ReadRun(Catalog, RunContent); }
	if (Result.ok)
	{
		for (const hata::ChapterDef& Chapter : RunContent.chapters)
		{
			const hata::BossDef* Boss = FindBoss(Chapter.bossId);
			if (!Boss || (Boss->summon.count > 0 && !FindEnemy(Boss->summon.enemyId)))
			{
				return hata::Result::Fail("the boss of " + Chapter.id + " or whom he calls is missing");
			}
		}
	}
	return Result;
}

const hata::RoomDef* UHataSession::CurrentRoom() const
{
	const hata::ChapterDef* Chapter = Saved.run.active ? FindChapter(Saved.run.chapterId) : nullptr;
	const auto Found = Chapter ? std::find_if(Chapter->rooms.begin(), Chapter->rooms.end(), [this](const hata::RoomDef& Room) { return Room.id == Saved.run.roomId; }) : std::vector<hata::RoomDef>::const_iterator();
	return Chapter && Found != Chapter->rooms.end() ? &*Found : nullptr;
}

const hata::ChapterStory* UHataSession::StoryOf(std::string_view ChapterId) const
{
	const auto Found = std::find_if(ChapterStories.begin(), ChapterStories.end(), [ChapterId](const hata::ChapterStory& Story) { return Story.chapter == ChapterId; });
	return Found == ChapterStories.end() ? nullptr : &*Found;
}

const hata::ChapterDef* UHataSession::FindChapter(std::string_view ChapterId) const
{
	const auto Found = std::find_if(RunContent.chapters.begin(), RunContent.chapters.end(), [ChapterId](const hata::ChapterDef& Chapter) { return Chapter.id == ChapterId; });
	return Found == RunContent.chapters.end() ? nullptr : &*Found;
}

const hata::ChapterDef* UHataSession::ChapterOfRoom(std::string_view RoomId) const
{
	for (const hata::ChapterDef& Chapter : RunContent.chapters)
	{
		if (std::any_of(Chapter.rooms.begin(), Chapter.rooms.end(), [RoomId](const hata::RoomDef& Room) { return Room.id == RoomId; }))
		{
			return &Chapter;
		}
	}
	return nullptr;
}

bool UHataSession::Cleared(std::string_view ChapterId) const { return Saved.HasFlag("flag_" + std::string(ChapterId) + "_cleared"); }

const hata::EnemyDef* UHataSession::FindEnemy(std::string_view Id) const
{
	const hata::EnemyDef* Later = hata::LaterFor(RunContent, LaterDefs, Id, Saved.run.active ? std::string_view(Saved.run.chapterId) : std::string_view());
	return Later ? Later : EnemyDefs.FindByPredicate([Id](const hata::EnemyDef& Def) { return Def.fighter.id == Id; });
}

const hata::BossDef* UHataSession::FindBoss(std::string_view Id) const
{
	return BossDefs.FindByPredicate([Id](const hata::BossDef& Def) { return Def.fighter.id == Id; });
}

const hata::BossDef* UHataSession::BossOf(std::string_view FighterId) const
{
	return BossDefs.FindByPredicate([FighterId](const hata::BossDef& Def)
	{
		return Def.fighter.id == FighterId || std::any_of(Def.members.begin(), Def.members.end(), [FighterId](const hata::BossMember& Member) { return Member.fighter.id == FighterId; });
	});
}

FString UHataSession::NameOf(std::string_view FighterId) const
{
	if (const hata::EnemyDef* Enemy = FindEnemy(FighterId))
	{
		return HataUnits::ToText(Enemy->displayName);
	}
	const hata::BossDef* Boss = BossOf(FighterId);
	if (!Boss)
	{
		return FString();
	}
	const auto Member = std::find_if(Boss->members.begin(), Boss->members.end(), [FighterId](const hata::BossMember& One) { return One.fighter.id == FighterId; });
	return HataUnits::ToText(Member != Boss->members.end() ? Member->displayName : Boss->displayName);
}

hata::FighterDef UHataSession::BuildPlayer() const
{
	// Which chapter this is decides whether what the kit gives him later, and the banner, are his already: not in the chapters that were measured without them.
	hata::FighterDef Def = hata::HeroFor(RunContent, PlayerDef, PlayerKits, Saved.rank, Saved.run.active ? std::string_view(Saved.run.chapterId) : std::string_view());
	Def.maxHealth += Saved.run.active ? Saved.run.help : 0.0f;
	return RunRules->ApplyBoons(Def);
}

hata::RunDirector& UHataSession::Director()
{
	RunRules->SetBaseHealth(RankHealth(), Saved.run.active ? Saved.run.help : 0.0f);
	return *RunRules;
}

float UHataSession::RankHealth() const
{
	const hata::KitDef* Kit = hata::KitFor(PlayerKits, Saved.rank);
	const float Health = Kit ? hata::KitHealth(*Kit, Saved.rank) : 0.0f;
	return Health > 0.0f ? Health : PlayerDef.maxHealth;
}

void UHataSession::MakeReady(hata::RunDirector& Rules, std::string_view ChapterId) const
{
	Rules.SetBaseHealth(RankHealth(), FHataUiSettings::Get().bHelpingHand ? hata::HelpingHand(RunContent, Saved, ChapterId) : 0.0f);
}

void UHataSession::TickClock(double Seconds, bool bAnyInput, bool bPlaying)
{
	const hata::RoomDef* Room = CurrentRoom();
	// Time at the ferry counts for the chapter he is working on.
	const std::string Chapter = !bPlaying ? std::string() : Saved.run.active ? Saved.run.chapterId : hata::ChapterInProgress(RunContent, Saved);
	Clock.Tick(Saved, Chapter, Seconds, bAnyInput, Room && Room->kind == hata::RoomKind::Hidden);
	bTouched |= bPlaying;
	TakeResult();
}

void UHataSession::EndRoomLog(std::string_view How, std::string_view KilledBy)
{
	const std::string Line = RoomLog.Leave(How, KilledBy);
	if (Line.empty() || !bRunLog)
	{
		return;
	}
	// HataSave.json goes with run_log.jsonl, HataSave_autoplay_slice.json with run_log_autoplay_slice.jsonl.
	const FString Path = FPaths::GetPath(SavePath) / FPaths::GetBaseFilename(SavePath).Replace(TEXT("HataSave"), TEXT("run_log"), ESearchCase::CaseSensitive);
	Writing.Launch(TEXT("HataRunLog"), [Path, Text = HataUnits::ToText(Line) + TEXT("\n")]
	{
		if (IFileManager::Get().FileSize(*(Path + TEXT(".jsonl"))) > 4 * 1024 * 1024)
		{
			IFileManager::Get().Move(*(Path + TEXT(".old.jsonl")), *(Path + TEXT(".jsonl")), true, true, false, true);
		}
		if (!FFileHelper::SaveStringToFile(Text, *(Path + TEXT(".jsonl")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append))
		{
			UE_LOG(LogHata, Warning, TEXT("Could not write %s.jsonl"), *Path);
		}
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

bool UHataSession::Noted(ENote Note) const { return Saved.HasFlag(NoteFlags[static_cast<int32>(Note)]); }

void UHataSession::SetNote(ENote Note, bool bOn)
{
	const std::string_view Flag = NoteFlags[static_cast<int32>(Note)];
	std::erase(Saved.flags, Flag);
	if (bOn)
	{
		Saved.SetFlag(Flag);
	}
}

void UHataSession::ForgetRoom()
{
	SetNote(ENote::Entered, false);
	SetNote(ENote::WardHeld, false);
	SetNote(ENote::Won, false);
	SetNote(ENote::Told, false);
	SetNote(ENote::Fled, false);
}

const hata::RunContent& UHataSession::ContentForReturn()
{
	ReturnContent = RunContent;
	for (hata::BoonDef& Boon : ReturnContent.boons)
	{
		if (Boon.behaviour == "room_start_rush" || (Boon.behaviour == "room_ward" && !Noted(ENote::WardHeld)))
		{
			Boon.behaviour.clear();
		}
	}
	return ReturnContent;
}

// ---- Save file ------------------------------------------------------------------------------------------------------------
// Three files: the save, a temporary one that becomes the save by being renamed, and the save before that.

void UHataSession::ReloadSave()
{
	FinishSaving();
	Saved = hata::Profile{};
	Problem.Reset();
	bHasSave = bTouched = false;
	*Disk = FDisk{};

	const FString Backup = SavePath + TEXT(".bak"), Temporary = SavePath + TEXT(".tmp");
	FString MainError;
	const auto Try = [this](const FString& Path, FString& OutError)
	{
		std::string Text;
		if (!IFileManager::Get().FileExists(*Path))
		{
			return false;
		}
		if (!ReadSaveBytes(Path, Text))
		{
			OutError = TEXT("the file cannot be read");
			return false;
		}
		const hata::Result Result = hata::LoadProfile(Text, Saved);
		OutError = HataUnits::ToText(Result.error);
		return Result.ok;
	};
	if (Try(SavePath, MainError))
	{
		bHasSave = true;
	}
	else
	{
		Disk->bMainDamaged = !MainError.IsEmpty();
		// The temporary file counts only when the save itself is missing: the game stopped between the two renames.
		FString Ignored, BackupError;
		const bool bFromTemporary = !Disk->bMainDamaged && Try(Temporary, Ignored);
		bHasSave = bFromTemporary || Try(Backup, BackupError);
		Disk->bBackupDamaged = !BackupError.IsEmpty();
		if (Disk->bMainDamaged)
		{
			UE_LOG(LogHata, Warning, TEXT("Save file damaged: %s (%s)"), *SavePath, *MainError);
			Problem = bHasSave ? TEXT("存档损坏，已改用上一份备份。损坏的文件会保留，不会被覆盖。") : TEXT("存档损坏，备份也无法读取。损坏的文件会保留，不会被覆盖。");
		}
		else if (Disk->bBackupDamaged)
		{
			UE_LOG(LogHata, Warning, TEXT("Save file missing and its backup damaged: %s"), *BackupError);
			Problem = TEXT("找不到存档，备份也已损坏。损坏的文件会保留，不会被覆盖。");
		}
	}
	if (bHasSave)
	{
		RunRules->SyncClues();
	}
}

void UHataSession::StartNewGame()
{
	FinishSaving();
	// Files that could not be read are set aside by the first WriteSave.
	if (bHasSave && !Disk->bMainDamaged && IFileManager::Get().FileExists(*SavePath))
	{
		SetAside(SavePath, TEXT("before-new-game"));
	}
	if (IFileManager::Get().FileExists(*RecordFile()))
	{
		SetAside(RecordFile(), TEXT("before-new-game"));
	}
	Saved = hata::Profile{};
	bHasSave = false;
	bTouched = true;
}

bool UHataSession::WriteSave()
{
	SaveSoon();
	FinishSaving();
	return Unwritten.IsEmpty();
}

// Closing a file that has been written waits until the disk has it (fsync), 35 to 90 ms for the save alone. On the game's own thread the
// picture stood still for so long just when the last enemy fell, when a boon was taken and between the phases of a boss.
void UHataSession::SaveSoon()
{
	bTouched = false;
	LastSave = Writing.Launch(TEXT("HataSave"), [Path = SavePath, Text = hata::SaveProfile(Saved), On = Disk, Beside = RecordFile(), Record = hata::RecordText(hata::FirstClear(RunContent, Saved)) + "\n", bTold = Saved.ending == hata::EndingStep::Told]
	{
		IFileManager& Files = IFileManager::Get();
		const FString Backup = Path + TEXT(".bak"), Temporary = Path + TEXT(".tmp");
		std::string Written;
		if (!WriteSaveBytes(Temporary, Text) || !ReadSaveBytes(Temporary, Written) || Written != Text)
		{
			UE_LOG(LogHata, Error, TEXT("Could not write %s"), *Temporary);
			return false;
		}
		if (On->bBackupDamaged)
		{
			SetAside(Backup, TEXT("damaged"));
			On->bBackupDamaged = false;
		}
		if (On->bMainDamaged)
		{
			SetAside(Path, TEXT("damaged"));
			On->bMainDamaged = false;
		}
		else if (Files.FileExists(*Path))
		{
			Files.Move(*Backup, *Path, true, true, false, true);
		}
		if (!Files.Move(*Path, *Temporary, true, true, false, true))
		{
			UE_LOG(LogHata, Error, TEXT("Could not rename %s"), *Temporary);
			return false;
		}
		KeepRecord(Beside, Record, bTold);
		return true;
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UHataSession::FinishSaving()
{
	if (LastSave.IsValid())
	{
		LastSave.Wait();
	}
	Writing.WaitUntilEmpty();
	TakeResult();
}

void UHataSession::TakeResult()
{
	if (!LastSave.IsValid() || !LastSave.IsCompleted())
	{
		return;
	}
	const bool bWritten = LastSave.GetResult();
	LastSave = {};
	Unwritten = bWritten ? FString() : FString(WriteFailed);
	bHasSave |= bWritten;
	bTouched |= !bWritten;
}

FString UHataSession::RecordLine() const
{
	const hata::ClearRecord Record = hata::FirstClear(RunContent, Saved);
	if (!Record.ended || !Record.complete) { return FString(); }
	const int32 Minutes = FMath::RoundToInt32(Record.seconds / 60.0);
	const FString Time = Minutes >= 60 ? FString::Printf(TEXT("%d 小时 %d 分"), Minutes / 60, Minutes % 60) : FString::Printf(TEXT("%d 分"), Minutes);
	return FString::Printf(TEXT("头一回走完　%s　倒下 %d 回%s"), *Time, Record.fails, Record.byProgram ? TEXT("　（程序走的）") : TEXT(""));
}

FString UHataSession::RecordFile() const { return FPaths::ChangeExtension(SavePath, TEXT("record.json")); }
