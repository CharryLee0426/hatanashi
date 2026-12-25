using UnrealBuildTool;

public class HatanashiEditorTarget : TargetRules
{
	public HatanashiEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		// A launcher-installed engine rejects editor targets whose build settings differ from its own, so follow it.
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "HataCore", "Hatanashi" });
	}
}
