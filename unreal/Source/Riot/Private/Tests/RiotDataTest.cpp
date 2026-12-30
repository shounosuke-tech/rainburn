#include "Misc/AutomationTest.h"
#include "RiotDataSubsystem.h"
#include "RiotUnits.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotDataLoadTest, "Riot.Data.Load", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotDataLoadTest::RunTest(const FString& Parameters)
{
	riot::GameData Data;
	TArray<FString> Errors;
	TestTrue(TEXT("Content/Data を読める"), URiotDataSubsystem::LoadFromContent(Data, Errors));
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	TestEqual(TEXT("キャラクターの数"), static_cast<int32>(Data.versus.characters.size()), 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotUnitsTest, "Riot.Units", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotUnitsTest::RunTest(const FString& Parameters)
{
	// 正のヨーで同じ側 (右) へ回ることを、Unreal の回転と比べて確かめる。
	const riot::Vec3 Core = riot::Vec3{1.0, 0.0, 0.0}.rotated_yaw(riot::deg_to_rad(30.0));
	const FVector Unreal = FRotator(0.0, 30.0, 0.0).Vector() * RiotUnits::CmPerMeter;
	TestTrue(TEXT("ヨーの向きと単位が合う"), RiotUnits::ToUnreal(Core).Equals(Unreal, 0.01));
	return true;
}

#endif
