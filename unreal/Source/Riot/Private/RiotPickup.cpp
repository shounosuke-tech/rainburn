#include "RiotPickup.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "RiotDataSubsystem.h"
#include "RiotGunModel.h"
#include "RiotProjectile.h"
#include "RiotUnits.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// 浮く高さ、上下の揺れ (cm) と速さ、回る速さ (度/秒)
constexpr double GunHeight = 60.0;
constexpr double BoxHeight = 25.0;
constexpr double Bob = 4.0;
// 床の輪の、半径と幅 (cm) と、角の数
constexpr double GunRing = 30.0;
constexpr double BoxRing = 18.0;
constexpr double RingWidth = 2.0;
constexpr int32 RingSides = 24;
// 出ていない間の、輪の明るさ
constexpr float RestGlow = 0.12f;
constexpr double BobSpeed = 2.4;
constexpr double TurnSpeed = 70.0;
// カメラがこれより近ければ隠す (cm)。倒れた人の目の前に落ちた箱が、画面をふさがないように
constexpr double HideNear = 80.0;
// 投げ物は小さいので、床では大きく見せる
constexpr double ThrowableScale = 2.0;
const FLinearColor GunColor(FColor(0x4f, 0xb8, 0xa8));
const FLinearColor AmmoColor(FColor(0xf2, 0xc1, 0x4e));
} // namespace

ARiotPickup::ARiotPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.0f);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Holder = CreateDefaultSubobject<USceneComponent>(TEXT("Holder"));
	Holder->SetupAttachment(RootComponent);
	Ring = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Ring"));
	Ring->SetupAttachment(RootComponent);
	Ring->SetStaticMesh(Cube.Object);
	Ring->SetRelativeLocation(FVector(0.0, 0.0, 1.0));
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetCastShadow(false);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.0, 0.0, 45.0));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(1.5f);
	Light->SetAttenuationRadius(220.0f);
	Light->SetCastShadows(false);
}

void ARiotPickup::Match(const riot::FloorItem& Item)
{
	if (Gun != Item.gun)
	{
		Gun = Item.gun;
		OnRep_Gun();
	}
	if (bAvailable != Item.available)
	{
		bAvailable = Item.available;
		OnRep_Available();
		ForceNetUpdate();
	}
}

riot::FloorItem ARiotPickup::AsItem() const
{
	riot::FloorItem Item;
	Item.gun = Gun;
	Item.pos = RiotUnits::ToCore(GetActorLocation());
	Item.available = bAvailable;
	return Item;
}

void ARiotPickup::OnRep_Gun()
{
	if (IsRunningDedicatedServer() || Gun == NotBuilt)
	{
		return;
	}
	const FLinearColor Color = IsGun() ? GunColor : AmmoColor;
	Glow = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Glow")), this);
	Ring->SetMaterial(0, Glow);
	Ring->ClearInstances();
	const double Radius = IsGun() ? GunRing : BoxRing;
	for (int32 i = 0; i < RingSides; ++i)
	{
		const double Angle = 360.0 * i / RingSides;
		const FVector Size(RingWidth, UE_DOUBLE_TWO_PI * Radius / RingSides, 0.6);
		Ring->AddInstance(FTransform(FRotator(0.0, Angle, 0.0), FRotator(0.0, Angle, 0.0).Vector() * Radius, Size / 100.0));
	}
	Light->SetLightColor(Color);
	if (IsGun())
	{
		for (const FRiotGunModel::FPart& Part : FRiotGunModel::Make(this, FRiotGunModel::NameOf(Gun)).Parts)
		{
			UStaticMeshComponent* Made = FRiotGunModel::Attach(Part, Holder);
			Made->SetCastShadow(false);
			Made->RegisterComponent();
		}
	}
	else if (IsThrowable())
	{
		const std::vector<std::string>& Names = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().throwing.throwables;
		const size_t Index = static_cast<size_t>(Gun - riot::FloorItem::FirstThrowable);
		UStaticMesh* Mesh = Index < Names.size() ? ARiotProjectile::MeshOf(ARiotProjectile::KindOf(Names[Index])) : nullptr;
		const FVector Size = Mesh ? FVector(ThrowableScale) : FVector(0.2);
		UStaticMeshComponent* Made = FRiotGunModel::Attach({FRiotGunModel::EMove::Fixed, Mesh ? Mesh : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")), nullptr, FTransform(FQuat::Identity, FVector::ZeroVector, Size)}, Holder);
		Made->SetCastShadow(false);
		Made->RegisterComponent();
	}
	else
	{
		// 弾の箱: 暗い箱に、光る帯
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
		UMaterialInstanceDynamic* Dark = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Flat")), this);
		Dark->SetVectorParameterValue("Color", FLinearColor(0.05f, 0.06f, 0.05f));
		for (const FRiotGunModel::FPart& Part : {FRiotGunModel::FPart{FRiotGunModel::EMove::Fixed, Cube, Dark, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.26, 0.15, 0.16))},
				FRiotGunModel::FPart{FRiotGunModel::EMove::Fixed, Cube, Glow, FTransform(FQuat::Identity, FVector(0.0, 0.0, 3.0), FVector(0.265, 0.155, 0.03))}})
		{
			UStaticMeshComponent* Made = FRiotGunModel::Attach(Part, Holder);
			Made->SetCastShadow(false);
			Made->RegisterComponent();
		}
	}
	Clock = FMath::FRandRange(0.0, 10.0);
	OnRep_Available();
}

void ARiotPickup::OnRep_Available()
{
	// 出ていない間も、現れる場所が分かるよう、輪だけは暗く残す。
	if (Glow) { Glow->SetVectorParameterValue("Color", (IsGun() ? GunColor : AmmoColor) * (bAvailable ? 0.8f : RestGlow)); }
	Holder->SetVisibility(bAvailable, true);
	Light->SetVisibility(bAvailable);
}

void ARiotPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	Holder->SetRelativeLocationAndRotation(FVector(0.0, 0.0, (IsGun() ? GunHeight : BoxHeight) + FMath::Sin(Clock * BobSpeed) * Bob), FRotator(0.0, Clock * TurnSpeed, 0.0));
	FVector Eye;
	FRotator Way;
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	if (!bAvailable || !Viewer || !Viewer->IsLocalController()) { return; }
	Viewer->GetPlayerViewPoint(Eye, Way);
	Holder->SetVisibility(FVector::Dist(Eye, Holder->GetComponentLocation()) > HideNear, true);
}

void ARiotPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARiotPickup, Gun);
	DOREPLIFETIME(ARiotPickup, bAvailable);
}
