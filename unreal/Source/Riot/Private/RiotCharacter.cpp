#include "RiotCharacter.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "RiotBodyComponent.h"
#include "RiotDataSubsystem.h"
#include "RiotGunView.h"
#include "RiotMatch.h"
#include "RiotMovementComponent.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"

namespace
{
// 縦の視野角 (度)。Godot 版 player.tscn と同じ。
constexpr double VerticalFov = 70.0;
constexpr double BaseAspect = 16.0 / 9.0;
// 手元の銃が壁にめり込んで見えないよう、目の近くへ縮めて描く割合。見える大きさは変わらない
constexpr float GunViewScale = 0.3f;
// 倒れたときに視点が下がる量 (cm)
constexpr double DownedDrop = 120.0;

const riot::PlayerSettings& PlayerSettings()
{
	return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().player;
}
} // namespace

ARiotCharacter::ARiotCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<URiotMovementComponent>(CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = true;
	GetCapsuleComponent()->InitCapsuleSize(
		static_cast<float>(riot::motion::BodyRadius * RiotUnits::CmPerMeter), static_cast<float>(riot::motion::StandHeight * RiotUnits::CmPerMeter * 0.5));
	Body = CreateDefaultSubobject<URiotBodyComponent>(TEXT("Body"));
	Body->CreateParts(GetCapsuleComponent());
	Weapon = CreateDefaultSubobject<URiotWeaponComponent>(TEXT("Weapon"));
	GunView = CreateDefaultSubobject<URiotGunView>(TEXT("GunView"));
	GunView->SetupAttachment(GetCapsuleComponent());
}

URiotMovementComponent* ARiotCharacter::GetRiotMovement() const
{
	return CastChecked<URiotMovementComponent>(GetCharacterMovement());
}

void ARiotCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (GetLocalRole() == ROLE_SimulatedProxy)
	{
		GetCharacterMovement()->SetComponentTickEnabled(false);
	}
	if (HasAuthority()) { Body->EnableRegen(); }
}

void ARiotCharacter::SetCharacter(int32 Index)
{
	Weapon->GetCombat().set_character(Index);
	Character = static_cast<uint8>(Weapon->GetCombat().get_character());
	Body->SetCharacter(Character);
	ForceNetUpdate();
}

void ARiotCharacter::OnRep_Character()
{
	// 直しで先に替わっていれば、技のたまり具合を消さない。
	if (Weapon->GetCombat().get_character() != Character) { Weapon->GetCombat().set_character(Character); }
	Body->SetCharacter(Character);
}

void ARiotCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARiotCharacter, Character);
}

void ARiotCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		const riot::Loadout& Loadout = Weapon->GetCombat().loadout;
		Body->HeldGun = Loadout.is_holstered() ? -1 : Loadout.held_gun();
	}
	if (GetLocalRole() != ROLE_SimulatedProxy)
	{
		// 倒れた体は、床には乗るが、他の人の通り道をふさがない。
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, Body->IsAlive() ? ECR_Block : ECR_Ignore);
	}
}

bool ARiotCharacter::CanAct() const
{
	const ARiotGameState* Match = GetWorld()->GetGameState<ARiotGameState>();
	return Body->IsAlive() && !(Match && Match->bEnded);
}

void ARiotCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	// 体は消さず、倒れた扱いにする。3秒後に生き返る。
	if (HasAuthority()) { Body->ApplyDamage(Body->GetMaxHealth(), nullptr); }
}

void ARiotCharacter::Respawn(const FVector& Center, double YawDegrees)
{
	GetRiotMovement()->ResetState();
	Weapon->GetCombat().reset();
	const FRotator Facing(0.0, YawDegrees, 0.0);
	TeleportTo(Center, Facing, false, true);
	Body->Revive();
	if (APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		Player->ClientSetRotation(Facing);
	}
}

FVector ARiotCharacter::GetPawnViewLocation() const
{
	const URiotMovementComponent* Movement = GetRiotMovement();
	return Movement->GetFeet() + FVector(0.0, 0.0, riot::motion::eye_height(Movement->GetMoveState().height, PlayerSettings(), Weapon->GetCombat().get_character_settings().body_scale) * RiotUnits::CmPerMeter);
}

void ARiotCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	const riot::PlayerSettings& Settings = PlayerSettings();
	const URiotMovementComponent* Movement = GetRiotMovement();
	const FVector Feet = Movement->GetFeet();
	const bool bOnGround = Movement->IsMovingOnGround();
	const double MaxStep = Settings.max_step_height * RiotUnits::CmPerMeter;
	StepOffset *= FMath::Exp(-DeltaTime / Settings.step_smooth_time);
	const FVector Moved = Feet - LastFeet;
	// 坂では起こらない大きさの上下だけを、段差とみなしてならす。生き返りなどの大きな移動は除く。
	if (bOnGround && bWasOnGround && FMath::Abs(Moved.Z) > Moved.Size2D() + 2.0 && FMath::Abs(Moved.Z) < MaxStep * 2.0)
	{
		StepOffset = FMath::Clamp(StepOffset - Moved.Z, -MaxStep, MaxStep);
	}
	LastFeet = Feet;
	bWasOnGround = bOnGround;

	// 倒れると視点が床の近くまで下がる。生き返ったらすぐ戻す。
	DownDrop = Body->IsAlive() ? 0.0 : FMath::FInterpTo(DownDrop, DownedDrop, static_cast<double>(DeltaTime), 6.0);
	OutResult.Location = GetPawnViewLocation() + FVector(0.0, 0.0, StepOffset - DownDrop);
	OutResult.Rotation = GetViewRotation().GetNormalized();
	OutResult.Rotation.Pitch = FMath::Min(OutResult.Rotation.Pitch + Weapon->GetRecoilOffset(), Settings.max_pitch);
	// Unreal の視野角は横。画面の幅が変わっても縦を保つ設定 (MaintainYFOV) なので、16:9 での横の角度を渡す。
	const riot::Combat& Combat = Weapon->GetCombat();
	const double Zoom = FMath::Lerp(1.0, Combat.loadout.held().get_settings().ads_zoom, Combat.aim_amount());
	const double HalfWidth = FMath::Tan(FMath::DegreesToRadians(VerticalFov) * 0.5) * BaseAspect;
	OutResult.FOV = FMath::RadiansToDegrees(2.0 * FMath::Atan(HalfWidth / Zoom));
	OutResult.AspectRatio = static_cast<float>(BaseAspect);
	OutResult.bConstrainAspectRatio = false;
	// 手元の銃は、拡大しても同じ大きさで映す。
	OutResult.bUseFirstPersonParameters = true;
	OutResult.FirstPersonFOV = FMath::RadiansToDegrees(2.0 * FMath::Atan(HalfWidth));
	OutResult.FirstPersonScale = GunViewScale;
	if (IsLocallyControlled())
	{
		GunView->Place(OutResult, *Weapon, DeltaTime);
	}
}
