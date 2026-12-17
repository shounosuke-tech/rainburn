#pragma once
#include "CoreMinimal.h"
#include "RiotCore/Settings.h"
#include "Subsystems/EngineSubsystem.h"
#include "RiotDataSubsystem.generated.h"

// Content/Data/*.json の数値を持つ。起動時に1回読む。
UCLASS()
class RIOT_API URiotDataSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const riot::GameData& Get() const { return Data; }
	// 通信の決まりと数値ファイルの中身を表す文字列。違う相手とは遊べない。
	const FString& GetVersion() const { return Version; }

	// Content/Data を読む。誤りがあれば OutErrors に入れて false を返す。
	static bool LoadFromContent(riot::GameData& OutData, TArray<FString>& OutErrors);

private:
	riot::GameData Data;
	FString Version;
};
