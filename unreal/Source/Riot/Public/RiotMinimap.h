#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RiotMinimap.generated.h"

class ARiotCharacter;
class ARiotMapActor;
class UCanvas;
class UTexture2D;

// 左上の丸い地図。自分が真ん中、向いている向きが上。相手は、探知の技の間だけ出す。
// 地形の塗り分けは RiotCore/MapLayout が、自分の足の高さから決める。
UCLASS(Transient)
class RIOT_API URiotMinimap : public UObject
{
	GENERATED_BODY()

public:
	// 毎フレーム1回。Center と Radius は画面のドット。
	void Draw(UCanvas& Canvas, const ARiotCharacter& Me, const FVector2D& Center, double Radius, double DeltaTime);

private:
	UTexture2D* GetPicture(int32 Level);

	// 足の高さの段ごとに作った絵
	UPROPERTY()
	TMap<int32, TObjectPtr<UTexture2D>> Pictures;
	TWeakObjectPtr<const ARiotMapActor> Place;
	FName PlaceName;
	// 最後に床に立っていた高さの段。跳んでいる間は変えない
	int32 Level = 0;

	// 世界の中の向き (ラジアン) と、消えるまで (秒)
	struct FMark { double Yaw = 0.0; double Left = 0.0; };
	FMark Shot;
	TArray<FMark> Hurts;
	TWeakObjectPtr<const ARiotCharacter> Watched;
	int32 SeenShots = 0;
	int32 SeenHurts = 0;
};
