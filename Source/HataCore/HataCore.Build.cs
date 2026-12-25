using UnrealBuildTool;

// Engine-independent gameplay rules. The same files are compiled by Tests/Core/CMakeLists.txt,
// so nothing here may include an Unreal header, throw an exception or use RTTI.
public class HataCore : ModuleRules
{
	public HataCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		CppStandard = CppStandardVersion.Cpp20;
		FPSemantics = FPSemanticsMode.Precise;   // contracted multiply-adds change fight results between platforms
		ForceIncludeFiles.Add("HAL/Platform.h");       // defines DLLEXPORT for HATACORE_API; the sources stay free of Unreal headers
		PublicDependencyModuleNames.AddRange(new string[] { "Core" });
	}
}
