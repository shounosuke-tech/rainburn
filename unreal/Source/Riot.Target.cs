using UnrealBuildTool;

public class RiotTarget : TargetRules
{
	public RiotTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "RiotCore", "Riot" });
	}
}
