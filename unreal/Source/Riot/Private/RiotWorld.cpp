#include "RiotWorld.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "RiotBodyComponent.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"

void URiotWorld::Observe(double SentTime)
{
	Clock.observe(SentTime, GetWorld()->GetTimeSeconds());
}

double URiotWorld::GetViewTime() const
{
	const double Now = GetWorld()->GetTimeSeconds();
	return Clock.is_ready() ? Clock.latest(Now) - GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().net.interpolation_delay : Now;
}
