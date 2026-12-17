#pragma once
#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/SlateFontInfo.h"
#include "InputCoreTypes.h"
#include "Internationalization/Text.h"
#include "RiotCore/UserSettings.h"
#include "Subsystems/EngineSubsystem.h"
#include "RiotUser.generated.h"

class UFont;

// 遊ぶ人の設定 (キー、感度、音量、言語、対戦の選び方) と、画面の文章。Saved/user.json に保存する。
// 自動テストや撮影 (-unattended) では保存した物を使わず、いつも初期設定で動かす。
UCLASS()
class RIOT_API URiotUser : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	static URiotUser& Get();
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const riot::UserSettings& GetSettings() const { return Settings; }
	// 変えて、保存し、全員に知らせる。
	void Change(TFunctionRef<void(riot::UserSettings&)> Do);
	FSimpleMulticastDelegate OnChanged;

	FKey KeyOf(const char* Action) const;
	// 操作に割り当てたキーの、画面に出す名前
	FText KeyText(const char* Action) const;
	static FText NameOf(const FKey& Key);
	// 割り当てに使えるキーか、マウスのボタンか、ホイールの回転なら true。
	static bool IsUsable(const FKey& Key);

	bool IsJapanese() const;
	// 選んだキャラクターの番号 (versus.json の一覧)
	int32 GetCharacter() const;
	FSlateFontInfo GetFont(int32 Size, bool bBold = true) const;
	UFont* GetFontObject() const { return Font; }

private:
	void LoadTexts();

	riot::UserSettings Settings;
	// 保存先。空なら保存しない
	FString Path;
	FString Language;
	UPROPERTY()
	TObjectPtr<UFont> Font;
};

// 画面の文章。Key は Content/Data/text の表の左の列。{名前} に値を入れる。
namespace RiotText
{
RIOT_API FText Word(const FString& Key);
inline FText Word(const std::string& Key) { return Word(FString(UTF8_TO_TCHAR(Key.c_str()))); }
inline FText Word(const char* Key) { return Word(FString(Key)); }
RIOT_API FText Word(const FString& Key, std::initializer_list<TPair<const TCHAR*, FFormatArgumentValue>> Values);
inline FText Word(const char* Key, std::initializer_list<TPair<const TCHAR*, FFormatArgumentValue>> Values) { return Word(FString(Key), Values); }
} // namespace RiotText

// 部屋に入るとき、版と選んだキャラクターを名乗る。
UCLASS()
class RIOT_API URiotLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	virtual FString GetGameLoginOptions() const override;
};
