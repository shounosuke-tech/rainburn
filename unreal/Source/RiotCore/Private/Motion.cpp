#include "RiotCore/Motion.h"

namespace riot::motion
{
namespace
{
Vec3 turn(const Vec3& velocity, double angle, double limit)
{
	return velocity.rotated_yaw(std::clamp(angle, -limit, limit));
}
} // namespace

double jump_velocity(double height, double gravity)
{
	return std::sqrt(2.0 * gravity * height);
}

Vec3 wish_direction(double forward, double right, double yaw)
{
	return Vec3{forward, right, 0.0}.limit_length(1.0).rotated_yaw(yaw);
}

Vec3 ground_velocity(const Vec3& current, const Vec3& direction, double speed, const PlayerSettings& settings, double dt)
{
	if (direction.is_zero())
	{
		return current.move_toward({}, settings.deceleration * dt);
	}
	double keep = speed;
	if (current.dot(direction) > 0.0 && current.length() > settings.sprint_speed + 0.01)
	{
		keep = std::max(speed, current.length() - settings.overspeed_decay * dt);
	}
	return current.move_toward(direction * keep, settings.acceleration * dt);
}

Vec3 air_velocity(const Vec3& current, const Vec3& direction, const PlayerSettings& settings, double dt)
{
	if (direction.is_zero())
	{
		return current;
	}
	// キーの方向の速さが足りない分だけを加える。すでに速く動いていれば、勢いはそのまま残る。
	const Vec3 unit = direction.normalized();
	const double missing = settings.air_control_speed * direction.length() - current.dot(unit);
	if (missing <= 0.0)
	{
		return current;
	}
	const double gain = std::min(settings.air_acceleration * dt, missing);
	return (current + unit * gain).limit_length(std::max(current.length(), settings.air_control_speed));
}

Vec3 tap_strafe_velocity(const Vec3& current, const Vec3& direction, const PlayerSettings& settings)
{
	return turn(current, current.yaw_angle_to(direction), deg_to_rad(settings.tap_strafe_turn)) * settings.tap_strafe_speed_keep;
}

Vec3 wall_jump_velocity(const Vec3& horizontal, const Vec3& wall, double push_speed)
{
	return horizontal - wall * horizontal.dot(wall) + wall * push_speed;
}

Vec3 slide_velocity(const Vec3& current, const Vec3& direction, const PlayerSettings& settings, double dt)
{
	const Vec3 next = current.move_toward({}, settings.slide_deceleration * dt);
	if (direction.is_zero() || current.dot(direction) <= 0.0)
	{
		return next;
	}
	return turn(next, current.yaw_angle_to(direction), deg_to_rad(settings.slide_turn_rate) * dt);
}
} // namespace riot::motion
