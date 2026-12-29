// 通信のテストの部品は、エディタ用のビルドにしかない。
#if WITH_EDITOR

#include "Components/PIENetworkComponent.h"
#include "CQTest.h"

#if ENABLE_PIE_NETWORK_TEST

#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "RiotBodyComponent.h"
#include "RiotCloud.h"
#include "RiotDataSubsystem.h"
#include "RiotMapActor.h"
#include "RiotMovementComponent.h"
#include "RiotPlayerController.h"
#include "RiotProjectile.h"
#include "RiotRoom.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"

// 参加者と部屋の人が、ロケットと投げ物を使う。往復 0.1 秒の遅れと少しの欠けの中で、両方の画面が合うか。
NETWORK_TEST_CLASS(NetProjectile, "Riot")
{
	FPIENetworkComponent<FBasePIENetworkComponentState> Network{TestRunner, TestCommandBuilder, bInitializing};
	FPacketSimulationSettings Lag;
	UWorld* Server = nullptr;
	UWorld* Client = nullptr;
	double StartTime = 0.0;
	int32 Corrections = 0;
	bool bSeen = false;
	riot::CombatInput Guest, Host;

	static void SetBots(int32 Number) { IConsoleManager::Get().FindConsoleVariable(TEXT("riot.Bots"))->Set(Number, ECVF_SetByCode); }
	AFTER_EACH() { SetBots(-1); }
	BEFORE_EACH()
	{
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

	static ARiotPlayerController* Mine(UWorld* World) { return Cast<ARiotPlayerController>(World->GetFirstPlayerController()); }
	static ARiotCharacter* Me(UWorld* World) { return Mine(World) ? Cast<ARiotCharacter>(Mine(World)->GetPawn()) : nullptr; }
	static ARiotCharacter* Other(UWorld* World)
	{
		for (ARiotCharacter* Body : TActorRange<ARiotCharacter>(World)) { if (Body != Me(World)) { return Body; } }
		return nullptr;
	}
	static riot::Combat& Of(const ARiotCharacter* Body) { return Body->GetWeapon()->GetCombat(); }
	static const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
	static URiotWorld* Things(UWorld* World) { return World->GetSubsystem<URiotWorld>(); }
	bool After(UWorld* World, double Seconds) const { return World->GetTimeSeconds() - StartTime > Seconds; }
	void Send()
	{
		Mine(Client)->ScriptedCombat = Guest;
		Mine(Server)->ScriptedCombat = Host;
	}
	static int32 Lost(const ARiotCharacter* Body) { return Body->GetBody()->GetMaxHealth() - Body->GetBody()->GetHealth(); }
	// 使う人を広い所に立たせ、相手を 6 m 前に置く。
	void Arrange(bool bGuestUses, const char* Throwable)
	{
		ARiotCharacter* User = bGuestUses ? Other(Server) : Me(Server);
		ARiotCharacter* Target = bGuestUses ? Me(Server) : Other(Server);
		FVector Spot, Way;
		ASSERT_THAT(IsTrue(RiotRoom::FindOpen(Server, 8.0, Spot, Way), TEXT("空いた所がある")));
		User->TeleportTo(Spot, Way.Rotation(), false, true);
		Target->TeleportTo(Spot + Way * 600.0, Way.Rotation(), false, true);
		for (ARiotCharacter* Body : {User, Target})
		{
			Body->GetRiotMovement()->Velocity = FVector::ZeroVector;
			Body->GetBody()->Revive();
			Body->GetBody()->Protect(0.0);
			Of(Body).reset();
		}
		const auto& Guns = Data().versus.weapons;
		Of(User).equip(1, static_cast<int32>(std::find(Guns.begin(), Guns.end(), "rocket") - Guns.begin()), 3);
		const auto& All = Data().throwing.throwables;
		Of(User).take_throwable(static_cast<int32>(std::find(All.begin(), All.end(), Throwable) - All.begin()));
		Mine(bGuestUses ? Client : Server)->SetControlRotation(Way.Rotation());
		StartTime = Server->GetTimeSeconds();
	}
	static void Press(uint8& Presses) { Presses = (Presses + 1) & 3; }

	void Join()
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return Me(Server) && Other(Server); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return Me(Client) && Other(Client); })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				for (ARiotMapActor* Place : TActorRange<ARiotMapActor>(Server)) { Place->SetMap("arena"); }
				Mine(Client)->ScriptedInput = riot::motion::MoveInput();
				Mine(Server)->ScriptedInput = riot::motion::MoveInput();
				StartTime = Server->GetTimeSeconds();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 1.5); });
	}

	TEST_METHOD(GuestLaunches)
	{
		Join();
		Network
			.ThenServer([this](FBasePIENetworkComponentState&) { Arrange(true, "smoke"); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return After(Server, 1.5) && Of(Me(Client)).pouch_count() == 2 && Of(Me(Client)).digest() == Of(Other(Server)).digest(); }, FTimespan::FromSeconds(5))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				Corrections = Me(Client)->GetRiotMovement()->GetCorrectionCount();
				Press(Guest.fire_presses);
				Send();
			})
			// 手元では、返事を待たずに飛ぶ。
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Things(Client)->Projectiles.Num() == 1; }, FTimespan::FromSeconds(1))
			.UntilServer([this](FBasePIENetworkComponentState&) { return Lost(Me(Server)) > 0; }, FTimespan::FromSeconds(2))
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Things(Client)->Projectiles.IsEmpty() && Me(Client)->GetWeapon()->ConfirmedHits > 0; }, FTimespan::FromSeconds(1))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(Lost(Me(Server)) == Data().projectiles.at("rocket").damage, TEXT("部屋が威力を決める")));
				Press(Guest.throw_presses);
				Send();
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Things(Client)->Clouds.Num() == 1; }, FTimespan::FromSeconds(4))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				const int32 Fixes = Me(Client)->GetRiotMovement()->GetCorrectionCount() - Corrections;
				UE_LOG(LogTemp, Display, TEXT("RiotNet: 参加者のロケットと煙: 直し %d 回"), Fixes);
				ASSERT_THAT(IsTrue(FVector::Dist(Things(Client)->Clouds[0]->GetActorLocation(), Things(Server)->Clouds[0]->GetActorLocation()) < 5.0, TEXT("煙が同じ所にある")));
				ASSERT_THAT(IsTrue(Of(Me(Client)).pouch_count() == 1 && Of(Other(Server)).pouch_count() == 1, TEXT("投げた分だけ減る")));
				ASSERT_THAT(IsTrue(Of(Me(Client)).digest() == Of(Other(Server)).digest(), TEXT("状態がそろう")));
				// 1回は、わざと落としている 1% の取りこぼしの分。
				ASSERT_THAT(IsTrue(Fixes <= 2, TEXT("手元の予測が外れない")));
			});
	}

	TEST_METHOD(HostLaunches)
	{
		Join();
		Network
			.ThenServer([this](FBasePIENetworkComponentState&) { Arrange(false, "emp"); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 1.5); })
			.ThenServer([this](FBasePIENetworkComponentState&) { Press(Host.fire_presses); Send(); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { bSeen |= Things(Client)->Projectiles.Num() == 1; return Lost(Me(Client)) > 0 && Things(Client)->Projectiles.IsEmpty(); }, FTimespan::FromSeconds(3))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(bSeen, TEXT("飛ぶ弾が参加者に見える")));
				ASSERT_THAT(IsTrue(Me(Client)->GetWeapon()->HurtCount > 0, TEXT("撃たれたと分かる")));
				// 押された体の先へ、もう一度置いてから投げる。
				Arrange(false, "emp");
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 1.0); })
			.ThenServer([this](FBasePIENetworkComponentState&) { Press(Host.throw_presses); Send(); })
			// 部屋だけが決める妨害が、参加者の手元に届く。
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Of(Me(Client)).abilities.is_silenced(); }, FTimespan::FromSeconds(3))
			.ThenClient(0, [this](FBasePIENetworkComponentState&) { ASSERT_THAT(IsTrue(Of(Other(Server)).abilities.is_silenced(), TEXT("部屋でも止まっている"))); });
	}
};

#endif

#endif // WITH_EDITOR
