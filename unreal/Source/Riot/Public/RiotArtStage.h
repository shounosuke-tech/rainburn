#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotArtStage.generated.h"

class ACameraActor;
class URiotFigure;

// 素材の撮影台。?RiotShow=Guns/rifle で起動すると、その素材だけを置いて4方向から撮り、終わる (dev.ps1 art shot)。
// ゲームと同じ描き方で撮るので、出来上がりの見た目がそのまま分かる。
UCLASS()
class RIOT_API ARiotArtStage : public AActor
{
	GENERATED_BODY()

public:
	ARiotArtStage();
	void Show(const FString& InAsset);
	// マップの中を、決めた視点から撮り、重さを記録する。"x,y,z,yaw,pitch" (m、度) を / で区切って並べる (dev.ps1 view)。
	// Crowd 人が、最初の視点の前を左右に歩く。
	void Watch(const FString& Spots, int32 Crowd);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FView { FString Name; FVector From; FVector To; FVector2D Speed = FVector2D::ZeroVector; double Crouch = 0.0; double Pitch = 0.0; int32 Act = 0; };
	TArray<FView> Views;
	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;
	UPROPERTY()
	TObjectPtr<URiotFigure> Figure;
	int32 Current = -1;
	int32 Frames = 0;
	bool bMeasuring = false;
	double FrameTime = 0.0;
	double GpuTime = 0.0;
};
