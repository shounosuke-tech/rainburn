#pragma once
#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RiotMenus.generated.h"

class ARiotGameMode;
class ARiotGameState;
class ARiotPlayerController;
class URiotSession;
class UTexture2D;
class SWidget;
struct FSlateBrush;

enum class ERiotPage : uint8 { None, Title, Versus, Lobby, Result, Pause, Settings, Character };

// 画面のメニュー。土台のページ (題名、待合室、結果) は世界の様子で決まり、その上に設定などを重ねて開く。
// 見た目は Slate で組む (RiotMenuPages.cpp)。
UCLASS()
class RIOT_API URiotMenus : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// 土台のページを決める。変わったときだけ、上に重ねた物を閉じて作り直す。
	void SetBase(ERiotPage Page);
	void Open(ERiotPage Page);
	// いちばん上を閉じる。題名画面と結果では何もしない。
	void Back();
	ERiotPage GetPage() const { return Pages.IsEmpty() ? ERiotPage::None : Pages.Last(); }
	// 下に重なっている物を除いた、土台のページ
	ERiotPage GetBase() const { return Pages.IsEmpty() ? ERiotPage::None : Pages[0]; }
	// 作り直す (言葉や選べる物が変わったとき)。
	void Rebuild();

	// 背景に立たせるキャラクター
	int32 GetShownCharacter() const;
	// 画面に並べる順 (クラスごと) のキャラクターの番号と、その順で Way だけ進んだ番号
	static TArray<int32> CharacterOrder();
	static int32 NextCharacter(int32 Index, int32 Way);
	void PreviewCharacter(int32 Index);
	void StepCharacter(int32 Amount);
	void ChooseCharacter(int32 Index);
	void StepMap(int32 Amount);
	void StepBots(int32 Amount);
	void Start();
	void PlayAgain();

	// キーの割り当て: 次に押したキーを Action に入れる。
	void StartCapture(const FString& Action);
	void Capture(const FKey& Key);
	const FString& GetCapturing() const { return Capturing; }
	const FText& GetNote() const { return Note; }

	URiotSession* GetSession() const;
	ARiotGameState* GetMatch() const;
	ARiotGameMode* GetRoom() const;
	ARiotPlayerController* GetPlayer() const;
	bool IsOnline() const;
	// 待合室では部屋の値、それ以外では自分の選んだ値
	FString GetMapName() const;
	int32 GetBots() const;
	// マップを上から見た絵。高い物ほど明るい。
	const FSlateBrush* GetMapPicture();

	// ページを組む (RiotMenuPages.cpp)。テストは画面に出さずに呼ぶ。
	TSharedRef<SWidget> Build(ERiotPage Page);

private:
	void Show();
	void Hide();
	void OnSettingsChanged();
	// 世界を移る前に、出している物を片付ける。
	void Reset(const FString& Map);

	TArray<ERiotPage> Pages;
	TSharedPtr<SWidget> Shown;
	TWeakObjectPtr<class UGameViewportClient> Screen;
	FString Capturing;
	FText Note;
	int32 Previewed = -1;
	FDelegateHandle SettingsChanged, Leaving;
	// 移った先で、まだ一度も出していない
	bool bFresh = true;
	// キーとマウスをメニューが受け取っている (世界を移っても続く)
	bool bTookInput = false;

	UPROPERTY()
	TMap<FString, TObjectPtr<UTexture2D>> MapPictures;
	TMap<FString, TSharedPtr<FSlateBrush>> MapBrushes;
};
