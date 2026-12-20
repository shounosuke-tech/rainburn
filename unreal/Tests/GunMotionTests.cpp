// 手元の銃の揺れとリロードの動き。見た目だけの物なので、確かめるのは性質 (途切れない、元に戻る、向き) まで。
#include "RiotCore/GunMotion.h"
#include "Test.h"
#include <functional>

using namespace riot;
using namespace test;

namespace
{
constexpr double Run = 10.0;

// seconds 秒動かし、途中の offset と turn の最大を返す。
double sway_peak(GunSway& sway, double seconds, int rate, double weight, const std::function<SwayInput(double)>& input, const std::function<double(const GunSway&)>& measure)
{
	double peak = 0.0;
	for (int i = 0; i < static_cast<int>(seconds * rate); ++i)
	{
		sway.advance(1.0 / rate, live_data().sway, Run, weight, input(static_cast<double>(i) / rate));
		peak = std::max(peak, std::abs(measure(sway)));
	}
	return peak;
}
SwayInput running(double) { SwayInput in; in.velocity = {Run, 0.0, 0.0}; return in; }
double up(const GunSway& sway) { return sway.offset().z; }
} // namespace

TEST(GunSway_SameAtAnyFrameRate)
{
	GunSway slow, fast;
	sway_peak(slow, 2.0, 30, 1.0, running, up);
	sway_peak(fast, 2.0, 144, 1.0, running, up);
	CHECK_MSG(near_vec(slow.offset(), fast.offset(), 0.25), text(slow.offset()) + text(fast.offset()));
	CHECK_MSG(near_vec(slow.turn(), fast.turn(), 0.35), text(slow.turn()) + text(fast.turn()));
}

TEST(GunSway_MovesWithTheBody)
{
	const auto still = [](double) { return SwayInput{}; };
	const auto aimed = [](double t) { SwayInput in = running(t); in.aim = 1.0; return in; };
	const auto side = [](const GunSway& sway) { return sway.offset().y; };
	GunSway idle, moving, aiming;
	const double quiet = sway_peak(idle, 3.0, 60, 1.0, still, up), bob = sway_peak(moving, 3.0, 60, 1.0, running, side), steady = sway_peak(aiming, 3.0, 60, 1.0, aimed, side);
	CHECK(quiet > 0.0 && quiet < 0.5);
	CHECK(bob > 1.0);
	// のぞき込みの間は、照準器が照準から外れて見えない。
	CHECK_MSG(steady < 0.4, std::to_string(steady));
	// 止まれば、息の揺れまで戻る。
	CHECK(sway_peak(moving, 2.0, 60, 1.0, still, up) > 0.0);
	CHECK(moving.offset().length() < 0.6 && moving.turn().length() < 1.0);
}

TEST(GunSway_LagsAndLands)
{
	// 右を向くと、銃口は遅れて左に残る。重い銃ほど遅れる。
	const auto turning = [](double t) { SwayInput in; in.yaw = t * 180.0; return in; };
	GunSway light, heavy;
	const auto yaw = [](const GunSway& sway) { return sway.turn().y; };
	sway_peak(light, 0.5, 60, 0.6, turning, yaw);
	sway_peak(heavy, 0.5, 60, 1.7, turning, yaw);
	CHECK(light.turn().y < -0.5 && heavy.turn().y < light.turn().y);
	// 180 度をまたいでも跳ねない。
	GunSway wrapped;
	const double jump = sway_peak(wrapped, 0.5, 60, 1.0, [](double t) { SwayInput in; in.yaw = std::remainder(179.0 + t * 10.0, 360.0); return in; }, yaw);
	CHECK(jump < 1.0);
	// 着地すると沈む。高いほど深い。
	const auto land = [](double speed) {
		GunSway sway;
		SwayInput in;
		in.grounded = false;
		in.velocity = {0.0, 0.0, -speed};
		sway.advance(1.0 / 60, live_data().sway, Run, 1.0, in);
		double low = 0.0;
		for (int i = 0; i < 30; ++i) { sway.advance(1.0 / 60, live_data().sway, Run, 1.0, SwayInput{}); low = std::min(low, sway.offset().z); }
		return low;
	};
	CHECK(land(8.0) < land(3.0) && land(3.0) < -0.2 && land(50.0) > -8.0);
}

TEST(GunReload_Data)
{
	for (const auto& [name, gun] : live_data().gun_motion)
	{
		const WeaponSettings& weapon = live_data().weapons.at(name);
		const bool magazine = !weapon.uses_heat() && !weapon.reload_one_by_one;
		CHECK_MSG(magazine == (gun.out_at > 0.0) && magazine == (gun.in_at > 0.0), name + ": 弾倉の時刻");
		CHECK_MSG(!magazine || (gun.out_at > 0.1 && gun.in_at > gun.out_at + 0.3), name + ": 抜いてから差すまでが短い");
		CHECK_MSG((gun.rack_at > 0.0) == (magazine && !weapon.rack_sound.empty()), name + ": 遊底の時刻と音");
		CHECK_MSG(gun.rack_at == 0.0 || (gun.rack_at > gun.in_at + 0.15 && gun.rack_at + gun.rack_span <= 0.9), name + ": 遊底を引く時刻");
	}
}

TEST(GunReload_Smooth)
{
	for (const auto& [name, gun] : live_data().gun_motion)
	{
		if (gun.in_at <= 0.0) { continue; }
		for (const bool empty : {false, true})
		{
			const bool racks = empty && gun.rack_at > 0.0;
			ReloadPose last = reload_pose(gun, 0.0, false, empty, false);
			CHECK_MSG(last.gun.is_zero() && last.mag.is_zero() && last.left_to_mag == 0.0, name + ": 始まり");
			int beats[5] = {};
			double lowest = 0.0, back = 0.0;
			constexpr int Steps = 400;
			for (int i = 1; i <= Steps; ++i)
			{
				const double before = reload_clock(gun, (i - 1.0) / Steps, empty), now = reload_clock(gun, static_cast<double>(i) / Steps, empty);
				const ReloadPose pose = reload_pose(gun, now, false, empty, false);
				CHECK_MSG(near_vec(pose.gun, last.gun, 0.6) && near_vec(pose.mag, last.mag, 2.5) && near_vec(pose.gun_turn, last.gun_turn, 2.0), name + ": 動きが飛ぶ " + std::to_string(now));
				CHECK_MSG(std::abs(pose.left_to_mag - last.left_to_mag) < 0.08 && std::abs(pose.right_to_bolt - last.right_to_bolt) < 0.08, name + ": 手が飛ぶ");
				// 抜く前と差した後は、弾倉が銃に収まっている。
				if (now < gun.out_at - 0.02 || now > gun.in_at) { CHECK_MSG(pose.mag.is_zero(), name + ": 弾倉が浮く"); }
				// 弾倉が動いている間は、左手が持っている。
				if (!pose.mag.is_zero()) { CHECK_MSG(pose.left_to_mag > 0.97, name + ": 弾倉だけが動く"); }
				// 遊底が動いている間は、どちらかの手が持っている (離して戻る間を除く)。
				if (pose.bolt_back > 0.05 && now < gun.rack_at + gun.rack_span * 0.8) { CHECK_MSG(std::max(pose.left_to_bolt, pose.right_to_bolt) > 0.95, name + ": 遊底だけが動く"); }
				for (int beat = 0; beat < 5; ++beat) { beats[beat] += reload_passed(gun, static_cast<ReloadBeat>(beat), before, now, empty); }
				lowest = std::min(lowest, pose.mag.z);
				back = std::max(back, pose.bolt_back);
				last = pose;
			}
			CHECK_MSG(last.gun.length() < 0.1 && last.left_to_mag < 0.01 && last.left_to_bolt < 0.01 && last.right_to_bolt < 0.01 && last.bolt_back < 0.01, name + ": 終わりに元へ戻らない");
			CHECK_MSG(beats[0] == 1 && beats[1] == 1 && beats[2] == 1 && beats[3] == (racks ? 1 : 0) && beats[4] == beats[3], name + ": 音の回数");
			CHECK_MSG(lowest < -25.0 && (back > 0.99) == racks, name + ": 抜ききらない、引ききらない");
		}
	}
}

TEST(GunReload_Shells)
{
	const GunMotionSettings& gun = live_data().gun_motion.at("shotgun");
	const ReloadPose start = reload_pose(gun, 0.0, true, true, false), end = reload_pose(gun, 1.0, true, true, false), middle = reload_pose(gun, 0.37, true, true, false);
	CHECK(near_vec(start.mag, end.mag, 0.01));
	CHECK(middle.mag.z < -25.0 && !reload_pose(gun, 0.2, true, true, false).holds_shell && end.holds_shell);
}
