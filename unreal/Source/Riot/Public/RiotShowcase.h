#pragma once
#include "Camera/PlayerCameraManager.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotShowcase.generated.h"

class ARiotMapActor;
class URiotFigure;

// 題名画面と待合室の背景: 今のマップの一角に、選んだキャラクターを立たせて映す。自分の PC にだけある。
UCLASS()
class RIOT_API ARiotShowcase : public AActor
{
	GENERATED_BODY()

public:
	ARiotShowcase();
	virtual void Tick(float DeltaSeconds) override;

	// マップの中で、見晴らしがよく、人を立たせられる所を探す。
	void Place(const ARiotMapActor& Map);
	void SetCharacter(int32 Index);
	void GetView(FMinimalViewInfo& View) const;

private:
	UPROPERTY()
	TObjectPtr<URiotFigure> Figure;
	FVector Eye = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	int32 Character = -1;
};

// 体がない間は、背景を映す。
UCLASS()
class RIOT_API ARiotCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

protected:
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<ARiotShowcase> Showcase;
	TWeakObjectPtr<const ARiotMapActor> Shown;
};
