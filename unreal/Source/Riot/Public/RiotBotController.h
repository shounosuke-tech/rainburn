#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Controller.h"
#include "RiotCore/Bot.h"
#include "RiotBotController.generated.h"

// ボットの操作。世界を見て RiotCore/Bot へ渡し、返ってきた入力を、人と同じ口から体へ渡す。部屋だけにいる。
UCLASS()
class RIOT_API ARiotBotController : public AController
{
	GENERATED_BODY()

public:
	ARiotBotController();
	void Setup(const riot::NavGrid& Grid, uint64 Seed);
	// 撃たれた。From は弾の来た所 (cm)。
	void Hurt(const FVector& From);
	const riot::Bot* GetBot() const { return Bot.GetPtrOrNull(); }

	virtual void Tick(float DeltaSeconds) override;

private:
	TOptional<riot::Bot> Bot;
	// 前の更新での体の場所
	FVector LastAt = FVector::ZeroVector;
};
