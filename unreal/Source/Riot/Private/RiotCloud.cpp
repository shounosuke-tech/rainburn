#include "RiotCloud.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotCore/Projectile.h"
#include "RiotDataSubsystem.h"
#include "RiotEffects.h"
#include "RiotProjectile.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"

namespace
{
// 床を探す深さ (cm)
constexpr double FloorSearch = 1200.0;
// 煙の玉の中心の、床からの高さ (cm)
constexpr double SmokeLift = 100.0;
constexpr double GrowTime = 0.5;
constexpr double FadeTime = 0.8;
// 煙の外側の玉の数と、煙の半径に対する位置と大きさ
constexpr int32 PuffCount = 170;
constexpr double PuffAt = 0.82;
constexpr double PuffSize = 0.22;
constexpr double CoreSize = 0.86;
constexpr double SmokeTurn = 5.0;
// 炎の縁の輪の、角の数と幅 (cm)
constexpr int32 RingSides = 40;
constexpr double RingWidth = 5.0;
// 炎の粒の間隔 (秒)
constexpr double FlameTime = 0.006;
// 炎が届くかを調べる高さ (cm)
constexpr double FlameHeight = 40.0;
constexpr float FireLight = 9.0f;
constexpr float FrostLight = 4.0f;
// 凍った床を調べ直す間隔と、冷気の粒の間隔 (秒)
constexpr double FreezeTime = 0.1;
constexpr double MistTime = 0.03;
} // namespace

ARiotCloud::ARiotCloud()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Puffs = CreateDefaultSubobject<USceneComponent>(TEXT("Puffs"));
	Puffs->SetupAttachment(RootComponent);
}

ARiotCloud* ARiotCloud::Place(ARiotCharacter& By, uint8 Kind, const FVector& At)
{
	UWorld& World = *By.GetWorld();
	FHitResult Floor;
	if (!World.LineTraceSingleByChannel(Floor, At, At - FVector(0.0, 0.0, FloorSearch), ECC_Visibility))
	{
		return nullptr;
	}
	ARiotCloud* Made = World.SpawnActorDeferred<ARiotCloud>(StaticClass(), FTransform(Floor.ImpactPoint));
	Made->Placer = &By;
	Made->Kind = Kind;
	Made->SetLifeSpan(static_cast<float>(Made->GetSettings()->cloud_time));
	Made->FinishSpawning(FTransform(Floor.ImpactPoint));
	return Made;
}

const riot::ProjectileSettings* ARiotCloud::GetSettings() const { return ARiotProjectile::SettingsOf(Kind); }

FVector ARiotCloud::GetMiddle() const { return GetActorLocation() + FVector(0.0, 0.0, SmokeLift); }

double ARiotCloud::GetShare() const
{
	const riot::ProjectileSettings* Settings = GetSettings();
	const double Age = GetGameTimeSinceCreation();
	return Settings ? FMath::Clamp(Age / GrowTime, 0.0, 1.0) * FMath::Clamp((Settings->cloud_time - Age) / FadeTime, 0.0, 1.0) : 0.0;
}

bool ARiotCloud::Hides(const FVector& From, const FVector& To) const
{
	const riot::ProjectileSettings* Settings = GetSettings();
	return Settings && Settings->cloud_blocks_sight
		&& riot::is_smoked(RiotUnits::ToCore(From), RiotUnits::ToCore(To), RiotUnits::ToCore(GetMiddle()), Settings->cloud_radius * GetShare(), GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().throwing.bot_smoke_sight);
}

bool ARiotCloud::IsFrozen() const { return GetSettings() && GetSettings()->cloud_slow_time > 0.0; }

bool ARiotCloud::IsBurning() const { return GetSettings() && GetSettings()->cloud_damage > 0; }

double ARiotCloud::GetSmokeAt(const FVector& Eye) const
{
	const riot::ProjectileSettings* Settings = GetSettings();
	if (!Settings || !Settings->cloud_blocks_sight) { return 0.0; }
	const double Radius = Settings->cloud_radius * GetShare() * RiotUnits::CmPerMeter;
	// 縁の 0.4 m で、外の眺めから灰色へ替わる。
	return FMath::Clamp((Radius - FVector::Dist(Eye, GetMiddle())) / 40.0, 0.0, 1.0);
}

void ARiotCloud::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetSubsystem<URiotWorld>()->Clouds.Add(this);
	if (GetSettings()) { Build(); }
}

void ARiotCloud::OnRep_Kind()
{
	if (HasActorBegunPlay() && GetSettings()) { Build(); }
}

void ARiotCloud::EndPlay(const EEndPlayReason::Type Reason)
{
	if (URiotWorld* World = GetWorld()->GetSubsystem<URiotWorld>()) { World->Clouds.Remove(this); }
	Super::EndPlay(Reason);
}

UInstancedStaticMeshComponent* ARiotCloud::AddParts(const TCHAR* Mesh, const TCHAR* Look, const FLinearColor& Tint)
{
	UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(this);
	Made->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, Look), this);
	Paint->SetVectorParameterValue("Color", Tint);
	Made->SetMaterial(0, Paint);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCastShadow(false);
	Made->SetupAttachment(Puffs);
	Made->RegisterComponent();
	return Made;
}

void ARiotCloud::Build()
{
	if (IsRunningDedicatedServer() || Light)
	{
		return;
	}
	const riot::ProjectileSettings& Settings = *GetSettings();
	const double Radius = Settings.cloud_radius * RiotUnits::CmPerMeter;
	Color = FLinearColor(FColor::FromHex(UTF8_TO_TCHAR(Settings.color.c_str())));
	Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.0, 0.0, 70.0));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(IsBurning() ? FireLight : IsFrozen() ? FrostLight : 0.0f);
	Light->SetAttenuationRadius(static_cast<float>(Radius * 2.5));
	Light->SetLightColor(Color);
	Light->SetCastShadows(false);
	Light->RegisterComponent();
	if (Settings.cloud_blocks_sight)
	{
		Puffs->SetRelativeLocation(FVector(0.0, 0.0, SmokeLift));
		const TCHAR* Sphere = TEXT("/Engine/BasicShapes/Sphere");
		const TCHAR* Flat = TEXT("/Game/Greybox/M_Flat");
		// 濃さの違う3色を混ぜ、玉の重なりが煙に見えるようにする。
		UInstancedStaticMeshComponent* Shades[] = {AddParts(Sphere, Flat, Color * 0.3f), AddParts(Sphere, Flat, Color * 0.36f), AddParts(Sphere, Flat, Color * 0.42f)};
		Shades[0]->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(Radius * CoreSize * 2.0 / 100.0)));
		FRandomStream Random(static_cast<int32>(GetUniqueID()));
		for (int32 i = 0; i < PuffCount; ++i)
		{
			const double Z = 1.0 - 2.0 * (i + 0.5) / PuffCount, Flat2 = FMath::Sqrt(1.0 - Z * Z), Angle = i * 2.39996;
			const double Size = Radius * PuffSize * Random.FRandRange(0.5, 1.0);
			Shades[i % 3]->AddInstance(FTransform(FQuat::Identity, FVector(FMath::Cos(Angle) * Flat2, FMath::Sin(Angle) * Flat2, Z) * Radius * PuffAt, FVector(Size * 2.0 / 100.0)));
		}
	}
	if (IsFrozen())
	{
		// 凍った床。踏む所がはっきり見えるよう、薄い円盤にする。
		AddParts(TEXT("/Engine/BasicShapes/Cylinder"), TEXT("/Game/Greybox/M_Flat"), Color * 0.35f)->AddInstance(FTransform(FQuat::Identity, FVector(0.0, 0.0, 1.0), FVector(Radius * 2.0, Radius * 2.0, 2.0) / 100.0));
	}
	if (IsBurning() || IsFrozen())
	{
		// どこまでが危ないかを、床の輪で示す。
		UInstancedStaticMeshComponent* Ring = AddParts(TEXT("/Engine/BasicShapes/Cube"), TEXT("/Game/Greybox/M_Glow"), Color * 1.5f);
		for (int32 i = 0; i < RingSides; ++i)
		{
			const FRotator Turn(0.0, 360.0 * i / RingSides, 0.0);
			Ring->AddInstance(FTransform(Turn, Turn.Vector() * Radius + FVector(0.0, 0.0, 2.0), FVector(RingWidth, UE_DOUBLE_TWO_PI * Radius / RingSides, 1.0) / 100.0));
		}
	}
	URiotEffects* Effects = GetWorld()->GetSubsystem<URiotEffects>();
	if (USoundBase* Sound = Effects->FindSound(Settings.cloud_sound))
	{
		UGameplayStatics::SpawnSoundAttached(Sound, RootComponent, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, URiotEffects::GetVolume(), 1.0f, 0.0f, Effects->GetAttenuation());
	}
	Puffs->SetRelativeScale3D(FVector(0.05));
}

void ARiotCloud::Freeze()
{
	const riot::ProjectileSettings& Settings = *GetSettings();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotFrost), false, this);
	for (const URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		const ARiotCharacter* Person = Cast<ARiotCharacter>(Body->GetOwner());
		const riot::Vec3 Feet = Body->CurrentPose().position;
		if (!Person || Person == Placer.Get() || !Body->IsAlive() || Body->GetProtectedLeft() > 0.0 || !riot::stands_in(RiotUnits::ToCore(GetActorLocation()), Settings.cloud_radius, Feet)) { continue; }
		const FVector Low(0.0, 0.0, FlameHeight);
		if (GetWorld()->LineTraceTestByChannel(GetActorLocation() + Low, RiotUnits::ToUnreal(Feet) + Low, ECC_Visibility, Params)) { continue; }
		Person->GetWeapon()->GetCombat().abilities.slow(Settings.cloud_slow_time, Settings.cloud_slow_scale);
	}
}

void ARiotCloud::Burn()
{
	ARiotCharacter* By = Placer.Get();
	const riot::ProjectileSettings& Settings = *GetSettings();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotFire), false, this);
	const FVector From = GetActorLocation() + FVector(0.0, 0.0, FlameHeight);
	bool bHit = false, bDowned = false;
	FVector At = From;
	for (URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		const riot::Vec3 Feet = Body->CurrentPose().position;
		if (!Body->IsAlive() || !riot::stands_in(RiotUnits::ToCore(GetActorLocation()), Settings.cloud_radius, Feet)) { continue; }
		const FVector To = RiotUnits::ToUnreal(Feet) + FVector(0.0, 0.0, FlameHeight);
		// 薄い壁の向こうには届かない。
		if (GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Params)) { continue; }
		const bool bSelf = By && Body->GetOwner() == By;
		const URiotBodyComponent::EHurt Hurt = Body->ApplyDamage(FMath::Max(FMath::RoundToInt32(Settings.cloud_damage * (bSelf ? Settings.self_damage : 1.0) * Body->GetCharacterSettings().role.blast_taken_multiplier), 1), By ? By->GetBody() : nullptr);
		if (Hurt == URiotBodyComponent::EHurt::Ignored) { continue; }
		if (const ARiotCharacter* Person = Cast<ARiotCharacter>(Body->GetOwner())) { Person->GetWeapon()->NotifyHurt(GetActorLocation()); }
		if (!bSelf)
		{
			bHit = true;
			bDowned |= Hurt == URiotBodyComponent::EHurt::Downed;
			At = To;
		}
	}
	if (bHit && By) { By->GetWeapon()->ClientReport(bDowned, false, At); }
}

void ARiotCloud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const riot::ProjectileSettings* Settings = GetSettings();
	if (!Settings)
	{
		return;
	}
	if (HasAuthority() && IsBurning())
	{
		BurnWait += DeltaSeconds;
		// 更新が遅れても、燃える回数は時間で決まる。
		while (BurnWait >= Settings->cloud_interval)
		{
			BurnWait -= Settings->cloud_interval;
			Burn();
		}
	}
	if (HasAuthority() && IsFrozen())
	{
		BurnWait += DeltaSeconds;
		if (BurnWait >= FreezeTime)
		{
			BurnWait = 0.0;
			Freeze();
		}
	}
	if (!Light)
	{
		return;
	}
	const double Share = GetShare();
	Puffs->SetRelativeScale3D(FVector(FMath::Max(Share, 0.01)));
	if (IsFrozen())
	{
		Light->SetIntensity(static_cast<float>(FrostLight * Share));
		for (FlameWait -= DeltaSeconds; FlameWait <= 0.0; FlameWait += MistTime)
		{
			const FVector Way = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * FMath::Sqrt(FMath::FRand()) * GetRadius() * RiotUnits::CmPerMeter * Share;
			GetWorld()->GetSubsystem<URiotEffects>()->Puff(GetActorLocation() + Way + FVector(0.0, 0.0, 6.0), FVector(0.0, 0.0, FMath::FRandRange(20.0, 70.0)), FMath::FRandRange(0.03, 0.08), FLinearColor::LerpUsingHSV(Color, FLinearColor::White, 0.5f), FMath::FRandRange(0.4, 0.9));
		}
		return;
	}
	if (!IsBurning())
	{
		Puffs->AddLocalRotation(FRotator(0.0, SmokeTurn * DeltaSeconds, 0.0));
		return;
	}
	Light->SetIntensity(static_cast<float>(FireLight * Share * FMath::FRandRange(0.8, 1.1)));
	FlameWait -= DeltaSeconds;
	URiotEffects* Effects = GetWorld()->GetSubsystem<URiotEffects>();
	for (; FlameWait <= 0.0; FlameWait += FlameTime)
	{
		const double Angle = FMath::FRandRange(0.0, UE_DOUBLE_TWO_PI), Away = FMath::Sqrt(FMath::FRand()) * Settings->cloud_radius * RiotUnits::CmPerMeter * Share;
		const FVector Spot = GetActorLocation() + FVector(FMath::Cos(Angle) * Away, FMath::Sin(Angle) * Away, 8.0);
		Effects->Puff(Spot, FVector(0.0, 0.0, FMath::FRandRange(90.0, 260.0)), FMath::FRandRange(0.1, 0.32), FMath::Lerp(Color, FLinearColor(1.0f, 0.75f, 0.2f), FMath::FRand() * 0.6f) * 1.6f, FMath::FRandRange(0.25, 0.55));
	}
}

void ARiotCloud::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ARiotCloud, Kind, COND_InitialOnly);
}
