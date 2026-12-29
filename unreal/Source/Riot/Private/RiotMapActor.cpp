#include "RiotMapActor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "RiotDressing.h"
#include "RiotUnits.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogRiotMap, Log, All);

namespace
{
// ミニマップのます目 (m)
constexpr double LayoutCell = 0.25;
} // namespace

ARiotMapActor::ARiotMapActor()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	// 仮の材質 (tools/make_greybox_material.py)。1 m ごとの線で、速さと大きさが分かる。
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Grid(TEXT("/Game/Greybox/M_Greybox"));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	const auto AddShapes = [this](const TCHAR* Name, UStaticMesh* Mesh) {
		UInstancedStaticMeshComponent* Part = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetMobility(EComponentMobility::Static);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, Grid.Object);
		Part->SetCollisionProfileName(TEXT("BlockAll"));
		return Part;
	};
	Boxes = AddShapes(TEXT("Boxes"), Cube.Object);
	Cylinders = AddShapes(TEXT("Cylinders"), Cylinder.Object);
	Decorations = AddShapes(TEXT("Decorations"), Cube.Object);
	Decorations->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blockers = AddShapes(TEXT("Blockers"), Cube.Object);
	Blockers->SetVisibility(false);
	Blockers->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blockers->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	// 灰色の箱のための光。作り込んだマップでは、明るさと向きを ARiotDressing が決める。
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-50.0, 35.0, 0.0));
	Sun->SetIntensity(3.0f);
	Sun->bAtmosphereSunLight = true;
	Sun->SetForwardShadingPriority(1);
	USkyAtmosphereComponent* Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Ambient = CreateDefaultSubobject<USkyLightComponent>(TEXT("Ambient"));
	Ambient->SetupAttachment(RootComponent);
	Ambient->SetMobility(EComponentMobility::Movable);
	Ambient->bRealTimeCapture = true;
	Ambient->SetIntensity(4.0f);
	Ambient->bLowerHemisphereIsBlack = false;
	// 影を落とさない補助の光。高い壁に囲まれた路地でも形が見えるようにする。向きごとに明るさを変え、角を見分けやすくする。
	const TTuple<const TCHAR*, FRotator, float> Lamps[] = {
		{TEXT("FillA"), FRotator(-30.0, 215.0, 0.0), 0.9f},
		{TEXT("FillB"), FRotator(-30.0, 125.0, 0.0), 0.6f},
		{TEXT("FillC"), FRotator(-30.0, 35.0, 0.0), 0.35f},
	};
	for (const auto& [Name, Direction, Intensity] : Lamps)
	{
		UDirectionalLightComponent* Fill = CreateDefaultSubobject<UDirectionalLightComponent>(Name);
		Fill->SetupAttachment(RootComponent);
		Fill->SetMobility(EComponentMobility::Movable);
		Fill->SetRelativeRotation(Direction);
		Fill->SetIntensity(Intensity);
		Fill->SetCastShadows(false);
		Fill->bAtmosphereSunLight = false;
		Fills.Add(Fill);
	}
}

bool ARiotMapActor::LoadMap(FName Name, riot::MapData& OutMap)
{
	TArray<uint8> Bytes;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/maps") / Name.ToString() + TEXT(".json");
	std::string Error = "ファイルがない";
	if (FFileHelper::LoadFileToArray(Bytes, *Path) && riot::load_map({reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())}, OutMap, Error))
	{
		return true;
	}
	UE_LOG(LogRiotMap, Error, TEXT("%s を読めない: %s"), *Path, UTF8_TO_TCHAR(Error.c_str()));
	return false;
}

void ARiotMapActor::SetMap(FName Name)
{
	MapName = Name;
	OnRep_MapName();
}

void ARiotMapActor::OnRep_MapName()
{
	riot::MapData Map;
	if (!LoadMap(MapName, Map))
	{
		return;
	}
	Layout = riot::MapLayout(Map, LayoutCell, false);
	TMap<UInstancedStaticMeshComponent*, TArray<FTransform>> Parts;
	BoxShapes.Reset();
	CylinderShapes.Reset();
	for (const riot::MapShape& Shape : Map.shapes)
	{
		UInstancedStaticMeshComponent* Part = Boxes;
		switch (Shape.kind)
		{
		case riot::MapShape::Kind::Blocker: Part = Blockers; break;
		case riot::MapShape::Kind::Cylinder: Part = Cylinders; break;
		case riot::MapShape::Kind::Box: Part = Shape.solid ? Boxes : Decorations; break;
		}
		const int32 Index = static_cast<int32>(&Shape - Map.shapes.data());
		if (Part == Boxes) { BoxShapes.Add(Index); }
		if (Part == Cylinders) { CylinderShapes.Add(Index); }
		// 元の形は、どの向きにも 100 cm。大きさ (m) がそのまま倍率になる。
		const FMatrix Axes(RiotUnits::DirectionToUnreal(Shape.axes[0]), RiotUnits::DirectionToUnreal(Shape.axes[1]), RiotUnits::DirectionToUnreal(Shape.axes[2]), FVector::ZeroVector);
		Parts.FindOrAdd(Part).Add(FTransform(Axes.ToQuat(), RiotUnits::ToUnreal(Shape.pos), RiotUnits::DirectionToUnreal(Shape.size)));
	}
	for (UInstancedStaticMeshComponent* Part : {Boxes.Get(), Cylinders.Get(), Blockers.Get(), Decorations.Get()})
	{
		Part->ClearInstances();
		if (const TArray<FTransform>* Transforms = Parts.Find(Part))
		{
			Part->AddInstances(*Transforms, false, true);
		}
	}
	if (Dressing) { Dressing->Destroy(); }
	Dressing = IsRunningDedicatedServer() ? nullptr : GetWorld()->SpawnActor<ARiotDressing>();
	if (Dressing && Dressing->Dress(MapName, Map))
	{
		// 影も二重に落とさないよう、描く物から外す。
		for (UInstancedStaticMeshComponent* Part : {Boxes.Get(), Cylinders.Get(), Decorations.Get()}) { Part->SetVisibility(false); }
		const ARiotDressing::FSky& Sky = Dressing->Sky;
		Sun->SetWorldRotation(Sky.Moon);
		Sun->SetIntensity(Sky.MoonPower);
		Sun->SetLightColor(Sky.MoonColor);
		Ambient->SetIntensity(Sky.Ambient);
		Ambient->SetLightColor(Sky.AmbientColor);
		for (UDirectionalLightComponent* Fill : Fills)
		{
			Fill->SetIntensity(Fill->Intensity * Sky.Fill);
			Fill->SetLightColor(Sky.AmbientColor);
		}
	}
	UE_LOG(LogRiotMap, Log, TEXT("マップ %s: 形 %d 個"), *MapName.ToString(), static_cast<int32>(Map.shapes.size()));
}

FName ARiotMapActor::StepAt(const FVector& Feet) const
{
	if (!Dressing) { return NAME_None; }
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RiotStep), false);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0.0, 0.0, 30.0), Feet - FVector(0.0, 0.0, 60.0), ECC_Visibility, Params)) { return NAME_None; }
	const TArray<int32>* Shapes = Hit.GetComponent() == Boxes ? &BoxShapes : Hit.GetComponent() == Cylinders ? &CylinderShapes : nullptr;
	return Shapes && Shapes->IsValidIndex(Hit.Item) && Dressing->Steps.IsValidIndex((*Shapes)[Hit.Item]) ? Dressing->Steps[(*Shapes)[Hit.Item]] : NAME_None;
}

void ARiotMapActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Dressing) { Dressing->Destroy(); }
	Super::EndPlay(Reason);
}

void ARiotMapActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARiotMapActor, MapName);
}
