#include "RiotDeployable.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "RiotArt.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotCore/Ballistics.h"
#include "RiotDataSubsystem.h"
#include "RiotEffects.h"
#include "RiotMatch.h"
#include "RiotMovementComponent.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"

namespace
{
// 砲口の高さと、砲台の当たりの太さ (cm)。形 (Art/Gear/sentry) と合わせる
constexpr double MuzzleHeight = 110.0;
constexpr double TurretHalfWidth = 22.0;
// 頭の中心から砲口までの長さ (cm)
constexpr double Barrel = 62.0;
// 頭が狙う向きへ回る速さ (度/秒)
constexpr double TurnSpeed = 570.0;
constexpr double FlashTime = 0.1;
// 置く場所を探す高さと、床を探す深さ (cm)。壁からは Gap だけ手前に置く
constexpr double WaistHeight = 90.0;
constexpr double FloorSearch = 300.0;
constexpr double Gap = 30.0;
// 体と当たりの隙間がこれより狭ければ、重なっているとみなす (cm)
constexpr double Touching = 1.0;
const FLinearColor BeamColor(FColor(0xf4, 0xb0, 0x60));
constexpr double BeamWidth = 0.03;
constexpr double BeamTime = 0.06;

const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
} // namespace

ARiotDeployable::ARiotDeployable()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(30.0f);
	Solid = CreateDefaultSubobject<UBoxComponent>(TEXT("Solid"));
	Solid->SetCollisionProfileName(TEXT("BlockAll"));
	// 何を置いたかが分かるまでは、何も止めない。
	Solid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Solid->CanCharacterStepUpOn = ECB_No;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Solid->SetupAttachment(RootComponent);
}

ARiotDeployable* ARiotDeployable::Place(ARiotCharacter& By, riot::AbilitySlot Slot, double YawRadians)
{
	UWorld& World = *By.GetWorld();
	const riot::AbilitySettings& Settings = By.GetWeapon()->GetCombat().abilities.settings(Slot);
	const FVector Feet = By.GetRiotMovement()->GetFeet(), Waist = Feet + FVector(0.0, 0.0, WaistHeight);
	const FRotator Facing(0.0, FMath::RadiansToDegrees(YawRadians), 0.0);
	double Ahead = Settings.deploy_distance * RiotUnits::CmPerMeter;
	FHitResult Hit;
	if (World.LineTraceSingleByChannel(Hit, Waist, Waist + Facing.Vector() * (Ahead + Gap), ECC_Visibility)) { Ahead = FMath::Max(Hit.Distance - Gap, 0.0); }
	// 跳んでいるときや段の縁でも、床に立たせる。
	FVector At = Feet + Facing.Vector() * Ahead;
	const FVector Above(At.X, At.Y, Waist.Z);
	if (World.LineTraceSingleByChannel(Hit, Above, Above - FVector(0.0, 0.0, WaistHeight + FloorSearch), ECC_Visibility)) { At.Z = Hit.ImpactPoint.Z; }
	ARiotDeployable* Made = World.SpawnActorDeferred<ARiotDeployable>(StaticClass(), FTransform(Facing, At));
	Made->Placer = &By;
	Made->Kind = static_cast<uint8>(By.GetCharacterIndex() * 2 + static_cast<int32>(Slot));
	Made->Health = Settings.deploy_health;
	Made->SetLifeSpan(static_cast<float>(Settings.deploy_time));
	Made->FinishSpawning(FTransform(Facing, At));
	return Made;
}

const riot::AbilitySettings& ARiotDeployable::GetSettings() const
{
	const std::vector<std::string>& Names = Data().versus.characters;
	const riot::CharacterSettings& Character = Data().characters.at(Names[FMath::Min<size_t>(Kind / 2, Names.size() - 1)]);
	return Data().abilities.at(Kind % 2 == 0 ? Character.skill : Character.ult);
}

bool ARiotDeployable::IsTurret() const { return Kind != Unknown && GetSettings().deploy == static_cast<int>(riot::Deploy::Turret); }

FVector ARiotDeployable::GetMuzzle() const { return GetActorLocation() + FVector(0.0, 0.0, MuzzleHeight); }

void ARiotDeployable::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetSubsystem<URiotWorld>()->Deployables.Add(this);
	AimYaw = GetActorRotation().Yaw;
	if (Kind != Unknown) { Build(); }
}

void ARiotDeployable::OnRep_Kind()
{
	if (HasActorBegunPlay()) { Build(); }
}

void ARiotDeployable::EndPlay(const EEndPlayReason::Type Reason)
{
	if (URiotWorld* World = GetWorld()->GetSubsystem<URiotWorld>()) { World->Deployables.Remove(this); }
	for (const TWeakObjectPtr<UCapsuleComponent>& Body : Overlapped)
	{
		if (Body.IsValid()) { Body->IgnoreActorWhenMoving(this, false); }
	}
	Overlapped.Reset();
	Super::EndPlay(Reason);
}

void ARiotDeployable::Build()
{
	const riot::AbilitySettings& Settings = GetSettings();
	const bool bTurret = IsTurret();
	const FVector Size = bTurret ? FVector(TurretHalfWidth * 2.0, TurretHalfWidth * 2.0, MuzzleHeight + 15.0)
								 : FVector(Settings.wall_size[2], Settings.wall_size[0], Settings.wall_size[1]) * RiotUnits::CmPerMeter;
	Solid->SetBoxExtent(Size * 0.5);
	Solid->SetRelativeLocation(FVector(0.0, 0.0, Size.Z * 0.5));
	Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// 狭い所では、人の体に重なって出る。いくつも重なると押し戻しが効かず動けなくなるので、離れるまで素通りさせる。
	for (const URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		const ARiotCharacter* Person = Cast<ARiotCharacter>(Body->GetOwner());
		if (!Person || !IsOver(*Person->GetCapsuleComponent())) { continue; }
		Person->GetCapsuleComponent()->IgnoreActorWhenMoving(this, true);
		Overlapped.AddUnique(Person->GetCapsuleComponent());
	}
	if (IsRunningDedicatedServer() || !Parts.IsEmpty())
	{
		return;
	}
	const auto Add = [this, bTurret](const TCHAR* Part, const FVector& At) -> UStaticMeshComponent* {
		UStaticMesh* Mesh = RiotArt::Find<UStaticMesh>(TEXT("Gear"), bTurret ? TEXT("sentry") : TEXT("barrier"), TEXT("SM"), Part);
		if (!Mesh) { return nullptr; }
		UStaticMeshComponent* Made = NewObject<UStaticMeshComponent>(this);
		Made->SetStaticMesh(Mesh);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetupAttachment(RootComponent);
		Made->SetRelativeLocation(At);
		Made->RegisterComponent();
		Parts.Add(Made);
		return Made;
	};
	if (bTurret)
	{
		Add(TEXT("Body"), FVector::ZeroVector);
		Head = Add(TEXT("Head"), FVector(0.0, 0.0, MuzzleHeight));
	}
	else if (UStaticMeshComponent* Frame = Add(TEXT("Body"), FVector::ZeroVector))
	{
		// 形は abilities.json の大きさで作ってある。数値を変えたら、伸び縮みさせて当たりに合わせる。
		const FVector Made = Frame->GetStaticMesh()->GetBoundingBox().GetSize();
		Frame->SetRelativeScale3D(Size / Made);
	}
	if (Parts.IsEmpty())
	{
		// まだ形がなければ、当たりと同じ大きさの箱で代わりにする。
		UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
		Box->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")));
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->SetupAttachment(RootComponent);
		Box->SetRelativeLocation(FVector(0.0, 0.0, Size.Z * 0.5));
		Box->SetRelativeScale3D(Size / 100.0);
		Box->RegisterComponent();
		Parts.Add(Box);
	}
}

bool ARiotDeployable::IsOver(const UCapsuleComponent& Body) const
{
	const FVector At = Body.GetComponentLocation();
	const FVector Away = At - NearestPoint(At);
	return Away.SizeSquared2D() < FMath::Square(Body.GetScaledCapsuleRadius() + Touching) && FMath::Abs(Away.Z) < Body.GetScaledCapsuleHalfHeight();
}

FVector ARiotDeployable::NearestPoint(const FVector& At) const
{
	const FTransform& Place = Solid->GetComponentTransform();
	const FVector Half = Solid->GetUnscaledBoxExtent(), Inside = Place.InverseTransformPosition(At);
	return Place.TransformPosition(FVector(FMath::Clamp(Inside.X, -Half.X, Half.X), FMath::Clamp(Inside.Y, -Half.Y, Half.Y), FMath::Clamp(Inside.Z, -Half.Z, Half.Z)));
}

bool ARiotDeployable::IsBreakableBy(const AActor* Source) const { return Source != Placer && Health > 0; }

ARiotDeployable::EHurt ARiotDeployable::Hurt(int32 Amount, const AActor* Source)
{
	if (!IsBreakableBy(Source) || IsActorBeingDestroyed())
	{
		return EHurt::Ignored;
	}
	Health = FMath::Max(Health - Amount, 0);
	ShowHit();
	if (Health > 0)
	{
		return EHurt::Hit;
	}
	MulticastBreak();
	Destroy();
	return EHurt::Broke;
}

void ARiotDeployable::ShowHit()
{
	FlashLeft = FlashTime;
	for (UStaticMeshComponent* Part : Parts) { Part->SetCustomPrimitiveDataVector3(1, FVector(1.2)); }
}

void ARiotDeployable::MulticastBreak_Implementation()
{
	if (IsRunningDedicatedServer() || Kind == Unknown)
	{
		return;
	}
	URiotEffects* Effects = GetWorld()->GetSubsystem<URiotEffects>();
	const FVector Middle = Solid->GetComponentLocation();
	Effects->PlayAt(GetSettings().break_sound, Middle);
	const FLinearColor Color(FColor::FromHex(UTF8_TO_TCHAR(GetSettings().glow_color.c_str())));
	for (int32 i = 0; i < 6; ++i)
	{
		const FVector Spot = Solid->GetComponentTransform().TransformPosition(Solid->GetUnscaledBoxExtent() * FVector(FMath::FRandRange(-0.8, 0.8), FMath::FRandRange(-0.8, 0.8), FMath::FRandRange(-0.8, 0.8)));
		Effects->Sparks(Spot, FVector::UpVector, Color);
	}
}

URiotBodyComponent* ARiotDeployable::FindTarget() const
{
	URiotBodyComponent* Best = nullptr;
	double Nearest = GetSettings().turret_range * RiotUnits::CmPerMeter;
	const FVector From = GetMuzzle();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotTurret), false, this);
	for (URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		if (Body->GetOwner() == Placer || !Body->IsAlive() || Body->GetProtectedLeft() > 0.0) { continue; }
		const FVector To = Body->GetOwner()->GetActorLocation();
		const double Distance = FVector::Dist(From, To);
		if (Distance > Nearest || Body->IsCloakedFrom(From) || GetWorld()->GetSubsystem<URiotWorld>()->IsSmoked(From, To) || GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Params)) { continue; }
		Nearest = Distance;
		Best = Body;
	}
	return Best;
}

void ARiotDeployable::ShootAt(URiotBodyComponent& Target)
{
	const riot::AbilitySettings& Settings = GetSettings();
	const FVector From = GetMuzzle();
	const riot::Vec3 Start = RiotUnits::ToCore(From);
	const riot::Vec3 Aim = RiotUnits::DirectionToCore((Target.GetOwner()->GetActorLocation() - From).GetSafeNormal());
	const uint64 Seed = riot::ballistics::seed_for(++Shots, static_cast<int32>(GetUniqueID() & 0xffff));
	const riot::Vec3 Way = riot::ballistics::spread_direction(Aim, Settings.turret_spread, Seed);
	double Nearest = Settings.turret_range;
	FHitResult Wall;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotTurret), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Wall, From, From + RiotUnits::ToUnreal(Way * Nearest), ECC_Visibility, Params)) { Nearest = Wall.Distance / RiotUnits::CmPerMeter; }
	URiotBodyComponent* Victim = nullptr;
	for (URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		// 置いた人の体は通り抜ける。
		if (Body->GetOwner() == Placer || !Body->IsAlive()) { continue; }
		if (const std::optional<riot::BodyHit> Hit = riot::hit_body(Start, Way, Nearest, Body->CurrentPose(), Body->Shape))
		{
			Nearest = Hit->distance;
			Victim = Body;
		}
	}
	MulticastShot(From + RiotUnits::ToUnreal(Way * Nearest));
	if (!Victim || Victim->ApplyDamage(Settings.turret_damage, Placer ? Placer->GetBody() : nullptr) == URiotBodyComponent::EHurt::Ignored)
	{
		return;
	}
	if (const ARiotCharacter* Person = Cast<ARiotCharacter>(Victim->GetOwner())) { Person->GetWeapon()->NotifyHurt(From); }
}

void ARiotDeployable::MulticastShot_Implementation(FVector_NetQuantize10 To)
{
	AimYaw = (To - GetMuzzle()).Rotation().Yaw;
	if (IsRunningDedicatedServer() || Kind == Unknown)
	{
		return;
	}
	URiotEffects* Effects = GetWorld()->GetSubsystem<URiotEffects>();
	const FVector Way = (To - GetMuzzle()).GetSafeNormal();
	Effects->Beam(GetMuzzle() + Way * Barrel, To, BeamColor, BeamWidth, BeamTime);
	Effects->PlayAt(GetSettings().turret_sound, GetMuzzle());
}

void ARiotDeployable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 i = Overlapped.Num() - 1; i >= 0; --i)
	{
		if (Overlapped[i].IsValid() && IsOver(*Overlapped[i])) { continue; }
		if (Overlapped[i].IsValid()) { Overlapped[i]->IgnoreActorWhenMoving(this, false); }
		Overlapped.RemoveAtSwap(i);
	}
	if (FlashLeft > 0.0)
	{
		FlashLeft -= DeltaSeconds;
		if (FlashLeft <= 0.0)
		{
			for (UStaticMeshComponent* Part : Parts) { Part->SetCustomPrimitiveDataVector3(1, FVector::ZeroVector); }
		}
	}
	if (!IsTurret())
	{
		return;
	}
	if (Head) { Head->SetWorldRotation(FMath::RInterpConstantTo(Head->GetComponentRotation(), FRotator(0.0, AimYaw, 0.0), DeltaSeconds, static_cast<float>(TurnSpeed))); }
	const ARiotGameState* Match = GetWorld()->GetGameState<ARiotGameState>();
	Cooldown -= DeltaSeconds;
	if (!HasAuthority() || Cooldown > 0.0 || (Match && Match->bEnded))
	{
		return;
	}
	if (URiotBodyComponent* Target = FindTarget())
	{
		Cooldown = 1.0 / GetSettings().turret_rate;
		ShootAt(*Target);
	}
}

void ARiotDeployable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARiotDeployable, Kind);
	DOREPLIFETIME(ARiotDeployable, Placer);
	DOREPLIFETIME(ARiotDeployable, Health);
}
