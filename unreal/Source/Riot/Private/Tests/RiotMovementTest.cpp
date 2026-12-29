#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "RiotCharacter.h"
#include "RiotDataSubsystem.h"
#include "RiotMapActor.h"
#include "RiotMovementComponent.h"
#include "RiotUnits.h"

#if WITH_DEV_AUTOMATION_TESTS

// Godot 版の tests/run_tests.gd の移動の場面を、同じ寸法で作る。
// 位置と大きさは Godot の座標 (X 右、Y 上、Z 後ろ、m) で書き、Unreal へ変える。見比べやすくするため。
namespace
{
using riot::motion::MoveInput;

FVector FromGodot(double X, double Y, double Z) { return FVector(-Z, X, Y) * RiotUnits::CmPerMeter; }

class FStage
{
public:
	explicit FStage(int32 InRate) : Rate(InRate), S(GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().player)
	{
		World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("RiotMovementTest"));
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		// ゲームモードのない世界では BeginPlay() だけだと始まらず、体が動かない。
		World->GetWorldSettings()->NotifyBeginPlay();
	}
	~FStage()
	{
		World->EndPlay(EEndPlayReason::Quit);
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	void Box(double X, double Y, double Z, double SizeX, double SizeY, double SizeZ, double Pitch = 0.0)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Shape = NewObject<UBoxComponent>(Actor);
		Shape->SetBoxExtent(FVector(SizeZ, SizeX, SizeY) * RiotUnits::CmPerMeter * 0.5);
		Shape->SetCollisionProfileName(TEXT("BlockAll"));
		Shape->SetWorldLocationAndRotation(FromGodot(X, Y, Z), FRotator(Pitch, 0.0, 0.0));
		Actor->SetRootComponent(Shape);
		Shape->RegisterComponent();
	}

	// 足元の位置に置き、落ち着くまで待つ。yaw は右回りが正 (度)。
	void Place(double X, double Y, double Z, double YawDegrees = 0.0)
	{
		Input = {};
		Input.yaw = FMath::DegreesToRadians(YawDegrees);
		const FVector Center = FromGodot(X, Y + riot::motion::StandHeight * 0.5, Z);
		if (!Body)
		{
			Body = World->SpawnActor<ARiotCharacter>(Center, FRotator::ZeroRotator);
		}
		Body->SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
		Move().StopMovementImmediately();
		Move().SetMovementMode(MOVE_Falling);
		Wait(0.5);
	}

	void Step()
	{
		MoveInput Now = Input;
		Now.jump_pressed = Input.jump_held && !bWasHeld;
		bWasHeld = Input.jump_held;
		Move().SetMoveInput(Now);
		++GFrameCounter;
		World->Tick(LEVELTICK_All, 1.0f / Rate);
	}
	int32 Ticks(double Seconds) const { return FMath::CeilToInt32(Seconds * Rate - 1e-6); }
	void Wait(double Seconds)
	{
		for (int32 i = Ticks(Seconds); i > 0; --i) { Step(); }
	}
	void TapJump()
	{
		Input.jump_held = true;
		Step();
		Input.jump_held = false;
	}

	URiotMovementComponent& Move() const { return *Body->GetRiotMovement(); }
	double Speed() const { return Move().Velocity.Size2D() / RiotUnits::CmPerMeter; }
	bool OnFloor() const { return Move().IsMovingOnGround(); }
	// 足元の位置。Godot の座標。Unreal の体は床から約 2 cm 浮いて立つ。
	double X() const { return Move().GetFeet().Y / RiotUnits::CmPerMeter; }
	double Height() const { return Move().GetFeet().Z / RiotUnits::CmPerMeter; }
	double Z() const { return -Move().GetFeet().X / RiotUnits::CmPerMeter; }
	bool StandsAt(double Y) const { return OnFloor() && FMath::Abs(Height() - Y) < 0.04; }

	const int32 Rate;
	const riot::PlayerSettings& S;
	UWorld* World = nullptr;
	ARiotCharacter* Body = nullptr;
	MoveInput Input;
	bool bWasHeld = false;
};

// Godot 版 scenes/test_room.tscn の、移動に使う部分。
void BuildRoom(FStage& T)
{
	T.Box(0, -0.25, -10, 18, 0.5, 38);
	T.Box(0, 2.5, 8.25, 17, 5, 0.5);
	T.Box(8.25, 2.5, 0, 0.5, 5, 16);
	T.Box(-8.25, 2.5, 0, 0.5, 5, 16);
	T.Box(-5, 0.5, -4, 3, 1, 3);
	T.Box(-6, 0.15, 2.6, 3, 0.3, 1.2);
	T.Box(-6, 0.3, 3.8, 3, 0.6, 1.2);
	T.Box(-6, 0.45, 5, 3, 0.9, 1.2);
	T.Box(5.5, 0.75, -5.5, 5, 1.5, 5);
	T.Box(5.5, 0.000936658, -1.2809, 3, 1.6, 4.272, 20.556);
	T.Box(4.5, 0.6, 5, 0.5, 1.2, 3);
	T.Box(6.5, 0.6, 5, 0.5, 1.2, 3);
	T.Box(5.5, 1.35, 5, 2.5, 0.3, 3);
}

// 高さ Height の壁へ向かい、手前 Gap (m) で跳ぶ。登り切れたら true。
bool JumpAtWall(int32 Rate, double Height, bool bSprint, bool bHoldJump, double Gap = 1.0)
{
	FStage T(Rate);
	T.Box(0, -0.25, 0, 40, 0.5, 40);
	T.Box(0, Height * 0.5, -9, 4, Height, 10);
	T.Place(0, 0.05, 3);
	T.Input.forward = 1;
	T.Input.sprint = bSprint;
	for (int32 i = T.Ticks(3.0); i > 0 && T.Z() - riot::motion::BodyRadius + 4.0 > Gap; --i) { T.Step(); }
	T.Input.jump_held = true;
	if (!bHoldJump)
	{
		T.Step();
		T.Step();
		T.Input.jump_held = false;
	}
	T.Wait(1.5);
	return T.StandsAt(Height) && T.Z() < -4.0;
}
} // namespace

#define RIOT_MOVEMENT_TEST(Class, Name) \
	IMPLEMENT_COMPLEX_AUTOMATION_TEST(Class, "Riot.Movement." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter) \
	void Class::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const \
	{ \
		for (const TCHAR* Rate : {TEXT("30"), TEXT("60"), TEXT("144")}) { OutNames.Add(FString(Rate) + TEXT("Hz")); OutCommands.Add(Rate); } \
	} \
	bool Class::RunTest(const FString& Parameters)
#define EXPECT(Ok, Label, Value) TestTrue(FString::Printf(TEXT("%s (%.3f)"), TEXT(Label), static_cast<double>(Value)), Ok)

RIOT_MOVEMENT_TEST(FRiotMoveGround, "Ground")
{
	FStage T(FCString::Atoi(*Parameters));
	BuildRoom(T);
	T.Place(0, 0.05, 6);
	T.Input.forward = 1;
	T.Wait(0.4);
	EXPECT(FMath::Abs(T.Speed() - T.S.walk_speed) < 0.05, "歩きの速さ", T.Speed());
	T.Input.right = 1;
	T.Wait(0.3);
	EXPECT(FMath::Abs(T.Speed() - T.S.walk_speed) < 0.05, "斜めも同じ速さ", T.Speed());
	T.Input.right = 0;
	T.Input.sprint = true;
	T.Wait(0.3);
	EXPECT(FMath::Abs(T.Speed() - T.S.sprint_speed) < 0.05, "走りの速さ", T.Speed());
	T.Input.forward = 0;
	int32 Ticks = 0;
	while (T.Speed() > 0.01 && Ticks < T.Rate) { T.Step(); ++Ticks; }
	EXPECT(Ticks <= FMath::CeilToInt32(0.1 * T.Rate) + 1, "走りから 0.1 秒以内に止まる (回)", Ticks);

	T.Place(0, 0.05, 6);
	const double Start = T.Height();
	double Peak = Start;
	T.Input.jump_held = true;
	for (int32 i = T.Rate; i > 0; --i) { T.Step(); Peak = FMath::Max(Peak, T.Height()); }
	EXPECT(FMath::Abs(Peak - Start - T.S.jump_height) < 0.03, "ジャンプの高さ", Peak - Start);

	T.Place(-5, 0.05, -1.3);
	T.Input.forward = 1;
	T.Input.jump_held = true;
	T.Wait(0.75);
	T.Input.forward = 0;
	T.Wait(0.5);
	EXPECT(T.StandsAt(1.0), "高さ 1 m の台に跳んで乗れる", T.Height());

	T.Place(-5, 0.05, -1.3);
	T.Input.forward = 1;
	T.Wait(1.0);
	EXPECT(T.Height() < 0.05, "1 m の台は歩いて上れない", T.Height());

	T.Place(5.5, 1.0, -1);
	const FVector Before = T.Move().GetFeet();
	T.Wait(2.0);
	EXPECT(Before.Z > 50.0 && FVector::Dist(Before, T.Move().GetFeet()) < 1.0, "坂で滑らない (cm)", FVector::Dist(Before, T.Move().GetFeet()));
	T.Place(5.5, 0.05, 2.5);
	T.Input.forward = 1;
	T.Wait(6.0 / T.S.walk_speed);
	EXPECT(T.Height() > 1.45, "坂を歩いて上れる", T.Height());

	T.Place(7.3, 0.05, 6.5, 45.0);
	const double StartZ = T.Z();
	T.Input.forward = 1;
	T.Wait(4.0 / T.S.walk_speed);
	EXPECT(StartZ - T.Z() > 1.5 && T.X() < 7.7, "壁沿いに進む", StartZ - T.Z());
	return true;
}

RIOT_MOVEMENT_TEST(FRiotMoveStairs, "Stairs")
{
	FStage T(FCString::Atoi(*Parameters));
	BuildRoom(T);
	int32 Airborne = 0, Slow = 0, Wrong = 0;
	for (int32 i = 0; i < 24; ++i)
	{
		const double Angle = -20.0 + 40.0 * i / 23.0;
		T.Place(-6, 0.05, 1.2 + 0.007 * i, 180.0 - Angle);
		T.Input.forward = 1;
		T.Input.sprint = i % 2 == 1;
		const int32 Limit = T.Ticks(3.0), Started = T.Ticks(0.15);
		for (int32 Tick = 0; T.Z() < 5.0 && Tick < Limit; ++Tick)
		{
			T.Step();
			if (Tick > Started)
			{
				Airborne += !T.OnFloor();
				Slow += T.Speed() < T.S.walk_speed * 0.95;
			}
		}
		Wrong += !T.StandsAt(0.9);
		T.Input.yaw = FMath::DegreesToRadians(-Angle);
		for (int32 Tick = 0; T.Z() > 1.3 && Tick < Limit; ++Tick)
		{
			T.Step();
			Airborne += !T.OnFloor();
		}
		Wrong += !T.StandsAt(0.0);
	}
	EXPECT(Wrong == 0, "階段を上り下りできる (失敗の回数)", Wrong);
	EXPECT(Airborne == 0, "階段で浮かない (浮いた更新)", Airborne);
	EXPECT(Slow == 0, "階段を上る途中に減速しない (遅い更新)", Slow);
	return true;
}

RIOT_MOVEMENT_TEST(FRiotMoveCrouch, "Crouch")
{
	FStage T(FCString::Atoi(*Parameters));
	BuildRoom(T);
	T.Place(5.5, 0.05, 2.8, 180.0);
	T.Input.forward = 1;
	T.Wait(1.0);
	EXPECT(T.Z() < 3.2, "立ったままトンネルに入れない", T.Z());
	T.Input.crouch = true;
	T.Input.sprint = true;
	T.Wait(0.8);
	EXPECT(FMath::Abs(T.Speed() - T.S.crouch_speed) < 0.05, "しゃがみの速さ", T.Speed());
	T.Input.crouch = false;
	T.Input.sprint = false;
	T.Wait(0.3);
	EXPECT(T.Move().GetMoveState().crouching && T.OnFloor(), "トンネル内では立ち上がらない", T.Z());
	T.Wait(2.5);
	EXPECT(!T.Move().GetMoveState().crouching && T.Z() > 6.8, "抜けると立ち上がる", T.Z());
	const double Eye = (T.Body->GetPawnViewLocation() - T.Move().GetFeet()).Z / RiotUnits::CmPerMeter;
	EXPECT(FMath::Abs(Eye - riot::motion::StandEyeHeight) < 0.02, "目の高さが戻る", Eye);
	return true;
}

RIOT_MOVEMENT_TEST(FRiotMoveSlide, "Slide")
{
	FStage T(FCString::Atoi(*Parameters));
	BuildRoom(T);
	T.Place(0, 0.05, 6);
	T.Input.forward = 1;
	T.Wait(0.3);
	T.Input.crouch = true;
	T.Wait(0.1);
	EXPECT(!T.Move().GetMoveState().sliding, "歩きからは滑らない", T.Speed());

	const auto Sprint = [&T]() { T.Place(0, 0.05, 6); T.Input.forward = 1; T.Input.sprint = true; T.Wait(0.3); };
	Sprint();
	FVector Start = T.Move().GetFeet();
	T.Input.crouch = true;
	T.Step();
	T.Step();
	const bool bStarted = T.Move().GetMoveState().sliding;
	double Fastest = 0.0;
	for (int32 i = T.Ticks(4.0); i > 0 && T.Move().GetMoveState().sliding; --i) { Fastest = FMath::Max(Fastest, T.Speed()); T.Step(); }
	const double Distance = FVector::Dist2D(Start, T.Move().GetFeet()) / RiotUnits::CmPerMeter;
	EXPECT(bStarted && Fastest > T.S.slide_speed - T.S.slide_deceleration * 0.1, "走りからしゃがむと加速して滑る", Fastest);
	EXPECT(Distance > 5.5 && Distance < 7.0, "滑る距離は 5.5〜7 m", Distance);
	T.Wait(0.2);
	EXPECT(FMath::Abs(T.Speed() - T.S.crouch_speed) < 0.05, "滑り終わるとしゃがみ歩き", T.Speed());

	T.Place(0, 0.05, 6);
	T.Wait(T.S.slide_boost_cooldown);
	Sprint();
	T.Input.crouch = true;
	T.Wait(0.15);
	const double Before = T.Speed();
	T.Input.jump_held = true;
	T.Wait(0.3);
	EXPECT(!T.OnFloor() && Before > T.S.sprint_speed && T.Speed() > Before - T.S.slide_deceleration * 0.06, "スライドジャンプで勢いが残る", T.Speed());
	T.Wait(0.45);
	EXPECT(T.Move().GetMoveState().sliding, "しゃがんだまま着地すると滑り続ける", T.Speed());

	// 滑る → 跳びながら曲がる、を繰り返しても、際限なく速くならない。
	Fastest = 0.0;
	int32 Jumps = 0;
	for (int32 Round = 0; Round < 4; ++Round)
	{
		Sprint();
		T.Input.crouch = true;
		T.Wait(0.1);
		for (int32 i = 0; i < 2 * T.Rate; ++i)
		{
			T.Input.yaw += (i < T.Rate ? 0.8 : -0.8) / T.Rate;
			const bool bWasOnFloor = T.OnFloor();
			T.Input.jump_held = bWasOnFloor && !T.Input.jump_held;
			T.Step();
			Jumps += bWasOnFloor && !T.OnFloor();
			Fastest = FMath::Max(Fastest, T.Speed());
		}
	}
	EXPECT(Jumps >= 8, "連続で跳んだ回数", Jumps);
	EXPECT(Fastest < T.S.slide_speed + 0.05, "繰り返しても上限を超えない", Fastest);
	return true;
}

RIOT_MOVEMENT_TEST(FRiotMoveAir, "Air")
{
	FStage T(FCString::Atoi(*Parameters));
	T.Box(0, -0.25, 0, 80, 0.5, 80);
	const double Run = T.S.sprint_speed;
	const auto Sprint = [&T]() { T.Place(0, 0.05, 30); T.Input.forward = 1; T.Input.sprint = true; T.Wait(0.3); };
	const auto Heading = [&T]() { return FMath::RadiansToDegrees(FMath::Atan2(T.Move().Velocity.Y, T.Move().Velocity.X)); };

	Sprint();
	T.Input.jump_held = true;
	T.Wait(0.1);
	T.Input.forward = 0;
	T.Wait(0.3);
	EXPECT(!T.OnFloor() && FMath::Abs(T.Speed() - Run) < 0.05, "空中でキーを離しても勢いが残る", T.Speed());

	Sprint();
	T.Input.jump_held = true;
	T.Wait(0.05);
	T.Input.forward = 0;
	T.Input.right = 1;
	for (int32 i = T.Ticks(0.5), Total = i; i > 0; --i) { T.Input.yaw += UE_DOUBLE_HALF_PI / Total; T.Step(); }
	EXPECT(!T.OnFloor() && Heading() > 60.0, "視点と横キーで 60 度以上曲がれる", Heading());
	EXPECT(T.Speed() > Run * 0.9 && T.Speed() < Run + 0.05, "曲がっても速さが落ちず、増えない", T.Speed());

	// 走るより速い勢いは、地上でゆっくり落ちる。
	T.Place(0, 0.05, 30);
	T.Input.forward = 1;
	T.Input.sprint = true;
	T.Move().Velocity = FVector(1000.0, 0.0, 0.0);
	T.Wait(0.25);
	const double Early = T.Speed();
	T.Wait(1.0);
	EXPECT(Early > 7.5 && Early < 9.5 && FMath::Abs(T.Speed() - Run) < 0.05, "速い勢いは地上でゆっくり落ちる", Early);

	// 着地の直前に押したジャンプで、勢いを落とさず跳び続ける。
	T.Place(0, 0.05, 30);
	T.Input.forward = 1;
	T.Input.sprint = true;
	T.Move().Velocity = FVector(1000.0, 0.0, 0.0);
	T.TapJump();
	int32 Hops = 0;
	bool bRising = false;
	for (int32 i = T.Ticks(4.0); i > 0 && !(Hops == 3 && bRising); --i)
	{
		if (T.Move().Velocity.Z > 0.0)
		{
			bRising = true;
		}
		else if (bRising && T.Height() < 0.25 && Hops < 3)
		{
			bRising = false;
			++Hops;
			T.TapJump();
			continue;
		}
		T.Step();
	}
	EXPECT(Hops == 3 && T.Speed() > 9.5, "着地の直前のジャンプで勢いがつながる", T.Speed());

	// タップストレイフ
	T.Place(0, 0.05, 0);
	T.TapJump();
	T.Wait(0.1);
	T.Move().Velocity = FVector(800.0, 0.0, T.Move().Velocity.Z);
	double Turns[4];
	for (int32 i = 0; i < 4; ++i)
	{
		const double OldHeading = Heading(), OldSpeed = T.Speed();
		T.Input.right = i % 2 == 0 ? 1 : -1;
		T.Step();
		T.Input.right = 0;
		Turns[i] = FMath::Abs(FMath::FindDeltaAngleDegrees(OldHeading, Heading()));
		if (i == 0)
		{
			EXPECT(!T.OnFloor() && FMath::Abs(T.Speed() / OldSpeed - T.S.tap_strafe_speed_keep) < 0.03, "タップストレイフで速さはほぼ残る", T.Speed() / OldSpeed);
		}
		T.Step();
	}
	EXPECT(FMath::Abs(Turns[0] - T.S.tap_strafe_turn) < 6.0, "横キーを押した瞬間に曲がる (度)", Turns[0]);
	EXPECT(Turns[2] > T.S.tap_strafe_turn - 6.0 && Turns[3] < 10.0, "曲がれるのは決まった回数まで (4回目の度)", Turns[3]);
	return true;
}

RIOT_MOVEMENT_TEST(FRiotMoveWalls, "Walls")
{
	const int32 Rate = FCString::Atoi(*Parameters);
	EXPECT(JumpAtWall(Rate, 1.8, false, false), "1.8 m は跳んでよじ登れる", 1.8);
	EXPECT(!JumpAtWall(Rate, 2.3, false, false), "2.3 m には登れない", 2.3);
	EXPECT(JumpAtWall(Rate, 2.7, true, true), "走ってジャンプを押し続けると 2.7 m に登れる", 2.7);
	EXPECT(!JumpAtWall(Rate, 2.7, false, true, 0.5), "歩きでは壁を駆け上がれない", 2.7);
	EXPECT(!JumpAtWall(Rate, 3.4, true, true), "壁登りだけでは 3.4 m に上がれない", 3.4);
	{
		FStage T(Rate);
		T.Box(0, -0.25, 0, 20, 0.5, 20);
		T.Box(-1.25, 3, 0, 0.5, 6, 6);
		T.Place(-0.4, 0.05, 0);
		T.Input.jump_held = true;
		T.Step();
		T.Step();
		T.Input.jump_held = false;
		T.Wait(0.15);
		T.Input.jump_held = true;
		T.Step();
		T.Step();
		const FVector Kick = T.Move().Velocity / RiotUnits::CmPerMeter;
		EXPECT(Kick.Y > T.S.wall_jump_push_speed * 0.9 && Kick.Z > 3.0, "壁ジャンプで壁から離れて上へ跳ぶ", Kick.Y);
	}
	{
		// 幅 1.9 m の壁の間を蹴り上がり、高さ 3.4 m の台に乗る。
		FStage T(Rate);
		T.Box(0, -0.25, 0, 20, 0.5, 20);
		T.Box(-1.2, 3.5, -2, 0.5, 7, 12);
		T.Box(1.05, 2, 0, 0.2, 4, 4);
		T.Box(0.3, 1.7, -4.25, 2.5, 3.4, 4.5);
		T.Place(-0.4, 0.05, 1.0);
		T.Input.forward = 1;
		int32 Jumps = 0;
		for (int32 i = T.Ticks(5.0); i > 0 && !(T.Height() > 3.3 && T.OnFloor()); --i)
		{
			const bool bJump = Jumps < 8 && T.Height() < 2.9 && (T.OnFloor() || T.Move().Velocity.Z < 100.0) && !T.Input.jump_held;
			T.Input.jump_held = bJump;
			Jumps += bJump;
			T.Step();
		}
		T.Input = {};
		T.Wait(0.5);
		EXPECT(T.StandsAt(3.4) && T.Z() < -2.0 + riot::motion::BodyRadius, "壁ジャンプで縦穴から台に上がれる (Z)", T.Z());
	}
	return true;
}

// 全部のマップの全部の復活地点で、埋まらず、床に立てるか。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotMapSpawns, "Riot.Maps.Spawns", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotMapSpawns::RunTest(const FString& Parameters)
{
	for (const std::string& Each : GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.maps)
	{
		const FName Name(UTF8_TO_TCHAR(Each.c_str()));
		riot::MapData Map;
		if (!TestTrue(Name.ToString() + TEXT(" を読める"), ARiotMapActor::LoadMap(Name, Map)))
		{
			continue;
		}
		FStage T(60);
		T.World->SpawnActor<ARiotMapActor>()->SetMap(Name);
		for (const riot::MapSpawn& Spawn : Map.spawns)
		{
			T.Place(Spawn.pos.y, Spawn.pos.z + 0.05, -Spawn.pos.x);
			const double Moved = FVector::Dist2D(RiotUnits::ToUnreal(Spawn.pos), T.Move().GetFeet());
			TestTrue(FString::Printf(TEXT("%s (%.1f, %.1f) に立てる。ずれ %.1f cm、高さ %.2f"), *Name.ToString(), Spawn.pos.x, Spawn.pos.y, Moved, T.Height()), T.StandsAt(Spawn.pos.z) && Moved < 1.0);
		}
	}
	return true;
}

#endif
