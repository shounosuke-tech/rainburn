#include "RiotGunView.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RiotArt.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RiotGunModel.h"
#include "RiotMovementComponent.h"
#include "RiotDataSubsystem.h"
#include "RiotUnits.h"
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
// 揺れで銃が回る中心。銃床を当てた肩のあたり (銃の原点から)
const FVector Shoulder(-16.0, 0.0, -5.0);
// 素手と刀の揺れの重さ
constexpr double FistWeight = 0.5;
// 手がリロードの動きへ入る、戻る時間と、ボルトへ伸ばす時間 (秒)
constexpr double HandBlend = 0.14;
// 撃つなどした後、走る構えに戻るまで (秒)
constexpr double ReadyTime = 0.4;
// 撃った反動で遊底が下がる長さ (cm)
constexpr double KickSlide = 3.0;
// 遊底に掛けた手の向き。左手は横から、右手はひじを外へ出してつかむ
const FRotator LeftOnBolt(25.0, 30.0, 60.0);
const FRotator RightOnBolt(18.0, 0.0, -20.0);
// 手が移る途中で、銃をよけてふくらむ長さ (cm)
const FVector LeftArc(0.0, -5.0, -3.0);
const FVector RightArc(0.0, 4.0, 1.0);
// 手の中の散弾の位置
const FVector ShellInHand(3.5, 0.0, 0.6);
// gun_kick は元の画面のドット。銃が後ろへ下がる量に読み替える
constexpr double CmPerKick = 0.3;
// 組み立てる物の番号。銃は 0 から
constexpr int32 Fists = -1;
constexpr int32 Blade = -3;
// 右手の中の刀の向き
const FRotator BladeFacing(58.0, -14.0, 0.0);

#if !UE_BUILD_SHIPPING
// gun_motion.json の調整用。この秒数で1回りするリロードを、弾を使わずに見せ続ける。0 なら切る。
TAutoConsoleVariable<float> ShowReload(TEXT("riot.ShowReload"), 0.0f, TEXT("手元のリロードを、この秒数で繰り返し見せる (0 で切る)"));
#endif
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
	Layout.Add({Move, At, FQuat::Identity});
	return Part;
}

void URiotGunView::Add(EMove Move, bool bRound, const FVector& At, const FVector& SizeCm, const FLinearColor& Color, bool bGlowing)
{
	UStaticMeshComponent* Part = AddMesh(Move, bRound ? Cylinder : Cube, At);
	// 円柱は Z に長い形なので、X へ倒す。SizeCm は倒した後の大きさ。
	Part->SetRelativeRotation(bRound ? FRotator(90.0, 0.0, 0.0) : FRotator::ZeroRotator);
	Layout.Last().Turn = Part->GetRelativeRotation().Quaternion();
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
		Layout.Last().Turn = Part.Place.GetRotation();
		Made->SetRelativeScale3D(Part.Place.GetScale3D());
		if (Part.Look) { Made->SetMaterial(0, Part.Look); }
	}
	// 腕の素材は、出来上がった銃の握りに合わせてある。仮の銃では手袋の箱にする。
	if (!Model.bFinished || !AddArm(EMove::ArmR, TEXT("ArmR"), Model.GripR)) { Add(EMove::ArmR, false, Model.GripR, FVector(6, 5.5, 7), Glove); }
	if (Model.GripL && (!Model.bFinished || !AddArm(EMove::ArmL, TEXT("ArmL"), *Model.GripL))) { Add(EMove::ArmL, false, *Model.GripL, FVector(8, 7, 4), Glove); }
	bPump = Model.bPump;
	Hold = Model.GripL.Get(Model.GripR);
	// 1発ずつ込める銃で、手に持つ弾: 殻と、金属の底。飛ぶ弾を撃つ銃は、太い擲弾にする
	const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
	const auto Settings = Data.weapons.find(TCHAR_TO_UTF8(*FRiotGunModel::NameOf(Gun)));
	const bool bGrenade = Settings != Data.weapons.end() && !Settings->second.projectile.empty();
	const double Wide = bGrenade ? 3.6 : 1.9;
	Add(EMove::Shell, true, ShellInHand, FVector(bGrenade ? 5.4 : 4.6, Wide, Wide), bGrenade ? FLinearColor(0.57f, 0.25f, 0.023f) : FLinearColor(0.38f, 0.03f, 0.025f));
	Add(EMove::Shell, true, ShellInHand - FVector(2.6, 0.0, 0.0), FVector(1.2, Wide + 0.15, Wide + 0.15), FLinearColor(0.55f, 0.38f, 0.12f));
	SightHeight = Model.SightHeight;
	const FVector Flash = Model.Muzzle + FVector(5, 0, 0);
	Add(EMove::Flash, false, Flash, FVector(10, 7, 7), FLinearColor(6.0f, 3.0f, 0.8f), true);
	Light->SetRelativeLocation(Flash);
}

void URiotGunView::AdvanceSway(const FMinimalViewInfo& View, const URiotWeaponComponent& Weapon, double DeltaTime, double Weight)
{
	const ACharacter* Me = CastChecked<ACharacter>(GetOwner());
	const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
	const riot::Combat& Combat = Weapon.GetCombat();
	const bool bBusy = Weapon.Kick > 0.03 || Weapon.Swing > 0.0 || Combat.draw_share() > 0.0 || Combat.loadout.held().is_reloading();
	Ready = bBusy ? ReadyTime : FMath::Max(Ready - DeltaTime, 0.0);
	const riot::motion::MoveState& Move = CastChecked<URiotMovementComponent>(Me->GetCharacterMovement())->GetMoveState();
	riot::SwayInput Input;
	Input.velocity = RiotUnits::ToCore(FRotator(0.0, View.Rotation.Yaw, 0.0).UnrotateVector(Me->GetVelocity()));
	// 反動で跳ねた分は、手元の銃の跳ねで別に見せている。
	const FRotator Aim = Me->GetViewRotation().GetNormalized();
	Input.yaw = Aim.Yaw;
	Input.pitch = Aim.Pitch;
	Input.grounded = Me->GetCharacterMovement()->IsMovingOnGround();
	Input.sliding = Move.sliding;
	Input.crouching = Move.crouching;
	Input.aim = Combat.aim_amount();
	Input.relax = Ready > 0.0 ? 0.0 : 1.0;
	Sway.advance(DeltaTime, Data.sway, Data.player.sprint_speed, Weight, Input);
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
		ReloadShare = CycleHand = LastClock = 0.0;
		Reload = {};
	}
	const riot::WeaponState& State = Combat.loadout.held();
	const riot::WeaponSettings& Gun = State.get_settings();
	const riot::GunMotionSettings* Motion = Weapon.GetMotion();
	const double Aim = FMath::SmoothStep(0.0, 1.0, Combat.aim_amount());
	bool bReloading = Motion && State.is_reloading();
	bool bEmpty = Combat.is_reload_from_empty();
	double Progress = State.reload_progress();
#if !UE_BUILD_SHIPPING
	if (const double Loop = ShowReload.GetValueOnGameThread(); Loop > 0.0 && Motion && !Gun.uses_heat())
	{
		bReloading = bEmpty = true;
		Progress = FMath::Fmod(GetWorld()->GetTimeSeconds() / Loop, 1.0);
	}
#endif
	// スコープをのぞいている間は、手元の銃を隠す。
	const bool bShown = bFists || !Gun.scope || Combat.aim_amount() < 0.9;
	const auto Vector = [](const riot::Vec3& V) { return FVector(V.x, V.y, V.z); };
	const auto Rotator = [](const riot::Vec3& V) { return FRotator(V.x, V.y, V.z); };

	AdvanceSway(View, Weapon, DeltaTime, Motion ? Motion->weight : FistWeight);
	if (bReloading)
	{
		const double Clock = riot::reload_clock(*Motion, Progress, bEmpty);
		Reload = riot::reload_pose(*Motion, Clock, Gun.reload_one_by_one, bEmpty, Gun.slide_lock && State.ammo == 0);
		// 手の力が銃に伝わる: 抜くと引かれ、差すと押し上げられ、遊底で前後に揺れる。
		const auto Passed = [&](riot::ReloadBeat Beat) { return riot::reload_passed(*Motion, Beat, LastClock, Clock, bEmpty); };
		const double Give = 1.0 / Motion->weight;
		if (Passed(riot::ReloadBeat::MagOut)) { Sway.jolt(riot::Vec3{0.0, 0.0, -28.0} * Give, riot::Vec3{-35.0, 0.0, 25.0} * Give); }
		if (Passed(riot::ReloadBeat::MagIn)) { Sway.jolt(riot::Vec3{0.0, 0.0, 42.0} * Give, riot::Vec3{55.0, 10.0, -30.0} * Give); }
		if (Passed(riot::ReloadBeat::Tap)) { Sway.jolt(riot::Vec3{0.0, 0.0, 26.0} * Give, riot::Vec3{30.0, 0.0, -20.0} * Give); }
		if (Passed(riot::ReloadBeat::BoltPull)) { Sway.jolt(riot::Vec3{-30.0, 0.0, 0.0} * Give, riot::Vec3{20.0, 20.0, 0.0} * Give); }
		if (Passed(riot::ReloadBeat::BoltRelease)) { Sway.jolt(riot::Vec3{38.0, 0.0, 0.0} * Give, riot::Vec3{-45.0, -10.0, 0.0} * Give); }
		if (Gun.reload_one_by_one && Clock < LastClock) { Sway.jolt(riot::Vec3{10.0, 0.0, 20.0} * Give, riot::Vec3{25.0, 0.0, -15.0} * Give); }
		LastClock = Clock;
	}
	else
	{
		LastClock = 0.0;
	}
	// やめたときと込め終わりは、その形のまま元の構えへ戻す。
	ReloadShare = FMath::FInterpConstantTo(ReloadShare, bReloading ? 1.0 : 0.0, DeltaTime, 1.0 / HandBlend);
	const double Loading = FMath::SmoothStep(0.0, 1.0, ReloadShare);
	// のぞき込みは、弾倉の銃ではリロードの終わりまでに戻し、すぐ狙えるようにする。
	const double Lowered = !bReloading || Gun.reload_one_by_one ? Loading : FMath::Min(Loading, FMath::SmoothStep(0.0, 0.12, 1.0 - Progress));

	const bool bPose = Motion && ReloadShare > 0.0;
	FVector At = FMath::Lerp(HipAt, FVector(AimAhead, 0.0, -SightHeight), Aim * (1.0 - Lowered));
	At.X -= Weapon.Kick * Gun.gun_kick * CmPerKick;
	At.Z -= Combat.draw_share() * DrawDrop;
	FRotator Turn(Weapon.Kick * Gun.gun_kick * 0.35 * (1.0 - Aim * 0.8) - Combat.draw_share() * 35.0, 0.0, 0.0);
	if (bPose)
	{
		At += Vector(Reload.gun) * Loading;
		Turn += Rotator(Reload.gun_turn) * Loading;
	}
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
	// 揺れは肩を中心に回す。銃口が大きく、手元が小さく動く。
	FVector Drift = Vector(Sway.offset());
	const FQuat Tilt = Rotator(Sway.turn()).Quaternion();
	Drift += Turn.RotateVector(Shoulder - Tilt.RotateVector(Shoulder));
	At += Drift;
	Turn = (Turn.Quaternion() * Tilt).Rotator();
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
	// 遊底: 撃った反動、ポンプやボルト、リロードの終わりに引く動き。撃ち尽くすと下がったまま止まる銃もある。
	double Back = 0.0, Lift = 0.0;
	if (Motion)
	{
		const bool bCycles = !Gun.cycle_sound.empty();
		const bool bByHand = bCycles && Motion->rack_right_hand;
		double Stroke = 0.0;
		if (bByHand && Weapon.CycleShow > 0.0) { riot::bolt_stroke(*Motion, 1.0 - Weapon.CycleShow, Stroke, Lift); }
		else if (bCycles) { Stroke = FMath::Sin(Weapon.CycleShow * UE_DOUBLE_PI); }
		if (bReloading)
		{
			Stroke = FMath::Max(Stroke, Reload.bolt_back);
			Lift = FMath::Max(Lift, Reload.bolt_lift);
		}
		const bool bLocked = Gun.slide_lock && State.ammo == 0 && (!bReloading || LastClock < Motion->rack_at);
		Back = bLocked ? Motion->bolt_travel : FMath::Max(Stroke * Motion->bolt_travel, bCycles ? 0.0 : FMath::Min(Weapon.Kick * 1.5, 1.0) * KickSlide);
		// 撃つたびに手で動かす銃では、右手が先にボルトへ伸びる。
		const bool bReach = bByHand && (Weapon.CycleShow > 0.0 || (Weapon.GetCycleLeft() >= 0.0 && Weapon.GetCycleLeft() < HandBlend));
		CycleHand = FMath::FInterpConstantTo(CycleHand, bReach ? 1.0 : 0.0, DeltaTime, 1.0 / HandBlend);
	}

	FTransform Arms[2];
	FTransform Magazine;
	if (Motion)
	{
		const FVector Pulled(-Back, 0.0, 0.0);
		const FVector Bolt = Vector(riot::turn_about_bolt(*Motion, {Motion->bolt_grip[0], Motion->bolt_grip[1], Motion->bolt_grip[2]}, Lift)) + Pulled;
		const FVector Clip(Motion->mag_grip[0], Motion->mag_grip[1], Motion->mag_grip[2]);
		const FQuat ClipTurn = FRotator(Reload.mag_tilt * Loading, 0.0, 0.0).Quaternion();
		const FVector ClipMove = Vector(Reload.mag) * Loading;
		const auto Travel = [](const FTransform& From, const FTransform& To, double Share, const FVector& Arc) {
			return FTransform(FQuat::Slerp(From.GetRotation(), To.GetRotation(), Share), FMath::Lerp(From.GetLocation(), To.GetLocation(), Share) + Arc * FMath::Sin(Share * UE_DOUBLE_PI));
		};
		FTransform& Left = Arms[0];
		Left.SetLocation(Hold + (bPump ? Pulled : FVector::ZeroVector));
		const double ToClip = Reload.left_to_mag * Loading, ToBolt = Reload.left_to_bolt * Loading;
		if (ToClip > 0.0) { Left = Travel(Left, FTransform(ClipTurn, Clip + ClipMove + Vector(Reload.left_extra)), ToClip, LeftArc); }
		if (ToBolt > 0.0) { Left = Travel(Left, FTransform(LeftOnBolt, Bolt), ToBolt, LeftArc); }
		const double RightToBolt = FMath::Max(Reload.right_to_bolt * Loading, FMath::SmoothStep(0.0, 1.0, CycleHand));
		Arms[1] = FTransform(FVector::ZeroVector);
		for (int32 i = 0; i < Layout.Num(); ++i)
		{
			if (Layout[i].Move == EMove::ArmR) { Arms[1].SetLocation(Layout[i].At); }
		}
		if (RightToBolt > 0.0) { Arms[1] = Travel(Arms[1], FTransform(RightOnBolt, Bolt), RightToBolt, RightArc); }
		// 弾倉は、持った手を中心に傾く。
		Magazine = FTransform(ClipTurn, Clip + ClipMove - ClipTurn.RotateVector(Clip));
	}
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		FTransform Where(Layout[i].At);
		bool bPartShown = bShown;
		switch (Layout[i].Move)
		{
		case EMove::Magazine:
			Where = Where * Magazine;
			// 撃った後のロケットは、次の弾頭を手に取るまで空。
			if (!Gun.projectile.empty() && State.ammo == 0) { bPartShown = bShown && bReloading && LastClock > (Motion->out_at + Motion->in_at) * 0.5; }
			break;
		case EMove::Slide:
			if (Motion && Lift > 0.0)
			{
				Where.SetLocation(Vector(riot::turn_about_bolt(*Motion, {Where.GetLocation().X, Where.GetLocation().Y, Where.GetLocation().Z}, Lift)));
				Where.SetRotation(FRotator(0.0, 0.0, -Motion->bolt_turn[0] * Lift).Quaternion());
			}
			Where.AddToTranslation(FVector(-Back, 0.0, 0.0));
			break;
		case EMove::Blade: Where.SetRotation(FRotator(BladeTurn, 0.0, 0.0).Quaternion()); break;
		case EMove::Flash: bPartShown = bShown && Weapon.Flash > 0.0; break;
		case EMove::ArmL: Where = Arms[0]; break;
		case EMove::ArmR: Where = Arms[1]; break;
		case EMove::Shell:
			Where = Where * Arms[0];
			bPartShown = bShown && bReloading && Reload.holds_shell;
			break;
		case EMove::Fixed: break;
		}
		const bool bTurns = Layout[i].Move != EMove::Fixed && Layout[i].Move != EMove::Flash;
		Parts[i]->SetRelativeLocation(Where.GetLocation());
		// 箱と円柱は、組んだときの向きに重ねる。
		if (bTurns && Motion) { Parts[i]->SetRelativeRotation(Where.GetRotation() * Layout[i].Turn); }
		Parts[i]->SetVisibility(bPartShown);
	}
	Light->SetIntensity(static_cast<float>(bFists ? 0.0 : Weapon.Flash * 3000.0));
}
