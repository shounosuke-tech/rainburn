#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RiotBodyComponent.h"
#include "RiotCloud.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"
#include "RiotMapActor.h"
#include "RiotMovementComponent.h"
#include "RiotProjectile.h"
#include "RiotRoom.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"

using namespace RiotRoom;

namespace
{
const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
const riot::ProjectileSettings& Shell(const char* Name) { return Data().projectiles.at(Name); }

// 止めたボット2体。A が投げる、撃つ。B は標的。
class FRange : public FRoom
{
public:
	explicit FRange(int32 Bots = 2) : FRoom(FString::Printf(TEXT("RiotMap=arena?RiotBots=%d"), Bots))
	{
		for (ARiotCharacter* Body : Bodies()) { Body->GetController()->SetActorTickEnabled(false); }
		Wait(Data().versus.spawn_protection_time + 0.2);
	}
	ARiotCharacter& A() const { return *Bodies()[0]; }
	ARiotCharacter& B() const { return *Bodies()[1]; }
	URiotWorld& Things() const { return *World->GetSubsystem<URiotWorld>(); }
	static riot::Combat& Of(const ARiotCharacter& Who) { return Who.GetWeapon()->GetCombat(); }
	static int32 Lost(const ARiotCharacter& Who) { return Who.GetBody()->GetMaxHealth() - Who.GetBody()->GetHealth(); }

	// A を広い所に立たせ、B を Distance (m) 前に置く。遠ざけるなら負。前に投げた物は片付ける。
	bool Stand(double Distance, double Pitch = 0.0)
	{
		Things().ClearFlying();
		FVector At;
		if (!FindOpen(World, 8.0, At, Forward)) { return false; }
		for (ARiotCharacter* Body : Bodies())
		{
			Body->SetCharacter(0);
			Body->GetBody()->Revive();
			Of(*Body).reset();
			Body->GetRiotMovement()->Velocity = FVector::ZeroVector;
		}
		A().SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
		B().SetActorLocation(Distance > 0.0 ? At + Forward * Distance * 100.0 : FVector(0.0, 0.0, 6000.0), false, nullptr, ETeleportType::TeleportPhysics);
		Look(Pitch);
		Wait(0.1);
		return true;
	}
	void Look(double Pitch)
	{
		const FRotator Facing(Pitch, Forward.Rotation().Yaw, 0.0);
		A().GetController()->SetControlRotation(Facing);
		A().SetActorRotation(FRotator(0.0, Facing.Yaw, 0.0));
		Input.pitch = FMath::DegreesToRadians(Pitch);
		riot::motion::MoveInput Move;
		Move.yaw = FMath::DegreesToRadians(Facing.Yaw);
		A().GetRiotMovement()->SetMoveInput(Move);
		Send();
	}
	void Send() { A().GetRiotMovement()->SetCombatInput(Input); }
	void Press(uint8& Count)
	{
		Count = (Count + 1) & 3;
		Input.view_time = World->GetTimeSeconds();
		Send();
		Tick();
	}
	static int32 KindOf(const char* Name)
	{
		const auto& All = Data().throwing.throwables;
		return static_cast<int32>(std::find(All.begin(), All.end(), Name) - All.begin());
	}
	void Throw(const char* Name)
	{
		Of(A()).take_throwable(KindOf(Name));
		Press(Input.throw_presses);
	}
	void Hold(const char* Gun)
	{
		const auto& Guns = Data().versus.weapons;
		Of(A()).equip(1, static_cast<int32>(std::find(Guns.begin(), Guns.end(), Gun) - Guns.begin()), 3);
		Wait(1.0);
	}
	void Rocket()
	{
		Hold("rocket");
		Press(Input.fire_presses);
	}
	// 飛んでいる物がなくなるまで。
	bool Land(double Most = 6.0)
	{
		for (double Time = 0.0; Time < Most && !Things().Projectiles.IsEmpty(); Time += Step) { Tick(); }
		return Things().Projectiles.IsEmpty();
	}
	// B の足元の床に、Name の破裂を起こす。
	void BurstNear(const char* Name, const FVector& At)
	{
		// 真下へ撃ち込む。burst_on_hit でない物は、信管まで転がる。
		ARiotProjectile::Launch(A(), ARiotProjectile::KindOf(Name), 1001, RiotUnits::ToCore(At + FVector(0.0, 0.0, 60.0)), {0.0, 0.0, -1.0});
		Land();
	}

	FVector Forward = FVector::ForwardVector;
	riot::CombatInput Input;
};
} // namespace

// ロケット: 体で破裂し、全威力が入り、押し飛ばす。撃った本人にも半分入り、跳び上がる。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotRocketTest, "Riot.Projectile.Rocket", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotRocketTest::RunTest(const FString& Parameters)
{
	FRange Room;
	const riot::ProjectileSettings& Rocket = Shell("rocket");
	if (!TestTrue(TEXT("空いた所がある"), Room.Stand(7.0))) { return false; }
	Room.Rocket();
	TestEqual(TEXT("1発飛ぶ"), Room.Things().Projectiles.Num(), 1);
	TestEqual(TEXT("撃った瞬間には当たらない"), Room.Lost(Room.B()), 0);
	const FVector Before = Room.B().GetActorLocation();
	TestTrue(TEXT("破裂する"), Room.Land(1.0));
	TestEqual(TEXT("直撃の威力"), Room.Lost(Room.B()), Rocket.damage);
	TestEqual(TEXT("遠くの本人には届かない"), Room.Lost(Room.A()), 0);
	TestTrue(TEXT("撃った人に当たりを知らせる"), Room.A().GetWeapon()->ConfirmedHits > 0);
	Room.Wait(0.3);
	TestTrue(TEXT("押し飛ばす"), ((Room.B().GetActorLocation() - Before) | Room.Forward) > 50.0);

	Room.Stand(-1.0, -88.0);
	const double Floor = Room.A().GetActorLocation().Z;
	Room.Rocket();
	Room.Land(1.0);
	const int32 Self = Room.Lost(Room.A());
	TestTrue(FString::Printf(TEXT("足元に撃つと、本人には半分までのダメージ (%d)"), Self), Self > 0 && Self <= FMath::RoundToInt32(Rocket.damage * Rocket.self_damage));
	double Top = Floor;
	for (int32 i = 0; i < 60; ++i)
	{
		Room.Tick();
		Top = FMath::Max(Top, Room.A().GetActorLocation().Z);
	}
	TestTrue(FString::Printf(TEXT("ロケットで跳べる (%.0f cm)"), Top - Floor), Top - Floor > 120.0);
	return true;
}

// オーメン: ゆっくり飛び、触れると満タンのいちばん硬い相手も倒れる。よければ当たらず、本人は傷つかない。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotOmenTest, "Riot.Projectile.Omen", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotOmenTest::RunTest(const FString& Parameters)
{
	FRange Room;
	const riot::ProjectileSettings& Orb = Shell("omen");
	const auto& Who = Data().versus.characters;
	const auto Shoot = [&](double Aside) {
		Room.Stand(7.0);
		Room.B().SetCharacter(static_cast<int32>(std::find(Who.begin(), Who.end(), "bruiser") - Who.begin()));
		Room.B().GetBody()->Revive();
		Room.B().SetActorLocation(Room.B().GetActorLocation() + FVector::CrossProduct(FVector::UpVector, Room.Forward) * Aside, false, nullptr, ETeleportType::TeleportPhysics);
		Room.Hold("omen");
		Room.Input.fire_presses = (Room.Input.fire_presses + 1) & 3;
		Room.Send();
		Room.Tick();
	};
	if (!TestTrue(TEXT("空いた所がある"), Room.Stand(7.0))) { return false; }
	Shoot(0.0);
	TestEqual(TEXT("1発飛ぶ"), Room.Things().Projectiles.Num(), 1);
	Room.Wait(5.0 / Orb.speed);
	TestTrue(TEXT("着くまでは生きている"), Room.B().GetBody()->IsAlive() && Room.Things().Projectiles.Num() == 1);
	Room.Land();
	TestFalse(TEXT("触れると倒れる"), Room.B().GetBody()->IsAlive());
	TestEqual(TEXT("本人は傷つかない"), Room.Lost(Room.A()), 0);
	Shoot(130.0);
	Room.Land(8.0);
	TestTrue(TEXT("横によければ当たらない"), Room.B().GetBody()->IsAlive() && Room.Lost(Room.B()) == 0);
	Room.Stand(-1.0, -88.0);
	Room.Hold("omen");
	Room.Press(Room.Input.fire_presses);
	Room.Land();
	TestEqual(TEXT("足元に撃っても本人は傷つかない"), Room.Lost(Room.A()), 0);
	return true;
}

// 跳ね返って自分の頭に戻った弾は、胴の威力。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotBounceBackTest, "Riot.Weapon.BounceBack", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotBounceBackTest::RunTest(const FString& Parameters)
{
	FRange Room;
	if (!TestTrue(TEXT("空いた所がある"), Room.Stand(-1.0))) { return false; }
	FHitResult Wall;
	const FVector Eye = Room.A().GetPawnViewLocation();
	if (!TestTrue(TEXT("正面に壁がある"), Room.World->LineTraceSingleByChannel(Wall, Eye, Eye + Room.Forward * 10000.0, ECC_Visibility))) { return false; }
	// 壁の正面、2 m 手前に立ち、まっすぐ撃つ。
	Room.A().SetActorLocation(Room.A().GetActorLocation() + Room.Forward * (Wall.Distance - 200.0), false, nullptr, ETeleportType::TeleportPhysics);
	Room.Forward = -Wall.ImpactNormal;
	Room.Look(0.0);
	Room.Hold("ricochet");
	Room.Input.aim = true;
	Room.Send();
	Room.Wait(0.5);
	Room.Press(Room.Input.fire_presses);
	TestEqual(TEXT("自分に返ると胴の威力"), Room.Lost(Room.A()), Data().weapons.at("ricochet").damage);
	return true;
}

// レールガン: 溜め終わるまで出ず、出た弾は並んだ2人を突き抜ける。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotPierceTest, "Riot.Weapon.Pierce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotPierceTest::RunTest(const FString& Parameters)
{
	FRange Room(3);
	const riot::WeaponSettings& Gun = Data().weapons.at("railgun");
	if (!TestTrue(TEXT("空いた所がある"), Room.Stand(5.0))) { return false; }
	ARiotCharacter& Behind = *Room.Bodies()[2];
	Behind.SetActorLocation(Room.B().GetActorLocation() + Room.Forward * 200.0, false, nullptr, ETeleportType::TeleportPhysics);
	Room.Hold("railgun");
	const auto Pull = [&](double Seconds) {
		Room.Input.fire = true;
		Room.Press(Room.Input.fire_presses);
		Room.Wait(Seconds);
	};
	Pull(Gun.trigger.charge_time * 0.6);
	TestTrue(TEXT("溜めている"), FRange::Of(Room.A()).loadout.held().charge_share() > 0.3);
	Room.Input.fire = false;
	Room.Send();
	Room.Wait(0.5);
	TestEqual(TEXT("途中で離すと撃たない"), Room.Lost(Room.B()), 0);
	Pull(Gun.trigger.charge_time + 0.1);
	TestTrue(FString::Printf(TEXT("手前の人に当たる (%d)"), Room.Lost(Room.B())), !Room.B().GetBody()->IsAlive());
	TestTrue(FString::Printf(TEXT("奥の人にも当たる (%d)"), Room.Lost(Behind)), !Behind.GetBody()->IsAlive());

	// 防壁を貫き、後ろの人に当たる。防壁も減る。
	Room.Stand(5.0);
	Behind.SetActorLocation(FVector(0.0, 0.0, 6000.0), false, nullptr, ETeleportType::TeleportPhysics);
	const auto& Who = Data().versus.characters;
	Room.B().SetCharacter(static_cast<int32>(std::find(Who.begin(), Who.end(), "android") - Who.begin()));
	ARiotDeployable* Shield = ARiotDeployable::Place(Room.B(), riot::AbilitySlot::Skill, FMath::DegreesToRadians((-Room.Forward).Rotation().Yaw));
	Room.Tick();
	const int32 Full = Shield->GetHealth();
	const auto Shot = [&](const char* Name) {
		Room.Input.fire = false;
		// 腰だめの散りで外れないように、のぞき込む。
		Room.Input.aim = true;
		Room.Hold(Name);
		Pull(Gun.trigger.charge_time + 0.1);
		Room.Input.fire = false;
		Room.Send();
	};
	Shot("railgun");
	TestEqual(TEXT("防壁が1回だけ減る"), Full - Shield->GetHealth(), Gun.damage);
	TestTrue(TEXT("防壁の後ろの人に当たる"), !Room.B().GetBody()->IsAlive());
	Shield->Destroy();

	// 壁の向こうの人に当たる。ほかの銃は壁で止まる。
	const auto Hide = [&] {
		Room.Stand(-1.0);
		FHitResult Wall;
		const FVector Eye = Room.A().GetPawnViewLocation();
		if (!Room.World->LineTraceSingleByChannel(Wall, Eye, Eye + Room.Forward * 10000.0, ECC_Visibility)) { return false; }
		Room.B().GetRiotMovement()->DisableMovement();
		Room.B().SetActorLocation(Room.A().GetActorLocation() + Room.Forward * (Wall.Distance + 300.0), false, nullptr, ETeleportType::TeleportPhysics);
		Room.Wait(0.1);
		return Room.World->LineTraceTestByChannel(Eye, Room.B().GetPawnViewLocation(), ECC_Visibility);
	};
	if (!TestTrue(TEXT("間に壁がある"), Hide())) { return false; }
	Shot("marksman");
	TestEqual(TEXT("ほかの銃は壁で止まる"), Room.Lost(Room.B()), 0);
	TestTrue(TEXT("間に壁がある"), Hide());
	Shot("railgun");
	TestTrue(FString::Printf(TEXT("壁の向こうの人に当たる (A %s, B %s)"), *Room.A().GetActorLocation().ToString(), *Room.B().GetActorLocation().ToString()), !Room.B().GetBody()->IsAlive());
	return true;
}

// 足音: 走ると鳴り、止まると鳴らない。床で音が変わる。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotStepsTest, "Riot.Sound.Footsteps", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotStepsTest::RunTest(const FString& Parameters)
{
	FRange Room;
	if (!TestTrue(TEXT("空いた所がある"), Room.Stand(-1.0))) { return false; }
	URiotBodyComponent& Body = *Room.A().GetBody();
	Room.Wait(0.5);
	const int32 Before = Body.StepCount;
	Room.Wait(1.0);
	TestEqual(TEXT("立っていると鳴らない"), Body.StepCount, Before);
	riot::motion::MoveInput Move;
	Move.yaw = FMath::DegreesToRadians(Room.Forward.Rotation().Yaw);
	Move.forward = 1.0;
	Room.A().GetRiotMovement()->SetMoveInput(Move);
	Room.Wait(1.0);
	TestTrue(FString::Printf(TEXT("走ると鳴る (%d 歩)"), Body.StepCount - Before), Body.StepCount - Before >= 2 && Body.StepCount - Before <= 6);
	TestTrue(FString::Printf(TEXT("足音の名前 (%hs)"), Body.LastStep.c_str()), Body.LastStep.starts_with("step_"));

	// 銃の置き場所と復活地点の床の、音の種類を数える。
	TMap<FName, int32> Kinds;
	for (const TCHAR* Map : {TEXT("alley"), TEXT("chemical"), TEXT("ruins")})
	{
		FRoom Other(FString::Printf(TEXT("RiotMap=%s?RiotBots=2"), Map));
		riot::MapData Shapes;
		ARiotMapActor::LoadMap(Map, Shapes);
		for (const ARiotMapActor* Place : TActorRange<ARiotMapActor>(Other.World))
		{
			for (const auto& Spawn : Shapes.spawns)
			{
				const FName Kind = Place->StepAt(RiotUnits::ToUnreal(Spawn.pos));
				TestTrue(FString::Printf(TEXT("%s の床の音が決まっている"), Map), !Kind.IsNone());
				++Kinds.FindOrAdd(Kind);
			}
		}
	}
	for (const std::string& Surface : Data().footsteps.surfaces) { TestTrue(FString::Printf(TEXT("%hs の床がある"), Surface.c_str()), Kinds.Contains(FName(Surface.c_str()))); }
	return true;
}

// 投げ物: 1個減る、転がって信管で破裂、壁の向こうには届かない、技を止める、煙と炎が残って消える。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotThrowTest, "Riot.Projectile.Throw", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotThrowTest::RunTest(const FString& Parameters)
{
	FRange Room;
	const riot::ProjectileSettings& Frag = Shell("frag");
	if (!TestTrue(TEXT("空いた所がある"), Room.Stand(-1.0))) { return false; }
	TestEqual(TEXT("始めは1個"), Room.Of(Room.A()).pouch_count(), 1);
	Room.Press(Room.Input.throw_presses);
	TestTrue(TEXT("投げると減る"), Room.Of(Room.A()).pouch_count() == 0 && Room.Things().Projectiles.Num() == 1);
	Room.Wait(Frag.fuse - 0.3);
	TestEqual(TEXT("信管までは残る"), Room.Things().Projectiles.Num(), 1);
	const double Low = Room.Things().Projectiles[0]->GetActorLocation().Z;
	TestTrue(FString::Printf(TEXT("床の上にある (%.0f cm)"), Low), Low > 0.0);
	Room.Wait(0.5);
	TestEqual(TEXT("信管で破裂する"), Room.Things().Projectiles.Num(), 0);
	Room.Wait(0.5);
	Room.Press(Room.Input.throw_presses);
	TestEqual(TEXT("なければ投げられない"), Room.Things().Projectiles.Num(), 0);

	// 足元の爆風。間に防壁があれば届かず、防壁が減る。
	Room.Stand(5.0);
	const FVector Near = Room.B().GetRiotMovement()->GetFeet() - Room.Forward * 250.0;
	Room.BurstNear("frag", Near);
	const int32 Open = Room.Lost(Room.B());
	TestTrue(FString::Printf(TEXT("離れるほど弱い (%d)"), Open), Open > 0 && Open < Frag.damage);
	Room.Stand(5.0);
	Room.B().SetCharacter(static_cast<int32>(std::find(Data().versus.characters.begin(), Data().versus.characters.end(), "android") - Data().versus.characters.begin()));
	ARiotDeployable* Wall = ARiotDeployable::Place(Room.B(), riot::AbilitySlot::Skill, FMath::DegreesToRadians((-Room.Forward).Rotation().Yaw));
	Room.Tick();
	const int32 Full = Wall->GetHealth();
	Room.BurstNear("frag", Wall->GetActorLocation() - Room.Forward * 100.0);
	TestEqual(TEXT("防壁の後ろには届かない"), Room.Lost(Room.B()), 0);
	TestTrue(TEXT("防壁は減る"), Wall->GetHealth() < Full);
	Wall->Destroy();

	// 電磁: 技が使えなくなり、時間で戻る。
	Room.Stand(5.0);
	Room.BurstNear("emp", Room.B().GetRiotMovement()->GetFeet() - Room.Forward * 150.0);
	riot::AbilityState& Jammed = Room.Of(Room.B()).abilities;
	Jammed.skill_left = 0.0;
	TestTrue(TEXT("技を止める"), Jammed.is_silenced() && !Jammed.can_use(riot::AbilitySlot::Skill));
	Room.Wait(Shell("emp").silence_time + 0.1);
	TestTrue(TEXT("時間で戻る"), Jammed.can_use(riot::AbilitySlot::Skill));

	// 煙: 間の視線をさえぎり、消える。
	Room.Stand(7.0);
	const FVector Eye = Room.A().GetPawnViewLocation(), Other = Room.B().GetPawnViewLocation();
	TestFalse(TEXT("始めは見える"), Room.Things().IsSmoked(Eye, Other));
	Room.BurstNear("smoke", (Room.A().GetRiotMovement()->GetFeet() + Room.B().GetRiotMovement()->GetFeet()) * 0.5);
	Room.Wait(0.7);
	TestTrue(TEXT("煙がさえぎる"), Room.Things().Clouds.Num() == 1 && Room.Things().IsSmoked(Eye, Other));
	TestTrue(TEXT("煙では減らない"), Room.Lost(Room.A()) == 0 && Room.Lost(Room.B()) == 0);
	Room.Wait(Shell("smoke").cloud_time);
	TestTrue(TEXT("煙は消える"), Room.Things().Clouds.IsEmpty() && !Room.Things().IsSmoked(Eye, Other));

	// 炎: 立っていると減り続け、本人は半分。次の試合には残らない。
	Room.Stand(5.0);
	const riot::ProjectileSettings& Fire = Shell("fire");
	Room.BurstNear("fire", Room.B().GetRiotMovement()->GetFeet() - Room.Forward * 100.0);
	const int32 First = Room.Lost(Room.B());
	Room.Wait(1.02);
	const int32 Burnt = Room.Lost(Room.B()) - First;
	const int32 Each = Fire.cloud_damage, Times = FMath::RoundToInt32(1.0 / Fire.cloud_interval);
	TestTrue(FString::Printf(TEXT("1秒立つと燃える (%d)"), Burnt), FMath::Abs(Burnt - Each * Times) <= Each);
	Room.B().SetActorLocation(FVector(0.0, 0.0, 6000.0), false, nullptr, ETeleportType::TeleportPhysics);
	const int32 Before = Room.Lost(Room.A());
	Room.A().SetActorLocation(Room.Things().Clouds[0]->GetActorLocation() + FVector(0.0, 0.0, 95.0), false, nullptr, ETeleportType::TeleportPhysics);
	Room.Wait(1.02);
	const int32 Own = Room.Lost(Room.A()) - Before;
	TestTrue(FString::Printf(TEXT("投げた本人は半分 (%d)"), Own), FMath::Abs(Own - Each * Times * Fire.self_damage) <= Each);
	Room.Mode().BeginMatch();
	Room.Tick();
	TestTrue(TEXT("次の試合には残らない"), Room.Things().Clouds.IsEmpty() && Room.Things().Projectiles.IsEmpty());
	return true;
}

#endif
