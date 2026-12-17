#pragma once
#include "CoreApi.h"
#include "Settings.h"
#include "Vec3.h"

// 移動の計算だけを行う。速度はすべて水平 (z = 0)、m/s。
// 壁や段差を調べるのは Riot モジュールの移動部品の仕事。
namespace riot::motion
{
// 指定した高さまで跳ぶための初速。
RIOTCORE_API double jump_velocity(double height, double gravity);

// 入力 (forward: 前が正、right: 右が正) を、向いている方角に合わせた向きへ変える。長さは 1 まで。
RIOTCORE_API Vec3 wish_direction(double forward, double right, double yaw);

// 地上での次の速度。走るより速い勢い (技でつけた物) は、overspeed_decay でゆっくり落とす。
RIOTCORE_API Vec3 ground_velocity(const Vec3& current, const Vec3& direction, double speed, const PlayerSettings& settings, double dt);

// 空中での次の速度。勢いを保って曲がれるが、元の速さより速くはならない。
RIOTCORE_API Vec3 air_velocity(const Vec3& current, const Vec3& direction, const PlayerSettings& settings, double dt);

// タップストレイフ: 勢いの向きを direction の方へ曲げ、速さを少し落とす。
RIOTCORE_API Vec3 tap_strafe_velocity(const Vec3& current, const Vec3& direction, const PlayerSettings& settings);

// 壁ジャンプの後の速度。wall は壁から体へ向かう水平の単位ベクトル。壁と平行な勢いは残る。
RIOTCORE_API Vec3 wall_jump_velocity(const Vec3& horizontal, const Vec3& wall, double push_speed);

// スライディング中の次の速度。後ろ向きの入力では曲がらない。
RIOTCORE_API Vec3 slide_velocity(const Vec3& current, const Vec3& direction, const PlayerSettings& settings, double dt);
} // namespace riot::motion
