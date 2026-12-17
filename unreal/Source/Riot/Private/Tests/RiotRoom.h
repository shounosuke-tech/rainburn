#pragma once
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "RiotCharacter.h"
#include "RiotGameMode.h"
#include "RiotMatch.h"

// テストで使う、画面も通信もない試合の部屋。
namespace RiotRoom
{
inline constexpr float Step = 1.0f / 60.0f;

// 人のいない部屋を1つ作り、好きな速さで時間を進める。
class FRoom
{
public:
	explicit FRoom(const FString& Options)
	{
		Game = NewObject<UGameInstance>(GEngine);
		Game->AddToRoot();
		Game->InitializeStandalone(TEXT("RiotMatchTest"));
		World = Game->GetWorld();
		const FURL Url(nullptr, *(TEXT("/Temp/RiotMatchTest?game=/Script/Riot.RiotGameMode?") + Options), TRAVEL_Absolute);
		World->SetGameMode(Url);
		World->InitializeActorsForPlay(Url);
		World->BeginPlay();
	}
	~FRoom()
	{
		World->EndPlay(EEndPlayReason::Quit);
		Game->Shutdown();
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		Game->RemoveFromRoot();
	}
	void Tick()
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, Step);
	}
	void Wait(double Seconds)
	{
		for (int32 i = FMath::CeilToInt32(Seconds / Step); i > 0; --i) { Tick(); }
	}
	ARiotGameMode& Mode() const { return *World->GetAuthGameMode<ARiotGameMode>(); }
	ARiotGameState& Match() const { return *World->GetGameState<ARiotGameState>(); }
	TArray<ARiotCharacter*> Bodies() const
	{
		TArray<ARiotCharacter*> Found;
		for (ARiotCharacter* Body : TActorRange<ARiotCharacter>(World)) { Found.Add(Body); }
		return Found;
	}

	UGameInstance* Game = nullptr;
	UWorld* World = nullptr;
};

// 前へ Open (m) 空いていて、床の平らな所。Spot は立つ体の中心、Way は向き。
inline bool FindOpen(UWorld* World, double Open, FVector& Spot, FVector& Way)
{
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(40.0f, 85.0f);
	for (int32 Try = 0; Try < 4000; ++Try)
	{
		Spot = FVector(FMath::FRandRange(-2500.0, 2500.0), FMath::FRandRange(-2500.0, 2500.0), 95.0);
		Way = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector();
		const FVector End = Spot + Way * Open * 100.0;
		FHitResult Hit;
		const auto Floor = [&](const FVector& At) { return World->LineTraceSingleByChannel(Hit, At, At - FVector(0.0, 0.0, 200.0), ECC_Visibility) && FMath::Abs(Hit.ImpactPoint.Z) < 2.0; };
		const auto Busy = [&](const FVector& At) { return World->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Visibility, Shape); };
		if (!Busy(Spot) && !Busy(End) && Floor(Spot) && Floor((Spot + End) * 0.5) && Floor(End) && !World->SweepSingleByChannel(Hit, Spot - Way * 200.0, End, FQuat::Identity, ECC_Visibility, Shape) && !World->SweepSingleByChannel(Hit, Spot, End, FQuat::Identity, ECC_Pawn, Shape)) { return true; }
	}
	return false;
}
} // namespace RiotRoom
