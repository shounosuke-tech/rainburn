#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "RiotMatch.generated.h"

// 1人の参加者 (人かボット) の、全員に見える成績。部屋だけが書く。
UCLASS()
class RIOT_API ARiotPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ARiotPlayerState();

	// 席の番号。-1 なら、まだ試合に入っていない
	UPROPERTY(Replicated)
	int32 Seat = -1;
	UPROPERTY(Replicated)
	int32 Points = 0;
	// 選んだキャラクター (versus.json の一覧の番号)
	UPROPERTY(Replicated)
	uint8 Character = 0;
	// 生き返る時刻 (部屋の時計)。倒れていなければ 0
	UPROPERTY(Replicated)
	double RespawnAt = 0.0;
	// 最後に自分を倒した人。自分か、誰でもなければ null
	UPROPERTY(Replicated)
	TObjectPtr<ARiotPlayerState> DownedBy;

	// 画面に出す名前。見ている人自身なら「あなた」。
	FText GetShownName(const APlayerState* Viewer) const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};

// 試合の進み具合。決まりは ARiotGameMode (部屋) が進め、ここは全員に見せる値だけを持つ。
UCLASS()
class RIOT_API ARiotGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	// 終わる時刻 (部屋の時計)
	UPROPERTY(Replicated)
	double EndsAt = 0.0;
	UPROPERTY(Replicated)
	bool bEnded = false;

	// 待合室: まだ誰も体を持たず、キャラクターとマップを選んでいる
	UPROPERTY(Replicated)
	bool bLobby = false;
	// 待合室で選んでいるボットの数
	UPROPERTY(Replicated)
	uint8 Bots = 0;

	// 射撃場: 時間切れも得点もない
	UPROPERTY(Replicated)
	bool bRange = false;

	double GetTimeLeft() const { return bEnded ? 0.0 : FMath::Max(EndsAt - GetServerWorldTimeSeconds(), 0.0); }
	// 得点の高い順。同点なら席の順。
	TArray<const ARiotPlayerState*> GetRanking() const;
	// 1 から。同点なら同じ順位。
	int32 GetRank(const ARiotPlayerState& Player) const;

	// 倒した人の画面に知らせる。
	UFUNCTION(NetMulticast, Reliable)
	void MulticastDowned(ARiotPlayerState* Killer, ARiotPlayerState* Victim);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
