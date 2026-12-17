#pragma once
#include "CoreApi.h"
#include "Motion.h"

// 移動の状態の進め方 (Godot 版 player.gd の _physics_process)。世界を調べる所だけを MoveProbe に分ける。
// 1回の更新は、update_crouch → begin_move → (体を動かしながら) planar_velocity の順に呼ぶ。
// 位置は足元、長さは m、速度は m/s。
namespace riot::motion
{
// 標準の体。移動の当たりは全キャラクターで同じ (Godot 版 player.tscn)。
constexpr double BodyRadius = 0.35;
constexpr double StandHeight = 1.8;
constexpr double StandEyeHeight = 1.6;

// 前の壁を探す距離 (m)
constexpr double WallProbe = 0.3;
// 壁の正面を向いているとみなす、向きの一致度 (cos)。約 45 度以内
constexpr double WallFacing = 0.7;
// 直前に蹴った壁と同じ壁とみなす向きの一致度 (cos)
constexpr double WallSame = 0.9;
// よじ登るとき、縁の上に要る空きの奥行き (m)
constexpr double MantleDepth = 0.3;
// よじ登りのうち、真上へ上がる時間の割合。残りで前へ進む
constexpr double MantleRiseShare = 0.6;

struct MoveInput
{
	int forward = 0; // 前 +1、後ろ -1
	int right = 0;   // 右 +1、左 -1
	bool jump_pressed = false;
	bool jump_held = false;
	bool sprint = false;
	bool crouch = false;
	double yaw = 0.0;
	// のぞき込み中の速さの上限 (m/s)。0 ならのぞいていない。送らず、双方が銃の状態から決める
	double aim_speed = 0.0;
	// キャラクターと技による、歩く速さの倍率。これも送らない
	double speed_scale = 1.0;

	bool operator==(const MoveInput&) const = default;
};

// 更新をまたいで持ち越す物のすべて。通信のずれを直すとき、部屋からこれをそのまま送る。
// 項目を足したら、Riot の RiotMoveNet.cpp の送る処理にも足す。
struct MoveState
{
	double height = StandHeight;
	bool crouching = false;
	double jump_buffer_left = 0.0;
	int previous_forward = 0;
	int previous_right = 0;
	// 着地してからの時間。空中では 0
	double ground_time = 0.0;
	int tap_strafes_left = 0;
	bool sliding = false;
	double slide_boost_wait = 0.0;
	bool climbing = false;
	bool climb_available = true;
	double climb_left = 0.0;
	Vec3 climb_wall;
	Vec3 kicked_wall;
	double mantle_left = 0.0;
	Vec3 mantle_from;
	Vec3 mantle_rise;
	Vec3 mantle_ahead;
	// 突進の速度。0 なら突進していない。突進中は重力も操作も効かない
	Vec3 dash_velocity;
	double dash_left = 0.0;
	// 突進している技 (AbilitySlot の番号)
	int dash_slot = 0;
	// この更新での突進の速度。最後の更新は、残りの時間の分だけ遅い。begin_move が毎回決めるので送らない
	Vec3 dash_now;

	bool is_dashing() const { return !dash_velocity.is_zero(); }
};

class MoveProbe
{
public:
	virtual ~MoveProbe() = default;
	// direction へ reach まで体を動かして当たる壁の向き (水平の単位ベクトル) と、そこまでの距離。なければ false。床や坂は壁ではない。
	virtual bool find_wall(const Vec3& direction, double reach, Vec3& normal, double& distance) const = 0;
	// 体を reach まで持ち上げ、ahead だけ進めて下ろした所に立てるなら、足元からの高さを返す。
	virtual bool find_ledge(double reach, const Vec3& ahead, double& height) const = 0;
	virtual Vec3 feet() const = 0;
};

struct MoveStep
{
	// この更新で地面を離れた (ジャンプ)
	bool jumped = false;
	// よじ登り中。mantle_position で動かし、ふつうの移動は行わない
	bool mantling = false;
	Vec3 velocity;
};

// 体の高さを変える。blocked_above: 立つ高さまで伸ばすと頭がぶつかるか。
RIOTCORE_API void update_crouch(MoveState& state, const MoveInput& input, bool blocked_above, const PlayerSettings& settings, double dt);
// 次の begin_move から突進する。
RIOTCORE_API void start_dash(MoveState& state, const MoveInput& input, const AbilitySettings& ability, int slot);
// 突進をやめ、走る速さまで落とした速度を返す。
RIOTCORE_API Vec3 stop_dash(MoveState& state, const PlayerSettings& settings);
// 突進で当たる相手か。offset は自分の体の中心から相手の体の中心まで。後ろの相手には当たらない。
RIOTCORE_API bool dash_reaches(const MoveState& state, const Vec3& offset, double reach);
// 移動の前に1回。跳ぶ、滑る、蹴る、登るを決め、その瞬間の速度を返す。
RIOTCORE_API MoveStep begin_move(MoveState& state, const MoveInput& input, const Vec3& velocity, bool on_floor, const MoveProbe& probe, const PlayerSettings& settings, double dt);
// 移動の間の水平の速度。更新を細かく分けたときは、分けた数だけ呼ぶ。
RIOTCORE_API Vec3 planar_velocity(const MoveState& state, const MoveInput& input, const Vec3& horizontal, bool grounded, const PlayerSettings& settings, double dt);
// よじ登りを進め、足元の位置を返す。終わると mantle_left が 0 になる。
RIOTCORE_API Vec3 mantle_position(MoveState& state, const PlayerSettings& settings, double dt);
// 今の体の高さに合う目の高さ。scale はキャラクターの身長の倍率。
RIOTCORE_API double eye_height(double body_height, const PlayerSettings& settings, double scale = 1.0);
} // namespace riot::motion
