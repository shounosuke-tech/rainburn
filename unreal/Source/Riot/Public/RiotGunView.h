#pragma once
#include "Camera/CameraTypes.h"
#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "RiotCore/GunMotion.h"
#include "RiotGunView.generated.h"

class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class URiotWeaponComponent;

// 手元の銃と拳。/Game/Art/Guns に出来上がった形があれば使い、なければ箱と円柱の仮の形を組む。操作している人の画面にだけ映る。
UCLASS()
class RIOT_API URiotGunView : public USceneComponent
{
	GENERATED_BODY()

public:
	// 揺れが数えた歩数。自分の足音を合わせる
	int32 GetFootfalls() const { return Sway.footfalls(); }
	URiotGunView();

	// カメラの位置が決まった後に呼び、手元の銃を置く。
	void Place(const FMinimalViewInfo& View, const URiotWeaponComponent& Weapon, double DeltaTime);

private:
	enum class EMove : uint8 { Fixed, Magazine, Slide, Blade, Flash, ArmL, ArmR, Shell };
	// Gun が負なら素手か、技の刀。
	void Build(int32 Gun);
	// 体の動きを、銃の揺れに伝える。
	void AdvanceSway(const FMinimalViewInfo& View, const URiotWeaponComponent& Weapon, double DeltaTime, double Weight);
	// 手元の腕。素材がまだなければ false。
	bool AddArm(EMove Move, const TCHAR* Part, const FVector& At);
	UStaticMeshComponent* AddMesh(EMove Move, UStaticMesh* Mesh, const FVector& At);
	void Add(EMove Move, bool bRound, const FVector& At, const FVector& SizeCm, const FLinearColor& Color, bool bGlowing = false);

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Flat;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Glow;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;

	struct FPart { EMove Move; FVector At; FQuat Turn; };
	// Parts と同じ並び
	TArray<FPart> Layout;
	// 組み立ててある物の番号。-2 はまだない
	int32 Built = -2;
	// 腕を付けてあるキャラクターの番号
	int32 Character = 0;
	// 銃身の線から照準器の線までの高さ (cm)
	double SightHeight = 0.0;
	double BladeTurn = 0.0;
	// 左手の支える所と、それがポンプと一緒に動くか
	FVector Hold = FVector::ZeroVector;
	bool bPump = false;

	riot::GunSway Sway;
	// 最後に見せたリロードの形と、そこへ移った割合
	riot::ReloadPose Reload;
	double ReloadShare = 0.0;
	double LastClock = 0.0;
	// 右手がボルトへ伸びた割合
	double CycleHand = 0.0;
	// 走る構えに戻るまでの残り (秒)
	double Ready = 0.0;
};
