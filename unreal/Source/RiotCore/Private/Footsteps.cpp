#include "RiotCore/Footsteps.h"
#include <algorithm>
#include <cmath>

namespace riot
{
namespace
{
// これより速い移動は、生き返りなどの瞬間移動とみなす (m/s)
constexpr double Teleport = 40.0;
// 速さをならす時間 (秒)。通信で飛び飛びに届く動きでも、歩幅が乱れない
constexpr double SpeedBlend = 0.1;
// 立ち止まった後の最初の一歩は、半歩で鳴る
constexpr double FirstStride = 0.5;
} // namespace

StepSound Footsteps::advance(double dt, const FootstepSettings& set, const StepInput& in)
{
	StepSound out;
	const Vec3 moved = last ? in.feet - *last : Vec3{};
	const double distance = std::hypot(moved.x, moved.y);
	const bool jumped_away = dt <= 0.0 || moved.length() > Teleport * dt + 0.5;
	if (!last || jumped_away || !in.alive)
	{
		last = in.feet;
		speed = 0.0;
		stride = FirstStride;
		highest = in.feet.z;
		was_grounded = in.grounded;
		was_sliding = in.sliding;
		last_footfalls = in.footfalls;
		return out;
	}
	last = in.feet;
	speed += (distance / dt - speed) * (1.0 - std::exp(-dt / SpeedBlend));

	const bool quiet = in.crouched || speed < set.quiet_speed;
	const bool runs = !quiet && speed >= set.run_speed;
	const double volume = quiet ? set.quiet_volume : runs ? set.run_volume : set.walk_volume;
	const double reach = quiet ? set.quiet_distance : runs ? set.run_distance : set.walk_distance;
	const auto sound = [&](StepSound::Kind kind, double loud, double far) { out = {kind, loud, far, ++count}; };

	if (!in.grounded) { highest = std::max(highest, in.feet.z); }
	const bool landed = in.grounded && !was_grounded;
	const bool new_footfall = in.footfalls && last_footfalls && *in.footfalls != *last_footfalls;
	last_footfalls = in.footfalls;
	if (landed && highest - in.feet.z >= set.land_drop_min)
	{
		const double hard = std::clamp((highest - in.feet.z - set.land_drop_min) / std::max(set.land_drop_max - set.land_drop_min, 1e-6), 0.0, 1.0);
		sound(StepSound::Kind::Land, lerp(set.land_volume_min, set.land_volume_max, hard), set.run_distance);
		stride = 0.0;
	}
	else if (in.sliding && in.grounded && !was_sliding)
	{
		sound(StepSound::Kind::Slide, set.slide_volume, set.run_distance);
	}
	else if (in.grounded && !in.sliding && speed > set.still_speed)
	{
		const double pace = std::clamp(speed / set.run_speed, 0.0, 1.0);
		stride += distance / lerp(set.stride_slow, set.stride_run, pace);
		if (in.footfalls ? new_footfall : stride >= 1.0)
		{
			stride = std::fmod(stride, 1.0);
			sound(StepSound::Kind::Step, volume, reach);
		}
	}
	else if (in.grounded && speed <= set.still_speed)
	{
		stride = FirstStride;
	}
	if (in.grounded) { highest = in.feet.z; }
	was_grounded = in.grounded;
	was_sliding = in.sliding;
	return out;
}
} // namespace riot
