#include "RiotDataSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogRiotData, Log, All);

namespace
{
// 通信で送る物を変えたら上げる。数値ファイルの違いは、自動で別の版になる。
constexpr int32 NetVersion = 3;

void ReadInto(std::map<std::string, std::string>& Files, const std::string& Name)
{
	TArray<uint8> Bytes;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / UTF8_TO_TCHAR(Name.c_str());
	if (FFileHelper::LoadFileToArray(Bytes, *Path)) { Files[Name] = std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())); }
}
} // namespace

void URiotDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TArray<FString> Errors;
	if (!LoadFromContent(Data, Errors))
	{
		for (const FString& Error : Errors)
		{
			UE_LOG(LogRiotData, Error, TEXT("%s"), *Error);
		}
		// 数値が欠けたまま動くと原因が分かりにくいので、ここで止める。
		UE_LOG(LogRiotData, Fatal, TEXT("Content/Data の数値を読めない (%d 件)"), Errors.Num());
	}
	std::map<std::string, std::string> Files;
	for (const std::string& Name : riot::game_data_files()) { ReadInto(Files, Name); }
	for (const std::string& Name : Data.versus.maps) { ReadInto(Files, "maps/" + Name + ".json"); }
	Version = FString::Printf(TEXT("%d-%s"), NetVersion, UTF8_TO_TCHAR(riot::data_fingerprint(Files).c_str()));
}

bool URiotDataSubsystem::LoadFromContent(riot::GameData& OutData, TArray<FString>& OutErrors)
{
	std::map<std::string, std::string> Files;
	for (const std::string& Name : riot::game_data_files()) { ReadInto(Files, Name); }
	std::vector<std::string> Errors;
	OutData = riot::load_game_data(Files, Errors);
	for (const std::string& Error : Errors)
	{
		OutErrors.Add(UTF8_TO_TCHAR(Error.c_str()));
	}
	return Errors.empty();
}
