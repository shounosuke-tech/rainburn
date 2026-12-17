#include "RiotMatch.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "RiotHUD.h"
#include "RiotUser.h"

ARiotPlayerState::ARiotPlayerState()
{
	// 既定は1秒に1回。得点と復活までの時間は、すぐに見せる。
	SetNetUpdateFrequency(10.0f);
}

FText ARiotPlayerState::GetShownName(const APlayerState* Viewer) const
{
	if (this == Viewer)
	{
		return RiotText::Word("VERSUS_YOU");
	}
	return RiotText::Word(IsABot() ? "VERSUS_BOT" : "VERSUS_PLAYER", {{TEXT("n"), IsABot() ? Seat : Seat + 1}});
}

void ARiotPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARiotPlayerState, Seat);
	DOREPLIFETIME(ARiotPlayerState, Points);
	DOREPLIFETIME(ARiotPlayerState, Character);
	DOREPLIFETIME(ARiotPlayerState, RespawnAt);
	DOREPLIFETIME(ARiotPlayerState, DownedBy);
}

TArray<const ARiotPlayerState*> ARiotGameState::GetRanking() const
{
	TArray<const ARiotPlayerState*> Found;
	for (const APlayerState* Item : PlayerArray)
	{
		const ARiotPlayerState* Player = Cast<ARiotPlayerState>(Item);
		if (Player && Player->Seat >= 0) { Found.Add(Player); }
	}
	Found.Sort([](const ARiotPlayerState& A, const ARiotPlayerState& B) { return A.Points != B.Points ? A.Points > B.Points : A.Seat < B.Seat; });
	return Found;
}

int32 ARiotGameState::GetRank(const ARiotPlayerState& Player) const
{
	int32 Rank = 1;
	for (const ARiotPlayerState* Other : GetRanking()) { Rank += Other->Points > Player.Points; }
	return Rank;
}

void ARiotGameState::MulticastDowned_Implementation(ARiotPlayerState* Killer, ARiotPlayerState* Victim)
{
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	if (Viewer && Viewer->IsLocalController() && Killer && Victim && Killer != Victim && Viewer->PlayerState == Killer)
	{
		if (ARiotHUD* Hud = Cast<ARiotHUD>(Viewer->GetHUD())) { Hud->ShowDowned(Victim->GetShownName(Viewer->PlayerState)); }
	}
}

void ARiotGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARiotGameState, EndsAt);
	DOREPLIFETIME(ARiotGameState, bEnded);
	DOREPLIFETIME(ARiotGameState, bLobby);
	DOREPLIFETIME(ARiotGameState, Bots);
	DOREPLIFETIME(ARiotGameState, bRange);
}
