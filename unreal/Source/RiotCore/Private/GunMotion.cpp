#include "RiotCore/GunMotion.h"

namespace riot
{
namespace
{
// ばねを進める細かさと、1回で進める上限 (秒)
constexpr double SpringStep = 1.0 / 240.0;
constexpr double LongestFrame = 0.1;
// 歩き出し、止まり、姿勢の移り変わりにかかる時間 (秒)
constexpr double MoveBlend = 0.09;
constexpr double PoseBlend = 0.14;
// 弾倉を差した所から、腰の弾入れまで (cm)。画面の外に出る
constexpr Vec3 Pouch{-12.0, -12.0, -30.0};
// 弾倉の底をたたく前に、手を引く長さ (cm)
constexpr double TapReach = 3.5;

double ease(double value, double from, double to)
{
	const double t = std::clamp((value - from) / std::max(to - from, 1e-6), 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}
// 力をためてから、最後に速く動く。
double shove(double value, double from, double to)
{
	const double t = std::clamp((value - from) / std::max(to - from, 1e-6), 0.0, 1.0);
	return t * t;
}
Vec3 vec(const std::vector<double>& v, size_t at = 0) { return {v[at], v[at + 1], v[at + 2]}; }
double follow(double now, double target, double dt, double time) { return target + (now - target) * std::exp(-dt / time); }
double capped(double value, double limit) { return limit * std::tanh(value / limit); }
} // namespace

void GunSway::Spring::advance(double dt, double target, double frequency, double damping)
{
	// 減衰する振動の式をそのまま使う。更新の速さで揺れ方が変わらない。
	const double w = 2.0 * Pi * frequency, wd = w * std::sqrt(1.0 - damping * damping);
	const double fade = std::exp(-damping * w * dt), c = std::cos(wd * dt), s = std::sin(wd * dt) / wd;
	const double gap = value - target;
	value = target + fade * (gap * (c + damping * w * s) + speed * s);
	speed = fade * (speed * (c - damping * w * s) - gap * w * w * s);
}

void GunSway::jolt(const Vec3& push, const Vec3& spin)
{
	const double add[6] = {push.x, push.y, push.z, spin.x, spin.y, spin.z};
	for (int i = 0; i < 6; ++i) { springs[i].speed += add[i]; }
}

Vec3 GunSway::offset() const { return {springs[0].value, springs[1].value, springs[2].value}; }
Vec3 GunSway::turn() const { return {springs[3].value, springs[4].value, springs[5].value}; }

void GunSway::advance(double dt, const SwaySettings& set, double run_speed, double weight, const SwayInput& in)
{
	if (dt <= 0.0) { return; }
	if (!started)
	{
		started = true;
		last_yaw = in.yaw;
		last_pitch = in.pitch;
		body_velocity = in.velocity;
		was_grounded = in.grounded;
	}
	// 視点の速さ (度/秒)
	const double yaw_rate = std::remainder(in.yaw - last_yaw, 360.0) / dt, pitch_rate = (in.pitch - last_pitch) / dt;
	last_yaw = in.yaw;
	last_pitch = in.pitch;

	const double speed = std::hypot(in.velocity.x, in.velocity.y);
	const double pace = run_speed > 0.0 ? std::min(speed / run_speed, 1.3) : 0.0;
	// のぞき込みとしゃがみでは、体で銃を支えるので揺れが小さい。
	const double share = lerp(1.0, set.aim_share, in.aim) * (in.crouching && !in.sliding ? set.crouch_share : 1.0);
	// 重い銃ほどゆっくり揺れ、振り向きに遅れる。
	const double frequency = set.spring_frequency / std::sqrt(weight);

	if (in.grounded && !was_grounded)
	{
		const double drop = std::min(fall_speed, set.land_speed_max) * share;
		jolt({0.0, 0.0, -drop * set.land_jolt}, {-drop * set.land_jolt_pitch, 0.0, drop * set.land_jolt_pitch * 0.4});
	}
	was_grounded = in.grounded;
	fall_speed = in.grounded ? 0.0 : std::max(-in.velocity.z, 0.0);

	const double total = std::min(dt, LongestFrame);
	const int count = std::max(1, static_cast<int>(std::ceil(total / SpringStep - 1e-9)));
	const double h = total / count;
	for (int i = 0; i < count; ++i)
	{
		const bool walks = in.grounded && !in.sliding;
		moving = follow(moving, walks ? pace : 0.0, h, MoveBlend);
		running = follow(running, walks ? ease(pace, set.run_pose_from, 1.0) * in.relax * (1.0 - in.aim) : 0.0, h, PoseBlend);
		sliding = follow(sliding, in.sliding ? in.relax * (1.0 - in.aim) : 0.0, h, PoseBlend);
		steady = follow(steady, in.aim, h, MoveBlend);
		breath += h;

		const double before = steps;
		if (walks && speed > 0.3) { steps += h * speed / lerp(set.step_length_slow, set.step_length_fast, std::min(pace, 1.0)); }
		if (std::floor(steps) > std::floor(before))
		{
			// 足が着いた衝撃。左右の足で、傾く向きが変わる。
			const double hit = moving * share, side = static_cast<long long>(std::floor(steps)) % 2 ? 1.0 : -1.0;
			jolt({0.0, side * hit * set.step_jolt * 0.25, -hit * set.step_jolt}, {-hit * set.step_jolt_pitch, side * hit * set.step_jolt_pitch * 0.4, side * hit * set.step_jolt_pitch * 0.6});
		}

		// 体の速度に銃が遅れて付いてくる。
		const Vec3 lag = in.velocity - body_velocity;
		body_velocity = {follow(body_velocity.x, in.velocity.x, h, set.push_time), follow(body_velocity.y, in.velocity.y, h, set.push_time), follow(body_velocity.z, in.velocity.z, h, set.push_time)};

		const double swing = std::sin(Pi * steps), bounce = -std::cos(2.0 * Pi * (steps - 0.12));
		const double bob = moving * share;
		// 息と、腕で支える細かな震え。止まってのぞいていても、わずかに残る。
		const double calm = lerp(1.0, set.aim_share * 2.0, steady) * (1.0 - 0.6 * std::min(moving, 1.0));
		const double air = std::sin(2.0 * Pi * set.breath_rate * breath), drift = std::sin(2.0 * Pi * set.breath_rate * 0.618 * breath + 1.3), shake = std::sin(2.0 * Pi * 5.3 * breath) * std::sin(2.0 * Pi * 1.7 * breath + 0.6);

		const double lag_yaw = -capped(yaw_rate * set.turn_lag * std::sqrt(weight), set.turn_lag_max) * share;
		const double lag_pitch = -capped(pitch_rate * set.turn_lag * std::sqrt(weight), set.turn_lag_max) * share;
		const double lift = in.grounded ? 0.0 : capped(-in.velocity.z * set.air_lift, set.air_lift_max) * share;
		const double strafe = run_speed > 0.0 ? std::clamp(in.velocity.y / run_speed, -1.0, 1.0) : 0.0;

		const std::vector<double>&run = set.run_pose, &slide = set.slide_pose;
		const auto pose = [&](size_t at) { return run[at] * running + slide[at] * sliding; };
		const double target[6] = {
			pose(0) + bob * bounce * set.bob_forward - capped(lag.x * set.push, set.push_max) * share,
			pose(1) + bob * swing * set.bob_side - capped(lag.y * set.push, set.push_max) * share + lag_yaw * set.turn_shift,
			pose(2) + bob * bounce * set.bob_up + calm * air * set.breath + lift + lag_pitch * set.turn_shift,
			pose(3) + bob * bounce * set.bob_pitch + calm * (drift * set.breath_turn + shake * set.tremble) + lag_pitch + lift * set.air_turn,
			pose(4) + bob * swing * set.bob_yaw + calm * (air * 0.5 * set.breath_turn - shake * 0.7 * set.tremble) + lag_yaw,
			pose(5) + bob * swing * set.bob_roll + strafe * set.strafe_roll * share - lag_yaw * set.turn_roll,
		};
		for (int axis = 0; axis < 6; ++axis) { springs[axis].advance(h, target[axis], frequency, set.spring_damping); }
	}
}

void bolt_stroke(const GunMotionSettings& gun, double share, double& back, double& lift)
{
	if (gun.bolt_turn.empty())
	{
		// 引き切って、少し止め、手を離すとばねで戻る。
		back = share < 0.75 ? ease(share, 0.0, 0.6) : 1.0 - shove(share, 0.82, 1.0);
		lift = 0.0;
		return;
	}
	// 起こす、引く、押す、倒す
	lift = ease(share, 0.0, 0.2) * (1.0 - ease(share, 0.82, 1.0));
	back = ease(share, 0.18, 0.48) * (1.0 - ease(share, 0.55, 0.84));
}

Vec3 turn_about_bolt(const GunMotionSettings& gun, const Vec3& point, double lift)
{
	if (gun.bolt_turn.empty()) { return point; }
	const double angle = deg_to_rad(gun.bolt_turn[0]) * lift, c = std::cos(angle), s = std::sin(angle);
	const double y = point.y - gun.bolt_turn[1], z = point.z - gun.bolt_turn[2];
	// 右へ出た取っ手が、上へ回る。
	return {point.x, gun.bolt_turn[1] + y * c - z * s, gun.bolt_turn[2] + y * s + z * c};
}

double reload_clock(const GunMotionSettings& gun, double progress, bool from_empty)
{
	const bool racks = from_empty && gun.rack_at > 0.0;
	return progress * (racks || gun.in_at <= 0.0 ? 1.0 : std::min(gun.in_at + 0.26, 1.0));
}

bool reload_passed(const GunMotionSettings& gun, ReloadBeat beat, double before, double after, bool from_empty)
{
	const bool racks = from_empty && gun.rack_at > 0.0;
	double at = -1.0;
	switch (beat)
	{
	case ReloadBeat::MagOut: at = gun.out_at; break;
	case ReloadBeat::MagIn: at = gun.in_at; break;
	case ReloadBeat::Tap: at = gun.in_at > 0.0 ? gun.in_at + 0.08 : -1.0; break;
	case ReloadBeat::BoltPull: at = racks ? gun.rack_at : -1.0; break;
	case ReloadBeat::BoltRelease: at = racks ? gun.rack_at + gun.rack_span : -1.0; break;
	}
	return at > 0.0 && before < at && after >= at;
}

ReloadPose reload_pose(const GunMotionSettings& gun, double clock, bool one_by_one, bool from_empty, bool slide_locked)
{
	ReloadPose out;
	const Vec3 pull = vec(gun.mag_pull);
	if (one_by_one)
	{
		// 弾を1つ、腰から取って込め口へ押し込む。終わりと始まりで、手は込め口にある。
		out.left_to_mag = 1.0;
		const double away = ease(clock, 0.03, 0.34) * (1.0 - ease(clock, 0.4, 0.76));
		const double near = ease(clock, 0.0, 0.1) * (1.0 - shove(clock, 0.8, 0.98));
		out.mag = pull * near + Pouch * away;
		out.holds_shell = clock > 0.37;
		out.gun = vec(gun.reload_pose);
		out.gun_turn = vec(gun.reload_pose, 3);
		return out;
	}
	const double out_at = gun.out_at, in_at = gun.in_at;
	const bool racks = from_empty && gun.rack_at > 0.0;
	const double release = gun.rack_at + gun.rack_span;

	// 左手: 支え → 弾倉 → 抜いて腰へ → 新しい弾倉を差す → 底をたたく → 支えへ戻る
	const double leave = in_at + 0.1;
	const bool left_racks = racks && !gun.rack_right_hand;
	const double home = left_racks ? gun.rack_at - 0.02 : in_at + 0.24;
	out.left_to_mag = ease(clock, 0.01, out_at - 0.03) * (1.0 - ease(clock, leave, home));
	const double pulled = ease(clock, out_at - 0.015, out_at + 0.05) * (1.0 - shove(clock, in_at - 0.055, in_at));
	const double away = ease(clock, out_at + 0.035, out_at + 0.15) * (1.0 - ease(clock, in_at - 0.2, in_at - 0.06));
	out.mag = pull * pulled + Pouch * away;
	out.mag_tilt = gun.mag_tilt * std::max(away, pulled * 0.35);
	const double tap = ease(clock, in_at + 0.005, in_at + 0.045) * (1.0 - shove(clock, in_at + 0.05, in_at + 0.08));
	const double size = pull.length();
	if (size > 0.0) { out.left_extra = pull * (TapReach * tap / size); }

	// 銃: 弾倉の口が見えるように起こして傾ける。遊底を引くときは、その側を見せる。
	const double shown = ease(clock, 0.0, std::max(out_at - 0.04, 0.02)) * (1.0 - ease(clock, in_at + 0.08, in_at + 0.22));
	out.gun = vec(gun.reload_pose) * shown;
	out.gun_turn = vec(gun.reload_pose, 3) * shown;
	if (racks)
	{
		const double reach = ease(clock, gun.rack_at - 0.1, gun.rack_at - 0.01) * (1.0 - ease(clock, release + 0.015, std::min(release + 0.12, 1.0)));
		out.gun = out.gun + vec(gun.rack_pose) * reach;
		out.gun_turn = out.gun_turn + vec(gun.rack_pose, 3) * reach;
		if (gun.rack_right_hand) { out.right_to_bolt = reach; }
		else
		{
			out.left_to_bolt = ease(clock, leave, home) * (1.0 - ease(clock, release + 0.015, std::min(release + 0.12, 1.0)));
		}
		bolt_stroke(gun, std::clamp((clock - gun.rack_at) / gun.rack_span, 0.0, 1.0), out.bolt_back, out.bolt_lift);
		// 撃ち尽くして下がったまま止まっている遊底は、手を離すまで戻らない。
		if (slide_locked && clock < release - gun.rack_span * 0.18) { out.bolt_back = 1.0; }
	}
	return out;
}
} // namespace riot
