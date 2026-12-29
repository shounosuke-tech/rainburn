// 開発用の命令。販売する版には入れない。部屋の側 (ボットとの試合、射撃場) だけで効く。
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "RiotCharacter.h"
#include "RiotDataSubsystem.h"
#include "RiotProjectile.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "TimerManager.h"
#include <algorithm>

namespace
{
const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }

ARiotCharacter* Me(UWorld* World)
{
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	ARiotCharacter* Body = Player ? Cast<ARiotCharacter>(Player->GetPawn()) : nullptr;
	return Body && Body->HasAuthority() ? Body : nullptr;
}

int32 IndexOf(const std::vector<std::string>& Names, const FString& Name)
{
	const auto Found = std::find(Names.begin(), Names.end(), TCHAR_TO_UTF8(*Name));
	return Found == Names.end() ? INDEX_NONE : static_cast<int32>(Found - Names.begin());
}

FAutoConsoleCommandWithWorldAndArgs GiveCommand(TEXT("riot.Give"), TEXT("銃か投げ物を持つ。例: riot.Give rocket、riot.Give smoke"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) {
	const ARiotCharacter* Body = Me(World);
	if (!Body || Args.IsEmpty()) { return; }
	riot::Combat& Combat = Body->GetWeapon()->GetCombat();
	if (const int32 Gun = IndexOf(Data().versus.weapons, Args[0]); Gun != INDEX_NONE) { Combat.equip(1, Gun, Combat.loadout.all()[static_cast<size_t>(Gun)]->max_reserve); }
	else if (const int32 Kind = IndexOf(Data().throwing.throwables, Args[0]); Kind != INDEX_NONE) { Combat.take_throwable(Kind); }
}));

FAutoConsoleCommandWithWorldAndArgs ThrowCommand(TEXT("riot.Throw"), TEXT("持っていなくても、見ている向きへ1発飛ばす。例: riot.Throw fire"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) {
	ARiotCharacter* Body = Me(World);
	if (!Body || Args.IsEmpty()) { return; }
	static int32 Count = 0;
	// 人が撃った番号と重ならないよう、負の数にする。
	ARiotProjectile::Launch(*Body, ARiotProjectile::KindOf(TCHAR_TO_UTF8(*Args[0])), --Count, RiotUnits::ToCore(Body->GetPawnViewLocation()), RiotUnits::DirectionToCore(Body->GetViewRotation().Vector()));
}));

FAutoConsoleCommandWithWorldAndArgs AfterCommand(TEXT("riot.After"), TEXT("決めた秒数の後に、命令を実行する。例: riot.After 5 riot.Throw smoke"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) {
	if (!World || Args.Num() < 2) { return; }
	const FString Command = FString::Join(TArrayView<const FString>(Args).RightChop(1), TEXT(" "));
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(World, [World, Command] {
		// 画面を撮る命令 (Shot) は、画面を持つ人から出さないと効かない。
		if (APlayerController* Player = World->GetFirstPlayerController()) { Player->ConsoleCommand(Command); }
	}), FMath::Max(FCString::Atof(*Args[0]), 0.01f), false);
}));
} // namespace

#endif
