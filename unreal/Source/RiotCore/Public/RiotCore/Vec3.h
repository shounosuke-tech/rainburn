#pragma once
#include <algorithm>
#include <cmath>

namespace riot
{
constexpr double Pi = 3.14159265358979323846;
inline double deg_to_rad(double degrees) { return degrees * Pi / 180.0; }

struct Vec3
{
	double x = 0.0, y = 0.0, z = 0.0;

	Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
	Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
	Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
	Vec3 operator-() const { return {-x, -y, -z}; }
	double dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
	Vec3 cross(const Vec3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
	double length() const { return std::sqrt(dot(*this)); }
	bool is_zero() const { return std::abs(x) < 1e-5 && std::abs(y) < 1e-5 && std::abs(z) < 1e-5; }
	Vec3 normalized() const
	{
		const double size = length();
		return size > 0.0 ? *this * (1.0 / size) : Vec3{};
	}
	Vec3 limit_length(double limit) const
	{
		const double size = length();
		return size > limit && size > 0.0 ? *this * (limit / size) : *this;
	}
	Vec3 move_toward(const Vec3& to, double step) const
	{
		const Vec3 gap = to - *this;
		const double size = gap.length();
		return size <= step || size < 1e-5 ? to : *this + gap * (step / size);
	}
	// Z 軸まわりの回転。正で X (前) から Y (右) へ回る。
	Vec3 rotated_yaw(double angle) const
	{
		const double c = std::cos(angle), s = std::sin(angle);
		return {x * c - y * s, x * s + y * c, z};
	}
	// 水平面で、自分から to へ回る角度 (-π〜π)。
	double yaw_angle_to(const Vec3& to) const { return std::atan2(x * to.y - y * to.x, x * to.x + y * to.y); }
};

inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double wrap_angle(double angle) { return std::remainder(angle, 2.0 * Pi); }
inline double lerp_angle(double a, double b, double t) { return a + wrap_angle(b - a) * t; }
} // namespace riot
