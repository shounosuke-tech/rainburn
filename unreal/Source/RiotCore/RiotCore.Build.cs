using UnrealBuildTool;

// ゲームのロジック。Unreal の型を使わず、単体テスト (tools/dev.ps1 core) でもビルドする。
public class RiotCore : ModuleRules
{
	public RiotCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		PrivateDependencyModuleNames.Add("Core");
	}
}
