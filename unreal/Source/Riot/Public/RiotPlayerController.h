#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RiotCore/Combat.h"
#include "RiotCore/MoveState.h"
#include "RiotPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

// キーとマウスを読み、体へ渡す。
UCLASS()
class RIOT_API ARiotPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ARiotPlayerController();
	virtual void PlayerTick(float DeltaTime) override;

	// テストが、キーの代わりに操作を入れる。向きはこの値ではなく、画面の向き (SetControlRotation) を使う。
	TOptional<riot::motion::MoveInput> ScriptedInput;
	TOptional<riot::CombatInput> ScriptedCombat;

	// 待合室で選んだキャラクターを、部屋に知らせる。
	UFUNCTION(Server, Reliable)
	void ServerChooseCharacter(uint8 Index);

	// 開発用: 一覧の次のキャラクターに替える。
	UFUNCTION(Server, Reliable)
	void ServerNextCharacter();

protected:
	virtual void SetupInputComponent() override;
	// 抜けた人の体は消さず、ボットが引き継ぐ。
	virtual void PawnLeavingGame() override;

private:
	bool IsHeld(FName Action) const;
	void Look(const FInputActionValue& Value);
	void Select(int32 Slot);
	// 設定のキーを入力に結び付ける。
	void MapKeys();
	void ShowMenus();

	// 操作の名前 (Godot 版の Input Map と同じ) と入力。キーの初期設定は cpp の表。
	UPROPERTY()
	TMap<FName, TObjectPtr<UInputAction>> Actions;
	UPROPERTY()
	TObjectPtr<UInputMappingContext> Mapping;

	bool bJumpPressed = false;
	// ホイールで前へ: 1目盛りにつき、1回の更新だけ前へ進む
	bool bForwardTick = false;
	// 押した回数と、選んだ枠
	riot::CombatInput Presses;
	// 前のフレームで、他の人の体を映した時刻。いま押した人が見ていた場面
	double ShownTime = 0.0;
};
