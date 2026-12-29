#include "RiotDressing.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RiotArt.h"
#include "RiotUnits.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogRiotDressing, Log, All);

namespace
{
using FObject = TSharedPtr<FJsonObject>;

FVector Vector(const FJsonObject& From, const TCHAR* Field, const FVector& Otherwise = FVector::ZeroVector)
{
	const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
	return From.TryGetArrayField(Field, Values) && Values->Num() == 3 ? FVector((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber(), (*Values)[2]->AsNumber()) : Otherwise;
}

double Number(const FJsonObject& From, const TCHAR* Field, double Otherwise = 0.0)
{
	From.TryGetNumberField(Field, Otherwise);
	return Otherwise;
}

FLinearColor Color(const FString& Hex) { return FLinearColor(FColor::FromHex(Hex)); }

FLinearColor Color(const FJsonObject& From, const TCHAR* Field, const FLinearColor& Otherwise = FLinearColor::White)
{
	FString Hex;
	return From.TryGetStringField(Field, Hex) ? Color(Hex) : Otherwise;
}

TArray<FString> Strings(const FJsonObject& From, const TCHAR* Field)
{
	TArray<FString> Result;
	From.TryGetStringArrayField(Field, Result);
	return Result;
}

TArray<FObject> Objects(const FJsonObject& From, const TCHAR* Field)
{
	TArray<FObject> Result;
	const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
	if (From.TryGetArrayField(Field, Values))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values) { Result.Add(Value->AsObject()); }
	}
	return Result;
}

const FJsonObject* Child(const FJsonObject& From, const TCHAR* Field)
{
	const FObject* Found = nullptr;
	return From.TryGetObjectField(Field, Found) ? Found->Get() : nullptr;
}

// 名前から決まる乱数 (0〜1)。どの PC でも同じ見た目になる。
double Dice(const FString& Seed) { return FRandomStream(static_cast<int32>(FCrc::StrCrc32(*Seed))).FRand(); }

FString Pick(const TArray<FString>& From, const FString& Seed)
{
	return From.IsEmpty() ? FString() : From[FMath::Min(static_cast<int32>(Dice(Seed) * From.Num()), From.Num() - 1)];
}

FQuat Yaw(double Degrees) { return FRotator(0.0, Degrees, 0.0).Quaternion(); }
} // namespace

ARiotDressing::ARiotDressing()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UMaterialInterface* ARiotDressing::Look(const FString& Name) const
{
	const TObjectPtr<UMaterialInstanceDynamic>* Found = Looks.Find(Name);
	if (!Found) { UE_LOG(LogRiotDressing, Error, TEXT("materials に %s がない"), *Name); }
	return Found ? Found->Get() : nullptr;
}

void ARiotDressing::Place(UMaterialInterface* With, const FVector& Center, const FVector& SizeM, const FQuat& Turn, bool bRound)
{
	FBatch& Batch = Batches.FindOrAdd((bRound ? TEXT("round/") : TEXT("box/")) + GetNameSafe(With));
	Batch.Mesh = LoadObject<UStaticMesh>(nullptr, bRound ? TEXT("/Engine/BasicShapes/Cylinder") : TEXT("/Engine/BasicShapes/Cube"));
	Batch.Look = With;
	Batch.Places.Add(FTransform(Turn, Center, SizeM));
}

void ARiotDressing::Place(const FString& Prop, const FTransform& Where, const FString& Hex, const FJsonObject* Light)
{
	FBatch& Batch = Batches.FindOrAdd(Prop + TEXT("/") + Hex);
	if (!Batch.Mesh)
	{
		Batch.Mesh = RiotArt::Find<UStaticMesh>(TEXT("Props"), Prop, TEXT("SM"), TEXT("Body"));
		Batch.Tint = Hex.IsEmpty() ? FLinearColor::Black : Color(Hex);
		Batch.SeenWithin = 6000.0f;
		if (!Batch.Mesh)
		{
			UE_LOG(LogRiotDressing, Error, TEXT("小物 %s がない"), *Prop);
			return;
		}
	}
	Batch.Places.Add(Where);
	if (!Light)
	{
		return;
	}
	const UStaticMeshSocket* Socket = Batch.Mesh->FindSocket("Light");
	AddLight(Where.TransformPosition(Socket ? Socket->RelativeLocation : FVector(30.0, 0.0, 0.0)), *Light, Hex.IsEmpty() ? FLinearColor::White : Color(Hex));
}

void ARiotDressing::AddLight(const FVector& At, const FJsonObject& Light, const FLinearColor& Otherwise)
{
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetRelativeLocation(At);
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(Number(Light, TEXT("power"), 20.0));
	Lamp->SetLightColor(Color(Light, TEXT("color"), Otherwise));
	Lamp->SetAttenuationRadius(Number(Light, TEXT("reach"), 6.0) * RiotUnits::CmPerMeter);
	Lamp->SetSourceRadius(12.0f);
	Lamp->SetCastShadows(Light.HasField(TEXT("shadow")));
	Lamp->SetVolumetricScatteringIntensity(Number(Light, TEXT("haze"), 1.0));
	Lamp->MaxDrawDistance = 4500.0f;
	Lamp->MaxDistanceFadeRange = 600.0f;
	Lamp->RegisterComponent();
}

void ARiotDressing::AddRain(int32 Count)
{
	UMaterialInterface* Drops = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Shared/M_Rain"));
	if (Count <= 0 || !Drops)
	{
		return;
	}
	UInstancedStaticMeshComponent* Rain = NewObject<UInstancedStaticMeshComponent>(this);
	Rain->SetupAttachment(RootComponent);
	Rain->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")));
	Rain->SetMaterial(0, Drops);
	Rain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rain->SetCastShadow(false);
	Rain->bAffectDistanceFieldLighting = false;
	Rain->SetBoundsScale(100.0f);
	Rain->RegisterComponent();
	FRandomStream Random(7);
	TArray<FTransform> Places;
	for (int32 i = 0; i < Count; ++i)
	{
		// 落とす場所は材質が決める。ここでは粒ごとのずれだけを置く。
		Places.Add(FTransform(FQuat::Identity, FVector(Random.FRandRange(0.0, 1800.0), Random.FRandRange(0.0, 1800.0), Random.FRandRange(0.0, 900.0)), FVector(0.0025, 0.0025, Random.FRandRange(0.18, 0.42))));
	}
	Rain->AddInstances(Places, false);
}

bool ARiotDressing::Dress(FName MapName, const riot::MapData& Map)
{
	FString Text;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/dressing") / MapName.ToString() + TEXT(".json");
	if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToString(Text, *Path))
	{
		return false;
	}
	FObject Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root)
	{
		UE_LOG(LogRiotDressing, Error, TEXT("%s を読めない: %s"), *Path, *Reader->GetErrorMessage());
		return false;
	}
	// 踏む音: 材質の Step があればそれ、なければ金属板は metal、雨のマップの地面は wet、ほかは stone。
	const bool bRain = Number(*Root, TEXT("rain")) > 0.0;
	TMap<FString, FName> StepOf;
	if (const FJsonObject* Materials = Child(*Root, TEXT("materials")))
	{
		for (const auto& [Name, Value] : Materials->Values)
		{
			const FJsonObject& Item = *Value->AsObject();
			UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *(TEXT("/Game/Art/Shared/") + Item.GetStringField(TEXT("parent"))));
			if (!Parent) { return false; }
			UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Parent, this);
			FString Step = Number(Item, TEXT("Pattern"), -1.0) == 2.0 ? TEXT("metal") : bRain && Item.GetStringField(TEXT("parent")) == TEXT("M_Ground") ? TEXT("wet") : TEXT("stone");
			Item.TryGetStringField(TEXT("Step"), Step);
			StepOf.Add(FString(Name), FName(*Step));
			for (const auto& [Key, Setting] : Item.Values)
			{
				if (Key == TEXT("Step")) { continue; }
				double Amount = 0.0;
				if (Setting->TryGetNumber(Amount)) { Made->SetScalarParameterValue(FName(*FString(Key)), static_cast<float>(Amount)); }
				else if (Key != TEXT("parent")) { Made->SetVectorParameterValue(FName(*FString(Key)), Color(Setting->AsString())); }
			}
			Looks.Add(FString(Name), Made);
		}
	}

	TArray<const riot::MapShape*> Buildings;
	for (const riot::MapShape& Shape : Map.shapes)
	{
		if (Shape.name.starts_with("Building")) { Buildings.Add(&Shape); }
	}
	const TArray<FObject> Rules = Objects(*Root, TEXT("shapes")), Trims = Objects(*Root, TEXT("trims")), Facades = Objects(*Root, TEXT("facades"));
	Steps.Reset();
	for (const riot::MapShape& Shape : Map.shapes)
	{
		// 小物で着せた形 (箱、コンテナ、機械) は金属の音にする。
		FName& Step = Steps.Add_GetRef(FName("metal"));
		if (Shape.kind == riot::MapShape::Kind::Blocker) { continue; }
		const bool bRound = Shape.kind == riot::MapShape::Kind::Cylinder;
		const FString Name = UTF8_TO_TCHAR(Shape.name.c_str());
		const FVector Center = RiotUnits::ToUnreal(Shape.pos), Size(Shape.size.x, Shape.size.y, Shape.size.z);
		const FMatrix Axes(RiotUnits::DirectionToUnreal(Shape.axes[0]), RiotUnits::DirectionToUnreal(Shape.axes[1]), RiotUnits::DirectionToUnreal(Shape.axes[2]), FVector::ZeroVector);
		const FQuat Turn = Axes.ToQuat();
		// 前方一致。最後に $ を付けると、その名前だけ。
		const auto Matches = [&Name](const FObject& Rule) {
			FString Match = Rule->GetStringField(TEXT("match"));
			return Match.RemoveFromEnd(TEXT("$")) ? Name == Match : Name.StartsWith(Match);
		};
		const FObject* Rule = Rules.FindByPredicate(Matches);
		if (!Rule)
		{
			UE_LOG(LogRiotDressing, Error, TEXT("形 %s の見た目が決まっていない"), *Name);
			continue;
		}
		if (const FString Prop = Pick(Strings(**Rule, TEXT("props")), Name); !Prop.IsEmpty())
		{
			// 小物は、前が X、底が原点。薄い向きを前にし、いちばん近い建物と反対へ向ける。建物がないマップでは、真ん中へ向ける。
			const bool bAlongX = Size.X <= Size.Y;
			FVector Front = Turn.RotateVector(bAlongX ? FVector::XAxisVector : FVector::YAxisVector);
			if (Buildings.IsEmpty() && (Front | Center) > 0.0) { Front = -Front; }
			double Nearest = UE_DOUBLE_BIG_NUMBER;
			for (const riot::MapShape* Building : Buildings)
			{
				const FVector Away = Center - RiotUnits::ToUnreal(Building->pos);
				if (Away.SizeSquared2D() < Nearest)
				{
					Nearest = Away.SizeSquared2D();
					if ((Front | Away) < 0.0) { Front = -Front; }
				}
			}
			// fit を付けると、小物を形の大きさに合わせて伸び縮みさせる。
			FVector Scale = FVector::OneVector;
			const UStaticMesh* Mesh = (*Rule)->HasField(TEXT("fit")) ? RiotArt::Find<UStaticMesh>(TEXT("Props"), Prop, TEXT("SM"), TEXT("Body")) : nullptr;
			if (Mesh) { Scale = FVector(bAlongX ? Size.X : Size.Y, bAlongX ? Size.Y : Size.X, Size.Z) * 100.0 / Mesh->GetBoundingBox().GetSize(); }
			Place(Prop, FTransform(Front.ToOrientationQuat(), Center - FVector(0.0, 0.0, Size.Z * 50.0), Scale), Pick(Strings(**Rule, TEXT("colors")), Name + TEXT("c")), Child(**Rule, TEXT("light")));
		}
		else if (const FString With = Pick(Strings(**Rule, TEXT("materials")), Name); !With.IsEmpty())
		{
			Place(Look(With), Center, Size, Turn, bRound);
			if (const FName* Found = StepOf.Find(With)) { Step = *Found; }
		}
		const double Bottom = Center.Z - Size.Z * 50.0;
		for (const FObject& Trim : Trims)
		{
			if (!Matches(Trim)) { continue; }
			// z は底から。負なら上端から (m)
			const double Z = Number(*Trim, TEXT("z")), Height = Number(*Trim, TEXT("height")), Out = Number(*Trim, TEXT("out")) * 2.0;
			Place(Look(Trim->GetStringField(TEXT("material"))), FVector(Center.X, Center.Y, Bottom + ((Z < 0.0 ? Size.Z + Z : Z) + Height * 0.5) * 100.0), FVector(Size.X + Out, Size.Y + Out, Height), Turn, bRound);
		}
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FQuat Facing = Turn * Yaw(Side * 90.0);
			const double Depth = (Side % 2 ? Size.Y : Size.X) * 50.0;
			for (int32 i = 0; i < Facades.Num(); ++i)
			{
				const FJsonObject& Facade = *Facades[i];
				if (!Matches(Facades[i])) { continue; }
				// every があれば、その間隔 (m) で端まで並べる。
				const double Width = Side % 2 ? Size.X : Size.Y, Every = Number(Facade, TEXT("every"));
				const int32 Times = Every > 0.0 ? FMath::FloorToInt32(Width / Every) : 1;
				for (int32 n = 0; n < Times; ++n)
				{
					const FString Seed = FString::Printf(TEXT("%s-%d-%d"), *Name, Side, i + n * 100);
					if (Dice(Seed) >= Number(Facade, TEXT("chance"), 1.0)) { continue; }
					const FVector At = Center + Facing.RotateVector(FVector(Depth, (Number(Facade, TEXT("along")) + (n - (Times - 1) * 0.5) * Every) * 100.0, 0.0));
					Place(Pick(Strings(Facade, TEXT("props")), Seed + TEXT("p")), FTransform(Facing, FVector(At.X, At.Y, Bottom + Number(Facade, TEXT("z")) * 100.0)), Pick(Strings(Facade, TEXT("colors")), Seed + TEXT("c")), Child(Facade, TEXT("light")));
				}
			}
		}
	}
	for (const FObject& Item : Objects(*Root, TEXT("props")))
	{
		FString Hex;
		Item->TryGetStringField(TEXT("color"), Hex);
		Place(Item->GetStringField(TEXT("prop")), FTransform(Yaw(Number(*Item, TEXT("yaw"))), Vector(*Item, TEXT("at")) * 100.0, Vector(*Item, TEXT("scale"), FVector::OneVector)), Hex, Child(*Item, TEXT("light")));
	}
	for (const FObject& Item : Objects(*Root, TEXT("backdrop")))
	{
		Place(Look(Item->GetStringField(TEXT("material"))), Vector(*Item, TEXT("at")) * 100.0, Vector(*Item, TEXT("size")), Yaw(Number(*Item, TEXT("yaw"))));
	}
	for (const FObject& Item : Objects(*Root, TEXT("lights"))) { AddLight(Vector(*Item, TEXT("at")) * 100.0, *Item, FLinearColor::White); }
	for (const auto& [Key, Batch] : Batches)
	{
		if (!Batch.Mesh) { continue; }
		UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Batch.Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		if (Batch.Look) { Part->SetMaterial(0, Batch.Look); }
		if (const int32 Neon = Batch.Mesh->GetMaterialIndex("Neon"); Neon != INDEX_NONE && Batch.Tint != FLinearColor::Black)
		{
			Part->CreateDynamicMaterialInstance(Neon)->SetVectorParameterValue("Color", Batch.Tint);
		}
		if (Batch.SeenWithin > 0.0f) { Part->SetCullDistances(0, static_cast<int32>(Batch.SeenWithin)); }
		Part->RegisterComponent();
		Part->AddInstances(Batch.Places, false, true);
	}

	if (const FJsonObject* Item = Child(*Root, TEXT("sky")))
	{
		Sky.Moon = FRotator(Number(*Item, TEXT("moon_pitch"), -50.0), Number(*Item, TEXT("moon_yaw"), 35.0), 0.0);
		Sky.MoonPower = static_cast<float>(Number(*Item, TEXT("moon_power"), 1.0));
		Sky.MoonColor = Color(*Item, TEXT("moon_color"));
		Sky.Ambient = static_cast<float>(Number(*Item, TEXT("ambient_power"), 1.0));
		Sky.AmbientColor = Color(*Item, TEXT("ambient_color"));
		Sky.Fill = static_cast<float>(Number(*Item, TEXT("fill"), 0.2));
	}
	if (const FJsonObject* Item = Child(*Root, TEXT("fog")))
	{
		UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this);
		Fog->SetupAttachment(RootComponent);
		Fog->SetFogDensity(static_cast<float>(Number(*Item, TEXT("density"), 0.03)));
		Fog->SetFogHeightFalloff(static_cast<float>(Number(*Item, TEXT("falloff"), 0.1)));
		Fog->SetFogInscatteringColor(Color(*Item, TEXT("color")) * static_cast<float>(Number(*Item, TEXT("power"), 0.1)));
		Fog->SetVolumetricFog(true);
		Fog->SetVolumetricFogDistance(5000.0f);
		Fog->SetVolumetricFogExtinctionScale(static_cast<float>(Number(*Item, TEXT("haze"), 1.0)));
		Fog->RegisterComponent();
	}
	if (const FJsonObject* Item = Child(*Root, TEXT("picture")))
	{
		UPostProcessComponent* Picture = NewObject<UPostProcessComponent>(this);
		Picture->bUnbound = true;
		FPostProcessSettings& Set = Picture->Settings;
		Set.bOverride_BloomIntensity = Set.bOverride_VignetteIntensity = Set.bOverride_ColorSaturation = Set.bOverride_ColorContrast = Set.bOverride_AutoExposureBias = true;
		Set.BloomIntensity = static_cast<float>(Number(*Item, TEXT("bloom"), 0.7));
		Set.VignetteIntensity = static_cast<float>(Number(*Item, TEXT("vignette"), 0.3));
		Set.AutoExposureBias = static_cast<float>(Number(*Item, TEXT("exposure"), 0.0));
		Set.ColorSaturation = FVector4(1.0, 1.0, 1.0, Number(*Item, TEXT("saturation"), 1.0));
		Set.ColorContrast = FVector4(1.0, 1.0, 1.0, Number(*Item, TEXT("contrast"), 1.0));
		Picture->SetupAttachment(RootComponent);
		Picture->RegisterComponent();
	}
	AddRain(static_cast<int32>(Number(*Root, TEXT("rain"))));
	UE_LOG(LogRiotDressing, Log, TEXT("マップ %s の見た目: まとまり %d 種類"), *MapName.ToString(), Batches.Num());
	Batches.Reset();
	return true;
}
