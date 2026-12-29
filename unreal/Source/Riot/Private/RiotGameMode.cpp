#include "RiotGameMode.h"
#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "RiotBodyComponent.h"
#include "RiotArtStage.h"
#include "RiotBotController.h"
#include "RiotCharacter.h"
#include "RiotCore/MoveState.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"
#include "RiotHUD.h"
#include "RiotMapActor.h"
#include "RiotMatch.h"
#include "RiotMovementComponent.h"
#include "RiotPickup.h"
#include "RiotPlayerController.h"
#include "RiotSession.h"
#include "RiotTarget.h"
#include "RiotUnits.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"
#include <algorithm>

namespace
{
// 体の中心の、床からの高さ (m)。少し浮かせて置く
constexpr double CenterHeight = riot::motion::StandHeight * 0.5 + 0.05;
// 的を置く距離 (m) と、歩く速さ (m/s。0 なら立ったまま)
constexpr TPair<double, double> TargetPlan[] = {{5.0, 0.0}, {9.0, 0.0}, {12.0, 2.5}, {16.0, 5.0}, {22.0, 0.0}};
// 的を置く場所の探し方: 距離に掛ける値と、歩く向きを真横からずらす角度 (度)
constexpr TPair<double, double> Passes[] = {{1.0, 0.0}, {0.85, 0.0}, {0.7, 0.0}, {1.0, 45.0}, {1.0, -45.0}, {0.8, 45.0}, {0.8, -45.0}, {1.0, 75.0}, {1.0, -75.0}, {0.7, 75.0}, {0.7, -75.0}};
// ボットの数。テストが 0 にする。-1 なら URL か versus.json の値
TAutoConsoleVariable<int32> BotsOverride(TEXT("riot.Bots"), -1, TEXT("ボットの数 (次の起動から)。-1 なら設定の値"));
// 待合室から始めるか。通信のテストは URL を渡せないので、これで決める
TAutoConsoleVariable<int32> LobbyOverride(TEXT("riot.Lobby"), 0, TEXT("1 なら待合室から始める (次の起動から)"));

const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
} // namespace

ARiotGameMode::ARiotGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ARiotCharacter::StaticClass();
	PlayerControllerClass = ARiotPlayerController::StaticClass();
	PlayerStateClass = ARiotPlayerState::StaticClass();
	GameStateClass = ARiotGameState::StaticClass();
	HUDClass = ARiotHUD::StaticClass();
}

void ARiotGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
#if !UE_BUILD_SHIPPING
	const FString Show = UGameplayStatics::ParseOption(Options, TEXT("RiotShow"));
	if (!Show.IsEmpty())
	{
		GetWorld()->SpawnActor<ARiotArtStage>()->Show(Show);
		return;
	}
#endif
	const FString Choice = UGameplayStatics::ParseOption(Options, TEXT("RiotMap"));
	UseMap(Choice.IsEmpty() ? FName("alley") : FName(*Choice));
	bHasLobby = UGameplayStatics::GetIntOption(Options, TEXT("RiotLobby"), LobbyOverride.GetValueOnGameThread()) != 0;
#if !UE_BUILD_SHIPPING
	const FString View = UGameplayStatics::ParseOption(Options, TEXT("RiotView"));
	if (!View.IsEmpty()) { GetWorld()->SpawnActor<ARiotArtStage>()->Watch(View, UGameplayStatics::GetIntOption(Options, TEXT("RiotCrowd"), 0)); }
#endif
	bTargets = UGameplayStatics::GetIntOption(Options, TEXT("RiotTargets"), 0) != 0;
	const int32 Wanted = BotsOverride.GetValueOnGameThread() >= 0 ? BotsOverride.GetValueOnGameThread() : UGameplayStatics::GetIntOption(Options, TEXT("RiotBots"), Data().versus.bot_count);
	BotCount = bTargets || !Grid ? 0 : FMath::Clamp(Wanted, 0, Data().net.max_players - 1);
	Rules.Emplace(Data().versus);
	Floor.Emplace(Data());
}

bool ARiotGameMode::UseMap(FName Name)
{
	riot::MapData Loaded;
	if (!ARiotMapActor::LoadMap(Name, Loaded)) { return false; }
	Map = MoveTemp(Loaded);
	if (Place) { Place->Destroy(); }
	Place = GetWorld()->SpawnActor<ARiotMapActor>();
	Place->SetMap(Name);
	Grid = MakeUnique<riot::NavGrid>(Map, Data().player.max_step_height);
	return true;
}

void ARiotGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty()) { return; }
	// 断る理由は、画面の文章のキーで返す (URiotSession が読む)。
	if (UGameplayStatics::ParseOption(Options, TEXT("RiotVersion")) != GEngine->GetEngineSubsystem<URiotDataSubsystem>()->GetVersion()) { ErrorMessage = TEXT("NET_VERSION"); }
	else if (bHasLobby && bStarted) { ErrorMessage = TEXT("NET_IN_MATCH"); }
	else if (CountPeople() >= Data().net.max_players) { ErrorMessage = TEXT("NET_FULL"); }
}

int32 ARiotGameMode::CountPeople() const
{
	int32 Count = 0;
	for (const AController* Player : Seats) { Count += Player && !Player->IsA<ARiotBotController>(); }
	return Count;
}

void ARiotGameMode::SeatPeople()
{
	TArray<TObjectPtr<AController>> People;
	for (AController* Player : Seats)
	{
		if (!Player) { continue; }
		const bool bBot = Player->IsA<ARiotBotController>();
		APawn* Body = Player->GetPawn();
		Player->UnPossess();
		if (Body) { Body->Destroy(); }
		if (bBot) { Player->Destroy(); }
		else { StateOf(Player)->Seat = People.Add(Player); }
	}
	Seats = MoveTemp(People);
	Rules.Emplace(Data().versus);
	for (int32 Seat = 0; Seat < Seats.Num(); ++Seat)
	{
		Rules->add_player();
		SetPoints(Seat);
	}
}

void ARiotGameMode::OpenLobby()
{
	bStarted = false;
	SeatPeople();
	for (ARiotDeployable* Thing : TActorRange<ARiotDeployable>(GetWorld())) { Thing->Destroy(); }
	GetWorld()->GetSubsystem<URiotWorld>()->ClearFlying();
	for (const auto& [Id, Item] : Pickups) { if (Item) { Item->Destroy(); } }
	Pickups.Reset();
	GetMatch()->bEnded = false;
	GetMatch()->bLobby = true;
	GetMatch()->ForceNetUpdate();
	if (URiotSession* Session = GetGameInstance()->GetSubsystem<URiotSession>()) { Session->SetOpen(true); }
}

void ARiotGameMode::SetLobbyMap(FName Name)
{
	if (GetMatch()->bLobby) { UseMap(Name); }
}

void ARiotGameMode::SetLobbyBots(int32 Count)
{
	if (GetMatch()->bLobby) { GetMatch()->Bots = static_cast<uint8>(FMath::Clamp(Count, 0, Data().net.max_players - 1)); }
}

void ARiotGameMode::StartMatch()
{
	if (!GetMatch()->bLobby || Map.spawns.empty()) { return; }
	// 待合室で抜けた人の空いた席を詰める。
	SeatPeople();
	GetMatch()->bLobby = false;
	bStarted = true;
	for (AController* Player : Seats) { RestartPlayer(Player); }
	BotCount = GetMatch()->Bots;
	FillWithBots();
	BeginMatch();
	if (URiotSession* Session = GetGameInstance()->GetSubsystem<URiotSession>()) { Session->SetOpen(false); }
}

void ARiotGameMode::PlayAgain()
{
	if (!GetMatch()->bEnded) { return; }
	if (bHasLobby) { OpenLobby(); }
	else { BeginMatch(); }
}

ARiotGameState* ARiotGameMode::GetMatch() const { return GetGameState<ARiotGameState>(); }

ARiotPlayerState* ARiotGameMode::StateOf(const AController* Controller) { return Controller ? Controller->GetPlayerState<ARiotPlayerState>() : nullptr; }

int32 ARiotGameMode::RandomCharacter() { return FMath::RandHelper(static_cast<int32>(Data().versus.characters.size())); }

FString ARiotGameMode::InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	const std::vector<std::string>& Names = Data().versus.characters;
	const FString Wanted = UGameplayStatics::ParseOption(Options, TEXT("RiotCharacter"));
	const int32 Found = static_cast<int32>(std::find(Names.begin(), Names.end(), TCHAR_TO_UTF8(*Wanted)) - Names.begin());
	if (ARiotPlayerState* State = StateOf(NewPlayer); State && Found < static_cast<int32>(Names.size())) { State->Character = static_cast<uint8>(Found); }
	return Super::InitNewPlayer(NewPlayer, UniqueId, Options, Portal);
}

void ARiotGameMode::ChooseCharacter(AController* Player, int32 Index)
{
	if (ARiotPlayerState* State = StateOf(Player)) { State->Character = static_cast<uint8>(Index); }
	if (ARiotCharacter* Body = Player ? Cast<ARiotCharacter>(Player->GetPawn()) : nullptr) { Body->SetCharacter(Index); }
}

void ARiotGameMode::StartPlay()
{
	Super::StartPlay();
	if (Map.spawns.empty())
	{
		return;
	}
	if (bHasLobby)
	{
		GetMatch()->Bots = static_cast<uint8>(BotCount);
		OpenLobby();
		return;
	}
	bStarted = true;
	FillWithBots();
	BeginMatch();
	if (bTargets)
	{
		PlaceTargets(RiotUnits::ToUnreal(Map.spawns.front().pos), FMath::RadiansToDegrees(Map.spawns.front().yaw));
	}
}

void ARiotGameMode::FillWithBots()
{
	while (Seats.Num() < Data().net.max_players && BotCount > 0)
	{
		--BotCount;
		const int32 Seat = Rules->add_player();
		Seats.Add(nullptr);
		AddBot(Seat);
		RestartPlayer(Seats[Seat]);
	}
}

void ARiotGameMode::BeginMatch()
{
	Rules.Emplace(Data().versus);
	GetMatch()->bEnded = false;
	GetMatch()->bRange = bTargets;
	GetMatch()->EndsAt = GetWorld()->GetTimeSeconds() + Data().versus.time_limit;
	Floor->reset(Map);
	for (int32 Seat = 0; Seat < Seats.Num(); ++Seat) { Rules->add_player(); }
	// 前の試合の体を先に数えないよう、全員を倒れたことにしてから、1人ずつ離して置く。
	for (const AController* Player : Seats)
	{
		if (const ARiotCharacter* Body = Player ? Cast<ARiotCharacter>(Player->GetPawn()) : nullptr) { Body->GetBody()->KnockOut(); }
	}
	for (ARiotDeployable* Thing : TActorRange<ARiotDeployable>(GetWorld())) { Thing->Destroy(); }
	GetWorld()->GetSubsystem<URiotWorld>()->ClearFlying();
	for (int32 Seat = 0; Seat < Seats.Num(); ++Seat)
	{
		SetPoints(Seat);
		// ボットのキャラクターは試合ごとに替える。同じ物を選び直しても、技は最初の状態に戻る。
		if (const ARiotPlayerState* State = StateOf(Seats[Seat])) { ChooseCharacter(Seats[Seat], State->IsABot() ? RandomCharacter() : State->Character); }
		// 体力が戻ると「生きている」に数えられるので、置く前にもう一度倒しておく。
		if (const ARiotCharacter* Body = Seats[Seat] ? Cast<ARiotCharacter>(Seats[Seat]->GetPawn()) : nullptr) { Body->GetBody()->KnockOut(); }
		Respawn(Seat);
	}
	ShowFloor();
}

void ARiotGameMode::EndMatch()
{
	if (GetMatch()->bEnded)
	{
		return;
	}
	GetMatch()->bEnded = true;
	GetMatch()->ForceNetUpdate();
	for (const ARiotPlayerState* Player : GetMatch()->GetRanking())
	{
		UE_LOG(LogTemp, Display, TEXT("RiotMatch: %d位 席%d %s %d 点"), GetMatch()->GetRank(*Player), Player->Seat, Player->IsABot() ? TEXT("ボット") : TEXT("人"), Player->Points);
	}
}

int32 ARiotGameMode::TakeSeat(AController* Player)
{
	int32 Seat = Seats.Find(Player);
	if (Seat == INDEX_NONE) { Seat = Seats.Find(nullptr); }
	if (Seat == INDEX_NONE && Seats.Num() < Data().net.max_players)
	{
		Seat = Seats.Add(nullptr);
		Rules->add_player();
	}
	if (Seat == INDEX_NONE)
	{
		Seat = Seats.FindLastByPredicate([](const TObjectPtr<AController>& Item) { return Item->IsA<ARiotBotController>(); });
		if (Seat == INDEX_NONE)
		{
			return INDEX_NONE;
		}
		AController* Bot = Seats[Seat];
		Seats[Seat] = nullptr;
		if (APawn* Body = Bot->GetPawn()) { Body->Destroy(); }
		Bot->Destroy();
	}
	Seats[Seat] = Player;
	if (ARiotPlayerState* State = StateOf(Player)) { State->Seat = Seat; }
	SetPoints(Seat);
	return Seat;
}

void ARiotGameMode::AddBot(int32 Seat)
{
	ARiotBotController* Bot = GetWorld()->SpawnActor<ARiotBotController>();
	Bot->InitPlayerState();
	Bot->Setup(*Grid, static_cast<uint64>(FMath::Rand()) + static_cast<uint64>(Seat) * 7919);
	Seats[Seat] = Bot;
	StateOf(Bot)->SetIsABot(true);
	StateOf(Bot)->Seat = Seat;
	StateOf(Bot)->Character = static_cast<uint8>(RandomCharacter());
	SetPoints(Seat);
}

void ARiotGameMode::SetPoints(int32 Seat)
{
	if (ARiotPlayerState* State = StateOf(Seats[Seat]))
	{
		State->Points = Rules->score(Seat);
		State->ForceNetUpdate();
	}
}

void ARiotGameMode::PlaceTargets(const FVector& Feet, double Yaw)
{
	const FVector Eye = Feet + FVector(0.0, 0.0, riot::motion::StandEyeHeight * RiotUnits::CmPerMeter);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(riot::motion::BodyRadius * RiotUnits::CmPerMeter, riot::motion::StandHeight * 0.5 * RiotUnits::CmPerMeter);
	TArray<double> Used;
	for (const auto& [Distance, Speed] : TargetPlan)
	{
		for (int32 Try = 0; Try < 72 * UE_ARRAY_COUNT(Passes); ++Try)
		{
			// 空きがなければ、少し近くで、次に斜めに歩く向きで、一周ずつ探し直す。
			const auto& [Closer, Skew] = Passes[Try / 72];
			const double Near = Distance * Closer;
			const double Angle = Yaw + ((Try % 72 + 1) / 2) * 5.0 * (Try % 2 ? 1.0 : -1.0);
			// 前の的の真後ろには置かない。
			if (Used.ContainsByPredicate([Angle](double Other) { return FMath::Abs(FMath::FindDeltaAngleDegrees(Angle, Other)) < 8.0; }))
			{
				continue;
			}
			const FVector Center = Feet + FRotator(0.0, Angle, 0.0).Vector() * Near * RiotUnits::CmPerMeter + FVector(0.0, 0.0, CenterHeight * RiotUnits::CmPerMeter);
			FHitResult Hit;
			if (GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, Shape) || GetWorld()->LineTraceSingleByChannel(Hit, Eye, Center, ECC_Visibility)
				|| !GetWorld()->LineTraceSingleByChannel(Hit, Center, Center - FVector(0.0, 0.0, 130.0), ECC_Pawn))
			{
				continue;
			}
			if (Speed > 0.0)
			{
				// 歩く的は、左右の端まで歩けて、そこでも見える所にだけ置く。狭いと、その場で震えるだけになる。
				const FVector Reach = FRotator(0.0, Angle + Skew + 90.0, 0.0).Vector() * GetDefault<ARiotTarget>()->WalkReach;
				const auto IsOpen = [&](const FVector& End) {
					FHitResult Any;
					return !GetWorld()->SweepSingleByChannel(Any, Center, End, FQuat::Identity, ECC_Pawn, Shape) && !GetWorld()->LineTraceSingleByChannel(Any, Eye, End, ECC_Visibility)
						&& GetWorld()->LineTraceSingleByChannel(Any, End, End - FVector(0.0, 0.0, 130.0), ECC_Pawn);
				};
				if (!IsOpen(Center + Reach) || !IsOpen(Center - Reach))
				{
					continue;
				}
			}
			const FVector Standing = Hit.ImpactPoint + FVector(0.0, 0.0, CenterHeight * RiotUnits::CmPerMeter);
			if (ARiotTarget* Target = GetWorld()->SpawnActor<ARiotTarget>(Standing, FRotator(0.0, Angle + Skew + 180.0, 0.0)))
			{
				Target->WalkSpeed = Speed * RiotUnits::CmPerMeter;
				Target->SetCharacter(Used.Num() % static_cast<int32>(Data().versus.characters.size()));
				Used.Add(Angle);
			}
			break;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Riot: 的を %d 体置いた"), Used.Num());
}

int32 ARiotGameMode::ChooseSpawn(const APawn* For) const
{
	std::vector<riot::Vec3> Spawns, Others;
	for (const riot::MapSpawn& Spawn : Map.spawns) { Spawns.push_back(Spawn.pos); }
	for (const ARiotCharacter* Other : TActorRange<ARiotCharacter>(GetWorld()))
	{
		if (Other != For && Other->GetBody()->IsAlive()) { Others.push_back(RiotUnits::ToCore(Other->GetRiotMovement()->GetFeet())); }
	}
	const int32 Found = riot::choose_spawn(Spawns, Others);
	// 射撃場では、的を並べた最初の地点から始める。
	return Found >= 0 ? Found : bTargets ? 0 : FMath::RandHelper(static_cast<int32>(Spawns.size()));
}

FTransform ARiotGameMode::GetSpawn(int32 Index) const
{
	const riot::MapSpawn& Spawn = Map.spawns[static_cast<size_t>(Index)];
	return FTransform(FRotator(0.0, FMath::RadiansToDegrees(Spawn.yaw), 0.0), RiotUnits::ToUnreal(Spawn.pos + riot::Vec3{0.0, 0.0, CenterHeight}));
}

void ARiotGameMode::RestartPlayer(AController* NewPlayer)
{
	// 待合室では席に着くだけで、体は試合が始まるときに出す。
	if (!NewPlayer || Map.spawns.empty() || TakeSeat(NewPlayer) < 0 || (bHasLobby && !bStarted))
	{
		return;
	}
	RestartPlayerAtTransform(NewPlayer, GetSpawn(ChooseSpawn(nullptr)));
	if (ARiotCharacter* Body = Cast<ARiotCharacter>(NewPlayer->GetPawn()))
	{
		Body->SetCharacter(StateOf(NewPlayer)->Character);
		Body->GetBody()->OnDowned.BindUObject(this, &ARiotGameMode::OnDowned, TWeakObjectPtr<ARiotCharacter>(Body));
		Body->GetBody()->Protect(Data().versus.spawn_protection_time);
	}
}

void ARiotGameMode::Respawn(int32 Seat)
{
	AController* Player = Seats[Seat];
	ARiotCharacter* Body = Player ? Cast<ARiotCharacter>(Player->GetPawn()) : nullptr;
	if (ARiotPlayerState* State = StateOf(Player))
	{
		State->RespawnAt = 0.0;
		State->DownedBy = nullptr;
		State->ForceNetUpdate();
	}
	if (!Body)
	{
		return;
	}
	const FTransform Spawn = GetSpawn(ChooseSpawn(Body));
	Body->Respawn(Spawn.GetLocation(), Spawn.Rotator().Yaw);
	Body->GetBody()->Protect(Data().versus.spawn_protection_time);
}

void ARiotGameMode::OnDowned(const URiotBodyComponent* Attacker, TWeakObjectPtr<ARiotCharacter> Victim)
{
	const ARiotCharacter* Body = Victim.Get();
	const int32 Seat = Body ? Seats.Find(Body->GetController()) : INDEX_NONE;
	if (Seat == INDEX_NONE)
	{
		return;
	}
	const ARiotCharacter* By = Attacker ? Cast<ARiotCharacter>(Attacker->GetOwner()) : nullptr;
	const int32 Killer = By ? Seats.Find(By->GetController()) : INDEX_NONE;
	Rules->on_kill(Killer, Seat);
	SetPoints(Seat);
	if (Killer != INDEX_NONE) { SetPoints(Killer); }
	ARiotPlayerState* State = StateOf(Seats[Seat]);
	State->RespawnAt = GetWorld()->GetTimeSeconds() + Data().versus.respawn_delay;
	State->DownedBy = Killer != INDEX_NONE && Killer != Seat ? StateOf(Seats[Killer]) : nullptr;
	GetMatch()->MulticastDowned(State->DownedBy, State);
	Floor->drop_ammo(RiotUnits::ToCore(Body->GetRiotMovement()->GetFeet()));
	if (Rules->finished)
	{
		EndMatch();
	}
}

void ARiotGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted || GetMatch()->bEnded)
	{
		return;
	}
	Floor->advance(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Seat = 0; Seat < Seats.Num(); ++Seat)
	{
		const ARiotPlayerState* State = StateOf(Seats[Seat]);
		ARiotCharacter* Body = Seats[Seat] ? Cast<ARiotCharacter>(Seats[Seat]->GetPawn()) : nullptr;
		if (!State || !Body)
		{
			continue;
		}
		if (!Body->GetBody()->IsAlive())
		{
			if (Now >= State->RespawnAt) { Respawn(Seat); }
			continue;
		}
		const riot::FloorItems::Took Took = Floor->touch(Body->GetWeapon()->GetCombat(), RiotUnits::ToCore(Body->GetRiotMovement()->GetFeet()));
		if (Took != riot::FloorItems::Took::None) { Body->GetWeapon()->ClientPicked(Took == riot::FloorItems::Took::Gun); }
	}
	ShowFloor();
	if (!bTargets && Rules->advance(DeltaSeconds))
	{
		EndMatch();
	}
}

void ARiotGameMode::SwapGun(ARiotCharacter& Body)
{
	if (bStarted && Body.CanAct() && Floor->swap(Body.GetWeapon()->GetCombat(), RiotUnits::ToCore(Body.GetRiotMovement()->GetFeet())))
	{
		Body.GetWeapon()->ClientPicked(true);
		ShowFloor();
	}
}

void ARiotGameMode::ShowFloor()
{
	TSet<int32> Seen;
	for (const riot::FloorItem& Item : Floor->items)
	{
		Seen.Add(Item.id);
		TObjectPtr<ARiotPickup>& Shown = Pickups.FindOrAdd(Item.id);
		if (!Shown) { Shown = GetWorld()->SpawnActor<ARiotPickup>(RiotUnits::ToUnreal(Item.pos), FRotator::ZeroRotator); }
		Shown->Match(Item);
	}
	for (auto It = Pickups.CreateIterator(); It; ++It)
	{
		if (Seen.Contains(It.Key())) { continue; }
		if (It.Value()) { It.Value()->Destroy(); }
		It.RemoveCurrent();
	}
}

std::vector<riot::Vec3> ARiotGameMode::GetAmmoBoxes() const
{
	std::vector<riot::Vec3> Found;
	for (const riot::FloorItem& Item : Floor->items)
	{
		if (Item.gun == riot::FloorItem::AmmoBox) { Found.push_back(Item.pos); }
	}
	return Found;
}

bool ARiotGameMode::HandToBot(AController* Leaving)
{
	const int32 Seat = Seats.Find(Leaving);
	APawn* Body = Leaving->GetPawn();
	if (Seat == INDEX_NONE || !Body || !Grid || !bStarted || GetWorld()->bIsTearingDown)
	{
		return false;
	}
	const ARiotPlayerState* Old = StateOf(Leaving);
	const double RespawnAt = Old ? Old->RespawnAt : 0.0;
	const uint8 Character = Old ? Old->Character : 0;
	Leaving->UnPossess();
	AddBot(Seat);
	StateOf(Seats[Seat])->RespawnAt = RespawnAt;
	StateOf(Seats[Seat])->Character = Character;
	Seats[Seat]->Possess(Body);
	return true;
}

void ARiotGameMode::Logout(AController* Exiting)
{
	const int32 Seat = Seats.Find(Exiting);
	if (Seat != INDEX_NONE) { Seats[Seat] = nullptr; }
	Super::Logout(Exiting);
}
