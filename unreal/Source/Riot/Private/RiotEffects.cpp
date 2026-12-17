#include "RiotEffects.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RiotArt.h"
#include "RiotDataSubsystem.h"
#include "RiotUnits.h"
#include "RiotUser.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
constexpr int32 MaxParts = 256;
} // namespace

void URiotEffects::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld() || IsRunningDedicatedServer())
	{
		return;
	}
	Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Glow"));
	Holder = InWorld.SpawnActor<AActor>();
	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(400.0);
	Attenuation->Attenuation.FalloffDistance = 5000.0f;
	// 初めて撃った瞬間に読み込みで止まらないよう、先に読む。
	const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
	for (const std::string& Name : Data.versus.weapons)
	{
		const riot::WeaponSettings& Gun = Data.weapons.at(Name);
		for (const std::string* Sound : {&Gun.shoot_sound, &Gun.cycle_sound, &Gun.mag_out_sound, &Gun.mag_in_sound, &Gun.rack_sound, &Gun.overheat_sound, &Gun.bounce_sound, &Gun.spin_sound})
		{
			FindSound(*Sound);
		}
	}
	for (const auto& [Name, Ability] : Data.abilities)
	{
		for (const std::string* Sound : {&Ability.use_sound, &Ability.break_sound, &Ability.turret_sound}) { FindSound(*Sound); }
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

URiotEffects::FBit& URiotEffects::Emit(const FTransform& Place, const FLinearColor& Color, double Seconds)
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
	}
	FBit& Bit = Bits.AddDefaulted_GetRef();
	Bit.Part = Free.Pop();
	Bit.Scale = Place.GetScale3D();
	Bit.Left = Bit.Total = Seconds;
	Parts[Bit.Part]->SetWorldTransform(Place);
	Parts[Bit.Part]->SetVisibility(true);
	Looks[Bit.Part]->SetVectorParameterValue("Color", Color);
	return Bit;
}

void URiotEffects::Tick(float DeltaTime)
{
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
		const double Share = Bit.Left / Bit.Total;
		Bit.Velocity.Z -= Bit.Gravity * DeltaTime;
		Part->SetWorldScale3D(Bit.bKeepLength ? FVector(Bit.Scale.X, Bit.Scale.Y * Share, Bit.Scale.Z * Share) : Bit.Scale * Share);
		if (!Bit.Velocity.IsZero())
		{
			Part->AddWorldOffset(Bit.Velocity * DeltaTime);
			Part->AddLocalRotation(FRotator(720.0 * DeltaTime, 400.0 * DeltaTime, 0.0));
		}
	}
}

void URiotEffects::Beam(const FVector& From, const FVector& To, const FLinearColor& Color, double WidthMeters, double Seconds)
{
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
