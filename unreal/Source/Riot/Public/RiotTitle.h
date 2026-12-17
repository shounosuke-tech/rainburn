#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "RiotTitle.generated.h"

UCLASS()
class RIOT_API ARiotTitleController : public APlayerController
{
	GENERATED_BODY()

public:
	ARiotTitleController();
	virtual void PlayerTick(float DeltaTime) override;
};

// 題名画面。マップの一角を背景に映し、メニューだけを出す。起動したときと、試合から抜けたときに来る。
UCLASS()
class RIOT_API ARiotTitleMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARiotTitleMode();
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override {}
};
