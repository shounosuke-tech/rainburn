#include "RiotGunModel.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RiotArt.h"
#include "RiotDataSubsystem.h"

namespace
{
// 仮の銃の形 (cm)
struct FGunLook
{
	const TCHAR* Name;
	double Length; // 本体
	double Height;
	double Width;
	double Barrel; // 本体の先から出る銃身の長さ
	double BarrelWidth;
	FVector Magazine;  // 大きさ。0 ならなし
	double MagazineAt; // 弾倉の前後の位置
	double Stock;      // 銃床の長さ。0 ならなし
	const TCHAR* Accent;
};
const FGunLook Looks[] = {
	{TEXT("handgun"), 19, 4, 3, 2, 1.6, FVector(3.5, 2.2, 9), -4, 0, TEXT("9AA4B5")},
	{TEXT("smg"), 30, 6, 4.5, 8, 2, FVector(4, 2.6, 17), 11, 14, TEXT("4C5570")},
	{TEXT("rifle"), 38, 7, 5, 24, 2.2, FVector(7, 3, 18), 12, 20, TEXT("8A5A34")},
	{TEXT("shotgun"), 34, 6.5, 5, 30, 3.2, FVector(0, 0, 0), 0, 20, TEXT("8A5A34")},
	{TEXT("sniper"), 40, 6, 5, 38, 2.4, FVector(8, 3, 6), 10, 24, TEXT("3E6B57")},
	{TEXT("laser"), 36, 8, 6, 10, 4, FVector(0, 0, 0), 0, 16, TEXT("3FD0D8")},
	{TEXT("ricochet"), 24, 8, 6, 8, 5, FVector(6, 6, 8), 8, 0, TEXT("E86BB0")},
	{TEXT("cutter"), 32, 7, 6, 4, 3, FVector(8, 5, 10), 2, 12, TEXT("F2C14E")},
	{TEXT("lmg"), 44, 9, 6, 26, 2.8, FVector(14, 9, 13), 10, 20, TEXT("5B6348")},
	{TEXT("rocket"), 70, 9, 9, 6, 11, FVector(0, 0, 0), 0, 24, TEXT("C8622A")},
	{TEXT("revolver"), 22, 5, 3.5, 6, 2, FVector(0, 0, 0), 0, 0, TEXT("8C6A3A")},
	{TEXT("burst"), 46, 8, 5, 10, 2.2, FVector(6, 3, 14), -15, 0, TEXT("8A93A6")},
	{TEXT("marksman"), 40, 6.5, 4.5, 34, 2.2, FVector(7, 3, 10), 11, 24, TEXT("B08A54")},
	{TEXT("autoshotgun"), 38, 8, 6, 18, 3.6, FVector(8, 5, 14), 12, 20, TEXT("A8322A")},
	{TEXT("launcher"), 34, 9, 9, 16, 6, FVector(0, 0, 0), 0, 20, TEXT("5B6348")},
	{TEXT("railgun"), 60, 8, 6, 14, 5, FVector(7, 4, 10), -14, 14, TEXT("9A6BFF")},
	{TEXT("omen"), 40, 11, 11, 6, 5, FVector(7, 5, 10), -12, 14, TEXT("FF2440")},
};
const FLinearColor Metal(0.035f, 0.04f, 0.055f);

using EMove = FRiotGunModel::EMove;

bool MakeFromArt(const FString& Gun, FRiotGunModel& Out)
{
	const auto Find = [&Gun](const TCHAR* Part) { return RiotArt::Find<UStaticMesh>(TEXT("Guns"), Gun, TEXT("SM"), Part); };
	UStaticMesh* Body = Find(TEXT("Body"));
	if (!Body)
	{
		return false;
	}
	const auto At = [Body](const TCHAR* Name) {
		const UStaticMeshSocket* Socket = Body->FindSocket(Name);
		return Socket ? Socket->RelativeLocation : FVector::ZeroVector;
	};
	// 部品は同じ原点で作ってあるので、重ねるだけで組み上がる。回る刃だけは、自分の中心が原点。
	Out.Parts.Add({EMove::Fixed, Body});
	if (UStaticMesh* Magazine = Find(TEXT("Magazine"))) { Out.Parts.Add({EMove::Magazine, Magazine}); }
	if (UStaticMesh* Slide = Find(TEXT("Slide"))) { Out.Parts.Add({EMove::Slide, Slide}); }
	if (UStaticMesh* Blade = Find(TEXT("Blade"))) { Out.Parts.Add({EMove::Blade, Blade, nullptr, FTransform(At(TEXT("Blade")))}); }
	Out.GripR = At(TEXT("GripR"));
	Out.GripL = At(TEXT("GripL"));
	Out.bPump = Body->FindSocket(TEXT("Pump")) != nullptr;
	Out.Muzzle = At(TEXT("Muzzle"));
	Out.SightHeight = At(TEXT("Sight")).Z;
	Out.bFinished = true;
	return true;
}
} // namespace

FString FRiotGunModel::NameOf(int32 Gun)
{
	const std::vector<std::string>& Names = GEngine->GetEngineSubsystem<URiotDataSubsystem>()->Get().versus.weapons;
	return Gun >= 0 && Gun < static_cast<int32>(Names.size()) ? FString(UTF8_TO_TCHAR(Names[static_cast<size_t>(Gun)].c_str())) : FString();
}

UStaticMeshComponent* FRiotGunModel::Attach(const FPart& Part, USceneComponent* Parent)
{
	UStaticMeshComponent* Made = NewObject<UStaticMeshComponent>(Parent->GetOwner());
	Made->SetStaticMesh(Part.Mesh);
	if (Part.Look) { Made->SetMaterial(0, Part.Look); }
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetupAttachment(Parent);
	Made->SetRelativeTransform(Part.Place);
	return Made;
}

FRiotGunModel FRiotGunModel::Make(UObject* Outer, const FString& Gun)
{
	FRiotGunModel Out;
	if (Gun.IsEmpty() || MakeFromArt(Gun, Out))
	{
		return Out;
	}
	const FGunLook* Found = &Looks[0];
	for (const FGunLook& Item : Looks)
	{
		if (Gun == Item.Name) { Found = &Item; }
	}
	const FGunLook& L = *Found;
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder"));
	UMaterialInterface* Flat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Flat"));
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Greybox/M_Glow"));
	const auto Add = [&](EMove Move, bool bRound, const FVector& At, const FVector& SizeCm, const FLinearColor& Color, bool bGlowing = false) {
		UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(bGlowing ? Glow : Flat, Outer);
		Look->SetVectorParameterValue("Color", Color);
		// 円柱は Z に長い形なので、X へ倒す。SizeCm は倒した後の大きさ。
		const FVector Scale = (bRound ? FVector(SizeCm.Z, SizeCm.Y, SizeCm.X) : SizeCm) / 100.0;
		Out.Parts.Add({Move, bRound ? Cylinder : Cube, Look, FTransform(bRound ? FRotator(90.0, 0.0, 0.0) : FRotator::ZeroRotator, At, Scale)});
	};
	const FLinearColor Accent(FColor::FromHex(L.Accent));
	const double Front = L.Length * 0.72, Back = Front - L.Length, Middle = (Front + Back) * 0.5;
	const double Top = L.Height * 0.5;
	const double End = Front + L.Barrel;
	Out.Muzzle = FVector(End, 0, 0.5);
	Out.SightHeight = Top + 2.2;
	Out.GripR = FVector(-4.5, 0.8, -Top - 4);
	if (L.Length > 20) { Out.GripL = FVector(Front - 3, -1, -Top - 1); }
	Add(EMove::Fixed, false, FVector(Middle, 0, 0), FVector(L.Length, L.Width, L.Height), Metal);
	Add(EMove::Fixed, false, FVector(Middle + 2, 0, -L.Height * 0.28), FVector(L.Length * 0.8, L.Width + 0.6, L.Height * 0.3), Accent * 0.6f);
	Add(EMove::Fixed, true, FVector(Front + L.Barrel * 0.5, 0, 0.5), FVector(L.Barrel, L.BarrelWidth, L.BarrelWidth), Metal * 1.6f);
	Add(EMove::Fixed, false, FVector(-4, 0, -Top - 4.5), FVector(4, 3, 9), Metal * 1.3f);
	if (L.Stock > 0) { Add(EMove::Fixed, false, FVector(Back - L.Stock * 0.5, 0, -2), FVector(L.Stock, L.Width * 0.7, L.Height * 0.8), Accent * 0.5f); }
	if (L.Magazine.X > 0) { Add(EMove::Magazine, false, FVector(L.MagazineAt, 0, -Top - L.Magazine.Z * 0.5), L.Magazine, Accent * 0.35f); }
	// 遊底、ポンプ、ボルト
	if (Gun == TEXT("shotgun")) { Add(EMove::Slide, true, FVector(Front + 10, 0, -2.5), FVector(14, 5, 5), Accent * 0.6f); }
	else if (Gun == TEXT("handgun")) { Add(EMove::Slide, false, FVector(Middle, 0, 1.4), FVector(L.Length + 0.4, L.Width + 0.3, 2.2), Accent * 0.3f); }
	else { Add(EMove::Slide, false, FVector(2, L.Width * 0.5 + 1, 1), FVector(3, 2.5, 1.2), Metal * 3.0f); }
	if (Gun == TEXT("laser") || Gun == TEXT("ricochet"))
	{
		Add(EMove::Fixed, false, FVector(Front * 0.5, 0, Top), FVector(L.Length * 0.6, 1.5, 0.8), Accent * 2.0f, true);
		Add(EMove::Fixed, true, FVector(End - 1, 0, 0.5), FVector(2, L.BarrelWidth + 1, L.BarrelWidth + 1), Accent * 2.0f, true);
	}
	if (Gun == TEXT("cutter"))
	{
		for (const double Side : {-2.6, 2.6}) { Add(EMove::Blade, false, FVector(Front + 2, Side, -Top - 2), FVector(17, 0.5, 17), Accent * 0.7f); }
	}
	if (Gun == TEXT("sniper"))
	{
		Add(EMove::Fixed, true, FVector(4, 0, Top + 4), FVector(22, 4.5, 4.5), Metal * 1.3f);
		Out.SightHeight = Top + 4;
	}
	else
	{
		// 照準器: 手前の左右の柱の間に、先の柱を合わせる。
		Add(EMove::Fixed, false, FVector(Front - 1, 0, Out.SightHeight - 1.2), FVector(0.8, 0.45, 2.4), FLinearColor(0.9f, 0.35f, 0.05f), true);
		for (const double Side : {-1.0, 1.0}) { Add(EMove::Fixed, false, FVector(Back + 2, Side, Out.SightHeight - 1.2), FVector(0.8, 0.6, 2.4), Metal); }
	}
	return Out;
}
