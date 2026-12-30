#pragma once
#include "CoreMinimal.h"
#include "RiotCore/Footsteps.h"
#include "RiotCore/Settings.h"
#include "Subsystems/WorldSubsystem.h"
#include <string>
#include "RiotEffects.generated.h"

class ARiotMapActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

// 小さな飛び散る物、光の筋、音。遊びの結果には関わらない。見た目の作り込みは U-3 で行う。
UCLASS()
class RIOT_API URiotEffects : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	URiotEffects();
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(URiotEffects, STATGROUP_Tickables); }

	// 光の筋。太い筋 (ThickBeam 以上) は、白い芯と色の付いた外側の2重の丸い光にし、銃口から広げる。
	void Beam(const FVector& From, const FVector& To, const FLinearColor& Color, double WidthMeters, double Seconds);
	void Sparks(const FVector& At, const FVector& Normal, const FLinearColor& Color);
	void Casing(const FVector& At, const FVector& Velocity, bool bShell);

	// 縮んで消える光る粒を1つ。大きさは m、速度は cm/秒。
	void Puff(const FVector& At, const FVector& Velocity, double SizeMeters, const FLinearColor& Color, double Seconds);
	// 飛ぶ弾の破裂: 火の玉、破片、光、音。
	void Burst(const riot::ProjectileSettings& Projectile, const FVector& At);

	// 名前は JSON の *_sound と同じ。空なら何もしない。
	void Play(const std::string& Name);
	void PlayAt(const std::string& Name, const FVector& At);
	// 足音。bOwn は自分の足音で、近くで小さく鳴らす。鳴らした音の名前を返す。
	std::string Footstep(const riot::StepSound& Step, const FVector& Feet, bool bOwn);
	USoundBase* FindSound(const std::string& Name);
	// 設定の効果音の音量 (0〜1)
	static float GetVolume();
	USoundAttenuation* GetAttenuation() const { return Attenuation; }

private:
	struct FBit
	{
		int32 Part = 0;
		FVector Velocity = FVector::ZeroVector;
		FVector Scale = FVector::OneVector;
		double Gravity = 0.0;
		double Left = 0.0;
		double Total = 1.0;
		// 光の筋は、長さを保って細くなる。長さの向きは X で、丸い筋だけ Z
		bool bKeepLength = false;
		bool bRound = false;
	};
	struct FFlash
	{
		double Left = 0.0;
		double Power = 0.0;
	};
	void Shine(const FVector& At, const FLinearColor& Color, double Power, double RadiusCm);
	FBit& Emit(const FTransform& Place, const FLinearColor& Color, double Seconds, UStaticMesh* Round = nullptr);
	// 太い筋の1本。先の細い部分と、その先のまっすぐな部分
	void Ray(const FVector& From, const FVector& To, const FLinearColor& Color, double WidthMeters, double Seconds);

	UPROPERTY()
	TObjectPtr<AActor> Holder;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
	// 一瞬だけ光る明かり。使い回す
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lights;
	TArray<FFlash> Flashes;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;
	// 太い筋の形 (円柱、円すい) と、重ねると明るくなる材質
	UPROPERTY()
	TObjectPtr<UStaticMesh> Tube;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Cone;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Soft;
	// Parts と同じ並び。太い筋に使った物だけ中身がある
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SoftLooks;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Glow;
	// 飛ぶ弾の形。初めて撃った瞬間に止まらないよう、読んで持っておく
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Shells;
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY()
	TObjectPtr<USoundAttenuation> Attenuation;
	// 足音の聞こえる距離 (cm) ごとの小さくなり方。壁の向こうではこもる
	UPROPERTY()
	TMap<int32, TObjectPtr<USoundAttenuation>> StepReach;
	TWeakObjectPtr<ARiotMapActor> MapActor;

	TArray<int32> Free;
	TArray<FBit> Bits;
};
