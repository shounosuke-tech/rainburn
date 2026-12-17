#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RiotCore/FloorItems.h"
#include "RiotCore/MapData.h"
#include "RiotCore/NavGrid.h"
#include "RiotCore/Versus.h"
#include "RiotGameMode.generated.h"

class ARiotCharacter;
class ARiotGameState;
class ARiotMapActor;
class ARiotPickup;
class ARiotPlayerState;
class URiotBodyComponent;

// 対戦の試合を進める (部屋だけ)。参加者は席で数え、人が足りない席はボットが座る。
// URL の ?RiotMap=arena でマップ (既定は alley)、?RiotBots=3 でボットの数 (既定は versus.json) を選ぶ。
// ?RiotCharacter=medic で、自分のキャラクターを選ぶ。なければ設定に残っている人 (URiotLocalPlayer が名乗る)。
// ?RiotLobby=1 なら、待合室から始める。試合の間は新しく入れず、終わると待合室に戻る。
// ?RiotTargets=1 なら射撃場: ボットも時間切れもなく、最初の復活地点の周りに的を置く。
UCLASS()
class RIOT_API ARiotGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARiotGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual FString InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void Tick(float DeltaSeconds) override;

	// 得点を 0 に戻し、全員を生き返らせて始める。終わった後の「もう一度」でも呼ぶ。
	void BeginMatch();
	void EndMatch();
	// 待合室で、部屋を立てた人が選ぶ。待合室でなければ何もしない。
	void SetLobbyMap(FName Name);
	void SetLobbyBots(int32 Count);
	// 待合室から試合を始める。空いた席はボットで埋める。
	void StartMatch();
	// 試合が終わった後の「もう一度」。待合室のある部屋では、全員で待合室へ戻る。
	void PlayAgain();

	// 抜ける人の体と席と得点を、ボットに渡す。渡せなければ false。
	bool HandToBot(AController* Leaving);
	// F: 足元の銃と、手の銃を入れ替える。
	void SwapGun(ARiotCharacter& Body);

	// その人のキャラクターを替える。体力は満タン、技は最初の状態になる。
	void ChooseCharacter(AController* Player, int32 Index);

	std::vector<riot::Vec3> GetAmmoBoxes() const;
	const riot::FloorItems* GetFloor() const { return Floor.GetPtrOrNull(); }

	// Feet (足元、cm) に立つ人から見える所に、決めた距離で的を置く。Yaw (度) の向きに近い所から探す。
	void PlaceTargets(const FVector& Feet, double Yaw);

private:
	ARiotGameState* GetMatch() const;
	bool UseMap(FName Name);
	void OpenLobby();
	// ボットを外し、人だけを前に詰めて座らせる。
	void SeatPeople();
	int32 CountPeople() const;
	static ARiotPlayerState* StateOf(const AController* Controller);
	// 席を割り当てる。空きがなければ、ボットの席と得点をもらう。座れなければ -1。
	int32 TakeSeat(AController* Player);
	void AddBot(int32 Seat);
	void FillWithBots();
	static int32 RandomCharacter();
	void SetPoints(int32 Seat);
	// 他の人からいちばん遠い復活地点の番号。
	int32 ChooseSpawn(const APawn* For) const;
	FTransform GetSpawn(int32 Index) const;
	void Respawn(int32 Seat);
	void OnDowned(const URiotBodyComponent* Attacker, TWeakObjectPtr<ARiotCharacter> Victim);
	// 床の物の見た目を、決まりの側に合わせる。
	void ShowFloor();

	riot::MapData Map;
	TUniquePtr<riot::NavGrid> Grid;
	TOptional<riot::FloorItems> Floor;
	UPROPERTY()
	TMap<int32, TObjectPtr<ARiotPickup>> Pickups;
	// 席に座っている人とボット。番号は Rules の参加者の番号と同じ
	UPROPERTY()
	TArray<TObjectPtr<AController>> Seats;
	TOptional<riot::VersusRules> Rules;
	UPROPERTY()
	TObjectPtr<ARiotMapActor> Place;
	int32 BotCount = 0;
	bool bHasLobby = false;
	bool bTargets = false;
	bool bStarted = false;
};
