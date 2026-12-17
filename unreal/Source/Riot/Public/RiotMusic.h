#pragma once
#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RiotMusic.generated.h"

class UAudioComponent;
enum class ERiotPage : uint8;

// 音楽。今の様子 (題名、待合室と結果、試合中) に合う曲へ、音量を入れ替えながら移る。世界を移っても鳴り続ける。
// 曲の名前と数値は Content/Data/music.json、曲は Art/Music。自動テストや撮影 (-unattended) では鳴らさない。
UCLASS()
class RIOT_API URiotMusic : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// 鳴らす曲の名前。空なら何も鳴らさない。
	static FString Choose(ERiotPage Base, bool bMatch);

private:
	bool Tick(float DeltaTime);

	struct FTrack { float Share = 0.0f; };
	UPROPERTY()
	TMap<FString, TObjectPtr<UAudioComponent>> Players;
	TMap<FString, FTrack> Tracks;
	FTSTicker::FDelegateHandle Ticking;
};
