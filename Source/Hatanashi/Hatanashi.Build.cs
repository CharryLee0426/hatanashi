using System.IO;
using Microsoft.Extensions.Logging;
using UnrealBuildTool;

// Engine layer: actors, input, camera, UI and file access. Gameplay rules live in HataCore.
public class Hatanashi : ModuleRules
{
	public Hatanashi(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "HataCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore", "EnhancedInput", "UMG", "Slate", "SlateCore", "AudioMixer", "Json", "RHI", "RenderCore", "ApplicationCore" });

		// The licence of the fonts asks for its text to come with every copy.
		RuntimeDependencies.Add("$(ProjectDir)/SourceUi/fonts/NotoSerifSC-OFL.txt", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/SourceUi/fonts/MaShanZheng-OFL.txt", StagedFileType.NonUFS);

		// The engine's own NOTICES.txt names only FreeType. These are the other libraries that lie in the package as files or are linked in.
		// Each text is the one of the version that the engine links: HarfBuzz.Build.cs takes 2.4.0, and the text called v12.2.0 is that of another
		// project under another licence. Opus_v1.5.LICENSE leaves out whose work it is, although the licence asks to repeat just that.
		if (Target.Type != TargetType.Editor)
		{
			foreach (string Text in new string[] { "libOgg_v1.3.5.LICENSE.txt", "libvorbis_v1.3.7.LICENSE.txt", "Opus_License.txt", "oneTBB_LICENSE.txt", "Vulkan_SDK_Mac.license", "MetalCPP_vmetal-cpp_macOS15.2_iOS18.2.license",
				"Freetype2.14.1_License.TXT", "HarfBuzz_2-4-0_License.txt", "ICU_v78.1.license", "libPNG_v1.6.44_License.txt", "libjpeg-turbo_License.txt", "zlib_v1.3_Mac.license", "microsoft-mimalloc_v2.1.1.license", "RapidJSON_v1.1.0.LICENSE", "xxHash_License.txt", "Blake3_License.txt" })
			{
				if (File.Exists(Path.Combine(EngineDirectory, "Source/ThirdParty/Licenses", Text)))
				{
					RuntimeDependencies.Add("$(EngineDir)/Source/ThirdParty/Licenses/" + Text, StagedFileType.NonUFS);
				}
				else
				{
					Logger.LogWarning("Hatanashi: licence text {Text} is not in this engine version", Text);
				}
			}
		}
	}
}
