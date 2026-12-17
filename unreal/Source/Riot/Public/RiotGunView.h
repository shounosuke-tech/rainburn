#pragma once
#include "Camera/CameraTypes.h"
#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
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
	URiotGunView();

	// カメラの位置が決まった後に呼び、手元の銃を置く。
	void Place(const FMinimalViewInfo& View, const URiotWeaponComponent& Weapon, double DeltaTime);

private:
	enum class EMove : uint8 { Fixed, Magazine, Slide, Blade, Flash };
	// Gun が負なら素手か、技の刀。
	void Build(int32 Gun);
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

	struct FPart { EMove Move; FVector At; };
	// Parts と同じ並び
	TArray<FPart> Layout;
	// 組み立ててある物の番号。-2 はまだない
	int32 Built = -2;
	// 腕を付けてあるキャラクターの番号
	int32 Character = 0;
	// 銃身の線から照準器の線までの高さ (cm)
	double SightHeight = 0.0;
	double BladeTurn = 0.0;
};
