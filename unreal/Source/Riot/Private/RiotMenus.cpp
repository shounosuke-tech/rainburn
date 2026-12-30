#include "RiotMenus.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "RiotCore/MapLayout.h"
#include "RiotDataSubsystem.h"
#include "RiotGameMode.h"
#include "RiotMapActor.h"
#include "RiotMatch.h"
#include "RiotPlayerController.h"
#include "RiotSession.h"
#include "RiotUser.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SWidget.h"
#include <algorithm>

namespace
{
const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
int32 Wrap(int32 Value, int32 Count) { return (Value % Count + Count) % Count; }
} // namespace

void URiotMenus::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SettingsChanged = URiotUser::Get().OnChanged.AddUObject(this, &URiotMenus::OnSettingsChanged);
	Leaving = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &URiotMenus::Reset);
}

void URiotMenus::Deinitialize()
{
	if (GEngine && GEngine->GetEngineSubsystem<URiotUser>()) { URiotUser::Get().OnChanged.Remove(SettingsChanged); }
	FCoreUObjectDelegates::PreLoadMap.Remove(Leaving);
	Hide();
	Super::Deinitialize();
}

URiotSession* URiotMenus::GetSession() const { return GetLocalPlayer()->GetGameInstance()->GetSubsystem<URiotSession>(); }
ARiotGameState* URiotMenus::GetMatch() const { return GetWorld() ? GetWorld()->GetGameState<ARiotGameState>() : nullptr; }
ARiotGameMode* URiotMenus::GetRoom() const { return GetWorld() ? GetWorld()->GetAuthGameMode<ARiotGameMode>() : nullptr; }
ARiotPlayerController* URiotMenus::GetPlayer() const { return Cast<ARiotPlayerController>(GetLocalPlayer()->GetPlayerController(GetWorld())); }
bool URiotMenus::IsOnline() const { return GetWorld() && GetWorld()->GetNetMode() != NM_Standalone; }

void URiotMenus::SetBase(ERiotPage Page)
{
	const bool bSame = Pages.IsEmpty() ? Page == ERiotPage::None : Pages[0] == Page || (Page == ERiotPage::None && Pages[0] == ERiotPage::Pause) || (Page == ERiotPage::Title && Pages[0] == ERiotPage::Versus);
	if (bSame && !bFresh) { return; }
	bFresh = false;
	Pages.Reset();
	Previewed = -1;
	Capturing.Reset();
	if (Page != ERiotPage::None) { Pages.Add(Page); }
	Show();
}

void URiotMenus::Reset(const FString& Map)
{
	Hide();
	Pages.Reset();
	Capturing.Reset();
	bFresh = true;
}

void URiotMenus::Open(ERiotPage Page)
{
	if (Page == ERiotPage::Pause && !IsOnline()) { UGameplayStatics::SetGamePaused(GetWorld(), true); }
	if (Page == ERiotPage::Character) { Previewed = URiotUser::Get().GetCharacter(); }
	Note = FText::GetEmpty();
	Pages.Add(Page);
	Show();
}

void URiotMenus::Back()
{
	if (!Capturing.IsEmpty())
	{
		Capturing.Reset();
		Rebuild();
		return;
	}
	const ERiotPage Page = GetPage();
	if (Page == ERiotPage::None || Page == ERiotPage::Title || Page == ERiotPage::Result || Page == ERiotPage::Lobby) { return; }
	if (Page == ERiotPage::Pause) { UGameplayStatics::SetGamePaused(GetWorld(), false); }
	if (Page == ERiotPage::Character) { Previewed = -1; }
	Pages.Pop();
	// 題名画面を飛ばして、始め方の画面から開いたとき
	if (Page == ERiotPage::Versus && Pages.IsEmpty()) { Pages.Add(ERiotPage::Title); }
	Show();
}

void URiotMenus::Rebuild()
{
	if (!Pages.IsEmpty()) { Show(); }
}

void URiotMenus::OnSettingsChanged() { Rebuild(); }

void URiotMenus::Hide()
{
	if (Shown && Screen.IsValid()) { Screen->RemoveViewportWidgetContent(Shown.ToSharedRef()); }
	Shown.Reset();
	Screen.Reset();
}

void URiotMenus::Show()
{
	Hide();
	APlayerController* Player = GetLocalPlayer()->GetPlayerController(GetWorld());
	UGameViewportClient* Client = GetLocalPlayer()->ViewportClient;
	if (!Player) { return; }
	if (Pages.IsEmpty())
	{
		// 入力の向きを変えると窓の注目が移り、押しているキーが離される。メニューの後でなければ触らない。
		if (!bTookInput) { return; }
		bTookInput = false;
		Player->SetInputMode(FInputModeGameOnly());
		Player->SetShowMouseCursor(false);
		return;
	}
	if (!Client || !FSlateApplication::IsInitialized()) { return; }
	Shown = Build(Pages.Last());
	bTookInput = true;
	Screen = Client;
	Client->AddViewportWidgetContent(Shown.ToSharedRef(), 10);
	Player->FlushPressedKeys();
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Shown);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->SetInputMode(Mode);
	Player->SetShowMouseCursor(true);
}

int32 URiotMenus::GetShownCharacter() const { return Previewed >= 0 ? Previewed : URiotUser::Get().GetCharacter(); }

TArray<int32> URiotMenus::CharacterOrder()
{
	const std::vector<std::string>& Names = Data().versus.characters;
	TArray<int32> Order;
	for (const riot::ClassSettings& Role : Data().classes)
	{
		for (int32 i = 0; i < static_cast<int32>(Names.size()); ++i)
		{
			if (std::find(Role.members.begin(), Role.members.end(), Names[static_cast<size_t>(i)]) != Role.members.end()) { Order.Add(i); }
		}
	}
	return Order;
}

int32 URiotMenus::NextCharacter(int32 Index, int32 Way)
{
	const TArray<int32> Order = CharacterOrder();
	return Order[Wrap(Order.Find(Index) + Way, Order.Num())];
}

void URiotMenus::PreviewCharacter(int32 Index)
{
	Previewed = Wrap(Index, static_cast<int32>(Data().versus.characters.size()));
	Rebuild();
}

void URiotMenus::ChooseCharacter(int32 Index)
{
	URiotUser::Get().Change([Index](riot::UserSettings& User) { User.character = Data().versus.characters[static_cast<size_t>(Index)]; });
	if (ARiotPlayerController* Player = GetPlayer()) { Player->ServerChooseCharacter(static_cast<uint8>(Index)); }
}

void URiotMenus::StepCharacter(int32 Amount) { ChooseCharacter(NextCharacter(URiotUser::Get().GetCharacter(), Amount)); }

FString URiotMenus::GetMapName() const
{
	if (GetMatch())
	{
		for (const ARiotMapActor* Item : TActorRange<ARiotMapActor>(GetWorld())) { if (!Item->GetMapName().IsNone()) { return Item->GetMapName().ToString(); } }
	}
	const std::vector<std::string>& Names = Data().versus.maps;
	const std::string& Wanted = URiotUser::Get().GetSettings().map;
	return UTF8_TO_TCHAR((std::find(Names.begin(), Names.end(), Wanted) == Names.end() ? Names.front() : Wanted).c_str());
}

int32 URiotMenus::GetBots() const { return GetMatch() ? GetMatch()->Bots : URiotUser::Get().GetSettings().bots; }

void URiotMenus::StepMap(int32 Amount)
{
	const std::vector<std::string>& Names = Data().versus.maps;
	const int32 Now = static_cast<int32>(std::find(Names.begin(), Names.end(), std::string(TCHAR_TO_UTF8(*GetMapName()))) - Names.begin());
	const std::string& Name = Names[static_cast<size_t>(Wrap(Now + Amount, static_cast<int32>(Names.size())))];
	if (ARiotGameMode* Room = GetRoom()) { Room->SetLobbyMap(Name.c_str()); }
	URiotUser::Get().Change([&Name](riot::UserSettings& User) { User.map = Name; });
}

void URiotMenus::StepBots(int32 Amount)
{
	const int32 Count = Wrap(GetBots() + Amount, Data().net.max_players);
	if (ARiotGameMode* Room = GetRoom()) { Room->SetLobbyBots(Count); }
	URiotUser::Get().Change([Count](riot::UserSettings& User) { User.bots = Count; });
}

void URiotMenus::Start()
{
	if (ARiotGameMode* Room = GetRoom()) { Room->StartMatch(); }
}

void URiotMenus::PlayAgain()
{
	if (ARiotGameMode* Room = GetRoom()) { Room->PlayAgain(); }
}

void URiotMenus::StartCapture(const FString& Action)
{
	Capturing = Action;
	Note = FText::GetEmpty();
	Rebuild();
}

void URiotMenus::Capture(const FKey& Key)
{
	if (Capturing.IsEmpty()) { return; }
	if (Key == EKeys::Escape)
	{
		Back();
		return;
	}
	const std::string Action = TCHAR_TO_UTF8(*Capturing), Name = TCHAR_TO_UTF8(*Key.ToString());
	// 使えないキーなら、待ち続ける。
	if (!URiotUser::IsUsable(Key) || !riot::UserSettings::can_bind(Action, Name)) { return; }
	Capturing.Reset();
	URiotUser::Get().Change([&](riot::UserSettings& User) {
		const FString Swapped = UTF8_TO_TCHAR(User.bind(Action, Name).c_str());
		Note = Swapped.IsEmpty() ? FText::GetEmpty() : RiotText::Word("SETTINGS_SWAPPED", {{TEXT("action"), RiotText::Word(TEXT("ACTION_") + Swapped.ToUpper())}});
	});
}

const FSlateBrush* URiotMenus::GetMapPicture()
{
	const FString Name = GetMapName();
	if (const TSharedPtr<FSlateBrush>* Found = MapBrushes.Find(Name)) { return Found->Get(); }
	riot::MapData Map;
	if (!ARiotMapActor::LoadMap(*Name, Map)) { return nullptr; }
	const riot::MapLayout Layout(Map, 0.25, false);
	UTexture2D* Picture = UTexture2D::CreateTransient(Layout.depth, Layout.width, PF_B8G8R8A8);
	FColor* Pixels = static_cast<FColor*>(Picture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 X = 0; X < Layout.width; ++X)
	{
		for (int32 Y = 0; Y < Layout.depth; ++Y)
		{
			double Top = -100.0;
			for (const riot::MapLayout::Span& Span : Layout.column(X, Y))
			{
				// 屋根の裏ではなく、人の立つ高さより少し上までの物で描く。
				if (Span.bottom < 5.0) { Top = FMath::Max(Top, Span.top); }
			}
			const FLinearColor Low(FColor(0x2b, 0x24, 0x40)), High(FColor(0xb0, 0xac, 0xd0));
			// 上が奥 (X の大きい方)
			Pixels[(Layout.width - 1 - X) * Layout.depth + Y] = Top < -50.0 ? FColor(0, 0, 0, 0) : FMath::Lerp(Low, High, static_cast<float>(FMath::Clamp(Top / 6.0, 0.0, 1.0))).ToFColor(true);
		}
	}
	Picture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Picture->UpdateResource();
	MapPictures.Add(Name, Picture);
	const TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
	Brush->SetResourceObject(Picture);
	Brush->ImageSize = FVector2D(Layout.depth, Layout.width);
	MapBrushes.Add(Name, Brush);
	return Brush.Get();
}
