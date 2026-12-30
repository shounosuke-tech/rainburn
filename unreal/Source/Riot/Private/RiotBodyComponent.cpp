#include "RiotBodyComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "RiotCharacter.h"
#include "RiotDataSubsystem.h"
#include "RiotEffects.h"
#include "RiotFigure.h"
#include "RiotGunView.h"
#include "RiotMatch.h"
#include "RiotMovementComponent.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// 無敵の点滅の、映す時間と消す時間 (秒)
constexpr double BlinkTime = 0.1;
// 技の効果が続く間、体が光る強さ
constexpr float AbilityGlow = 0.6f;

const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
} // namespace

URiotBodyComponent::URiotBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void URiotBodyComponent::CreateParts(UCapsuleComponent* InCapsule)
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	Capsule = InCapsule;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flat(TEXT("/Game/Greybox/M_Flat"));
	const auto Add = [this](const TCHAR* Name, UStaticMesh* Mesh) {
		UStaticMeshComponent* Part = GetOwner()->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, Flat.Object);
		Part->SetupAttachment(Capsule);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetOwnerNoSee(true);
		return Part;
	};
	Torso = Add(TEXT("Torso"), Cylinder.Object);
	Head = Add(TEXT("Head"), Sphere.Object);
	Figure = GetOwner()->CreateDefaultSubobject<URiotFigure>(TEXT("Figure"));
	Figure->SetupAttachment(Capsule);
	UpdateParts(Capsule->GetUnscaledCapsuleHalfHeight() * 2.0 / RiotUnits::CmPerMeter, true);
}

void URiotBodyComponent::BeginPlay()
{
	Super::BeginPlay();
	SetCharacter(Who);
	// 灰色の箱の中で見分けられる仮の色。弱点の頭は黄色 (GDD のパレット)。
	Torso->CreateDynamicMaterialInstance(0)->SetVectorParameterValue("Color", FLinearColor(FColor(0xe8, 0x43, 0x3f)));
	Head->CreateDynamicMaterialInstance(0)->SetVectorParameterValue("Color", FLinearColor(FColor(0xf2, 0xc1, 0x4e)));
	if (GetOwner()->HasAuthority())
	{
		// 動いた後の位置を記録する。
		SetTickGroup(TG_PostPhysics);
	}
	GetWorld()->GetSubsystem<URiotWorld>()->Bodies.Add(this);
}

void URiotBodyComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (URiotWorld* World = GetWorld()->GetSubsystem<URiotWorld>())
	{
		World->Bodies.Remove(this);
	}
	Super::EndPlay(Reason);
}

void URiotBodyComponent::SetCharacter(int32 Index)
{
	const std::vector<std::string>& Names = Data().versus.characters;
	Who = Names.size() > static_cast<size_t>(Index) ? Index : 0;
	const std::string& Name = Names[static_cast<size_t>(Who)];
	const riot::CharacterSettings& Settings = Data().characters.at(Name);
	Shape = riot::hit_shape_of(Settings);
	if (!IsRunningDedicatedServer())
	{
		Figure->SetBodyScale(Settings.body_scale);
		// まだ作っていないキャラクターは、ランナーの体で代わりにする。
		bFigureReady = Figure->Wear(UTF8_TO_TCHAR(Name.c_str())) || Figure->Wear(TEXT("runner"));
	}
	if (GetOwner()->HasAuthority())
	{
		SetMaxHealth(Settings.max_health);
		if (Regen) { EnableRegen(); }
	}
}

const riot::CharacterSettings& URiotBodyComponent::GetCharacterSettings() const { return Data().characters.at(Data().versus.characters[static_cast<size_t>(Who)]); }

bool URiotBodyComponent::IsCloakedFrom(const FVector& Eye) const
{
	const riot::CharacterSettings& Settings = GetCharacterSettings();
	double Near = 0.0;
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		if (Sent.Effects >> Slot & 1) { Near = FMath::Max(Near, Data().abilities.at(Slot == 0 ? Settings.skill : Settings.ult).extra.cloak_distance); }
	}
	return Near > 0.0 && FVector::Dist(Eye, GetOwner()->GetActorLocation()) > Near * RiotUnits::CmPerMeter;
}

riot::Pose URiotBodyComponent::CurrentPose() const
{
	riot::Pose Pose;
	const double Half = Capsule->GetScaledCapsuleHalfHeight();
	Pose.time = GetWorld()->GetTimeSeconds();
	Pose.position = RiotUnits::ToCore(GetOwner()->GetActorLocation() - FVector(0.0, 0.0, Half));
	const APawn* Pawn = Cast<APawn>(GetOwner());
	Pose.yaw = FMath::DegreesToRadians(GetOwner()->GetActorRotation().Yaw);
	Pose.pitch = Pawn ? FMath::DegreesToRadians(Pawn->GetViewRotation().GetNormalized().Pitch) : 0.0;
	Pose.height = Half * 2.0 / RiotUnits::CmPerMeter;
	Pose.alive = GetOwner()->GetLocalRole() == ROLE_SimulatedProxy ? bShownAlive : IsAlive();
	Pose.life = Life;
	return Pose;
}

TOptional<riot::Pose> URiotBodyComponent::PoseAt(double Time) const
{
	const std::optional<riot::Pose> Found = History.sample(Time);
	return Found ? TOptional<riot::Pose>(*Found) : TOptional<riot::Pose>();
}

URiotBodyComponent::EHurt URiotBodyComponent::ApplyDamage(int32 Amount, const URiotBodyComponent* Attacker)
{
	const ARiotGameState* Match = GetWorld()->GetGameState<ARiotGameState>();
	if (!IsAlive() || GetProtectedLeft() > 0.0 || (Match && Match->bEnded))
	{
		return EHurt::Ignored;
	}
	const ARiotCharacter* Me = Cast<ARiotCharacter>(GetOwner());
	// 落ちたときなど、誰の物でもないダメージは減らさない。
	if (Me && Attacker) { Amount = Me->GetWeapon()->GetCombat().abilities.reduce_damage(Amount); }
	const int32 Before = Health;
	Health = FMath::Max(Health - Amount, 0);
	if (const ARiotCharacter* By = Attacker && Attacker != this ? Cast<ARiotCharacter>(Attacker->GetOwner()) : nullptr)
	{
		By->GetWeapon()->GetCombat().abilities.add_damage(Before - Health);
	}
	++Sent.Hurts;
	if (Regen) { Regen->reset(); }
	if (IsAlive())
	{
		return EHurt::Hit;
	}
	OnDowned.ExecuteIfBound(Attacker);
	return EHurt::Downed;
}

void URiotBodyComponent::Protect(double Seconds)
{
	ProtectedUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

double URiotBodyComponent::GetProtectedLeft() const
{
	const AGameStateBase* Match = GetWorld()->GetGameState();
	const double Now = Match ? Match->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Max(ProtectedUntil - Now, 0.0);
}

void URiotBodyComponent::EnableRegen()
{
	const riot::VersusSettings& Versus = Data().versus;
	Regen.Emplace(Versus, Data().characters.at(Versus.characters[static_cast<size_t>(Who)]));
}

void URiotBodyComponent::Heal(int32 Amount)
{
	if (IsAlive()) { Health = FMath::Min(Health + FMath::Max(Amount, 0), MaxHealth); }
}

void URiotBodyComponent::ShowSwing(bool bKick)
{
	if (bFigureReady) { Figure->Swing(bKick); }
}

void URiotBodyComponent::Revive()
{
	Health = MaxHealth;
	++Life;
	if (Regen) { Regen->reset(); }
}

void URiotBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner()->HasAuthority())
	{
		if (Regen) { Health += Regen->advance(DeltaTime, Health, MaxHealth); }
		const riot::Pose Pose = CurrentPose();
		History.add(Pose);
		Sent.Time = Pose.time;
		Sent.Feet = RiotUnits::ToUnreal(Pose.position);
		Sent.Yaw = FRotator::CompressAxisToShort(FMath::RadiansToDegrees(Pose.yaw));
		Sent.Pitch = FRotator::CompressAxisToShort(FMath::RadiansToDegrees(Pose.pitch));
		Sent.HeightCm = static_cast<uint8>(FMath::RoundToInt(Pose.height * RiotUnits::CmPerMeter));
		Sent.Life = Life;
		Sent.bAlive = Pose.alive;
		Sent.Gun = static_cast<int8>(HeldGun);
		if (const ARiotCharacter* Me = Cast<ARiotCharacter>(GetOwner()))
		{
			const riot::AbilityState& Abilities = Me->GetWeapon()->GetCombat().abilities;
			Sent.Acts = CurrentActs();
			Sent.Effects = (Abilities.is_active(riot::AbilitySlot::Skill) ? 1 : 0) | (Abilities.is_active(riot::AbilitySlot::Ult) ? 2 : 0);
		}
		UpdateParts(Pose.height, Pose.alive);
		UpdateFigure(DeltaTime, Pose);
		UpdateSteps(DeltaTime, Pose, Sent.Acts);
	}
	else if (GetOwner()->GetLocalRole() == ROLE_SimulatedProxy)
	{
		const double ViewTime = GetWorld()->GetSubsystem<URiotWorld>()->GetViewTime();
		while (!ActsLog.IsEmpty() && ActsLog[0].Key <= ViewTime)
		{
			ShownActs = ActsLog[0].Value;
			ActsLog.RemoveAt(0);
		}
		if (const TOptional<riot::Pose> Pose = PoseAt(ViewTime))
		{
			Show(*Pose);
			UpdateFigure(DeltaTime, *Pose);
			UpdateSteps(DeltaTime, *Pose, ShownActs);
		}
	}
	else
	{
		UpdateSteps(DeltaTime, CurrentPose(), CurrentActs());
	}
}

uint8 URiotBodyComponent::CurrentActs() const
{
	const ARiotCharacter* Me = Cast<ARiotCharacter>(GetOwner());
	if (!Me) { return 0; }
	const riot::Loadout& Loadout = Me->GetWeapon()->GetCombat().loadout;
	const riot::motion::MoveState& Move = Me->GetRiotMovement()->GetMoveState();
	return (Loadout.held().is_reloading() ? ERiotAct::Reload : 0) | (Move.sliding ? ERiotAct::Slide : 0) | (Move.climbing || Move.mantle_left > 0.0 ? ERiotAct::Climb : 0)
		| (Me->GetRiotMovement()->IsMovingOnGround() ? 0 : ERiotAct::Air) | (!Loadout.is_holstered() && Loadout.held().charge > 0.0 ? ERiotAct::Charge : 0);
}

const riot::WeaponSettings& URiotBodyComponent::ShownGunSettings() const
{
	const std::vector<std::string>& Guns = Data().versus.weapons;
	return Data().weapons.at(Guns[Sent.Gun >= 0 && static_cast<size_t>(Sent.Gun) < Guns.size() ? static_cast<size_t>(Sent.Gun) : 0]);
}

bool URiotBodyComponent::IsShownCharging() const { return bShownAlive && (Sent.Acts & ERiotAct::Charge); }

void URiotBodyComponent::UpdateSteps(double DeltaTime, const riot::Pose& Pose, uint8 Acts)
{
	const ARiotCharacter* Me = Cast<ARiotCharacter>(GetOwner());
	if (!Me || IsRunningDedicatedServer()) { return; }
	const bool bOwn = Me->IsLocallyControlled() && Me->IsPlayerControlled();
	riot::StepInput In;
	In.feet = Pose.position;
	In.alive = Pose.alive;
	In.grounded = !(Acts & (ERiotAct::Air | ERiotAct::Climb));
	In.sliding = (Acts & ERiotAct::Slide) != 0;
	In.crouched = Pose.height < riot::motion::StandHeight - 0.2;
	if (bOwn) { In.footfalls = Me->GetGunView()->GetFootfalls(); }
	riot::StepSound Sound = Steps.advance(DeltaTime, Data().footsteps, In);
	if (Sound.kind == riot::StepSound::Kind::None) { return; }
	Sound.volume *= GetCharacterSettings().role.step_multiplier;
	Sound.distance *= GetCharacterSettings().role.step_multiplier;
	++StepCount;
	LastStep = GetWorld()->GetSubsystem<URiotEffects>()->Footstep(Sound, RiotUnits::ToUnreal(Pose.position), bOwn);
}

void URiotBodyComponent::OnRep_Pose()
{
	ActsLog.Emplace(Sent.Time, Sent.Acts);
	// 体を映していない間 (読み込み中など) に、たまり続けないようにする。
	if (ActsLog.Num() > 64) { ActsLog.RemoveAt(0); }
	riot::Pose Pose;
	Pose.time = Sent.Time;
	Pose.position = RiotUnits::ToCore(Sent.Feet);
	Pose.yaw = FMath::DegreesToRadians(FRotator::DecompressAxisFromShort(Sent.Yaw));
	Pose.pitch = FMath::DegreesToRadians(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(Sent.Pitch)));
	Pose.height = Sent.HeightCm / RiotUnits::CmPerMeter;
	Pose.life = Sent.Life;
	Pose.alive = Sent.bAlive;
	History.add(Pose);
	if (GetWorld())
	{
		GetWorld()->GetSubsystem<URiotWorld>()->Observe(Sent.Time);
	}
}

void URiotBodyComponent::Show(const riot::Pose& Pose)
{
	Life = static_cast<uint8>(Pose.life);
	if (const ARiotCharacter* Character = Cast<ARiotCharacter>(GetOwner()))
	{
		Character->GetRiotMovement()->ApplyHeight(Pose.height, false);
	}
	const FVector Center = RiotUnits::ToUnreal(Pose.position) + FVector(0.0, 0.0, Capsule->GetScaledCapsuleHalfHeight());
	GetOwner()->SetActorLocationAndRotation(Center, FRotator(0.0, FMath::RadiansToDegrees(Pose.yaw), 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	Capsule->SetCollisionEnabled(Pose.alive ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	UpdateParts(Pose.height, Pose.alive);
}

void URiotBodyComponent::UpdateParts(double Height, bool bAlive)
{
	// 元の形は、直径も高さも 100 cm。大きさ (m) がそのまま倍率になる。
	const double Half = Capsule->GetUnscaledCapsuleHalfHeight();
	const double Top = riot::body_top(Height, Shape);
	Torso->SetRelativeScale3D(FVector(Shape.body_radius * 2.0, Shape.body_radius * 2.0, Top));
	Torso->SetRelativeLocation(FVector(0.0, 0.0, Top * 0.5 * RiotUnits::CmPerMeter - Half));
	Head->SetRelativeScale3D(FVector(Shape.head_radius * 2.0));
	Head->SetRelativeLocation(FVector(0.0, 0.0, riot::head_height(Height, Shape) * RiotUnits::CmPerMeter - Half));
	bShownAlive = bAlive;
	// 無敵の間は点滅する。撃っても効かないと分かる。
	const APlayerController* Viewer = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const bool bCloaked = bAlive && Viewer && Viewer->PlayerCameraManager && IsCloakedFrom(Viewer->PlayerCameraManager->GetCameraLocation());
	const bool bShown = !bCloaked && !(bAlive && GetWorld() && GetProtectedLeft() > 0.0 && FMath::Fmod(GetWorld()->GetTimeSeconds(), BlinkTime * 2.0) > BlinkTime);
	Torso->SetVisibility(bShown && bAlive && !bFigureReady);
	Head->SetVisibility(bShown && bAlive && !bFigureReady);
	Figure->SetVisibility(bShown && bFigureReady, true);
	Figure->SetFeet(FVector(0.0, 0.0, -Half));
}

void URiotBodyComponent::UpdateFigure(double DeltaTime, const riot::Pose& Pose)
{
	if (!bFigureReady)
	{
		return;
	}
	const std::vector<std::string>& Guns = Data().versus.weapons;
	const riot::CharacterSettings& Settings = GetCharacterSettings();
	FString Held = Guns.size() > static_cast<size_t>(static_cast<uint8>(Sent.Gun)) ? FString(UTF8_TO_TCHAR(Guns[Sent.Gun].c_str())) : FString();
	// 効いている技が分かるよう、体をその技の色で光らせる。
	FLinearColor Glow = FLinearColor::Black;
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		if (!(Sent.Effects >> Slot & 1)) { continue; }
		const riot::AbilitySettings& Ability = Data().abilities.at(Slot == 0 ? Settings.skill : Settings.ult);
		Glow = FLinearColor(FColor::FromHex(UTF8_TO_TCHAR(Ability.glow_color.c_str()))) * AbilityGlow;
		if (Ability.blade && Held.IsEmpty()) { Held = URiotFigure::BladeName; }
	}
	Figure->SetGlow(Glow);
	Figure->Hold(Held);
	Figure->Fall(DeltaTime, !Pose.alive);
	if (SeenHurts != Sent.Hurts)
	{
		SeenHurts = Sent.Hurts;
		Figure->Flash();
	}
	Figure->Pose(DeltaTime, Pose.height * RiotUnits::CmPerMeter, riot::head_height(Pose.height, Shape) * RiotUnits::CmPerMeter, FMath::RadiansToDegrees(Pose.pitch), Sent.Acts);
}

void URiotBodyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(URiotBodyComponent, Sent, COND_SkipOwner);
	DOREPLIFETIME(URiotBodyComponent, Health);
	DOREPLIFETIME(URiotBodyComponent, MaxHealth);
	DOREPLIFETIME(URiotBodyComponent, ProtectedUntil);
}
