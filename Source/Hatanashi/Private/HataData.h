#pragma once
#include "CoreMinimal.h"
#include "Hata/Run.h"

// Reads the JSON files below Content/Data. Everybody in the engine layer who needs data goes through here, so a chapter is added by
// adding its files: nobody names a file of a chapter.
//
// -HataExtraData=<folder> adds the files of a second folder with the same subfolders, for example with the placeholders of a chapter
// that is still being made. Where both folders have a file of the same name, that of Content/Data counts.
// The switch does not exist in the game that is shipped.
namespace HataData
{
	FString Folder();                                                                    // Content/Data
	hata::Result Read(const FString& Relative, hata::JsonValue& Out);
	// Calls Use with every JSON file directly below one folder, in the order of the names; the first error ends it and names the file.
	// A folder without any file is an error as well, unless the game can do without it.
	hata::Result ForEach(const TCHAR* Below, TFunctionRef<hata::Result(const hata::JsonValue&)> Use, bool bNeeded = true);
	hata::Result ReadRun(const hata::RunCatalog& Catalog, hata::RunContent& Out);        // all files of run/
	// Takes the boons out whose fromChapterId is in none of these files of run/. They come from another branch than their chapter, or it has just been left out as
	// unfinished; and the rules refuse a name that nothing stands behind, and with it every chapter there is. ReadRun does it by itself. A name that is only
	// misspelt is found by Tools/QA/validate_data.py and by the smoke test, which leave nothing out.
	void LeaveOutStrays(std::vector<hata::JsonValue>& Files);
	// The rooms of this chapter that nobody has built yet. The last one, which grants no rank, is not finished without the rooms of the ending, that belong to no chapter.
	TArray<FString> RoomsWithoutMap(const hata::JsonValue& Chapter);
}
