#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RiotCharacter.generated.h"

class URiotBodyComponent;
class URiotGunView;
class URiotMovementComponent;
class URiotWeaponComponent;

// 人とボットの体。カメラは部品を置かず、CalcCamera で毎フレーム決める。
UCLASS()
class RIOT_API ARiotCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARiotCharacter(const FObjectInitializer& ObjectInitializer);

	URiotMovementComponent* GetRiotMovement() const;
	URiotBodyComponent* GetBody() const { return Body; }
	URiotWeaponComponent* GetWeapon() const { return Weapon; }

	// 部屋だけが呼ぶ。versus.json の一覧の番号のキャラクターに替える。体力は満タン、技は最初の状態になる。
	void SetCharacter(int32 Index);
	int32 GetCharacterIndex() const { return Character; }

	// 動いて撃てるか。倒れている間と、試合が終わった後は false。
	bool CanAct() const;
	// 部屋だけが呼ぶ。最初の銃と満タンの体力で、その場所に立つ。
	void Respawn(const FVector& Center, double YawDegrees);

	URiotGunView* GetGunView() const { return GunView; }

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void FellOutOfWorld(const class UDamageType& DamageType) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	// 目の位置。段差で揺れをならす前の、計算に使う値。
	virtual FVector GetPawnViewLocation() const override;
	// 他の人の体は、URiotBodyComponent が記録を補間して置く。標準の位置の受け取りは使わない。
	virtual void OnRep_ReplicatedMovement() override {}
	virtual void OnRep_ReplicatedBasedMovement() override {}

private:
	UFUNCTION()
	void OnRep_Character();

	UPROPERTY(ReplicatedUsing = OnRep_Character)
	uint8 Character = 0;
	UPROPERTY()
	TObjectPtr<URiotBodyComponent> Body;
	UPROPERTY()
	TObjectPtr<URiotWeaponComponent> Weapon;
	UPROPERTY()
	TObjectPtr<URiotGunView> GunView;

	// 段差を越えた直後の視点のずれ (cm)。0 に戻っていく。
	double StepOffset = 0.0;
	FVector LastFeet = FVector::ZeroVector;
	bool bWasOnGround = false;
	// 倒れたとき、視点が床へ下がる分 (cm)
	double DownDrop = 0.0;
};
