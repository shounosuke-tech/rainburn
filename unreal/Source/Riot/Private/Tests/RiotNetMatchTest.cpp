// 通信のテストの部品は、エディタ用のビルドにしかない。
#if WITH_EDITOR

#include "Components/PIENetworkComponent.h"
#include "CQTest.h"

#if ENABLE_PIE_NETWORK_TEST

#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotGameMode.h"
#include "RiotMatch.h"
#include "RiotMovementComponent.h"
#include "RiotPickup.h"
#include "RiotPlayerController.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"

// 部屋を立てた人、参加者1人、残りはボットの試合。往復 0.1 秒の遅れと少しの欠けの中で、参加者の画面が部屋と合うか。
NETWORK_TEST_CLASS(NetMatch, "Riot")
{
	FPIENetworkComponent<FBasePIENetworkComponentState> Network{TestRunner, TestCommandBuilder, bInitializing};
	FPacketSimulationSettings Lag;
	UWorld* Server = nullptr;
	UWorld* Client = nullptr;
	double StartTime = 0.0;
	FVector Where = FVector::ZeroVector;
	TWeakObjectPtr<ARiotCharacter> Left;
	int32 LeftSeat = -1, LeftPoints = 0;

	static void SetBots(int32 Count) { IConsoleManager::Get().FindConsoleVariable(TEXT("riot.Bots"))->Set(Count, ECVF_SetByCode); }

	BEFORE_EACH()
	{
		SetBots(7);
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
	AFTER_EACH() { SetBots(-1); }

	static ARiotPlayerController* LocalController(UWorld* World) { return Cast<ARiotPlayerController>(World->GetFirstPlayerController()); }
	static ARiotCharacter* LocalBody(UWorld* World) { return LocalController(World) ? Cast<ARiotCharacter>(LocalController(World)->GetPawn()) : nullptr; }
	static ARiotGameState* Match(UWorld* World) { return World->GetGameState<ARiotGameState>(); }
	// 部屋にある、参加者の操作と体。
	ARiotPlayerController* GuestController() const
	{
		for (ARiotPlayerController* Item : TActorRange<ARiotPlayerController>(Server)) { if (!Item->IsLocalController()) { return Item; } }
		return nullptr;
	}
	ARiotCharacter* Guest() const { return GuestController() ? Cast<ARiotCharacter>(GuestController()->GetPawn()) : nullptr; }
	static int32 CountBodies(UWorld* World)
	{
		int32 Count = 0;
		for (const ARiotCharacter* Body : TActorRange<ARiotCharacter>(World)) { Count += IsValid(Body); }
		return Count;
	}
	static int32 CountBots(UWorld* World)
	{
		int32 Count = 0;
		for (const ARiotPlayerState* Player : Match(World)->GetRanking()) { Count += Player->IsABot(); }
		return Count;
	}
	static int32 CountItems(UWorld* World)
	{
		int32 Count = 0;
		for (const ARiotPickup* Item : TActorRange<ARiotPickup>(World)) { Count += Item->IsAvailable(); }
		return Count;
	}
	// 席ごとの得点。
	static TMap<int32, int32> Points(UWorld* World)
	{
		TMap<int32, int32> Found;
		for (const ARiotPlayerState* Player : Match(World)->GetRanking()) { Found.Add(Player->Seat, Player->Points); }
		return Found;
	}

	TEST_METHOD(GuestPlays)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return LocalBody(Server) && Guest(); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return LocalBody(Client) && Match(Client) && Match(Client)->GetRanking().Num() == 8 && CountBodies(Client) == 8 && CountBots(Client) == 6; })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(CountBots(Server) == 6 && CountBodies(Server) == 8, TEXT("参加者が入ると、ボットが1体減る")));
				ASSERT_THAT(IsTrue(FMath::Abs(Match(Client)->GetTimeLeft() - Match(Server)->GetTimeLeft()) < 0.3, TEXT("残り時間がそろう")));
				ASSERT_THAT(IsTrue(CountItems(Client) > 0, TEXT("床の銃が参加者にも見える")));
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guest()->GetBody()->IsAlive() && Guest()->GetBody()->GetProtectedLeft() <= 0.0; })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				Where = Guest()->GetRiotMovement()->GetFeet();
				Guest()->GetBody()->ApplyDamage(1000, LocalBody(Server)->GetBody());
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) {
				const ARiotPlayerState* Me = LocalBody(Client)->GetPlayerState<ARiotPlayerState>();
				return !LocalBody(Client)->CanAct() && Me->RespawnAt > 0.0 && Me->DownedBy;
			}, FTimespan::FromSeconds(3))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				// 倒れている間に走っても、動けない。引き金を何度引いても、生き返った瞬間に撃たない。
				riot::motion::MoveInput Run;
				Run.forward = 1;
				LocalController(Client)->ScriptedInput = Run;
				riot::CombatInput Trigger;
				Trigger.fire_presses = 3;
				LocalController(Client)->ScriptedCombat = Trigger;
				StartTime = Client->GetTimeSeconds();
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Client->GetTimeSeconds() - StartTime > 1.5; })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(FVector::Dist2D(LocalBody(Client)->GetRiotMovement()->GetFeet(), Where) < 60.0, TEXT("倒れている間は動かない")));
				LocalController(Client)->ScriptedInput = riot::motion::MoveInput();
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return LocalBody(Client)->CanAct(); }, FTimespan::FromSeconds(5))
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guest()->GetBody()->IsAlive(); })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(Guest()->GetBody()->GetProtectedLeft() > 0.5, TEXT("生き返ってすぐは無敵のまま")));
				ASSERT_THAT(IsTrue(Guest()->GetWeapon()->GetCombat().loadout.held().ammo == Guest()->GetWeapon()->GetCombat().loadout.held().get_settings().magazine_size, TEXT("生き返った瞬間に撃たない")));
				// 床の銃の上へ移す。部屋が拾わせ、参加者の手元にも届く。
				for (const riot::FloorItem& Item : Server->GetAuthGameMode<ARiotGameMode>()->GetFloor()->items)
				{
					if (Item.available && Item.gun > 0)
					{
						Guest()->TeleportTo(RiotUnits::ToUnreal(Item.pos) + FVector(0.0, 0.0, 95.0), FRotator::ZeroRotator, false, true);
						break;
					}
				}
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guest()->GetWeapon()->GetCombat().loadout.slots[1].has_value(); }, FTimespan::FromSeconds(3))
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return LocalBody(Client)->GetWeapon()->GetCombat().loadout.slots[1].has_value(); }, FTimespan::FromSeconds(3))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) { StartTime = Client->GetTimeSeconds(); })
			// しばらくボットと撃ち合わせ、得点と床の物がそろうか見る。
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Client->GetTimeSeconds() - StartTime > 20.0 && Points(Client).OrderIndependentCompareEqual(Points(Server)) && CountItems(Client) == CountItems(Server); }, FTimespan::FromSeconds(60))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				int32 Total = 0;
				for (const TPair<int32, int32>& Item : Points(Client)) { Total += FMath::Abs(Item.Value); }
				ASSERT_THAT(IsTrue(Total > 1, TEXT("試合が進んでいる")));
			});
	}

	TEST_METHOD(BotTakesOver)
	{
		// 参加者をわざと切るので、エンジンが切断の誤りを記録する。
		TestRunner->AddExpectedError(TEXT("ConnectionLost"), EAutomationExpectedErrorFlags::Contains, 0);
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return LocalBody(Server) && Guest() && CountBots(Server) == 6; })
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guest()->GetBody()->IsAlive() && Guest()->GetBody()->GetProtectedLeft() <= 0.0; })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				LocalBody(Server)->GetBody()->Protect(0.0);
				LocalBody(Server)->GetBody()->ApplyDamage(1000, Guest()->GetBody());
				Left = Guest();
				LeftSeat = Left->GetPlayerState<ARiotPlayerState>()->Seat;
				LeftPoints = Left->GetPlayerState<ARiotPlayerState>()->Points;
				GuestController()->GetNetConnection()->Close();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return !GuestController() && CountBots(Server) == 7; }, FTimespan::FromSeconds(10))
			.ThenServer([this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(Left.IsValid() && CountBodies(Server) == 8, TEXT("抜けた人の体は残る")));
				const ARiotPlayerState* Now = Left->GetPlayerState<ARiotPlayerState>();
				ASSERT_THAT(IsTrue(Now && Now->IsABot() && Now->Seat == LeftSeat && Now->Points >= LeftPoints && LeftPoints > 0, TEXT("席と得点をボットが引き継ぐ")));
				Where = Left->GetActorLocation();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return Left.IsValid() && FVector::Dist2D(Where, Left->GetActorLocation()) > 300.0; }, FTimespan::FromSeconds(15));
	}
};

#endif

#endif // WITH_EDITOR
