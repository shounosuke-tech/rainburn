#pragma once
#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

// 銃の形。手元、他の人の手、床の3か所で同じ物を使う。
// /Game/Art/Guns に出来上がった形があれば使い、なければ箱と円柱の仮の形を組む。原点は引き金の上の銃身の線で、X 前、Y 右、Z 上 (cm)。
struct FRiotGunModel
{
	enum class EMove : uint8 { Fixed, Magazine, Slide, Blade };
	struct FPart
	{
		EMove Move = EMove::Fixed;
		UStaticMesh* Mesh = nullptr;
		// null なら、形に付いている材質
		UMaterialInterface* Look = nullptr;
		FTransform Place;
	};
	TArray<FPart> Parts;
	FVector GripR = FVector::ZeroVector;
	// 片手で持つ銃なら空
	TOptional<FVector> GripL;
	/** 左手が、前床と一緒に動く銃 (印 Pump)。 */
	bool bPump = false;
	FVector Muzzle = FVector::ZeroVector;
	// 銃身の線から照準器の線までの高さ
	double SightHeight = 0.0;
	// 出来上がった形か
	bool bFinished = false;

	// Gun は versus.json の名前。
	static FRiotGunModel Make(UObject* Outer, const FString& Gun);
	// 銃の番号から名前。範囲の外なら空。
	static FString NameOf(int32 Gun);
	// 1つの部品を、当たりのない部品として Parent に付ける。
	static UStaticMeshComponent* Attach(const FPart& Part, USceneComponent* Parent);
};
