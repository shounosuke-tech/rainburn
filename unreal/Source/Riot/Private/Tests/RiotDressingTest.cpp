#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "RiotDressing.h"
#include "RiotMapActor.h"

// マップの見た目 (Content/Data/dressing) が1つずつ、足りない小物や材質なしに組み立つか。足りなければ Error が出て失敗する。
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FRiotDressingTest, "Riot.Dressing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

void FRiotDressingTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(FPaths::ProjectContentDir() / TEXT("Data/dressing/*.json")), true, false);
	for (const FString& File : Files)
	{
		OutBeautifiedNames.Add(FPaths::GetBaseFilename(File));
		OutTestCommands.Add(FPaths::GetBaseFilename(File));
	}
}

bool FRiotDressingTest::RunTest(const FString& Name)
{
	riot::MapData Map;
	if (!TestTrue(TEXT("同じ名前のマップがある"), ARiotMapActor::LoadMap(*Name, Map)))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ARiotDressing* Dressing = World->SpawnActor<ARiotDressing>();
	TestTrue(TEXT("組み立てられる"), Dressing->Dress(*Name, Map));
	int32 Count = 0;
	Dressing->ForEachComponent<UInstancedStaticMeshComponent>(false, [&](const UInstancedStaticMeshComponent* Part) {
		Count += Part->GetInstanceCount();
		// 足場や弾に影響すると、部屋と参加者で結果がずれる。
		TestEqual(TEXT("飾りに当たりがない"), Part->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	});
	TestTrue(TEXT("マップの形と同じ数以上の物が出る"), Count >= static_cast<int32>(Map.shapes.size()));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
