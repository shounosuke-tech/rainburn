#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "RiotBodyComponent.h"
#include "RiotBotController.h"
#include "RiotCharacter.h"
#include "RiotDataSubsystem.h"
#include "RiotGameMode.h"
#include "RiotMatch.h"
#include "RiotMovementComponent.h"
#include "RiotPickup.h"
#include "RiotUnits.h"
#include "RiotRoom.h"
#include "RiotWeaponComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace RiotRoom;

// ボット7体が1試合を最後まで遊ぶ。止まったままの体がなく、倒し、拾い、生き返る。
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FRiotMatchFull, "Riot.Match.Full", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
void FRiotMatchFull::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	for (const std::string& Map : GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.maps)
	{
		Names.Add(UTF8_TO_TCHAR(Map.c_str()));
		Commands.Add(UTF8_TO_TCHAR(Map.c_str()));
	}
}
bool FRiotMatchFull::RunTest(const FString& Parameters)
{
	const riot::VersusSettings& Settings = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus;
	const double Started = FPlatformTime::Seconds();
	FRoom Room(FString::Printf(TEXT("RiotMap=%s?RiotBots=7"), *Parameters));
	const TArray<ARiotCharacter*> Bodies = Room.Bodies();
	if (!TestEqual(TEXT("ボット7体の体"), Bodies.Num(), 7)) { return false; }
	TestTrue(TEXT("始まりは無敵"), Bodies[0]->GetBody()->GetProtectedLeft() > 1.0);

	TMap<const ARiotCharacter*, FVector> Last;
	TMap<const ARiotCharacter*, double> Walked, Still;
	double LongestStill = 0.0, Time = 0.0;
	FVector StillAt = FVector::ZeroVector;
	int32 Lives = 0, Armed = 0, MostBoxes = 0;
	for (; Time < Settings.time_limit + 5.0 && !Room.Match().bEnded; Time += Step)
	{
		Room.Tick();
		for (const ARiotCharacter* Body : Bodies)
		{
			const FVector At = Body->GetActorLocation();
			const double Moved = Last.Contains(Body) ? FVector::Dist2D(Last[Body], At) : 0.0;
			Last.Add(Body, At);
			if (Moved < 100.0) { Walked.FindOrAdd(Body) += Moved; }
			double& Stuck = Still.FindOrAdd(Body);
			Stuck = Body->CanAct() && Moved < 0.5 ? Stuck + Step : 0.0;
			if (Stuck > LongestStill)
			{
				LongestStill = Stuck;
				StillAt = At;
			}
			Armed += Body->GetWeapon()->GetCombat().loadout.slots[1].has_value();
		}
		MostBoxes = FMath::Max(MostBoxes, static_cast<int32>(Room.Mode().GetAmmoBoxes().size()));
	}
	TestTrue(TEXT("試合が終わる"), Room.Match().bEnded);
	const TArray<const ARiotPlayerState*> Ranking = Room.Match().GetRanking();
	int32 Total = 0;
	for (const ARiotPlayerState* Player : Ranking) { Total += Player->Points; }
	for (const ARiotCharacter* Body : Bodies)
	{
		Lives += Body->GetBody()->GetLife();
		TestTrue(FString::Printf(TEXT("歩き回る (%.0f m)"), Walked[Body] / 100.0), Walked[Body] / 100.0 > Time * 1.5);
	}
	UE_LOG(LogTemp, Display, TEXT("RiotMatch: %s %.0f 秒の試合、得点の合計 %d、1位 %d、生き返り %d、2丁持っている割合 %.2f、弾の箱の最大 %d、いちばん長く止まった %.1f 秒 (%.1f, %.1f, %.1f)、実際の時間 %.1f 秒"), *Parameters, Time, Total, Ranking[0]->Points, Lives,
		Armed * Step / FMath::Max(Time, 1.0) / Bodies.Num(), MostBoxes, LongestStill, StillAt.X / 100.0, StillAt.Y / 100.0, StillAt.Z / 100.0, FPlatformTime::Seconds() - Started);
	TestTrue(TEXT("得点の上限か時間で終わる"), Ranking[0]->Points == Settings.score_limit || Time >= Settings.time_limit - 1.0);
	TestTrue(TEXT("何度も倒し合う"), Total >= 15);
	TestTrue(TEXT("生き返る"), Lives > 10);
	TestTrue(TEXT("銃を拾う"), Armed > 0);
	// 撃ち合いで立ち止まるのは数秒まで。引っかかったままなら、ずっと長くなる。
	TestTrue(FString::Printf(TEXT("長く止まらない (%.1f 秒)"), LongestStill), LongestStill < 6.0);

	// 終わった後は誰も動かず、もう一度始めると 0 点から。
	const FVector Before = Bodies[0]->GetActorLocation();
	Room.Wait(1.0);
	TestTrue(TEXT("終わると止まる"), FVector::Dist2D(Before, Bodies[0]->GetActorLocation()) < 1.0);
	Room.Mode().BeginMatch();
	TestTrue(TEXT("次の試合は 0 点から"), !Room.Match().bEnded && Room.Match().GetRanking()[0]->Points == 0 && Room.Match().GetTimeLeft() > Settings.time_limit - 1.0);
	TestTrue(TEXT("全員が満タンで立つ"), Bodies.Num() == 7 && Bodies[3]->GetBody()->GetHealth() == Bodies[3]->GetBody()->GetMaxHealth());
	TestTrue(TEXT("弾の箱は片付く"), Room.Mode().GetAmmoBoxes().empty());
	return true;
}

// 倒れてから戻るまで、無敵、得点、弾の箱、拾う、入れ替え、自然回復。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiotMatchRules, "Riot.Match.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRiotMatchRules::RunTest(const FString& Parameters)
{
	const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
	FRoom Room(TEXT("RiotMap=arena?RiotBots=2"));
	TArray<ARiotCharacter*> Bodies = Room.Bodies();
	if (!TestEqual(TEXT("ボット2体"), Bodies.Num(), 2)) { return false; }
	// 考えるのを止め、こちらで動かす。
	for (ARiotCharacter* Body : Bodies)
	{
		Body->GetController()->SetActorTickEnabled(false);
		Body->GetRiotMovement()->SetMoveInput({});
		Body->GetRiotMovement()->SetCombatInput({});
		// ボットのキャラクターは無作為。決まりは標準の体で確かめる。
		Body->SetCharacter(0);
	}
	ARiotCharacter& A = *Bodies[0];
	ARiotCharacter& B = *Bodies[1];
	const auto PointsOf = [](const ARiotCharacter& Body) { return Body.GetPlayerState<ARiotPlayerState>()->Points; };
	using EHurt = URiotBodyComponent::EHurt;
	Room.Wait(0.5);
	TestTrue(TEXT("生き返った直後は効かない"), B.GetBody()->ApplyDamage(50, A.GetBody()) == EHurt::Ignored);
	Room.Wait(Data.versus.spawn_protection_time);
	TestTrue(TEXT("無敵は時間で終わる"), B.GetBody()->ApplyDamage(50, A.GetBody()) == EHurt::Hit);
	Room.Wait(Data.versus.regen_delay - 0.3);
	TestEqual(TEXT("回復を待っている間"), B.GetBody()->GetHealth(), B.GetBody()->GetMaxHealth() - 50);
	Room.Wait(0.3 + 50.0 / Data.versus.regen_per_second + 0.2);
	TestEqual(TEXT("しばらく撃たれなければ戻る"), B.GetBody()->GetHealth(), B.GetBody()->GetMaxHealth());

	const FVector Where = B.GetRiotMovement()->GetFeet();
	TestTrue(TEXT("倒す"), B.GetBody()->ApplyDamage(1000, A.GetBody()) == EHurt::Downed);
	TestTrue(TEXT("倒すと +1"), PointsOf(A) == 1 && PointsOf(B) == 0 && B.GetPlayerState<ARiotPlayerState>()->DownedBy == A.GetPlayerState());
	Room.Wait(Data.versus.respawn_delay - 0.2);
	TestTrue(TEXT("倒れている間は、その場から動かない"), !B.GetBody()->IsAlive() && !B.CanAct() && FVector::Dist2D(Where, B.GetRiotMovement()->GetFeet()) < 1.0);
	TestTrue(TEXT("弾の箱を落とす"), Room.Mode().GetAmmoBoxes().size() == 1 && FVector::Dist(RiotUnits::ToUnreal(Room.Mode().GetAmmoBoxes()[0]), Where) < 10.0);
	Room.Wait(0.4);
	TestTrue(TEXT("3秒で、離れた所に生き返る"), B.GetBody()->IsAlive() && FVector::Dist(A.GetActorLocation(), B.GetActorLocation()) > 1500.0 && B.GetBody()->GetProtectedLeft() > 1.0);
	Room.Wait(Data.versus.spawn_protection_time + 0.1);
	A.GetBody()->ApplyDamage(1000, A.GetBody());
	TestEqual(TEXT("自分で倒れると -1"), PointsOf(A), 0);

	// 床の銃: 触れると空いた枠に入り、埋まっていれば入れ替え。
	const riot::Loadout& Guns = B.GetWeapon()->GetCombat().loadout;
	const auto StandOn = [&](int32 Index) {
		const FVector At = RiotUnits::ToUnreal(Room.Mode().GetFloor()->items[static_cast<size_t>(Index)].pos);
		B.SetActorLocation(At + FVector(0.0, 0.0, 95.0), false, nullptr, ETeleportType::TeleportPhysics);
		Room.Wait(0.1);
	};
	StandOn(0);
	TestTrue(TEXT("触れると2つ目の枠に入る"), Guns.slots[1] && Guns.slots[1]->gun == Room.Mode().GetFloor()->items[0].gun && !Room.Mode().GetFloor()->items[0].available);
	StandOn(1);
	TestTrue(TEXT("埋まっていれば拾わない"), Room.Mode().GetFloor()->items[1].available);
	const size_t Count = Room.Mode().GetFloor()->items.size();
	const int32 Wanted = Room.Mode().GetFloor()->items[1].gun;
	Room.Mode().SwapGun(B);
	TestTrue(TEXT("F で手の銃と入れ替え、置いていく"), Guns.held_gun() == Wanted && Room.Mode().GetFloor()->items.size() == Count + 1);
	int32 Shown = 0;
	for (const ARiotPickup* Item : TActorRange<ARiotPickup>(Room.World)) { Shown += Item->IsAvailable(); }
	int32 Available = 0;
	for (const riot::FloorItem& Item : Room.Mode().GetFloor()->items) { Available += Item.available; }
	TestEqual(TEXT("見た目の数が、決まりの側と合う"), Shown, Available);
	return true;
}

#endif
