#include "RiotTitle.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "RiotMapActor.h"
#include "RiotMenus.h"
#include "RiotSession.h"
#include "RiotShowcase.h"

ARiotTitleController::ARiotTitleController() { PlayerCameraManagerClass = ARiotCameraManager::StaticClass(); }

void ARiotTitleController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	URiotMenus* Menus = GetLocalPlayer() ? GetLocalPlayer()->GetSubsystem<URiotMenus>() : nullptr;
	if (!Menus) { return; }
	// 部屋に入れなかったときは、理由の見える画面から始める。
	const URiotSession* Session = Menus->GetSession();
	if (Menus->GetPage() == ERiotPage::None && !Session->Message.IsEmpty()) { Menus->SetBase(ERiotPage::Versus); }
	Menus->SetBase(ERiotPage::Title);
}

ARiotTitleMode::ARiotTitleMode()
{
	PlayerControllerClass = ARiotTitleController::StaticClass();
	DefaultPawnClass = nullptr;
	// 体は出さない。
	bStartPlayersAsSpectators = true;
}

void ARiotTitleMode::StartPlay()
{
	Super::StartPlay();
	GetWorld()->SpawnActor<ARiotMapActor>()->SetMap("alley");
}
