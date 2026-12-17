#include "RiotCore/HitTest.h"
#include <limits>

namespace riot
{
namespace
{
// 記録を残す長さ (秒)
constexpr double KeepTime = 1.0;
// 頭の中心は、体の上端からこの距離 (m) 下
constexpr double HeadDrop = 0.2;
constexpr double Miss = std::numeric_limits<double>::infinity();

double ray_sphere(const Vec3& from, const Vec3& dir, const Vec3& center, double radius)
{
	const Vec3 offset = from - center;
	const double b = offset.dot(dir);
	const double discriminant = b * b - (offset.dot(offset) - radius * radius);
	if (discriminant < 0.0)
	{
		return Miss;
	}
	const double root = std::sqrt(discriminant);
	const double t = -b - root >= 0.0 ? -b - root : -b + root;
	return t >= 0.0 ? t : Miss;
}

// 縦の円柱。base は底面の中心。
double ray_cylinder(const Vec3& from, const Vec3& dir, const Vec3& base, double radius, double height)
{
	double best = Miss;
	const Vec3 offset = from - base;
	const double a = dir.x * dir.x + dir.y * dir.y;
	if (a > 0.000001)
	{
		const double b = offset.x * dir.x + offset.y * dir.y;
		const double c = offset.x * offset.x + offset.y * offset.y - radius * radius;
		const double discriminant = b * b - a * c;
		if (discriminant >= 0.0)
		{
			const double root = std::sqrt(discriminant);
			for (const double t : {(-b - root) / a, (-b + root) / a})
			{
				const double z = offset.z + dir.z * t;
				if (t >= 0.0 && z >= 0.0 && z <= height)
				{
					best = std::min(best, t);
					break;
				}
			}
		}
	}
	if (std::abs(dir.z) > 0.000001)
	{
		for (const double cap : {0.0, height})
		{
			const double t = (cap - offset.z) / dir.z;
			const Vec3 point = offset + dir * t;
			if (t >= 0.0 && std::hypot(point.x, point.y) <= radius)
			{
				best = std::min(best, t);
			}
		}
	}
	return best;
}
} // namespace

void PoseHistory::add(const Pose& pose)
{
	// 遅れて届いた古い記録は捨てる。
	if (!poses.empty() && pose.time <= poses.back().time)
	{
		return;
	}
	poses.push_back(pose);
	while (poses.size() > 2 && poses.front().time < pose.time - KeepTime)
	{
		poses.pop_front();
	}
}

std::optional<Pose> PoseHistory::latest() const
{
	if (poses.empty())
	{
		return std::nullopt;
	}
	return poses.back();
}

std::optional<Pose> PoseHistory::sample(double time) const
{
	if (poses.empty())
	{
		return std::nullopt;
	}
	if (time <= poses.front().time)
	{
		return poses.front();
	}
	for (size_t i = 1; i < poses.size(); ++i)
	{
		const Pose& a = poses[i - 1];
		const Pose& b = poses[i];
		if (b.time < time)
		{
			continue;
		}
		if (a.life != b.life)
		{
			return b;
		}
		const double t = (time - a.time) / (b.time - a.time);
		return Pose{time, a.position + (b.position - a.position) * t, lerp_angle(a.yaw, b.yaw, t), lerp(a.pitch, b.pitch, t),
			lerp(a.height, b.height, t), a.alive && b.alive, b.life};
	}
	return poses.back();
}

HitShape hit_shape_of(const CharacterSettings& character)
{
	const HitShape standard;
	return {standard.head_radius * character.head_scale * character.body_scale,
		standard.body_radius * character.width_scale * character.body_scale, character.body_scale};
}

double head_height(double pose_height, const HitShape& shape)
{
	return (pose_height - HeadDrop) * shape.height_scale;
}

double body_top(double pose_height, const HitShape& shape)
{
	return (pose_height - HeadDrop * 2.0) * shape.height_scale;
}

std::optional<BodyHit> hit_body(const Vec3& from, const Vec3& dir, double max_distance, const Pose& pose, const HitShape& shape)
{
	if (!pose.alive)
	{
		return std::nullopt;
	}
	const double head = ray_sphere(from, dir, pose.position + Vec3{0.0, 0.0, head_height(pose.height, shape)}, shape.head_radius);
	const double body = ray_cylinder(from, dir, pose.position, shape.body_radius, body_top(pose.height, shape));
	const double best = std::min(head, body);
	if (best > max_distance)
	{
		return std::nullopt;
	}
	return BodyHit{best, head <= body};
}

double rewind_time(double view_time, double now, double max_rewind)
{
	// 壊れた値 (NaN) が届いたら巻き戻さない。
	return std::isfinite(view_time) ? std::clamp(view_time, now - max_rewind, now) : now;
}
} // namespace riot
