#pragma once
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "RiotCore/Footsteps.h"
#include "RiotCore/HitTest.h"
#include "RiotCore/Versus.h"
#include "RiotBodyComponent.generated.h"

class UCapsuleComponent;
class URiotFigure;
class UStaticMeshComponent;

// 部屋から送る、ある時刻の体。
USTRUCT()
struct FRiotPose
{
	GENERATED_BODY()

	UPROPERTY()
	double Time = 0.0;
	UPROPERTY()
	FVector_NetQuantize10 Feet = FVector::ZeroVector;
	UPROPERTY()
	uint16 Yaw = 0;
	UPROPERTY()
	uint16 Pitch = 0;
	UPROPERTY()
	uint8 HeightCm = 180;
	UPROPERTY()
	uint8 Life = 0;
	UPROPERTY()
	bool bAlive = true;
	// 持っている銃の番号。-1 は素手
	UPROPERTY()
	int8 Gun = -1;
	// 撃たれた回数。増えると、見ている人の画面で体が赤く光る
	UPROPERTY()
	uint8 Hurts = 0;
	// 効果の続いている技。1: スキル、2: ULT
	UPROPERTY()
	uint8 Effects = 0;
	// していること。ERiotAct の組
	UPROPERTY()
	uint8 Acts = 0;
};

DECLARE_DELEGATE_OneParam(FRiotDowned, const URiotBodyComponent* /*Attacker*/);

// 撃たれる体: 体力、位置の記録 (部屋は巻き戻しに、参加者は補間して映すのに使う)、見た目。
// 見た目と当たりは、どちらも Shape から作る。
UCLASS()
class RIOT_API URiotBodyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URiotBodyComponent();

	// 持ち主のコンストラクタで呼び、仮の頭と胴を作る。
	void CreateParts(UCapsuleComponent* InCapsule);

	// versus.json の一覧の番号。見た目と当たりの大きさと体力を替え、部屋では満タンにする。
	void SetCharacter(int32 Index);

	riot::HitShape Shape;
	// 部屋だけが決める。持っている銃の番号 (versus.json の並び)。-1 は素手
	int32 HeldGun = -1;
	FRiotDowned OnDowned;

	int32 GetHealth() const { return Health; }
	int32 GetMaxHealth() const { return MaxHealth; }
	// 部屋だけが呼ぶ。満タンにもする。
	void SetMaxHealth(int32 Amount) { MaxHealth = Health = Amount; }
	bool IsAlive() const { return Health > 0; }
	int32 GetLife() const { return Life; }

	// 今ここにある体。参加者の画面では、映している体。
	riot::Pose CurrentPose() const;
	// 部屋が記録した、その時刻の体。
	TOptional<riot::Pose> PoseAt(double Time) const;

	// 部屋だけが呼ぶ。Ignored: 倒れている、無敵、試合の外なので、何も起きない。
	enum class EHurt : uint8 { Ignored, Hit, Downed };
	EHurt ApplyDamage(int32 Amount, const URiotBodyComponent* Attacker);
	void Heal(int32 Amount);
	void Revive();
	// 得点に数えず、倒れた状態にする (試合の始めに並べ直すため)。
	void KnockOut() { Health = 0; }
	// 生き返った直後の無敵。撃つか殴ると EndProtection で終わる。
	void Protect(double Seconds);
	void EndProtection() { ProtectedUntil = 0.0; }
	double GetProtectedLeft() const;
	// 部屋だけ: しばらく撃たれなければ、体力が戻るようにする。
	void EnableRegen();

	// 他の人に見えている、効果の続いている技。1: スキル、2: ULT
	uint8 GetShownEffects() const { return Sent.Effects; }
	// 姿を消す技の間で、Eye (cm) からは遠くて見えないか
	bool IsCloakedFrom(const FVector& Eye) const;
	const riot::CharacterSettings& GetCharacterSettings() const;
	// 溜め撃ちの銃を溜めているか (参加者の画面の、他の人の体)
	bool IsShownCharging() const;
	// 届いた、持っている銃の数値。素手なら先頭の銃
	const riot::WeaponSettings& ShownGunSettings() const;
	// 鳴らした足音の数と、最後の音の名前 (テストが見る)
	int32 StepCount = 0;
	std::string LastStep;
	// 殴る、斬る動きを映す。
	void ShowSwing(bool bKick);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Pose();
	void Show(const riot::Pose& Pose);
	// 足が着いたら音を鳴らす。Acts は ERiotAct の組
	void UpdateSteps(double DeltaTime, const riot::Pose& Pose, uint8 Acts);
	uint8 CurrentActs() const;
	void UpdateParts(double Height, bool bAlive);
	// 体の見た目を、その姿勢に合わせる。
	void UpdateFigure(double DeltaTime, const riot::Pose& Pose);

	UPROPERTY()
	TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY()
	TObjectPtr<URiotFigure> Figure;
	// 出来上がった体があり、仮の頭と胴を映さない
	bool bFigureReady = false;
	bool bShownAlive = true;
	uint8 SeenHurts = 0;
	int32 Who = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Pose)
	FRiotPose Sent;
	UPROPERTY(Replicated)
	int32 Health = 200;
	UPROPERTY(Replicated)
	int32 MaxHealth = 200;

	// 無敵の終わる時刻 (部屋の時計)
	UPROPERTY(Replicated)
	double ProtectedUntil = 0.0;

	TOptional<riot::HealthRegen> Regen;
	uint8 Life = 0;
	riot::PoseHistory History;
	riot::Footsteps Steps;
	// 届いた ERiotAct と、その時刻。映している時刻まで待ってから使う
	TArray<TPair<double, uint8>> ActsLog;
	uint8 ShownActs = 0;
};
