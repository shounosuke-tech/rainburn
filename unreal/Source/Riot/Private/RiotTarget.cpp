#include "RiotTarget.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Net/UnrealNetwork.h"
#include "RiotBodyComponent.h"
#include "RiotCore/MoveState.h"
#include "RiotDataSubsystem.h"
#include "RiotUnits.h"
#include <algorithm>

namespace
{
// 倒れてから起き上がるまで (秒)。Godot 版の的と同じ
constexpr double StandUpTime = 1.5;
} // namespace

ARiotTarget::ARiotTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(static_cast<float>(riot::motion::BodyRadius * RiotUnits::CmPerMeter), static_cast<float>(riot::motion::StandHeight * RiotUnits::CmPerMeter * 0.5));
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	RootComponent = Capsule;
	Body = CreateDefaultSubobject<URiotBodyComponent>(TEXT("Body"));
	Body->CreateParts(Capsule);
}

void ARiotTarget::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ARiotTarget, Character, COND_InitialOnly);
}

void ARiotTarget::SetCharacter(int32 Index)
{
	Character = static_cast<uint8>(Index);
	OnRep_Character();
}

void ARiotTarget::OnRep_Character() { Body->SetCharacter(Character); }

void ARiotTarget::BeginPlay()
{
	Super::BeginPlay();
	const std::vector<std::string>& Guns = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.weapons;
	Body->HeldGun = static_cast<int32>(std::find(Guns.begin(), Guns.end(), "rifle") - Guns.begin());
	Body->OnDowned.BindWeakLambda(this, [this](const URiotBodyComponent*) { DownLeft = StandUpTime; });
}

void ARiotTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	if (!Body->IsAlive())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DownLeft -= DeltaSeconds;
		if (DownLeft <= 0.0)
		{
			Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Body->Revive();
		}
		return;
	}
	if (WalkSpeed > 0.0)
	{
		const double Step = Direction * WalkSpeed * DeltaSeconds;
		FHitResult Hit;
		AddActorWorldOffset(GetActorRightVector() * Step, true, &Hit);
		Offset += Step * Hit.Time;
		if (Hit.bBlockingHit || FMath::Abs(Offset) >= WalkReach)
		{
			Direction = Offset > 0.0 ? -1.0 : 1.0;
		}
	}
}
