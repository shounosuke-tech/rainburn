#pragma once
#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "RiotCore/Versus.h"
#include "RiotDeployable.generated.h"

class ARiotCharacter;
class UBoxComponent;
class UCapsuleComponent;
class URiotBodyComponent;
class UStaticMeshComponent;

// 技で置く物: 防壁と砲台。弾と人を止め、時間か相手の弾で消える。部屋が置き、壊し、撃つ。
// 数値は abilities.json の deploy_* と turret_*。
UCLASS()
class RIOT_API ARiotDeployable : public AActor
{
	GENERATED_BODY()

public:
	ARiotDeployable();

	// 部屋だけが呼ぶ。By の前の床に置く。壁の向こうには置かない。
	static ARiotDeployable* Place(ARiotCharacter& By, riot::AbilitySlot Slot, double YawRadians);

	// 部屋だけが呼ぶ。Ignored: 置いた人の弾なので減らない。
	enum class EHurt : uint8 { Ignored, Hit, Broke };
	EHurt Hurt(int32 Amount, const AActor* Source);
	// At にいちばん近い、当たりの表面 (中にあれば At)。
	FVector NearestPoint(const FVector& At) const;
	bool IsBreakableBy(const AActor* Source) const;
	// 当たって一瞬白く光る。
	void ShowHit();

	bool IsTurret() const;
	int32 GetHealth() const { return Health; }
	const ARiotCharacter* GetPlacer() const { return Placer; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// まだ何を置いたか届いていない
	static constexpr uint8 Unknown = 255;
	const riot::AbilitySettings& GetSettings() const;
	FVector GetMuzzle() const;
	void Build();
	bool IsOver(const UCapsuleComponent& Body) const;
	// いちばん近い、見えていて撃てる相手。いなければ null。
	URiotBodyComponent* FindTarget() const;
	void ShootAt(URiotBodyComponent& Target);

	UFUNCTION()
	void OnRep_Kind();
	UFUNCTION()
	void OnRep_Health() { ShowHit(); }
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShot(FVector_NetQuantize10 To);
	UFUNCTION(NetMulticast, Reliable)
	void MulticastBreak();

	UPROPERTY()
	TObjectPtr<UBoxComponent> Solid;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	// 重なって出たので、離れるまで素通りできる体
	TArray<TWeakObjectPtr<UCapsuleComponent>> Overlapped;
	// 砲台の回る頭
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;

	// キャラクターの番号 × 2 + 技の枠
	UPROPERTY(ReplicatedUsing = OnRep_Kind)
	uint8 Kind = Unknown;
	UPROPERTY(Replicated)
	TObjectPtr<ARiotCharacter> Placer;
	UPROPERTY(ReplicatedUsing = OnRep_Health)
	int32 Health = 0;

	double Cooldown = 0.0;
	double AimYaw = 0.0;
	double FlashLeft = 0.0;
	int32 Shots = 0;
};
