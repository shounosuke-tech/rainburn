#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RiotCore/MoveState.h"
#include "RiotMoveNet.h"
#include "RiotMovementComponent.generated.h"

class URiotWeaponComponent;

// 一人称の移動。決まりは RiotCore/MoveState にあり、ここは体を動かすことと、壁や縁を調べることだけを行う。
// 既定の加速、摩擦、跳ぶ、しゃがむの仕組みは使わない (入力は SetMoveInput で渡す)。
UCLASS()
class RIOT_API URiotMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	URiotMovementComponent(const FObjectInitializer& ObjectInitializer);

	// 次の更新で使う入力。jump_pressed は、更新が使うまで覚えておく。
	void SetMoveInput(const riot::motion::MoveInput& Input);
	// 次の更新で使う、銃と素手の操作。
	void SetCombatInput(const riot::CombatInput& Input);
	const riot::motion::MoveState& GetMoveState() const { return State; }
	URiotWeaponComponent* GetWeapon() const;
	// 蹴りなどで、外から勢いを加える (部屋だけが呼ぶ)。
	void Push(const FVector& Change);
	// 生き返ったとき。
	void ResetState();
	// 足元の位置 (cm)
	FVector GetFeet() const;
	// 体の高さ (m) を変える。bKeepFeet なら足元の位置を保つ。
	void ApplyHeight(double Height, bool bKeepFeet);
	// 出した位置の直しの回数 (参加者の側)。通信のテストで使う。
	int32 GetCorrectionCount() const { return CorrectionCount; }

	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual float GetGravityZ() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

protected:
	virtual void ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual bool ForcePositionUpdate(float DeltaTime) override;
	virtual void ServerMove_PerformMovement(const FCharacterNetworkMoveData& MoveData) override;
	virtual void ServerMoveHandleClientError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;
	virtual bool ServerCheckClientError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;
	virtual void OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection) override;

private:
	friend class FRiotSavedMove;
	friend struct FRiotMoveResponse;
	friend class FRiotMoveProbe;

	// 体を Delta だけ動かしたら当たるか (動かさない)。
	bool SweepBody(const FVector& From, const FVector& Delta, FHitResult& Hit) const;

	riot::motion::MoveInput PendingInput;
	riot::motion::MoveInput CurrentInput;
	riot::CombatInput PendingCombat;
	riot::CombatInput CurrentCombat;
	riot::motion::MoveState State;
	// 位置のずれが見つかった時点の状態 (部屋の側)
	riot::motion::MoveState AdjustmentState;
	TOptional<riot::Combat> AdjustmentCombat;
	// 参加者が知らせた銃の状態と、部屋の状態が違ったまま続いた更新の数
	uint16 ClientDigest = 0;
	int32 DigestMismatches = 0;
	// 入力が届かない人を、部屋が代わりに動かしている間
	bool bForcedUpdate = false;
	int32 CorrectionCount = 0;

	FRiotMoveDataContainer MoveDataContainer;
	FRiotMoveResponse MoveResponse;
};
