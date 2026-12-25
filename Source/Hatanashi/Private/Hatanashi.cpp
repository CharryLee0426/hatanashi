#include "Hatanashi.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogHata);
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Hatanashi, "Hatanashi");

#if WITH_EDITOR
#include "Engine/SkeletalMesh.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

// Every level of a body remembers the file it came from, with all the folders of whoever imported it, and no script can reach
// that. Tools/Editor/forget_paths.py calls this for the meshes that it has loaded.
static FAutoConsoleCommand GHataForgetSources(TEXT("Hata.ForgetSources"), TEXT("Keeps of the source files of all loaded skeletal meshes only the names"), FConsoleCommandDelegate::CreateLambda([]
{
	for (TObjectIterator<USkeletalMesh> Mesh; Mesh; ++Mesh)
	{
		for (int32 Level = 0; Level < Mesh->GetLODNum(); ++Level)
		{
			FString& Source = Mesh->GetLODInfo(Level)->SourceImportFilename;
			Source = FPaths::GetCleanFilename(Source);
		}
	}
}));
#endif
