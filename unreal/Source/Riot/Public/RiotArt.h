#pragma once
#include "CoreMinimal.h"
#include "Misc/PackageName.h"

// 素材の置き場所の決まり: /Game/Art/<種類>/<名前>/<頭文字>_<名前>_<部品>。作り方はスキル riot-asset。
// ゲームは名前で探すだけで、素材の側もゲームや他の素材を知らない。まだない素材は null を返し、呼ぶ側が仮の物を使う。
namespace RiotArt
{
RIOT_API FString PathOf(const TCHAR* Kind, const FString& Name, const TCHAR* Prefix, const TCHAR* Part);

template <typename T>
T* Find(const TCHAR* Kind, const FString& Name, const TCHAR* Prefix, const TCHAR* Part)
{
	const FString Path = PathOf(Kind, Name, Prefix, Part);
	// ないのが普通なので、探す前に確かめて警告を出さない。
	return FPackageName::DoesPackageExist(Path) ? LoadObject<T>(nullptr, *Path) : nullptr;
}
} // namespace RiotArt
