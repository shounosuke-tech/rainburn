using UnrealBuildTool;

// Unreal とのつなぎ。計算は RiotCore に置き、ここには書かない。
public class Riot : ModuleRules
{
	public Riot(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "RiotCore", "SlateCore", "Slate", "OnlineSubsystem" });
		PrivateDependencyModuleNames.AddRange(new string[] { "OnlineSubsystemUtils", "Sockets", "AssetRegistry", "AnimationCore", "Json", "RHI", "RenderCore" });
		if (Target.bBuildEditor)
		{
			// 部屋と参加者を同時に動かす通信のテスト (Private/Tests/RiotNetTest.cpp) 用。
			PrivateDependencyModuleNames.AddRange(new string[] { "CQTest", "UnrealEd", "NetCore" });
			SetupIrisSupport(Target);
		}
	}
}
