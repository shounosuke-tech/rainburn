#include "RiotWorld.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "RiotBodyComponent.h"
#include "RiotCloud.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"
#include "RiotProjectile.h"

bool URiotWorld::IsSmoked(const FVector& From, const FVector& To) const
{
	return Clouds.ContainsByPredicate([&](const ARiotCloud* Cloud) { return Cloud->Hides(From, To); });
}

void URiotWorld::ClearFlying()
{
	// 消すと一覧からも抜けるので、写しを回す。
	for (ARiotProjectile* Item : TArray<TObjectPtr<ARiotProjectile>>(Projectiles)) { Item->Destroy(); }
	for (ARiotCloud* Item : TArray<TObjectPtr<ARiotCloud>>(Clouds)) { Item->Destroy(); }
}

void URiotWorld::Observe(double SentTime)
{
	Clock.observe(SentTime, GetWorld()->GetTimeSeconds());
}

double URiotWorld::GetViewTime() const
{
	const double Now = GetWorld()->GetTimeSeconds();
	return Clock.is_ready() ? Clock.latest(Now) - GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().net.interpolation_delay : Now;
}
