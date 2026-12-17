#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RiotDataSubsystem.h"
#include "RiotArt.h"
#include "RiotMenus.h"
#include "RiotMusic.h"
#include "RiotRoom.h"
#include "RiotSession.h"
#include "RiotUser.h"
#include "Sound/SoundBase.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace RiotRoom;

namespace
{
// 窓のない部屋に、遊ぶ人を1人足す。設定は終わったら戻す (-unattended なので、ファイルには書かれない)。
class FMenuRoom : public FRoom
{
public:
	explicit FMenuRoom(const FString& Options) : FRoom(Options), Before(URiotUser::Get().GetSettings())
	{
		Game->GetWorldContext()->GameViewport = NewObject<UGameViewportClient>(GEngine);
		Game->GetWorldContext()->GameViewport->Init(*Game->GetWorldContext(), Game, false);
		Player = NewObject<URiotLocalPlayer>(GEngine);
		Game->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0));
	}
	~FMenuRoom()
	{
		Game->RemoveLocalPlayer(Player);
		URiotUser::Get().Change([this](riot::UserSettings& User) { User = Before; });
	}
	URiotMenus& Menus() const { return *Player->GetSubsystem<URiotMenus>(); }

private:
	riot::UserSettings Before;
	URiotLocalPlayer* Player = nullptr;
};

void Gather(SWidget& Widget, TArray<FString>& Found)
{
	if (Widget.GetType() == "STextBlock") { Found.Add(static_cast<STextBlock&>(Widget).GetText().ToString()); }
	FChildren* Children = Widget.GetChildren();
	for (int32 i = 0; i < Children->Num(); ++i) { Gather(*Children->GetChildAt(i), Found); }
}
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
} // namespace

// 全部のページを日本語と英語で組む。文章が欠けず、差し込む値も残らない。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotMenuPages, "Riot.Menu.Pages", Flags)
bool FRiotMenuPages::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Slate が動いている"), FSlateApplication::IsInitialized())) { return false; }
	for (const TCHAR* Options : {TEXT("RiotLobby=1?RiotBots=2"), TEXT("RiotBots=3")})
	{
		FMenuRoom Room(Options);
		for (const char* Language : {"ja", "en"})
		{
			URiotUser::Get().Change([Language](riot::UserSettings& User) { User.language = Language; });
			for (int32 Page = static_cast<int32>(ERiotPage::Title); Page <= static_cast<int32>(ERiotPage::Character); ++Page)
			{
				for (int32 Who = 0; Who < (Page == static_cast<int32>(ERiotPage::Character) ? 6 : 1); ++Who)
				{
					Room.Menus().PreviewCharacter(Who);
					TArray<FString> Words;
					Gather(*Room.Menus().Build(static_cast<ERiotPage>(Page)), Words);
					const FString Where = FString::Printf(TEXT("%hs のページ %d"), Language, Page);
					TestTrue(Where + TEXT(" に文章がある"), Words.Num() >= 3);
					for (const FString& Word : Words)
					{
						const bool bJapanese = Word.GetCharArray().ContainsByPredicate([](TCHAR Letter) { return Letter >= 0x3040 && Letter < 0xa000; });
						if (Word.Contains(TEXT("MISSING")) || Word.Contains(TEXT("{")) || (bJapanese && Language[0] == 'e' && Word != TEXT("日本語"))) { AddError(Where + TEXT(": ") + Word); }
					}
				}
			}
		}
	}
	return true;
}

// ページの行き来、キーの割り当て、待合室で選んだ物。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotMenuFlow, "Riot.Menu.Flow", Flags)
bool FRiotMenuFlow::RunTest(const FString& Parameters)
{
	FMenuRoom Room(TEXT("RiotLobby=1?RiotMap=alley?RiotBots=2"));
	URiotMenus& Menus = Room.Menus();
	const auto Is = [&](const TCHAR* What, ERiotPage Page) { TestTrue(What, Menus.GetPage() == Page); };
	Menus.SetBase(ERiotPage::Lobby);
	Menus.Back();
	Is(TEXT("待合室は Esc で閉じない"), ERiotPage::Lobby);
	Menus.Open(ERiotPage::Settings);
	Menus.SetBase(ERiotPage::Lobby);
	Is(TEXT("土台が同じなら、重ねた物は残る"), ERiotPage::Settings);

	URiotUser& User = URiotUser::Get();
	Menus.StartCapture(TEXT("jump"));
	Menus.Capture(EKeys::Escape);
	TestTrue(TEXT("Esc でやめる"), Menus.GetCapturing().IsEmpty() && User.KeyOf("jump") == EKeys::SpaceBar);
	Is(TEXT("やめても設定の画面のまま"), ERiotPage::Settings);
	Menus.StartCapture(TEXT("jump"));
	Menus.Capture(EKeys::MouseScrollUp);
	TestFalse(TEXT("押し続ける操作にホイールは入らず、待ち続ける"), Menus.GetCapturing().IsEmpty());
	Menus.Capture(EKeys::F);
	TestTrue(TEXT("入れ替わる"), User.KeyOf("jump") == EKeys::F && User.KeyOf("interact") == EKeys::SpaceBar && !Menus.GetNote().IsEmpty());
	Menus.StartCapture(TEXT("jump_alt"));
	Menus.Capture(EKeys::MouseScrollDown);
	TestTrue(TEXT("ホイールで跳ぶ"), User.KeyOf("jump_alt") == EKeys::MouseScrollDown);
	Menus.Back();
	Is(TEXT("待合室へ戻る"), ERiotPage::Lobby);

	const FString First = Menus.GetMapName();
	Menus.StepMap(1);
	TestTrue(TEXT("部屋のマップが替わる"), Menus.GetMapName() != First && UTF8_TO_TCHAR(User.GetSettings().map.c_str()) == Menus.GetMapName());
	Menus.StepBots(1);
	TestEqual(TEXT("部屋のボットの数"), static_cast<int32>(Room.Match().Bots), 3);
	TestTrue(TEXT("マップの絵がある"), Menus.GetMapPicture() != nullptr);

	Menus.Open(ERiotPage::Settings);
	Menus.SetBase(ERiotPage::None);
	Is(TEXT("試合が始まると、重ねた物も閉じる"), ERiotPage::None);

	// 音楽: 題名、待合室と結果、試合中で替わり、射撃場では鳴らない。曲は全部ある。
	const FString Title = URiotMusic::Choose(ERiotPage::Versus, false), Lobby = URiotMusic::Choose(ERiotPage::Lobby, true), Fight = URiotMusic::Choose(ERiotPage::Pause, true);
	TestTrue(TEXT("3つの場面で曲が違う"), Title != Lobby && Lobby != Fight && Title != Fight && Lobby == URiotMusic::Choose(ERiotPage::Result, true) && URiotMusic::Choose(ERiotPage::None, false).IsEmpty());
	for (const FString& Name : {Title, Lobby, Fight}) { TestNotNull(*Name, RiotArt::Find<USoundBase>(TEXT("Music"), Name, TEXT("A"), TEXT("Sound"))); }
	return true;
}

// 画面の文字に使う書体が、日本語の形を持っている。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotMenuFont, "Riot.Menu.Font", Flags)
bool FRiotMenuFont::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("書体"), URiotUser::Get().GetFontObject());
	for (const TCHAR* Name : {TEXT("MPLUS1p-Bold.ttf"), TEXT("MPLUS1p-Medium.ttf"), TEXT("OFL.txt")}) { TestTrue(Name, FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Data/fonts") / Name)); }
	return true;
}

// 待合室から始め、終わると待合室へ戻る。試合の間と、版の違う人は断る。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotMatchLobby, "Riot.Match.Lobby", Flags)
bool FRiotMatchLobby::RunTest(const FString& Parameters)
{
	FRoom Room(TEXT("RiotLobby=1?RiotMap=alley?RiotBots=2"));
	const FString Version = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->GetVersion();
	const auto Ask = [&](const FString& Options) {
		FString Answer;
		Room.Mode().PreLogin(Options, TEXT("127.0.0.1"), FUniqueNetIdRepl(), Answer);
		return Answer;
	};
	TestTrue(TEXT("版に数値ファイルの指紋が入る"), Version.Contains(TEXT("-")) && Version.Len() > 6);
	TestEqual(TEXT("同じ版なら入れる"), Ask(TEXT("?RiotVersion=") + Version), FString());
	TestEqual(TEXT("版が違う"), Ask(TEXT("?RiotVersion=0-old")), FString(TEXT("NET_VERSION")));
	TestEqual(TEXT("版を名乗らない"), Ask(TEXT("?Name=x")), FString(TEXT("NET_VERSION")));

	Room.Wait(1.0);
	TestTrue(TEXT("待合室では体がなく、試合も終わらない"), Room.Match().bLobby && !Room.Match().bEnded && Room.Bodies().IsEmpty());
	Room.Mode().SetLobbyMap("rooftop");
	Room.Mode().SetLobbyBots(4);
	Room.Mode().StartMatch();
	TestTrue(TEXT("選んだ数のボットで始まる"), !Room.Match().bLobby && Room.Bodies().Num() == 4);
	TestEqual(TEXT("試合中は断る"), Ask(TEXT("?RiotVersion=") + Version), FString(TEXT("NET_IN_MATCH")));
	Room.Mode().SetLobbyBots(1);
	TestEqual(TEXT("試合中は変えられない"), static_cast<int32>(Room.Match().Bots), 4);
	Room.Mode().PlayAgain();
	TestFalse(TEXT("終わる前には戻れない"), Room.Match().bLobby);
	Room.Wait(3.0);

	Room.Mode().EndMatch();
	Room.Wait(0.5);
	Room.Mode().PlayAgain();
	Room.Wait(0.1);
	TestTrue(TEXT("待合室へ戻ると、体も成績も残らない"), Room.Match().bLobby && !Room.Match().bEnded && Room.Bodies().IsEmpty() && Room.Match().GetRanking().IsEmpty());
	TestEqual(TEXT("また入れる"), Ask(TEXT("?RiotVersion=") + Version), FString());
	Room.Mode().StartMatch();
	Room.Wait(0.5);
	TestEqual(TEXT("2試合目も始まる"), Room.Bodies().Num(), 4);
	return true;
}

// 入れなかった理由を、分かる言葉にする。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotMenuReasons, "Riot.Menu.Reasons", Flags)
bool FRiotMenuReasons::RunTest(const FString& Parameters)
{
	const auto Is = [this](const FText& Got, const char* Key) { TestEqual(UTF8_TO_TCHAR(Key), Got.ToString(), RiotText::Word(Key).ToString()); };
	Is(URiotSession::Explain(ENetworkFailure::PendingConnectionFailure, TEXT("NET_IN_MATCH"), false), "NET_IN_MATCH");
	Is(URiotSession::Explain(ENetworkFailure::OutdatedClient, TEXT("x"), false), "NET_VERSION");
	Is(URiotSession::Explain(ENetworkFailure::ConnectionTimeout, TEXT("x"), false), "NET_FAILED");
	Is(URiotSession::Explain(ENetworkFailure::ConnectionLost, TEXT("x"), true), "NET_LOST");
	Is(URiotSession::Explain(ENetworkFailure::NetDriverListenFailure, TEXT("x"), false), "NET_HOST_FAILED");
	return true;
}

#endif
