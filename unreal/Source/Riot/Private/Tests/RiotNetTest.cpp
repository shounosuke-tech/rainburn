// 通信のテストの部品は、エディタ用のビルドにしかない。
#if WITH_EDITOR

#include "Components/PIENetworkComponent.h"
#include "CQTest.h"

#if ENABLE_PIE_NETWORK_TEST

#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotGameMode.h"
#include "RiotMapActor.h"
#include "RiotMovementComponent.h"
#include "RiotPlayerController.h"
#include "RiotTarget.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"

// 部屋 (遊ぶ人を兼ねる) と参加者1人を、往復 0.1 秒の遅れと少しの欠けの中で動かす。
NETWORK_TEST_CLASS(Net, "Riot")
{
	using MoveInput = riot::motion::MoveInput;

	FPIENetworkComponent<FBasePIENetworkComponentState> Network{TestRunner, TestCommandBuilder, bInitializing};
	FPacketSimulationSettings Lag;
	// 下の処理は後で順に実行されるので、関数の中の変数ではなく、ここに置く。
	UWorld* Server = nullptr;
	UWorld* Client = nullptr;
	double StartTime = -1.0;
	double StartYaw = 0.0;
	double SeenGap = 0.0;
	int32 Presses = 0;
	double Fastest = 0.0;
	int32 Mantles = 0, Slides = 0, Airborne = 0, CorrectionsBefore = 0;
	bool bWasHeld = false;

	// 始まりの無敵が終わるまで待つ。
	static bool IsHittable(UWorld* World) { return IsReady(World) && OtherBody(World)->GetBody()->GetProtectedLeft() <= 0.0; }

	AFTER_EACH() { SetBots(-1); }
	static void SetBots(int32 Count) { IConsoleManager::Get().FindConsoleVariable(TEXT("riot.Bots"))->Set(Count, ECVF_SetByCode); }

	BEFORE_EACH()
	{
		// 人どうしの通信だけを見る。ボットが要るテストは、部屋の中で足す。
		SetBots(0);
		Lag.PktLag = 50;
		Lag.PktLoss = 1;
		FNetworkComponentBuilder<FBasePIENetworkComponentState>()
			.WithClients(1)
			.AsListenServer()
			.WithPacketSimulationSettings(&Lag)
			.WithGameInstanceClass(UGameInstance::StaticClass())
			.WithGameMode(ARiotGameMode::StaticClass())
			.Build(Network);
	}

	static ARiotPlayerController* LocalController(UWorld* World) { return Cast<ARiotPlayerController>(World->GetFirstPlayerController()); }
	static ARiotCharacter* LocalBody(UWorld* World)
	{
		const ARiotPlayerController* Controller = LocalController(World);
		return Controller ? Cast<ARiotCharacter>(Controller->GetPawn()) : nullptr;
	}
	// その世界で、自分が操作していない体。
	static ARiotCharacter* OtherBody(UWorld* World)
	{
		for (ARiotCharacter* Body : TActorRange<ARiotCharacter>(World))
		{
			if (Body != LocalBody(World)) { return Body; }
		}
		return nullptr;
	}
	static bool IsReady(UWorld* World)
	{
		const ARiotCharacter* Body = LocalBody(World);
		return Body && OtherBody(World) && Body->GetRiotMovement()->IsMovingOnGround();
	}

	// 走る、滑る、跳ぶ、空中で曲がる、壁へ向かう、を 1.5 秒ごとに向きを変えて繰り返す。
	bool Drive(UWorld* World, double Duration)
	{
		ARiotPlayerController* Controller = LocalController(World);
		const URiotMovementComponent* Movement = LocalBody(World)->GetRiotMovement();
		if (StartTime < 0.0) { StartTime = World->GetTimeSeconds(); }
		const double Time = World->GetTimeSeconds() - StartTime;
		if (Time > Duration)
		{
			Controller->ScriptedInput = MoveInput();
			return true;
		}
		const double Phase = FMath::Fmod(Time, 1.5);
		MoveInput Input;
		Input.forward = 1;
		Input.sprint = true;
		Input.crouch = Phase > 0.5 && Phase < 0.9;
		Input.jump_held = (Phase > 0.8 && Phase < 0.95) || Phase > 1.1;
		Input.right = Phase > 1.0 && Phase < 1.1 ? 1 : 0;
		Input.jump_pressed = (Input.jump_held && !bWasHeld) || (Controller->ScriptedInput && Controller->ScriptedInput->jump_pressed);
		bWasHeld = Input.jump_held;
		Controller->ScriptedInput = Input;
		Controller->SetControlRotation(FRotator(0.0, FMath::FloorToInt32(Time / 1.5) * 100.0 + Phase * 30.0, 0.0));
		Fastest = FMath::Max(Fastest, Movement->Velocity.Size2D());
		Slides += Movement->GetMoveState().sliding;
		Mantles += Movement->GetMoveState().mantle_left > 0.0;
		Airborne += Movement->IsFalling();
		return false;
	}

	// 部屋と参加者で、参加者の体の位置の差 (cm)。
	double Gap() const { return FVector::Dist(OtherBody(Server)->GetActorLocation(), LocalBody(Client)->GetActorLocation()); }

	TEST_METHOD(MovementAgrees)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return IsReady(State.World); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return IsReady(State.World); })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) { CorrectionsBefore = LocalBody(Client)->GetRiotMovement()->GetCorrectionCount(); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Drive(Client, 15.0); }, FTimespan::FromSeconds(60))
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Client->GetTimeSeconds() - StartTime > 17.0; })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				const int32 Corrections = LocalBody(Client)->GetRiotMovement()->GetCorrectionCount() - CorrectionsBefore;
				UE_LOG(LogTemp, Display, TEXT("RiotNet: 往復 %.0f ミリ秒、直し %d 回、ずれ %.2f cm、最高 %.0f cm/s、滑る %d、よじ登る %d、空中 %d"), LocalController(Client)->PlayerState->ExactPing, Corrections, Gap(), Fastest, Slides, Mantles, Airborne);
				ASSERT_THAT(IsTrue(LocalController(Client)->PlayerState->ExactPing > 80.0f, TEXT("遅れが入っている")));
				ASSERT_THAT(IsTrue(Fastest > 900.0 && Slides > 0 && Airborne > 0, TEXT("滑る、跳ぶ動きを実際に行った")));
				ASSERT_THAT(IsTrue(Gap() < 5.0, TEXT("止まった後、部屋と参加者の位置がそろう")));
				// わざと落としている 1% の取りこぼしの出方で、2〜6 回の間で変わる。予測が壊れると数十回になる。
				ASSERT_THAT(IsTrue(Corrections <= 8, TEXT("15 秒動いて、位置の直しが 8 回以下")));
			});
	}

	TEST_METHOD(CorrectionRecovers)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return IsReady(State.World); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return IsReady(State.World); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Drive(Client, 0.7); })
			// 滑っている途中で、部屋だけが体を動かす (蹴られて押されたのと同じ)。
			.ThenServer([this](FBasePIENetworkComponentState&) {
				CorrectionsBefore = LocalBody(Client)->GetRiotMovement()->GetCorrectionCount();
				OtherBody(Server)->GetRiotMovement()->Velocity += FVector(300.0, 300.0, 300.0);
				OtherBody(Server)->GetRiotMovement()->SetMovementMode(MOVE_Falling);
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Client->GetTimeSeconds() - StartTime > 3.0; })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(LocalBody(Client)->GetRiotMovement()->GetCorrectionCount() > CorrectionsBefore, TEXT("ずれが見つかり、直しが届いた")));
				ASSERT_THAT(IsTrue(Gap() < 5.0, TEXT("直した後、位置がそろう")));
			});
	}

	TEST_METHOD(OtherPlayersCrouch)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { return IsReady(State.World); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return IsReady(State.World); })
			.ThenServer([this](FBasePIENetworkComponentState& State) {
				MoveInput Input;
				Input.crouch = true;
				LocalController(State.World)->ScriptedInput = Input;
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return OtherBody(Client)->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() < 56.0f; })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				const double Feet = OtherBody(Client)->GetRiotMovement()->GetFeet().Z;
				ASSERT_THAT(IsTrue(FMath::Abs(Feet) < 10.0, TEXT("しゃがんだ相手の足が床にある")));
			});
	}

	// --- 撃つ ---

	riot::CombatInput Trigger;
	double NextPress = 0.0;
	int32 Shots = 0, Health = 0;
	FVector Before = FVector::ZeroVector;

	static riot::Combat& Guns(const ARiotCharacter* Body) { return Body->GetWeapon()->GetCombat(); }
	static void AimAt(UWorld* World, const FVector& Point)
	{
		LocalController(World)->SetControlRotation((Point - LocalBody(World)->GetPawnViewLocation()).Rotation());
	}
	void Press() { Trigger.fire_presses = (Trigger.fire_presses + 1) & 3; }
	static ARiotTarget* Runner(UWorld* World)
	{
		// いちばん速く歩く的。参加者の画面には速さが届かないので、部屋の物と場所で対応させる。
		ARiotTarget* Best = nullptr;
		for (ARiotTarget* Target : TActorRange<ARiotTarget>(World))
		{
			if (!Best || Target->WalkSpeed > Best->WalkSpeed) { Best = Target; }
		}
		return Best;
	}
	ARiotTarget* RunnerOnClient() const
	{
		ARiotTarget* Best = nullptr;
		const FVector Where = Runner(Server)->GetActorLocation();
		for (ARiotTarget* Target : TActorRange<ARiotTarget>(Client))
		{
			if (!Best || FVector::Dist(Target->GetActorLocation(), Where) < FVector::Dist(Best->GetActorLocation(), Where)) { Best = Target; }
		}
		return Best;
	}

	// 5 m/s で横切る的を、参加者が画面に見えた所を狙って撃つ。巻き戻しがなければ 1 m 近くずれて当たらない。
	TEST_METHOD(HitsWhatYouSee)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return IsReady(State.World); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return IsReady(State.World); })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				// 路地は狭く、遠くを横切れない。広いマップに替えて、参加者が着くまで待つ。
				for (ARiotMapActor* Place : TActorRange<ARiotMapActor>(Server)) { Place->SetMap("arena"); }
				StartTime = Server->GetTimeSeconds();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return Server->GetTimeSeconds() - StartTime > 1.0; })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				StartTime = -1.0;
				// 速い的が 12 m より遠くを真横に歩ける復活地点を選び、参加者をそこへ移す。
				riot::MapData Map;
				ASSERT_THAT(IsTrue(ARiotMapActor::LoadMap("arena", Map)));
				bool bPlaced = false;
				for (const riot::MapSpawn& Spawn : Map.spawns)
				{
					const FVector Feet = RiotUnits::ToUnreal(Spawn.pos);
					const double Yaw = FMath::RadiansToDegrees(Spawn.yaw);
					for (ARiotTarget* Old : TActorRange<ARiotTarget>(Server)) { Old->Destroy(); }
					Server->GetAuthGameMode<ARiotGameMode>()->PlaceTargets(Feet, Yaw);
					const ARiotTarget* Walker = Runner(Server);
					const FVector Way = Walker ? Walker->GetActorLocation() - Feet : FVector::ZeroVector;
					if (Walker && Walker->WalkSpeed > 400.0 && Way.Size2D() > 1200.0 && FMath::Abs(Way.GetSafeNormal2D() | Walker->GetActorRightVector()) < 0.1)
					{
						OtherBody(Server)->Respawn(Feet + FVector(0.0, 0.0, 95.0), Yaw);
						bPlaced = true;
						break;
					}
				}
				ASSERT_THAT(IsTrue(bPlaced, TEXT("速い的を置ける所がある")));
				for (ARiotTarget* Target : TActorRange<ARiotTarget>(Server)) { Target->GetBody()->SetMaxHealth(1000000); }
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) {
				if (StartTime < 0.0) { StartTime = Client->GetTimeSeconds(); }
				return Runner(Client) && Client->GetTimeSeconds() - StartTime > 1.5;
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) {
				const ARiotTarget* Target = RunnerOnClient();
				AimAt(Client, Target->GetActorLocation());
				const riot::WeaponState& Gun = Guns(LocalBody(Client)).loadout.held();
				Trigger.aim = true;
				const double Time = Client->GetTimeSeconds() - StartTime;
				FHitResult Wall;
				const bool bSeen = !Client->LineTraceSingleByChannel(Wall, LocalBody(Client)->GetPawnViewLocation(), Target->GetActorLocation(), ECC_Visibility);
				if (Time > NextPress && bSeen && !Gun.is_reloading())
				{
					Press();
					NextPress = Time + 0.3;
					// 画面の的と、部屋の今の的との間。これが体の半径より小さいと、巻き戻しを何も確かめていない。
					SeenGap += FVector::Dist2D(Runner(Server)->GetActorLocation(), Target->GetActorLocation());
					++Presses;
				}
				LocalController(Client)->ScriptedCombat = Trigger;
				return Time > 14.0;
			}, FTimespan::FromSeconds(60))
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Client->GetTimeSeconds() - StartTime > 14.5; })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				const URiotWeaponComponent* Weapon = LocalBody(Client)->GetWeapon();
				UE_LOG(LogTemp, Display, TEXT("RiotNet: 歩く的 (%.1f m) へ %d 発、当たり %d、往復 %.0f ミリ秒、見えた所と部屋の今の差 平均 %.0f cm"), FVector::Dist(LocalBody(Client)->GetActorLocation(), RunnerOnClient()->GetActorLocation()) / 100.0, Weapon->LocalShots, Weapon->ConfirmedHits, LocalController(Client)->PlayerState->ExactPing, SeenGap / FMath::Max(Presses, 1));
				ASSERT_THAT(IsTrue(SeenGap > 40.0 * Presses, TEXT("的は、見えた所から体の半径より離れている")));
				ASSERT_THAT(IsTrue(Weapon->LocalShots >= 20, TEXT("20 発以上撃った")));
				ASSERT_THAT(IsTrue(Weapon->ConfirmedHits >= Weapon->LocalShots * 0.9, TEXT("見えた所を撃てば、9 割以上当たる")));
			});
	}

	// 撃つ、込める、持ち替える、しまうを混ぜ、弾の数が部屋と参加者でそろうか。
	TEST_METHOD(AmmoAgrees)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return IsReady(State.World); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return IsReady(State.World); })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) { LocalBody(Client)->GetWeapon()->ServerNextGun(); })
			// 部屋だけが銃を替えた。食い違いが見つかり、直しで届く。
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Guns(LocalBody(Client)).loadout.held_gun() == 1; })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				CorrectionsBefore = LocalBody(Client)->GetRiotMovement()->GetCorrectionCount();
				StartTime = Client->GetTimeSeconds();
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) {
				const double Time = Client->GetTimeSeconds() - StartTime;
				const int32 Step = FMath::FloorToInt32(Time / 0.1);
				if (Step != Shots)
				{
					Shots = Step;
					Trigger.fire = Step % 30 < 18;
					if (Step % 6 == 0) { Press(); }
					if (Step % 30 == 20) { Trigger.reload_presses = (Trigger.reload_presses + 1) & 3; }
					if (Step % 60 == 50)
					{
						Trigger.select = (Step / 60 + 1) % 3 - 1;
						Trigger.select_presses = (Trigger.select_presses + 1) & 3;
					}
				}
				if (Time > 14.0) { Trigger.fire = Trigger.aim = false; }
				LocalController(Client)->ScriptedCombat = Trigger;
				return Time > 16.0;
			}, FTimespan::FromSeconds(60))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				const int32 Corrections = LocalBody(Client)->GetRiotMovement()->GetCorrectionCount() - CorrectionsBefore;
				const int32 Fired = LocalBody(Client)->GetWeapon()->LocalShots;
				UE_LOG(LogTemp, Display, TEXT("RiotNet: %d 発撃ち、直し %d 回"), Fired, Corrections);
				ASSERT_THAT(IsTrue(Fired > 40, TEXT("連射した")));
				ASSERT_THAT(IsTrue(Guns(LocalBody(Client)).digest() == Guns(OtherBody(Server)).digest(), TEXT("銃の状態がそろう")));
				ASSERT_THAT(IsTrue(Corrections <= 5, TEXT("直しが 5 回以下")));
			});
	}

	// 部屋の人が参加者を殴り、蹴り、撃ち倒す。参加者の体力、押し飛ばし、生き返りがそろうか。
	TEST_METHOD(HurtAndRespawn)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return IsHittable(State.World); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return IsReady(State.World); })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				Health = OtherBody(Server)->GetBody()->GetHealth();
				// 参加者のすぐ隣で、反対側に飛ばせる空きがある所へ移る。
				const FVector Victim = OtherBody(Server)->GetActorLocation();
				bool bPlaced = false;
				for (double Angle = 0.0; Angle < 360.0 && !bPlaced; Angle += 45.0)
				{
					const FVector Way = FRotator(0.0, Angle, 0.0).Vector();
					FHitResult Wall;
					bPlaced = !Server->LineTraceSingleByChannel(Wall, Victim - Way * 110.0, Victim + Way * 250.0, ECC_Visibility)
						&& LocalBody(Server)->TeleportTo(Victim - Way * 110.0, FRotator::ZeroRotator);
				}
				ASSERT_THAT(IsTrue(bPlaced));
				Trigger.select = riot::Holstered;
				Trigger.select_presses = 1;
				StartTime = Server->GetTimeSeconds();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) {
				AimAt(Server, OtherBody(Server)->GetActorLocation());
				if (Server->GetTimeSeconds() - StartTime > 0.5 && Trigger.fire_presses == 0) { Press(); }
				LocalController(Server)->ScriptedCombat = Trigger;
				return OtherBody(Server)->GetBody()->GetHealth() < Health;
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return LocalBody(Client)->GetBody()->GetHealth() == Health - 40 && LocalBody(Client)->GetWeapon()->HurtLeft > 0.0; })
			// 殴った後、次に振れるまで待つ。
			.UntilServer([this](FBasePIENetworkComponentState&) { return Server->GetTimeSeconds() - StartTime > 1.5; })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				StartTime = Server->GetTimeSeconds();
				Before = OtherBody(Server)->GetActorLocation();
				// 跳んで、空中で蹴る。
				MoveInput Jump;
				Jump.jump_pressed = true;
				LocalController(Server)->ScriptedInput = Jump;
			})
			.UntilServer([this](FBasePIENetworkComponentState&) {
				AimAt(Server, OtherBody(Server)->GetActorLocation());
				if (LocalBody(Server)->GetRiotMovement()->IsFalling() && Trigger.fire_presses == 1) { Press(); }
				LocalController(Server)->ScriptedCombat = Trigger;
				return OtherBody(Server)->GetBody()->GetHealth() <= Health - 110;
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return Server->GetTimeSeconds() - StartTime > 2.5; })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				UE_LOG(LogTemp, Display, TEXT("RiotNet: 蹴られて %.0f cm 動き、ずれ %.2f cm"), FVector::Dist2D(Before, OtherBody(Server)->GetActorLocation()), Gap());
				ASSERT_THAT(IsTrue(FVector::Dist2D(Before, OtherBody(Server)->GetActorLocation()) > 30.0, TEXT("蹴ると押し飛ばす")));
				ASSERT_THAT(IsTrue(Gap() < 5.0, TEXT("押された後、位置がそろう")));
				OtherBody(Server)->GetBody()->ApplyDamage(1000, nullptr);
				Before = OtherBody(Server)->GetActorLocation();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return OtherBody(Server)->GetBody()->GetLife() == 1 && Server->GetTimeSeconds() - StartTime > 4.0; })
			// 生き返った知らせが参加者に届くまで待つ。
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return LocalBody(Client)->GetBody()->GetHealth() == Health && Gap() < 5.0; }, FTimespan::FromSeconds(2))
			.ThenServer([this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(FVector::Dist(Before, OtherBody(Server)->GetActorLocation()) > 300.0, TEXT("別の場所で生き返る")));
				ASSERT_THAT(IsTrue(LocalBody(Client)->GetBody()->GetHealth() == Health, TEXT("参加者の画面でも体力が満タン")));
				ASSERT_THAT(IsTrue(Gap() < 5.0, TEXT("生き返った後、位置がそろう")));
			});
	}

	TEST_METHOD(GunKeys)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return IsReady(State.World); })
			.ThenServer([this](FBasePIENetworkComponentState&) { Key(Server, EKeys::LeftMouseButton, IE_Pressed); Key(Server, EKeys::RightMouseButton, IE_Pressed); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guns(LocalBody(Server)).loadout.held().ammo == 6 && Guns(LocalBody(Server)).aim_amount() == 1.0; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Key(Server, EKeys::LeftMouseButton, IE_Released); Key(Server, EKeys::R, IE_Pressed); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guns(LocalBody(Server)).loadout.held().ammo == 7; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Key(Server, EKeys::N, IE_Pressed); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guns(LocalBody(Server)).loadout.current == 1; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Key(Server, EKeys::One, IE_Pressed); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guns(LocalBody(Server)).loadout.current == 0; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Key(Server, EKeys::Three, IE_Pressed); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guns(LocalBody(Server)).loadout.is_holstered(); });
	}

	// キーとマウスを押したことにして、体と画面の向きが動くか。
	static void Key(UWorld* World, FKey Name, EInputEvent Event, float Amount = 1.0f)
	{
		LocalController(World)->InputKey(FInputKeyEventArgs::CreateSimulated(Name, Event, Amount));
	}

	TEST_METHOD(KeysAndMouse)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return IsReady(State.World); })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				StartYaw = LocalController(Server)->GetControlRotation().Yaw;
				Key(Server, EKeys::W, IE_Pressed);
				Key(Server, EKeys::LeftShift, IE_Pressed);
				Key(Server, EKeys::MouseX, IE_Axis, 100.0f);
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return LocalBody(Server)->GetVelocity().Size2D() > 690.0; })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				// 100 カウント × 0.1 度
				ASSERT_THAT(IsNear(FMath::FindDeltaAngleDegrees(StartYaw, LocalController(Server)->GetControlRotation().Yaw), 10.0, 0.01));
				Key(Server, EKeys::SpaceBar, IE_Pressed);
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return LocalBody(Server)->GetRiotMovement()->IsFalling(); })
			.ThenServer([this](FBasePIENetworkComponentState&) { Key(Server, EKeys::SpaceBar, IE_Released); Key(Server, EKeys::LeftControl, IE_Pressed); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return LocalBody(Server)->GetRiotMovement()->GetMoveState().height < 1.2; });
	}
};

#endif

#endif // WITH_EDITOR
