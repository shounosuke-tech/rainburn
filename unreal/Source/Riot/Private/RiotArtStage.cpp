#include "RiotArtStage.h"
#include "RiotFigure.h"
#include "RiotTarget.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

namespace
{
// 光と粗さのならしが落ち着くまで待つ更新の数
constexpr int32 SettleFrames = 90;
constexpr int32 GiveUpFrames = 1200;
// 重さをならして測る更新の数。撮るのはその後
constexpr int32 MeasureFrames = 240;
} // namespace

ARiotArtStage::ARiotArtStage()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ARiotArtStage::Show(const FString& InAsset)
{
	const auto AddMesh = [this](UStaticMesh* Mesh, const FTransform& Place) {
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetStaticMesh(Mesh);
		Part->SetupAttachment(RootComponent);
		Part->SetRelativeTransform(Place);
		Part->RegisterComponent();
		return Part;
	};
	TArray<FAssetData> Found;
	IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
	// ゲームとして起動した直後は、まだ一覧が読まれていない。
	Registry.ScanPathsSynchronous({TEXT("/Game/Art/") + InAsset}, true);
	Registry.GetAssetsByPath(*(TEXT("/Game/Art/") + InAsset), Found, false);
	TArray<UStaticMesh*> Meshes;
	const UStaticMesh* Body = nullptr;
	for (const FAssetData& Data : Found)
	{
		if (UStaticMesh* Mesh = Cast<UStaticMesh>(Data.GetAsset()))
		{
			Meshes.Add(Mesh);
			if (Data.AssetName.ToString().EndsWith(TEXT("_Body"))) { Body = Mesh; }
		}
	}
	FString Kind, Name;
	InAsset.Split(TEXT("/"), &Kind, &Name);
	if (Kind == TEXT("Characters"))
	{
		Figure = NewObject<URiotFigure>(this);
		Figure->SetOwnerNoSee(false);
		Figure->SetupAttachment(RootComponent);
		Figure->RegisterComponent();
		Registry.ScanPathsSynchronous({TEXT("/Game/Art/Guns/rifle")}, true);
		// 手元の腕は、ゲームの中で見る。
		Meshes.Reset();
		if (Figure->Wear(Name)) { Figure->Hold(TEXT("rifle")); }
	}
	if (Figure ? !Figure->GetSkeletalMeshAsset() : !Body)
	{
		UE_LOG(LogTemp, Error, TEXT("Riot: 撮る形がない: %s"), *InAsset);
		FPlatformMisc::RequestExitWithStatus(false, 1);
		return;
	}
	FBox Bounds(ForceInit);
	if (Figure) { Bounds = FBox(FVector(-40.0, -40.0, 0.0), FVector(40.0, 40.0, 180.0)); }
	for (UStaticMesh* Mesh : Meshes)
	{
		// 回る部品 (Blade、Head) は、自分の軸を原点に作ってある。付く場所は Body の同じ名前の印。
		const UStaticMeshSocket* Pivot = Mesh == Body ? nullptr : Body->FindSocket(*Mesh->GetName().RightChop(Mesh->GetName().Find(TEXT("_"), ESearchCase::CaseSensitive, ESearchDir::FromEnd) + 1));
		const FTransform Place(Pivot ? Pivot->RelativeLocation : FVector::ZeroVector);
		AddMesh(Mesh, Place);
		Bounds += Mesh->GetBoundingBox().TransformBy(Place);
	}
	const FVector Middle = Bounds.GetCenter();
	const double Reach = Bounds.GetSize().Size();
	// 床と、奥の壁の代わりの大きな台
	UStaticMeshComponent* Floor = AddMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")), FTransform(FRotator::ZeroRotator, FVector(Middle.X, Middle.Y, Bounds.Min.Z - Reach * (Figure ? 0.05 : 0.08)), FVector(Reach * 0.4, Reach * 0.4, Reach * 0.001)));
	Floor->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Flat")));
	Floor->CreateDynamicMaterialInstance(0)->SetVectorParameterValue("Color", FLinearColor(0.05f, 0.05f, 0.06f));

	struct FLamp { FRotator Way; float Power; FLinearColor Color; };
	// 白い主の光と、ゲームの街に合わせた青緑と桃色の縁の光
	const FLamp Lamps[] = {
		{FRotator(-45, 250, 0), 2.2f, FLinearColor(1.0f, 0.95f, 0.88f)}, {FRotator(-25, 60, 0), 1.0f, FLinearColor(0.4f, 0.8f, 1.0f)},
		{FRotator(-15, 160, 0), 0.7f, FLinearColor(1.0f, 0.5f, 0.75f)}, {FRotator(-20, 330, 0), 0.4f, FLinearColor(0.8f, 0.8f, 1.0f)}};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Lamps); ++i)
	{
		UDirectionalLightComponent* Lamp = NewObject<UDirectionalLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetRelativeRotation(Lamps[i].Way);
		Lamp->SetIntensity(Lamps[i].Power);
		Lamp->SetLightColor(Lamps[i].Color);
		Lamp->SetCastShadows(i == 0);
		Lamp->bAtmosphereSunLight = i == 0;
		Lamp->RegisterComponent();
	}
	// 金属は周りが映らないと真っ黒になるので、空を置く。
	USkyAtmosphereComponent* Sky = NewObject<USkyAtmosphereComponent>(this);
	Sky->SetupAttachment(RootComponent);
	Sky->RegisterComponent();
	USkyLightComponent* Ambient = NewObject<USkyLightComponent>(this);
	Ambient->SetupAttachment(RootComponent);
	Ambient->SetMobility(EComponentMobility::Movable);
	Ambient->bRealTimeCapture = true;
	Ambient->SetIntensity(2.0f);
	Ambient->bLowerHemisphereIsBlack = false;
	Ambient->RegisterComponent();
	// 銃は細長いので寄り、箱に近い物は離れる。
	const UStaticMeshSocket* Sight = Figure ? nullptr : Body->FindSocket("Sight");
	const double Far = Reach * (Sight ? 0.95 : Figure ? 1.35 : 1.4);
	const auto Around = [&](const TCHAR* Name, const FVector& Way) { Views.Add({Name, Middle + Way.GetSafeNormal() * Far, Middle}); };
	if (Figure)
	{
		// 構え、後ろ、走り、しゃがみ
		Around(TEXT("1"), FVector(1.0, 0.55, 0.1));
		Around(TEXT("2"), FVector(-0.9, -0.7, 0.25));
		Around(TEXT("3"), FVector(0.45, -1.0, 0.05));
		Views.Last().Speed = FVector2D(700.0, 0.0);
		Around(TEXT("4"), FVector(0.9, 0.75, 0.1));
		Views.Last().Crouch = 1.0;
		Views.Last().Pitch = 12.0;
		// RIOT_SHOW_ACTS=1 なら、リロード、倒れた所、滑り込み、素手の突き
		if (!FPlatformMisc::GetEnvironmentVariable(TEXT("RIOT_SHOW_ACTS")).IsEmpty())
		{
			for (int32 i = 0; i < 4; ++i) { Views[i].Act = i + 1; Views[i].Speed = FVector2D::ZeroVector; Views[i].Pitch = 0.0; Views[i].Crouch = i == 2 ? 1.0 : 0.0; }
		}
	}
	else
	{
		Around(TEXT("1"), FVector(0.0, 1.0, 0.08));
		Around(TEXT("2"), FVector(0.75, 0.75, 0.35));
		Around(TEXT("3"), FVector(-0.8, 0.55, 0.4));
	}
	if (Sight)
	{
		// 銃は、のぞき込んだときの絵。
		const double Height = Sight->RelativeLocation.Z;
		Views.Add({TEXT("4"), FVector(-26.0, 0.0, Height), FVector(100.0, 0.0, Height)});
	}
	else if (!Figure)
	{
		Around(TEXT("4"), FVector(-0.2, 0.1, 1.0));
	}
	Camera = GetWorld()->SpawnActor<ACameraActor>();
	Camera->GetCameraComponent()->SetFieldOfView(60.0f);
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
}

void ARiotArtStage::Watch(const FString& Spots, int32 Crowd)
{
	TArray<FString> Items;
	Spots.ParseIntoArray(Items, TEXT("/"));
	for (const FString& Item : Items)
	{
		TArray<FString> Numbers;
		Item.ParseIntoArray(Numbers, TEXT(","));
		if (Numbers.Num() != 5)
		{
			UE_LOG(LogTemp, Error, TEXT("Riot: 視点は x,y,z,yaw,pitch: %s"), *Item);
			FPlatformMisc::RequestExitWithStatus(false, 1);
			return;
		}
		const auto At = [&Numbers](int32 i) { return FCString::Atod(*Numbers[i]); };
		const FVector From = FVector(At(0), At(1), At(2)) * 100.0;
		Views.Add({FString::FromInt(Views.Num() + 1), From, From + FRotator(At(4), At(3), 0.0).Vector() * 100.0});
	}
	if (Views.IsEmpty()) { return; }
	const FRotator Ahead(0.0, (Views[0].To - Views[0].From).Rotation().Yaw, 0.0);
	for (int32 i = 0; i < Crowd; ++i)
	{
		const FVector At = Views[0].From + Ahead.RotateVector(FVector(260.0 + i * 70.0, (i % 2 ? 1.0 : -1.0) * (70.0 + i * 25.0), 0.0));
		ARiotTarget* Person = GetWorld()->SpawnActor<ARiotTarget>(FVector(At.X, At.Y, 90.0), Ahead + FRotator(0.0, 180.0 + i * 37.0 * (i % 2 ? 1.0 : -1.0), 0.0));
		Person->WalkSpeed = i < 2 ? 0.0 : 200.0 + i * 60.0;
		Person->WalkReach = 120.0;
		Person->SetCharacter(i % 6);
	}
	bMeasuring = true;
	Camera = GetWorld()->SpawnActor<ACameraActor>();
	// 遊ぶときと同じ、縦 70 度
	Camera->GetCameraComponent()->SetFieldOfView(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(35.0)) * 16.0 / 9.0)));
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
}

void ARiotArtStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Camera)
	{
		return;
	}
	const auto FileOf = [this](int32 i) { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("dev/art") / Views[i].Name + TEXT(".png")); };
	const bool bTaken = Current >= 0 && Frames > SettleFrames + (bMeasuring ? MeasureFrames + 1 : 0) && IFileManager::Get().FileExists(*FileOf(Current));
	if (Current < 0 || bTaken)
	{
		Frames = 0;
		if (++Current >= Views.Num())
		{
			Camera = nullptr;
			FPlatformMisc::RequestExit(false);
			return;
		}
		const FView& View = Views[Current];
		IFileManager::Get().Delete(*FileOf(Current));
		Camera->SetActorLocationAndRotation(View.From, (View.To - View.From).Rotation());
	}
	if (APlayerController* Viewer = GetWorld()->GetFirstPlayerController())
	{
		Viewer->SetViewTarget(Camera);
		if (Viewer->MyHUD) { Viewer->MyHUD->bShowHUD = false; }
	}
	if (Figure && Views.IsValidIndex(Current))
	{
		FRiotFigureState Posed;
		Posed.Velocity = Views[Current].Speed;
		Posed.Crouch = Views[Current].Crouch;
		Posed.HeadHeight = 160.0 - 70.0 * Posed.Crouch;
		Posed.Pitch = Views[Current].Pitch;
		const int32 Act = Views[Current].Act;
		Posed.Reload = Posed.Fetch = Act == 1 ? 1.0 : 0.0;
		Posed.Limp = Act == 2 ? 1.0 : 0.0;
		Posed.Slide = Act == 3 ? 1.0 : 0.0;
		Posed.Punch = Act == 4 ? 1.0 : 0.0;
		if (Act > 0) { Figure->Hold(Act == 4 ? FString() : FString(TEXT("smg"))); Figure->Fall(1.0, Act == 2); }
		Figure->Pose(Posed);
	}
#if WITH_EDITOR
	// 材質の組み立てが終わるまでは、格子の模様で映る。
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		Frames = 0;
		return;
	}
#endif
	++Frames;
	if (bMeasuring && Frames > SettleFrames && Frames <= SettleFrames + MeasureFrames)
	{
		FrameTime += DeltaSeconds * 1000.0 / MeasureFrames;
		GpuTime += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()) / MeasureFrames;
		if (Frames == SettleFrames + MeasureFrames)
		{
			UE_LOG(LogTemp, Display, TEXT("RiotView: %s 1枚 %.1f ms (GPU %.1f ms)"), *Views[Current].Name, FrameTime, GpuTime);
			FrameTime = GpuTime = 0.0;
		}
	}
	if (Frames == SettleFrames + (bMeasuring ? MeasureFrames + 1 : 0))
	{
		FScreenshotRequest::RequestScreenshot(FileOf(Current), false, false);
	}
	if (Frames > GiveUpFrames)
	{
		UE_LOG(LogTemp, Error, TEXT("Riot: 撮れない"));
		FPlatformMisc::RequestExitWithStatus(false, 1);
	}
}
