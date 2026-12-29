#pragma once
#include "CoreApi.h"
#include "Settings.h"
#include "Vec3.h"

// 手元の銃の見た目の動き。弾の向きや当たりには関わらない。
// 長さは cm (銃の形と同じ)、x 前、y 右、z 上。turn は度で、x がピッチ、y がヨー、z がロール (Unreal と同じ向き)。
namespace riot
{
struct SwayInput
{
	// 視点のヨーから見た速度 (m/s)
	Vec3 velocity;
	// 視点の向き (度)
	double yaw = 0.0;
	double pitch = 0.0;
	bool grounded = true;
	bool sliding = false;
	bool crouching = false;
	// のぞき込みの進み具合と、構えをどれだけ崩してよいか (撃つ、リロードなどの間は 0)
	double aim = 0.0;
	double relax = 1.0;
};

// 銃の重さによる揺れ。足が着くたびの衝撃、振り向きの遅れ、加速、跳ぶ、着地、息を、ばねで手元に伝える。
class RIOTCORE_API GunSway
{
public:
	// これまでに足が着いた数。足音を同じ瞬間に鳴らす
	int footfalls() const { return static_cast<int>(steps); }
	void advance(double dt, const SwaySettings& settings, double run_speed, double weight, const SwayInput& input);
	// 瞬間の衝撃 (1秒あたりの cm と度)。
	void jolt(const Vec3& push, const Vec3& spin);
	Vec3 offset() const;
	Vec3 turn() const;

private:
	struct Spring
	{
		double value = 0.0;
		double speed = 0.0;
		void advance(double dt, double target, double frequency, double damping);
	};
	// 前、右、上、ピッチ、ヨー、ロール
	Spring springs[6];
	bool started = false;
	double last_yaw = 0.0;
	double last_pitch = 0.0;
	// 歩数。整数になった瞬間に足が着く
	double steps = 0.0;
	double moving = 0.0;
	double running = 0.0;
	double sliding = 0.0;
	double steady = 0.0;
	double breath = 0.0;
	double fall_speed = 0.0;
	bool was_grounded = true;
	Vec3 body_velocity;
};

// リロードのある瞬間の、手と部品の位置。銃の原点から測る。
struct ReloadPose
{
	Vec3 gun;
	Vec3 gun_turn;
	// 左手が、前の支えを離れて弾倉へ移った割合。遊底へ移った割合
	double left_to_mag = 0.0;
	double left_to_bolt = 0.0;
	double right_to_bolt = 0.0;
	// 差してある所から見た弾倉の位置。左手も同じだけ動く
	Vec3 mag;
	double mag_tilt = 0.0;
	// 左手だけが弾倉から離れる分 (底をたたく)
	Vec3 left_extra;
	// 遊底の下がり (0〜1) と、槓桿の起こし (0〜1)
	double bolt_back = 0.0;
	double bolt_lift = 0.0;
	// 1発ずつ込める銃で、手に弾を持っているか
	bool holds_shell = false;
};

enum class ReloadBeat { MagOut, MagIn, Tap, BoltPull, BoltRelease };

// 進み具合 (0〜1) を、動きの時刻に直す。撃ち尽くしていなければ遊底を引かない分、手の動きに時間を使う。
RIOTCORE_API double reload_clock(const GunMotionSettings& gun, double progress, bool from_empty);
RIOTCORE_API ReloadPose reload_pose(const GunMotionSettings& gun, double clock, bool one_by_one, bool from_empty, bool slide_locked);
// その時刻の出来事。before から after までに通ったか。ない出来事はいつも false。
RIOTCORE_API bool reload_passed(const GunMotionSettings& gun, ReloadBeat beat, double before, double after, bool from_empty);
// 手で動かす遊底の1往復。share は 0〜1。
RIOTCORE_API void bolt_stroke(const GunMotionSettings& gun, double share, double& back, double& lift);
// 槓桿を起こした分だけ、軸のまわりに回した点。
RIOTCORE_API Vec3 turn_about_bolt(const GunMotionSettings& gun, const Vec3& point, double lift);
} // namespace riot
