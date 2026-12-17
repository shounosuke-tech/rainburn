using UnrealBuildTool;

public class RiotEditorTarget : TargetRules
{
	public RiotEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "RiotCore", "Riot" });
	}
}
