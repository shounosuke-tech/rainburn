#pragma once
// RiotCore は Unreal に依存しない。CoreMinimal.h などを include しないこと (単体テストが数秒で回る前提)。
// 座標: X 前、Y 右、Z 上 (Unreal と同じ向き)。長さはメートル、角度は明記がなければラジアン。
// ヨーは上から見て時計回りが正 (Unreal と同じ)。cm との変換は Riot モジュールの境界だけで行う。
#ifdef RIOTCORE_API
// Unreal のビルドでは RIOTCORE_API が DLLEXPORT になる。その定義だけを読む。
#include "HAL/Platform.h"
#else
#define RIOTCORE_API
#endif
