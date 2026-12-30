// 通信のテストの部品は、エディタ用のビルドにしかない。
#if WITH_EDITOR

#include "Components/PIENetworkComponent.h"
#include "CQTest.h"

#if ENABLE_PIE_NETWORK_TEST

#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "RiotBodyComponent.h"
#include "RiotDataSubsystem.h"
#include "RiotDeployable.h"
#include "RiotMapActor.h"
#include "RiotMovementComponent.h"
#include "RiotPlayerController.h"
#include "RiotRoom.h"
#include "RiotWeaponComponent.h"

// 部屋の人と参加者1人が、全員のキャラクターで技を全部使う。往復 0.1 秒の遅れと少しの欠けの中で、両方の画面が合うか。
NETWORK_TEST_CLASS(NetAbility, "Riot")
{
	using Combat = riot::Combat;
	static constexpr int32 Count = 10;

	FPIENetworkComponent<FBasePIENetworkComponentState> Network{TestRunner, TestCommandBuilder, bInitializing};
	FPacketSimulationSettings Lag;
	UWorld* Server = nullptr;
	UWorld* Client = nullptr;
	double StartTime = 0.0;
	int32 Corrections = 0;
	riot::CombatInput Guest, Host;
	FVector Spot = FVector::ZeroVector, Way = FVector::ForwardVector;
	TMap<FString, int32> Seen;

	static void SetBots(int32 Number) { IConsoleManager::Get().FindConsoleVariable(TEXT("riot.Bots"))->Set(Number, ECVF_SetByCode); }
	AFTER_EACH() { SetBots(-1); }
	BEFORE_EACH()
	{
		SetBots(0);
		Lag.PktLag = 50;
		Lag.PktLoss = 1;
		FNetworkComponentBuilder<FBasePIENetworkComponentState>()
			.WithClients(1)
			.AsListenServer()
			.WithPacketSimulationSettings(&Lag)
			.WithGameInstanceClass(UGameInstance::StaticClass())
			.WithGameMode(ARiotGameMode::StaticClass())
			.Build(Network);
	}

	static ARiotPlayerController* Mine(UWorld* World) { return Cast<ARiotPlayerController>(World->GetFirstPlayerController()); }
	static ARiotCharacter* Me(UWorld* World) { return Mine(World) ? Cast<ARiotCharacter>(Mine(World)->GetPawn()) : nullptr; }
	static ARiotCharacter* Other(UWorld* World)
	{
		for (ARiotCharacter* Body : TActorRange<ARiotCharacter>(World)) { if (Body != Me(World)) { return Body; } }
		return nullptr;
	}
	static Combat& Of(const ARiotCharacter* Body) { return Body->GetWeapon()->GetCombat(); }
	static const riot::GameData& Data() { return GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get(); }
	static const riot::AbilitySettings& Ability(int32 Who, bool bUlt)
	{
		const riot::CharacterSettings& Settings = Data().characters.at(Data().versus.characters[static_cast<size_t>(Who)]);
		return Data().abilities.at(bUlt ? Settings.ult : Settings.skill);
	}
	// 目の前の相手に、スキルが与えるダメージ
	static int32 DamageOf(const riot::AbilitySettings& Skill) { return Skill.hit_damage + Skill.extra.shock_damage + (Skill.extra.launch.empty() ? 0 : Data().projectiles.at(Skill.extra.launch).damage); }
	static int32 Things(UWorld* World)
	{
		int32 Found = 0;
		for (const ARiotDeployable* Item : TActorRange<ARiotDeployable>(World)) { Found += IsValid(Item) && !Item->IsActorBeingDestroyed(); }
		return Found;
	}
	double Gap() const { return FVector::Dist(Other(Server)->GetActorLocation(), Me(Client)->GetActorLocation()); }
	bool After(UWorld* World, double Seconds) const { return World->GetTimeSeconds() - StartTime > Seconds; }
	// 使う人 (User) を広い所に立たせ、相手を Distance (m) 前に置く。
	void Arrange(int32 Who, bool bGuestUses, double Distance)
	{
		ARiotGameMode* Mode = Server->GetAuthGameMode<ARiotGameMode>();
		ARiotCharacter* User = bGuestUses ? Other(Server) : Me(Server);
		ARiotCharacter* Target = bGuestUses ? Me(Server) : Other(Server);
		Mode->ChooseCharacter(User->GetController(), Who);
		Mode->ChooseCharacter(Target->GetController(), 0);
		for (ARiotDeployable* Item : TActorRange<ARiotDeployable>(Server)) { Item->Destroy(); }
		ASSERT_THAT(IsTrue(RiotRoom::FindOpen(Server, 8.0, Spot, Way), TEXT("空いた所がある")));
		const FRotator Facing = Way.Rotation();
		User->TeleportTo(Spot, Facing, false, true);
		Target->TeleportTo(Spot + Way * Distance * 100.0, Facing, false, true);
		for (ARiotCharacter* Body : {User, Target})
		{
			Body->GetRiotMovement()->Velocity = FVector::ZeroVector;
			Body->GetBody()->Protect(0.0);
			// 前のキャラクターの刀でしまった銃を、持った状態に戻す。
			Of(Body).reset();
		}
		Mine(bGuestUses ? Client : Server)->SetControlRotation(Facing);
		StartTime = Server->GetTimeSeconds();
	}
	static void Press(uint8& Presses) { Presses = (Presses + 1) & 3; }
	void Send()
	{
		Mine(Client)->ScriptedCombat = Guest;
		Mine(Server)->ScriptedCombat = Host;
	}

	// 参加者が使う。部屋で効き、参加者の手元でも同じ状態になる。
	TEST_METHOD(GuestUsesAll)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return Me(Server) && Other(Server); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return Me(Client) && Other(Client); })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				for (ARiotMapActor* Place : TActorRange<ARiotMapActor>(Server)) { Place->SetMap("arena"); }
				Mine(Client)->ScriptedInput = riot::motion::MoveInput();
				Mine(Server)->ScriptedInput = riot::motion::MoveInput();
				StartTime = Server->GetTimeSeconds();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 1.5); });
		for (int32 Who = 0; Who < Count; ++Who)
		{
			Network
				.ThenServer([this, Who](FBasePIENetworkComponentState&) {
					Arrange(Who, true, 4.0);
					Of(Other(Server)).abilities.ult_charge = 1.0;
				})
				// 部屋だけが知っているたまり具合とキャラクターが、参加者に届く。
				.UntilClient(0, [this, Who](FBasePIENetworkComponentState&) {
					return After(Server, 0.6) && Of(Me(Client)).get_character() == Who && Of(Me(Client)).abilities.can_use(riot::AbilitySlot::Ult) && Me(Client)->GetBody()->GetMaxHealth() == Other(Server)->GetBody()->GetMaxHealth() && Gap() < 5.0;
				}, FTimespan::FromSeconds(5))
				.ThenClient(0, [this](FBasePIENetworkComponentState&) {
					Corrections = Me(Client)->GetRiotMovement()->GetCorrectionCount();
					Other(Server)->GetBody()->ApplyDamage(Other(Server)->GetBody()->GetMaxHealth() - 30, Me(Server)->GetBody());
					StartTime = Client->GetTimeSeconds();
					Press(Guest.skill_presses);
					Send();
				})
				.UntilClient(0, [this](FBasePIENetworkComponentState&) { return After(Client, 0.9); })
				.ThenClient(0, [this, Who](FBasePIENetworkComponentState&) {
					const riot::AbilitySettings& Skill = Ability(Who, false);
					const FString Name = UTF8_TO_TCHAR(Data().versus.characters[static_cast<size_t>(Who)].c_str());
					const int32 Lost = Me(Server)->GetBody()->GetMaxHealth() - Me(Server)->GetBody()->GetHealth();
					const int32 Fixes = Me(Client)->GetRiotMovement()->GetCorrectionCount() - Corrections;
					UE_LOG(LogTemp, Display, TEXT("RiotNet: 参加者の %s のスキル: 直し %d 回、ずれ %.2f cm、与えたダメージ %d、置いた物 %d / %d、体力 %d"), *Name, Fixes, Gap(), Lost, Things(Server), Things(Client), Other(Server)->GetBody()->GetHealth());
					ASSERT_THAT(IsTrue(Of(Other(Server)).abilities.skill_uses == 1 && Of(Me(Client)).abilities.skill_uses == 1, TEXT("両方で1回使った")));
					ASSERT_THAT(IsTrue(Of(Other(Server)).digest() == Of(Me(Client)).digest(), TEXT("状態がそろう")));
					ASSERT_THAT(IsTrue(FMath::Abs(Of(Other(Server)).abilities.skill_left - Of(Me(Client)).abilities.skill_left) < 0.15, TEXT("待ち時間がそろう")));
					ASSERT_THAT(IsTrue(Gap() < 5.0, TEXT("位置がそろう")));
					// 1回は、わざと落としている 1% の取りこぼしの分。
					ASSERT_THAT(IsTrue(Fixes <= (DamageOf(Skill) > 0 ? 3 : 2), TEXT("手元の予測が外れない")));
					ASSERT_THAT(IsTrue(Lost == DamageOf(Skill), TEXT("部屋が威力を決める")));
					ASSERT_THAT(IsTrue(Things(Server) == (Skill.deploy ? 1 : 0) && Things(Client) == Things(Server), TEXT("置いた物が両方にある")));
					ASSERT_THAT(IsTrue(Other(Server)->GetBody()->GetHealth() == 30 + Skill.heal_amount && Me(Client)->GetBody()->GetHealth() == 30 + Skill.heal_amount, TEXT("体力がそろう")));
					ASSERT_THAT(IsTrue(Of(Me(Client)).abilities.reveal_radius() == Skill.reveal_radius, TEXT("探知が手元で効く")));
					// 防壁が砲台の邪魔をしないよう、先に片付ける。
					for (ARiotDeployable* Item : TActorRange<ARiotDeployable>(Server)) { Item->Destroy(); }
					Corrections = Me(Client)->GetRiotMovement()->GetCorrectionCount();
					StartTime = Client->GetTimeSeconds();
					Press(Guest.ult_presses);
					Send();
				})
				.UntilClient(0, [this](FBasePIENetworkComponentState&) { return After(Client, 1.2); })
				.ThenClient(0, [this, Who](FBasePIENetworkComponentState&) {
					const riot::AbilitySettings& Ult = Ability(Who, true);
					const FString Name = UTF8_TO_TCHAR(Data().versus.characters[static_cast<size_t>(Who)].c_str());
					const ARiotCharacter* Ours = Other(Server);
					UE_LOG(LogTemp, Display, TEXT("RiotNet: 参加者の %s の ULT: 直し %d 回、ずれ %.2f cm、相手の体力 %d / %d、体力 %d"), *Name, Me(Client)->GetRiotMovement()->GetCorrectionCount() - Corrections, Gap(), Me(Server)->GetBody()->GetHealth(), Other(Client)->GetBody()->GetHealth(), Ours->GetBody()->GetHealth());
					ASSERT_THAT(IsTrue(Of(Ours).abilities.ult_uses == 1 && Of(Me(Client)).abilities.ult_uses == 1, TEXT("両方で1回使った")));
					ASSERT_THAT(IsTrue(Of(Ours).digest() == Of(Me(Client)).digest(), TEXT("状態がそろう")));
					ASSERT_THAT(IsTrue(Of(Me(Client)).abilities.is_active(riot::AbilitySlot::Ult) && Of(Me(Client)).abilities.ult_charge == 0.0, TEXT("効果が続き、その間はたまらない")));
					ASSERT_THAT(IsTrue(Me(Client)->GetRiotMovement()->GetCorrectionCount() - Corrections <= 1, TEXT("手元の予測が外れない")));
					ASSERT_THAT(IsTrue(FMath::IsNearlyEqual(Of(Ours).speed_scale(), Of(Me(Client)).speed_scale()) && Of(Ours).loadout.is_holstered() == Ult.blade && Of(Me(Client)).loadout.is_holstered() == Ult.blade, TEXT("速さと持ち物がそろう")));
					ASSERT_THAT(IsTrue(Things(Client) == (Ult.deploy ? 1 : 0), TEXT("置いた物が参加者にも見える")));
					if (Ult.deploy) { ASSERT_THAT(IsTrue(Me(Server)->GetBody()->GetHealth() < Me(Server)->GetBody()->GetMaxHealth() && Ours->GetBody()->GetHealth() <= 30 + 5, TEXT("砲台は相手だけを撃つ"))); }
					if (Ult.heal_amount < 0) { ASSERT_THAT(IsTrue(Me(Client)->GetBody()->GetHealth() == Me(Client)->GetBody()->GetMaxHealth(), TEXT("満タンまで戻る"))); }
				});
		}
	}

	// 部屋の人が使う。参加者の画面に、姿、効果、置いた物、受けたダメージが出る。
	TEST_METHOD(HostUsesAll)
	{
		Network
			.UntilServer([this](FBasePIENetworkComponentState& State) { Server = State.World; return Me(Server) && Other(Server); })
			.UntilClient(0, [this](FBasePIENetworkComponentState& State) { Client = State.World; return Me(Client) && Other(Client); })
			.ThenServer([this](FBasePIENetworkComponentState&) {
				for (ARiotMapActor* Place : TActorRange<ARiotMapActor>(Server)) { Place->SetMap("arena"); }
				Mine(Client)->ScriptedInput = riot::motion::MoveInput();
				Mine(Server)->ScriptedInput = riot::motion::MoveInput();
				StartTime = Server->GetTimeSeconds();
			})
			.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 1.5); });
		for (int32 Who = 0; Who < Count; ++Who)
		{
			Network
				.ThenServer([this, Who](FBasePIENetworkComponentState&) { Arrange(Who, false, 4.0); })
				.UntilClient(0, [this, Who](FBasePIENetworkComponentState&) {
					return After(Server, 0.6) && Other(Client)->GetCharacterIndex() == Who && FMath::IsNearlyEqual(Other(Client)->GetBody()->Shape.head_radius, Me(Server)->GetBody()->Shape.head_radius) && Gap() < 5.0;
				}, FTimespan::FromSeconds(5))
				.ThenServer([this](FBasePIENetworkComponentState&) {
					StartTime = Server->GetTimeSeconds();
					Press(Host.skill_presses);
					Send();
				})
				.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 1.2); })
				.ThenClient(0, [this, Who](FBasePIENetworkComponentState&) {
					const riot::AbilitySettings& Skill = Ability(Who, false);
					const int32 Lost = Me(Client)->GetBody()->GetMaxHealth() - Me(Client)->GetBody()->GetHealth();
					ASSERT_THAT(IsTrue(Of(Me(Server)).abilities.skill_uses == 1, TEXT("使えた")));
					ASSERT_THAT(IsTrue(Lost == DamageOf(Skill), TEXT("受けたダメージが参加者に出る")));
					ASSERT_THAT(IsTrue((Other(Client)->GetBody()->GetShownEffects() & 1) == (Skill.duration > 0.0 ? 1 : 0), TEXT("効果が参加者に見える")));
					ASSERT_THAT(IsTrue(Things(Client) == (Skill.deploy ? 1 : 0) && Things(Server) == Things(Client), TEXT("置いた物が参加者に見える")));
					// 突進した後の姿が、参加者の画面でも同じ所にある。
					ASSERT_THAT(IsTrue(FVector::Dist(Me(Server)->GetActorLocation(), Other(Client)->GetActorLocation()) < 10.0, TEXT("突進した先が同じ")));
					ASSERT_THAT(IsTrue(Gap() < 5.0, TEXT("押された後も位置がそろう")));
					if (Skill.hit_push > 0.0 || Skill.extra.shock_push > 0.0) { ASSERT_THAT(IsTrue(((Me(Client)->GetActorLocation() - Spot) | Way) > 480.0, TEXT("押し飛ばされる"))); }
					for (ARiotDeployable* Item : TActorRange<ARiotDeployable>(Server)) { Item->Destroy(); }
					Of(Me(Server)).abilities.ult_charge = 1.0;
					StartTime = Server->GetTimeSeconds();
					Press(Host.ult_presses);
					Send();
				})
				.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 1.2); })
				.ThenClient(0, [this, Who](FBasePIENetworkComponentState&) {
					const riot::AbilitySettings& Ult = Ability(Who, true);
					ASSERT_THAT(IsTrue(Of(Me(Server)).abilities.ult_uses == 1 && (Other(Client)->GetBody()->GetShownEffects() & 2) != 0, TEXT("効果が参加者に見える")));
					ASSERT_THAT(IsTrue(Things(Client) == (Ult.deploy ? 1 : 0), TEXT("砲台が参加者に見える")));
					if (Ult.deploy)
					{
						ASSERT_THAT(IsTrue(Me(Client)->GetBody()->GetHealth() < Me(Client)->GetBody()->GetMaxHealth() && Me(Client)->GetWeapon()->HurtCount > 0, TEXT("砲台に撃たれたと参加者に分かる")));
						// 参加者が撃って壊す。
						for (ARiotDeployable* Item : TActorRange<ARiotDeployable>(Server)) { Item->Hurt(Item->GetHealth() - 5, Other(Server)); }
						for (const ARiotDeployable* Item : TActorRange<ARiotDeployable>(Client)) { Mine(Client)->SetControlRotation((Item->GetActorLocation() + FVector(0.0, 0.0, 60.0) - Me(Client)->GetPawnViewLocation()).Rotation()); }
						Guest.aim = true;
						Send();
						StartTime = Server->GetTimeSeconds();
					}
				});
			if (!Ability(Who, true).deploy) { continue; }
			Network
				.UntilServer([this](FBasePIENetworkComponentState&) { return After(Server, 0.4); })
				.ThenClient(0, [this](FBasePIENetworkComponentState&) { Press(Guest.fire_presses); Send(); })
				.UntilClient(0, [this](FBasePIENetworkComponentState&) { return Things(Client) == 0 && Things(Server) == 0; }, FTimespan::FromSeconds(3))
				.ThenClient(0, [this](FBasePIENetworkComponentState&) {
					ASSERT_THAT(IsTrue(Me(Client)->GetWeapon()->ConfirmedHits > 0, TEXT("壊した印が出る")));
					Guest.aim = false;
					Send();
				});
		}
	}
};

#endif

#endif // WITH_EDITOR
