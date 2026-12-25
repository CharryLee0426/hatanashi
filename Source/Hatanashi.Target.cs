using UnrealBuildTool;

public class HatanashiTarget : TargetRules
{
	public HatanashiTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "HataCore", "Hatanashi" });
	}
}
