#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RiotCore/Combat.h"
#include "RiotCore/MoveState.h"

// 移動の通信。参加者は入力を送り、部屋は同じ計算をして、ずれたときだけ位置と状態を返す。

// 予測の再計算に使う、1回分の入力。
class FRiotSavedMove : public FSavedMove_Character
{
public:
	virtual void Clear() override;
	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* Character) override;
	virtual void PostUpdate(ACharacter* Character, EPostUpdateMode PostUpdateMode) override;
	virtual bool IsImportantMove(const FSavedMovePtr& LastAckedMove) const override;
	// まとめると更新の刻みが変わり、部屋と結果がずれる。
	virtual bool CanCombineWith(const FSavedMovePtr&, ACharacter*, float) const override { return false; }

	riot::motion::MoveInput Input;
	riot::CombatInput Combat;
	// この入力を終えた時点の銃の状態を表す短い値
	uint16 Digest = 0;
};

class FRiotPredictionData : public FNetworkPredictionData_Client_Character
{
public:
	explicit FRiotPredictionData(const UCharacterMovementComponent& Movement) : FNetworkPredictionData_Client_Character(Movement) {}
	virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FRiotSavedMove()); }
};

struct FRiotMoveData : public FCharacterNetworkMoveData
{
	virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType) override;
	virtual bool Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType) override;

	riot::motion::MoveInput Input;
	riot::CombatInput Combat;
	uint16 Digest = 0;
};

struct FRiotMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
	FRiotMoveDataContainer();

private:
	FRiotMoveData Moves[3];
};

struct FRiotMoveResponse : public FCharacterMoveResponseDataContainer
{
	virtual void ServerFillResponseData(const UCharacterMovementComponent& Movement, const FClientAdjustment& PendingAdjustment) override;
	virtual bool Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* PackageMap) override;

	riot::motion::MoveState State;
};

namespace RiotMoveNet
{
// 向きは 16 ビットで送る。参加者も同じ値で計算し、部屋と結果をそろえる。
double QuantizeAngle(double Radians);
void SerializeInput(FArchive& Ar, riot::motion::MoveInput& Input);
void SerializeCombatInput(FArchive& Ar, riot::CombatInput& Input);
void SerializeCombat(FArchive& Ar, riot::Combat& Combat);
void SerializeState(FArchive& Ar, riot::motion::MoveState& State);
} // namespace RiotMoveNet
