#include "RiotSession.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "RiotDataSubsystem.h"
#include "RiotUser.h"

DEFINE_LOG_CATEGORY_STATIC(LogRiotSession, Log, All);

namespace
{
const FName World("/Engine/Maps/Entry");
const FString MatchMode = TEXT("game=/Script/Riot.RiotGameMode");
// Steam の部屋の目印。テスト用アプリ 480 は世界中の開発者が共有しているので、他のゲームの部屋と区別する
const FName RoomKey("RAINBURN");
const FName IpDriver("/Script/OnlineSubsystemUtils.IpNetDriver");
const FName SteamDriver("/Script/SteamSockets.SteamSocketsNetDriver");

FString GetVersion() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->GetVersion(); }
FString MapOption() { return FString::Printf(TEXT("RiotMap=%s"), UTF8_TO_TCHAR(URiotUser::Get().GetSettings().map.c_str())); }
FString BotsOption() { return FString::Printf(TEXT("RiotBots=%d"), URiotUser::Get().GetSettings().bots); }
} // namespace

void URiotSession::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	NetworkFailed = GEngine->OnNetworkFailure().AddUObject(this, &URiotSession::OnNetworkFailure);
	TravelFailed = GEngine->OnTravelFailure().AddUObject(this, &URiotSession::OnTravelFailure);
	if (const IOnlineSessionPtr Rooms = GetRooms())
	{
		Created = Rooms->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &URiotSession::OnCreated));
		Joined = Rooms->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &URiotSession::OnJoined));
		Invited = Rooms->AddOnSessionUserInviteAcceptedDelegate_Handle(FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &URiotSession::OnInvited));
		UE_LOG(LogRiotSession, Display, TEXT("Steam につながった"));
	}
}

void URiotSession::Deinitialize()
{
	GEngine->OnNetworkFailure().Remove(NetworkFailed);
	GEngine->OnTravelFailure().Remove(TravelFailed);
	if (const IOnlineSessionPtr Rooms = GetRooms())
	{
		Rooms->ClearOnCreateSessionCompleteDelegate_Handle(Created);
		Rooms->ClearOnJoinSessionCompleteDelegate_Handle(Joined);
		Rooms->ClearOnSessionUserInviteAcceptedDelegate_Handle(Invited);
		LeaveRoom();
	}
	Super::Deinitialize();
}

IOnlineSessionPtr URiotSession::GetRooms() const
{
	const IOnlineSubsystem* Steam = IOnlineSubsystem::DoesInstanceExist(STEAM_SUBSYSTEM) ? IOnlineSubsystem::Get(STEAM_SUBSYSTEM) : nullptr;
	return Steam ? Steam->GetSessionInterface() : nullptr;
}

bool URiotSession::HasSteam() const { return GetRooms().IsValid(); }

void URiotSession::Say(const FString& Key, bool bNowBusy)
{
	Message = Key.IsEmpty() ? FText::GetEmpty() : RiotText::Word(Key);
	bBusy = bNowBusy;
}

void URiotSession::UseSteamDriver(bool bSteam)
{
	for (FNetDriverDefinition& Definition : GEngine->NetDriverDefinitions)
	{
		if (Definition.DefName == NAME_GameNetDriver) { Definition.DriverClassName = bSteam ? SteamDriver : IpDriver; }
	}
}

void URiotSession::LeaveRoom()
{
	bSteamRoom = false;
	if (const IOnlineSessionPtr Rooms = GetRooms(); Rooms && Rooms->GetNamedSession(NAME_GameSession)) { Rooms->DestroySession(NAME_GameSession); }
}

void URiotSession::Travel(const FString& Options, bool bKeepRoom)
{
	if (!bKeepRoom)
	{
		LeaveRoom();
		UseSteamDriver(false);
	}
	UGameplayStatics::OpenLevel(GetGameInstance(), World, true, Options);
}

void URiotSession::PlayWithBots()
{
	Say(FString(), true);
	Travel(MatchMode + TEXT("?") + MapOption() + TEXT("?") + BotsOption(), false);
}

void URiotSession::HostByAddress()
{
	Say(FString(), true);
	Travel(TEXT("listen?") + MatchMode + TEXT("?RiotLobby=1?") + MapOption() + TEXT("?") + BotsOption(), false);
}

void URiotSession::JoinByAddress(const FString& Address)
{
	FString Wanted = Address.TrimStartAndEnd();
	if (Wanted.IsEmpty()) { Wanted = TEXT("127.0.0.1"); }
	// URL の区切りが混ざると、別の頼みになってしまう。
	int32 Bad = INDEX_NONE;
	if (Wanted.FindChar('?', Bad) || Wanted.FindChar('/', Bad) || Wanted.FindChar('#', Bad) || Wanted.FindChar(' ', Bad))
	{
		Say(TEXT("NET_FAILED"), false);
		return;
	}
	LeaveRoom();
	UseSteamDriver(false);
	Message = RiotText::Word("NET_CONNECTING", {{TEXT("address"), FText::FromString(Wanted)}});
	bBusy = true;
	if (APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController()) { Player->ClientTravel(Wanted, TRAVEL_Absolute); }
}

void URiotSession::GoToTitle()
{
	bBusy = false;
	LeaveRoom();
	UseSteamDriver(false);
	UGameplayStatics::OpenLevel(GetGameInstance(), World, true, TEXT("game=/Script/Riot.RiotTitleMode"));
}

FOnlineSessionSettings URiotSession::MakeRoom(bool bOpen) const
{
	FOnlineSessionSettings Room;
	Room.NumPublicConnections = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().net.max_players;
	// 一覧に出さず、招待された人だけが入れる (Steam の非公開の部屋になる組み合わせ)。
	Room.bShouldAdvertise = true;
	Room.bAllowInvites = true;
	Room.bAllowJoinViaPresence = false;
	Room.bAllowJoinViaPresenceFriendsOnly = false;
	Room.bUsesPresence = true;
	Room.bUseLobbiesIfAvailable = true;
	Room.bAllowJoinInProgress = bOpen;
	Room.Set(RoomKey, GetVersion(), EOnlineDataAdvertisementType::ViaOnlineService);
	return Room;
}

void URiotSession::HostOnSteam()
{
	const IOnlineSessionPtr Rooms = GetRooms();
	if (!Rooms)
	{
		Say(TEXT("NET_STEAM_MISSING"), false);
		return;
	}
	Say(TEXT("NET_STEAM_CREATING"), true);
	const auto Create = [this, Rooms] { Rooms->CreateSession(0, NAME_GameSession, MakeRoom(true)); };
	if (Rooms->GetNamedSession(NAME_GameSession))
	{
		Rooms->DestroySession(NAME_GameSession, FOnDestroySessionCompleteDelegate::CreateWeakLambda(this, [Create](FName, bool) { Create(); }));
		return;
	}
	Create();
}

void URiotSession::OnCreated(FName Name, bool bOk)
{
	UE_LOG(LogRiotSession, Display, TEXT("Steam の部屋: %s"), bOk ? TEXT("作れた") : TEXT("作れなかった"));
	if (!bOk)
	{
		Say(TEXT("NET_STEAM_FAILED"), false);
		return;
	}
	bSteamRoom = true;
	UseSteamDriver(true);
	Say(FString(), true);
	Travel(TEXT("listen?") + MatchMode + TEXT("?RiotLobby=1?") + MapOption() + TEXT("?") + BotsOption(), true);
}

void URiotSession::Arrive()
{
	bBusy = false;
	Message = FText::GetEmpty();
}

void URiotSession::SetOpen(bool bOpen)
{
	const IOnlineSessionPtr Rooms = GetRooms();
	if (bSteamRoom && Rooms && Rooms->GetNamedSession(NAME_GameSession))
	{
		FOnlineSessionSettings Room = MakeRoom(bOpen);
		Rooms->UpdateSession(NAME_GameSession, Room, true);
	}
}

void URiotSession::Invite()
{
	const IOnlineSubsystem* Steam = IOnlineSubsystem::Get(STEAM_SUBSYSTEM);
	const IOnlineExternalUIPtr Screens = Steam ? Steam->GetExternalUIInterface() : nullptr;
	const bool bOk = bSteamRoom && Screens && Screens->ShowInviteUI(0, NAME_GameSession);
	Say(bOk ? FString() : FString(TEXT("NET_STEAM_OVERLAY")), false);
}

void URiotSession::OnInvited(const bool bOk, const int32 Player, FUniqueNetIdPtr User, const FOnlineSessionSearchResult& Room)
{
	FString Version;
	// 目印がないのは、同じテスト用アプリを使う別のゲームの部屋。
	if (!bOk || !Room.IsValid() || !Room.Session.SessionSettings.Get(RoomKey, Version))
	{
		Say(TEXT("NET_FAILED"), false);
		return;
	}
	if (Version != GetVersion())
	{
		Say(TEXT("NET_VERSION"), false);
		return;
	}
	Say(TEXT("NET_STEAM_JOINING"), true);
	const IOnlineSessionPtr Rooms = GetRooms();
	if (Rooms->GetNamedSession(NAME_GameSession))
	{
		Rooms->DestroySession(NAME_GameSession, FOnDestroySessionCompleteDelegate::CreateWeakLambda(this, [this, Room](FName, bool) { JoinRoom(Room); }));
		return;
	}
	JoinRoom(Room);
}

void URiotSession::JoinRoom(const FOnlineSessionSearchResult& Room)
{
	FOnlineSessionSearchResult Wanted = Room;
	Wanted.Session.SessionSettings.bUsesPresence = true;
	Wanted.Session.SessionSettings.bUseLobbiesIfAvailable = true;
	GetRooms()->JoinSession(0, NAME_GameSession, Wanted);
}

void URiotSession::OnJoined(FName Name, EOnJoinSessionCompleteResult::Type Result)
{
	FString Address;
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	if (Result != EOnJoinSessionCompleteResult::Success || !GetRooms()->GetResolvedConnectString(NAME_GameSession, Address) || !Player)
	{
		LeaveRoom();
		Say(TEXT("NET_FAILED"), false);
		return;
	}
	bSteamRoom = true;
	UseSteamDriver(true);
	UE_LOG(LogRiotSession, Display, TEXT("Steam の部屋へ入る"));
	Player->ClientTravel(Address, TRAVEL_Absolute);
}

FText URiotSession::Explain(ENetworkFailure::Type Failure, const FString& Reason, bool bWasInRoom)
{
	if (Reason.StartsWith(TEXT("NET_"))) { return RiotText::Word(Reason); }
	if (Failure == ENetworkFailure::OutdatedClient || Failure == ENetworkFailure::OutdatedServer) { return RiotText::Word("NET_VERSION"); }
	if (Failure == ENetworkFailure::NetDriverListenFailure) { return RiotText::Word("NET_HOST_FAILED"); }
	return RiotText::Word(bWasInRoom ? "NET_LOST" : "NET_FAILED");
}

void URiotSession::OnNetworkFailure(UWorld* InWorld, UNetDriver* Driver, ENetworkFailure::Type Failure, const FString& Reason)
{
	// 同じプログラムで部屋と参加者を動かすテストでは、相手の側の知らせも届く。
	if (InWorld && InWorld->GetGameInstance() != GetGameInstance()) { return; }
	const bool bListenFailed = Failure == ENetworkFailure::NetDriverListenFailure;
	// 部屋を立てた人は、誰かが抜けても続ける。
	if (Driver && Driver->IsServer() && !bListenFailed) { return; }
	const FText Why = Explain(Failure, Reason, InWorld && InWorld->GetNetMode() == NM_Client);
	// 入れなかった理由を、その後に届く「切れた」で消さない。
	if (bBusy || Message.IsEmpty()) { Message = Why; }
	UE_LOG(LogRiotSession, Display, TEXT("つながらない: %s (%s)"), *Message.ToString(), *Reason);
	bBusy = false;
	LeaveRoom();
	if (bListenFailed && GetGameInstance()->GetWorld())
	{
		GetGameInstance()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &URiotSession::GoToTitle));
	}
}

void URiotSession::OnTravelFailure(UWorld* InWorld, ETravelFailure::Type Failure, const FString& Reason)
{
	if (InWorld && InWorld->GetGameInstance() != GetGameInstance()) { return; }
	UE_LOG(LogRiotSession, Display, TEXT("移れない: %s"), *Reason);
	if (bBusy || Message.IsEmpty()) { Message = RiotText::Word("NET_FAILED"); }
	bBusy = false;
}
