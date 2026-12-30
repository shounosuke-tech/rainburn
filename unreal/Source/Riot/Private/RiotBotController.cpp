#include "RiotBotController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotCloud.h"
#include "RiotDataSubsystem.h"
#include "RiotGameMode.h"
#include "RiotMovementComponent.h"
#include "RiotProjectile.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"

ARiotBotController::ARiotBotController()
{
	PrimaryActorTick.bCanEverTick = true;
	// 体が動く前に、今回の入力を決める。
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void ARiotBotController::Setup(const riot::NavGrid& Grid, uint64 Seed)
{
	Bot.Emplace(GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(), Grid, Seed);
}

void ARiotBotController::Hurt(const FVector& From)
{
	if (Bot) { Bot->hurt(RiotUnits::ToCore(From)); }
}

void ARiotBotController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ARiotCharacter* Body = Cast<ARiotCharacter>(GetPawn());
	if (!Bot || !Body)
	{
		return;
	}
	URiotMovementComponent* Movement = Body->GetRiotMovement();
	if (!Body->CanAct())
	{
		Bot->reset();
		Movement->SetMoveInput({});
		return;
	}
	const FRotator View = GetControlRotation().GetNormalized();
	riot::BotSenses Senses;
	Senses.feet = RiotUnits::ToCore(Movement->GetFeet());
	const FVector Eye = Body->GetPawnViewLocation();
	Senses.eye = RiotUnits::ToCore(Eye);
	Senses.yaw = FMath::DegreesToRadians(View.Yaw);
	Senses.pitch = FMath::DegreesToRadians(View.Pitch);
	// 壁や防壁に押し付けられている間は、速度が残っていても動いていない。実際に動いた距離で見る。
	const FVector Now = Body->GetActorLocation();
	Senses.speed = DeltaSeconds > 0.0f ? FVector::Dist2D(LastAt, Now) / RiotUnits::CmPerMeter / DeltaSeconds : 0.0;
	LastAt = Now;
	Senses.combat = &Body->GetWeapon()->GetCombat();
	Senses.health_share = static_cast<double>(Body->GetBody()->GetHealth()) / Body->GetBody()->GetMaxHealth();

	TArray<const URiotBodyComponent*, TInlineAllocator<16>> Others;
	for (const URiotBodyComponent* Other : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		if (Other->GetOwner() == Body || !Other->GetOwner()->IsA<ARiotCharacter>() || !Other->IsAlive() || Other->GetProtectedLeft() > 0.0) { continue; }
		const riot::Pose Pose = Other->CurrentPose();
		Others.Add(Other);
		Senses.enemies.push_back({static_cast<int>(Other->GetUniqueID()), Pose.position, Pose.position + riot::Vec3{0.0, 0.0, riot::body_top(Pose.height, Other->Shape) * 0.6}, RiotUnits::ToCore(Other->GetOwner()->GetVelocity())});
	}
	const URiotWorld* Around = GetWorld()->GetSubsystem<URiotWorld>();
	Senses.is_clear = [&](size_t Index) {
		if (Others[static_cast<int32>(Index)]->IsCloakedFrom(Eye)) { return false; }
		const riot::Pose Pose = Others[static_cast<int32>(Index)]->CurrentPose();
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotBotSight), false, Body);
		// 胴か頭のどちらかが見えればよい。
		for (const riot::Vec3& Point : {Senses.enemies[Index].center, Pose.position + riot::Vec3{0.0, 0.0, riot::head_height(Pose.height, Others[static_cast<int32>(Index)]->Shape)}})
		{
			if (!GetWorld()->LineTraceTestByChannel(Eye, RiotUnits::ToUnreal(Point), ECC_Visibility, Params) && !Around->IsSmoked(Eye, RiotUnits::ToUnreal(Point))) { return true; }
		}
		return false;
	};
	if (const ARiotGameMode* Mode = GetWorld()->GetAuthGameMode<ARiotGameMode>()) { Senses.ammo = Mode->GetAmmoBoxes(); }

	// 人と同じだけ遅れて、転がっている投げ物に気付く。
	const double Reaction = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().bot.reaction_time;
	for (const ARiotProjectile* Item : Around->Projectiles)
	{
		const riot::ProjectileSettings& Settings = Item->GetFlight().get_settings();
		if (!Settings.burst_on_hit && Settings.damage > 0 && Item->GetFlight().age > Reaction) { Senses.dangers.push_back({Item->GetFlight().position, Settings.blast_radius}); }
	}
	for (const ARiotCloud* Item : Around->Clouds)
	{
		if (Item->IsBurning()) { Senses.dangers.push_back({RiotUnits::ToCore(Item->GetActorLocation()), Item->GetRadius()}); }
	}

	riot::BotOrders Orders = Bot->think(Senses, DeltaSeconds);
	Orders.combat.view_time = GetWorld()->GetTimeSeconds();
	const FRotator Turned(FMath::RadiansToDegrees(Orders.pitch), FMath::RadiansToDegrees(Orders.yaw), 0.0);
	SetControlRotation(Turned);
	Body->FaceRotation(Turned, DeltaSeconds);
	Movement->SetMoveInput(Orders.move);
	Movement->SetCombatInput(Orders.combat);
}
