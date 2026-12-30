#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RiotHUD.generated.h"

class ARiotCharacter;
class ARiotGameState;
class URiotMinimap;
class URiotWeaponComponent;

// 画面表示: 照準、当たった印、弾、持っている銃、体力、技の残り、撃たれた向き、ミニマップ、得点と残り時間、倒れている間の待ち時間。結果とメニューは URiotMenus。
// 開発中は左下に速さ (m/s) も出す。
// 毎フレーム変わる物ばかりなので、Canvas に直に描く。位置は高さ 1080 の画面の値で書く。
UCLASS()
class RIOT_API ARiotHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	// 自分が Name を倒した。
	void ShowDowned(const FText& Name);

private:
	void Box(double X, double Y, double W, double H, const FLinearColor& Color);
	// Align: X を文字の左端 (0)、真ん中 (0.5)、右端 (1) のどこにするか。
	void Words(const FText& Text, double X, double Y, int32 Size, const FLinearColor& Color, double Align = 0.0);
	void DrawSights(const URiotWeaponComponent& Weapon);
	void DrawGun(const URiotWeaponComponent& Weapon);
	// 持っている投げ物。次に投げる物を下に出す。
	void DrawThrowables(const URiotWeaponComponent& Weapon);
	// 煙の中にいる間は、周りを灰色で覆う。
	void DrawSmoke();
	// 透視の技の間、周りの相手を壁越しに枠で示す。
	void DrawXray(const ARiotCharacter& Character);
	void DrawAbilities(const URiotWeaponComponent& Weapon);
	void DrawHealth(const ARiotCharacter& Character);
	void DrawMatch(const ARiotGameState& Match, const ARiotCharacter& Character);

	UPROPERTY()
	TObjectPtr<URiotMinimap> Minimap;
	FText Notice;
	double NoticeLeft = 0.0;

	double Scale = 1.0;
	double Width = 1920.0;
};
