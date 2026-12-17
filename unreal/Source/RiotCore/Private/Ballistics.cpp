#include "RiotCore/Ballistics.h"

namespace riot::ballistics
{
namespace
{
// 跳ね返った弾を、当たった面から離す距離 (m)。同じ面にもう一度当たらないようにする
constexpr double BounceLift = 0.01;
// 反動の乱数に使う粒の番号 (散弾の粒と重ならない数)
constexpr int RecoilPellet = 63;
} // namespace

uint64_t seed_for(int shot, int pellet)
{
	return static_cast<uint64_t>(shot) * 64 + static_cast<uint64_t>(pellet) + 1;
}

double random_unit(uint64_t seed, int index)
{
	// SplitMix64。標準の乱数の分布は処理系で結果が変わるので使わない。
	uint64_t z = seed * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(index + 1) * 0xD1B54A32D192ED03ull;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	z ^= z >> 31;
	return static_cast<double>(z >> 11) * (1.0 / 9007199254740992.0);
}

Vec3 spread_direction(const Vec3& aim, double degrees, uint64_t seed)
{
	if (degrees <= 0.0)
	{
		return aim;
	}
	const double angle = deg_to_rad(degrees) * std::sqrt(random_unit(seed, 0));
	const double around = random_unit(seed, 1) * 2.0 * Pi;
	Vec3 side = aim.cross({0.0, 0.0, 1.0});
	if (side.is_zero())
	{
		side = aim.cross({0.0, 1.0, 0.0});
	}
	side = side.normalized();
	const Vec3 up = side.cross(aim).normalized();
	return (aim + (side * std::cos(around) + up * std::sin(around)) * std::tan(angle)).normalized();
}

double spread_at(const WeaponSettings& gun, double aim_amount)
{
	return lerp(gun.hip_spread, gun.ads_spread, std::clamp(aim_amount, 0.0, 1.0));
}

double recoil_side(const WeaponSettings& gun, int shot)
{
	if (gun.recoil_side <= 0.0)
	{
		return 0.0;
	}
	const double swing = random_unit(seed_for(shot, RecoilPellet), 0) * 2.0 - 1.0;
	return std::clamp(gun.recoil_side_bias + swing, -1.0, 1.0) * gun.recoil_side;
}

double falloff(const WeaponSettings& gun, double distance)
{
	if (gun.falloff_start <= 0.0 || distance <= gun.falloff_start)
	{
		return 1.0;
	}
	if (distance >= gun.falloff_end || gun.falloff_end <= gun.falloff_start)
	{
		return gun.falloff_min_multiplier;
	}
	return lerp(1.0, gun.falloff_min_multiplier, (distance - gun.falloff_start) / (gun.falloff_end - gun.falloff_start));
}

int shot_damage(const WeaponSettings& gun, double distance, bool weak)
{
	const double amount = gun.damage * falloff(gun, distance) * (weak ? gun.weak_point_multiplier : 1.0);
	return std::max(static_cast<int>(std::lround(amount)), 1);
}

std::vector<Segment> trace(const Resolve& resolve, const Vec3& from, const Vec3& direction, double max_range, int bounces)
{
	std::vector<Segment> segments;
	Vec3 start = from;
	Vec3 heading = direction.normalized();
	double travelled = 0.0;
	for (int bounce = 0; bounce <= bounces && max_range - travelled > 0.0; ++bounce)
	{
		const Vec3 target = start + heading * (max_range - travelled);
		const RayHit hit = resolve(start, target, bounce > 0);
		const Vec3 end = hit.hit ? hit.position : target;
		travelled += (end - start).length();
		segments.push_back({start, end, hit, travelled});
		if (!hit.hit || hit.body || hit.normal.is_zero())
		{
			break;
		}
		const Vec3 normal = hit.normal.normalized();
		heading = heading - normal * (2.0 * heading.dot(normal));
		start = end + normal * BounceLift;
	}
	return segments;
}
} // namespace riot::ballistics
