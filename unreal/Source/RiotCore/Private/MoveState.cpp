#include "RiotCore/MoveState.h"

namespace riot::motion
{
namespace
{
Vec3 flat(const Vec3& v) { return {v.x, v.y, 0.0}; }

Vec3 facing(double yaw) { return Vec3{1.0, 0.0, 0.0}.rotated_yaw(yaw); }

// 止めていた向き、または逆の向きのキーが新しく入ったか。
bool is_fresh(int now, int before) { return now != 0 && now != before; }

Vec3 wall_ahead(const MoveProbe& probe, double yaw)
{
	Vec3 normal;
	double distance = 0.0;
	const Vec3 forward = facing(yaw);
	if (!probe.find_wall(forward, WallProbe, normal, distance) || forward.dot(-normal) < WallFacing)
	{
		return {};
	}
	return normal;
}

// 周り8方向で、いちばん近い壁。直前に蹴った壁は除く。
Vec3 kickable_wall(const MoveState& state, const MoveProbe& probe, double yaw, double reach)
{
	Vec3 best;
	double best_distance = 1e9;
	for (int i = 0; i < 8; ++i)
	{
		Vec3 normal;
		double distance = 0.0;
		if (probe.find_wall(facing(yaw + i * Pi / 4.0), reach, normal, distance) && normal.dot(state.kicked_wall) <= WallSame && distance < best_distance)
		{
			best = normal;
			best_distance = distance;
		}
	}
	return best;
}

bool try_start_mantle(MoveState& state, const Vec3& wall, const MoveProbe& probe, const PlayerSettings& settings)
{
	if (wall.is_zero())
	{
		return false;
	}
	const Vec3 ahead = -wall * (WallProbe + MantleDepth);
	double height = 0.0;
	if (!probe.find_ledge(settings.mantle_reach, ahead, height) || height <= settings.max_step_height)
	{
		return false;
	}
	state.mantle_from = probe.feet();
	state.mantle_rise = {0.0, 0.0, height + 0.01};
	state.mantle_ahead = ahead;
	state.mantle_left = settings.mantle_time;
	state.climbing = false;
	state.sliding = false;
	return true;
}

Vec3 update_slide(MoveState& state, const MoveInput& input, const Vec3& horizontal, bool grounded, const PlayerSettings& settings, double dt)
{
	state.slide_boost_wait = std::max(state.slide_boost_wait - dt, 0.0);
	const double speed = horizontal.length();
	if (state.sliding)
	{
		state.sliding = grounded && state.crouching && input.aim_speed <= 0.0 && speed > settings.slide_end_speed;
		return horizontal;
	}
	// しゃがみキーを押したまま着地した場合も、勢いがあれば滑り始める。
	if (!grounded || !input.crouch || input.aim_speed > 0.0 || speed < settings.slide_enter_speed)
	{
		return horizontal;
	}
	state.sliding = true;
	if (state.slide_boost_wait > 0.0)
	{
		return horizontal;
	}
	state.slide_boost_wait = settings.slide_boost_cooldown;
	return horizontal.normalized() * std::max(speed, settings.slide_speed);
}

void update_climb(MoveState& state, const MoveInput& input, const Vec3& wall, Vec3& velocity, const PlayerSettings& settings, double dt)
{
	if (state.climbing)
	{
		state.climb_left -= settings.wall_climb_speed * dt;
		if (wall.is_zero() || !input.jump_held || state.climb_left <= 0.0)
		{
			state.climbing = false;
			velocity.z = std::min(velocity.z, 0.0);
		}
	}
	else if (state.climb_available && input.jump_held && !wall.is_zero() && flat(velocity).dot(-wall) >= settings.wall_climb_min_speed)
	{
		state.climbing = true;
		state.climb_available = false;
		state.climb_left = settings.wall_climb_height;
	}
	if (state.climbing)
	{
		state.climb_wall = wall;
		velocity.z = settings.wall_climb_speed;
	}
}
} // namespace

void update_crouch(MoveState& state, const MoveInput& input, bool blocked_above, const PlayerSettings& settings, double dt)
{
	// 頭上がふさがっている間は、キーを離しても立ち上がらない。
	state.crouching = input.crouch || blocked_above;
	const double target = state.crouching ? settings.crouch_height : StandHeight;
	const double step = (StandHeight - settings.crouch_height) / settings.crouch_time * dt;
	state.height = state.height < target ? std::min(state.height + step, target) : std::max(state.height - step, target);
}

void start_dash(MoveState& state, const MoveInput& input, const AbilitySettings& ability, int slot)
{
	const Vec3 wish = wish_direction(input.forward, input.right, input.yaw);
	const Vec3 direction = ability.dash_follows_move && !wish.is_zero() ? wish : facing(input.yaw);
	state.dash_velocity = direction * (ability.dash_distance / ability.dash_time);
	state.dash_left = ability.dash_time;
	state.dash_slot = slot;
	state.mantle_left = 0.0;
	state.sliding = state.climbing = false;
}

Vec3 stop_dash(MoveState& state, const PlayerSettings& settings)
{
	const Vec3 after = state.dash_velocity.normalized() * std::min(state.dash_velocity.length(), settings.sprint_speed);
	state.dash_velocity = state.dash_now = {};
	state.dash_left = 0.0;
	return after;
}

bool dash_reaches(const MoveState& state, const Vec3& offset, double reach)
{
	return offset.length() <= reach && flat(offset).dot(state.dash_velocity) >= 0.0;
}

MoveStep begin_move(MoveState& state, const MoveInput& input, const Vec3& before, bool on_floor, const MoveProbe& probe, const PlayerSettings& settings, double dt)
{
	Vec3 velocity = before;
	MoveStep step;
	state.jump_buffer_left = input.jump_pressed ? settings.jump_buffer_time : std::max(state.jump_buffer_left - dt, 0.0);
	const bool fresh_move = is_fresh(input.forward, state.previous_forward) || is_fresh(input.right, state.previous_right);
	state.previous_forward = input.forward;
	state.previous_right = input.right;
	if (state.is_dashing())
	{
		if (state.dash_left > 1e-6)
		{
			state.dash_now = state.dash_velocity * std::min(state.dash_left / dt, 1.0);
			state.dash_left = std::max(state.dash_left - dt, 0.0);
			step.velocity = state.dash_now;
			return step;
		}
		velocity = stop_dash(state, settings);
	}
	step.velocity = velocity;
	if (state.mantle_left > 0.0)
	{
		step.mantling = true;
		step.velocity = {};
		return step;
	}
	if (on_floor)
	{
		state.climb_available = true;
		state.climbing = false;
		state.kicked_wall = {};
		state.tap_strafes_left = settings.tap_strafe_count;
		state.ground_time += dt;
	}
	else
	{
		state.ground_time = 0.0;
	}
	// 着地の少し前に押したジャンプも、着地した瞬間に跳ぶ。
	// 跳ぶ瞬間は空中として扱い、地面の減速で勢いを失わないようにする。
	step.jumped = on_floor && state.jump_buffer_left > 0.0;
	const bool grounded = on_floor && !step.jumped;
	Vec3 horizontal = update_slide(state, input, flat(velocity), grounded, settings, dt);
	if (step.jumped)
	{
		state.jump_buffer_left = 0.0;
		step.velocity = horizontal + Vec3{0.0, 0.0, jump_velocity(settings.jump_height, settings.gravity)};
		return step;
	}
	if (on_floor)
	{
		step.velocity = horizontal + Vec3{0.0, 0.0, velocity.z};
		return step;
	}
	// 空中で移動キーを押した瞬間、勢いの向きをその方向へ曲げる (タップストレイフ)。
	const Vec3 direction = wish_direction(input.forward, input.right, input.yaw);
	if (fresh_move && state.tap_strafes_left > 0 && !direction.is_zero() && horizontal.length() >= settings.tap_strafe_min_speed)
	{
		horizontal = tap_strafe_velocity(horizontal, direction, settings);
		--state.tap_strafes_left;
	}
	step.velocity = horizontal + Vec3{0.0, 0.0, velocity.z};
	if (input.jump_pressed)
	{
		const Vec3 wall = kickable_wall(state, probe, input.yaw, settings.wall_jump_reach);
		if (!wall.is_zero())
		{
			state.kicked_wall = wall;
			state.jump_buffer_left = 0.0;
			state.climbing = false;
			step.velocity = wall_jump_velocity(horizontal, wall, settings.wall_jump_push_speed) + Vec3{0.0, 0.0, jump_velocity(settings.wall_jump_height, settings.gravity)};
			return step;
		}
	}
	// 空中で前へ進もうとしているときだけ、よじ登りと壁登りを試す。
	if (input.forward <= 0)
	{
		state.climbing = false;
		return step;
	}
	const Vec3 wall = wall_ahead(probe, input.yaw);
	if (try_start_mantle(state, wall, probe, settings))
	{
		step.mantling = true;
		step.velocity = {};
		return step;
	}
	update_climb(state, input, wall, step.velocity, settings, dt);
	return step;
}

Vec3 planar_velocity(const MoveState& state, const MoveInput& input, const Vec3& horizontal, bool grounded, const PlayerSettings& settings, double dt)
{
	if (state.is_dashing())
	{
		return state.dash_now;
	}
	const Vec3 direction = wish_direction(input.forward, input.right, input.yaw);
	if (state.sliding && grounded)
	{
		return slide_velocity(horizontal, direction, settings, dt);
	}
	if (grounded)
	{
		// 着地した直後は、走るより速い勢いを落とさない。この間に跳べば勢いをつなげる。
		if (state.ground_time <= settings.landing_grace_time && horizontal.length() > settings.sprint_speed)
		{
			return horizontal;
		}
		double speed = state.crouching ? settings.crouch_speed : input.sprint ? settings.sprint_speed : settings.walk_speed;
		if (input.aim_speed > 0.0)
		{
			speed = std::min(speed, input.aim_speed);
		}
		return ground_velocity(horizontal, direction, speed * input.speed_scale, settings, dt);
	}
	// 登っている間は壁に押し付け、横へ流れないようにする。
	return state.climbing ? -state.climb_wall : air_velocity(horizontal, direction, settings, dt);
}

Vec3 mantle_position(MoveState& state, const PlayerSettings& settings, double dt)
{
	state.mantle_left = std::max(state.mantle_left - dt, 0.0);
	const double progress = 1.0 - state.mantle_left / settings.mantle_time;
	const double rise = std::min(progress / MantleRiseShare, 1.0);
	const double ahead = std::clamp((progress - MantleRiseShare) / (1.0 - MantleRiseShare), 0.0, 1.0);
	return state.mantle_from + state.mantle_rise * rise + state.mantle_ahead * ahead;
}

double eye_height(double body_height, const PlayerSettings& settings, double scale)
{
	const double crouch = (StandHeight - body_height) / (StandHeight - settings.crouch_height);
	return lerp(StandEyeHeight, settings.crouch_eye_height, crouch) * scale;
}
} // namespace riot::motion
