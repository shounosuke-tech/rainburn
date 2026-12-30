#include "RiotCore/Projectile.h"
#include <algorithm>

namespace riot
{
namespace
{
constexpr double FlightStep = 1.0 / 120.0;
// 触れた面から離す距離 (m)。次の刻みで同じ面に埋まらないように
constexpr double Skin = 0.002;
// 床の上で、これより遅ければ止まる (m/s)
constexpr double RestSpeed = 0.5;
// 床とみなす面の上向きの割合
constexpr double FloorUp = 0.7;
// 跳ね返りの音を鳴らす、面へ向かう速さ (m/s)
constexpr double KnockSpeed = 1.5;
// 爆風で押す向きの、水平に対する上向きの最小の割合。頭の高さで破裂しても、床へ押し付けずに飛ばす
constexpr double LeastLift = 0.3;
constexpr double SteepestPitch = 1.55;
// 炎の届く高さ: 足元が、床からこれだけ下、上まで (m)
constexpr double FireBelow = 0.5;
constexpr double FireAbove = 1.0;
// 弾は、大きくてもこの半径 (m) で出て、この時間 (秒) で決めた大きさになる
constexpr double SmallRadius = 0.06;
constexpr double GrowTime = 0.25;

Vec3 lifted(const Vec3& aim, double degrees)
{
	const double flat = std::hypot(aim.x, aim.y);
	if (flat < 1e-6 || degrees == 0.0) { return aim.normalized(); }
	const double pitch = std::min(std::atan2(aim.z, flat) + deg_to_rad(degrees), SteepestPitch);
	return {aim.x / flat * std::cos(pitch), aim.y / flat * std::cos(pitch), std::sin(pitch)};
}
} // namespace

Flight::Flight(const ProjectileSettings& projectile, const Vec3& from, const Vec3& aim)
	: position(from), velocity(lifted(aim, projectile.lift) * projectile.speed), settings(&projectile)
{
}

bool Flight::advance(double dt, const FlightResolve& resolve)
{
	carry += dt;
	// 足し引きの誤差で、1刻み分が次の更新へずれないようにする。
	while (!burst && carry >= FlightStep - 1e-9)
	{
		carry -= FlightStep;
		step(resolve);
	}
	return burst;
}

void Flight::step(const FlightResolve& resolve)
{
	age += FlightStep;
	if (age >= settings->fuse)
	{
		burst = true;
		return;
	}
	if (resting) { return; }
	velocity.z -= settings->gravity * FlightStep;
	const Vec3 to = position + velocity * FlightStep;
	const FlightHit touched = resolve(position, to);
	if (!touched.hit)
	{
		position = to;
		return;
	}
	position = touched.position + touched.normal * Skin;
	if (settings->burst_on_hit)
	{
		burst = true;
		return;
	}
	const double into = velocity.dot(touched.normal);
	if (into >= 0.0) { return; }
	velocity = (velocity - touched.normal * into) * settings->slide - touched.normal * (into * settings->bounce);
	bounces += -into >= KnockSpeed;
	resting = touched.normal.z > FloorUp && velocity.length() < RestSpeed;
}

double grown_radius(const ProjectileSettings& projectile, double age)
{
	return lerp(std::min(projectile.radius, SmallRadius), projectile.radius, std::clamp(age / GrowTime, 0.0, 1.0));
}

std::optional<double> touch_body(const Vec3& from, const Vec3& to, double radius, const Pose& pose, const HitShape& shape)
{
	if (!pose.alive) { return std::nullopt; }
	const HitShape wide{shape.head_radius + radius, shape.body_radius + radius, shape.height_scale};
	const Vec3 offset = from - pose.position;
	const bool in_body = std::hypot(offset.x, offset.y) <= wide.body_radius && offset.z >= 0.0 && offset.z <= body_top(pose.height, wide);
	const bool in_head = (offset - Vec3{0.0, 0.0, head_height(pose.height, wide)}).length() <= wide.head_radius;
	if (in_body || in_head) { return 0.0; }
	const double length = (to - from).length();
	const std::optional<BodyHit> hit = length > 0.0 ? hit_body(from, (to - from) * (1.0 / length), length, pose, wide) : std::nullopt;
	return hit ? std::optional<double>(hit->distance) : std::nullopt;
}

double blast_share(const ProjectileSettings& projectile, double distance)
{
	if (projectile.blast_radius <= 0.0 || distance > projectile.blast_radius) { return 0.0; }
	if (distance <= projectile.blast_full) { return 1.0; }
	return lerp(1.0, projectile.blast_edge, (distance - projectile.blast_full) / (projectile.blast_radius - projectile.blast_full));
}

int blast_damage(const ProjectileSettings& projectile, double distance, bool self)
{
	const double amount = projectile.damage * blast_share(projectile, distance) * (self ? projectile.self_damage : 1.0);
	return amount > 0.0 ? std::max(static_cast<int>(std::lround(amount)), 1) : 0;
}

Vec3 blast_push(const ProjectileSettings& projectile, const Vec3& from, const Vec3& body_center, double distance)
{
	Vec3 away = body_center - from;
	away.z = std::max(away.z, std::hypot(away.x, away.y) * LeastLift);
	return (away.is_zero() ? Vec3{0.0, 0.0, 1.0} : away.normalized()) * (projectile.blast_push * blast_share(projectile, distance));
}

double body_distance(const Vec3& point, const Pose& pose, const HitShape& shape)
{
	const double low = pose.position.z + shape.body_radius;
	const double high = std::max(pose.position.z + head_height(pose.height, shape) + shape.head_radius - shape.body_radius, low);
	const Vec3 closest{pose.position.x, pose.position.y, std::clamp(point.z, low, high)};
	return std::max((point - closest).length() - shape.body_radius, 0.0);
}

bool stands_in(const Vec3& center, double radius, const Vec3& feet)
{
	return std::hypot(feet.x - center.x, feet.y - center.y) <= radius && feet.z >= center.z - FireBelow && feet.z <= center.z + FireAbove;
}

bool is_smoked(const Vec3& from, const Vec3& to, const Vec3& center, double radius, double near_sight)
{
	const Vec3 way = to - from;
	const double length = way.length();
	if (length <= near_sight) { return false; }
	const double along = std::clamp((center - from).dot(way) / (length * length), 0.0, 1.0);
	return (from + way * along - center).length() < radius;
}

std::optional<double> throw_pitch(const ProjectileSettings& projectile, const Vec3& eye, const Vec3& target)
{
	const double x = std::hypot(target.x - eye.x, target.y - eye.y), z = target.z - eye.z;
	const double fast = projectile.speed * projectile.speed, g = projectile.gravity;
	if (x < 1e-3) { return std::nullopt; }
	if (g <= 0.0) { return std::atan2(z, x) - deg_to_rad(projectile.lift); }
	const double inside = fast * fast - g * (g * x * x + 2.0 * z * fast);
	if (inside < 0.0) { return std::nullopt; }
	return std::atan2(fast - std::sqrt(inside), g * x) - deg_to_rad(projectile.lift);
}
} // namespace riot
