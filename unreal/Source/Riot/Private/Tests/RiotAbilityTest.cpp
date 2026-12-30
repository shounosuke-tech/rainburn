#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RiotBodyComponent.h"
#include "RiotCloud.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"
#include "RiotMovementComponent.h"
#include "RiotProjectile.h"
#include "RiotRoom.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"

using namespace RiotRoom;

namespace
{
using EHurt = URiotBodyComponent::EHurt;

const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }

// 止めたボット2体。A が B の方を向いて立つ。
class FDuel : public FRoom
{
public:
	FDuel() : FRoom(TEXT("RiotMap=arena?RiotBots=2"))
	{
		for (ARiotCharacter* Body : Bodies()) { Body->GetController()->SetActorTickEnabled(false); }
		Wait(Data().versus.spawn_protection_time + 0.2);
	}
	ARiotCharacter& A() const { return *Bodies()[0]; }
	ARiotCharacter& B() const { return *Bodies()[1]; }
	static URiotBodyComponent& BodyOf(const ARiotCharacter& Who) { return *Who.GetBody(); }
	static riot::AbilityState& AbilitiesOf(const ARiotCharacter& Who) { return Who.GetWeapon()->GetCombat().abilities; }

	// A を、前へ Open (m) 空いている所に立たせ、B を Distance (m) 前に置く。B を遠ざけるなら負。
	bool Stand(double Distance, double Open = 8.0)
	{
		FVector At;
		if (!FindOpen(World, Open, At, Forward)) { return false; }
		const FRotator Facing = Forward.Rotation();
		A().SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
		A().GetController()->SetControlRotation(Facing);
		A().SetActorRotation(Facing);
		B().SetActorLocation(Distance > 0.0 ? At + Forward * Distance * 100.0 : FVector(0.0, 0.0, 3000.0), false, nullptr, ETeleportType::TeleportPhysics);
		for (ARiotCharacter* Body : Bodies()) { Body->GetRiotMovement()->Velocity = FVector::ZeroVector; }
		Move = {};
		Move.yaw = FMath::DegreesToRadians(Facing.Yaw);
		Send();
		return true;
	}
	void Send()
	{
		A().GetRiotMovement()->SetMoveInput(Move);
		A().GetRiotMovement()->SetCombatInput(Input);
	}
	void Become(const char* Name)
	{
		const auto& All = Data().versus.characters;
		A().SetCharacter(static_cast<int32>(std::find(All.begin(), All.end(), Name) - All.begin()));
		B().SetCharacter(0);
	}
	void Skill() { Input.skill_presses = (Input.skill_presses + 1) & 3; Use(); }
	void Ult()
	{
		AbilitiesOf(A()).ult_charge = 1.0;
		Input.ult_presses = (Input.ult_presses + 1) & 3;
		Use();
	}
	void Punch() { Input.fire_presses = (Input.fire_presses + 1) & 3; Use(); }
	ARiotDeployable* Thing() const
	{
		for (ARiotDeployable* Item : TActorRange<ARiotDeployable>(World)) { return Item; }
		return nullptr;
	}

	FVector Forward;
	riot::motion::MoveInput Move;
	riot::CombatInput Input;

private:
	void Use()
	{
		Input.view_time = World->GetTimeSeconds();
		Send();
		Tick();
	}
};
} // namespace

// 体の数値: 体力、当たり、目の高さ、速さ、回復の待ち。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotAbilityBodies, "Riot.Ability.Bodies", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotAbilityBodies::RunTest(const FString& Parameters)
{
	FDuel Room;
	for (const std::string& Name : Data().versus.characters)
	{
		const riot::CharacterSettings& Settings = Data().characters.at(Name);
		const FString Who = UTF8_TO_TCHAR(Name.c_str());
		Room.Become(Name.c_str());
		if (!TestTrue(TEXT("空いた所がある"), Room.Stand(-1.0))) { return false; }
		Room.Wait(0.1);
		TestEqual(Who + TEXT(": 体力"), Room.A().GetBody()->GetHealth(), Settings.max_health);
		TestNearlyEqual(Who + TEXT(": 当たりの頭"), Room.A().GetBody()->Shape.head_radius, 0.22 * Settings.body_scale * Settings.head_scale, 0.001);
		const double Eye = (Room.A().GetPawnViewLocation().Z - Room.A().GetRiotMovement()->GetFeet().Z) / 100.0;
		TestNearlyEqual(Who + TEXT(": 目の高さ"), Eye, riot::motion::StandEyeHeight * Settings.body_scale, 0.01);
		Room.Move.forward = 1;
		Room.Move.sprint = true;
		Room.Send();
		Room.Wait(0.5);
		TestNearlyEqual(Who + TEXT(": 走る速さ"), Room.A().GetVelocity().Size2D() / 100.0, Data().player.sprint_speed * Settings.speed_multiplier, 0.05);
	}
	return true;
}

// 突進3つ: 進む距離、相手に当たる、押す、壁で止まる。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotAbilityDash, "Riot.Ability.Dash", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotAbilityDash::RunTest(const FString& Parameters)
{
	FDuel Room;
	for (const char* Name : {"runner", "bruiser", "viper"})
	{
		const riot::AbilitySettings& Skill = Data().abilities.at(Data().characters.at(Name).skill);
		const FString Who = UTF8_TO_TCHAR(Name);
		Room.Become(Name);
		if (!TestTrue(TEXT("空いた所がある"), Room.Stand(-1.0))) { return false; }
		Room.Wait(0.1);
		const FVector From = Room.A().GetActorLocation();
		Room.Skill();
		while (Room.A().GetRiotMovement()->GetMoveState().is_dashing()) { Room.Tick(); }
		TestNearlyEqual(Who + TEXT(": 突進の距離"), (Room.A().GetActorLocation() - From) | Room.Forward, Skill.dash_distance * 100.0, 25.0);
		TestTrue(Who + TEXT(": 落ちない"), FMath::Abs(Room.A().GetActorLocation().Z - From.Z) < 5.0);
		TestTrue(Who + TEXT(": 終わると走る速さまで落ちる"), Room.A().GetVelocity().Size2D() <= Data().player.sprint_speed * 100.0 + 1.0);

		Room.Become(Name);
		Room.Stand(3.0);
		Room.Wait(0.1);
		const FVector Victim = Room.B().GetActorLocation();
		Room.Skill();
		Room.Wait(Skill.dash_time + 0.4);
		const int32 Lost = Room.B().GetBody()->GetMaxHealth() - Room.B().GetBody()->GetHealth();
		TestEqual(Who + TEXT(": 当たったときの威力"), Lost, Skill.hit_damage);
		if (Skill.hit_damage > 0)
		{
			TestNearlyEqual(Who + TEXT(": 与えたダメージで ULT がたまる"), Room.AbilitiesOf(Room.A()).ult_charge, Skill.hit_damage / Data().abilities.at(Data().characters.at(Name).ult).charge_damage, 0.02);
			TestTrue(Who + TEXT(": 相手を通り抜けない"), ((Room.A().GetActorLocation() - Victim) | Room.Forward) < 0.0 || Skill.hit_push > 0.0);
		}
		TestTrue(Who + TEXT(": 押し飛ばす"), (((Room.B().GetActorLocation() - Victim) | Room.Forward) > 100.0) == (Skill.hit_push > 0.0));
	}
	return true;
}

// 続く効果: 全力疾走、装甲、探知、刀、回復。倒れると消える。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotAbilityEffects, "Riot.Ability.Effects", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotAbilityEffects::RunTest(const FString& Parameters)
{
	FDuel Room;
	const auto Ready = [&](const char* Name, double Distance) {
		Room.Become(Name);
		Room.Stand(Distance);
		Room.Wait(0.1);
	};
	Ready("runner", -1.0);
	Room.Move.forward = 1;
	Room.Move.sprint = true;
	Room.Ult();
	Room.Wait(0.4);
	TestNearlyEqual(TEXT("全力疾走の速さ"), Room.A().GetVelocity().Size2D() / 100.0, Data().player.sprint_speed * Data().abilities.at("runner_overdrive").speed_multiplier, 0.05);

	Ready("bruiser", 3.0);
	Room.Ult();
	Room.A().GetBody()->ApplyDamage(100, Room.B().GetBody());
	TestEqual(TEXT("装甲で半分になる"), Room.A().GetBody()->GetMaxHealth() - Room.A().GetBody()->GetHealth(), 50);
	TestTrue(TEXT("落ちたときは装甲が効かない"), Room.A().GetBody()->ApplyDamage(Room.A().GetBody()->GetMaxHealth(), nullptr) == EHurt::Downed);
	Room.Tick();
	TestFalse(TEXT("倒れると効果が消える"), Room.AbilitiesOf(Room.A()).is_active(riot::AbilitySlot::Ult));
	Room.Wait(Data().versus.respawn_delay + 0.2);
	TestEqual(TEXT("生き返ると満タン"), Room.A().GetBody()->GetHealth(), Data().characters.at("bruiser").max_health);

	Ready("glitch", 3.0);
	Room.Skill();
	TestEqual(TEXT("探知の半径"), Room.AbilitiesOf(Room.A()).reveal_radius(), 20.0);
	Room.Ult();
	TestTrue(TEXT("全域を映す"), Room.AbilitiesOf(Room.A()).reveal_radius() < 0.0);

	const riot::AbilitySettings& Blade = Data().abilities.at("viper_blade");
	const double Reach = Data().fists.punch_range * Blade.melee_range_multiplier;
	Ready("viper", Reach - 0.1);
	Room.Ult();
	Room.Wait(0.5);
	Room.Punch();
	TestEqual(TEXT("刀の威力と届く距離"), Room.B().GetBody()->GetMaxHealth() - Room.B().GetBody()->GetHealth(), FMath::RoundToInt32(Data().fists.punch_damage * Blade.melee_damage_multiplier));

	Ready("medic", 3.0);
	const int32 Full = Data().characters.at("medic").max_health;
	Room.A().GetBody()->ApplyDamage(Full - 20, Room.B().GetBody());
	Room.Skill();
	TestEqual(TEXT("回復注射"), Room.A().GetBody()->GetHealth(), 20 + Data().abilities.at("medic_stim").heal_amount);
	Room.Ult();
	TestEqual(TEXT("全身修復で満タン"), Room.A().GetBody()->GetHealth(), Full);
	Room.A().GetBody()->ApplyDamage(150, Room.B().GetBody());
	Room.Wait(2.0);
	TestNearlyEqual(TEXT("その後も戻り続ける"), static_cast<double>(Room.A().GetBody()->GetHealth()), Full - 150 + Data().abilities.at("medic_repair").heal_per_second * 2.0, 3.0);
	return true;
}

// 周りに効く技: 衝撃波、重力場、停電、冷却弾、光学迷彩。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotAbilityAround, "Riot.Ability.Around", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotAbilityAround::RunTest(const FString& Parameters)
{
	FDuel Room;
	const auto Ready = [&](const char* Name, double Distance) {
		Room.Become(Name);
		Room.B().GetWeapon()->GetCombat().reset();
		Room.Stand(Distance);
		Room.Wait(0.1);
	};
	const auto Lost = [&] { return Room.B().GetBody()->GetMaxHealth() - Room.B().GetBody()->GetHealth(); };
	// B を、A の正面の壁の向こうに立たせる。
	const auto Hide = [&](double Behind) {
		FHitResult Wall;
		const FVector Eye = Room.A().GetPawnViewLocation();
		if (!Room.World->LineTraceSingleByChannel(Wall, Eye, Eye + Room.Forward * 10000.0, ECC_Visibility)) { return false; }
		Room.A().SetActorLocation(Room.A().GetActorLocation() + Room.Forward * (Wall.Distance - 60.0), false, nullptr, ETeleportType::TeleportPhysics);
		Room.B().GetRiotMovement()->DisableMovement();
		Room.B().SetActorLocation(Room.A().GetActorLocation() + Room.Forward * Behind, false, nullptr, ETeleportType::TeleportPhysics);
		Room.Tick();
		return Room.World->LineTraceTestByChannel(Room.A().GetActorLocation(), Room.B().GetActorLocation(), ECC_Visibility);
	};
	const riot::AbilityExtra& Shock = Data().abilities.at("ballast_shock").extra;
	const riot::AbilitySettings& Field = Data().abilities.at("ballast_field");
	const riot::AbilityExtra& Dark = Data().abilities.at("cryo_blackout").extra;
	Ready("ballast", 3.0);
	const FVector Before = Room.B().GetActorLocation();
	Room.Skill();
	TestEqual(TEXT("衝撃波の威力"), Lost(), Shock.shock_damage);
	Room.Wait(0.4);
	TestTrue(TEXT("外へ押し飛ばす"), ((Room.B().GetActorLocation() - Before) | Room.Forward) > 200.0);
	TestEqual(TEXT("本人は傷つかない"), Room.A().GetBody()->GetHealth(), Room.A().GetBody()->GetMaxHealth());
	Ready("ballast", Shock.shock_radius + 1.5);
	Room.Skill();
	TestEqual(TEXT("離れていれば届かない"), Lost(), 0);

	Ready("ballast", 3.0);
	Room.Ult();
	Room.Wait(2.1);
	TestTrue(FString::Printf(TEXT("重力場が削り続ける (%d)"), Lost()), FMath::Abs(Lost() - 4 * Field.extra.field_damage) <= Field.extra.field_damage);
	TestNearlyEqual(TEXT("重力場が遅くする"), Room.AbilitiesOf(Room.B()).speed_multiplier(), Field.extra.slow_scale, 0.001);
	TestFalse(TEXT("本人は遅くならない"), Room.AbilitiesOf(Room.A()).is_slowed());
	Room.B().SetActorLocation(FVector(0.0, 0.0, 6000.0), false, nullptr, ETeleportType::TeleportPhysics);
	Room.Wait(Field.extra.slow_time + 0.2);
	TestFalse(TEXT("出れば元の速さに戻る"), Room.AbilitiesOf(Room.B()).is_slowed());

	Ready("cryo", 6.0);
	Room.Ult();
	TestTrue(TEXT("停電で技を使えず、遅い"), Room.AbilitiesOf(Room.B()).is_silenced() && Room.AbilitiesOf(Room.B()).is_slowed() && Lost() == 0);
	TestFalse(TEXT("本人は技を使える"), Room.AbilitiesOf(Room.A()).is_silenced());

	// ダメージのある衝撃波は壁で止まり、停電は越える。
	Ready("ballast", -1.0);
	if (TestTrue(TEXT("間に壁がある"), Hide(200.0)))
	{
		Room.Skill();
		TestEqual(TEXT("衝撃波は壁で止まる"), Lost(), 0);
	}
	Ready("cryo", -1.0);
	if (TestTrue(TEXT("間に壁がある"), Hide(200.0)))
	{
		Room.Ult();
		TestTrue(TEXT("停電は壁を越える"), Room.AbilitiesOf(Room.B()).is_silenced());
	}

	// 冷却弾: 当たった所に凍った床が残り、上の相手だけが遅くなる。
	const riot::ProjectileSettings& Frost = Data().projectiles.at("frost");
	Ready("cryo", 4.0);
	Room.Skill();
	Room.Wait(0.8);
	const TArray<TObjectPtr<ARiotCloud>>& Clouds = Room.World->GetSubsystem<URiotWorld>()->Clouds;
	if (TestTrue(TEXT("凍った床が残る"), Clouds.Num() == 1 && Clouds[0]->IsFrozen()))
	{
		TestEqual(TEXT("当たった威力"), Lost(), Frost.damage);
		Room.B().SetActorLocation(Clouds[0]->GetActorLocation() + FVector(0.0, 0.0, 95.0), false, nullptr, ETeleportType::TeleportPhysics);
		Room.Wait(0.3);
		TestNearlyEqual(TEXT("床の上は遅い"), Room.AbilitiesOf(Room.B()).speed_multiplier(), Frost.cloud_slow_scale, 0.001);
		Room.A().SetActorLocation(Clouds[0]->GetActorLocation() + Room.Forward * -150.0 + FVector(0.0, 0.0, 95.0), false, nullptr, ETeleportType::TeleportPhysics);
		Room.Wait(0.3);
		TestFalse(TEXT("撃った本人は遅くならない"), Room.AbilitiesOf(Room.A()).is_slowed());
	}

	// 光学迷彩: 遠くからは見えず、近くからは見える。撃つと解ける。
	const double Near = Data().abilities.at("shade_cloak").extra.cloak_distance * 100.0;
	Ready("shade", 6.0);
	const auto Hidden = [&](double Away) { return Room.A().GetBody()->IsCloakedFrom(Room.A().GetActorLocation() + Room.Forward * Away); };
	TestFalse(TEXT("使う前は見える"), Hidden(Near + 100.0));
	Room.Skill();
	Room.Tick();
	TestTrue(TEXT("遠くからは見えない"), Hidden(Near + 100.0));
	TestFalse(TEXT("近くからは見える"), Hidden(Near - 100.0));
	Room.Punch();
	Room.Tick();
	TestFalse(TEXT("撃つと解ける"), Hidden(Near + 100.0));

	// タンクは爆発に強い。
	const auto Rocket = [&](const char* Name) {
		Ready(Name, -1.0);
		const FVector At = Room.A().GetActorLocation();
		ARiotProjectile::Launch(Room.B(), ARiotProjectile::KindOf("rocket"), 1001, RiotUnits::ToCore(At + Room.Forward * 300.0), RiotUnits::DirectionToCore(-Room.Forward));
		Room.Wait(0.5);
		return Room.A().GetBody()->GetMaxHealth() - Room.A().GetBody()->GetHealth();
	};
	const int32 Normal = Rocket("medic"), Tough = Rocket("bruiser");
	TestEqual(TEXT("爆発の直撃"), Normal, Data().projectiles.at("rocket").damage);
	TestEqual(TEXT("タンクは爆発に強い"), Tough, FMath::RoundToInt32(Normal * Data().characters.at("bruiser").role.blast_taken_multiplier));
	return true;
}

// 防壁と砲台: 置く所、止める、壊れる、撃つ、時間で消える、次の試合には残らない。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotAbilityDeploy, "Riot.Ability.Deploy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotAbilityDeploy::RunTest(const FString& Parameters)
{
	FDuel Room;
	const riot::AbilitySettings& Barrier = Data().abilities.at("android_barrier");
	const riot::AbilitySettings& Sentry = Data().abilities.at("android_sentry");
	Room.Become("android");
	Room.Stand(5.0);
	Room.Wait(0.1);
	Room.Skill();
	ARiotDeployable* Wall = Room.Thing();
	if (!TestNotNull(TEXT("防壁が立つ"), Wall)) { return false; }
	TestNearlyEqual(TEXT("防壁の場所"), (Wall->GetActorLocation() - Room.A().GetActorLocation()) | Room.Forward, Barrier.deploy_distance * 100.0, 5.0);
	TestTrue(TEXT("床に立つ"), FMath::Abs(Wall->GetActorLocation().Z) < 3.0);
	using EBroke = ARiotDeployable::EHurt;
	TestTrue(TEXT("置いた人の弾では減らない"), Wall->Hurt(100, &Room.A()) == EBroke::Ignored && Wall->GetHealth() == Barrier.deploy_health);
	// 置いた人が撃つと、弾は防壁で止まる。
	Room.Punch();
	Room.Wait(0.1);
	TestEqual(TEXT("弾は防壁で止まる"), Room.B().GetBody()->GetHealth(), Room.B().GetBody()->GetMaxHealth());
	// 走っても通れない。
	Room.Move.forward = 1;
	Room.Send();
	Room.Wait(1.5);
	TestTrue(TEXT("人も止まる"), ((Room.A().GetActorLocation() - Wall->GetActorLocation()) | Room.Forward) < 0.0);
	Room.Move.forward = 0;
	Room.Send();
	TestTrue(TEXT("相手の弾で減る"), Wall->Hurt(Barrier.deploy_health - 1, &Room.B()) == EBroke::Hit);
	const int32 Points = Room.B().GetPlayerState<ARiotPlayerState>()->Points;
	const double Charge = Room.AbilitiesOf(Room.B()).ult_charge;
	TestTrue(TEXT("壊れる"), Wall->Hurt(5, &Room.B()) == EBroke::Broke);
	Room.Tick();
	TestNull(TEXT("壊れると消える"), Room.Thing());
	TestTrue(TEXT("壊しても得点と ULT に入らない"), Room.B().GetPlayerState<ARiotPlayerState>()->Points == Points && Room.AbilitiesOf(Room.B()).ult_charge - Charge < 0.001);

	Room.Become("android");
	Room.Stand(-1.0);
	Room.Wait(0.1);
	Room.Skill();
	Room.Wait(Barrier.deploy_time - 0.2);
	TestNotNull(TEXT("時間まで立っている"), Room.Thing());
	Room.Wait(0.4);
	TestNull(TEXT("時間で消える"), Room.Thing());

	// 砲台: 相手を撃ち、置いた人は撃たない。倒すと置いた人の得点になる。
	Room.Become("android");
	Room.Stand(6.0);
	Room.Wait(0.1);
	Room.Ult();
	ARiotDeployable* Turret = Room.Thing();
	if (!TestTrue(TEXT("砲台が立つ"), Turret && Turret->IsTurret())) { return false; }
	const int32 Before = Room.A().GetPlayerState<ARiotPlayerState>()->Points;
	Room.Wait(1.0);
	const int32 Lost = Room.B().GetBody()->GetMaxHealth() - Room.B().GetBody()->GetHealth();
	TestTrue(FString::Printf(TEXT("1秒に5発撃つ (%d)"), Lost), Lost >= Sentry.turret_damage * 4 && Lost <= Sentry.turret_damage * 6 && Lost % Sentry.turret_damage == 0);
	TestEqual(TEXT("置いた人は撃たない"), Room.A().GetBody()->GetHealth(), Room.A().GetBody()->GetMaxHealth());
	Room.B().GetBody()->ApplyDamage(Room.B().GetBody()->GetHealth() - 1, Room.B().GetBody());
	Room.Wait(0.4);
	TestTrue(TEXT("倒すと置いた人の得点"), !Room.B().GetBody()->IsAlive() && Room.A().GetPlayerState<ARiotPlayerState>()->Points == Before + 1);
	Room.Mode().BeginMatch();
	Room.Tick();
	TestNull(TEXT("次の試合には残らない"), Room.Thing());
	TestTrue(TEXT("次の試合は技も最初から"), Room.AbilitiesOf(Room.A()).ult_charge < 0.01 && Room.AbilitiesOf(Room.A()).skill_left == 0.0);

	// 壁の前で置いても、壁の向こうへ出ない。
	Room.Become("android");
	Room.Stand(-1.0);
	Room.Wait(0.1);
	for (double Way = 0.0; Way < 360.0; Way += 15.0)
	{
		const FRotator Facing(0.0, Way, 0.0);
		FHitResult Hit;
		const FVector At = Room.A().GetActorLocation();
		if (!Room.World->LineTraceSingleByChannel(Hit, At, At + Facing.Vector() * 10000.0, ECC_Visibility) || FMath::Abs(Hit.ImpactNormal.Z) > 0.1) { continue; }
		Room.A().SetActorLocation(Hit.ImpactPoint - Facing.Vector() * 60.0, false, nullptr, ETeleportType::TeleportPhysics);
		const ARiotDeployable* Near = ARiotDeployable::Place(Room.A(), riot::AbilitySlot::Ult, FMath::DegreesToRadians(Way));
		TestTrue(TEXT("壁の手前に置く"), ((Near->GetActorLocation() - Hit.ImpactPoint) | Facing.Vector()) < 0.0);
		break;
	}
	return true;
}

// 壁ぎわで続けて置くと、体に重なって出る。挟まれずに歩いて出られ、出た後は止まる。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotAbilityDeployOnBody, "Riot.Ability.DeployOnBody", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotAbilityDeployOnBody::RunTest(const FString& Parameters)
{
	FDuel Room;
	Room.Become("android");
	Room.Stand(-1.0);
	Room.Wait(0.1);
	const FVector From = Room.A().GetActorLocation();
	FHitResult Hit;
	FVector Ahead = Room.Forward;
	for (double Way = 0.0; Way < 360.0; Way += 15.0)
	{
		Ahead = FRotator(0.0, Way, 0.0).Vector();
		if (Room.World->LineTraceSingleByChannel(Hit, From, From + Ahead * 10000.0, ECC_Visibility) && FMath::Abs(Hit.ImpactNormal | Ahead) > 0.99) { break; }
	}
	const double Radius = Room.A().GetSimpleCollisionRadius();
	const FVector Start = Hit.ImpactPoint - Ahead * (Radius + 3.0);
	Room.A().SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	Room.Move.yaw = FMath::DegreesToRadians(Ahead.Rotation().Yaw);
	ARiotDeployable* Wall = ARiotDeployable::Place(Room.A(), riot::AbilitySlot::Skill, Room.Move.yaw);
	TestTrue(TEXT("体に重なって出る"), FVector::Dist2D(Wall->GetActorLocation(), Start) < Radius);
	// 防壁に挟まれた体の上へ、向きを変えてもう2つ。
	ARiotDeployable::Place(Room.A(), riot::AbilitySlot::Skill, Room.Move.yaw + riot::Pi * 0.25);
	ARiotDeployable::Place(Room.A(), riot::AbilitySlot::Ult, Room.Move.yaw);
	Room.Move.forward = -1;
	Room.Send();
	Room.Wait(1.0);
	const double Out = (Start - Room.A().GetActorLocation()) | Ahead;
	TestTrue(FString::Printf(TEXT("歩いて出られる (%.0f cm)"), Out), Out > 150.0);
	Room.Move.forward = 1;
	Room.Send();
	Room.Wait(1.2);
	const double Left = (Wall->GetActorLocation() - Room.A().GetActorLocation()) | Ahead;
	TestTrue(FString::Printf(TEXT("出た後は止まる (%.0f cm)"), Left), Left > Radius - 2.0);
	return true;
}

#endif
