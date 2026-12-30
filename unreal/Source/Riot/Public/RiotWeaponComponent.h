#pragma once
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "RiotCore/Ballistics.h"
#include "RiotCore/Combat.h"
#include "RiotCore/GunMotion.h"
#include "RiotCore/HitTest.h"
#include "RiotCore/MoveState.h"
#include "RiotWeaponComponent.generated.h"

class ARiotCharacter;
class ARiotDeployable;
class UAudioComponent;
class URiotBodyComponent;
class URiotEffects;

// 部屋が数えた ULT のたまり具合。
USTRUCT()
struct FRiotUlt
{
	GENERATED_BODY()

	UPROPERTY()
	uint16 Charge = 0;
	// 使った回数の下8ビット
	UPROPERTY()
	uint8 Uses = 0;
};

// 撃つ、殴る。銃の状態は RiotCore/Combat で、移動の1回の更新ごとに、部屋と参加者の両方が同じ計算をする。
// 当たりは部屋だけが決め、撃った人へ知らせる。音と光は、撃った人の画面では返事を待たずに出す。
UCLASS()
class RIOT_API URiotWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URiotWeaponComponent();

	riot::Combat& GetCombat();
	const riot::Combat& GetCombat() const { return const_cast<URiotWeaponComponent*>(this)->GetCombat(); }

	// 移動の更新の前に1回。bReplay は、位置の直しの後のやり直し (音や弾は出さない)。突進は呼んだ側が始める。
	riot::CombatEvents AdvanceMove(double DeltaTime, const riot::CombatInput& Input, double Yaw, const riot::motion::MoveState& Move, bool bInAir, bool bReplay);
	// 突進中に、前の相手に触れたか。部屋では威力も与える。
	bool CheckDashHit(const riot::motion::MoveState& Move, double ViewTime, bool bReplay);

	// 操作している人の画面だけ: 反動を進める。視点に足す上向きの角度 (度)。
	void AdvanceRecoil(double DeltaTime) { Recoil.advance(DeltaTime); }
	double GetRecoilOffset() const { return Recoil.offset; }

	// 開発用: 2つ目の枠の銃を、一覧の次の銃に替える。
	UFUNCTION(Server, Reliable)
	void ServerNextGun();
	// 開発用: 技をすぐ使えるようにする。
	UFUNCTION(Server, Reliable)
	void ServerFillUlt();

	// F: 床の銃と、手の銃を入れ替える。
	UFUNCTION(Server, Reliable)
	void ServerSwapGun();
	// 拾った音を出す (部屋だけが呼ぶ)。
	UFUNCTION(Client, Unreliable)
	void ClientPicked(bool bGun);

	// 当てた結果を、撃った人の画面に出す (部屋だけが呼ぶ)。
	UFUNCTION(Client, Unreliable)
	void ClientReport(bool bDowned, bool bWeak, FVector_NetQuantize10 At);
	// 飛ぶ弾が破裂した。落とすと、消えない弾が画面に残るので、必ず届ける (部屋だけが呼ぶ)。
	UFUNCTION(NetMulticast, Reliable)
	void MulticastBurst(uint8 Kind, int32 Id, FVector_NetQuantize10 At);

	// 撃たれた人へ知らせる (部屋だけが呼ぶ)。
	void NotifyHurt(const FVector& From);

	// 画面の表示に使う値。操作している人の画面だけで動く。
	enum class EMark : uint8 { Hit, Weak, Down };
	double MarkLeft = 0.0;
	EMark Mark = EMark::Hit;
	double HurtLeft = 0.0;
	FVector HurtFrom = FVector::ZeroVector;
	int32 HurtCount = 0;
	// 手元の銃の動き。1 から 0 へ戻る
	double Kick = 0.0;
	double Flash = 0.0;
	double CycleShow = 0.0;
	double Swing = 0.0;
	riot::Melee SwingKind = riot::Melee::None;

	// 次にポンプやボルトが動くまで (秒)。負なら動かない。
	double GetCycleLeft() const { return CycleLeft; }
	// 手に持っている銃の、手元の動きの数値。素手なら null。
	const riot::GunMotionSettings* GetMotion() const;

	// 部屋が知らせてきた当たりの数と、手元で撃った数 (テスト用)。
	int32 ConfirmedHits = 0;
	int32 LocalShots = 0;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	using FShotHit = riot::ballistics::RayHit;

	ARiotCharacter* GetCharacter() const;
	bool IsLocal() const;
	URiotEffects* GetEffects() const;

	// From から To までで、最初に当たる壁か体。部屋では、体を ViewTime へ巻き戻す。bThrough なら壁を調べず、人と技で置いた物だけ。
	FShotHit Resolve(const riot::Vec3& From, const riot::Vec3& To, bool bIncludeSelf, double ViewTime, TConstArrayView<int32> Skip = {}, bool bThrough = false) const;
	// 突き抜ける弾が通る壁の、入り口ごとに火花を出す。
	void SparkWalls(const FVector& From, const FVector& To) const;
	void Shoot(const riot::WeaponSettings& Gun, int32 GunIndex, const riot::Vec3& Eye, const riot::Vec3& Aim, double ViewTime);
	// その時刻に撃った人が見ていた体。当ててはいけなければ空。
	TOptional<riot::Pose> SeenPose(const URiotBodyComponent& Body, double ViewTime) const;
	ARiotDeployable* DeployableAt(int32 Target) const;
	void UseAbility(const riot::AbilitySettings& Ability, riot::AbilitySlot Slot, double Yaw, const riot::Vec3& Eye, const riot::Vec3& Aim);
	// 周りの相手に、技の部品 (ability_effects.json) の効果を与える。bShock なら使った瞬間の1回、そうでなければ続く間の1回分。部屋だけが呼ぶ。
	void AffectAround(const riot::AbilityExtra& Extra, bool bShock);
	void UpdateFields(double DeltaTime);
	void ShowShock(const riot::AbilitySettings& Ability) const;
	UFUNCTION()
	void OnRep_Ult();
	void SwingFists(riot::Melee Kind, const riot::Vec3& Eye, const riot::Vec3& Aim, double ViewTime);
	// 音、光の筋、壁の火花だけを出す。
	void ShowShot(const riot::WeaponSettings& Gun, int32 Shot, double AimAmount, const riot::Vec3& Eye, const riot::Vec3& Aim);
	void Throw(int32 Thrown, const riot::Vec3& Eye, const riot::Vec3& Aim);
	// 手から飛ばす (投げ物と、飛ばす技)。Id は、部屋と参加者の画面で同じ1発を見分ける番号。
	void Fling(uint8 Kind, int32 Id, const riot::Vec3& Eye, const riot::Vec3& Aim);
	// 飛ぶ弾を撃つ銃なら、散り方を入れた向きへ1発飛ばす。
	void LaunchFrom(const riot::WeaponSettings& Gun, int32 Shot, double AimAmount, const riot::Vec3& Eye, const riot::Vec3& Aim);
	void EjectCasing(const riot::WeaponSettings& Gun);
	void ShowSwing(riot::Melee Kind, const FVector& At);
	void PlayLocalEvents(const riot::CombatEvents& Events);
	void UpdateReloadSounds();
	void UpdateSpinSound(double DeltaTime);
	// 溜める音。溜めている間だけ鳴り、離すか撃つと止まる。他の人にも聞こえる
	void UpdateChargeSound();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShot(uint8 GunIndex, int32 Shot, uint8 AimAmount, FVector_NetQuantize10 Eye, FVector_NetQuantizeNormal Aim);
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSwing(uint8 Kind);
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAbility(uint8 Slot);
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastThrow(uint8 Kind, int32 Id, FVector_NetQuantize10 Eye, FVector_NetQuantizeNormal Aim);
	UFUNCTION(Client, Unreliable)
	void ClientHurt(FVector_NetQuantize10 From);

	TOptional<riot::Combat> Combat;
	UPROPERTY(ReplicatedUsing = OnRep_Ult)
	FRiotUlt UltSent;
	bool bUltWaiting = false;
	double FieldWait = 0.0;
	double FieldShowWait = 0.0;
	riot::Recoil Recoil;
	// ポンプやボルトの音を鳴らすまでの残り (秒)。負なら鳴らさない
	double CycleLeft = -1.0;
	double RackLeft = -1.0;
	double LastReloadProgress = 0.0;
	int32 LastAmmo = 0;
	int32 LastSlot = 0;

	// 他の人の刃の銃: 届いた知らせから見積もった刃の速さ
	double RemoteSpin = 0.0;
	double RemoteSpinLeft = 0.0;
	const riot::WeaponSettings* RemoteSpinGun = nullptr;
	UPROPERTY()
	TObjectPtr<UAudioComponent> SpinAudio;
	UPROPERTY()
	TObjectPtr<UAudioComponent> ChargeAudio;
};
