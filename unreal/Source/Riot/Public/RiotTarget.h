#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotTarget.generated.h"

class UCapsuleComponent;
class URiotBodyComponent;

// 試し撃ちの的。人と同じ大きさと体力で、倒れてもしばらくすると起き上がる。左右に歩く物もある。
UCLASS()
class RIOT_API ARiotTarget : public AActor
{
	GENERATED_BODY()

public:
	ARiotTarget();

	// 部屋だけが決める。左右に歩く速さ (cm/s) と、片側へ動く距離 (cm)。
	double WalkSpeed = 0.0;
	double WalkReach = 200.0;

	URiotBodyComponent* GetBody() const { return Body; }
	// 部屋だけが呼ぶ。どのキャラクターの体にするか (versus.json の並び)
	void SetCharacter(int32 Index);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY()
	TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY()
	TObjectPtr<URiotBodyComponent> Body;

	UPROPERTY(ReplicatedUsing = OnRep_Character)
	uint8 Character = 0;

	UFUNCTION()
	void OnRep_Character();

	double Offset = 0.0;
	double Direction = 1.0;
	double DownLeft = 0.0;
};
