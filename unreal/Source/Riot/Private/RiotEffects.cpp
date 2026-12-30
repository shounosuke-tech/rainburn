#include "RiotEffects.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RiotArt.h"
#include "RiotDataSubsystem.h"
#include "RiotProjectile.h"
#include "RiotUnits.h"
#include "RiotUser.h"
#include "RiotMapActor.h"
#include "EngineUtils.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"
#include "Sound/SoundBase.h"

namespace
{
constexpr int32 MaxParts = 400;
constexpr int32 MaxLights = 6;
constexpr double ShineTime = 0.35;
// 破裂の大きさがこれより小さくても、どこで起きたか分かるだけは散らす (m)
constexpr double SmallestBurst = 0.6;
// これより太い光の筋 (m) は、2重の丸い光で描く。芯の太さの割合と、外側と芯の明るさ
constexpr double ThickBeam = 0.2;
constexpr double CoreShare = 0.4;
constexpr float HaloPower = 2.5f;
constexpr float CorePower = 6.0f;
// 太い筋が決めた太さになるまでの長さ (cm)。撃った人の画面をふさがない
constexpr double RayTaper = 250.0;
// 太い筋は、残り時間のこの割合まで太さを保ってから、細くなって消える
constexpr double RayFade = 0.45;
// 太い筋の両端の光。太さ 1 m あたりの明るさと、届く距離 (cm)
constexpr double RayLight = 160.0;
constexpr double RayLightReach = 900.0;
} // namespace

URiotEffects::URiotEffects()
{
	// エンジンの形は、ここで読むと書き出しにも入る。
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Round(TEXT("/Engine/BasicShapes/Cylinder")), Sharp(TEXT("/Engine/BasicShapes/Cone"));
	Tube = Round.Object;
	Cone = Sharp.Object;
}

void URiotEffects::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld() || IsRunningDedicatedServer())
	{
		return;
	}
	Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Glow"));
	Soft = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Beam"));
	Holder = InWorld.SpawnActor<AActor>();
	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(400.0);
	Attenuation->Attenuation.FalloffDistance = 5000.0f;
	// 初めて撃った瞬間に読み込みで止まらないよう、先に読む。
	const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
	for (const std::string& Name : Data.versus.weapons)
	{
		const riot::WeaponSettings& Gun = Data.weapons.at(Name);
		for (const std::string* Sound : {&Gun.shoot_sound, &Gun.cycle_sound, &Gun.mag_out_sound, &Gun.mag_in_sound, &Gun.rack_sound, &Gun.overheat_sound, &Gun.bounce_sound, &Gun.spin_sound, &Gun.trigger.charge_sound})
		{
			FindSound(*Sound);
		}
	}
	for (const auto& [Name, Ability] : Data.abilities)
	{
		for (const std::string* Sound : {&Ability.use_sound, &Ability.break_sound, &Ability.turret_sound}) { FindSound(*Sound); }
	}
	for (const auto& [Name, Projectile] : Data.projectiles)
	{
		for (const std::string* Sound : {&Projectile.launch_sound, &Projectile.bounce_sound, &Projectile.burst_sound, &Projectile.cloud_sound}) { FindSound(*Sound); }
		Shells.Add(ARiotProjectile::MeshOf(ARiotProjectile::KindOf(Name)));
	}
	for (const std::string* Sound : {&Data.footsteps.land_sound, &Data.footsteps.slide_sound}) { FindSound(*Sound); }
	for (const std::string& Surface : Data.footsteps.surfaces)
	{
		for (int32 i = 1; i <= Data.footsteps.variants; ++i) { FindSound("step_" + Surface + "_" + std::to_string(i)); }
	}
	for (const char* Name : {"punch", "kick", "hit", "headshot", "down", "wall", "empty", "reload_start", "reload_end", "player_hurt"})
	{
		FindSound(Name);
	}
}

USoundBase* URiotEffects::FindSound(const std::string& Name)
{
	if (Name.empty() || !Holder)
	{
		return nullptr;
	}
	const FName Key(Name.c_str());
	if (const TObjectPtr<USoundBase>* Found = Sounds.Find(Key))
	{
		return *Found;
	}
	if (USoundBase* Made = RiotArt::Find<USoundBase>(TEXT("Audio"), Key.ToString(), TEXT("A"), TEXT("Sound")))
	{
		return Sounds.Add(Key, Made);
	}
	// まだ作っていない音は、Godot 版の物を鳴らす。
	return Sounds.Add(Key, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s"), *Key.ToString())));
}

float URiotEffects::GetVolume() { return static_cast<float>(URiotUser::Get().GetSettings().sound_volume); }

void URiotEffects::Play(const std::string& Name)
{
	if (USoundBase* Sound = FindSound(Name))
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, GetVolume());
	}
}

void URiotEffects::PlayAt(const std::string& Name, const FVector& At)
{
	if (USoundBase* Sound = FindSound(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, At, FRotator::ZeroRotator, GetVolume(), 1.0f, 0.0f, Attenuation);
	}
}

std::string URiotEffects::Footstep(const riot::StepSound& Step, const FVector& Feet, bool bOwn)
{
	const riot::FootstepSettings& Set = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().footsteps;
	using Kind = riot::StepSound::Kind;
	if (Step.kind == Kind::None || !Holder) { return {}; }
	std::string Name = Step.kind == Kind::Land ? Set.land_sound : Set.slide_sound;
	if (Step.kind == Kind::Step)
	{
		if (!MapActor.IsValid())
		{
			for (ARiotMapActor* Item : TActorRange<ARiotMapActor>(GetWorld())) { MapActor = Item; }
		}
		const FName Found = MapActor.IsValid() ? MapActor->StepAt(Feet) : NAME_None;
		const std::string Surface = Found.IsNone() ? Set.surfaces.front() : std::string(TCHAR_TO_UTF8(*Found.ToString()));
		Name = "step_" + Surface + "_" + std::to_string(Step.count % FMath::Max(Set.variants, 1) + 1);
	}
	USoundBase* Sound = FindSound(Name);
	if (!Sound) { return Name; }
	const float Volume = static_cast<float>(Step.volume * (bOwn ? Set.own_volume : 1.0)) * GetVolume();
	const float Pitch = static_cast<float>(1.0 + FMath::FRandRange(-Set.pitch_spread, Set.pitch_spread));
	if (bOwn)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, Volume, Pitch);
		return Name;
	}
	TObjectPtr<USoundAttenuation>& Reach = StepReach.FindOrAdd(FMath::RoundToInt32(Step.distance * 100.0));
	if (!Reach)
	{
		Reach = NewObject<USoundAttenuation>(this);
		FSoundAttenuationSettings& Fall = Reach->Attenuation;
		Fall.AttenuationShapeExtents = FVector(Set.near_distance * 100.0);
		Fall.FalloffDistance = static_cast<float>(FMath::Max(Step.distance - Set.near_distance, 0.1) * 100.0);
		Fall.bEnableOcclusion = true;
		Fall.OcclusionTraceChannel = ECC_Visibility;
		Fall.OcclusionLowPassFilterFrequency = static_cast<float>(Set.wall_muffle);
		Fall.OcclusionVolumeAttenuation = static_cast<float>(Set.wall_volume);
	}
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, Feet + FVector(0.0, 0.0, 15.0), FRotator::ZeroRotator, Volume, Pitch, 0.0f, Reach);
	return Name;
}

URiotEffects::FBit& URiotEffects::Emit(const FTransform& Place, const FLinearColor& Color, double Seconds, UStaticMesh* Round)
{
	if (Free.IsEmpty() && Parts.Num() >= MaxParts)
	{
		// 出しすぎたら、いちばん古い物を使い回す。
		Free.Add(Bits[0].Part);
		Bits.RemoveAt(0);
	}
	if (Free.IsEmpty())
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Holder);
		Part->SetStaticMesh(Cube);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->RegisterComponent();
		UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Glow, this);
		Part->SetMaterial(0, Look);
		Free.Add(Parts.Add(Part));
		Looks.Add(Look);
		SoftLooks.Add(nullptr);
	}
	FBit& Bit = Bits.AddDefaulted_GetRef();
	Bit.Part = Free.Pop();
	Bit.Scale = Place.GetScale3D();
	Bit.Left = Bit.Total = Seconds;
	Bit.bRound = Round != nullptr;
	if (Round && !SoftLooks[Bit.Part]) { SoftLooks[Bit.Part] = UMaterialInstanceDynamic::Create(Soft, this); }
	UMaterialInstanceDynamic* Look = Round ? SoftLooks[Bit.Part] : Looks[Bit.Part];
	Look->SetVectorParameterValue("Color", Color);
	Parts[Bit.Part]->SetStaticMesh(Round ? Round : Cube.Get());
	Parts[Bit.Part]->SetMaterial(0, Look);
	Parts[Bit.Part]->SetWorldTransform(Place);
	Parts[Bit.Part]->SetVisibility(true);
	return Bit;
}

void URiotEffects::Shine(const FVector& At, const FLinearColor& Color, double Power, double RadiusCm)
{
	int32 Index = Flashes.IndexOfByPredicate([](const FFlash& Item) { return Item.Left <= 0.0; });
	if (Index == INDEX_NONE && Lights.Num() >= MaxLights) { return; }
	if (Index == INDEX_NONE)
	{
		UPointLightComponent* Made = NewObject<UPointLightComponent>(Holder);
		Made->SetIntensityUnits(ELightUnits::Candelas);
		Made->SetCastShadows(false);
		Made->RegisterComponent();
		Index = Lights.Add(Made);
		Flashes.AddDefaulted();
	}
	Flashes[Index] = {ShineTime, Power};
	Lights[Index]->SetWorldLocation(At);
	Lights[Index]->SetLightColor(Color);
	Lights[Index]->SetAttenuationRadius(static_cast<float>(RadiusCm));
	Lights[Index]->SetIntensity(static_cast<float>(Power));
	Lights[Index]->SetVisibility(true);
}

void URiotEffects::Puff(const FVector& At, const FVector& Velocity, double SizeMeters, const FLinearColor& Color, double Seconds)
{
	if (Holder) { Emit(FTransform(FMath::VRand().Rotation(), At, FVector(SizeMeters)), Color, Seconds).Velocity = Velocity; }
}

void URiotEffects::Burst(const riot::ProjectileSettings& Projectile, const FVector& At)
{
	if (!Holder)
	{
		return;
	}
	PlayAt(Projectile.burst_sound, At);
	const FLinearColor Color(FColor::FromHex(UTF8_TO_TCHAR(Projectile.color.c_str())));
	if (Projectile.damage <= 0)
	{
		// 煙だけの物は、光らせない。
		for (int32 i = 0; i < 12; ++i) { Puff(At, FMath::VRand() * 220.0, 0.3, Color * 0.5f, 0.5); }
		return;
	}
	const double Radius = FMath::Max(Projectile.blast_radius, SmallestBurst), Cm = Radius * RiotUnits::CmPerMeter;
	Shine(At, Color, 60.0 * Radius, Cm * 3.0);
	// 中心の火の玉。白に近い色から外へ、その弾の色になる。
	for (int32 i = 0; i < 26; ++i)
	{
		const double Out = FMath::FRand();
		Puff(At + FMath::VRand() * Cm * 0.3 * Out, FMath::VRand() * Cm * 0.5, Radius * FMath::FRandRange(0.08, 0.2), FMath::Lerp(FLinearColor(1.0f, 0.75f, 0.35f), Color, static_cast<float>(FMath::Sqrt(Out))) * 1.3f, FMath::FRandRange(0.18, 0.4));
	}
	// 爆風の届く所まで飛ぶ破片
	for (int32 i = 0; i < 28; ++i)
	{
		const double Seconds = FMath::FRandRange(0.3, 0.55);
		FVector Way = FMath::VRand();
		Way.Z = FMath::Abs(Way.Z);
		FBit& Bit = Emit(FTransform(Way.Rotation(), At, FVector(FMath::FRandRange(0.04, 0.1))), Color * 3.0f, Seconds);
		Bit.Velocity = Way * Cm / Seconds;
		Bit.Gravity = 600.0;
	}
}

void URiotEffects::Tick(float DeltaTime)
{
	for (int32 i = 0; i < Flashes.Num(); ++i)
	{
		if (Flashes[i].Left <= 0.0) { continue; }
		Flashes[i].Left -= DeltaTime;
		Lights[i]->SetIntensity(static_cast<float>(Flashes[i].Power * FMath::Square(FMath::Max(Flashes[i].Left, 0.0) / ShineTime)));
		Lights[i]->SetVisibility(Flashes[i].Left > 0.0);
	}
	for (int32 i = Bits.Num() - 1; i >= 0; --i)
	{
		FBit& Bit = Bits[i];
		UStaticMeshComponent* Part = Parts[Bit.Part];
		Bit.Left -= DeltaTime;
		if (Bit.Left <= 0.0)
		{
			Part->SetVisibility(false);
			Free.Add(Bit.Part);
			Bits.RemoveAt(i);
			continue;
		}
		const double Share = Bit.Left / Bit.Total, Wide = FMath::Min(Share / RayFade, 1.0);
		Bit.Velocity.Z -= Bit.Gravity * DeltaTime;
		Part->SetWorldScale3D(Bit.bRound ? FVector(Bit.Scale.X * Wide, Bit.Scale.Y * Wide, Bit.Scale.Z) : Bit.bKeepLength ? FVector(Bit.Scale.X, Bit.Scale.Y * Share, Bit.Scale.Z * Share) : Bit.Scale * Share);
		if (!Bit.Velocity.IsZero())
		{
			Part->AddWorldOffset(Bit.Velocity * DeltaTime);
			Part->AddLocalRotation(FRotator(720.0 * DeltaTime, 400.0 * DeltaTime, 0.0));
		}
	}
}

void URiotEffects::Ray(const FVector& From, const FVector& To, const FLinearColor& Color, double WidthMeters, double Seconds)
{
	const FVector Way = (To - From).GetSafeNormal();
	const double Length = FVector::Dist(From, To), Narrow = FMath::Min(RayTaper, Length * 0.5);
	const auto Part = [&](UStaticMesh* Shape, const FVector& A, const FVector& B, const FVector& Up) {
		Emit(FTransform(FRotationMatrix::MakeFromZ(Up).ToQuat(), (A + B) * 0.5, FVector(WidthMeters, WidthMeters, FVector::Dist(A, B) / RiotUnits::CmPerMeter)), Color, Seconds, Shape);
	};
	// 円すいはとがった方が Z なので、銃口へ向ける。
	Part(Cone, From, From + Way * Narrow, -Way);
	Part(Tube, From + Way * Narrow, To, Way);
}

void URiotEffects::Beam(const FVector& From, const FVector& To, const FLinearColor& Color, double WidthMeters, double Seconds)
{
	if (Holder && Soft && WidthMeters >= ThickBeam && FVector::Dist(From, To) > 1.0)
	{
		Ray(From, To, Color * HaloPower, WidthMeters, Seconds);
		Ray(From, To, FLinearColor::LerpUsingHSV(FLinearColor::White, Color, 0.15f) * CorePower, WidthMeters * CoreShare, Seconds);
		for (const FVector& End : {From, To - (To - From).GetSafeNormal() * 20.0}) { Shine(End, Color, RayLight * WidthMeters, RayLightReach); }
		return;
	}
	if (Holder)
	{
		const FVector Way = To - From;
		Emit(FTransform(Way.Rotation(), (From + To) * 0.5, FVector(Way.Size() / RiotUnits::CmPerMeter, WidthMeters, WidthMeters)), Color, Seconds).bKeepLength = true;
	}
}

void URiotEffects::Sparks(const FVector& At, const FVector& Normal, const FLinearColor& Color)
{
	if (!Holder)
	{
		return;
	}
	for (int32 i = 0; i < 4; ++i)
	{
		FBit& Bit = Emit(FTransform(FRotator::ZeroRotator, At + Normal * 3.0, FVector(0.035)), Color, 0.25);
		Bit.Velocity = (Normal + FMath::VRand() * 0.8) * 250.0;
		Bit.Gravity = 900.0;
	}
}

void URiotEffects::Casing(const FVector& At, const FVector& Velocity, bool bShell)
{
	if (Holder)
	{
		FBit& Bit = Emit(FTransform(FRotator::ZeroRotator, At, bShell ? FVector(0.03, 0.012, 0.012) : FVector(0.015, 0.006, 0.006)), bShell ? FLinearColor(0.5f, 0.03f, 0.03f) : FLinearColor(0.6f, 0.4f, 0.1f), 0.7);
		Bit.Velocity = Velocity;
		Bit.Gravity = 980.0;
	}
}
