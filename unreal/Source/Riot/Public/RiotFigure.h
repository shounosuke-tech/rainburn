#pragma once
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "RiotFigure.generated.h"

class UAnimSequence;
class UStaticMeshComponent;

// 他の人の体に見せる、していること。
namespace ERiotAct
{
enum : uint8 { Reload = 1, Slide = 2, Climb = 4, Air = 8, Charge = 16 };
}

// 他の人に見える体のその瞬間。長さは cm、角度は度、向きは体から見た物 (X 前、Y 右)。
struct FRiotFigureState
{
	FVector2D Velocity = FVector2D::ZeroVector;
	double Pitch = 0.0;
	// 当たりの頭の中心の高さ。見た目の頭をここに合わせる
	double HeadHeight = 160.0;
	// 0 立つ、1 しゃがむ
	double Crouch = 0.0;
	bool bInAir = false;
	// 0 から 1。動きの混ざり具合
	double Reload = 0.0;
	double Slide = 0.0;
	double Climb = 0.0;
	// 倒れた具合。手足の力が抜ける
	double Limp = 0.0;
	// 素手の突きと蹴り。0 は構え、1 は伸びきった所
	double Punch = 0.0;
	double Kick = 0.0;
	// リロードの間の、左手の往復 (0 は銃、1 は腰の弾倉)
	double Fetch = 0.0;
	// 見た目の形を映す倍率
	double Scale = 0.95;
	// 体から見た銃の、左手を添える所 (銃の原点から)。持っていなければ空
	TOptional<FVector> GripL;
	FVector GripR = FVector::ZeroVector;
	bool bArmed = false;
};

// 動き: 標準の人形の走り、歩き、構え、落下を混ぜ、上半身は狙いの向きに合わせる。足りない所 (しゃがみ、左手) は骨を計算で曲げる。
UCLASS(Transient)
class RIOT_API URiotFigureAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	struct FClip
	{
		const UAnimSequence* Sequence = nullptr;
		double Speed = 0.0; // その場で足が滑らない速さ (cm/s)
		double Way = 0.0;   // 進む向き (度、右が正)
		double Time = 0.0;
		double Weight = 0.0;
	};
	enum { Idle, Fall, Walk, Jog = Walk + 8, ClipCount = Jog + 8 };

	FRiotFigureState State;
	TArray<FClip> Clips;

	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Sequences;
};

// 他の人に見える体と、手に持つ銃。見た目だけで、当たりは URiotBodyComponent が Shape から決める。
UCLASS()
class RIOT_API URiotFigure : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	URiotFigure();

	// /Game/Art/Characters/<名前> の体を着る。まだなければ false。
	bool Wear(const FString& Name);
	// キャラクターの体の大きさ (characters.json の body_scale)。
	void SetBodyScale(double Scale);
	// 体を Color で光らせる。黒なら光らない。
	void SetGlow(const FLinearColor& Color);
	// 技の刀を持たせるときの、Hold に渡す名前
	static constexpr const TCHAR* BladeName = TEXT("blade");
	// 銃を持ち替える。空なら何も持たない。
	void Hold(const FString& Gun);
	// 毎フレーム呼ぶ。速さと地面は、置かれた場所の変化から自分で調べる。
	void Pose(double DeltaTime, double HeightCm, double HeadHeightCm, double PitchDegrees, uint8 Acts = 0);
	// 足元の位置。持ち主の体の真ん中から見た物
	void SetFeet(const FVector& Place);
	// 毎フレーム、Pose の前に呼ぶ。倒れている間は、足元を軸に後ろへ倒れて横たわる。
	void Fall(double DeltaTime, bool bDown);
	// 撃たれた瞬間、体を赤く光らせる。
	void Flash() { FlashLeft = FlashTime; }
	// 持っている刀を振る。素手なら突くか蹴る。
	void Swing(bool bKick);
	// 撮影用: 動きを直に決める。
	void Pose(const FRiotFigureState& State);

private:
	static constexpr double FlashTime = 0.16;
	FVector Feet = FVector::ZeroVector;
	// 0 立っている、1 倒れきった
	double Down = 0.0;
	double FlashLeft = 0.0;
	double SwingLeft = 0.0;
	bool bKicking = false;
	// 滑らかに混ぜた、していること
	double Reloading = 0.0, Sliding = 0.0, Climbing = 0.0, Fetching = 0.0;
	FLinearColor Glow = FLinearColor::Black;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> GunParts;
	// 銃の原点から見た、GunParts の置き方
	TArray<FTransform> GunPlaces;
	FString Held;
	FRiotFigureState Now;
	TOptional<FVector> LastFeet;
	FVector Moving = FVector::ZeroVector;
};
