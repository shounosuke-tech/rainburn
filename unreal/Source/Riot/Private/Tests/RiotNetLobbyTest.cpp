// 通信のテストの部品は、エディタ用のビルドにしかない。
#if WITH_EDITOR

#include "Components/PIENetworkComponent.h"
#include "CQTest.h"

#if ENABLE_PIE_NETWORK_TEST

#include "Engine/NetConnection.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "RiotCharacter.h"
#include "RiotGameMode.h"
#include "RiotMapActor.h"
#include "RiotMatch.h"
#include "RiotPlayerController.h"

// 待合室に2人いる部屋。選ぶ、始める、終わって戻る、抜ける。
NETWORK_TEST_CLASS(NetLobby, "Riot")
{
	FPIENetworkComponent<FBasePIENetworkComponentState> Network{TestRunner, TestCommandBuilder, bInitializing};
	FPacketSimulationSettings Lag;
	UWorld* Server = nullptr;
	UWorld* Client = nullptr;

	static void Set(const TCHAR* Name, int32 Value) { IConsoleManager::Get().FindConsoleVariable(Name)->Set(Value, ECVF_SetByCode); }

	BEFORE_EACH()
	{
		Set(TEXT("riot.Bots"), 2);
		Set(TEXT("riot.Lobby"), 1);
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
	AFTER_EACH()
	{
		Set(TEXT("riot.Bots"), -1);
		Set(TEXT("riot.Lobby"), 0);
	}

	static ARiotPlayerController* Local(UWorld* World) { return World ? Cast<ARiotPlayerController>(World->GetFirstPlayerController()) : nullptr; }
	static ARiotPlayerState* LocalState(UWorld* World) { return Local(World) ? Local(World)->GetPlayerState<ARiotPlayerState>() : nullptr; }
	static ARiotGameState* Match(UWorld* World) { return World->GetGameState<ARiotGameState>(); }
	static int32 CountBodies(UWorld* World)
	{
		int32 Count = 0;
		for (const ARiotCharacter* Body : TActorRange<ARiotCharacter>(World)) { Count += IsValid(Body); }
		return Count;
	}
	static FName MapOf(UWorld* World)
	{
		for (const ARiotMapActor* Item : TActorRange<ARiotMapActor>(World)) { if (IsValid(Item) && !Item->GetMapName().IsNone()) { return Item->GetMapName(); } }
		return NAME_None;
	}
	ARiotPlayerController* Guest() const
	{
		for (ARiotPlayerController* Item : TActorRange<ARiotPlayerController>(Server)) { if (!Item->IsLocalController()) { return Item; } }
		return nullptr;
	}
	ARiotGameMode& Mode() const { return *Server->GetAuthGameMode<ARiotGameMode>(); }
	bool BothWaiting() const { return Match(Client) && Match(Client)->bLobby && Match(Client)->GetRanking().Num() == 2 && LocalState(Client) && CountBodies(Client) == 0; }

	TEST_METHOD(PickPlayReturn)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return Local(Server) && Guest() && Match(Server)->bLobby && Match(Server)->GetRanking().Num() == 2; })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return BothWaiting(); })
			.ThenClient(0, [this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(Match(Client)->Bots == 2 && CountBodies(Server) == 0, TEXT("待合室には体がない")));
				Local(Client)->ServerChooseCharacter(4);
				// 範囲の外は、部屋が捨てる。
				Local(Client)->ServerChooseCharacter(200);
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return Guest()->GetPlayerState<ARiotPlayerState>()->Character == 4; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Mode().SetLobbyMap("arena"); Mode().SetLobbyBots(3); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return MapOf(Client) == "arena" && Match(Client)->Bots == 3 && LocalState(Client)->Character == 4; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Mode().StartMatch(); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) {
				const ARiotCharacter* Body = Cast<ARiotCharacter>(Local(Client)->GetPawn());
				return !Match(Client)->bLobby && Body && Body->CanAct() && Body->GetCharacterIndex() == 4 && CountBodies(Client) == 5 && Match(Client)->GetRanking().Num() == 5;
			})
			.ThenClient(0, [this](FBasePIENetworkComponentState&) { Local(Client)->ServerChooseCharacter(1); })
			.ThenServer([this](FBasePIENetworkComponentState&) { Mode().EndMatch(); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Match(Client)->bEnded; })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(Guest()->GetPlayerState<ARiotPlayerState>()->Character == 4, TEXT("試合中は替えられない")));
				Mode().PlayAgain();
			})
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return BothWaiting() && !Match(Client)->bEnded; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Mode().StartMatch(); })
			.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Cast<ARiotCharacter>(Local(Client)->GetPawn()) && CountBodies(Client) == 5 && !Match(Client)->bLobby; });
	}

	// 待合室で抜けると席が空き、始めると詰まる。
	TEST_METHOD(LeaveWhileWaiting)
	{
		TestRunner->AddExpectedError(TEXT("ConnectionLost"), EAutomationExpectedErrorFlags::Contains, 0);
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return Local(Server) && Guest() && Match(Server)->GetRanking().Num() == 2; })
			.ThenServer([this](FBasePIENetworkComponentState&) { Guest()->GetNetConnection()->Close(); })
			.UntilServer([this](FBasePIENetworkComponentState&) { return !Guest() && Match(Server)->GetRanking().Num() == 1; }, FTimespan::FromSeconds(10))
			.ThenServer([this](FBasePIENetworkComponentState&) {
				ASSERT_THAT(IsTrue(Match(Server)->bLobby && CountBodies(Server) == 0, TEXT("ボットは引き継がない")));
				Mode().StartMatch();
				ASSERT_THAT(IsTrue(CountBodies(Server) == 3 && LocalState(Server)->Seat == 0, TEXT("1人とボット2体で始まる")));
			});
	}
};

#endif

#endif // WITH_EDITOR
