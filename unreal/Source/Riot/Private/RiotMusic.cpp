#include "RiotMusic.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "RiotArt.h"
#include "RiotDataSubsystem.h"
#include "RiotMatch.h"
#include "RiotMenus.h"
#include "RiotUser.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogRiotMusic, Log, All);

void URiotMusic::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!IsRunningDedicatedServer() && !FApp::IsUnattended())
	{
		Ticking = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &URiotMusic::Tick));
	}
}

void URiotMusic::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(Ticking);
	for (const auto& [Name, Player] : Players)
	{
		if (Player) { Player->Stop(); }
	}
	Players.Reset();
	Super::Deinitialize();
}

FString URiotMusic::Choose(ERiotPage Base, bool bMatch)
{
	const riot::MusicSettings& Music = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().music;
	switch (Base)
	{
	case ERiotPage::Title:
	case ERiotPage::Versus: return UTF8_TO_TCHAR(Music.title.c_str());
	case ERiotPage::Lobby:
	case ERiotPage::Result: return UTF8_TO_TCHAR(Music.explore.c_str());
	default: return bMatch ? FString(UTF8_TO_TCHAR(Music.combat.c_str())) : FString();
	}
}

bool URiotMusic::Tick(float DeltaTime)
{
	const ULocalPlayer* Player = GetGameInstance()->GetFirstGamePlayer();
	const URiotMenus* Menus = Player ? Player->GetSubsystem<URiotMenus>() : nullptr;
	UWorld* World = GetWorld();
	if (!Menus || !World || !World->HasBegunPlay()) { return true; }
	const ARiotGameState* Match = Menus->GetMatch();
	const FString Wanted = Choose(Menus->GetBase(), Match && !Match->bRange);
	const riot::MusicSettings& Music = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().music;
	if (!Wanted.IsEmpty() && !Players.Contains(Wanted))
	{
		USoundBase* Sound = RiotArt::Find<USoundBase>(TEXT("Music"), Wanted, TEXT("A"), TEXT("Sound"));
		UAudioComponent* Made = Sound ? UGameplayStatics::CreateSound2D(World, Sound, 1.0f, 1.0f, 0.0f, nullptr, true, false) : nullptr;
		if (Made) { Made->bIsUISound = true; }
		// 曲がなくても入れておき、毎回は探さない。
		Players.Add(Wanted, Made);
	}
	const float Volume = static_cast<float>(Music.volume * URiotUser::Get().GetSettings().music_volume);
	for (const auto& [Name, Sounding] : Players)
	{
		if (!Sounding) { continue; }
		float& Share = Tracks.FindOrAdd(Name).Share;
		Share = FMath::FInterpConstantTo(Share, Name == Wanted ? 1.0f : 0.0f, DeltaTime, 1.0f / FMath::Max(static_cast<float>(Music.fade_time), 0.01f));
		// 2曲の大きさの合計が、途中でへこまないようにする。
		const float Loud = Volume * FMath::Sin(Share * UE_HALF_PI);
		if (Loud <= 0.0f)
		{
			if (Sounding->IsPlaying()) { Sounding->Stop(); }
			continue;
		}
		Sounding->SetVolumeMultiplier(Loud);
		if (!Sounding->IsPlaying())
		{
			UE_LOG(LogRiotMusic, Log, TEXT("%s を鳴らす"), *Name);
			Sounding->Play();
		}
	}
	return true;
}
