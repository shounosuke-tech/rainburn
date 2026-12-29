#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotCore/MapLayout.h"
#include "RiotMapActor.generated.h"

class ARiotDressing;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class USkyLightComponent;

// Content/Data/maps/<名前>.json から、灰色の箱のマップを組み立てる。
// 部屋が名前だけを送り、形は各自の PC で作る。
UCLASS()
class RIOT_API ARiotMapActor : public AActor
{
	GENERATED_BODY()

public:
	ARiotMapActor();

	static bool LoadMap(FName Name, riot::MapData& OutMap);
	void SetMap(FName Name);
	FName GetMapName() const { return MapName; }
	// 上から見た格子 (ミニマップ用)
	const riot::MapLayout& GetLayout() const { return Layout; }
	// 足元の床を踏んだときの音の種類。分からなければ NAME_None
	FName StepAt(const FVector& Feet) const;

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_MapName();

	UPROPERTY(ReplicatedUsing = OnRep_MapName)
	FName MapName;
	riot::MapLayout Layout;
	// 部品の中の番号から、マップの形の番号
	TArray<int32> BoxShapes;
	TArray<int32> CylinderShapes;

	// 足場として通信で指されるので、最初から決まった名前の部品にする。
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Boxes;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Cylinders;
	// 見えず、体だけを止める
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Blockers;
	// 見えるだけで、当たらない
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Decorations;
	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY()
	TObjectPtr<USkyLightComponent> Ambient;
	UPROPERTY()
	TArray<TObjectPtr<UDirectionalLightComponent>> Fills;
	// 出来上がった見た目。あれば、灰色の箱は当たりだけに使う
	UPROPERTY()
	TObjectPtr<ARiotDressing> Dressing;
};
