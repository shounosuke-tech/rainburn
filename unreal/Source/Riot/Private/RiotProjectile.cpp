#include "RiotProjectile.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "RiotArt.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotCloud.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"
#include "RiotEffects.h"
#include "RiotMovementComponent.h"
#include "RiotUnits.h"
#include "RiotUser.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"
#include <iterator>

namespace
{
// 見た目の出だしを、目から前、右、下へずらす量 (cm) と、本当の道へ寄せる時間 (秒)
constexpr double MuzzleAhead = 60.0;
constexpr double MuzzleSide = 14.0;
constexpr double MuzzleDrop = 14.0;
constexpr double JoinTime = 0.25;
// 尾の粒の、間隔と残る時間 (秒)、大きさ (m)
constexpr double TrailTime = 0.02;
constexpr double TrailLife = 0.3;
constexpr double TrailSize = 0.05;
// 大きい弾の尾と光は、弾の半径に合わせて大きくする (半径に対する割合、半径 1 m あたりの光)
constexpr double TrailShare = 0.3;
constexpr double SmallLight = 2.0;
constexpr double LightPerMeter = 60.0;
constexpr double LightReach = 300.0;
constexpr double ReachPerMeter = 1600.0;
// 投げた物が回る速さ (度/秒)
constexpr double Tumble = 540.0;
// 参加者の画面で、部屋の知らせを待つ時間 (秒)。先に見せた所とこれ以上ずれていたら、見せ直す (cm)
constexpr double WaitTime = 1.5;
constexpr double SameSpot = 150.0;
// 足元のどの高さから爆風が見えるかを調べるか (m)
constexpr double AnkleHeight = 0.25;

const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
} // namespace

ARiotProjectile::ARiotProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

uint8 ARiotProjectile::KindOf(const std::string& Name)
{
	const auto& All = Data().projectiles;
	return static_cast<uint8>(std::distance(All.begin(), All.find(Name)));
}

const riot::ProjectileSettings* ARiotProjectile::SettingsOf(uint8 Kind)
{
	const auto& All = Data().projectiles;
	return Kind < All.size() ? &std::next(All.begin(), Kind)->second : nullptr;
}

UStaticMesh* ARiotProjectile::MeshOf(uint8 Kind)
{
	const auto& All = Data().projectiles;
	return Kind < All.size() ? RiotArt::Find<UStaticMesh>(TEXT("Gear"), FString(TEXT("shell_")) + UTF8_TO_TCHAR(std::next(All.begin(), Kind)->first.c_str()), TEXT("SM"), TEXT("Body")) : nullptr;
}

ARiotProjectile* ARiotProjectile::Launch(ARiotCharacter& By, uint8 Kind, int32 Id, const riot::Vec3& Eye, const riot::Vec3& Aim)
{
	const riot::ProjectileSettings* Settings = SettingsOf(Kind);
	if (!Settings)
	{
		return nullptr;
	}
	ARiotProjectile* Made = By.GetWorld()->SpawnActorDeferred<ARiotProjectile>(StaticClass(), FTransform(RiotUnits::ToUnreal(Eye)));
	Made->Shooter = &By;
	Made->Kind = Kind;
	Made->Id = Id;
	Made->Flight.Emplace(*Settings, Eye, Aim);
	Made->Color = FLinearColor(FColor::FromHex(UTF8_TO_TCHAR(Settings->color.c_str())));
	Made->FinishSpawning(FTransform(RiotUnits::ToUnreal(Eye)));
	By.GetWorld()->GetSubsystem<URiotWorld>()->Projectiles.Add(Made);
	if (IsRunningDedicatedServer())
	{
		return Made;
	}
	const bool bMine = By.IsLocallyControlled() && By.IsPlayerControlled();
	URiotEffects* Effects = By.GetWorld()->GetSubsystem<URiotEffects>();
	if (bMine) { Effects->Play(Settings->launch_sound); }
	else { Effects->PlayAt(Settings->launch_sound, RiotUnits::ToUnreal(Eye)); }
	const FRotationMatrix View(RiotUnits::DirectionToUnreal(Aim).Rotation());
	const double Side = bMine && URiotUser::Get().GetSettings().left_handed ? -MuzzleSide : MuzzleSide;
	Made->FromMuzzle = View.GetUnitAxis(EAxis::X) * MuzzleAhead + View.GetUnitAxis(EAxis::Y) * Side - View.GetUnitAxis(EAxis::Z) * MuzzleDrop;
	Made->Model = NewObject<UStaticMeshComponent>(Made);
	UStaticMesh* Mesh = MeshOf(Kind);
	Made->Model->SetStaticMesh(Mesh ? Mesh : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")));
	Made->FullScale = Mesh ? 1.0 : Settings->radius * 2.0;
	Made->Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->Model->SetCastShadow(false);
	Made->Model->SetupAttachment(Made->RootComponent);
	Made->Model->RegisterComponent();
	Made->Light = NewObject<UPointLightComponent>(Made);
	Made->Light->SetupAttachment(Made->RootComponent);
	Made->Light->SetIntensityUnits(ELightUnits::Candelas);
	Made->Light->SetIntensity(static_cast<float>(FMath::Max(SmallLight, Settings->radius * LightPerMeter)));
	Made->Light->SetAttenuationRadius(static_cast<float>(FMath::Max(LightReach, Settings->radius * ReachPerMeter)));
	Made->Light->SetLightColor(Made->Color);
	Made->Light->SetCastShadows(false);
	Made->Light->RegisterComponent();
	Made->PlaceModel();
	return Made;
}

void ARiotProjectile::EndPlay(const EEndPlayReason::Type Reason)
{
	if (URiotWorld* World = GetWorld()->GetSubsystem<URiotWorld>()) { World->Projectiles.Remove(this); }
	Super::EndPlay(Reason);
}

riot::FlightHit ARiotProjectile::Touch(const riot::Vec3& From, const riot::Vec3& To) const
{
	const riot::ProjectileSettings& Settings = Flight->get_settings();
	riot::FlightHit Result;
	const double Radius = riot::grown_radius(Settings, Flight->age);
	double Nearest = (To - From).length();
	FHitResult Wall;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotProjectile), false, this);
	if (GetWorld()->SweepSingleByChannel(Wall, RiotUnits::ToUnreal(From), RiotUnits::ToUnreal(To), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(static_cast<float>(Radius * RiotUnits::CmPerMeter)), Params))
	{
		// 始めから埋まっていたら、外へ押し出す。
		Result.position = Wall.bStartPenetrating ? From + RiotUnits::ToCore(Wall.Normal * Wall.PenetrationDepth) : RiotUnits::ToCore(Wall.Location);
		Result.normal = RiotUnits::DirectionToCore(Wall.bStartPenetrating ? Wall.Normal : Wall.ImpactNormal);
		Result.hit = true;
		Nearest = Wall.bStartPenetrating ? 0.0 : (Result.position - From).length();
	}
	// 転がる投げ物は、人には当たらず通り抜ける。
	if (!Settings.burst_on_hit || Nearest <= 0.0)
	{
		return Result;
	}
	const riot::Vec3 Way = (To - From).normalized();
	for (const URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		if (Body->GetOwner() == Shooter.Get()) { continue; }
		const riot::Pose Pose = Body->CurrentPose();
		if (const std::optional<double> Hit = riot::touch_body(From, From + Way * Nearest, Radius, Pose, Body->Shape))
		{
			Nearest = *Hit;
			Result = {true, From + Way * Nearest, -Way};
		}
	}
	return Result;
}

bool ARiotProjectile::Reaches(const FVector& From, const riot::Pose& Pose, const riot::HitShape& Shape) const
{
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotBlast), false, this);
	for (const double Height : {Pose.height * 0.5, AnkleHeight, riot::head_height(Pose.height, Shape)})
	{
		if (!GetWorld()->LineTraceTestByChannel(From, RiotUnits::ToUnreal(Pose.position + riot::Vec3{0.0, 0.0, Height}), ECC_Visibility, Params)) { return true; }
	}
	return false;
}

void ARiotProjectile::Burst()
{
	ARiotCharacter& By = *Shooter;
	const riot::ProjectileSettings& Settings = Flight->get_settings();
	const FVector At = RiotUnits::ToUnreal(Flight->position);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotBlast), false, this);
	URiotWorld* World = GetWorld()->GetSubsystem<URiotWorld>();

	// 壁や砲台を壊す前に、誰に届くかを決める。壊れた壁の後ろの人は守られる。
	struct FVictim { URiotBodyComponent* Body; double Distance; riot::Vec3 Center; };
	TArray<FVictim, TInlineAllocator<8>> Victims;
	for (URiotBodyComponent* Body : World->Bodies)
	{
		if (!Body->IsAlive()) { continue; }
		const riot::Pose Pose = Body->CurrentPose();
		const double Distance = riot::body_distance(Flight->position, Pose, Body->Shape);
		if (riot::blast_share(Settings, Distance) > 0.0 && (Distance <= 0.0 || Reaches(At, Pose, Body->Shape))) { Victims.Add({Body, Distance, Pose.position + riot::Vec3{0.0, 0.0, Pose.height * 0.5}}); }
	}
	struct FThing { ARiotDeployable* Thing; int32 Damage; };
	TArray<FThing, TInlineAllocator<8>> Things;
	for (ARiotDeployable* Thing : World->Deployables)
	{
		const FVector Near = Thing->NearestPoint(At);
		const int32 Damage = FMath::RoundToInt32(Settings.thing_damage * riot::blast_share(Settings, FVector::Dist(At, Near) / RiotUnits::CmPerMeter));
		FHitResult Block;
		if (Damage > 0 && (!GetWorld()->LineTraceSingleByChannel(Block, At, Near, ECC_Visibility, Params) || Block.GetActor() == Thing)) { Things.Add({Thing, Damage}); }
	}

	bool bHit = false, bDowned = false;
	FVector HitAt = At;
	for (const FVictim& Victim : Victims)
	{
		const bool bSelf = Victim.Body->GetOwner() == &By;
		const int32 Damage = FMath::RoundToInt32(riot::blast_damage(Settings, Victim.Distance, bSelf) * Victim.Body->GetCharacterSettings().role.blast_taken_multiplier);
		// 本人に効かない弾。0 で当てると、最低の 1 が減る。
		if (Damage <= 0) { continue; }
		const URiotBodyComponent::EHurt Hurt = Victim.Body->ApplyDamage(Damage, By.GetBody());
		if (Hurt == URiotBodyComponent::EHurt::Ignored) { continue; }
		const bool bDownedNow = Hurt == URiotBodyComponent::EHurt::Downed;
		if (const ARiotCharacter* Person = Cast<ARiotCharacter>(Victim.Body->GetOwner()))
		{
			Person->GetWeapon()->NotifyHurt(At);
			if (!bDownedNow)
			{
				if (Settings.blast_push > 0.0) { Person->GetRiotMovement()->Push(RiotUnits::ToUnreal(riot::blast_push(Settings, Flight->position, Victim.Center, Victim.Distance))); }
				if (Settings.silence_time > 0.0) { Person->GetWeapon()->GetCombat().abilities.silence(Settings.silence_time); }
			}
		}
		if (!bSelf)
		{
			bHit = true;
			bDowned |= bDownedNow;
			HitAt = RiotUnits::ToUnreal(Victim.Center);
		}
	}
	for (const FThing& Item : Things)
	{
		const ARiotDeployable::EHurt Hurt = Item.Thing->Hurt(Item.Damage, &By);
		if (Hurt == ARiotDeployable::EHurt::Ignored) { continue; }
		bHit = true;
		bDowned |= Hurt == ARiotDeployable::EHurt::Broke;
	}
	if (bHit) { By.GetWeapon()->ClientReport(bDowned, false, HitAt); }
	if (Settings.cloud_time > 0.0) { ARiotCloud::Place(By, Kind, At); }
	// この画面の見た目も、この知らせで出して消す。
	By.GetWeapon()->MulticastBurst(Kind, Id, At);
	if (!IsActorBeingDestroyed()) { Destroy(); }
}

void ARiotProjectile::ShowBurst(ARiotCharacter& By, uint8 Kind, int32 Id, const FVector& At)
{
	const riot::ProjectileSettings* Settings = SettingsOf(Kind);
	URiotWorld* World = By.GetWorld()->GetSubsystem<URiotWorld>();
	const TObjectPtr<ARiotProjectile>* Found = World->Projectiles.FindByPredicate([&](const ARiotProjectile* Item) { return Item->Shooter == &By && Item->Id == Id && Item->Kind == Kind; });
	ARiotProjectile* Mine = Found ? Found->Get() : nullptr;
	const bool bShown = Mine && Mine->ShownAt && FVector::Dist(*Mine->ShownAt, At) < SameSpot;
	if (Settings && !bShown && !IsRunningDedicatedServer()) { By.GetWorld()->GetSubsystem<URiotEffects>()->Burst(*Settings, At); }
	if (Mine) { Mine->Destroy(); }
}

void ARiotProjectile::PlaceModel()
{
	const FVector True = RiotUnits::ToUnreal(Flight->position);
	SetActorLocation(True + FromMuzzle * FMath::Square(FMath::Clamp(1.0 - Flight->age / JoinTime, 0.0, 1.0)));
	Model->SetRelativeScale3D(FVector(FullScale * riot::grown_radius(Flight->get_settings(), Flight->age) / Flight->get_settings().radius));
	if (Flight->get_settings().gravity <= 0.0) { Model->SetRelativeRotation(RiotUnits::DirectionToUnreal(Flight->velocity).Rotation()); }
	else if (!Flight->resting) { Model->SetRelativeRotation(FRotator(-Tumble * Flight->age, Id * 70.0, 0.0)); }
}

void ARiotProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Shooter.IsValid())
	{
		Destroy();
		return;
	}
	if (ShownAt)
	{
		WaitLeft -= DeltaSeconds;
		if (WaitLeft <= 0.0) { Destroy(); }
		return;
	}
	const bool bBurst = Flight->advance(DeltaSeconds, [this](const riot::Vec3& From, const riot::Vec3& To) { return Touch(From, To); });
	const bool bReal = Shooter->HasAuthority();
	if (bBurst && bReal)
	{
		Burst();
		return;
	}
	if (!Model)
	{
		return;
	}
	URiotEffects* Effects = GetWorld()->GetSubsystem<URiotEffects>();
	PlaceModel();
	if (bBurst)
	{
		ShownAt = RiotUnits::ToUnreal(Flight->position);
		WaitLeft = WaitTime;
		Model->SetVisibility(false);
		Light->SetVisibility(false);
		Effects->Burst(Flight->get_settings(), *ShownAt);
		return;
	}
	if (HeardBounces != Flight->bounces)
	{
		HeardBounces = Flight->bounces;
		Effects->PlayAt(Flight->get_settings().bounce_sound, GetActorLocation());
	}
	TrailWait -= DeltaSeconds;
	if (TrailWait <= 0.0 && !Flight->resting)
	{
		TrailWait = TrailTime;
		Effects->Puff(GetActorLocation(), FVector::ZeroVector, FMath::Max(TrailSize, riot::grown_radius(Flight->get_settings(), Flight->age) * TrailShare), Color, TrailLife);
	}
}
