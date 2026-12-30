#include "RiotHUD.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "RiotBodyComponent.h"
#include "RiotCharacter.h"
#include "RiotCloud.h"
#include "RiotGunModel.h"
#include "RiotMatch.h"
#include "RiotMinimap.h"
#include "RiotMovementComponent.h"
#include "RiotPickup.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Engine.h"
#include "RiotDataSubsystem.h"
#include "RiotWorld.h"
#include "EngineUtils.h"
#include "RiotUnits.h"
#include "RiotUser.h"
#include "RiotWeaponComponent.h"

namespace
{
// docs/GDD.md のパレット
const FLinearColor Cream(FColor(0xf4, 0xf0, 0xe0));
const FLinearColor Yellow(FColor(0xf2, 0xc1, 0x4e));
const FLinearColor Red(FColor(0xe8, 0x43, 0x3f));
const FLinearColor Teal(FColor(0x4f, 0xb8, 0xa8));
const FLinearColor Dim(FColor(0x54, 0x4a, 0x78));
const FLinearColor Dark(0.003f, 0.003f, 0.006f, 0.75f);

// 弾倉の弾を1発ずつ描く上限。これより多い銃は数字で示す
constexpr int32 MaxRoundIcons = 10;
constexpr double HeatWarning = 0.7;
constexpr double HurtTime = 1.0;

constexpr double NoticeTime = 2.5;
// 煙の中の色。少しだけ透かし、すぐ近くの人は影で分かる
constexpr float SmokeCover = 0.93f;
const FLinearColor SmokeColor(0.11f, 0.12f, 0.14f);

using RiotText::Word;
} // namespace

void ARiotHUD::Box(double X, double Y, double W, double H, const FLinearColor& Color)
{
	FCanvasTileItem Item(FVector2D(X, Y) * Scale, FVector2D(W, H) * Scale, Color);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ARiotHUD::Words(const FText& Text, double X, double Y, int32 Size, const FLinearColor& Color, double Align)
{
	FCanvasTextItem Item(FVector2D(X, Y) * Scale, Text, URiotUser::Get().GetFont(FMath::Max(FMath::RoundToInt32(Size * Scale), 6)), Color);
	Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f), FVector2D(1.5, 1.5) * Scale);
	if (Align > 0.0)
	{
		// 一度大きさを測る。
		Item.Position.X = -10000.0;
		Canvas->DrawItem(Item);
		Item.Position = FVector2D(X * Scale - Item.DrawnSize.X * Align, Y * Scale);
	}
	Canvas->DrawItem(Item);
}

void ARiotHUD::DrawHUD()
{
	Super::DrawHUD();
	const ARiotCharacter* Character = Cast<ARiotCharacter>(GetOwningPawn());
	if (!Character)
	{
		return;
	}
	// 高さ 1080 の画面として配置を決める。
	Scale = Canvas->ClipY / 1080.0;
	Width = Canvas->ClipX / Scale;
	const URiotWeaponComponent& Weapon = *Character->GetWeapon();
	const ARiotGameState* Match = GetWorld()->GetGameState<ARiotGameState>();
	if (Match && Match->bEnded)
	{
		return;
	}
	DrawSmoke();
	DrawXray(*Character);
	if (Character->GetBody()->IsAlive())
	{
		DrawSights(Weapon);
		DrawGun(Weapon);
		DrawThrowables(Weapon);
		DrawAbilities(Weapon);
	}
	DrawHealth(*Character);
	if (!Minimap) { Minimap = NewObject<URiotMinimap>(this); }
	Minimap->Draw(*Canvas, *Character, FVector2D(170.0, 170.0) * Scale, 140.0 * Scale, RenderDelta);
	if (Match) { DrawMatch(*Match, *Character); }
#if !UE_BUILD_SHIPPING
	if (Match && Match->bRange) { Words(INVTEXT("[M] キャラクターを替える　[K] 技をすぐ使えるようにする (開発用)"), 40, 355, 14, Cream); }
	Words(FText::FromString(FString::Printf(TEXT("%.1f m/s"), Character->GetVelocity().Size2D() / RiotUnits::CmPerMeter)), 40, 930, 18, Cream);
	if (Match && Match->bRange) { Words(INVTEXT("[N] 銃を替える (開発用)"), 40, 330, 14, Cream); }
#endif
}

void ARiotHUD::DrawSights(const URiotWeaponComponent& Weapon)
{
	const riot::Combat& Combat = Weapon.GetCombat();
	const riot::WeaponState& State = Combat.loadout.held();
	const riot::WeaponSettings& Gun = State.get_settings();
	const double X = Width * 0.5, Y = 540.0;
	const bool bGun = !Combat.loadout.is_holstered();
	const double Aim = Combat.aim_amount();
	if (bGun && Gun.scope && Aim > 0.9)
	{
		// スコープ: 丸い窓の外を暗くし、十字の線を描く。
		constexpr double Radius = 480.0, Row = 4.0;
		for (double Line = 0.0; Line < 1080.0; Line += Row)
		{
			const double Away = Line + Row * 0.5 - Y;
			const double Half = FMath::Abs(Away) < Radius ? FMath::Sqrt(Radius * Radius - Away * Away) : 0.0;
			Box(0, Line, X - Half, Row, FLinearColor::Black);
			Box(X + Half, Line, Width - X - Half, Row, FLinearColor::Black);
		}
		Box(X - Radius, Y - 1, Radius * 2, 2, FLinearColor::Black);
		Box(X - 1, Y - Radius, 2, Radius * 2, FLinearColor::Black);
		Box(X - 2, Y - 2, 4, 4, Red);
	}
	else
	{
		// のぞき込むと、手元の照準器に任せて点だけにする。
		Box(X - 3, Y - 3, 6, 6, Dark);
		Box(X - 2, Y - 2, 4, 4, Cream);
		if (bGun && Aim < 0.5)
		{
			// 4本の線の開きは、弾の散る範囲。
			const double Spread = riot::ballistics::spread_at(Gun, Aim);
			const double Open = 540.0 * FMath::Tan(FMath::DegreesToRadians(Spread)) / FMath::Tan(FMath::DegreesToRadians(35.0)) * FMath::Lerp(1.0, Gun.ads_zoom, Aim) + 6.0;
			constexpr double Long = 12.0;
			for (const FVector2D& Way : {FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1)})
			{
				const FVector2D Middle = FVector2D(X, Y) + Way * (Open + Long * 0.5);
				const FVector2D Size = Way.X != 0.0 ? FVector2D(Long, 2) : FVector2D(2, Long);
				Box(Middle.X - Size.X * 0.5 - 1, Middle.Y - Size.Y * 0.5 - 1, Size.X + 2, Size.Y + 2, Dark);
				Box(Middle.X - Size.X * 0.5, Middle.Y - Size.Y * 0.5, Size.X, Size.Y, Cream);
			}
		}
	}
	if (Weapon.MarkLeft > 0.0)
	{
		// 弱点は黄色で大きく、倒したときは赤。
		using EMark = URiotWeaponComponent::EMark;
		const FLinearColor Color = Weapon.Mark == EMark::Down ? Red : Weapon.Mark == EMark::Weak ? Yellow : Cream;
		const double Long = Weapon.Mark == EMark::Hit ? 12.0 : 20.0;
		for (const FVector2D& Way : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
		{
			FCanvasLineItem Line((FVector2D(X, Y) + Way * 12.0) * Scale, (FVector2D(X, Y) + Way * (12.0 + Long)) * Scale);
			Line.SetColor(Color);
			Line.LineThickness = static_cast<float>(4.0 * Scale);
			Canvas->DrawItem(Line);
		}
	}
	if (bGun && State.charge > 0.0)
	{
		// 溜まり具合。いっぱいになると撃つ。
		Box(X - 62, Y + 70, 124, 12, Dark);
		Box(X - 60, Y + 72, 120 * State.charge_share(), 8, Teal);
	}
	if (bGun && State.is_reloading())
	{
		Box(X - 62, Y + 70, 124, 12, Dark);
		Box(X - 60, Y + 72, 120 * State.reload_progress(), 8, Cream);
	}
}

void ARiotHUD::DrawGun(const URiotWeaponComponent& Weapon)
{
	const riot::Loadout& Loadout = Weapon.GetCombat().loadout;
	const riot::WeaponState& State = Loadout.held();
	const riot::WeaponSettings& Gun = State.get_settings();
	const double Right = Width - 40.0;
	for (int32 Slot = 0; Slot < riot::Loadout::SlotCount; ++Slot)
	{
		const bool bEmpty = !Loadout.slots[static_cast<size_t>(Slot)];
		Words(FText::AsNumber(Slot + 1), Right - 40.0 * (1 - Slot), 880, 20, bEmpty ? Dim : Loadout.current == Slot ? Yellow : Cream, true);
	}
	Words(Word(!Loadout.is_holstered() ? Gun.name_key : Weapon.GetCombat().abilities.blade() ? Weapon.GetCombat().abilities.settings(riot::AbilitySlot::Ult).name_key : "WEAPON_FISTS"), Right - 90.0, 880, 20, Cream, true);
	if (Loadout.is_holstered())
	{
		return;
	}
	if (Gun.uses_heat())
	{
		const bool bBlink = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.3) < 0.15;
		const FLinearColor Color = State.overheated ? (bBlink ? Red : Dim) : State.heat >= HeatWarning ? Yellow : Teal;
		Box(Right - 264, 950, 264, 40, Dark);
		Box(Right - 260, 954, 256 * State.heat, 32, Color);
		return;
	}
	// 「弾倉 / 予備」の順に並べる。
	Words(FText::AsNumber(State.reserve), Right, 950, 26, State.reserve == 0 ? Red : Cream, true);
	Words(INVTEXT("/"), Right - 80.0, 950, 26, Dim, true);
	if (Gun.magazine_size <= MaxRoundIcons)
	{
		for (int32 i = 0; i < Gun.magazine_size; ++i)
		{
			const double X = Right - 115.0 - (Gun.magazine_size - i) * 20.0;
			Box(X - 2, 948, 16, 44, Dark);
			const bool bLoaded = i < State.ammo;
			Box(X, bLoaded ? 950 : 982, 12, bLoaded ? 40 : 8, bLoaded ? Yellow : State.ammo == 0 ? Red : Dim);
		}
	}
	else
	{
		Words(FText::AsNumber(State.ammo), Right - 110.0, 934, 40, State.ammo == 0 ? Red : Yellow, true);
	}
}

void ARiotHUD::DrawSmoke()
{
	FVector Eye;
	FRotator Way;
	GetOwningPlayerController()->GetPlayerViewPoint(Eye, Way);
	double Amount = 0.0;
	for (const ARiotCloud* Cloud : GetWorld()->GetSubsystem<URiotWorld>()->Clouds) { Amount = FMath::Max(Amount, Cloud->GetSmokeAt(Eye)); }
	if (Amount > 0.0) { Box(0, 0, Width, 1080, SmokeColor.CopyWithNewOpacity(static_cast<float>(Amount) * SmokeCover)); }
}

void ARiotHUD::DrawThrowables(const URiotWeaponComponent& Weapon)
{
	const riot::Combat& Combat = Weapon.GetCombat();
	const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
	// 最後に拾った物から投げるので、下から新しい順に積む。
	for (int32 i = 0; i < Combat.pouch_count(); ++i)
	{
		const riot::ProjectileSettings& Item = Data.projectiles.at(Data.throwing.throwables[static_cast<size_t>(Combat.pouch_at(Combat.pouch_count() - 1 - i))]);
		const FText Name = Word(Item.name_key);
		const double Y = 836.0 - i * 30.0;
		Words(i == 0 ? FText::Format(INVTEXT("[{0}] {1}"), URiotUser::Get().KeyText("throw"), Name) : Name, Width - 66.0, Y, i == 0 ? 20 : 16, i == 0 ? Cream : FLinearColor(0.45f, 0.43f, 0.5f), 1.0);
		Box(Width - 54.0, Y + 6.0, 14.0, 14.0, FLinearColor(FColor::FromHex(UTF8_TO_TCHAR(Item.color.c_str()))));
	}
}

void ARiotHUD::DrawXray(const ARiotCharacter& Character)
{
	const riot::AbilityState& State = Character.GetWeapon()->GetCombat().abilities;
	if (!State.xray() || !Character.GetBody()->IsAlive()) { return; }
	const double Reach = State.reveal_radius();
	const APlayerController* Player = GetOwningPlayerController();
	for (const URiotBodyComponent* Body : GetWorld()->GetSubsystem<URiotWorld>()->Bodies)
	{
		const FVector At = Body->GetOwner()->GetActorLocation();
		const double Away = FVector::Dist(At, Character.GetActorLocation()) / RiotUnits::CmPerMeter;
		if (Body == Character.GetBody() || !Body->IsAlive() || (Reach > 0.0 && Away > Reach)) { continue; }
		const riot::Pose Pose = Body->CurrentPose();
		const FVector Feet = RiotUnits::ToUnreal(Pose.position);
		FVector2D Low, High;
		if (!Player->ProjectWorldLocationToScreen(Feet, Low) || !Player->ProjectWorldLocationToScreen(Feet + FVector(0.0, 0.0, (riot::head_height(Pose.height, Body->Shape) + Body->Shape.head_radius) * RiotUnits::CmPerMeter), High)) { continue; }
		const double Tall = (Low.Y - High.Y) / Scale, Wide = Tall * 0.42, X = High.X / Scale - Wide * 0.5, Y = High.Y / Scale;
		if (Tall <= 2.0) { continue; }
		// 四隅だけの枠。中の体を隠さない。
		constexpr double Thick = 2.5;
		const double Arm = Wide * 0.3;
		for (const double Top : {Y, Y + Tall - Thick}) { Box(X, Top, Arm, Thick, Red); Box(X + Wide - Arm, Top, Arm, Thick, Red); }
		for (const double Side : {X, X + Wide - Thick}) { Box(Side, Y, Thick, Arm, Red); Box(Side, Y + Tall - Arm, Thick, Arm, Red); }
		Box(X + Wide * 0.5 - 2.0, Y + Tall * 0.45, 4.0, 4.0, Red);
	}
}

void ARiotHUD::DrawAbilities(const URiotWeaponComponent& Weapon)
{
	const riot::AbilityState& State = Weapon.GetCombat().abilities;
	const FText Keys[] = {URiotUser::Get().KeyText("skill"), URiotUser::Get().KeyText("ult")};
	constexpr double Wide = 330.0, High = 40.0, Space = 48.0;
	const double X = Width * 0.5 - Wide * 0.5;
	if (State.is_slowed()) { Words(Word("ABILITY_SLOWED"), Width * 0.5, 900.0, 20, Red, 0.5); }
	for (int32 i = 0; i < 2; ++i)
	{
		const riot::AbilitySlot Slot = static_cast<riot::AbilitySlot>(i);
		const riot::AbilitySettings& Ability = State.settings(Slot);
		const bool bSkill = i == 0, bActive = State.is_active(Slot), bReady = State.can_use(Slot);
		const double Y = 940.0 + i * Space;
		const FLinearColor Ready = bSkill ? Yellow : Teal;
		if (bReady) { Box(X - 3, Y - 3, Wide + 6, High + 6, Ready); }
		Box(X, Y, Wide, High, FLinearColor(0.004f, 0.004f, 0.008f, bReady ? 0.92f : 0.75f));
		// 効果の間は残り時間を技の色で、待っている間は使えるまでの度合いを塗る。
		const double Share = bActive ? State.time_left(Slot) / Ability.duration : bSkill ? 1.0 - State.skill_left / State.skill_cooldown() : State.ult_charge;
		FLinearColor Fill = bActive ? FLinearColor(FColor::FromHex(UTF8_TO_TCHAR(Ability.glow_color.c_str()))) : Ready;
		Fill.A = bActive ? 0.75f : bReady ? 0.25f : 0.35f;
		Box(X, Y, Wide * FMath::Clamp(Share, 0.0, 1.0), High, Fill);
		Words(Keys[i], X + 12, Y + 7, 18, bReady ? Ready : Cream);
		if (State.is_silenced() && !bActive)
		{
			Words(Word("ABILITY_JAMMED"), X + 46, Y + 7, 18, Red);
			Words(FText::AsNumber(FMath::CeilToInt32(State.silence_left)), X + Wide - 12, Y + 7, 18, Red, 1.0);
			continue;
		}
		Words(Word(Ability.name_key), X + 46, Y + 7, 18, bReady || bActive ? Cream : FLinearColor(0.45f, 0.43f, 0.5f));
		if (bActive) { Words(FText::AsNumber(FMath::CeilToInt32(State.time_left(Slot))), X + Wide - 12, Y + 7, 18, Cream, 1.0); }
		else if (bSkill && !bReady) { Words(FText::AsNumber(FMath::CeilToInt32(State.skill_left)), X + Wide - 12, Y + 7, 18, Cream, 1.0); }
		else if (!bSkill && !bReady) { Words(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::FloorToInt32(State.ult_charge * 100.0))), X + Wide - 12, Y + 7, 18, Cream, 1.0); }
	}
}

void ARiotHUD::DrawHealth(const ARiotCharacter& Character)
{
	const URiotBodyComponent& Body = *Character.GetBody();
	constexpr int32 Blocks = 10;
	const double Ratio = static_cast<double>(Body.GetHealth()) / Body.GetMaxHealth();
	const int32 Filled = FMath::CeilToInt32(Ratio * Blocks);
	Box(36, 976, Blocks * 30 + 4, 40, Dark);
	for (int32 i = 0; i < Blocks; ++i)
	{
		Box(40 + i * 30, 980, 26, 32, i >= Filled ? Dim : Ratio <= 0.3 ? Red : Teal);
	}
	// 撃たれた直後は、撃った人のいる向きを照準の周りに赤く示す。
	const URiotWeaponComponent& Weapon = *Character.GetWeapon();
	if (Weapon.HurtLeft > 0.0)
	{
		const FVector Way = Weapon.HurtFrom - Character.GetActorLocation();
		const double Angle = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(Character.GetViewRotation().Yaw, Way.Rotation().Yaw));
		FLinearColor Color = Red;
		Color.A = static_cast<float>(Weapon.HurtLeft / HurtTime);
		const auto At = [this, Angle](double Offset, double Radius) { return FVector2D(Width * 0.5 + FMath::Sin(Angle + Offset) * Radius, 540.0 - FMath::Cos(Angle + Offset) * Radius) * Scale; };
		for (int32 i = -6; i < 6; ++i)
		{
			FCanvasLineItem Line(At(i * 0.05, 180.0), At((i + 1) * 0.05, 180.0));
			Line.SetColor(Color);
			Line.LineThickness = static_cast<float>(14.0 * Scale);
			Line.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Line);
		}
	}
}

void ARiotHUD::ShowDowned(const FText& Name)
{
	Notice = Word("VERSUS_YOU_DOWNED", {{TEXT("name"), Name}});
	NoticeLeft = NoticeTime;
}

void ARiotHUD::DrawMatch(const ARiotGameState& Match, const ARiotCharacter& Character)
{
	const ARiotPlayerState* Me = Character.GetPlayerState<ARiotPlayerState>();
	const double Middle = Width * 0.5;
	if (!Match.bRange)
	{
		const int32 Seconds = FMath::CeilToInt32(Match.GetTimeLeft());
		Words(FText::FromString(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60)), Middle, 28, 34, Seconds <= 30 ? Red : Cream, 0.5);
		if (Me) { Words(Word("VERSUS_SCORE", {{TEXT("score"), Me->Points}, {TEXT("rank"), Match.GetRank(*Me)}}), Width - 40, 32, 24, Cream, 1.0); }
	}
	const URiotBodyComponent& Body = *Character.GetBody();
	if (const double Left = Body.GetProtectedLeft(); Body.IsAlive() && Left > 0.0)
	{
		Words(Word("VERSUS_PROTECTED", {{TEXT("s"), FText::FromString(FString::Printf(TEXT("%.1f"), Left))}}), Middle, 96, 22, Teal, 0.5);
	}
	NoticeLeft -= RenderDelta;
	if (NoticeLeft > 0.0) { Words(Notice, Middle, 690, 26, Yellow, 0.5); }
	if (!Body.IsAlive())
	{
		const double Wait = Me ? FMath::Max(Me->RespawnAt - Match.GetServerWorldTimeSeconds(), 0.0) : 0.0;
		Box(0, 400, Width, 190, Dark);
		Words(Me && Me->DownedBy ? Word("VERSUS_KILLED_BY", {{TEXT("name"), Me->DownedBy->GetShownName(Me)}}) : Word("VERSUS_DOWN"), Middle, 425, 40, Red, 0.5);
		Words(Word("VERSUS_RESPAWN", {{TEXT("sec"), FMath::CeilToInt32(Wait)}}), Middle, 510, 26, Cream, 0.5);
		return;
	}
	// 2丁持っていて、持っていない銃の上にいるときの案内
	for (const ARiotPickup* Item : TActorRange<ARiotPickup>(GetWorld()))
	{
		if (Item->AsItem().can_swap(Character.GetWeapon()->GetCombat().loadout, RiotUnits::ToCore(Character.GetRiotMovement()->GetFeet())))
		{
			const riot::WeaponSettings* Gun = Character.GetWeapon()->GetCombat().loadout.all()[static_cast<size_t>(Item->GetGun())];
			Words(Word("WEAPON_SWAP_HINT", {{TEXT("key"), URiotUser::Get().KeyText("interact")}, {TEXT("name"), Word(Gun->name_key)}}), Middle, 750, 24, Cream, 0.5);
			break;
		}
	}
}
