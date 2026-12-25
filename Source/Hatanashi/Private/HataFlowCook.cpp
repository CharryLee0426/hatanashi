// The rooms are opened by name, so the cooker cannot see that the game needs them, and DirectoriesToAlwaysCook takes
// .uasset files only. This adds every map there is below Content/Hata/Maps to a package.
#include "CoreMinimal.h"
#if WITH_EDITOR
#include "Misc/DelayedAutoRegister.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/ICookInfo.h"

static FDelayedAutoRegisterHelper GHataAddMapsToCook(EDelayedRegisterRunPhase::ObjectSystemReady, []
{
	UE::Cook::FDelegates::ModifyCook.AddLambda([](UE::Cook::ICookInfo&, TArray<UE::Cook::FPackageCookRule>& Rules)
	{
		TArray<FString> Files;
		FPackageName::FindPackagesInDirectory(Files, FPaths::ProjectContentDir() / TEXT("Hata/Maps"));
		for (const FString& File : Files)
		{
			FString Package;
			if (File.EndsWith(FPackageName::GetMapPackageExtension()) && FPackageName::TryConvertFilenameToLongPackageName(File, Package))
			{
				Rules.Add({FName(*Package), TEXT("HataFlow"), UE::Cook::EPackageCookRule::AddToCook});
			}
		}
	});
});
#endif
