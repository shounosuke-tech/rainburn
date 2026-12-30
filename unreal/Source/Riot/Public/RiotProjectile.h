#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotCore/Projectile.h"
#include "RiotProjectile.generated.h"

class ARiotCharacter;
class UPointLightComponent;
class UStaticMeshComponent;

// 飛んでいるロケットと投げ物。複製せず、撃った知らせからそれぞれの画面で飛ばす。飛び方は RiotCore/Projectile なので道がそろう。
// 部屋の1発だけが本物で、爆風とダメージを決める。参加者の画面の1発は見た目だけで、部屋の知らせで消える。
UCLASS()
class RIOT_API ARiotProjectile : public AActor
{
	GENERATED_BODY()

public:
	ARiotProjectile();

	// 弾の種類の番号 (projectiles.json の名前の順)。通信で使う。
	static uint8 KindOf(const std::string& Name);
	// 番号がおかしければ null。
	static const riot::ProjectileSettings* SettingsOf(uint8 Kind);
	// 形の素材。Gear/shell_<名前>。なければ null。
	static UStaticMesh* MeshOf(uint8 Kind);

	// Id は撃った人の中での番号。部屋と参加者の画面で、同じ1発を見分ける。
	static ARiotProjectile* Launch(ARiotCharacter& By, uint8 Kind, int32 Id, const riot::Vec3& Eye, const riot::Vec3& Aim);
	// 部屋から破裂の知らせが届いた。手元で先に見せていれば、消すだけ。
	static void ShowBurst(ARiotCharacter& By, uint8 Kind, int32 Id, const FVector& At);

	const riot::Flight& GetFlight() const { return *Flight; }
	uint8 GetKind() const { return Kind; }
	const ARiotCharacter* GetShooter() const { return Shooter.Get(); }

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	riot::FlightHit Touch(const riot::Vec3& From, const riot::Vec3& To) const;
	// 部屋だけ: 爆風を当て、煙や炎を残し、全員に知らせる。
	void Burst();
	// 爆風の中心から、体のどこかが見えているか。
	bool Reaches(const FVector& From, const riot::Pose& Pose, const riot::HitShape& Shape) const;
	void PlaceModel();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Model;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;

	TWeakObjectPtr<ARiotCharacter> Shooter;
	TOptional<riot::Flight> Flight;
	uint8 Kind = 0;
	int32 Id = 0;
	int32 HeardBounces = 0;
	// 見た目は銃口から出し、すぐに本当の道へ寄せる (cm)
	FVector FromMuzzle = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	double TrailWait = 0.0;
	// 決めた大きさになった時の、形の倍率
	double FullScale = 1.0;
	// 参加者の画面で、先に破裂を見せた所
	TOptional<FVector> ShownAt;
	double WaitLeft = 0.0;
};
