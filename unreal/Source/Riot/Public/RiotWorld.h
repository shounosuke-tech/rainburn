#pragma once
#include "CoreMinimal.h"
#include "RiotCore/ViewClock.h"
#include "Subsystems/WorldSubsystem.h"
#include "RiotWorld.generated.h"

class ARiotCloud;
class ARiotDeployable;
class ARiotProjectile;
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
	// 飛んでいるロケットと投げ物、残っている煙と炎
	TArray<TObjectPtr<ARiotProjectile>> Projectiles;
	TArray<TObjectPtr<ARiotCloud>> Clouds;

	// 間を煙がさえぎっているか。ボットと砲台が、人と同じように見失うために使う。
	bool IsSmoked(const FVector& From, const FVector& To) const;
	// 部屋だけ: 飛んでいる物と残っている物を片付ける (試合の始めと、待合室に戻るとき)。
	void ClearFlying();

	// 参加者の画面: 部屋の時刻の付いた記録が届いた。
	void Observe(double SentTime);
	// 今、他の人の体を映している時刻 (部屋の時計)。部屋では今。
	double GetViewTime() const;

private:
	riot::ViewClock Clock;
};
