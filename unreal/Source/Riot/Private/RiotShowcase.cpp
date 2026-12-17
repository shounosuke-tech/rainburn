#include "RiotShowcase.h"
#include "Camera/CameraActor.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "RiotCharacter.h"
#include "RiotCore/MapData.h"
#include "RiotDataSubsystem.h"
#include "RiotFigure.h"
#include "RiotMapActor.h"
#include "RiotMenus.h"
#include "RiotUnits.h"

namespace
{
// 映す所 (cm): カメラの高さ、人を立たせる前と左の距離
constexpr double EyeHeight = 135.0;
constexpr double Ahead = 330.0;
constexpr double Aside = -135.0;
constexpr double Horizon = 3000.0;
constexpr float FieldOfView = 70.0f;
} // namespace

ARiotShowcase::ARiotShowcase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Figure = CreateDefaultSubobject<URiotFigure>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
	Figure->SetOwnerNoSee(false);
	// 夜の街でも体の形と色が分かるよう、白い主の光と、青緑と桃色の縁の光を当てる。
	struct FLamp { const TCHAR* Name; FVector At; float Power; FLinearColor Color; };
	const FLamp Lamps[] = {{TEXT("Key"), FVector(260, 170, 260), 70.0f, FLinearColor(1.0f, 0.94f, 0.86f)}, {TEXT("RimA"), FVector(-200, 190, 230), 130.0f, FLinearColor(0.2f, 0.85f, 1.0f)},
		{TEXT("RimB"), FVector(-180, -200, 200), 110.0f, FLinearColor(1.0f, 0.25f, 0.6f)}};
	for (const FLamp& Lamp : Lamps)
	{
		USpotLightComponent* Light = CreateDefaultSubobject<USpotLightComponent>(Lamp.Name);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocationAndRotation(Lamp.At, (FVector(0, 0, 100) - Lamp.At).Rotation());
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Lamp.Power);
		Light->SetLightColor(Lamp.Color);
		Light->SetOuterConeAngle(32.0f);
		Light->SetAttenuationRadius(700.0f);
		Light->SetCastShadows(Lamp.Name == FString(TEXT("Key")));
	}
}

void ARiotShowcase::Place(const ARiotMapActor& Map)
{
	riot::MapData Data;
	if (!ARiotMapActor::LoadMap(Map.GetMapName(), Data)) { return; }
	const FCollisionShape Person = FCollisionShape::MakeCapsule(45.0f, 90.0f);
	double Best = -1.0;
	for (const riot::MapSpawn& Spawn : Data.spawns)
	{
		for (int32 Turn = 0; Turn < 16; ++Turn)
		{
			const FRotator Way(0.0, Turn * 22.5, 0.0);
			const FVector From = RiotUnits::ToUnreal(Spawn.pos) + FVector(0.0, 0.0, EyeHeight);
			const FVector Stand = From + Way.RotateVector(FVector(Ahead, Aside, 0.0));
			FHitResult Hit;
			if (GetWorld()->OverlapBlockingTestByChannel(FVector(Stand.X, Stand.Y, From.Z - EyeHeight + 95.0), FQuat::Identity, ECC_Pawn, Person) || GetWorld()->LineTraceSingleByChannel(Hit, From, Stand, ECC_Visibility)
				|| !GetWorld()->LineTraceSingleByChannel(Hit, Stand, Stand - FVector(0.0, 0.0, EyeHeight + 10.0), ECC_Pawn))
			{
				continue;
			}
			// 正面と、人のいない右側の見通しの合計。遠すぎるのは同じに数える。
			const FVector Floor = Hit.ImpactPoint;
			double Score = 0.0;
			for (const double Yaw : {-25.0, -10.0, 5.0, 20.0, 32.0})
			{
				const FVector End = From + (Way + FRotator(3.0, Yaw, 0.0)).Vector() * Horizon;
				Score += GetWorld()->LineTraceSingleByChannel(Hit, From, End, ECC_Visibility) ? Hit.Distance : Horizon * 0.5;
			}
			if (Score > Best)
			{
				Best = Score;
				Eye = From;
				Facing = Way + FRotator(1.0, 0.0, 0.0);
				SetActorLocationAndRotation(Floor, Way + FRotator(0.0, 180.0, 0.0));
			}
		}
	}
}

void ARiotShowcase::SetCharacter(int32 Index)
{
	if (Character == Index) { return; }
	Character = Index;
	const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
	const std::string& Name = Data.versus.characters[static_cast<size_t>(Index)];
	Figure->Wear(UTF8_TO_TCHAR(Name.c_str()));
	Figure->SetBodyScale(Data.characters.at(Name).body_scale);
	Figure->Hold(TEXT("rifle"));
}

void ARiotShowcase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// 正面を中心に、ゆっくり左右へ向きを変えて見せる。
	FRiotFigureState Pose;
	Pose.Scale = 1.0;
	if (Character >= 0)
	{
		const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
		Pose.HeadHeight = 160.0 * Data.characters.at(Data.versus.characters[static_cast<size_t>(Character)]).body_scale;
	}
	Figure->Pose(Pose);
	SetActorRotation(FRotator(0.0, Facing.Yaw + 165.0 + 28.0 * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 0.45), 0.0));
}

void ARiotShowcase::GetView(FMinimalViewInfo& View) const
{
	const double Time = GetWorld()->GetRealTimeSeconds();
	View.Location = Eye + FVector(0.0, 0.0, 1.5 * FMath::Sin(Time * 0.6));
	View.Rotation = Facing + FRotator(0.25 * FMath::Sin(Time * 0.37), 0.5 * FMath::Sin(Time * 0.23), 0.0);
	View.FOV = FieldOfView;
	View.AspectRatio = 16.0f / 9.0f;
	View.bConstrainAspectRatio = false;
}

void ARiotCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	const bool bWanted = PCOwner && PCOwner->IsLocalController() && !Cast<ARiotCharacter>(PCOwner->GetPawn()) && !Cast<ACameraActor>(OutVT.Target) && !Cast<ARiotCharacter>(OutVT.Target);
	const ARiotMapActor* Map = nullptr;
	if (bWanted)
	{
		for (const ARiotMapActor* Item : TActorRange<ARiotMapActor>(GetWorld()))
		{
			if (!Item->GetMapName().IsNone()) { Map = Item; }
		}
	}
	if (!Map)
	{
		if (Showcase) { Showcase->Destroy(); }
		Showcase = nullptr;
		Shown = nullptr;
		Super::UpdateViewTarget(OutVT, DeltaTime);
		return;
	}
	if (!Showcase) { Showcase = GetWorld()->SpawnActor<ARiotShowcase>(); }
	if (Shown != Map)
	{
		Shown = Map;
		Showcase->Place(*Map);
	}
	if (const ULocalPlayer* Player = PCOwner->GetLocalPlayer()) { Showcase->SetCharacter(Player->GetSubsystem<URiotMenus>()->GetShownCharacter()); }
	Showcase->GetView(OutVT.POV);
}
