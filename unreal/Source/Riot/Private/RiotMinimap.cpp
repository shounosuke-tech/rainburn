#include "RiotMinimap.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GlobalRenderResources.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotDataSubsystem.h"
#include "RiotMapActor.h"
#include "RiotMovementComponent.h"
#include "RiotPickup.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"
#include "TextureResource.h"

namespace
{
// 映す半径 (m)
constexpr double Reach = 12.0;
// 絵を作り直す、足の高さの段 (m)
constexpr double LevelStep = 0.5;
// 銃の高さがこれ以上違えば、違う階として暗く出す (m)
constexpr double GunLevelGap = 1.5;
constexpr int32 MaxHurts = 4;
constexpr int32 Sides = 48;

// GDD のパレット
const FColor FloorColor(0x2b, 0x24, 0x40);
const FColor LowerColor(0x16, 0x14, 0x1c);
const FColor LowColor(0x54, 0x4a, 0x78);
const FColor WallColor(0xb0, 0xac, 0xbc);
const FLinearColor Back(0.002f, 0.002f, 0.005f, 0.75f);
const FLinearColor Frame(FColor(0x54, 0x4a, 0x78));
const FLinearColor Yellow(FColor(0xf2, 0xc1, 0x4e));
const FLinearColor Red(FColor(0xe8, 0x43, 0x3f));
const FLinearColor GunColor(FColor(0x4f, 0xb8, 0xa8));
const FLinearColor GunFarColor(FColor(0x2b, 0x5a, 0x58));

void Line(UCanvas& Canvas, const FVector2D& From, const FVector2D& To, const FLinearColor& Color, double Thickness)
{
	FCanvasLineItem Item(From, To);
	Item.SetColor(Color);
	Item.LineThickness = static_cast<float>(Thickness);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas.DrawItem(Item);
}
} // namespace

UTexture2D* URiotMinimap::GetPicture(int32 Wanted)
{
	if (const TObjectPtr<UTexture2D>* Found = Pictures.Find(Wanted))
	{
		return *Found;
	}
	const riot::MapLayout& Layout = Place->GetLayout();
	// 外側に透明な1ますを足し、絵の外が端の色で伸びないようにする。
	const int32 Width = Layout.width + 2, Height = Layout.depth + 2;
	UTexture2D* Picture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	Picture->AddressX = Picture->AddressY = TA_Clamp;
	FColor* Pixels = static_cast<FColor*>(Picture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			FColor Color(LowerColor.R, LowerColor.G, LowerColor.B, 0);
			switch (Layout.kind(X - 1, Y - 1, Wanted * LevelStep))
			{
			case riot::MapLayout::Cell::Wall: Color = WallColor; break;
			case riot::MapLayout::Cell::Low: Color = LowColor; break;
			case riot::MapLayout::Cell::Floor: Color = FloorColor; break;
			case riot::MapLayout::Cell::Lower: Color = LowerColor; break;
			case riot::MapLayout::Cell::Empty: break;
			}
			Pixels[Y * Width + X] = Color;
		}
	}
	Picture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Picture->UpdateResource();
	Pictures.Add(Wanted, Picture);
	return Picture;
}

void URiotMinimap::Draw(UCanvas& Canvas, const ARiotCharacter& Me, const FVector2D& Center, double Radius, double DeltaTime)
{
	if (!Place.IsValid())
	{
		for (const ARiotMapActor* Item : TActorRange<ARiotMapActor>(Me.GetWorld())) { Place = Item; }
	}
	if (!Place.IsValid() || Place->GetLayout().width == 0)
	{
		return;
	}
	if (PlaceName != Place->GetMapName())
	{
		PlaceName = Place->GetMapName();
		Pictures.Reset();
	}
	const riot::VersusSettings& Settings = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus;
	const URiotWeaponComponent& Weapon = *Me.GetWeapon();
	const FVector Feet = Me.GetRiotMovement()->GetFeet();
	const double Yaw = FMath::DegreesToRadians(Me.GetViewRotation().Yaw);
	if (Watched != &Me)
	{
		Watched = &Me;
		SeenShots = Weapon.LocalShots;
		SeenHurts = Weapon.HurtCount;
		Hurts.Reset();
	}
	Shot.Left -= DeltaTime;
	for (FMark& Mark : Hurts) { Mark.Left -= DeltaTime; }
	Hurts.RemoveAll([](const FMark& Mark) { return Mark.Left <= 0.0; });
	if (SeenShots != Weapon.LocalShots)
	{
		SeenShots = Weapon.LocalShots;
		Shot = {Yaw, Settings.minimap_shot_time};
	}
	if (SeenHurts != Weapon.HurtCount)
	{
		SeenHurts = Weapon.HurtCount;
		if (Hurts.Num() == MaxHurts) { Hurts.RemoveAt(0); }
		const FVector Way = Weapon.HurtFrom - Feet;
		Hurts.Add({FMath::Atan2(Way.Y, Way.X), Settings.minimap_hurt_time});
	}
	if (Me.GetRiotMovement()->IsMovingOnGround()) { Level = FMath::RoundToInt32(Feet.Z / RiotUnits::CmPerMeter / LevelStep); }

	const riot::MapLayout& Layout = Place->GetLayout();
	// 画面の向き (上から右回り) の点。world は、その点の世界の位置 (m)。
	const auto Out = [&](double Angle, double Away) { return Center + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * Away; };
	const auto TexCoord = [&](double Angle, double Meters) {
		const double X = Feet.X / 100.0 + FMath::Cos(Yaw + Angle) * Meters, Y = Feet.Y / 100.0 + FMath::Sin(Yaw + Angle) * Meters;
		return FVector2D(((X - Layout.origin.x) / Layout.cell + 1.0) / (Layout.width + 2), ((Y - Layout.origin.y) / Layout.cell + 1.0) / (Layout.depth + 2));
	};
	const double Step = UE_DOUBLE_TWO_PI / Sides;
	TArray<FCanvasUVTri> Fan;
	for (int32 i = 0; i < Sides; ++i)
	{
		FCanvasUVTri Tri;
		Tri.V0_Pos = Center;
		Tri.V1_Pos = Out(i * Step, Radius);
		Tri.V2_Pos = Out((i + 1) * Step, Radius);
		Tri.V0_UV = TexCoord(0.0, 0.0);
		Tri.V1_UV = TexCoord(i * Step, Reach);
		Tri.V2_UV = TexCoord((i + 1) * Step, Reach);
		Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = FLinearColor::White;
		Fan.Add(Tri);
	}
	FCanvasTriangleItem Shade(Fan, GWhiteTexture);
	for (FCanvasUVTri& Tri : Shade.TriangleList) { Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = Back; }
	Shade.BlendMode = SE_BLEND_Translucent;
	Canvas.DrawItem(Shade);
	if (const UTexture2D* Picture = GetPicture(Level); Picture->GetResource())
	{
		FCanvasTriangleItem Ground(Fan, Picture->GetResource());
		Ground.BlendMode = SE_BLEND_Translucent;
		Canvas.DrawItem(Ground);
	}

	const double PerMeter = Radius / Reach, Thick = Radius / 60.0;
	for (const ARiotPickup* Item : TActorRange<ARiotPickup>(Me.GetWorld()))
	{
		const FVector Way = Item->GetActorLocation() - Feet;
		const double Meters = Way.Size2D() / RiotUnits::CmPerMeter;
		if (!Item->IsGun() || !Item->IsAvailable() || Meters > Reach - 0.6) { continue; }
		const FVector2D At = Out(FMath::Atan2(Way.Y, Way.X) - Yaw, Meters * PerMeter);
		const FLinearColor& Color = FMath::Abs(Way.Z) < GunLevelGap * RiotUnits::CmPerMeter ? GunColor : GunFarColor;
		Line(Canvas, At - FVector2D(Thick * 3.0, 0.0), At + FVector2D(Thick * 3.0, 0.0), Color, Thick * 2.0);
		Line(Canvas, At - FVector2D(0.0, Thick * 3.0), At + FVector2D(0.0, Thick * 3.0), Color, Thick * 2.0);
	}
	if (Shot.Left > 0.0)
	{
		Line(Canvas, Out(Shot.Yaw - Yaw, Radius * 0.1), Out(Shot.Yaw - Yaw, Radius * 0.1 + Settings.minimap_shot_length * PerMeter), Yellow, Thick * 1.5);
	}
	for (const FMark& Mark : Hurts)
	{
		Line(Canvas, Out(Mark.Yaw - Yaw, Radius * 0.6), Out(Mark.Yaw - Yaw, Radius * 0.9), Red, Thick * 3.0);
	}
	// 探知の技の間は、生きている相手を赤い点で映す。地図の外にいる相手は、縁にその向きを出す。
	const double Reveal = Weapon.GetCombat().abilities.reveal_radius();
	for (const URiotBodyComponent* Body : Me.GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		if (Reveal == 0.0 || Body == Me.GetBody() || !Body->IsAlive()) { continue; }
		const FVector Way = Body->GetOwner()->GetActorLocation() - Me.GetActorLocation();
		if (Reveal > 0.0 && Way.Size() > Reveal * RiotUnits::CmPerMeter) { continue; }
		const double Away = FMath::Min(Way.Size2D() / RiotUnits::CmPerMeter * PerMeter, Radius * 0.94);
		const FVector2D At = Out(FMath::Atan2(Way.Y, Way.X) - Yaw, Away);
		FCanvasNGonItem Edge(At, FVector2D(Thick * 4.0), 12, FLinearColor::Black);
		Canvas.DrawItem(Edge);
		FCanvasNGonItem Dot(At, FVector2D(Thick * 3.0), 12, Red);
		Canvas.DrawItem(Dot);
	}
	// 自分の印と縁
	const double Size = Radius / 14.0;
	FCanvasTriangleItem Arrow(Center + FVector2D(0.0, -Size * 1.4), Center + FVector2D(Size, Size), Center + FVector2D(-Size, Size), GWhiteTexture);
	Arrow.SetColor(Yellow);
	Canvas.DrawItem(Arrow);
	for (int32 i = 0; i < Sides; ++i) { Line(Canvas, Out(i * Step, Radius), Out((i + 1) * Step, Radius), Frame, Thick * 1.5); }
}
