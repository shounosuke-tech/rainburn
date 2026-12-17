#include "RiotFigure.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "RiotArt.h"
#include "RiotGunModel.h"
#include "TwoBoneIK.h"

namespace
{
// 動きが切り替わる速さ (1/秒)
constexpr double SwitchRate = 8.0;
constexpr double StillSpeed = 30.0;
// 瞬間移動とみなす速さ (cm/s)
constexpr double TeleportSpeed = 3000.0;
// しゃがみきったときの、背中の前への傾き (度)
constexpr double CrouchLean = 38.0;
// 倒れきるまでの時間 (秒) と、横たわったときの背中の厚み (cm)
constexpr double FallTime = 0.45;
constexpr double LyingHeight = 14.0;
// 撃たれた瞬間の、赤の濃さ
constexpr double FlashCover = 0.5;
constexpr double SwingTime = 0.25;
// していることが混ざる速さ (1/秒)
constexpr double ActRate = 7.0;
// リロードで左手が腰と銃を1往復する時間 (秒) と、銃を傾ける角度 (度)
constexpr double FetchTime = 1.1;
constexpr double ReloadDip = 24.0;
// 滑り込みで、背中を後ろへ倒す角度 (度)
constexpr double SlideLean = 24.0;
const FVector HeadMiddle(0.0, 2.0, 170.0);

// 体の座標 (前 +Y、左 +X) での、銃の座標 (前 +X、右 +Y)
const FQuat GunFacing(FVector::UpVector, UE_DOUBLE_HALF_PI);

UAnimSequence* LoadClip(const TCHAR* Path)
{
	return LoadObject<UAnimSequence>(nullptr, *(FString(TEXT("/Game/Characters/Mannequins/Anims/Rifle/")) + Path));
}

// 骨の並び。親は必ず子より前にある。
struct FRig
{
	explicit FRig(FCompactPose& InPose) : Pose(InPose)
	{
		World.SetNum(Pose.GetNumBones());
		Refresh();
	}

	FCompactPose& Pose;
	TArray<FTransform, TInlineAllocator<128>> World;

	void Refresh()
	{
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
			World[Bone.GetInt()] = Parent.IsValid() ? Pose[Bone] * World[Parent.GetInt()] : Pose[Bone];
		}
	}
	FCompactPoseBoneIndex Find(const TCHAR* Name) const
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}
	FTransform& At(FCompactPoseBoneIndex Bone) { return World[Bone.GetInt()]; }
	void Set(FCompactPoseBoneIndex Bone, const FTransform& Where)
	{
		const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
		Pose[Bone] = Parent.IsValid() ? Where.GetRelativeTransform(At(Parent)) : Where;
		Pose[Bone].NormalizeRotation();
	}
	// 付け根、関節、先の3つの骨で、先を To へ届かせる。
	void Reach(const TCHAR* Root, const TCHAR* Joint, const TCHAR* End, const FVector& To, const FVector& Bend)
	{
		const FCompactPoseBoneIndex A = Find(Root), B = Find(Joint), C = Find(End);
		FTransform First = At(A), Second = At(B), Third = At(C);
		AnimationCore::SolveTwoBoneIK(First, Second, Third, Second.GetLocation() + Bend, To, false, 1.0, 1.0);
		Set(A, First);
		At(A) = First;
		Set(B, Second);
		At(B) = Second;
		Set(C, Third);
		Refresh();
	}
	// 手のひらの真ん中
	FVector Palm(bool bLeft)
	{
		const FVector Hand = At(Find(bLeft ? TEXT("hand_l") : TEXT("hand_r"))).GetLocation();
		const FVector Index = At(Find(bLeft ? TEXT("index_01_l") : TEXT("index_01_r"))).GetLocation();
		const FVector Pinky = At(Find(bLeft ? TEXT("pinky_01_l") : TEXT("pinky_01_r"))).GetLocation();
		const FVector Out = ((Index - Hand) ^ (Pinky - Hand)).GetSafeNormal() * (bLeft ? 1.0 : -1.0);
		return FMath::Lerp(Hand, (Index + Pinky) * 0.5, 0.85) + Out * 3.0;
	}
};

struct FFigureProxy : public FAnimInstanceProxy
{
	using FAnimInstanceProxy::FAnimInstanceProxy;

	FRiotFigureState State;
	TArray<URiotFigureAnim::FClip> Clips;

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const URiotFigureAnim* Anim = CastChecked<URiotFigureAnim>(Instance);
		State = Anim->State;
		Clips = Anim->Clips;
	}

	static void Sample(const URiotFigureAnim::FClip& Clip, FPoseContext& Out)
	{
		FAnimationPoseData Data(Out);
		Clip.Sequence->GetAnimationPose(Data, FAnimExtractContext(Clip.Time, true));
		// 進むのは体の持ち主。動きの中の移動は使わない。
		const FCompactPoseBoneIndex Root(0);
		Out.Pose[Root] = Out.Pose.GetRefPose(Root);
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (Clips.Num() != URiotFigureAnim::ClipCount)
		{
			Output.ResetToRefPose();
			return true;
		}
		double Total = 0.0;
		for (const URiotFigureAnim::FClip& Clip : Clips)
		{
			if (Clip.Weight < 0.01) { continue; }
			Total += Clip.Weight;
			if (Total == Clip.Weight)
			{
				Sample(Clip, Output);
				continue;
			}
			FPoseContext Other(Output);
			Sample(Clip, Other);
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				Output.Pose[Bone].BlendWith(Other.Pose[Bone], static_cast<float>(Clip.Weight / Total));
			}
		}
		FPoseContext Aim(Output);
		Sample(Clips[URiotFigureAnim::Idle], Aim);
		FRig Aimed(Aim.Pose);
		FRig Rig(Output.Pose);

		// 上半身は、足の動きに関係なく狙いの構え。向きは体を基準に決める。
		const FCompactPoseBoneIndex Waist = Rig.Find(TEXT("spine_01"));
		TArray<bool, TInlineAllocator<128>> Upper;
		Upper.Init(false, Output.Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Output.Pose.GetParentBoneIndex(Bone);
			Upper[Bone.GetInt()] = Bone == Waist || (Parent.IsValid() && Upper[Parent.GetInt()]);
			if (Upper[Bone.GetInt()]) { Output.Pose[Bone] = Aim.Pose[Bone]; }
		}
		const double Lean = FMath::Lerp(State.Crouch * CrouchLean + FMath::Min(State.Velocity.X * 0.012, 8.0), -SlideLean, State.Slide) + State.Climb * 10.0;
		const auto Tilt = [&](const TCHAR* Name, double Degrees) {
			const FCompactPoseBoneIndex Bone = Rig.Find(Name);
			const FTransform Place = Output.Pose[Bone] * Rig.At(Output.Pose.GetParentBoneIndex(Bone));
			Rig.Set(Bone, FTransform(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Degrees)) * Aimed.At(Bone).GetRotation(), Place.GetLocation()));
			Rig.Refresh();
		};
		Tilt(TEXT("spine_01"), State.Pitch * 0.15 - Lean * 0.6);
		Tilt(TEXT("spine_02"), State.Pitch * 0.3 - Lean);
		Tilt(TEXT("spine_03"), State.Pitch * 0.5 - Lean);
		Tilt(TEXT("spine_04"), State.Pitch * 0.7 - Lean * 0.7);
		Tilt(TEXT("spine_05"), State.Pitch - Lean * 0.4);
		for (const TCHAR* Name : {TEXT("clavicle_l"), TEXT("clavicle_r"), TEXT("neck_01")}) { Tilt(Name, State.Pitch); }

		// 見える頭を、当たりの頭に重ねる。横は体ごと、縦は腰を下げて脚を曲げる。
		const FCompactPoseBoneIndex Head = Rig.Find(TEXT("head")), Hips = Rig.Find(TEXT("pelvis"));
		FTransform HeadRef = FTransform::Identity;
		for (FCompactPoseBoneIndex Bone = Head; Bone.IsValid(); Bone = Output.Pose.GetParentBoneIndex(Bone)) { HeadRef = HeadRef * Output.Pose.GetRefPose(Bone); }
		const FVector Middle = Rig.At(Head).TransformPosition(HeadRef.InverseTransformPosition(HeadMiddle));
		const FVector Move = FVector(0.0, 0.0, State.HeadHeight / State.Scale) - Middle;
		FVector Feet[2];
		const TCHAR* Ankles[2] = {TEXT("foot_l"), TEXT("foot_r")};
		for (int32 i = 0; i < 2; ++i)
		{
			const double Side = i == 0 ? 1.0 : -1.0;
			// しゃがむほど、足を前後と左右に開く。
			Feet[i] = Rig.At(Rig.Find(Ankles[i])).GetLocation() + FVector(Move.X + Side * State.Crouch * 5.0, Move.Y + State.Crouch * (i == 0 ? 22.0 : -14.0), 0.0);
		}
		FTransform Pelvis = Rig.At(Hips);
		Pelvis.AddToTranslation(Move);
		Rig.Set(Hips, Pelvis);
		Rig.Refresh();
		// 頭と胸から見た、手足の行き先。体の左が +X、前が +Y。
		const FVector Chest = FVector(0.0, 0.0, State.HeadHeight / State.Scale - 32.0);
		const auto Arm = [&](bool bLeft, const FVector& To, double Share) {
			if (Share <= 0.01) { return; }
			const double Side = bLeft ? 1.0 : -1.0;
			const FVector Wrist = Rig.At(Rig.Find(bLeft ? TEXT("hand_l") : TEXT("hand_r"))).GetLocation();
			const FVector Goal = Chest + FVector(To.X * Side, To.Y, To.Z);
			if (bLeft) { Rig.Reach(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), FMath::Lerp(Wrist, Goal, Share), FVector(24.0, -6.0, -30.0)); }
			else { Rig.Reach(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), FMath::Lerp(Wrist, Goal, Share), FVector(-24.0, -6.0, -30.0)); }
		};
		if (State.Slide > 0.0)
		{
			// 左足を前へ投げ出し、右足は畳む。
			Feet[0] = FMath::Lerp(Feet[0], FVector(Feet[0].X, 78.0, 11.0), State.Slide);
			Feet[1] = FMath::Lerp(Feet[1], FVector(Feet[1].X - 6.0, 22.0, 13.0), State.Slide);
		}
		Feet[1] = FMath::Lerp(Feet[1], FVector(-4.0, 88.0, 82.0), State.Kick);
		if (State.Limp > 0.0)
		{
			// 力の抜けた脚: 片方だけ膝が立ち、開く。
			Feet[0] += FVector(12.0, -6.0, 4.0) * State.Limp;
			Feet[1] += FVector(-14.0, 22.0, 24.0) * State.Limp;
		}
		if (!State.bInAir || State.Limp > 0.0)
		{
			Rig.Reach(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), Feet[0], FVector(14.0, 60.0, 0.0));
			Rig.Reach(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), Feet[1], FVector(-14.0, 60.0, 0.0));
		}
		if (!State.bArmed)
		{
			// 素手の構え。突きは右手を伸ばす。
			Arm(false, FMath::Lerp(FVector(13.0, 30.0, 4.0), FVector(2.0, 66.0, 12.0), State.Punch), 1.0 - State.Limp);
			Arm(true, FMath::Lerp(FVector(13.0, 38.0, 8.0), FVector(12.0, 20.0, 2.0), State.Punch), 1.0 - State.Limp);
		}
		Arm(false, FVector(58.0, 16.0, 6.0), State.Limp);
		Arm(true, FVector(52.0, 26.0, 26.0), State.Limp);
		Arm(true, FVector(16.0, 40.0, 62.0), State.Climb);
		if (State.GripL && State.Limp <= 0.0 && State.Climb <= 0.01)
		{
			const FQuat Facing = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(State.Pitch - State.Reload * ReloadDip)) * GunFacing;
			const FVector Grip = FMath::Lerp(Rig.Palm(false) + Facing.RotateVector(*State.GripL - State.GripR), Chest + FVector(20.0, 10.0, -42.0), State.Fetch);
			const FVector Wrist = Rig.At(Rig.Find(TEXT("hand_l"))).GetLocation();
			Rig.Reach(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), Grip + Wrist - Rig.Palm(true), FVector(20.0, 0.0, -30.0));
		}
		return true;
	}
};
} // namespace

FAnimInstanceProxy* URiotFigureAnim::CreateAnimInstanceProxy()
{
	return new FFigureProxy(this);
}

void URiotFigureAnim::NativeInitializeAnimation()
{
	if (!Sequences.IsEmpty())
	{
		return;
	}
	const auto Add = [this](const FString& Path, double Way) {
		UAnimSequence* Sequence = LoadClip(*Path);
		if (!Sequence) { return; }
		Sequences.Add(Sequence);
		FClip Clip;
		Clip.Sequence = Sequence;
		Clip.Way = Way;
		Clip.Speed = Sequence->ExtractRootMotionFromRange(0.0, Sequence->GetPlayLength(), FAnimExtractContext()).GetTranslation().Size2D() / Sequence->GetPlayLength();
		Clips.Add(Clip);
	};
	Add(TEXT("MF_Rifle_Idle_ADS"), 0.0);
	Add(TEXT("Jump/MM_Rifle_Jump_Fall_Loop"), 0.0);
	const TPair<const TCHAR*, double> Ways[] = {{TEXT("Fwd"), 0.0}, {TEXT("Fwd_Right"), 45.0}, {TEXT("Right"), 90.0}, {TEXT("Bwd_Right"), 135.0}, {TEXT("Bwd"), 180.0}, {TEXT("Bwd_Left"), -135.0}, {TEXT("Left"), -90.0}, {TEXT("Fwd_Left"), -45.0}};
	for (const TCHAR* Gait : {TEXT("Walk"), TEXT("Jog")})
	{
		for (const TPair<const TCHAR*, double>& Way : Ways) { Add(FString::Printf(TEXT("%s/MF_Rifle_%s_%s"), Gait, Gait, Way.Key), Way.Value); }
	}
	if (Clips.Num() == ClipCount) { Clips[Idle].Weight = 1.0; }
}

void URiotFigureAnim::NativeUpdateAnimation(float DeltaSeconds)
{
	if (Clips.Num() != ClipCount)
	{
		return;
	}
	const double Speed = State.Velocity.Size();
	const double Way = FMath::RadiansToDegrees(FMath::Atan2(State.Velocity.Y, State.Velocity.X));
	int32 Wanted = Idle;
	// 壁登りは、走る脚で壁を蹴る。
	if (State.Climb > 0.5) { Wanted = Jog; }
	else if (State.Slide > 0.5 || State.Limp > 0.0) { Wanted = Idle; }
	else if (State.bInAir) { Wanted = Fall; }
	else if (Speed > StillSpeed) { Wanted = (Speed > (Clips[Walk].Speed + Clips[Jog].Speed) * 0.5 ? Jog : Walk) + (FMath::RoundToInt(Way / 45.0) + 8) % 8; }
	for (int32 i = 0; i < Clips.Num(); ++i)
	{
		FClip& Clip = Clips[i];
		Clip.Weight = FMath::FInterpConstantTo(Clip.Weight, i == Wanted ? 1.0 : 0.0, static_cast<double>(DeltaSeconds), SwitchRate);
		const double Rate = i >= Walk ? FMath::Clamp(Speed / FMath::Max(Clip.Speed, 1.0), 0.4, 1.8) : 1.0;
		Clip.Time = FMath::Fmod(Clip.Time + DeltaSeconds * Rate, static_cast<double>(Clip.Sequence->GetPlayLength()));
	}
}

URiotFigure::URiotFigure()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetOwnerNoSee(true);
	SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	SetBodyScale(1.0);
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	bEnableUpdateRateOptimizations = true;
}

void URiotFigure::SetBodyScale(double Scale)
{
	// 体は、頭の当たりの大きさに合わせて少し縮めて映す。
	SetRelativeScale3D(FVector(FRiotFigureState().Scale * Scale));
}

void URiotFigure::SetGlow(const FLinearColor& Color)
{
	if (Color == Glow) { return; }
	Glow = Color;
	// 共通の材質 M_Surface の Aura
	SetCustomPrimitiveDataVector3(1, FVector(Color.R, Color.G, Color.B));
}

bool URiotFigure::Wear(const FString& Name)
{
	USkeletalMesh* Mesh = RiotArt::Find<USkeletalMesh>(TEXT("Characters"), Name, TEXT("SK"), TEXT("Body"));
	if (!Mesh)
	{
		return false;
	}
	SetSkeletalMesh(Mesh);
	SetAnimInstanceClass(URiotFigureAnim::StaticClass());
	return true;
}

void URiotFigure::Swing(bool bKick)
{
	SwingLeft = SwingTime;
	bKicking = bKick;
}

void URiotFigure::SetFeet(const FVector& Place)
{
	// 倒れ始めはゆっくり、床に着く前がいちばん速い。
	const double Amount = Down * Down;
	Feet = Place;
	SetRelativeLocationAndRotation(Feet + FVector(0.0, 0.0, Amount * LyingHeight), FQuat(FRotator(Amount * 88.0, 0.0, 0.0)) * FQuat(FRotator(0.0, -90.0, 0.0)));
}

void URiotFigure::Fall(double DeltaTime, bool bDown)
{
	Down = bDown ? FMath::Min(Down + DeltaTime / FallTime, 1.0) : 0.0;
	SetFeet(Feet);
	if (FlashLeft > 0.0)
	{
		FlashLeft = FMath::Max(FlashLeft - DeltaTime, 0.0);
		// 共通の材質 M_Surface の Hit
		SetCustomPrimitiveDataFloat(0, static_cast<float>(FlashCover * FlashLeft / FlashTime));
	}
}

void URiotFigure::Hold(const FString& Gun)
{
	if (Gun == Held)
	{
		return;
	}
	Held = Gun;
	for (UStaticMeshComponent* Part : GunParts) { Part->DestroyComponent(); }
	GunParts.Reset();
	GunPlaces.Reset();
	Now.GripL.Reset();
	FRiotGunModel Model;
	if (Gun == BladeName)
	{
		if (UStaticMesh* Blade = RiotArt::Find<UStaticMesh>(TEXT("Gear"), BladeName, TEXT("SM"), TEXT("Body"))) { Model.Parts.Add({FRiotGunModel::EMove::Fixed, Blade}); }
	}
	else
	{
		Model = FRiotGunModel::Make(this, Gun);
	}
	if (Model.Parts.IsEmpty())
	{
		return;
	}
	Now.GripR = Model.GripR;
	Now.GripL = Model.GripL;
	for (const FRiotGunModel::FPart& Part : Model.Parts)
	{
		UStaticMeshComponent* Made = FRiotGunModel::Attach(Part, this);
		Made->SetOwnerNoSee(bOwnerNoSee);
		Made->RegisterComponent();
		GunParts.Add(Made);
		GunPlaces.Add(Part.Place);
	}
	Pose(Now);
}

void URiotFigure::Pose(const FRiotFigureState& State)
{
	const FVector GripR = Now.GripR;
	const TOptional<FVector> GripL = Now.GripL;
	Now = State;
	Now.GripR = GripR;
	Now.GripL = GripL;
	Now.bArmed = !GunParts.IsEmpty();
	Now.Scale = GetRelativeScale3D().X;
	if (URiotFigureAnim* Anim = Cast<URiotFigureAnim>(GetAnimInstance()))
	{
		Anim->State = Now;
	}
	if (GunParts.IsEmpty() || !GetSkeletalMeshAsset())
	{
		return;
	}
	// 銃の向きは、手の骨ではなく狙いに合わせる。手のひらの位置は動きの計算と同じ式。
	const auto Bone = [this](const TCHAR* Name) { return GetSocketTransform(Name, RTS_Component).GetLocation(); };
	const FVector Hand = Bone(TEXT("hand_r")), Index = Bone(TEXT("index_01_r")), Pinky = Bone(TEXT("pinky_01_r"));
	const FVector Palm = FMath::Lerp(Hand, (Index + Pinky) * 0.5, 0.85) - ((Index - Hand) ^ (Pinky - Hand)).GetSafeNormal() * 3.0;
	FQuat Facing = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Now.Pitch - Now.Reload * ReloadDip - Now.Limp * 60.0)) * GunFacing;
	if (Held == BladeName)
	{
		// 刀は肩の前に立てて構え、右上から左下へ振る。
		const double Cut = FMath::Sin(SwingLeft / SwingTime * UE_DOUBLE_PI);
		Facing = Facing * FRotator(FMath::Lerp(55.0, -20.0, Cut), FMath::Lerp(20.0, -70.0, Cut), FMath::Lerp(0.0, -60.0, Cut)).Quaternion();
	}
	const FVector Place = Palm - Facing.RotateVector(GripR);
	const FTransform Gun(Facing, Place);
	for (int32 i = 0; i < GunParts.Num(); ++i) { GunParts[i]->SetRelativeTransform(GunPlaces[i] * Gun); }
}

void URiotFigure::Pose(double DeltaTime, double HeightCm, double HeadHeightCm, double PitchDegrees, uint8 Acts)
{
	const FVector At = GetComponentLocation();
	const FVector Speed = LastFeet && DeltaTime > 0.0 ? (At - *LastFeet) / DeltaTime : FVector::ZeroVector;
	LastFeet = At;
	Moving = FMath::VInterpTo(Moving, Speed.SizeSquared() > FMath::Square(TeleportSpeed) ? FVector::ZeroVector : Speed, DeltaTime, 14.0);
	SwingLeft = FMath::Max(SwingLeft - DeltaTime, 0.0);
	FRiotFigureState State;
	const FVector Local = GetAttachParent()->GetComponentRotation().UnrotateVector(Moving);
	State.Velocity = FVector2D(Local.X, Local.Y);
	const auto Follow = [&](double& Share, uint8 Act) { Share = FMath::FInterpConstantTo(Share, Down <= 0.0 && Acts & Act ? 1.0 : 0.0, DeltaTime, ActRate); return FMath::SmoothStep(0.0, 1.0, Share); };
	State.Reload = Follow(Reloading, ERiotAct::Reload);
	State.Slide = Follow(Sliding, ERiotAct::Slide);
	State.Climb = Follow(Climbing, ERiotAct::Climb);
	Fetching = Reloading > 0.0 ? FMath::Fmod(Fetching + DeltaTime / FetchTime, 1.0) : 0.0;
	State.Fetch = State.Reload * (0.5 - 0.5 * FMath::Cos(Fetching * UE_DOUBLE_TWO_PI));
	State.Limp = FMath::SmoothStep(0.0, 1.0, Down);
	const double Thrust = Held.IsEmpty() && Down <= 0.0 ? FMath::Sin(SwingLeft / SwingTime * UE_DOUBLE_PI) : 0.0;
	State.Punch = bKicking ? 0.0 : Thrust;
	State.Kick = bKicking ? Thrust : 0.0;
	State.Pitch = Down > 0.0 ? 0.0 : PitchDegrees;
	State.HeadHeight = HeadHeightCm;
	State.Crouch = FMath::Clamp((180.0 - HeightCm) / 70.0, 0.0, 1.0);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RiotFigure), false, GetOwner());
	State.bInAir = !GetWorld()->LineTraceTestByChannel(At + FVector(0.0, 0.0, 20.0), At - FVector(0.0, 0.0, 35.0), ECC_Visibility, Query);
	Pose(State);
}
