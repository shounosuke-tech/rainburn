#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RiotArt.h"
#include "RiotDataSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Sound/SoundWave.h"
#include "UObject/MetaData.h"
#include "UObject/Package.h"

namespace
{
FString ArtRoot() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Art")); }

TSharedPtr<FJsonObject> ReadJson(const FString& Path)
{
	FString Text;
	TSharedPtr<FJsonObject> Object;
	if (FFileHelper::LoadFileToString(Text, *Path))
	{
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Object);
	}
	return Object;
}

TArray<FString> Names(const FJsonObject& Object, const TCHAR* Field)
{
	TArray<FString> Result;
	Object.TryGetStringArrayField(Field, Result);
	return Result;
}

// tools/art.py の source_hash と同じ計算。
FString SourceHash(const FString& Folder)
{
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*")), true, false);
	Files.Remove(TEXT("about.json"));
	Files.Sort([](const FString& A, const FString& B) { return A.Compare(B, ESearchCase::CaseSensitive) < 0; });
	FMD5 Total;
	for (const FString& File : Files)
	{
		const FTCHARToUTF8 Line(*(File + LexToString(FMD5Hash::HashFile(*(Folder / File)))));
		Total.Update(reinterpret_cast<const uint8*>(Line.Get()), Line.Length());
	}
	FMD5Hash Hash;
	Hash.Set(Total);
	return LexToString(Hash);
}
} // namespace

// unreal/Art にある素材が1つずつ、決まり (contracts.json) を守っているか。名前は Riot.Art.<種類>.<名前>。
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FRiotArtTest, "Riot.Art", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

void FRiotArtTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	TArray<FString> Kinds;
	IFileManager::Get().FindFiles(Kinds, *(ArtRoot() / TEXT("*")), false, true);
	// 共通の材質は、決まった部品を持つ素材ではない。
	Kinds.Remove(TEXT("Shared"));
	for (const FString& Kind : Kinds)
	{
		TArray<FString> Assets;
		IFileManager::Get().FindFiles(Assets, *(ArtRoot() / Kind / TEXT("*")), false, true);
		for (const FString& Asset : Assets)
		{
			OutBeautifiedNames.Add(Kind + TEXT(".") + Asset);
			OutTestCommands.Add(Kind + TEXT("/") + Asset);
		}
	}
}

bool FRiotArtTest::RunTest(const FString& Command)
{
	FString Kind, Asset;
	Command.Split(TEXT("/"), &Kind, &Asset);
	const FString Source = ArtRoot() / Command, Folder = TEXT("/Game/Art/") + Command;
	const TSharedPtr<FJsonObject> Contracts = ReadJson(ArtRoot() / TEXT("contracts.json"));
	const TSharedPtr<FJsonObject>* Contract = nullptr;
	if (!TestTrue(TEXT("contracts.json に種類がある"), Contracts && Contracts->TryGetObjectField(Kind, Contract)))
	{
		return false;
	}
	TestTrue(TEXT("asset.json を読める"), ReadJson(Source / TEXT("asset.json")).IsValid());

	// 権利と状態。販売に要るので、なければ通さない。
	const TSharedPtr<FJsonObject> About = ReadJson(Source / TEXT("about.json"));
	if (TestTrue(TEXT("about.json を読める"), About.IsValid()))
	{
		FString Text;
		bool bFlag = false;
		for (const TCHAR* Field : {TEXT("origin"), TEXT("license")})
		{
			TestTrue(FString::Printf(TEXT("about.json の %s を書いてある"), Field), About->TryGetStringField(Field, Text) && !Text.IsEmpty());
		}
		TestTrue(TEXT("about.json の ai は true か false"), About->TryGetBoolField(TEXT("ai"), bFlag));
		TestTrue(TEXT("about.json の owner がある (未定なら空)"), About->TryGetStringField(TEXT("owner"), Text));
		TestTrue(TEXT("about.json の status は draft、review、done"), About->TryGetStringField(TEXT("status"), Text) && (Text == TEXT("draft") || Text == TEXT("review") || Text == TEXT("done")));
	}
	if (Kind == TEXT("Guns"))
	{
		const riot::GameData& Data = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get();
		TestTrue(TEXT("銃の名前が weapons.json にある"), Data.weapons.contains(TCHAR_TO_UTF8(*Asset)));
	}

	const FString Prefix = (*Contract)->GetStringField(TEXT("prefix"));
	const TArray<FString> Required = Names(**Contract, TEXT("required_parts"));
	TArray<FString> Allowed = Required;
	Allowed.Append(Names(**Contract, TEXT("optional_parts")));
	for (const FString& Part : Required)
	{
		TestTrue(FString::Printf(TEXT("部品 %s がある (なければ art build)"), *Part), FPackageName::DoesPackageExist(RiotArt::PathOf(*Kind, Asset, *Prefix, *Part)));
	}

	IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
	Registry.ScanPathsSynchronous({Folder}, true);
	TArray<FAssetData> Found;
	Registry.GetAssetsByPath(*Folder, Found, true);
	const FString Stamp = SourceHash(Source), Start = Prefix + TEXT("_") + Asset + TEXT("_");
	int32 Triangles = 0;
	FBox Bounds(ForceInit);
	TSet<const UMaterialInterface*> Looks;
	for (const FAssetData& Data : Found)
	{
		const FString Name = Data.AssetName.ToString();
		UObject* Object = Data.GetAsset();
		TestTrue(Name + TEXT(": 元のファイルを変えた後に art build した"), Object->GetPackage()->GetMetaData().GetValue(Object, TEXT("RiotSource")) == Stamp);
		// 他の素材に頼ると、別の人の変更で壊れる。共通の物だけを使う。
		TArray<FName> Uses;
		Registry.GetDependencies(Data.PackageName, Uses);
		for (const FName& Use : Uses)
		{
			const FString Path = Use.ToString();
			TestTrue(FString::Printf(TEXT("%s: 他の素材に頼らない (%s)"), *Name, *Path), Path.StartsWith(Folder + TEXT("/")) || Path.StartsWith(TEXT("/Game/Art/Shared/")) || Path.StartsWith(TEXT("/Game/Characters/Mannequins/")) || !Path.StartsWith(TEXT("/Game/")));
		}
		const bool bPart = Name.StartsWith(Start) && Allowed.Contains(Name.RightChop(Start.Len()));
		TestTrue(Name + TEXT(": 決まった名前の部品か、自分の材質"), bPart || Name.StartsWith(TEXT("MI_") + Asset + TEXT("_")));
		if (UStaticMesh* Mesh = Cast<UStaticMesh>(Object))
		{
			Triangles += Mesh->GetNumTriangles(0);
			Bounds += Mesh->GetBoundingBox();
			for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
			{
				TestNotNull(Name + TEXT(": 材質が付いている"), Slot.MaterialInterface.Get());
				Looks.Add(Slot.MaterialInterface);
			}
			if (Name.EndsWith(TEXT("_Body")))
			{
				for (const FString& Socket : Names(**Contract, TEXT("sockets")))
				{
					TestNotNull(FString::Printf(TEXT("印 %s がある"), *Socket), Mesh->FindSocket(*Socket));
				}
			}
		}
		else if (USkeletalMesh* Figure = Cast<USkeletalMesh>(Object))
		{
			Triangles += Figure->GetResourceForRendering()->LODRenderData[0].GetTotalFaces();
			Bounds += Figure->GetBounds().GetBox();
			for (const FSkeletalMaterial& Slot : Figure->GetMaterials())
			{
				TestNotNull(Name + TEXT(": 材質が付いている"), Slot.MaterialInterface.Get());
				Looks.Add(Slot.MaterialInterface);
			}
		}
		else if (const USoundWave* Sound = Cast<USoundWave>(Object))
		{
			TestTrue(TEXT("音の長さが上限以下"), Sound->Duration <= (*Contract)->GetNumberField(TEXT("max_seconds")));
		}
	}
	if (Triangles > 0)
	{
		const FVector Size = Bounds.GetSize();
		const TArray<TSharedPtr<FJsonValue>>& Most = (*Contract)->GetArrayField(TEXT("max_size_cm"));
		TestTrue(FString::Printf(TEXT("三角形 %d が上限以下"), Triangles), Triangles <= (*Contract)->GetIntegerField(TEXT("max_triangles")));
		TestTrue(FString::Printf(TEXT("材質 %d が上限以下"), Looks.Num()), Looks.Num() <= (*Contract)->GetIntegerField(TEXT("max_materials")));
		TestTrue(FString::Printf(TEXT("大きさ %s cm が上限以下"), *Size.ToCompactString()), Size.X <= Most[0]->AsNumber() && Size.Y <= Most[1]->AsNumber() && Size.Z <= Most[2]->AsNumber());
		AddInfo(FString::Printf(TEXT("三角形 %d、材質 %d、大きさ %s cm"), Triangles, Looks.Num(), *Size.ToCompactString()));
	}
	return true;
}

#endif
