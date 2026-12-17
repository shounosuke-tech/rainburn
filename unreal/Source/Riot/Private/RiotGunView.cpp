#include "RiotGunView.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RiotArt.h"
#include "RiotGunModel.h"
#include "RiotDataSubsystem.h"
#include "RiotUser.h"
#include "RiotWeaponComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
const FLinearColor Glove(0.10f, 0.08f, 0.16f);

// 手元の位置 (目から前、右、上、cm)
const FVector HipAt(34.0, 13.0, -14.0);
constexpr double AimAhead = 26.0;
constexpr double DrawDrop = 28.0;
constexpr double ReloadDrop = 7.0;
// gun_kick は元の画面のドット。銃が後ろへ下がる量に読み替える
constexpr double CmPerKick = 0.3;
// 組み立てる物の番号。銃は 0 から
constexpr int32 Fists = -1;
constexpr int32 Blade = -3;
// 右手の中の刀の向き
const FRotator BladeFacing(58.0, -14.0, 0.0);
} // namespace

URiotGunView::URiotGunView()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlatLook(TEXT("/Game/Greybox/M_Flat"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowLook(TEXT("/Game/Greybox/M_Glow"));
	Cube = CubeMesh.Object;
	Cylinder = CylinderMesh.Object;
	Flat = FlatLook.Object;
	Glow = GlowLook.Object;
}

UStaticMeshComponent* URiotGunView::AddMesh(EMove Move, UStaticMesh* Mesh, const FVector& At)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(false);
	Part->SetOnlyOwnerSee(true);
	Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	Part->SetLightingChannels(true, true, false);
	Part->SetupAttachment(this);
	Part->SetRelativeLocation(At);
	Part->RegisterComponent();
	Parts.Add(Part);
	Layout.Add({Move, At});
	return Part;
}

void URiotGunView::Add(EMove Move, bool bRound, const FVector& At, const FVector& SizeCm, const FLinearColor& Color, bool bGlowing)
{
	UStaticMeshComponent* Part = AddMesh(Move, bRound ? Cylinder : Cube, At);
	// 円柱は Z に長い形なので、X へ倒す。SizeCm は倒した後の大きさ。
	Part->SetRelativeRotation(bRound ? FRotator(90.0, 0.0, 0.0) : FRotator::ZeroRotator);
	Part->SetRelativeScale3D((bRound ? FVector(SizeCm.Z, SizeCm.Y, SizeCm.X) : SizeCm) / 100.0);
	UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(bGlowing ? Glow : Flat, this);
	Look->SetVectorParameterValue("Color", Color);
	Part->SetMaterial(0, Look);
}

bool URiotGunView::AddArm(EMove Move, const TCHAR* Part, const FVector& At)
{
	const std::vector<std::string>& Names = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.characters;
	UStaticMesh* Arm = RiotArt::Find<UStaticMesh>(TEXT("Characters"), UTF8_TO_TCHAR(Names[static_cast<size_t>(Character)].c_str()), TEXT("SK"), Part);
	if (!Arm) { Arm = RiotArt::Find<UStaticMesh>(TEXT("Characters"), TEXT("runner"), TEXT("SK"), Part); }
	return Arm && AddMesh(Move, Arm, At);
}

void URiotGunView::Build(int32 Gun)
{
	for (UStaticMeshComponent* Part : Parts)
	{
		Part->DestroyComponent();
	}
	Parts.Reset();
	Layout.Reset();
	Built = Gun;
	if (!Light)
	{
		Light = NewObject<UPointLightComponent>(GetOwner());
		Light->SetupAttachment(this);
		Light->SetLightColor(FLinearColor(1.0f, 0.7f, 0.35f));
		Light->SetAttenuationRadius(500.0f);
		Light->SetCastShadows(false);
		Light->SetIntensity(0.0f);
		Light->RegisterComponent();
		// 暗い路地でも手元の形が見えるよう、手元だけを照らす弱い光を目の上に置く。
		UPointLightComponent* Fill = NewObject<UPointLightComponent>(GetOwner());
		Fill->SetupAttachment(this);
		Fill->SetRelativeLocation(FVector(-25.0, -35.0, 45.0));
		Fill->SetIntensityUnits(ELightUnits::Candelas);
		Fill->SetIntensity(0.9f);
		Fill->SetLightColor(FLinearColor(0.85f, 0.9f, 1.0f));
		Fill->SetAttenuationRadius(200.0f);
		Fill->SetCastShadows(false);
		Fill->SetLightingChannels(false, true, false);
		Fill->RegisterComponent();
	}
	if (Gun < 0)
	{
		if (UStaticMesh* Mesh = Gun == Blade ? RiotArt::Find<UStaticMesh>(TEXT("Gear"), TEXT("blade"), TEXT("SM"), TEXT("Body")) : nullptr)
		{
			AddMesh(EMove::Fixed, Mesh, FVector(0, 4, 0))->SetRelativeRotation(BladeFacing);
		}
		if (AddArm(EMove::Fixed, TEXT("FistR"), FVector(0, 4, 0)) && AddArm(EMove::Slide, TEXT("FistL"), FVector(4, -30, 1)))
		{
			return;
		}
		Add(EMove::Fixed, false, FVector(0, 4, 0), FVector(11, 9, 9), Glove);
		Add(EMove::Fixed, true, FVector(-18, 5, -3), FVector(26, 7, 7), Glove * 1.8f);
		// 左の拳。殴っても動かさない
		Add(EMove::Slide, false, FVector(4, -30, 1), FVector(11, 9, 9), Glove);
		Add(EMove::Slide, true, FVector(-14, -31, -2), FVector(26, 7, 7), Glove * 1.8f);
		return;
	}
	const FRiotGunModel Model = FRiotGunModel::Make(this, FRiotGunModel::NameOf(Gun));
	for (const FRiotGunModel::FPart& Part : Model.Parts)
	{
		using EGunMove = FRiotGunModel::EMove;
		const EMove Move = Part.Move == EGunMove::Magazine ? EMove::Magazine : Part.Move == EGunMove::Slide ? EMove::Slide : Part.Move == EGunMove::Blade ? EMove::Blade : EMove::Fixed;
		UStaticMeshComponent* Made = AddMesh(Move, Part.Mesh, Part.Place.GetLocation());
		Made->SetRelativeRotation(Part.Place.GetRotation());
		Made->SetRelativeScale3D(Part.Place.GetScale3D());
		if (Part.Look) { Made->SetMaterial(0, Part.Look); }
	}
	// 腕の素材は、出来上がった銃の握りに合わせてある。仮の銃では手袋の箱にする。
	if (!Model.bFinished || !AddArm(EMove::Fixed, TEXT("ArmR"), Model.GripR)) { Add(EMove::Fixed, false, Model.GripR, FVector(6, 5.5, 7), Glove); }
	if (Model.GripL && (!Model.bFinished || !AddArm(Model.bPump ? EMove::Slide : EMove::Fixed, TEXT("ArmL"), *Model.GripL))) { Add(EMove::Fixed, false, *Model.GripL, FVector(8, 7, 4), Glove); }
	SightHeight = Model.SightHeight;
	const FVector Flash = Model.Muzzle + FVector(5, 0, 0);
	Add(EMove::Flash, false, Flash, FVector(10, 7, 7), FLinearColor(6.0f, 3.0f, 0.8f), true);
	Light->SetRelativeLocation(Flash);
}

void URiotGunView::Place(const FMinimalViewInfo& View, const URiotWeaponComponent& Weapon, double DeltaTime)
{
	const riot::Combat& Combat = Weapon.GetCombat();
	const bool bFists = Combat.loadout.is_holstered();
	const bool bBlade = bFists && Combat.abilities.blade();
	const int32 Wanted = bBlade ? Blade : bFists ? Fists : Combat.loadout.held_gun();
	if (Wanted != Built || Character != Combat.get_character())
	{
		Character = Combat.get_character();
		Build(Wanted);
	}
	const riot::WeaponState& State = Combat.loadout.held();
	const riot::WeaponSettings& Gun = State.get_settings();
	const double Aim = FMath::SmoothStep(0.0, 1.0, Combat.aim_amount());
	const double Progress = State.reload_progress();
	const double Reloading = !State.is_reloading() ? 0.0 : Gun.reload_one_by_one ? 1.0 : FMath::Clamp(FMath::Min(Progress, 1.0 - Progress) / 0.15, 0.0, 1.0);
	// スコープをのぞいている間は、手元の銃を隠す。
	const bool bShown = bFists || !Gun.scope || Combat.aim_amount() < 0.9;

	FVector At = FMath::Lerp(HipAt, FVector(AimAhead, 0.0, -SightHeight), Aim * (1.0 - Reloading));
	At.X -= Weapon.Kick * Gun.gun_kick * CmPerKick;
	At.Z -= Combat.draw_share() * DrawDrop + Reloading * ReloadDrop;
	FRotator Turn(Weapon.Kick * Gun.gun_kick * 0.35 * (1.0 - Aim * 0.8) - Combat.draw_share() * 35.0, 0.0, Reloading * -18.0);
	if (bFists)
	{
		const double Swing = FMath::Sin(Weapon.Swing * UE_DOUBLE_PI);
		At = HipAt + FVector(6.0, 2.0, -Combat.draw_share() * DrawDrop);
		At += Weapon.SwingKind == riot::Melee::Punch ? FVector(24.0, -8.0, 7.0) * Swing : FVector(-8.0, 6.0, -10.0) * Swing;
		Turn = FRotator::ZeroRotator;
		if (bBlade)
		{
			// 右上から左下へ斬る。
			At = HipAt + FVector(8.0, 4.0, 2.0 - Combat.draw_share() * DrawDrop) + FVector(16.0, -16.0, 4.0) * Swing;
			Turn = FRotator(-62.0, -55.0, -35.0) * Swing;
		}
	}
	// 左手で持つときは、手元をまるごと左右に裏返す。
	const bool bLeft = URiotUser::Get().GetSettings().left_handed;
	if (bLeft)
	{
		At.Y = -At.Y;
		Turn = FRotator(Turn.Pitch, -Turn.Yaw, -Turn.Roll);
	}
	SetWorldScale3D(FVector(1.0, bLeft ? -1.0 : 1.0, 1.0));
	SetWorldLocationAndRotation(View.Location + View.Rotation.RotateVector(At), View.Rotation.Quaternion() * Turn.Quaternion());

	BladeTurn = FMath::Fmod(BladeTurn + State.spin * 2400.0 * DeltaTime, 360.0);
	// 撃ち尽くすと、遊底が下がったまま止まる。
	const bool bCycles = !Gun.cycle_sound.empty();
	const double Slide = bFists ? 0.0 : Gun.slide_lock && State.ammo == 0 ? 1.0 : bCycles ? FMath::Sin(Weapon.CycleShow * UE_DOUBLE_PI) : FMath::Min(Weapon.Kick * 1.5, 1.0);
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		FVector Where = Layout[i].At;
		bool bPartShown = bShown;
		switch (Layout[i].Move)
		{
		case EMove::Magazine:
			if (State.is_reloading())
			{
				// 抜いて下へ落とし、下から入れる。
				const double Out = Progress < 0.5 ? (Progress - 0.15) / 0.15 : (0.7 - Progress) / 0.15;
				Where.Z -= FMath::Clamp(Out, 0.0, 1.0) * 30.0;
			}
			break;
		case EMove::Slide: Where.X -= Slide * (bCycles ? 9.0 : 3.0); break;
		case EMove::Blade: Parts[i]->SetRelativeRotation(FRotator(BladeTurn, 0.0, 0.0)); break;
		case EMove::Flash: bPartShown = bShown && Weapon.Flash > 0.0; break;
		case EMove::Fixed: break;
		}
		Parts[i]->SetRelativeLocation(Where);
		Parts[i]->SetVisibility(bPartShown);
	}
	Light->SetIntensity(static_cast<float>(bFists ? 0.0 : Weapon.Flash * 3000.0));
}
