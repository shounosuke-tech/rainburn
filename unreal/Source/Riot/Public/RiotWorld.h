#pragma once
#include "CoreMinimal.h"
#include "RiotCore/ViewClock.h"
#include "Subsystems/WorldSubsystem.h"
#include "RiotWorld.generated.h"

class ARiotDeployable;
class URiotBodyComponent;

// 世界にいる撃たれる体の一覧と、参加者の画面が映している時刻。
UCLASS()
class RIOT_API URiotWorld : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	TArray<TObjectPtr<URiotBodyComponent>> Bodies;
	// 技で置いた物
	TArray<TObjectPtr<ARiotDeployable>> Deployables;

	// 参加者の画面: 部屋の時刻の付いた記録が届いた。
	void Observe(double SentTime);
	// 今、他の人の体を映している時刻 (部屋の時計)。部屋では今。
	double GetViewTime() const;

private:
	riot::ViewClock Clock;
};
