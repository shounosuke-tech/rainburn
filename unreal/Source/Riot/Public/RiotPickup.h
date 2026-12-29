#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotCore/FloorItems.h"
#include "RiotPickup.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

// 床の銃と弾の箱の、見た目だけ。拾う決まりは RiotCore/FloorItems にあり、ARiotGameMode (部屋) が進める。
UCLASS()
class RIOT_API ARiotPickup : public AActor
{
	GENERATED_BODY()

public:
	ARiotPickup();

	// 部屋だけが呼ぶ。出した直後と、変わるたびに。
	void Match(const riot::FloorItem& Item);
	bool IsAvailable() const { return bAvailable; }
	bool IsGun() const { return Gun >= 0 && Gun < riot::FloorItem::FirstThrowable; }
	bool IsThrowable() const { return Gun >= riot::FloorItem::FirstThrowable; }
	int32 GetGun() const { return Gun; }
	// F の案内を、参加者の画面でも同じ決まりで決めるための形。
	riot::FloorItem AsItem() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	static constexpr int32 NotBuilt = -2;
	UFUNCTION()
	void OnRep_Gun();
	UFUNCTION()
	void OnRep_Available();

	UPROPERTY(ReplicatedUsing = OnRep_Gun)
	int32 Gun = NotBuilt;
	UPROPERTY(ReplicatedUsing = OnRep_Available)
	bool bAvailable = true;

	// 浮いて回る部分
	UPROPERTY()
	TObjectPtr<USceneComponent> Holder;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;
	// 床の輪。どこにあるかを遠くから見分ける
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Ring;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Glow;
	double Clock = 0.0;
};
