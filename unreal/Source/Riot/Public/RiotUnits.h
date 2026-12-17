#pragma once
#include "CoreMinimal.h"
#include "RiotCore/Vec3.h"

// RiotCore (m) と Unreal (cm) の変換。軸の向きは同じ。変換はここを通し、100 を直接書かない。
namespace RiotUnits
{
constexpr double CmPerMeter = 100.0;

inline FVector ToUnreal(const riot::Vec3& Meters) { return FVector(Meters.x, Meters.y, Meters.z) * CmPerMeter; }
inline riot::Vec3 ToCore(const FVector& Cm) { return {Cm.X / CmPerMeter, Cm.Y / CmPerMeter, Cm.Z / CmPerMeter}; }
// 向きや法線など、長さに意味のない物。
inline FVector DirectionToUnreal(const riot::Vec3& Direction) { return FVector(Direction.x, Direction.y, Direction.z); }
inline riot::Vec3 DirectionToCore(const FVector& Direction) { return {Direction.X, Direction.Y, Direction.Z}; }
} // namespace RiotUnits
