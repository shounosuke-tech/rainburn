// メニューの見た目。高さ 1080 の画面として組み、画面の大きさに合わせて縮める。
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "IPAddress.h"
#include "Kismet/KismetSystemLibrary.h"
#include "RiotDataSubsystem.h"
#include "RiotMatch.h"
#include "RiotMenus.h"
#include "RiotPlayerController.h"
#include "RiotSession.h"
#include "RiotUser.h"
#include "SocketSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using RiotText::Word;

namespace RiotPages
{
// docs/GDD.md のパレット
const FLinearColor Cream(FColor(0xf4, 0xf0, 0xe0));
const FLinearColor Yellow(FColor(0xf2, 0xc1, 0x4e));
const FLinearColor Teal(FColor(0x4f, 0xb8, 0xa8));
const FLinearColor Soft(FColor(0xa8, 0xa0, 0xc4));
const FLinearColor Dim(FColor(0x54, 0x4a, 0x78));
const FLinearColor Glass(0.006f, 0.005f, 0.014f, 0.82f);

// 差し色 (versus.json の並び)
const FColor Accents[] = {FColor(0x3f, 0xd0, 0xd8), FColor(0xe8, 0x43, 0x3f), FColor(0xf0, 0x5a, 0xd0), FColor(0xf2, 0xc1, 0x4e), FColor(0x4f, 0xb8, 0xa8), FColor(0xe0, 0x7a, 0x2a),
	FColor(0xc8, 0x8a, 0x4a), FColor(0x9a, 0x7c, 0xe8), FColor(0x7f, 0xd4, 0xff), FColor(0xb6, 0xe0, 0x4a)};
FLinearColor AccentOf(int32 Character) { return FLinearColor(Accents[Character % UE_ARRAY_COUNT(Accents)]); }

const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
const riot::CharacterSettings& Person(int32 Index) { return Data().characters.at(Data().versus.characters[static_cast<size_t>(Index)]); }

FText Explain(const riot::AbilitySettings& Ability)
{
	FFormatNamedArguments Arguments;
	for (const auto& [Name, Value] : riot::ability_text_values(Ability)) { Arguments.Add(UTF8_TO_TCHAR(Name.c_str()), FText::FromString(UTF8_TO_TCHAR(Value.c_str()))); }
	return FText::Format(Word(Ability.description_key), Arguments);
}

FButtonStyle MakeStyle(const FLinearColor& Normal, const FLinearColor& Over, const FLinearColor& Edge)
{
	FButtonStyle Style;
	Style.SetNormal(FSlateRoundedBoxBrush(Normal, 4.0f, Edge * FLinearColor(1, 1, 1, 0.35f), 1.0f));
	Style.SetHovered(FSlateRoundedBoxBrush(Over, 4.0f, Edge, 2.0f));
	Style.SetPressed(FSlateRoundedBoxBrush(Edge * 0.6f, 4.0f, Edge, 2.0f));
	Style.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.01f, 0.01f, 0.015f, 0.5f), 4.0f, FLinearColor(1, 1, 1, 0.05f), 1.0f));
	Style.SetNormalPadding(FMargin(0.0f));
	Style.SetPressedPadding(FMargin(0.0f, 1.0f, 0.0f, -1.0f));
	return Style;
}

// 普通のボタンと、その画面でいちばん使うボタン
const FButtonStyle& PlainStyle() { static const FButtonStyle Style = MakeStyle(FLinearColor(0.02f, 0.016f, 0.04f, 0.9f), FLinearColor(0.06f, 0.045f, 0.11f, 0.95f), Yellow); return Style; }
const FButtonStyle& MainStyle() { static const FButtonStyle Style = MakeStyle(FLinearColor(0.32f, 0.19f, 0.03f, 0.95f), FLinearColor(0.5f, 0.31f, 0.05f, 1.0f), Yellow); return Style; }
const FSliderStyle& SliderStyle()
{
	static const FSliderStyle Style = [] {
		const FSlateRoundedBoxBrush Bar(FLinearColor::White, 3.0f), Knob(FLinearColor::White, 6.0f, FLinearColor::Transparent, 0.0f, FVector2D(16.0, 28.0));
		FSliderStyle New;
		New.SetNormalBarImage(Bar).SetHoveredBarImage(Bar).SetDisabledBarImage(Bar).SetBarThickness(6.0f);
		New.SetNormalThumbImage(Knob).SetHoveredThumbImage(Knob).SetDisabledThumbImage(Knob);
		return New;
	}();
	return Style;
}
const FSlateBrush* GlassBrush() { static const FSlateRoundedBoxBrush Brush(Glass, 8.0f, FLinearColor(1, 1, 1, 0.06f), 1.0f); return &Brush; }
const FSlateBrush* White() { return FCoreStyle::Get().GetBrush("WhiteBrush"); }

TSharedRef<STextBlock> Label(const TAttribute<FText>& Text, int32 Size, const TAttribute<FSlateColor>& Color, bool bBold = true, double Wrap = 0.0)
{
	return SNew(STextBlock).Text(Text).Font(URiotUser::Get().GetFont(Size, bBold)).ColorAndOpacity(Color).WrapTextAt(static_cast<float>(Wrap))
		.WrappingPolicy(URiotUser::Get().IsJapanese() ? ETextWrappingPolicy::AllowPerCharacterWrapping : ETextWrappingPolicy::DefaultWrapping);
}
TSharedRef<STextBlock> Label(const TAttribute<FText>& Text, int32 Size, const FLinearColor& Color, bool bBold = true, double Wrap = 0.0) { return Label(Text, Size, TAttribute<FSlateColor>(FSlateColor(Color)), bBold, Wrap); }

TSharedRef<SWidget> Press(const TAttribute<FText>& Text, TFunction<void()> Do, double Width, bool bMain = false, const TAttribute<bool>& bEnabled = true, int32 Size = 20)
{
	return SNew(SBox).WidthOverride(static_cast<float>(Width))
	[
		SNew(SButton).ButtonStyle(bMain ? &MainStyle() : &PlainStyle()).IsEnabled(bEnabled).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(14.0f, 9.0f))
		.OnClicked_Lambda([Do] { Do(); return FReply::Handled(); })
		[ Label(Text, Size, Cream) ]
	];
}

TSharedRef<SWidget> Space(float Height) { return SNew(SSpacer).Size(FVector2D(1.0f, Height)); }
TSharedRef<SWidget> Fill(const TAttribute<FSlateColor>& Color) { return SNew(SImage).Image(White()).ColorAndOpacity(Color); }

// 「見出し ＜ 値 ＞」。左右で切り替える。
TSharedRef<SWidget> Stepper(const FText& Heading, const TAttribute<FText>& Value, TFunction<void(int32)> Step, bool bCanStep = true, double ValueWidth = 250.0)
{
	const auto Arrow = [&](const TCHAR* Mark, int32 Amount) {
		return SNew(SBox).Visibility(bCanStep ? EVisibility::Visible : EVisibility::Hidden)[Press(FText::FromString(Mark), [Step, Amount] { Step(Amount); }, 46.0, false, true, 18)];
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(170.0f)[Label(Heading, 18, Soft)]]
		+ SHorizontalBox::Slot().AutoWidth()[Arrow(TEXT("<"), -1)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(static_cast<float>(ValueWidth)).HAlign(HAlign_Center)[Label(Value, 22, Yellow)]]
		+ SHorizontalBox::Slot().AutoWidth()[Arrow(TEXT(">"), 1)];
}

TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content, float Padding = 32.0f) { return SNew(SBorder).BorderImage(GlassBrush()).Padding(Padding)[Content]; }

TSharedRef<SWidget> Bar(const FText& Heading, double Share, const FText& Value, const FLinearColor& Color)
{
	constexpr float Long = 300.0f;
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(120.0f)[Label(Heading, 16, Soft)]]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(Long).HeightOverride(12.0f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[Fill(FSlateColor(FLinearColor(0.03f, 0.025f, 0.05f, 0.9f)))]
				+ SOverlay::Slot().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(static_cast<float>(Long * Share))[Fill(FSlateColor(Color))]]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.0f, 0.0f, 0.0f, 0.0f)[Label(Value, 16, Cream)];
}

// ページの土台。Esc で1つ戻り、割り当てを待つ間は、押した物を何でも受け取る。
class SRiotPage : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRiotPage) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, URiotMenus* InMenus)
	{
		Menus = InMenus;
		ChildSlot[Args._Content.Widget];
	}
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
	{
		if (Event.IsRepeat()) { return FReply::Unhandled(); }
		if (IsWaiting()) { return Take(Event.GetKey()); }
		if (Event.GetKey() == EKeys::Escape && Menus.IsValid())
		{
			Menus->Back();
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override { return IsWaiting() ? Take(Event.GetEffectingButton()) : FReply::Unhandled(); }
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override { return FReply::Handled(); }
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override { return IsWaiting() ? Take(Event.GetWheelDelta() > 0.0f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown) : FReply::Unhandled(); }

private:
	bool IsWaiting() const { return Menus.IsValid() && !Menus->GetCapturing().IsEmpty(); }
	FReply Take(const FKey& Key)
	{
		Menus->Capture(Key);
		return FReply::Handled();
	}
	TWeakObjectPtr<URiotMenus> Menus;
};

struct FPages
{
	explicit FPages(URiotMenus& InMenus) : Menus(InMenus), User(URiotUser::Get()), Session(InMenus.GetSession()), Weak(&InMenus), Link(Session) {}
	URiotMenus& Menus;
	URiotUser& User;
	URiotSession* Session;
	TWeakObjectPtr<URiotMenus> Weak;
	TWeakObjectPtr<URiotSession> Link;

	TFunction<void()> Go(ERiotPage Page) const { return [Weak = Weak, Page] { if (Weak.IsValid()) { Weak->Open(Page); } }; }
	TFunction<void()> Do(void (URiotMenus::*Act)()) const { return [Weak = Weak, Act] { if (Weak.IsValid()) { (Weak.Get()->*Act)(); } }; }
	TFunction<void(int32)> Step(void (URiotMenus::*Act)(int32)) const { return [Weak = Weak, Act](int32 Amount) { if (Weak.IsValid()) { (Weak.Get()->*Act)(Amount); } }; }
	TFunction<void()> With(void (URiotSession::*Act)()) const { return [Link = Link, Act] { if (Link.IsValid()) { (Link.Get()->*Act)(); } }; }
	TFunction<void()> ToTitle() const
	{
		return [Link = Link] {
			if (!Link.IsValid()) { return; }
			Link->Message = FText::GetEmpty();
			Link->GoToTitle();
		};
	}
	TAttribute<FText> Notice() const { return TAttribute<FText>::CreateLambda([Link = Link] { return Link.IsValid() ? Link->Message : FText::GetEmpty(); }); }
	TAttribute<bool> Free(bool bAlso = true) const { return TAttribute<bool>::CreateLambda([Link = Link, bAlso] { return bAlso && Link.IsValid() && !Link->IsBusy(); }); }

	static TSharedRef<SWidget> Logo(int32 Size)
	{
		// 濡れた路面のネオンの色で、題名を2つに塗り分ける。
		const auto Part = [Size](const TCHAR* Text, const FLinearColor& Color) {
			FSlateFontInfo Font = URiotUser::Get().GetFont(Size);
			Font.LetterSpacing = 60;
			Font.OutlineSettings = FFontOutlineSettings(3, FLinearColor(0.004f, 0.002f, 0.01f, 0.9f));
			return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font).ColorAndOpacity(Color);
		};
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Part(TEXT("RAIN"), FLinearColor(FColor(0x3f, 0xd0, 0xd8)))]
			+ SHorizontalBox::Slot().AutoWidth()[Part(TEXT("BURN"), FLinearColor(FColor(0xff, 0x6a, 0x3a)))];
	}

	TSharedRef<SWidget> Title() const
	{
		const auto Quit = [Weak = Weak] { if (Weak.IsValid()) { UKismetSystemLibrary::QuitGame(Weak.Get(), nullptr, EQuitPreference::Quit, false); } };
		return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 150.0f, 0.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Logo(88)]
			+ SVerticalBox::Slot().AutoHeight()[Space(60.0f)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Press(Word("TITLE_VERSUS"), Go(ERiotPage::Versus), 420.0, true, true, 28)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 16.0f)[Press(Word("CHAR_PICK"), Go(ERiotPage::Character), 420.0, false, true, 24)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Press(Word("TITLE_SETTINGS"), Go(ERiotPage::Settings), 420.0, false, true, 24)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 16.0f)[Press(Word("TITLE_QUIT"), Quit, 420.0, false, true, 24)]
		];
	}

	TSharedRef<SWidget> CharacterPicker() const
	{
		const riot::CharacterSettings& Chosen = Person(User.GetCharacter());
		const FText Abilities = Word("CHAR_ABILITIES", {{TEXT("skill_key"), User.KeyText("skill")}, {TEXT("skill"), Word(Data().abilities.at(Chosen.skill).name_key)}, {TEXT("ult_key"), User.KeyText("ult")}, {TEXT("ult"), Word(Data().abilities.at(Chosen.ult).name_key)}});
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Stepper(Word("CHAR_PICK"), Word(Chosen.name_key), Step(&URiotMenus::StepCharacter))]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.0f, 0.0f, 0.0f, 0.0f)[Press(Word("CHAR_OPEN"), Go(ERiotPage::Character), 110.0, false, true, 18)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(170.0f, 8.0f, 0.0f, 0.0f)[Label(Abilities, 16, Cream, false)];
	}

	TSharedRef<SWidget> MatchPicker(bool bCanStep) const
	{
		const TAttribute<FText> MapText = TAttribute<FText>::CreateLambda([Weak = Weak] { return Weak.IsValid() ? Word(TEXT("MAP_") + Weak->GetMapName().ToUpper()) : FText::GetEmpty(); });
		const TAttribute<FText> BotsText = TAttribute<FText>::CreateLambda([Weak = Weak] { return Weak.IsValid() ? FText::AsNumber(Weak->GetBots()) : FText::GetEmpty(); });
		const TAttribute<const FSlateBrush*> Picture = TAttribute<const FSlateBrush*>::CreateLambda([Weak = Weak]() -> const FSlateBrush* { return Weak.IsValid() ? Weak->GetMapPicture() : nullptr; });
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Stepper(Word("MAP_PICK"), MapText, Step(&URiotMenus::StepMap), bCanStep)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)[Stepper(Word("BOTS_PICK"), BotsText, Step(&URiotMenus::StepBots), bCanStep)]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(26.0f, 0.0f, 0.0f, 0.0f)[SNew(SBox).WidthOverride(170.0f).HeightOverride(170.0f)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SImage).Image(Picture)]]];
	}

	static TSharedRef<SWidget> Framed(const FText& Heading, double Width, const TSharedRef<SWidget>& Content, EHorizontalAlignment Where)
	{
		return SNew(SOverlay) + SOverlay::Slot().HAlign(Where).VAlign(VAlign_Center).Padding(0.0f, 0.0f, Where == HAlign_Right ? 70.0f : 0.0f, 0.0f)
		[
			Panel(SNew(SBox).WidthOverride(static_cast<float>(Width))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(Where == HAlign_Right ? HAlign_Left : HAlign_Center)[Label(Heading, 36, Yellow)]
				+ SVerticalBox::Slot().AutoHeight()[Space(18.0f)]
				+ SVerticalBox::Slot().AutoHeight()[Content]
			])
		];
	}

	TSharedRef<SWidget> Versus() const
	{
		static FString LastAddress = TEXT("127.0.0.1");
		const auto Join = [Link = Link] { if (Link.IsValid()) { Link->JoinByAddress(LastAddress); } };
		// つないでいる途中なら、やめて題名画面に戻る。
		const auto Leave = [Back = Do(&URiotMenus::Back), Quit = ToTitle(), Link = Link] { if (Link.IsValid() && Link->IsBusy()) { Quit(); } else { Back(); } };
		const bool bSteam = Session->HasSteam();
		const TSharedRef<SWidget> Direct = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Press(Word("TITLE_HOST"), With(&URiotSession::HostByAddress), 330.0, false, Free(), 16)]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(14.0f, 0.0f).VAlign(VAlign_Center)
			[
				SNew(SEditableTextBox).Text(FText::FromString(LastAddress)).HintText(Word("TITLE_ADDRESS")).Font(User.GetFont(16)).ForegroundColor(Cream).FocusedForegroundColor(Cream)
				.OnTextChanged_Lambda([](const FText& Text) { LastAddress = Text.ToString(); })
				.OnTextCommitted_Lambda([Join](const FText&, ETextCommit::Type How) { if (How == ETextCommit::OnEnter) { Join(); } })
			]
			+ SHorizontalBox::Slot().AutoWidth()[Press(Word("TITLE_JOIN"), Join, 180.0, false, Free(), 16)];
		return Framed(Word("TITLE_VERSUS"), 790.0, SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[CharacterPicker()]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 16.0f)[MatchPicker(true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f)[Press(Word("TITLE_WITH_BOTS"), With(&URiotSession::PlayWithBots), 790.0, true, Free(), 24)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f)[Press(Word("TITLE_HOST_STEAM"), With(&URiotSession::HostOnSteam), 790.0, false, Free(bSteam), 24)]
			+ SVerticalBox::Slot().AutoHeight()[Label(bSteam ? FText::GetEmpty() : Word("NET_STEAM_MISSING"), 15, Soft, false, 780.0)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 22.0f, 0.0f, 6.0f)[Direct]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f)[SNew(SBox).MinDesiredHeight(28.0f)[Label(Notice(), 18, Teal, true, 780.0)]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Press(Word("TITLE_BACK"), Leave, 200.0)], HAlign_Right);
	}

	TSharedRef<SWidget> People() const
	{
		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		for (int32 i = 0; i < Data().net.max_players; ++i)
		{
			// 席の様子は届くたびに変わるので、毎回読む。
			const auto At = [Weak = Weak, i]() -> const ARiotPlayerState* {
				const ARiotGameState* Match = Weak.IsValid() ? Weak->GetMatch() : nullptr;
				const TArray<const ARiotPlayerState*> Found = Match ? Match->GetRanking() : TArray<const ARiotPlayerState*>();
				return Found.IsValidIndex(i) ? Found[i] : nullptr;
			};
			const TAttribute<FText> Name = TAttribute<FText>::CreateLambda([At, Weak = Weak] { const ARiotPlayerController* Me = Weak.IsValid() ? Weak->GetPlayer() : nullptr; return At() ? At()->GetShownName(Me ? Me->PlayerState.Get() : nullptr) : FText::GetEmpty(); });
			const TAttribute<FText> Who = TAttribute<FText>::CreateLambda([At] { return At() ? Word(Person(At()->Character).name_key) : FText::GetEmpty(); });
			const TAttribute<FText> Tag = TAttribute<FText>::CreateLambda([At] { return At() && At()->Seat == 0 ? Word("NET_HOST_TAG") : FText::GetEmpty(); });
			const TAttribute<FSlateColor> Mark = TAttribute<FSlateColor>::CreateLambda([At] { return FSlateColor(At() ? AccentOf(At()->Character) : Dim); });
			Rows->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
			[
				SNew(SHorizontalBox).Visibility_Lambda([At] { return At() ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(8.0f).HeightOverride(28.0f)[Fill(Mark)]]
				+ SHorizontalBox::Slot().AutoWidth().Padding(14.0f, 0.0f).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(280.0f)[Label(Name, 20, Cream)]]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(230.0f)[Label(Who, 20, Soft)]]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(Tag, 16, Teal)]
			];
		}
		return Rows;
	}

	TSharedRef<SWidget> Lobby() const
	{
		const bool bHost = Menus.GetRoom() != nullptr;
		FText Hint = Word("NET_WAIT_START");
		if (bHost && Session->IsSteamRoom()) { Hint = Word("NET_STEAM_HINT"); }
		else if (bHost)
		{
			bool bCanBind = false;
			const TSharedRef<FInternetAddr> Here = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, bCanBind);
			Hint = Word("NET_HOST_HINT", {{TEXT("address"), FText::FromString(Here->ToString(false))}, {TEXT("port"), FText::FromString(FString::FromInt(Menus.GetWorld()->URL.Port))}});
		}
		const TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
		const auto Add = [&Buttons](const TSharedRef<SWidget>& Button) { Buttons->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 14.0f, 0.0f)[Button]; };
		if (bHost) { Add(Press(Word("NET_START"), Do(&URiotMenus::Start), 260.0, true, true, 24)); }
		if (bHost && Session->IsSteamRoom()) { Add(Press(Word("NET_INVITE"), With(&URiotSession::Invite), 220.0, false, true, 24)); }
		Add(Press(Word("TITLE_SETTINGS"), Go(ERiotPage::Settings), 130.0, false, true, 18));
		Add(Press(Word("VERSUS_TO_TITLE"), ToTitle(), 160.0, false, true, 18));
		const TAttribute<FText> Count = TAttribute<FText>::CreateLambda([Weak = Weak] { const ARiotGameState* Match = Weak.IsValid() ? Weak->GetMatch() : nullptr; return Word("NET_PEOPLE", {{TEXT("count"), Match ? Match->GetRanking().Num() : 0}}); });
		return Framed(Word("NET_LOBBY"), 790.0, SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Label(Count, 20, Cream)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 14.0f)[Label(Hint, 16, Soft, false, 780.0)]
			+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).MinDesiredHeight(260.0f)[People()]]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f)[CharacterPicker()]
			+ SVerticalBox::Slot().AutoHeight()[MatchPicker(bHost)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f)[SNew(SBox).MinDesiredHeight(26.0f)[Label(Notice(), 16, Teal, true, 780.0)]]
			+ SVerticalBox::Slot().AutoHeight()[Buttons], HAlign_Right);
	}

	TSharedRef<SWidget> Result() const
	{
		const ARiotGameState* Match = Menus.GetMatch();
		const ARiotPlayerController* Player = Menus.GetPlayer();
		const APlayerState* Me = Player ? Player->PlayerState.Get() : nullptr;
		const TSharedRef<SVerticalBox> Table = SNew(SVerticalBox);
		static const FSlateRoundedBoxBrush Mine(FLinearColor(0.14f, 0.09f, 0.01f, 0.9f), 4.0f), Others(FLinearColor(0.012f, 0.01f, 0.025f, 0.8f), 4.0f);
		for (const ARiotPlayerState* Item : Match ? Match->GetRanking() : TArray<const ARiotPlayerState*>())
		{
			const FLinearColor Color = Item == Me ? Yellow : Cream;
			Table->AddSlot().AutoHeight().Padding(0.0f, 3.0f)
			[
				SNew(SBorder).BorderImage(Item == Me ? &Mine : &Others).Padding(FMargin(0.0f, 9.0f, 24.0f, 9.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(8.0f)[Fill(FSlateColor(AccentOf(Item->Character)))]]
					+ SHorizontalBox::Slot().AutoWidth().Padding(24.0f, 0.0f, 0.0f, 0.0f)[SNew(SBox).WidthOverride(110.0f)[Label(Word("VERSUS_RANK", {{TEXT("rank"), Match->GetRank(*Item)}}), 24, Color)]]
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(330.0f)[Label(Item->GetShownName(Me), 24, Color)]]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[Label(Word(Person(Item->Character).name_key), 18, Soft)]
					+ SHorizontalBox::Slot().AutoWidth()[Label(FText::AsNumber(Item->Points), 24, Color)]
				]
			];
		}
		const TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
		if (Menus.GetRoom()) { Buttons->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 16.0f, 0.0f)[Press(Word("VERSUS_AGAIN"), Do(&URiotMenus::PlayAgain), 320.0, true, true, 24)]; }
		else { Buttons->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 24.0f, 0.0f)[Label(Word("NET_WAIT_AGAIN"), 18, Teal, true, 560.0)]; }
		Buttons->AddSlot().AutoWidth()[Press(Word("VERSUS_TO_TITLE"), ToTitle(), 220.0, false, true, 24)];
		return Framed(Word("VERSUS_RESULT"), 860.0, SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Table]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 26.0f, 0.0f, 0.0f)[Buttons], HAlign_Center);
	}

	TSharedRef<SWidget> Pause() const
	{
		return Framed(Word(Menus.IsOnline() ? "PAUSE_MENU" : "PAUSE_TITLE"), 800.0, SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Press(Word("PAUSE_RESUME"), Do(&URiotMenus::Back), 460.0, true, true, 24)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 14.0f)[Press(Word("TITLE_SETTINGS"), Go(ERiotPage::Settings), 460.0, false, true, 24)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Press(Word("PAUSE_QUIT"), ToTitle(), 460.0, false, true, 24)], HAlign_Center);
	}

	using FNumber = double riot::UserSettings::*;
	TSharedRef<SWidget> Slide(const char* Heading, FNumber Value, double Low, double High, double (*Snap)(double)) const
	{
		// 動かしている間は手元の値だけを変え、離したときに保存する (保存すると画面を作り直すため)。
		const TSharedRef<double> Now = MakeShared<double>(User.GetSettings().*Value);
		const auto Save = [Now, Value] { URiotUser::Get().Change([&](riot::UserSettings& Settings) { Settings.*Value = *Now; }); };
		const TAttribute<FText> Shown = TAttribute<FText>::CreateLambda([Now] { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(*Now * 100.0))); });
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(170.0f)[Label(Word(Heading), 18, Soft)]]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(330.0f).HeightOverride(34.0f)
				[
					SNew(SSlider).Style(&SliderStyle()).MinValue(static_cast<float>(Low)).MaxValue(static_cast<float>(High)).StepSize(0.1f).MouseUsesStep(true).SliderBarColor(Dim).SliderHandleColor(Yellow)
					.Value_Lambda([Now] { return static_cast<float>(*Now); })
					.OnValueChanged_Lambda([Now, Snap](float New) { *Now = Snap(New); })
					.OnMouseCaptureEnd_Lambda(Save)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18.0f, 0.0f, 0.0f, 0.0f)[Label(Shown, 20, Yellow)];
	}

	TSharedRef<SWidget> Settings() const
	{
		static float Scrolled = 0.0f;
		const riot::UserSettings& Now = User.GetSettings();
		const bool bWaiting = !Menus.GetCapturing().IsEmpty();
		const TSharedRef<SScrollBox> Keys = SNew(SScrollBox).OnUserScrolled_Lambda([](float Offset) { Scrolled = Offset; }).ConsumeMouseWheel(bWaiting ? EConsumeMouseWheel::Never : EConsumeMouseWheel::Always);
		for (const riot::UserSettings::Action& Action : riot::UserSettings::actions())
		{
			const FString Name = Action.name;
			const bool bThis = Menus.GetCapturing() == Name;
			Keys->AddSlot().Padding(0.0f, 3.0f, 14.0f, 3.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[Label(Word(TEXT("ACTION_") + Name.ToUpper()), 18, Cream)]
				+ SHorizontalBox::Slot().AutoWidth()[Press(bThis ? Word("SETTINGS_PRESS") : User.KeyText(Action.name), [Weak = Weak, Name] { if (Weak.IsValid()) { Weak->StartCapture(Name); } }, 260.0, bThis, true, 17)]
			];
		}
		Keys->SetScrollOffset(Scrolled);
		const auto Hand = [](int32) { URiotUser::Get().Change([](riot::UserSettings& Settings) { Settings.left_handed = !Settings.left_handed; }); };
		const auto Tongue = [](int32) {
			const char* Next = URiotUser::Get().IsJapanese() ? "en" : "ja";
			URiotUser::Get().Change([Next](riot::UserSettings& Settings) { Settings.language = Next; });
		};
		const auto Reset = [] { URiotUser::Get().Change([](riot::UserSettings& Settings) { Settings.reset_controls(); }); };
		const bool bNote = bWaiting || !Menus.GetNote().IsEmpty();
		using FUser = riot::UserSettings;
		const TSharedRef<SWidget> Left = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Label(Word("SETTINGS_KEYS"), 22, Teal)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 8.0f)[Label(bWaiting ? Word("SETTINGS_WAITING") : bNote ? Menus.GetNote() : Word("SETTINGS_HINT"), 15, bNote ? Yellow : Soft, false, 570.0)]
			+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(560.0f)[Keys]];
		const TSharedRef<SWidget> Right = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 40.0f, 0.0f, 12.0f)[Slide("SETTINGS_MOUSE", &FUser::mouse_scale, FUser::ScaleMin, FUser::ScaleMax, &FUser::snap_scale)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f)[Slide("SETTINGS_ADS_MOUSE", &FUser::ads_mouse_scale, FUser::ScaleMin, FUser::ScaleMax, &FUser::snap_scale)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f)[Slide("SETTINGS_MUSIC", &FUser::music_volume, 0.0, 1.0, &FUser::snap_volume)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f)[Slide("SETTINGS_SFX", &FUser::sound_volume, 0.0, 1.0, &FUser::snap_volume)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 16.0f)[Stepper(Word("SETTINGS_HAND"), Word(Now.left_handed ? "SETTINGS_HAND_LEFT" : "SETTINGS_HAND_RIGHT"), Hand)]
			+ SVerticalBox::Slot().AutoHeight()[Stepper(Word("SETTINGS_LANGUAGE"), User.IsJapanese() ? INVTEXT("日本語") : INVTEXT("English"), Tongue)];
		return Framed(Word("SETTINGS_TITLE"), 1300.0, SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(590.0f)[Left]]
				+ SHorizontalBox::Slot().AutoWidth().Padding(60.0f, 0.0f, 0.0f, 0.0f)[Right]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 22.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Press(Word("SETTINGS_RESET"), Reset, 300.0)]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				+ SHorizontalBox::Slot().AutoWidth()[Press(Word("TITLE_BACK"), Do(&URiotMenus::Back), 260.0, true)]
			], HAlign_Center);
	}

	TSharedRef<SWidget> Skill(const char* Action, const riot::AbilitySettings& Ability, const FText& Tag, const FLinearColor& Accent) const
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).MinDesiredWidth(44.0f)[Label(User.KeyText(Action), 22, Accent)]]
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(8.0f, 0.0f)[Label(Word(Ability.name_key), 22, Yellow)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(Tag, 16, Soft)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)[SNew(SBox).MinDesiredHeight(58.0f)[Label(Explain(Ability), 18, Cream, false, 780.0)]];
	}

	TSharedRef<SWidget> Character() const
	{
		const int32 Index = Menus.GetShownCharacter();
		const riot::CharacterSettings& Who = Person(Index);
		const FLinearColor Accent = AccentOf(Index);
		// 棒は、全員の中でいちばん大きい値を満杯とする。
		double TopHealth = 1.0, TopSpeed = 1.0, TopRegen = 1.0;
		const int32 Count = static_cast<int32>(Data().versus.characters.size());
		int32 Place = 0;
		for (const int32 i : URiotMenus::CharacterOrder()) { if (i == Index) { break; } ++Place; }
		for (int32 i = 0; i < Count; ++i)
		{
			TopHealth = FMath::Max(TopHealth, static_cast<double>(Person(i).max_health));
			TopSpeed = FMath::Max(TopSpeed, Person(i).speed_multiplier);
			TopRegen = FMath::Max(TopRegen, Person(i).regen_rate_multiplier);
		}
		// クラスごとに縦に並べる。
		const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
		TArray<TSharedRef<SVerticalBox>> Columns;
		for (const riot::ClassSettings& Role : Data().classes)
		{
			const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 6.0f)[Label(Word(Role.name_key), 14, Role.name_key == Who.role.name_key ? Yellow : Soft)];
			Columns.Add(Column);
			Cards->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)[Column];
		}
		for (const int32 i : URiotMenus::CharacterOrder())
		{
			const int32 Role = static_cast<int32>(std::find_if(Data().classes.begin(), Data().classes.end(), [i](const riot::ClassSettings& Item) { return Item.name_key == Person(i).role.name_key; }) - Data().classes.begin());
			if (!Columns.IsValidIndex(Role)) { continue; }
			Columns[Role]->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(SBox).WidthOverride(148.0f).HeightOverride(48.0f)
				[
					SNew(SButton).ButtonStyle(i == Index ? &MainStyle() : &PlainStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(2.0f))
					.OnClicked_Lambda([Weak = Weak, i] { if (Weak.IsValid()) { Weak->PreviewCharacter(i); } return FReply::Handled(); })
					[ Label(Word(Person(i).name_key), 13, i == Index ? Cream : AccentOf(i)) ]
				]
			];
		}
		const auto Percent = [](double Value) { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Value * 100.0))); };
		const auto Move = [this, Index](int32 Way) { return [Weak = Weak, Next = URiotMenus::NextCharacter(Index, Way)] { if (Weak.IsValid()) { Weak->PreviewCharacter(Next); } }; };
		const auto Decide = [Weak = Weak, Index] { if (Weak.IsValid()) { Weak->ChooseCharacter(Index); Weak->Back(); } };
		const riot::AbilitySettings& First = Data().abilities.at(Who.skill);
		const FText Wait = Word("CHAR_SKILL_COOLDOWN", {{TEXT("seconds"), FText::FromString(FString::SanitizeFloat(FMath::RoundToDouble(First.cooldown * Who.role.skill_cooldown_multiplier * 10.0) / 10.0, 0))}});
		return Framed(Word("CHAR_SCREEN"), 790.0, SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[Label(Word(Who.name_key), 44, Accent)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Press(INVTEXT("<"), Move(-1), 56.0)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.0f, 0.0f)[Label(FText::FromString(FString::Printf(TEXT("%d / %d"), Place + 1, Count)), 18, Soft)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Press(INVTEXT(">"), Move(1), 56.0)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 8.0f)[Label(Word(Who.role_key), 19, Cream, false, 780.0)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)[Label(Word("CLASS_LINE", {{TEXT("name"), Word(Who.role.name_key)}, {TEXT("trait"), Word(Who.role.trait_key)}}), 18, Yellow, false, 780.0)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)[Bar(Word("STAT_HEALTH"), Who.max_health / TopHealth, FText::AsNumber(Who.max_health), Accent)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)[Bar(Word("STAT_SPEED"), Who.speed_multiplier / TopSpeed, Percent(Who.speed_multiplier), Accent)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)[Bar(Word("STAT_REGEN"), Who.regen_rate_multiplier / TopRegen, Percent(Who.regen_rate_multiplier), Accent)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 24.0f, 0.0f, 10.0f)[Skill("skill", First, Wait, Accent)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 24.0f)[Skill("ult", Data().abilities.at(Who.ult), Word("CHAR_ULT_TAG"), Accent)]
			+ SVerticalBox::Slot().AutoHeight()[Cards]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 26.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Press(Word("TITLE_BACK"), Do(&URiotMenus::Back), 200.0)]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				+ SHorizontalBox::Slot().AutoWidth()[Press(Word("CHAR_DECIDE"), Decide, 300.0, true)]
			], HAlign_Right);
	}
};
} // namespace RiotPages

TSharedRef<SWidget> URiotMenus::Build(ERiotPage Page)
{
	const RiotPages::FPages Pages_(*this);
	TSharedRef<SWidget> Content = SNullWidget::NullWidget;
	switch (Page)
	{
	case ERiotPage::None: break;
	case ERiotPage::Title: Content = Pages_.Title(); break;
	case ERiotPage::Versus: Content = Pages_.Versus(); break;
	case ERiotPage::Lobby: Content = Pages_.Lobby(); break;
	case ERiotPage::Result: Content = Pages_.Result(); break;
	case ERiotPage::Pause: Content = Pages_.Pause(); break;
	case ERiotPage::Settings: Content = Pages_.Settings(); break;
	case ERiotPage::Character: Content = Pages_.Character(); break;
	}
	const bool bDark = Page == ERiotPage::Result || Page == ERiotPage::Pause || Page == ERiotPage::Settings;
	return SNew(RiotPages::SRiotPage, this)
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[RiotPages::Fill(FSlateColor(FLinearColor(0.0f, 0.0f, 0.01f, bDark ? 0.55f : 0.0f)))]
		+ SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SBox).WidthOverride(1920.0f).HeightOverride(1080.0f)[Content]]]
	];
}
