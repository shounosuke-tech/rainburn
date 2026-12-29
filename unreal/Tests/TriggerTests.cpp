// 引き金の部品 (バースト、溜め) と足音。
#include "RiotCore/Bot.h"
#include "RiotCore/Footsteps.h"
#include "RiotCore/WeaponState.h"
#include "Test.h"

using namespace riot;
using namespace test;

namespace
{
constexpr double Step = 1.0 / 60.0;
const WeaponSettings& gun(const std::string& name) { return live_data().weapons.at(name); }
} // namespace

TEST(Data_Triggers)
{
	for (const auto& [name, item] : read_json("Content/Data/gun_triggers.json").object) { CHECK_MSG(live_data().weapons.count(name) == 1, name); }
	for (const auto& [name, item] : live_data().weapons)
	{
		CHECK_MSG(!item.uses_burst() || (item.trigger.burst_rate > item.shots_per_second && !item.automatic), name + ": バーストの速さ");
		// 押し続けているかは、連射の銃にだけ伝わる。
		CHECK_MSG(!item.uses_charge() || item.automatic, name + ": 溜める銃は automatic にする");
	}
}

TEST(Trigger_Burst)
{
	const WeaponSettings& burst = gun("burst");
	for (const double rate : {30.0, 60.0, 144.0})
	{
		WeaponState state(burst);
		state.request_fire();
		int fired = 0;
		double last = 0.0;
		for (int i = 0; i < static_cast<int>(rate); ++i)
		{
			if (state.advance(1.0 / rate) == FireResult::Fired) { ++fired; last = i / rate; }
		}
		CHECK(fired == burst.trigger.burst_count);
		CHECK_NEAR(last, (burst.trigger.burst_count - 1) / burst.trigger.burst_rate, 1.5 / rate);
	}
	// 連打しても、間は shots_per_second より短くならない。
	WeaponState fast(burst);
	int fired = 0;
	for (int i = 0; i < 60; ++i) { fast.request_fire(); fired += fast.advance(Step) == FireResult::Fired; }
	CHECK_MSG(fired >= 6 && fired <= 9, std::to_string(fired));
	// 持ち替えると残りは出ない。弾倉の残りが足りなければ、そこで終わる。
	WeaponState cut(burst);
	cut.request_fire();
	CHECK(cut.advance(Step) == FireResult::Fired);
	cut.cancel_reload();
	cut.delay(0.3);
	for (int i = 0; i < 60; ++i) { CHECK(cut.advance(Step) == FireResult::None); }
	WeaponState dry(burst);
	dry.ammo = 2;
	dry.request_fire();
	fired = 0;
	for (int i = 0; i < 60; ++i) { fired += dry.advance(Step) == FireResult::Fired; }
	CHECK(fired == 2 && dry.ammo == 0);
}

TEST(Trigger_Charge)
{
	const WeaponSettings& rail = gun("railgun");
	for (const double rate : {30.0, 60.0, 144.0})
	{
		WeaponState state(rail);
		double time = 0.0;
		while (time < 3.0 && state.advance(1.0 / rate, true) != FireResult::Fired) { time += 1.0 / rate; }
		CHECK_NEAR(time, rail.trigger.charge_time, 1.5 / rate);
		CHECK(state.charge == 0.0);
	}
	// 途中で離すとやり直し。軽く押すだけでは撃てない。
	WeaponState state(rail);
	const int most = static_cast<int>(rail.trigger.charge_time / Step) - 3;
	for (int turn = 0; turn < 3; ++turn)
	{
		state.request_fire();
		for (int i = 0; i < most; ++i) { CHECK(state.advance(Step, true) == FireResult::None); }
		CHECK(state.charge_share() > 0.8);
		CHECK(state.advance(Step, false) == FireResult::None && state.charge == 0.0);
	}
	// 弾切れなら、押した瞬間に空撃ちになる。
	state.ammo = 0;
	state.request_fire();
	CHECK(state.advance(Step, true) == FireResult::Empty);
}

TEST(Footsteps_Rhythm)
{
	const FootstepSettings& set = live_data().footsteps;
	const PlayerSettings& player = live_data().player;
	const auto walk = [&](double speed, double rate, bool crouched, double seconds, StepSound& last) {
		Footsteps feet;
		int steps = 0;
		for (int i = 0; i < static_cast<int>(seconds * rate); ++i)
		{
			StepInput in;
			in.feet = {speed * i / rate, 0.0, 0.0};
			in.crouched = crouched;
			const StepSound sound = feet.advance(1.0 / rate, set, in);
			if (sound.kind == StepSound::Kind::Step) { ++steps; last = sound; }
		}
		return steps;
	};
	StepSound run, stroll, sneak, still;
	const int fast = walk(player.sprint_speed, 60.0, false, 10.0, run);
	CHECK(std::abs(fast - walk(player.sprint_speed, 30.0, false, 10.0, run)) <= 1 && std::abs(fast - walk(player.sprint_speed, 144.0, false, 10.0, run)) <= 1);
	CHECK_NEAR(static_cast<double>(fast), player.sprint_speed * 10.0 / set.stride_run, 2.0);
	CHECK(walk(player.walk_speed, 60.0, false, 5.0, stroll) > 5);
	CHECK(walk(player.crouch_speed, 60.0, true, 5.0, sneak) > 2);
	CHECK(walk(0.0, 60.0, false, 5.0, still) == 0);
	// 走る、歩く、しゃがむの順に、遠くまで大きく聞こえる。
	CHECK(run.distance > stroll.distance && stroll.distance > sneak.distance && run.volume > stroll.volume && stroll.volume > sneak.volume);
	// 飛び飛びに届く動き (3回に1回だけ動く) でも、歩数は変わらない。
	Footsteps jerky;
	int steps = 0;
	for (int i = 0; i < 600; ++i)
	{
		StepInput in;
		in.feet = {player.sprint_speed * (i / 3 * 3) * Step, 0.0, 0.0};
		steps += jerky.advance(Step, set, in).kind == StepSound::Kind::Step;
	}
	CHECK_MSG(std::abs(steps - fast) <= 3, std::to_string(steps) + " / " + std::to_string(fast));
}

TEST(Footsteps_LandSlideRespawn)
{
	const FootstepSettings& set = live_data().footsteps;
	using Kind = StepSound::Kind;
	const auto drop = [&](double height) {
		Footsteps feet;
		StepInput in;
		in.feet = {0, 0, height};
		in.grounded = false;
		for (int i = 0; i < 20; ++i) { in.feet.z = height * (1.0 - i / 20.0); CHECK(feet.advance(Step, set, in).kind == Kind::None); }
		in.feet.z = 0.0;
		in.grounded = true;
		return feet.advance(Step, set, in);
	};
	CHECK(drop(set.land_drop_min * 0.5).kind != Kind::Land);
	CHECK(drop(live_data().player.jump_height).kind == Kind::Land);
	CHECK(drop(3.0).volume > drop(live_data().player.jump_height).volume);
	Footsteps feet;
	StepInput in;
	feet.advance(Step, set, in);
	in.sliding = true;
	CHECK(feet.advance(Step, set, in).kind == Kind::Slide && feet.advance(Step, set, in).kind == Kind::None);
	// 生き返りで離れた所へ移っても、倒れている間も鳴らない。
	in = {};
	in.feet = {30, 0, 0};
	CHECK(feet.advance(Step, set, in).kind == Kind::None);
	in.alive = false;
	for (int i = 0; i < 60; ++i) { in.feet.x += 0.1; CHECK(feet.advance(Step, set, in).kind == Kind::None); }
	// 手元の銃の揺れの歩数を渡すと、その瞬間だけ鳴る。
	Footsteps hands;
	int rang = 0;
	for (int i = 0; i < 120; ++i)
	{
		StepInput step;
		step.feet = {5.0 * i * Step, 0, 0};
		step.footfalls = i / 30;
		const bool sound = hands.advance(Step, set, step).kind == Kind::Step;
		CHECK(!sound || i % 30 == 0);
		rang += sound;
	}
	CHECK(rang == 3);
}
