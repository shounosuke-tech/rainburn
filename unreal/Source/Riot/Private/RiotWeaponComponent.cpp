#include "RiotWeaponComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "RiotBodyComponent.h"
#include "RiotBotController.h"
#include "RiotCharacter.h"
#include "Net/UnrealNetwork.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"
#include "RiotEffects.h"
#include "RiotGameMode.h"
#include "RiotMovementComponent.h"
#include "RiotProjectile.h"
#include "RiotUnits.h"
#include "RiotUser.h"
#include "RiotWorld.h"

namespace
{
constexpr double MarkTime = 0.15;
constexpr double HurtTime = 1.0;
constexpr double KickRecovery = 0.06;
constexpr double FlashTime = 0.05;
constexpr double SwingTime = 0.25;
// 光の筋の始まりを、目から前、右、下へずらす量 (m)
constexpr double MuzzleAhead = 0.45;
constexpr double MuzzleSide = 0.12;
constexpr double MuzzleDrop = 0.12;
// 1発ずつ込める銃で、込め終わってからポンプを引くまで (秒)。左手が前床へ戻る時間
constexpr double PumpAfterLoad = 0.14;
// 他の人の刃の銃の、撃った知らせの間隔に足す余裕 (秒)
constexpr double RemoteSpinSlack = 0.05;
// 刃の速さがこれ以下なら、回る音を鳴らさない
constexpr double SpinSilent = 0.01;
// 当たりの番号がこれ以上なら、人ではなく技で置いた物
constexpr int32 FirstDeployable = 1000;
constexpr double ChargeSteps = 65535.0;
// 衝撃波の輪の粒の数、広がる時間 (秒)、大きさ (m)、床からの高さ (cm)
constexpr int32 ShockPuffs = 64;
constexpr double ShockTime = 0.4;
constexpr double ShockSize = 0.16;
constexpr double ShockHeight = 40.0;
// 続く技の範囲を示す粒の間隔 (秒)
constexpr double FieldShowTime = 0.015;
// 突き抜けた壁の火花: 壁の中を進む刻み (cm)、調べる回数、出す数の上限
constexpr double SparkStride = 15.0;
constexpr int32 SparkSteps = 150;
constexpr int32 SparkMost = 10;

const FLinearColor WallColor(0.9f, 0.87f, 0.75f);
const FLinearColor HitColor(0.9f, 0.53f, 0.08f);
const FLinearColor WeakColor(0.8f, 0.05f, 0.05f);

const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
} // namespace

URiotWeaponComponent::URiotWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

riot::Combat& URiotWeaponComponent::GetCombat()
{
	// 数値を読むのはエンジンの起動後なので、初めて使うときに作る。
	if (!Combat)
	{
		Combat.Emplace(Data());
	}
	return *Combat;
}

const riot::GunMotionSettings* URiotWeaponComponent::GetMotion() const
{
	const int32 Gun = GetCombat().loadout.held_gun();
	return Gun < 0 ? nullptr : &Data().gun_motion.at(Data().versus.weapons[static_cast<size_t>(Gun)]);
}

ARiotCharacter* URiotWeaponComponent::GetCharacter() const { return CastChecked<ARiotCharacter>(GetOwner()); }
bool URiotWeaponComponent::IsLocal() const { return GetCharacter()->IsLocallyControlled() && GetCharacter()->IsPlayerControlled(); }
URiotEffects* URiotWeaponComponent::GetEffects() const { return GetWorld()->GetSubsystem<URiotEffects>(); }

riot::CombatEvents URiotWeaponComponent::AdvanceMove(double DeltaTime, const riot::CombatInput& Input, double Yaw, const riot::motion::MoveState& Move, bool bInAir, bool bReplay)
{
	riot::Combat& State = GetCombat();
	const riot::CombatEvents Events = State.advance(Input, Move.mantle_left <= 0.0, bInAir, DeltaTime, !Move.is_dashing());
	if (bReplay)
	{
		return Events;
	}
	// 動く前の目の位置から、反動を加える前の向きへ撃つ。撃った人の画面に映っていた場面と同じ。
	const riot::Vec3 Eye = RiotUnits::ToCore(GetCharacter()->GetPawnViewLocation());
	const riot::Vec3 Aim = RiotUnits::DirectionToCore(FRotator(FMath::RadiansToDegrees(Input.pitch), FMath::RadiansToDegrees(Yaw), 0.0).Vector());
	if (Events.fired)
	{
		Shoot(State.loadout.held().get_settings(), State.loadout.held_gun(), Eye, Aim, Input.view_time);
	}
	if (Events.thrown >= 0)
	{
		Throw(Events.thrown, Eye, Aim);
	}
	if (Events.melee != riot::Melee::None)
	{
		SwingFists(Events.melee, Eye, Aim, Input.view_time);
	}
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		if (Events.used[static_cast<size_t>(Slot)]) { UseAbility(*Events.used[static_cast<size_t>(Slot)], static_cast<riot::AbilitySlot>(Slot), Yaw, Eye, Aim); }
	}
	if (GetOwner()->HasAuthority())
	{
		URiotBodyComponent* Body = GetCharacter()->GetBody();
		Body->Heal(Events.heal_full ? Body->GetMaxHealth() : Events.heal);
	}
	if (IsLocal())
	{
		PlayLocalEvents(Events);
	}
	return Events;
}

void URiotWeaponComponent::Throw(int32 Thrown, const riot::Vec3& Eye, const riot::Vec3& Aim)
{
	// 投げた数の奇数の番号。銃から撃った弾は偶数 (LaunchFrom)。
	const int32 Id = GetCombat().throw_count() << 1 | 1;
	Fling(ARiotProjectile::KindOf(Data().throwing.throwables[static_cast<size_t>(Thrown)]), Id, Eye, Aim);
}

void URiotWeaponComponent::Fling(uint8 Kind, int32 Id, const riot::Vec3& Eye, const riot::Vec3& Aim)
{
	if (IsLocal())
	{
		Swing = 1.0;
		SwingKind = riot::Melee::Punch;
	}
	ARiotProjectile::Launch(*GetCharacter(), Kind, Id, Eye, Aim);
	if (GetOwner()->HasAuthority())
	{
		GetCharacter()->GetBody()->EndProtection();
		MulticastThrow(Kind, Id, RiotUnits::ToUnreal(Eye), RiotUnits::DirectionToUnreal(Aim));
	}
}

void URiotWeaponComponent::LaunchFrom(const riot::WeaponSettings& Gun, int32 Shot, double AimAmount, const riot::Vec3& Eye, const riot::Vec3& Aim)
{
	const riot::Vec3 Way = riot::ballistics::spread_direction(Aim, riot::ballistics::spread_at(Gun, AimAmount), riot::ballistics::seed_for(Shot, 0));
	ARiotProjectile::Launch(*GetCharacter(), ARiotProjectile::KindOf(Gun.projectile), Shot << 1, Eye, Way);
}

void URiotWeaponComponent::MulticastThrow_Implementation(uint8 Kind, int32 Id, FVector_NetQuantize10 Eye, FVector_NetQuantizeNormal Aim)
{
	if (IsLocal())
	{
		return;
	}
	GetCharacter()->GetBody()->ShowSwing(false);
	// 部屋では、本物がもう飛んでいる。
	if (!GetOwner()->HasAuthority()) { ARiotProjectile::Launch(*GetCharacter(), Kind, Id, RiotUnits::ToCore(Eye), RiotUnits::DirectionToCore(Aim)); }
}

void URiotWeaponComponent::MulticastBurst_Implementation(uint8 Kind, int32 Id, FVector_NetQuantize10 At)
{
	ARiotProjectile::ShowBurst(*GetCharacter(), Kind, Id, At);
}

void URiotWeaponComponent::UseAbility(const riot::AbilitySettings& Ability, riot::AbilitySlot Slot, double Yaw, const riot::Vec3& Eye, const riot::Vec3& Aim)
{
	if (IsLocal())
	{
		GetEffects()->Play(Ability.use_sound);
		ShowShock(Ability);
	}
	if (!Ability.extra.launch.empty())
	{
		// 銃は同じ種類を撃たないので、使った回数を番号にしてよい。
		const riot::AbilityState& State = GetCombat().abilities;
		Fling(ARiotProjectile::KindOf(Ability.extra.launch), (Slot == riot::AbilitySlot::Skill ? State.skill_uses : State.ult_uses) << 1, Eye, Aim);
	}
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	MulticastAbility(static_cast<uint8>(Slot));
	if (Ability.deploy != static_cast<int>(riot::Deploy::None)) { ARiotDeployable::Place(*GetCharacter(), Slot, Yaw); }
	if (Ability.extra.shock_radius > 0.0) { AffectAround(Ability.extra, true); }
	if (Ability.extra.field_radius > 0.0) { FieldWait = 0.0; }
}

void URiotWeaponComponent::AffectAround(const riot::AbilityExtra& Extra, bool bShock)
{
	URiotBodyComponent* Mine = GetCharacter()->GetBody();
	Mine->EndProtection();
	const FVector From = GetOwner()->GetActorLocation();
	const double Radius = bShock ? Extra.shock_radius : Extra.field_radius;
	const int32 Damage = bShock ? Extra.shock_damage : Extra.field_damage;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotShock), false, GetOwner());
	bool bHit = false, bDowned = false;
	FVector At = From;
	// 倒すと一覧が変わることがあるので、写してから回す。
	const TArray<TObjectPtr<URiotBodyComponent>> Bodies = GetWorld()->GetSubsystem<URiotWorld>()->Bodies;
	for (URiotBodyComponent* Body : Bodies)
	{
		if (Body == Mine || !Body->IsAlive() || Body->GetProtectedLeft() > 0.0) { continue; }
		const FVector To = Body->GetOwner()->GetActorLocation();
		if (riot::body_distance(RiotUnits::ToCore(From), Body->CurrentPose(), Body->Shape) > Radius) { continue; }
		// ダメージのある物は、壁の向こうへ届かない。
		if (Damage > 0 && GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Params)) { continue; }
		if (Damage > 0)
		{
			const URiotBodyComponent::EHurt Hurt = Body->ApplyDamage(Damage, Mine);
			if (Hurt == URiotBodyComponent::EHurt::Ignored) { continue; }
			bHit = true;
			bDowned |= Hurt == URiotBodyComponent::EHurt::Downed;
			At = To;
		}
		const ARiotCharacter* Person = Cast<ARiotCharacter>(Body->GetOwner());
		if (!Person) { continue; }
		if (Damage > 0) { Person->GetWeapon()->NotifyHurt(From); }
		if (!Body->IsAlive()) { continue; }
		riot::AbilityState& Theirs = Person->GetWeapon()->GetCombat().abilities;
		if (Extra.slow_time > 0.0) { Theirs.slow(Extra.slow_time, Extra.slow_scale); }
		if (bShock && Extra.shock_silence > 0.0) { Theirs.silence(Extra.shock_silence); }
		if (bShock && Extra.shock_push > 0.0) { Person->GetRiotMovement()->Push((To - From).GetSafeNormal2D() * Extra.shock_push * RiotUnits::CmPerMeter + FVector(0.0, 0.0, Extra.shock_lift * RiotUnits::CmPerMeter)); }
	}
	if (bHit) { ClientReport(bDowned, false, At); }
}

void URiotWeaponComponent::ShowShock(const riot::AbilitySettings& Ability) const
{
	if (Ability.extra.shock_radius <= 0.0 || IsRunningDedicatedServer()) { return; }
	const FLinearColor Color = FLinearColor(FColor::FromHex(UTF8_TO_TCHAR(Ability.glow_color.c_str()))) * 2.0f;
	const FVector Feet = GetCharacter()->GetRiotMovement()->GetFeet() + FVector(0.0, 0.0, ShockHeight);
	for (int32 i = 0; i < ShockPuffs; ++i)
	{
		const FVector Way = FRotator(0.0, 360.0 * i / ShockPuffs, 0.0).Vector();
		GetEffects()->Puff(Feet + Way * 40.0, Way * Ability.extra.shock_radius * RiotUnits::CmPerMeter / ShockTime, ShockSize, Color, ShockTime);
	}
}

void URiotWeaponComponent::UpdateFields(double DeltaTime)
{
	const riot::CharacterSettings& Who = GetCharacter()->GetBody()->GetCharacterSettings();
	for (int32 Slot = 0; Slot < 2; ++Slot)
	{
		const riot::AbilitySettings& Ability = Data().abilities.at(Slot == 0 ? Who.skill : Who.ult);
		const bool bActive = GetOwner()->GetLocalRole() == ROLE_SimulatedProxy ? (GetCharacter()->GetBody()->GetShownEffects() >> Slot & 1) != 0 : GetCombat().abilities.is_active(static_cast<riot::AbilitySlot>(Slot));
		if (!bActive || Ability.extra.field_radius <= 0.0) { continue; }
		if (GetOwner()->HasAuthority())
		{
			// 更新が遅れても、効く回数は時間で決まる。
			for (FieldWait += DeltaTime; FieldWait >= Ability.extra.field_interval; FieldWait -= Ability.extra.field_interval) { AffectAround(Ability.extra, false); }
		}
		if (IsRunningDedicatedServer()) { continue; }
		// 縁から中心へ吸い込まれる粒で、範囲を示す。
		const FLinearColor Color(FColor::FromHex(UTF8_TO_TCHAR(Ability.glow_color.c_str())));
		const FVector Feet = GetCharacter()->GetRiotMovement()->GetFeet();
		for (FieldShowWait -= DeltaTime; FieldShowWait <= 0.0; FieldShowWait += FieldShowTime)
		{
			const FVector Way = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector();
			GetEffects()->Puff(Feet + Way * Ability.extra.field_radius * RiotUnits::CmPerMeter + FVector(0.0, 0.0, FMath::FRandRange(5.0, 60.0)), Way * -260.0, FMath::FRandRange(0.05, 0.13), Color * 2.0f, 0.7);
		}
	}
}

void URiotWeaponComponent::MulticastAbility_Implementation(uint8 Slot)
{
	if (!IsLocal() && !IsRunningDedicatedServer() && Slot < 2)
	{
		const riot::AbilitySettings& Ability = GetCombat().abilities.settings(static_cast<riot::AbilitySlot>(Slot));
		GetEffects()->PlayAt(Ability.use_sound, GetOwner()->GetActorLocation());
		ShowShock(Ability);
	}
}

TOptional<riot::Pose> URiotWeaponComponent::SeenPose(const URiotBodyComponent& Body, double ViewTime) const
{
	// 撃った本人の体は巻き戻さない。参加者の画面では、映している体をそのまま調べる。
	const bool bRewind = GetOwner()->HasAuthority() && Body.GetOwner() != GetOwner();
	const TOptional<riot::Pose> Pose = bRewind ? Body.PoseAt(ViewTime) : TOptional<riot::Pose>(Body.CurrentPose());
	// 撃った時刻と今で命が違えば当てない。
	return Pose && Body.IsAlive() && !(GetOwner()->HasAuthority() && Pose->life != Body.GetLife()) ? Pose : TOptional<riot::Pose>();
}

bool URiotWeaponComponent::CheckDashHit(const riot::motion::MoveState& Move, double ViewTime, bool bReplay)
{
	const riot::AbilitySettings& Ability = GetCombat().abilities.settings(static_cast<riot::AbilitySlot>(Move.dash_slot));
	if (Ability.hit_damage <= 0)
	{
		return false;
	}
	const riot::Vec3 Center = RiotUnits::ToCore(GetOwner()->GetActorLocation());
	const double Time = riot::rewind_time(ViewTime, GetWorld()->GetTimeSeconds(), Data().net.max_rewind);
	URiotBodyComponent* Best = nullptr;
	double Nearest = TNumericLimits<double>::Max();
	for (URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		const TOptional<riot::Pose> Pose = Body->GetOwner() == GetOwner() ? TOptional<riot::Pose>() : SeenPose(*Body, Time);
		if (!Pose || Body->GetProtectedLeft() > 0.0)
		{
			continue;
		}
		const riot::Vec3 Offset = Pose->position + riot::Vec3{0.0, 0.0, Pose->height * 0.5} - Center;
		if (Offset.length() < Nearest && riot::motion::dash_reaches(Move, Offset, Ability.hit_reach))
		{
			Nearest = Offset.length();
			Best = Body;
		}
	}
	if (!Best || bReplay || !GetOwner()->HasAuthority())
	{
		return Best != nullptr;
	}
	const URiotBodyComponent::EHurt Hurt = Best->ApplyDamage(Ability.hit_damage, GetCharacter()->GetBody());
	if (Hurt == URiotBodyComponent::EHurt::Ignored)
	{
		return false;
	}
	const bool bDowned = Hurt == URiotBodyComponent::EHurt::Downed;
	if (const ARiotCharacter* Victim = Cast<ARiotCharacter>(Best->GetOwner()))
	{
		Victim->GetWeapon()->NotifyHurt(GetOwner()->GetActorLocation());
		if (Ability.hit_push > 0.0 && !bDowned)
		{
			Victim->GetRiotMovement()->Push(RiotUnits::ToUnreal(Move.dash_velocity.normalized() * Ability.hit_push + riot::Vec3{0.0, 0.0, Ability.hit_lift}));
		}
	}
	ClientReport(bDowned, false, Best->GetOwner()->GetActorLocation());
	return true;
}

URiotWeaponComponent::FShotHit URiotWeaponComponent::Resolve(const riot::Vec3& From, const riot::Vec3& To, bool bIncludeSelf, double ViewTime, TConstArrayView<int32> Skip, bool bThrough) const
{
	FShotHit Result;
	double Nearest = (To - From).length();
	if (Nearest <= 0.0)
	{
		return Result;
	}
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotShot), true);
	FHitResult Wall;
	const TArray<TObjectPtr<ARiotDeployable>>& Things = GetWorld()->GetSubsystem<URiotWorld>()->Deployables;
	for (int32 i = 0; bThrough && i < Things.Num(); ++i)
	{
		if (Skip.Contains(FirstDeployable + i) || !Things[i]->ActorLineTraceSingle(Wall, RiotUnits::ToUnreal(From), RiotUnits::ToUnreal(To), ECC_Visibility, Params)) { continue; }
		const riot::Vec3 At = RiotUnits::ToCore(Wall.ImpactPoint);
		if ((At - From).length() >= Nearest) { continue; }
		Nearest = (At - From).length();
		Result = {true, At, RiotUnits::DirectionToCore(Wall.ImpactNormal), true, FirstDeployable + i, false};
	}
	if (!bThrough && GetWorld()->LineTraceSingleByChannel(Wall, RiotUnits::ToUnreal(From), RiotUnits::ToUnreal(To), ECC_Visibility, Params))
	{
		Result.hit = true;
		Result.position = RiotUnits::ToCore(Wall.ImpactPoint);
		Result.normal = RiotUnits::DirectionToCore(Wall.ImpactNormal);
		Nearest = (Result.position - From).length();
		// 技で置いた物には、壁と違って弾が跳ね返らない。
		const ARiotDeployable* Thing = Cast<ARiotDeployable>(Wall.GetActor());
		const int32 Index = Thing ? GetWorld()->GetSubsystem<URiotWorld>()->Deployables.IndexOfByKey(Thing) : INDEX_NONE;
		if (Index != INDEX_NONE)
		{
			Result.body = true;
			Result.target = FirstDeployable + Index;
		}
	}
	const riot::Vec3 Direction = (To - From).normalized();
	const TArray<TObjectPtr<URiotBodyComponent>>& Bodies = GetWorld()->GetSubsystem<URiotWorld>()->Bodies;
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		const URiotBodyComponent* Body = Bodies[i];
		const bool bSelf = Body->GetOwner() == GetOwner();
		if ((bSelf && !bIncludeSelf) || Skip.Contains(i))
		{
			continue;
		}
		const TOptional<riot::Pose> Pose = SeenPose(*Body, ViewTime);
		if (!Pose)
		{
			continue;
		}
		if (const std::optional<riot::BodyHit> Hit = riot::hit_body(From, Direction, Nearest, *Pose, Body->Shape))
		{
			Nearest = Hit->distance;
			Result = {true, From + Direction * Hit->distance, -Direction, true, i, Hit->weak};
		}
	}
	return Result;
}

void URiotWeaponComponent::SparkWalls(const FVector& From, const FVector& To) const
{
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotSparks), true);
	const FVector Way = (To - From).GetSafeNormal();
	FVector At = From;
	FHitResult Wall;
	for (int32 Step = 0, Shown = 0; Step < SparkSteps && Shown < SparkMost && ((To - At) | Way) > 0.0 && GetWorld()->LineTraceSingleByChannel(Wall, At, To, ECC_Visibility, Params); ++Step)
	{
		// 壁の中から調べ始めたら、抜けるまで進む。
		if (!Wall.bStartPenetrating)
		{
			At = Wall.ImpactPoint;
			GetEffects()->Sparks(At, Wall.ImpactNormal, WallColor);
			++Shown;
		}
		At += Way * SparkStride;
	}
}

void URiotWeaponComponent::Shoot(const riot::WeaponSettings& Gun, int32 GunIndex, const riot::Vec3& Eye, const riot::Vec3& Aim, double ViewTime)
{
	const int32 Shot = GetCombat().loadout.held().shots_fired;
	const double AimAmount = GetCombat().aim_amount();
	if (IsLocal())
	{
		++LocalShots;
		ShowShot(Gun, Shot, AimAmount, Eye, Aim);
		const riot::Recoil::Turn Turn = Recoil.kick(Gun, Shot, AimAmount);
		AController* Controller = GetCharacter()->GetController();
		FRotator View = Controller->GetControlRotation().GetNormalized();
		const double Limit = Data().player.max_pitch;
		View.Pitch = FMath::Clamp(View.Pitch + Turn.pitch, -Limit, Limit);
		View.Yaw += Turn.yaw;
		Controller->SetControlRotation(View);
		Kick = FMath::Lerp(1.0, Gun.ads_recoil_multiplier, AimAmount);
		Flash = 1.0;
		CycleLeft = Gun.cycle_sound.empty() ? -1.0 : Gun.cycle_delay;
		RackLeft = -1.0;
		if (!Gun.eject_on_cycle)
		{
			EjectCasing(Gun);
		}
	}
	const bool bFlies = !Gun.projectile.empty();
	if (bFlies) { LaunchFrom(Gun, Shot, AimAmount, Eye, Aim); }
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	GetCharacter()->GetBody()->EndProtection();
	MulticastShot(static_cast<uint8>(GunIndex), Shot, static_cast<uint8>(FMath::RoundToInt(AimAmount * 255.0)), RiotUnits::ToUnreal(Eye), RiotUnits::DirectionToUnreal(Aim));
	if (bFlies)
	{
		// 当たりは、飛んでいる弾が決める。
		return;
	}

	const double Time = riot::rewind_time(ViewTime, GetWorld()->GetTimeSeconds(), Data().net.max_rewind);
	const double Spread = riot::ballistics::spread_at(Gun, AimAmount);
	// 突き抜ける弾: 壁は調べず、当たった人と置いた物を除いて、同じ弾道をもう一度調べる。
	TArray<int32> Pierced;
	const auto Find = [&](const riot::Vec3& From, const riot::Vec3& To, bool bBounced) { return Resolve(From, To, bBounced && Gun.hits_self_after_bounce, Time, Pierced, Gun.trigger.pierces); };
	const TArray<TObjectPtr<URiotBodyComponent>>& Bodies = GetWorld()->GetSubsystem<URiotWorld>()->Bodies;
	bool bHit = false, bDowned = false, bWeak = false;
	FVector At = FVector::ZeroVector;
	// 突き抜けた防壁が壊れると番号がずれるので、元の並びを写しておく。
	const TArray<TObjectPtr<ARiotDeployable>> Things = GetWorld()->GetSubsystem<URiotWorld>()->Deployables;
	for (int32 Pellet = 0; Pellet < Gun.pellets; ++Pellet)
	{
		const riot::Vec3 Direction = riot::ballistics::spread_direction(Aim, Spread, riot::ballistics::seed_for(Shot, Pellet));
		Pierced.Reset();
		std::vector<riot::ballistics::Segment> Path = riot::ballistics::trace(Find, Eye, Direction, Gun.max_range, Gun.bounces);
		// 先に全部の当たりを決めてから、ダメージを入れる。
		while (Gun.trigger.pierces && Path.back().hit.body)
		{
			Pierced.Add(Path.back().hit.target);
			for (const riot::ballistics::Segment& Next : riot::ballistics::trace(Find, Eye, Direction, Gun.max_range, Gun.bounces)) { Path.push_back(Next); }
		}
		for (size_t i = 0; i < Path.size(); ++i)
		{
			const riot::ballistics::Segment Segment = Path[i];
			if (!Segment.hit.body)
			{
				continue;
			}
			// 跳ね返って戻った弾は、頭に当たっても胴の威力にする。目の高さから撃つので、正面の壁で必ず自分の頭に返る。
			const bool bOwn = Segment.hit.target < FirstDeployable && Bodies[Segment.hit.target]->GetOwner() == GetOwner();
			const int32 Damage = riot::ballistics::shot_damage(Gun, Segment.distance, Segment.hit.weak && !bOwn);
			if (Segment.hit.target >= FirstDeployable)
			{
				// 突き抜ける弾の番号は、ダメージを入れる前の並びのもの。
				ARiotDeployable* Thing = Gun.trigger.pierces ? Things[Segment.hit.target - FirstDeployable].Get() : DeployableAt(Segment.hit.target);
				const ARiotDeployable::EHurt Hurt = Thing ? Thing->Hurt(Damage, GetOwner()) : ARiotDeployable::EHurt::Ignored;
				if (Hurt != ARiotDeployable::EHurt::Ignored)
				{
					bHit = true;
					bDowned |= Hurt == ARiotDeployable::EHurt::Broke;
					At = RiotUnits::ToUnreal(Segment.hit.position);
				}
				continue;
			}
			URiotBodyComponent* Body = Bodies[Segment.hit.target];
			const URiotBodyComponent::EHurt Hurt = Body->ApplyDamage(Damage, GetCharacter()->GetBody());
			if (Hurt == URiotBodyComponent::EHurt::Ignored)
			{
				continue;
			}
			const bool bDownedNow = Hurt == URiotBodyComponent::EHurt::Downed;
			if (const ARiotCharacter* Victim = Cast<ARiotCharacter>(Body->GetOwner()))
			{
				Victim->GetWeapon()->NotifyHurt(RiotUnits::ToUnreal(Segment.from));
			}
			// 跳ね返った弾が自分に当たったときは、当てた印を出さない (痛い音だけ)。
			if (Body->GetOwner() != GetOwner())
			{
				bHit = true;
				bDowned |= bDownedNow;
				bWeak |= Segment.hit.weak;
				At = RiotUnits::ToUnreal(Segment.hit.position);
			}
		}
	}
	if (bHit)
	{
		// 部屋を立てた人自身なら、その場で実行される。
		ClientReport(bDowned, bWeak, At);
	}
}

ARiotDeployable* URiotWeaponComponent::DeployableAt(int32 Target) const
{
	const TArray<TObjectPtr<ARiotDeployable>>& All = GetWorld()->GetSubsystem<URiotWorld>()->Deployables;
	return All.IsValidIndex(Target - FirstDeployable) ? All[Target - FirstDeployable].Get() : nullptr;
}

void URiotWeaponComponent::SwingFists(riot::Melee Kind, const riot::Vec3& Eye, const riot::Vec3& Aim, double ViewTime)
{
	const bool bKick = Kind == riot::Melee::Kick;
	if (IsLocal())
	{
		Swing = 1.0;
		SwingKind = Kind;
		ShowSwing(Kind, RiotUnits::ToUnreal(Eye));
	}
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	GetCharacter()->GetBody()->EndProtection();
	MulticastSwing(static_cast<uint8>(Kind));
	const riot::FistSettings& Fists = Data().fists;
	const double Time = riot::rewind_time(ViewTime, GetWorld()->GetTimeSeconds(), Data().net.max_rewind);
	// 刀を抜いている間は、届く距離と威力が上がる。
	const riot::AbilitySettings* Blade = GetCombat().abilities.blade();
	const double Reach = (bKick ? Fists.kick_range : Fists.punch_range) * (Blade ? Blade->melee_range_multiplier : 1.0);
	const int32 Damage = FMath::RoundToInt32((bKick ? Fists.kick_damage : Fists.punch_damage) * (Blade ? Blade->melee_damage_multiplier : 1.0));
	const FShotHit Hit = Resolve(Eye, Eye + Aim * Reach, false, Time);
	if (!Hit.body)
	{
		return;
	}
	if (ARiotDeployable* Thing = DeployableAt(Hit.target))
	{
		const ARiotDeployable::EHurt Hurt = Thing->Hurt(Damage, GetOwner());
		if (Hurt != ARiotDeployable::EHurt::Ignored) { ClientReport(Hurt == ARiotDeployable::EHurt::Broke, false, RiotUnits::ToUnreal(Hit.position)); }
		return;
	}
	URiotBodyComponent* Body = GetWorld()->GetSubsystem<URiotWorld>()->Bodies[Hit.target];
	const URiotBodyComponent::EHurt Hurt = Body->ApplyDamage(Damage, GetCharacter()->GetBody());
	if (Hurt == URiotBodyComponent::EHurt::Ignored)
	{
		return;
	}
	const bool bDowned = Hurt == URiotBodyComponent::EHurt::Downed;
	if (const ARiotCharacter* Victim = Cast<ARiotCharacter>(Body->GetOwner()))
	{
		Victim->GetWeapon()->NotifyHurt(RiotUnits::ToUnreal(Eye));
		if (bKick && !bDowned)
		{
			const riot::Vec3 Away = riot::Vec3{Aim.x, Aim.y, 0.0}.normalized() * Fists.kick_push;
			Victim->GetRiotMovement()->Push(RiotUnits::ToUnreal(Away + riot::Vec3{0.0, 0.0, Fists.kick_lift}));
		}
	}
	ClientReport(bDowned, false, RiotUnits::ToUnreal(Hit.position));
}

void URiotWeaponComponent::ClientReport_Implementation(bool bDowned, bool bWeak, FVector_NetQuantize10 At)
{
	++ConfirmedHits;
	if (!IsLocal())
	{
		return;
	}
	URiotEffects* Effects = GetEffects();
	Mark = bDowned ? EMark::Down : bWeak ? EMark::Weak : EMark::Hit;
	MarkLeft = MarkTime;
	if (bWeak)
	{
		Effects->Play("headshot");
	}
	if (bDowned)
	{
		Effects->Play("down");
	}
	else if (!bWeak)
	{
		Effects->Play("hit");
	}
	Effects->Sparks(At, (GetCharacter()->GetPawnViewLocation() - At).GetSafeNormal(), bWeak ? WeakColor : HitColor);
}

void URiotWeaponComponent::ServerSwapGun_Implementation()
{
	if (ARiotGameMode* Mode = GetWorld()->GetAuthGameMode<ARiotGameMode>()) { Mode->SwapGun(*GetCharacter()); }
}

void URiotWeaponComponent::ClientPicked_Implementation(bool bGun)
{
	if (IsLocal()) { GetEffects()->Play(bGun ? "reload_end" : "shell_in"); }
}

void URiotWeaponComponent::NotifyHurt(const FVector& From)
{
	if (ARiotBotController* Bot = Cast<ARiotBotController>(GetCharacter()->GetController())) { Bot->Hurt(From); }
	ClientHurt(From);
}

void URiotWeaponComponent::ClientHurt_Implementation(FVector_NetQuantize10 From)
{
	// 通信なしで遊ぶときは、ボットの体の分もここへ来る。
	if (!IsLocal())
	{
		return;
	}
	++HurtCount;
	HurtLeft = HurtTime;
	HurtFrom = From;
	GetEffects()->Play("player_hurt");
}

void URiotWeaponComponent::ShowShot(const riot::WeaponSettings& Gun, int32 Shot, double AimAmount, const riot::Vec3& Eye, const riot::Vec3& Aim)
{
	if (IsRunningDedicatedServer())
	{
		return;
	}
	URiotEffects* Effects = GetEffects();
	const bool bLocal = IsLocal();
	if (bLocal)
	{
		Effects->Play(Gun.shoot_sound);
	}
	else
	{
		Effects->PlayAt(Gun.shoot_sound, RiotUnits::ToUnreal(Eye));
	}
	if (!Gun.projectile.empty())
	{
		return;
	}
	const double Spread = riot::ballistics::spread_at(Gun, AimAmount);
	const double Now = GetWorld()->GetTimeSeconds();
	// 突き抜ける弾の光の筋は、何にも止まらず、届く距離の端まで伸ばす。
	const auto Find = [&](const riot::Vec3& From, const riot::Vec3& To, bool) { return Gun.trigger.pierces ? FShotHit() : Resolve(From, To, false, Now); };
	const FLinearColor BeamColor(FColor::FromHex(UTF8_TO_TCHAR(Gun.beam_color.c_str())));
	bool bWall = false, bBody = false;
	for (int32 Pellet = 0; Pellet < Gun.pellets; ++Pellet)
	{
		const riot::Vec3 Direction = riot::ballistics::spread_direction(Aim, Spread, riot::ballistics::seed_for(Shot, Pellet));
		const std::vector<riot::ballistics::Segment> Path = riot::ballistics::trace(Find, Eye, Direction, Gun.max_range, Gun.bounces);
		for (size_t i = 0; i < Path.size(); ++i)
		{
			const riot::ballistics::Segment& Segment = Path[i];
			const FVector To = RiotUnits::ToUnreal(Segment.to);
			if (Gun.show_beam)
			{
				riot::Vec3 Start = Segment.from;
				if (i == 0)
				{
					// 最初の区間は、目ではなく銃口のあたりから出す。
					const riot::Vec3 Right = riot::Vec3{0.0, 0.0, 1.0}.cross(Direction).normalized();
					const riot::Vec3 Up = Direction.cross(Right);
					Start = Start + Direction * MuzzleAhead + (Right * MuzzleSide * (URiotUser::Get().GetSettings().left_handed ? -1.0 : 1.0) - Up * MuzzleDrop) * (1.0 - AimAmount);
				}
				if (Gun.trigger.pierces) { SparkWalls(RiotUnits::ToUnreal(Eye), To); }
				Effects->Beam(RiotUnits::ToUnreal(Start), To, BeamColor, Gun.beam_width, Gun.beam_time);
			}
			// 突き抜けた防壁と砲台も、手元で光らせる。
			for (ARiotDeployable* Thing : GetWorld()->GetSubsystem<URiotWorld>()->Deployables)
			{
				FHitResult Passed;
				if (bLocal && Gun.trigger.pierces && Thing->ActorLineTraceSingle(Passed, RiotUnits::ToUnreal(Segment.from), To, ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(RiotPassed), true))) { Thing->ShowHit(); }
			}
			if (Segment.hit.body)
			{
				// 体に当たった印と音は、部屋の知らせで出す。置いた物は、その場で光らせる。
				ARiotDeployable* Thing = DeployableAt(Segment.hit.target);
				const bool bSafe = Thing && !Thing->IsBreakableBy(GetOwner());
				bBody |= !bSafe;
				bWall |= bSafe;
				if (Thing && bLocal) { Thing->ShowHit(); }
			}
			else if (Segment.hit.hit)
			{
				bWall = true;
				Effects->Sparks(To, RiotUnits::DirectionToUnreal(Segment.hit.normal), WallColor);
				if (i + 1 < Path.size())
				{
					Effects->PlayAt(Gun.bounce_sound, To);
				}
			}
		}
	}
	if (bLocal && bWall && !bBody)
	{
		Effects->Play("wall");
	}
}

void URiotWeaponComponent::EjectCasing(const riot::WeaponSettings& Gun)
{
	// 熱で撃つ銃と未来の銃 (光の筋、刃) は薬莢を出さない。
	if (Gun.uses_heat() || Gun.uses_spin() || Gun.show_beam || !Gun.projectile.empty())
	{
		return;
	}
	const FRotationMatrix View(GetCharacter()->GetViewRotation());
	const FVector Right = View.GetUnitAxis(EAxis::Y), Up = View.GetUnitAxis(EAxis::Z);
	const FVector At = GetCharacter()->GetPawnViewLocation() + View.GetUnitAxis(EAxis::X) * 38.0 + (Right * 10.0 - Up * 9.0) * (1.0 - GetCombat().aim_amount() * 0.6);
	GetEffects()->Casing(At, GetOwner()->GetVelocity() + Right * FMath::FRandRange(120.0, 180.0) + Up * FMath::FRandRange(130.0, 190.0), Gun.reload_one_by_one);
}

void URiotWeaponComponent::ShowSwing(riot::Melee Kind, const FVector& At)
{
	const riot::FistSettings& Fists = Data().fists;
	const std::string& Sound = Kind == riot::Melee::Kick ? Fists.kick_sound : Fists.punch_sound;
	if (IsLocal())
	{
		GetEffects()->Play(Sound);
	}
	else
	{
		GetEffects()->PlayAt(Sound, At);
	}
}

void URiotWeaponComponent::MulticastShot_Implementation(uint8 GunIndex, int32 Shot, uint8 AimAmount, FVector_NetQuantize10 Eye, FVector_NetQuantizeNormal Aim)
{
	const std::vector<std::string>& Names = Data().versus.weapons;
	if (IsLocal() || GunIndex >= Names.size())
	{
		return;
	}
	const riot::WeaponSettings& Gun = Data().weapons.at(Names[GunIndex]);
	ShowShot(Gun, Shot, AimAmount / 255.0, RiotUnits::ToCore(Eye), RiotUnits::DirectionToCore(Aim));
	if (!Gun.projectile.empty() && !GetOwner()->HasAuthority()) { LaunchFrom(Gun, Shot, AimAmount / 255.0, RiotUnits::ToCore(Eye), RiotUnits::DirectionToCore(Aim)); }
	if (Gun.uses_spin())
	{
		// 次の知らせが、刃の止まった時の連射の間隔より遅れたら、押すのをやめたとみなす。
		RemoteSpinGun = &Gun;
		RemoteSpinLeft = 1.0 / (Gun.shots_per_second * Gun.spin_start_rate) + RemoteSpinSlack;
	}
}

void URiotWeaponComponent::MulticastSwing_Implementation(uint8 Kind)
{
	if (!IsLocal())
	{
		ShowSwing(static_cast<riot::Melee>(Kind), GetOwner()->GetActorLocation());
		GetCharacter()->GetBody()->ShowSwing(static_cast<riot::Melee>(Kind) == riot::Melee::Kick);
	}
}

void URiotWeaponComponent::PlayLocalEvents(const riot::CombatEvents& Events)
{
	URiotEffects* Effects = GetEffects();
	const riot::WeaponSettings& Gun = GetCombat().loadout.held().get_settings();
	if (Events.drew)
	{
		Effects->Play("reload_end");
		CycleLeft = RackLeft = -1.0;
	}
	if (Events.empty)
	{
		Effects->Play("empty");
	}
	if (Events.overheated)
	{
		Effects->Play(Gun.overheat_sound);
	}
	if (Events.reload_started && Gun.mag_out_sound.empty())
	{
		Effects->Play("reload_start");
	}
	if (Events.reload_finished)
	{
		// 弾倉の銃が遊底を引く音は、手の動きに合わせて UpdateReloadSounds で鳴らす。
		if (GetCombat().is_reload_from_empty() && !Gun.rack_sound.empty())
		{
			if (Gun.reload_one_by_one) { RackLeft = PumpAfterLoad; }
		}
		else if (Gun.mag_in_sound.empty())
		{
			Effects->Play("reload_end");
		}
	}
}

void URiotWeaponComponent::UpdateReloadSounds()
{
	const riot::Loadout& Loadout = GetCombat().loadout;
	const riot::WeaponState& State = Loadout.held();
	const riot::WeaponSettings& Gun = State.get_settings();
	const double Progress = State.reload_progress();
	if (Loadout.hand == LastSlot && Gun.reload_one_by_one && State.ammo > LastAmmo)
	{
		GetEffects()->Play(Gun.mag_in_sound);
	}
	if (!Gun.reload_one_by_one && State.is_reloading())
	{
		const riot::GunMotionSettings& Motion = *GetMotion();
		const bool bEmpty = GetCombat().is_reload_from_empty();
		const double Before = riot::reload_clock(Motion, LastReloadProgress, bEmpty), Now = riot::reload_clock(Motion, Progress, bEmpty);
		const auto Passed = [&](riot::ReloadBeat Beat) { return riot::reload_passed(Motion, Beat, Before, Now, bEmpty); };
		if (Passed(riot::ReloadBeat::MagOut)) { GetEffects()->Play(Gun.mag_out_sound); }
		if (Passed(riot::ReloadBeat::MagIn)) { GetEffects()->Play(Gun.mag_in_sound); }
		if (Passed(riot::ReloadBeat::BoltPull)) { GetEffects()->Play(Gun.rack_sound); }
	}
	LastReloadProgress = Progress;
	LastAmmo = State.ammo;
	LastSlot = Loadout.hand;
}

void URiotWeaponComponent::UpdateSpinSound(double DeltaTime)
{
	// 自分の銃と、部屋で動かしている人の銃は、状態の速さを使う。参加者の画面の他の人は、届いた知らせから見積もる。
	const riot::WeaponSettings* Gun = nullptr;
	double Spin = 0.0;
	const riot::WeaponState& State = GetCombat().loadout.held();
	if (GetOwner()->GetLocalRole() != ROLE_SimulatedProxy)
	{
		if (State.get_settings().uses_spin())
		{
			Gun = &State.get_settings();
			Spin = State.spin;
		}
	}
	else if (RemoteSpinGun)
	{
		RemoteSpinLeft -= DeltaTime;
		const double Change = RemoteSpinLeft > 0.0 ? DeltaTime / RemoteSpinGun->spin_up_time : -DeltaTime / RemoteSpinGun->spin_down_time;
		RemoteSpin = FMath::Clamp(RemoteSpin + Change, 0.0, 1.0);
		Gun = RemoteSpinGun;
		Spin = RemoteSpin;
	}
	if (!Gun || Spin <= SpinSilent)
	{
		if (SpinAudio && SpinAudio->IsPlaying()) { SpinAudio->Stop(); }
		return;
	}
	if (!SpinAudio)
	{
		SpinAudio = NewObject<UAudioComponent>(GetOwner());
		SpinAudio->SetupAttachment(GetOwner()->GetRootComponent());
		SpinAudio->bAutoActivate = false;
		SpinAudio->bAllowSpatialization = !IsLocal();
		SpinAudio->AttenuationSettings = IsLocal() ? nullptr : GetEffects()->GetAttenuation();
		SpinAudio->SetSound(GetEffects()->FindSound(Gun->spin_sound));
		SpinAudio->RegisterComponent();
	}
	SpinAudio->SetPitchMultiplier(static_cast<float>(FMath::Lerp(Gun->spin_sound_pitch_min, 1.0, Spin)));
	SpinAudio->SetVolumeMultiplier(URiotEffects::GetVolume() * FMath::Pow(10.0f, static_cast<float>(FMath::Lerp(Gun->spin_sound_quiet_db, 0.0, Spin)) / 20.0f));
	if (!SpinAudio->IsPlaying())
	{
		SpinAudio->Play();
	}
}

void URiotWeaponComponent::UpdateChargeSound()
{
	const URiotBodyComponent* Body = GetCharacter()->GetBody();
	const riot::Loadout& Loadout = GetCombat().loadout;
	const bool bProxy = GetOwner()->GetLocalRole() == ROLE_SimulatedProxy;
	const bool bCharging = Body->IsAlive() && (bProxy ? Body->IsShownCharging() : !Loadout.is_holstered() && Loadout.held().charge > 0.0);
	if (!bCharging)
	{
		if (ChargeAudio && ChargeAudio->IsPlaying()) { ChargeAudio->Stop(); }
		return;
	}
	if (ChargeAudio && ChargeAudio->IsPlaying()) { return; }
	const std::string Sound = bProxy ? Body->ShownGunSettings().trigger.charge_sound : Loadout.held().get_settings().trigger.charge_sound;
	if (!ChargeAudio)
	{
		ChargeAudio = NewObject<UAudioComponent>(GetOwner());
		ChargeAudio->SetupAttachment(GetOwner()->GetRootComponent());
		ChargeAudio->bAutoActivate = false;
		ChargeAudio->bAllowSpatialization = !IsLocal();
		ChargeAudio->AttenuationSettings = IsLocal() ? nullptr : GetEffects()->GetAttenuation();
		ChargeAudio->RegisterComponent();
	}
	ChargeAudio->SetSound(GetEffects()->FindSound(Sound));
	ChargeAudio->SetVolumeMultiplier(URiotEffects::GetVolume());
	ChargeAudio->Play();
}

void URiotWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner()->HasAuthority() && !IsLocal())
	{
		// 与えたダメージの分は部屋しか知らない。切り捨てて送り、手元だけが先に使えると思わないようにする。
		const riot::AbilityState& Abilities = GetCombat().abilities;
		UltSent.Charge = static_cast<uint16>(FMath::FloorToInt32(Abilities.ult_charge * ChargeSteps));
		UltSent.Uses = static_cast<uint8>(Abilities.ult_uses);
	}
	UpdateFields(DeltaTime);
	if (IsRunningDedicatedServer())
	{
		return;
	}
	UpdateSpinSound(DeltaTime);
	UpdateChargeSound();
	if (!IsLocal())
	{
		return;
	}
	if (bUltWaiting) { OnRep_Ult(); }
	MarkLeft = FMath::Max(MarkLeft - DeltaTime, 0.0);
	HurtLeft = FMath::Max(HurtLeft - DeltaTime, 0.0);
	Kick *= FMath::Exp(-DeltaTime / KickRecovery);
	Flash = FMath::Max(Flash - DeltaTime / FlashTime, 0.0);
	Swing = FMath::Max(Swing - DeltaTime / SwingTime, 0.0);
	const riot::WeaponSettings& Gun = GetCombat().loadout.held().get_settings();
	CycleShow = FMath::Max(CycleShow - DeltaTime / FMath::Max(Gun.cycle_show_time, 0.01), 0.0);
	if (CycleLeft >= 0.0)
	{
		CycleLeft -= DeltaTime;
		if (CycleLeft < 0.0)
		{
			// ポンプやボルトを引く。散弾銃と狙撃銃は、ここで薬莢が飛ぶ。
			CycleShow = 1.0;
			GetEffects()->Play(Gun.cycle_sound);
			if (Gun.eject_on_cycle)
			{
				EjectCasing(Gun);
			}
		}
	}
	if (RackLeft >= 0.0)
	{
		RackLeft -= DeltaTime;
		if (RackLeft < 0.0)
		{
			CycleShow = 1.0;
			GetEffects()->Play(Gun.rack_sound);
		}
	}
	UpdateReloadSounds();
}

void URiotWeaponComponent::OnRep_Ult()
{
	// 使ったことがまだ部屋に届いていなければ、使う前の量。満タンのままだと次が届かないので、捨てずに合うまで待つ。
	riot::AbilityState& Abilities = GetCombat().abilities;
	bUltWaiting = static_cast<uint8>(Abilities.ult_uses) != UltSent.Uses;
	if (!bUltWaiting) { Abilities.ult_charge = UltSent.Charge / ChargeSteps; }
}

void URiotWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(URiotWeaponComponent, UltSent, COND_OwnerOnly);
}

void URiotWeaponComponent::ServerFillUlt_Implementation()
{
#if !UE_BUILD_SHIPPING
	GetCombat().abilities.ult_charge = 1.0;
	GetCombat().abilities.skill_left = 0.0;
#endif
}

void URiotWeaponComponent::ServerNextGun_Implementation()
{
#if !UE_BUILD_SHIPPING
	riot::Combat& State = GetCombat();
	const int32 Count = static_cast<int32>(State.loadout.all().size());
	const auto& Slot = State.loadout.slots[1];
	// 最初の銃 (一覧の先頭) はいつも1つ目の枠にあるので飛ばす。
	int32 Next = Slot ? Slot->gun % (Count - 1) + 1 : 1;
	if (State.loadout.slots[0]->gun == Next) { Next = Next % (Count - 1) + 1; }
	State.equip(1, Next, State.loadout.all()[static_cast<size_t>(Next)]->max_reserve);
#endif
}
