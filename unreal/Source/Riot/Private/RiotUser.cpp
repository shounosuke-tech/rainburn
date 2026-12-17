#include "RiotUser.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/StringTableRegistry.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RiotDataSubsystem.h"
#include <algorithm>

URiotUser& URiotUser::Get() { return *GEngine->GetEngineSubsystem<URiotUser>(); }

void URiotUser::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<URiotDataSubsystem>();
	if (!FApp::IsUnattended() && !IsRunningCommandlet())
	{
		Path = FPaths::ProjectSavedDir() / TEXT("user.json");
		TArray<uint8> Bytes;
		if (FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent)) { Settings = riot::UserSettings::from_json({reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())}); }
	}
	// 知らないキーの名前は、初期設定に戻す。
	for (const riot::UserSettings::Action& Action : riot::UserSettings::actions())
	{
		std::string& Key = Settings.keys[Action.name];
		if (!Key.empty() && !IsUsable(FKey(Key.c_str()))) { Key = Action.default_key; }
	}
	LoadTexts();
	if (IsRunningDedicatedServer()) { return; }
	const FString Folder = FPaths::ProjectContentDir() / TEXT("Data/fonts");
	Font = NewObject<UFont>(this);
	Font->FontCacheType = EFontCacheType::Runtime;
	FTypeface& Faces = Font->GetMutableInternalCompositeFont().DefaultTypeface;
	Faces.AppendFont("Bold", Folder / TEXT("MPLUS1p-Bold.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	Faces.AppendFont("Medium", Folder / TEXT("MPLUS1p-Medium.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
}

void URiotUser::Deinitialize()
{
	FStringTableRegistry::Get().UnregisterStringTable("Ui");
	Super::Deinitialize();
}

void URiotUser::Change(TFunctionRef<void(riot::UserSettings&)> Do)
{
	Do(Settings);
	LoadTexts();
	if (!Path.IsEmpty())
	{
		const std::string Text = Settings.to_json();
		if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Text.data()), static_cast<int32>(Text.size())), *Path)) { UE_LOG(LogTemp, Warning, TEXT("Riot: 設定を保存できない: %s"), *Path); }
	}
	OnChanged.Broadcast();
}

bool URiotUser::IsJapanese() const
{
	return Settings.language.empty() ? FInternationalization::Get().GetDefaultLanguage()->GetTwoLetterISOLanguageName() == TEXT("ja") : Settings.language == "ja";
}

void URiotUser::LoadTexts()
{
	// 自動テストでは、PC の言語によらず日本語にする。
	const FString Wanted = IsJapanese() || (Path.IsEmpty() && Settings.language.empty()) ? TEXT("ja") : TEXT("en");
	if (Language == Wanted) { return; }
	Language = Wanted;
	FStringTableRegistry::Get().UnregisterStringTable("Ui");
	FStringTableRegistry::Get().Internal_LocTableFromFile("Ui", TEXT("Ui"), FString::Printf(TEXT("Data/text/ui_%s.csv"), *Language), FPaths::ProjectContentDir());
}

FKey URiotUser::KeyOf(const char* Action) const
{
	const std::string& Key = Settings.key_of(Action);
	return Key.empty() ? EKeys::Invalid : FKey(Key.c_str());
}

FText URiotUser::KeyText(const char* Action) const { return NameOf(KeyOf(Action)); }

FText URiotUser::NameOf(const FKey& Key)
{
	static const TPair<FKey, const char*> Mouse[] = {{EKeys::LeftMouseButton, "MOUSE_LEFT"}, {EKeys::RightMouseButton, "MOUSE_RIGHT"}, {EKeys::MiddleMouseButton, "MOUSE_MIDDLE"},
		{EKeys::ThumbMouseButton, "MOUSE_4"}, {EKeys::ThumbMouseButton2, "MOUSE_5"}, {EKeys::MouseScrollUp, "WHEEL_UP"}, {EKeys::MouseScrollDown, "WHEEL_DOWN"}};
	for (const auto& [Item, Text] : Mouse)
	{
		if (Item == Key) { return RiotText::Word(Text); }
	}
	// エンジンの訳は、書き出したゲームに入らない。どこでも同じになるよう、元の名前 (Left Shift など) を出す。
	const FText Name = Key.GetDisplayName(false);
	const FString* Source = FTextInspector::GetSourceString(Name);
	return !Key.IsValid() ? INVTEXT("-") : Source ? FText::AsCultureInvariant(*Source) : Name;
}

bool URiotUser::IsUsable(const FKey& Key)
{
	return Key.IsValid() && Key.IsBindableInBlueprints() && !Key.IsGamepadKey() && !Key.IsTouch() && !Key.IsAnalog();
}

int32 URiotUser::GetCharacter() const
{
	const std::vector<std::string>& Names = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.characters;
	const auto Found = std::find(Names.begin(), Names.end(), Settings.character);
	return Found == Names.end() ? 0 : static_cast<int32>(Found - Names.begin());
}

FSlateFontInfo URiotUser::GetFont(int32 Size, bool bBold) const { return FSlateFontInfo(Font, static_cast<float>(Size), bBold ? "Bold" : "Medium"); }

FText RiotText::Word(const FString& Key) { return FText::FromStringTable("Ui", Key); }

FText RiotText::Word(const FString& Key, std::initializer_list<TPair<const TCHAR*, FFormatArgumentValue>> Values)
{
	FFormatNamedArguments Arguments;
	for (const auto& [Name, Value] : Values) { Arguments.Add(Name, Value); }
	return FText::Format(Word(Key), Arguments);
}

FString URiotLocalPlayer::GetGameLoginOptions() const
{
	std::string Character = URiotUser::Get().GetSettings().character;
#if !UE_BUILD_SHIPPING
	// dev.ps1 の RIOT_CHARACTER。同じ名前の頼みは後の物が勝つので、ここで譲る。
	if (FString Wanted; FParse::Value(FCommandLine::Get(), TEXT("?RiotCharacter="), Wanted)) { Character = TCHAR_TO_UTF8(*Wanted); }
#endif
	return FString::Printf(TEXT("RiotVersion=%s?RiotCharacter=%s"), *GEngine->GetEngineSubsystem<URiotDataSubsystem>()->GetVersion(), UTF8_TO_TCHAR(Character.c_str()));
}
