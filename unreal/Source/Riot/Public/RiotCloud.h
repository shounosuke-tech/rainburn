#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotCore/Settings.h"
#include "RiotCloud.generated.h"

class ARiotCharacter;
class UInstancedStaticMeshComponent;
class UPointLightComponent;

// 投げ物が破裂した所に残る物: 視線をさえぎる煙と、立つと燃える炎。部屋が置き、時間で消える。
// 数値は projectiles.json の cloud_*。
UCLASS()
class RIOT_API ARiotCloud : public AActor
{
	GENERATED_BODY()

public:
	ARiotCloud();

	// 部屋だけが呼ぶ。真下の床に置く。床がなければ (屋上の外など) 何も置かない。
	static ARiotCloud* Place(ARiotCharacter& By, uint8 Kind, const FVector& At);

	bool Hides(const FVector& From, const FVector& To) const;
	bool IsBurning() const;
	// 上の相手の足を遅くする床か
	bool IsFrozen() const;
	// 広がりきった半径 (m)
	double GetRadius() const { return GetSettings() ? GetSettings()->cloud_radius : 0.0; }
	// 目がどれだけ煙の中にあるか (0〜1)。
	double GetSmokeAt(const FVector& Eye) const;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	static constexpr uint8 Unknown = 255;
	// まだ種類が届いていなければ null。
	const riot::ProjectileSettings* GetSettings() const;
	FVector GetMiddle() const;
	// 広がって、消えていく割合 (0〜1)
	double GetShare() const;
	void Build();
	void Burn();
	void Freeze();
	UInstancedStaticMeshComponent* AddParts(const TCHAR* Mesh, const TCHAR* Look, const FLinearColor& Color);

	UFUNCTION()
	void OnRep_Kind();

	UPROPERTY(ReplicatedUsing = OnRep_Kind)
	uint8 Kind = Unknown;
	TWeakObjectPtr<ARiotCharacter> Placer;

	UPROPERTY()
	TObjectPtr<USceneComponent> Puffs;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;
	FLinearColor Color = FLinearColor::White;
	double BurnWait = 0.0;
	double FlameWait = 0.0;
};
