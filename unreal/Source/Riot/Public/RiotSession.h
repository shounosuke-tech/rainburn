#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RiotSession.generated.h"

class UNetDriver;

// 試合の始め方: ボットと遊ぶ、部屋を立てる、部屋に入る、題名画面へ戻る。Steam の部屋と招待もここで扱う。
// 試合の中身は知らない。世界を移るたびに、どの形で始めるかを URL に書いて渡す。
UCLASS()
class RIOT_API URiotSession : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void PlayWithBots();
	void HostByAddress();
	void JoinByAddress(const FString& Address);
	// 招待された人だけが入れる Steam の部屋を作る。
	void HostOnSteam();
	// Steam の招待画面を開く。
	void Invite();
	void GoToTitle();
	// 試合か待合室の世界に着いた。
	void Arrive();
	// 部屋の受け付けを、待合室の間だけ開く。
	void SetOpen(bool bOpen);

	bool HasSteam() const;
	bool IsSteamRoom() const { return bSteamRoom; }
	bool IsBusy() const { return bBusy; }
	// 題名画面と待合室に出す知らせ (接続中、入れなかった理由)
	FText Message;

	// 部屋がつながりを断る理由。画面の文章のキーをそのまま送る。
	static FText Explain(ENetworkFailure::Type Failure, const FString& Reason, bool bWasInRoom);

private:
	void Travel(const FString& Options, bool bKeepRoom);
	void LeaveRoom();
	// 直接つなぐときと Steam の中継とで、通信の部品を替える。
	static void UseSteamDriver(bool bSteam);
	void Say(const FString& Key, bool bNowBusy);
	void OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Failure, const FString& Reason);
	void OnTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Reason);
	void OnCreated(FName Name, bool bOk);
	void OnInvited(const bool bOk, const int32 Player, FUniqueNetIdPtr User, const FOnlineSessionSearchResult& Room);
	void OnJoined(FName Name, EOnJoinSessionCompleteResult::Type Result);
	void JoinRoom(const FOnlineSessionSearchResult& Room);
	FOnlineSessionSettings MakeRoom(bool bOpen) const;
	IOnlineSessionPtr GetRooms() const;

	bool bSteamRoom = false;
	bool bBusy = false;
	FDelegateHandle Created, Invited, Joined, NetworkFailed, TravelFailed;
};
