// -HataAutoplay=damage: what happens to somebody whose save file has been damaged. The rules are in UHataSession, "Save file".
#include "HataAutoplay.h"
#include "HataSession.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	constexpr int32 OlderRuns = 5, NewerRuns = 7;                 // by these one sees which of the two files was read

	struct FDamage { const TCHAR* How; TFunction<void(TArray<uint8>&)> Do; };
	const FDamage WaysToDamage[] = {
		{TEXT("cut off in the middle"), [](TArray<uint8>& File) { File.SetNum(File.Num() / 2); }},
		{TEXT("empty"), [](TArray<uint8>& File) { File.Reset(); }},
		{TEXT("full of zeros"), [](TArray<uint8>& File) { for (uint8& One : File) { One = 0; } }},
		{TEXT("not a save at all"), [](TArray<uint8>& File) { File = {'{', '}', '\n'}; }},
		{TEXT("changed in one place"), [](TArray<uint8>& File) { for (int32 i = File.Num() / 2; i < File.Num(); ++i) { if (File[i] >= '0' && File[i] <= '8') { ++File[i]; return; } } }},
	};

	// Those that the game has set aside, with their bytes.
	bool IsKept(const FString& Save, const TArray<uint8>& Bytes)
	{
		TArray<FString> Names;
		IFileManager::Get().FindFiles(Names, *(Save + TEXT(".damaged-*")), true, false);
		return Names.ContainsByPredicate([&](const FString& Name)
		{
			TArray<uint8> Found;
			return FFileHelper::LoadFileToArray(Found, *(FPaths::GetPath(Save) / Name)) && Found == Bytes;
		});
	}
}

bool UHataAutoplay::DamageTheSave()
{
	const FString Save = Session()->SaveFile(), Backup = Save + TEXT(".bak");
	TArray<FString> Old;
	IFileManager::Get().FindFiles(Old, *(Save + TEXT(".*")), true, false);
	for (const FString& Name : Old) { IFileManager::Get().Delete(*(FPaths::GetPath(Save) / Name)); }          // of an earlier run of this script
	Session()->Edit() = hata::Profile{};                         // nor is a run still open from then
	Session()->Edit().SetFlag("flag_played_by_program");
	for (const int32 Count : {OlderRuns, NewerRuns})
	{
		Session()->Edit().runs = Count;
		Session()->WriteSave();
	}
	TArray<uint8> Whole, Older;
	if (!FFileHelper::LoadFileToArray(Whole, *Save) || !FFileHelper::LoadFileToArray(Older, *Backup))
	{
		Finish(false, TEXT("there are no save and backup to begin with"));
		return false;
	}
	for (const FDamage& One : WaysToDamage)
	{
		Damaged = Whole;
		One.Do(Damaged);
		FFileHelper::SaveArrayToFile(Damaged, *Save);
		Session()->ReloadSave();
		const bool bOlder = Session()->HasSave() && Session()->Profile().runs == OlderRuns && !Session()->SaveProblem().IsEmpty();
		TArray<uint8> Bad = Older;
		One.Do(Bad);
		FFileHelper::SaveArrayToFile(Bad, *Backup);
		Session()->ReloadSave();
		const bool bNothing = !Session()->HasSave() && Session()->Profile().runs == 0 && !Session()->SaveProblem().IsEmpty();
		FFileHelper::SaveArrayToFile(Older, *Backup);
		if (!bOlder || !bNothing)
		{
			Finish(false, FString::Printf(TEXT("a save that is %s: %s"), One.How, bOlder ? TEXT("with a backup like that too, something was read all the same") : TEXT("the backup was not taken, or nobody is told")));
			return false;
		}
		Line(TEXT("NOTE"), FString::Printf(TEXT("a save that is %s: the backup is taken, and the title will say so"), One.How));
	}
	Session()->ReloadSave();                                      // the last of them stays, and with it he goes to the title
	return true;
}

// First at the ferry, with what was in the backup; then in the field of a new game, after both files have been damaged.
void UHataAutoplay::AfterTheDamage(bool bHub)
{
	const FString Save = Session()->SaveFile(), Backup = Save + TEXT(".bak");
	const bool bRead = Session()->Profile().runs == (bHub ? OlderRuns : 1);
	Session()->WriteSave();
	const bool bKept = IsKept(Save, Damaged) && (bHub || IsKept(Backup, Damaged));
	Session()->ReloadSave();
	if (!bRead || !bKept || !Session()->SaveProblem().IsEmpty() || !Session()->HasSave())
	{
		Finish(false, FString::Printf(TEXT("%s: %s"), bHub ? TEXT("at the ferry after a damaged save") : TEXT("in a new game after two damaged files"),
			!bRead ? TEXT("he does not have what he should have") : !bKept ? TEXT("the damaged file has not been kept") : TEXT("the new save is not good")));
		return;
	}
	if (!bHub)
	{
		Finish(true, TEXT("damaged in five ways: went on from the backup at the ferry, and without one began anew; every damaged file has been kept"));
		return;
	}
	Line(TEXT("NOTE"), TEXT("is at the ferry with what was in the backup, and the damaged file has been kept"));
	Session()->WriteSave();                                       // so that the backup is a good one as well
	for (const FString& File : {Save, Backup}) { FFileHelper::SaveArrayToFile(Damaged, *File); }
	Session()->ReloadSave();
	bToTitle = true;                                              // not from in here: the ferry is still being made ready
}
