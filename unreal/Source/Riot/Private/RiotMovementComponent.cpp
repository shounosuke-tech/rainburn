#include "RiotMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "RiotCharacter.h"
#include "RiotDataSubsystem.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"

namespace
{
enum ERiotMoveMode : uint8 { RiotMove_Mantle };

// 銃の状態の食い違いがこの回数続いたら直す。計算の端数で1回分だけずれるのは、自然に合うので待つ
constexpr int32 DigestPatience = 4;

const riot::PlayerSettings& PlayerSettings()
{
	return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().player;
}
} // namespace

// 今の体で、壁と縁を調べる。
class FRiotMoveProbe : public riot::motion::MoveProbe
{
public:
	explicit FRiotMoveProbe(const URiotMovementComponent& InMovement) : Movement(InMovement) {}

	virtual bool find_wall(const riot::Vec3& Direction, double Reach, riot::Vec3& OutNormal, double& OutDistance) const override
	{
		FHitResult Hit;
		if (!Movement.SweepBody(Movement.UpdatedComponent->GetComponentLocation(), RiotUnits::ToUnreal(Direction * Reach), Hit) || Movement.IsWalkable(Hit))
		{
			return false;
		}
		OutNormal = RiotUnits::DirectionToCore(Hit.Normal.GetSafeNormal2D());
		OutDistance = Hit.Distance / RiotUnits::CmPerMeter;
		return !OutNormal.is_zero();
	}

	virtual bool find_ledge(double Reach, const riot::Vec3& Ahead, double& OutHeight) const override
	{
		// 段差を上るときと同じく、持ち上げる → 進める → 下ろす、の順に試す。
		const FVector Start = Movement.UpdatedComponent->GetComponentLocation();
		FVector Up(0.0, 0.0, Reach * RiotUnits::CmPerMeter);
		FHitResult Hit;
		if (Movement.SweepBody(Start, Up, Hit))
		{
			Up *= Hit.Time;
		}
		const FVector Forward = RiotUnits::ToUnreal(Ahead);
		if (Movement.SweepBody(Start + Up, Forward, Hit))
		{
			return false;
		}
		if (!Movement.SweepBody(Start + Up + Forward, -Up, Hit) || Hit.bStartPenetrating || !Movement.IsWalkable(Hit))
		{
			return false;
		}
		OutHeight = Up.Z * (1.0 - Hit.Time) / RiotUnits::CmPerMeter;
		return true;
	}

	virtual riot::Vec3 feet() const override { return RiotUnits::ToCore(Movement.GetFeet()); }

private:
	const URiotMovementComponent& Movement;
};

URiotMovementComponent::URiotMovementComponent(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetNetworkMoveDataContainer(MoveDataContainer);
	SetMoveResponseDataContainer(MoveResponse);
	// 操作する人がいない体も、床に落ちて立つ。
	bRunPhysicsWithNoController = true;
	// カプセルの丸い底ではなく、円柱の底として床を調べる (段の縁から滑り落ちない)。
	bUseFlatBaseForFloorChecks = true;
	bEnablePhysicsInteraction = false;
	// Godot 版の床の角度は 45 度まで。ちょうど 45 度の坂を含める。
	SetWalkableFloorAngle(45.5f);
}

void URiotMovementComponent::SetMoveInput(const riot::motion::MoveInput& Input)
{
	const bool bJumpWaiting = PendingInput.jump_pressed;
	PendingInput = Input;
	PendingInput.jump_pressed |= bJumpWaiting;
	PendingInput.yaw = RiotMoveNet::QuantizeAngle(Input.yaw);
}

void URiotMovementComponent::SetCombatInput(const riot::CombatInput& Input)
{
	PendingCombat = Input;
	PendingCombat.pitch = RiotMoveNet::QuantizeAngle(Input.pitch);
}

URiotWeaponComponent* URiotMovementComponent::GetWeapon() const
{
	return CastChecked<ARiotCharacter>(CharacterOwner)->GetWeapon();
}

void URiotMovementComponent::Push(const FVector& Change)
{
	State.mantle_left = 0.0;
	Velocity += Change;
	SetMovementMode(MOVE_Falling);
}

void URiotMovementComponent::ResetState()
{
	ApplyHeight(riot::motion::StandHeight, true);
	State = {};
	Velocity = FVector::ZeroVector;
	SetMovementMode(MOVE_Falling);
}

FVector URiotMovementComponent::GetFeet() const
{
	return UpdatedComponent->GetComponentLocation() - FVector(0.0, 0.0, CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void URiotMovementComponent::ApplyHeight(double Height, bool bKeepFeet)
{
	State.height = Height;
	UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float NewHalf = static_cast<float>(Height * RiotUnits::CmPerMeter * 0.5);
	const float Change = NewHalf - Capsule->GetUnscaledCapsuleHalfHeight();
	if (FMath::IsNearlyZero(Change))
	{
		return;
	}
	// 伸ばすときは先に持ち上げ、床にめり込ませない。
	Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), NewHalf);
	if (bKeepFeet)
	{
		UpdatedComponent->MoveComponent(FVector(0.0, 0.0, Change), UpdatedComponent->GetComponentQuat(), false, nullptr, MOVECOMP_NoFlags, ETeleportType::TeleportPhysics);
	}
	bForceNextFloorCheck = true;
}

bool URiotMovementComponent::SweepBody(const FVector& From, const FVector& Delta, FHitResult& Hit) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotMoveProbe), false, CharacterOwner);
	FCollisionResponseParams Response;
	InitCollisionParams(Params, Response);
	return GetWorld()->SweepSingleByChannel(Hit, From, From + Delta, FQuat::Identity, UpdatedComponent->GetCollisionObjectType(),
		CharacterOwner->GetCapsuleComponent()->GetCollisionShape(), Params, Response);
}

void URiotMovementComponent::ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds)
{
	CurrentInput = PendingInput;
	CurrentCombat = PendingCombat;
	PendingInput.jump_pressed = false;
	Super::ControlledCharacterMove(FVector::ZeroVector, DeltaSeconds);
}

void URiotMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	// 他の人の体は、届いた位置と速さで動かすだけ。
	if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}
	const riot::PlayerSettings& Settings = PlayerSettings();
	const bool bCanAct = CastChecked<ARiotCharacter>(CharacterOwner)->CanAct();
	if (!bCanAct)
	{
		// 倒れている間と試合の後は、その場に残る。押した回数だけは数え、生き返った瞬間に撃たないようにする。
		GetWeapon()->GetCombat().ignore(CurrentCombat, DeltaSeconds);
		riot::motion::stop_dash(State, Settings);
		const double Yaw = CurrentInput.yaw;
		CurrentInput = {};
		CurrentInput.yaw = Yaw;
		Velocity.X = Velocity.Y = 0.0;
	}
	const double OldHeight = State.height;
	const double Missing = riot::motion::StandHeight - OldHeight;
	FHitResult Hit;
	const bool bBlocked = Missing > 1e-4 && SweepBody(UpdatedComponent->GetComponentLocation(), FVector(0.0, 0.0, Missing * RiotUnits::CmPerMeter), Hit);
	riot::motion::update_crouch(State, CurrentInput, bBlocked, Settings, DeltaSeconds);
	ApplyHeight(State.height, true);

	// 銃は、動く前の位置から撃つ。のぞき込みの速さは、この後の移動に効く。
	URiotWeaponComponent* Weapon = GetWeapon();
	if (!bForcedUpdate && bCanAct)
	{
		const riot::CombatEvents Events = Weapon->AdvanceMove(DeltaSeconds, CurrentCombat, CurrentInput.yaw, State, !IsMovingOnGround(), CharacterOwner->bClientUpdating);
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			const riot::AbilitySettings* Used = Events.used[static_cast<size_t>(Slot)];
			if (Used && Used->dash_distance > 0.0) { riot::motion::start_dash(State, CurrentInput, *Used, Slot); }
		}
		// 突進が当たったら、その場で止まる。当たりは部屋が決めるが、参加者も映している体で調べ、行き過ぎないようにする。
		if (State.is_dashing() && Weapon->CheckDashHit(State, CurrentCombat.view_time, CharacterOwner->bClientUpdating))
		{
			Velocity = RiotUnits::ToUnreal(riot::motion::stop_dash(State, Settings));
		}
	}
	CurrentInput.aim_speed = Weapon->GetCombat().aim_speed();
	CurrentInput.speed_scale = Weapon->GetCombat().speed_scale();

	// 生き返りなどで外からモードが変わったら、よじ登りをやめる。
	const bool bMantleMode = MovementMode == MOVE_Custom && CustomMovementMode == RiotMove_Mantle;
	if (!bMantleMode)
	{
		State.mantle_left = 0.0;
	}
	else if (State.mantle_left <= 0.0)
	{
		SetMovementMode(MOVE_Falling);
	}

	const riot::motion::MoveStep Step = riot::motion::begin_move(State, CurrentInput, RiotUnits::ToCore(Velocity), IsMovingOnGround(), FRiotMoveProbe(*this), Settings, DeltaSeconds);
	Velocity = RiotUnits::ToUnreal(Step.velocity);
	if (Step.jumped)
	{
		SetMovementMode(MOVE_Falling);
	}
	else if (Step.mantling)
	{
		SetMovementMode(MOVE_Custom, RiotMove_Mantle);
	}
}

void URiotMovementComponent::CalcVelocity(float DeltaTime, float, bool, float)
{
	if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}
	const riot::Vec3 Before = RiotUnits::ToCore(Velocity);
	const riot::Vec3 After = riot::motion::planar_velocity(State, CurrentInput, {Before.x, Before.y, 0.0}, IsMovingOnGround(), PlayerSettings(), DeltaTime);
	Velocity = RiotUnits::ToUnreal({After.x, After.y, Before.z});
}

float URiotMovementComponent::GetGravityZ() const
{
	// 重力は player.json の値。壁を登っている間と突進中は効かない。
	return State.climbing || State.is_dashing() ? 0.0f : static_cast<float>(-PlayerSettings().gravity * RiotUnits::CmPerMeter);
}

void URiotMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (CustomMovementMode != RiotMove_Mantle || DeltaTime < MIN_TICK_TIME)
	{
		return;
	}
	const FVector Feet = RiotUnits::ToUnreal(riot::motion::mantle_position(State, PlayerSettings(), DeltaTime));
	MoveUpdatedComponent(Feet - GetFeet(), UpdatedComponent->GetComponentQuat(), false);
	Velocity = FVector::ZeroVector;
	if (State.mantle_left <= 0.0)
	{
		SetMovementMode(MOVE_Walking);
	}
}

FNetworkPredictionData_Client* URiotMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		const_cast<URiotMovementComponent*>(this)->ClientPredictionData = new FRiotPredictionData(*this);
	}
	return ClientPredictionData;
}

void URiotMovementComponent::ServerMove_PerformMovement(const FCharacterNetworkMoveData& MoveData)
{
	const FRiotMoveData& Move = static_cast<const FRiotMoveData&>(MoveData);
	CurrentInput = Move.Input;
	CurrentCombat = Move.Combat;
	ClientDigest = Move.Digest;
	Super::ServerMove_PerformMovement(MoveData);
}

bool URiotMovementComponent::ForcePositionUpdate(float DeltaTime)
{
	// 入力が届いていないので、体だけを動かし、引き金は引かない。
	TGuardValue<bool> Guard(bForcedUpdate, true);
	return Super::ForcePositionUpdate(DeltaTime);
}

bool URiotMovementComponent::ServerCheckClientError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode)
{
	if (DigestMismatches >= DigestPatience)
	{
		DigestMismatches = 0;
		return true;
	}
	return Super::ServerCheckClientError(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation, RelativeClientLocation, ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode);
}

void URiotMovementComponent::ServerMoveHandleClientError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode)
{
	// 弾の数などが違えば、位置のずれと同じ仕組みで、部屋の状態に合わせる。
	DigestMismatches = GetWeapon()->GetCombat().digest() == ClientDigest ? 0 : DigestMismatches + 1;
	Super::ServerMoveHandleClientError(ClientTimeStamp, DeltaTime, Accel, RelativeClientLocation, ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode);
	// 返事は後でまとめて送られる。位置を記録した時点の状態を一緒に残す。
	const FNetworkPredictionData_Server_Character* ServerData = GetPredictionData_Server_Character();
	if (ServerData->PendingAdjustment.TimeStamp == ClientTimeStamp && !ServerData->PendingAdjustment.bAckGoodMove)
	{
		AdjustmentState = State;
		AdjustmentCombat = GetWeapon()->GetCombat();
	}
}

void URiotMovementComponent::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection)
{
	Super::OnClientCorrectionReceived(ClientData, TimeStamp, NewLocation, NewVelocity, NewMovementBaseInterfaceData, NewBaseBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode, ServerGravityDirection);
	// この後、部屋の位置から、まだ確かめられていない入力をやり直す。状態も部屋の物から始める。
	++CorrectionCount;
	State = MoveResponse.State;
	if (AdjustmentCombat)
	{
		GetWeapon()->GetCombat() = *AdjustmentCombat;
	}
	ApplyHeight(State.height, false);
}
