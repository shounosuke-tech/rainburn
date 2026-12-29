#include "RiotPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "RiotCharacter.h"
#include "RiotDataSubsystem.h"
#include "RiotGameMode.h"
#include "RiotMatch.h"
#include "RiotMenus.h"
#include "RiotMovementComponent.h"
#include "RiotSession.h"
#include "RiotShowcase.h"
#include "RiotUser.h"
#include "RiotWeaponComponent.h"
#include "RiotWorld.h"

namespace
{
// 変えられないキー。他は設定 (RiotCore/UserSettings) の割り当て
const TPair<FName, FKey> FixedKeys[] = {
	{"pause", EKeys::Escape},
#if !UE_BUILD_SHIPPING
	{"dev_next_gun", EKeys::N},
	{"dev_next_character", EKeys::M},
	{"dev_fill_ult", EKeys::K},
#endif
};
} // namespace

void ARiotPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
	Mapping = NewObject<UInputMappingContext>(this);
	const auto AddAction = [this](FName Name) {
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		Actions.Add(Name, Action);
	};
	for (const riot::UserSettings::Action& Item : riot::UserSettings::actions()) { AddAction(Item.name); }
	for (const TPair<FName, FKey>& Item : FixedKeys) { AddAction(Item.Key); }
	UInputAction* LookAction = NewObject<UInputAction>(this, "look");
	LookAction->ValueType = EInputActionValueType::Axis2D;
	Actions.Add("look", LookAction);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ARiotPlayerController::Look);
	const auto OnPress = [this, Input](FName Name, TFunction<void()> Do) {
		Input->BindActionValueLambda(Actions[Name], ETriggerEvent::Started, [Do](const FInputActionValue&) { Do(); });
	};
	OnPress("jump", [this] { bJumpPressed = true; });
	OnPress("jump_alt", [this] { bJumpPressed = true; });
	OnPress("move_forward_alt", [this] { bForwardTick = true; });
	OnPress("shoot", [this] { Presses.fire_presses = (Presses.fire_presses + 1) & 3; });
	OnPress("reload", [this] { Presses.reload_presses = (Presses.reload_presses + 1) & 3; });
	OnPress("skill", [this] { Presses.skill_presses = (Presses.skill_presses + 1) & 3; });
	OnPress("ult", [this] { Presses.ult_presses = (Presses.ult_presses + 1) & 3; });
	OnPress("throw", [this] { Presses.throw_presses = (Presses.throw_presses + 1) & 3; });
	OnPress("weapon_1", [this] { Select(0); });
	OnPress("weapon_2", [this] { Select(1); });
	OnPress("holster", [this] { Select(riot::Holstered); });
	OnPress("interact", [this] {
		if (const ARiotCharacter* Body = Cast<ARiotCharacter>(GetPawn())) { Body->GetWeapon()->ServerSwapGun(); }
	});
	OnPress("pause", [this] {
		URiotMenus* Menus = GetLocalPlayer()->GetSubsystem<URiotMenus>();
		if (Menus->GetPage() == ERiotPage::None) { Menus->Open(ERiotPage::Pause); }
	});
#if !UE_BUILD_SHIPPING
	OnPress("dev_next_gun", [this] {
		if (const ARiotCharacter* Body = Cast<ARiotCharacter>(GetPawn())) { Body->GetWeapon()->ServerNextGun(); }
	});
	OnPress("dev_next_character", [this] { ServerNextCharacter(); });
	OnPress("dev_fill_ult", [this] {
		if (const ARiotCharacter* Body = Cast<ARiotCharacter>(GetPawn())) { Body->GetWeapon()->ServerFillUlt(); }
	});
#endif

	MapKeys();
	URiotUser::Get().OnChanged.AddUObject(this, &ARiotPlayerController::MapKeys);
	if (URiotSession* Session = GetGameInstance()->GetSubsystem<URiotSession>()) { Session->Arrive(); }
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(Mapping, 0);
	}
}

ARiotPlayerController::ARiotPlayerController() { PlayerCameraManagerClass = ARiotCameraManager::StaticClass(); }

void ARiotPlayerController::MapKeys()
{
	Mapping->UnmapAll();
	for (const riot::UserSettings::Action& Item : riot::UserSettings::actions())
	{
		if (const FKey Key = URiotUser::Get().KeyOf(Item.name); Key.IsValid()) { Mapping->MapKey(Actions[Item.name], Key); }
	}
	for (const TPair<FName, FKey>& Item : FixedKeys) { Mapping->MapKey(Actions[Item.Key], Item.Value); }
	Mapping->MapKey(Actions["look"], EKeys::Mouse2D);
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer())) { Subsystem->RequestRebuildControlMappings(); }
}

void ARiotPlayerController::ShowMenus()
{
	const ARiotGameState* Match = GetWorld()->GetGameState<ARiotGameState>();
	URiotMenus* Menus = GetLocalPlayer() ? GetLocalPlayer()->GetSubsystem<URiotMenus>() : nullptr;
	if (Menus && Match) { Menus->SetBase(Match->bLobby ? ERiotPage::Lobby : Match->bEnded ? ERiotPage::Result : ERiotPage::None); }
}

void ARiotPlayerController::ServerChooseCharacter_Implementation(uint8 Index)
{
	ARiotGameMode* Mode = GetWorld()->GetAuthGameMode<ARiotGameMode>();
	const ARiotGameState* Match = GetWorld()->GetGameState<ARiotGameState>();
	if (Mode && Match && Match->bLobby && Index < GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.characters.size()) { Mode->ChooseCharacter(this, Index); }
}

void ARiotPlayerController::PawnLeavingGame()
{
	ARiotGameMode* Mode = GetWorld()->GetAuthGameMode<ARiotGameMode>();
	if (!Mode || !Mode->HandToBot(this)) { Super::PawnLeavingGame(); }
}

void ARiotPlayerController::Select(int32 Slot)
{
	Presses.select = Slot;
	Presses.select_presses = (Presses.select_presses + 1) & 3;
}

void ARiotPlayerController::ServerNextCharacter_Implementation()
{
#if !UE_BUILD_SHIPPING
	const ARiotCharacter* Body = Cast<ARiotCharacter>(GetPawn());
	const int32 Count = static_cast<int32>(GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.characters.size());
	ARiotGameMode* Mode = GetWorld()->GetAuthGameMode<ARiotGameMode>();
	if (Mode && Body && Body->CanAct()) { Mode->ChooseCharacter(this, (Body->GetCharacterIndex() + 1) % Count); }
#endif
}

bool ARiotPlayerController::IsHeld(FName Action) const
{
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(PlayerInput);
	const TObjectPtr<UInputAction>* Found = Actions.Find(Action);
	return Input && Found && Input->GetActionValue(*Found).Get<bool>();
}

void ARiotPlayerController::Look(const FInputActionValue& Value)
{
	// マウスの1カウントあたりの角度は player.json の値。動いた瞬間に向きへ反映する。
	const riot::PlayerSettings& Settings = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().player;
	// 拡大している間は、拡大した分だけ回りを遅くし、狙いやすさを保つ。
	const riot::UserSettings& User = URiotUser::Get().GetSettings();
	double Zoom = 1.0, Scale = User.mouse_scale;
	if (const ARiotCharacter* Body = Cast<ARiotCharacter>(GetPawn()))
	{
		const riot::Combat& Combat = Body->GetWeapon()->GetCombat();
		Zoom = FMath::Lerp(1.0, Combat.loadout.held().get_settings().ads_zoom, Combat.aim_amount());
		Scale *= FMath::Lerp(1.0, User.ads_mouse_scale, Combat.aim_amount());
	}
	const FVector2D Counts = Value.Get<FVector2D>() * Settings.mouse_sensitivity * Scale / Zoom;
	FRotator View = GetControlRotation().GetNormalized();
	View.Yaw += Counts.X;
	View.Pitch = FMath::Clamp(View.Pitch + Counts.Y, -Settings.max_pitch, Settings.max_pitch);
	View.Roll = 0.0;
	SetControlRotation(View);
}

void ARiotPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	ShowMenus();
	if (const ARiotCharacter* Body = Cast<ARiotCharacter>(GetPawn()))
	{
		riot::motion::MoveInput Input;
		Input.forward = (IsHeld("move_forward") || IsHeld("move_forward_alt") || bForwardTick) - IsHeld("move_back");
		Input.right = IsHeld("move_right") - IsHeld("move_left");
		Input.jump_pressed = bJumpPressed;
		Input.jump_held = IsHeld("jump") || IsHeld("jump_alt");
		Input.sprint = IsHeld("sprint");
		Input.crouch = IsHeld("crouch");
		if (ScriptedInput)
		{
			Input = *ScriptedInput;
			ScriptedInput->jump_pressed = false;
		}
		Input.yaw = FMath::DegreesToRadians(GetControlRotation().Yaw);
		Body->GetRiotMovement()->SetMoveInput(Input);

		riot::CombatInput Combat = Presses;
		Combat.fire = IsHeld("shoot");
		Combat.aim = IsHeld("aim");
		if (ScriptedCombat)
		{
			Combat = *ScriptedCombat;
		}
		URiotWeaponComponent* Weapon = Body->GetWeapon();
		Weapon->AdvanceRecoil(DeltaTime);
		const double MaxPitch = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().player.max_pitch;
		Combat.pitch = FMath::DegreesToRadians(FMath::Min(GetControlRotation().GetNormalized().Pitch + Weapon->GetRecoilOffset(), MaxPitch));
		Combat.view_time = ShownTime;
		Body->GetRiotMovement()->SetCombatInput(Combat);
	}
	bJumpPressed = bForwardTick = false;
	ShownTime = GetWorld()->GetSubsystem<URiotWorld>()->GetViewTime();
}
