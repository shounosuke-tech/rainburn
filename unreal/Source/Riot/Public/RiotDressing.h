#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RiotCore/MapData.h"
#include "RiotDressing.generated.h"

class FJsonObject;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

// マップの見た目。Content/Data/dressing/<名前>.json に、面の材質、小物、光、霧、雨を書く。書き方はスキル riot-visual。
// 見えるだけで、当たりはない。各自の PC で作り、通信しない。ファイルがなければ、マップは灰色の箱のまま。
UCLASS()
class RIOT_API ARiotDressing : public AActor
{
	GENERATED_BODY()

public:
	ARiotDressing();

	// 着せられたら true。空や月の明るさは、呼んだ側が Sky から決める。
	bool Dress(FName MapName, const riot::MapData& Map);

	struct FSky
	{
		FRotator Moon = FRotator(-50.0, 35.0, 0.0);
		float MoonPower = 1.0f;
		FLinearColor MoonColor = FLinearColor::White;
		float Ambient = 1.0f;
		FLinearColor AmbientColor = FLinearColor::White;
		float Fill = 0.2f;
	};
	FSky Sky;
	// マップの形 (Map.shapes と同じ順) ごとの、踏んだときの音の種類 (footsteps.json の surfaces)
	TArray<FName> Steps;

private:
	// 同じ形と色の物をまとめて、1回で描く。
	struct FBatch { UStaticMesh* Mesh = nullptr; UMaterialInterface* Look = nullptr; FLinearColor Tint = FLinearColor::Black; TArray<FTransform> Places; float SeenWithin = 0.0f; };

	void Place(const FString& Prop, const FTransform& Where, const FString& Color, const FJsonObject* Light);
	void Place(UMaterialInterface* Look, const FVector& Center, const FVector& SizeM, const FQuat& Turn = FQuat::Identity, bool bRound = false);
	void AddLight(const FVector& At, const FJsonObject& Light, const FLinearColor& Otherwise);
	void AddRain(int32 Count);
	UMaterialInterface* Look(const FString& Name) const;

	TMap<FString, FBatch> Batches;
	UPROPERTY()
	TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> Looks;
};
