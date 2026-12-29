#include "RiotMoveNet.h"
#include "GameFramework/Character.h"
#include "RiotCharacter.h"
#include "RiotMovementComponent.h"
#include "RiotWeaponComponent.h"

namespace
{
URiotMovementComponent* MovementOf(const ACharacter* Character)
{
	return Character ? Cast<URiotMovementComponent>(Character->GetCharacterMovement()) : nullptr;
}
void SerializeReal(FArchive& Ar, double& Value)
{
	float Short = static_cast<float>(Value);
	Ar << Short;
	if (Ar.IsLoading())
	{
		Value = FMath::IsFinite(Short) ? Short : 0.0;
	}
}
void SerializeVec(FArchive& Ar, riot::Vec3& Value)
{
	SerializeReal(Ar, Value.x);
	SerializeReal(Ar, Value.y);
	SerializeReal(Ar, Value.z);
}
void SerializeSmall(FArchive& Ar, int& Value)
{
	int8 Short = static_cast<int8>(Value);
	Ar << Short;
	Value = Short;
}
void SerializeBool(FArchive& Ar, bool& bValue)
{
	uint8 Bit = bValue ? 1 : 0;
	Ar.SerializeBits(&Bit, 1);
	bValue = (Bit & 1) != 0;
}
// riot::Combat::serialize に渡す形。
struct FCombatArchive
{
	FArchive& Ar;
	bool is_loading() const { return Ar.IsLoading(); }
	void value(double& Item) { SerializeReal(Ar, Item); }
	void value(int& Item) { Ar << Item; }
	void value(bool& Item) { SerializeBool(Ar, Item); }
};
} // namespace

namespace RiotMoveNet
{
double QuantizeAngle(double Radians)
{
	return riot::deg_to_rad(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(FRotator::CompressAxisToShort(FMath::RadiansToDegrees(Radians)))));
}

void SerializeInput(FArchive& Ar, riot::motion::MoveInput& Input)
{
	uint8 Bits = (Input.forward > 0 ? 1 : 0) | (Input.forward < 0 ? 2 : 0) | (Input.right > 0 ? 4 : 0) | (Input.right < 0 ? 8 : 0)
		| (Input.jump_pressed ? 16 : 0) | (Input.jump_held ? 32 : 0) | (Input.sprint ? 64 : 0) | (Input.crouch ? 128 : 0);
	uint16 Yaw = FRotator::CompressAxisToShort(FMath::RadiansToDegrees(Input.yaw));
	Ar << Bits << Yaw;
	if (Ar.IsLoading())
	{
		Input.forward = (Bits & 1 ? 1 : 0) - (Bits & 2 ? 1 : 0);
		Input.right = (Bits & 4 ? 1 : 0) - (Bits & 8 ? 1 : 0);
		Input.jump_pressed = (Bits & 16) != 0;
		Input.jump_held = (Bits & 32) != 0;
		Input.sprint = (Bits & 64) != 0;
		Input.crouch = (Bits & 128) != 0;
		Input.yaw = riot::deg_to_rad(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(Yaw)));
	}
}

void SerializeCombatInput(FArchive& Ar, riot::CombatInput& Input)
{
	uint8 Presses = (Input.fire_presses & 3) | (Input.reload_presses & 3) << 2 | (Input.select_presses & 3) << 4 | (Input.fire ? 64 : 0) | (Input.aim ? 128 : 0);
	// 下2ビットが持ち替える先、その上が技を使った回数と、投げた回数。
	uint8 More = static_cast<uint8>(Input.select + 1) | (Input.skill_presses & 3) << 2 | (Input.ult_presses & 3) << 4 | (Input.throw_presses & 3) << 6;
	uint16 Pitch = FRotator::CompressAxisToShort(FMath::RadiansToDegrees(Input.pitch));
	Ar << Presses;
	Ar << More;
	Ar << Pitch;
	SerializeReal(Ar, Input.view_time);
	if (Ar.IsLoading())
	{
		Input.fire_presses = Presses & 3;
		Input.reload_presses = Presses >> 2 & 3;
		Input.select_presses = Presses >> 4 & 3;
		Input.fire = (Presses & 64) != 0;
		Input.aim = (Presses & 128) != 0;
		Input.select = (More & 3) - 1;
		Input.skill_presses = More >> 2 & 3;
		Input.ult_presses = More >> 4 & 3;
		Input.throw_presses = More >> 6 & 3;
		Input.pitch = riot::deg_to_rad(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(Pitch)));
	}
}

void SerializeCombat(FArchive& Ar, riot::Combat& Combat)
{
	FCombatArchive Archive{Ar};
	Combat.serialize(Archive);
}

void SerializeState(FArchive& Ar, riot::motion::MoveState& S)
{
	SerializeReal(Ar, S.height);
	SerializeBool(Ar, S.crouching);
	SerializeReal(Ar, S.jump_buffer_left);
	SerializeSmall(Ar, S.previous_forward);
	SerializeSmall(Ar, S.previous_right);
	SerializeReal(Ar, S.ground_time);
	SerializeSmall(Ar, S.tap_strafes_left);
	SerializeBool(Ar, S.sliding);
	SerializeReal(Ar, S.slide_boost_wait);
	SerializeBool(Ar, S.climbing);
	SerializeBool(Ar, S.climb_available);
	SerializeReal(Ar, S.climb_left);
	SerializeVec(Ar, S.climb_wall);
	SerializeVec(Ar, S.kicked_wall);
	SerializeReal(Ar, S.mantle_left);
	if (S.mantle_left > 0.0)
	{
		SerializeVec(Ar, S.mantle_from);
		SerializeVec(Ar, S.mantle_rise);
		SerializeVec(Ar, S.mantle_ahead);
	}
	bool bDashing = S.is_dashing();
	SerializeBool(Ar, bDashing);
	if (bDashing)
	{
		SerializeVec(Ar, S.dash_velocity);
		SerializeReal(Ar, S.dash_left);
		SerializeSmall(Ar, S.dash_slot);
		S.dash_slot = FMath::Clamp(S.dash_slot, 0, 1);
	}
	else
	{
		S.dash_velocity = S.dash_now = {};
		S.dash_left = 0.0;
	}
}
} // namespace RiotMoveNet

void FRiotSavedMove::Clear()
{
	FSavedMove_Character::Clear();
	Input = {};
	Combat = {};
	Digest = 0;
}

void FRiotSavedMove::SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	FSavedMove_Character::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);
	if (const URiotMovementComponent* Movement = MovementOf(Character))
	{
		Input = Movement->CurrentInput;
		Combat = Movement->CurrentCombat;
	}
}

void FRiotSavedMove::PrepMoveFor(ACharacter* Character)
{
	FSavedMove_Character::PrepMoveFor(Character);
	if (URiotMovementComponent* Movement = MovementOf(Character))
	{
		Movement->CurrentInput = Input;
		Movement->CurrentCombat = Combat;
	}
}

void FRiotSavedMove::PostUpdate(ACharacter* Character, EPostUpdateMode PostUpdateMode)
{
	FSavedMove_Character::PostUpdate(Character, PostUpdateMode);
	if (const ARiotCharacter* Body = Cast<ARiotCharacter>(Character))
	{
		Digest = Body->GetWeapon()->GetCombat().digest();
	}
}

bool FRiotSavedMove::IsImportantMove(const FSavedMovePtr& LastAckedMove) const
{
	// 向きだけの違いは重要ではない (届かなければ、次の更新と位置の直しで合う)。
	const FRiotSavedMove& Acked = static_cast<const FRiotSavedMove&>(*LastAckedMove);
	riot::motion::MoveInput Before = Acked.Input;
	Before.yaw = Input.yaw;
	return Before != Input || !Acked.Combat.same_buttons(Combat) || FSavedMove_Character::IsImportantMove(LastAckedMove);
}

void FRiotMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType)
{
	FCharacterNetworkMoveData::ClientFillNetworkMoveData(ClientMove, MoveType);
	const FRiotSavedMove& Move = static_cast<const FRiotSavedMove&>(ClientMove);
	Input = Move.Input;
	Combat = Move.Combat;
	Digest = Move.Digest;
}

bool FRiotMoveData::Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
	const bool bOk = FCharacterNetworkMoveData::Serialize(Movement, Ar, PackageMap, MoveType);
	RiotMoveNet::SerializeInput(Ar, Input);
	RiotMoveNet::SerializeCombatInput(Ar, Combat);
	Ar << Digest;
	return bOk && !Ar.IsError();
}

FRiotMoveDataContainer::FRiotMoveDataContainer()
{
	NewMoveData = &Moves[0];
	PendingMoveData = &Moves[1];
	OldMoveData = &Moves[2];
}

void FRiotMoveResponse::ServerFillResponseData(const UCharacterMovementComponent& Movement, const FClientAdjustment& PendingAdjustment)
{
	FCharacterMoveResponseDataContainer::ServerFillResponseData(Movement, PendingAdjustment);
	State = static_cast<const URiotMovementComponent&>(Movement).AdjustmentState;
}

bool FRiotMoveResponse::Serialize(UCharacterMovementComponent& Movement, FArchive& Ar, UPackageMap* PackageMap)
{
	const bool bOk = FCharacterMoveResponseDataContainer::Serialize(Movement, Ar, PackageMap);
	if (IsCorrection())
	{
		RiotMoveNet::SerializeState(Ar, State);
		TOptional<riot::Combat>& Combat = static_cast<URiotMovementComponent&>(Movement).AdjustmentCombat;
		if (!Combat)
		{
			Combat = static_cast<URiotMovementComponent&>(Movement).GetWeapon()->GetCombat();
		}
		RiotMoveNet::SerializeCombat(Ar, *Combat);
	}
	return bOk && !Ar.IsError();
}
