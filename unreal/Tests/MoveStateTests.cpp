#include "Test.h"
#include "RiotCore/MapData.h"
#include "RiotCore/MoveState.h"

using namespace riot;
using namespace riot::motion;

namespace
{
// 前 (+X) の distance に、高さ top の壁がある世界。
struct FakeWorld : MoveProbe
{
	bool has_wall = false;
	double top = 10.0;
	Vec3 position;
	bool find_wall(const Vec3& direction, double, Vec3& normal, double& distance) const override
	{
		normal = {-1.0, 0.0, 0.0};
		distance = 0.1;
		return has_wall && direction.x > 0.1;
	}
	bool find_ledge(double reach, const Vec3&, double& height) const override
	{
		height = top - position.z;
		return height <= reach;
	}
	Vec3 feet() const override { return position; }
};
} // namespace

TEST(Move_JumpBuffer)
{
	const PlayerSettings& s = test::live_data().player;
	FakeWorld world;
	const double dt = 1.0 / 60.0;
	for (const double wait : {s.jump_buffer_time * 0.7, s.jump_buffer_time * 1.5})
	{
		MoveState state;
		MoveInput input;
		input.jump_pressed = true;
		begin_move(state, input, {9.0, 0.0, -1.0}, false, world, s, dt);
		input.jump_pressed = false;
		for (double t = dt; t < wait; t += dt)
		{
			begin_move(state, input, {9.0, 0.0, -1.0}, false, world, s, dt);
		}
		const MoveStep step = begin_move(state, input, {9.0, 0.0, 0.0}, true, world, s, dt);
		CHECK(step.jumped == (wait < s.jump_buffer_time));
		CHECK_NEAR(step.velocity.x, 9.0, 1e-9);
	}
}

TEST(Move_LandingGrace)
{
	const PlayerSettings& s = test::live_data().player;
	FakeWorld world;
	MoveInput input;
	input.forward = 1;
	input.sprint = true;
	const double dt = 1.0 / 60.0;
	MoveState state;
	Vec3 velocity{14.0, 0.0, 0.0};
	double elapsed = 0.0;
	while (elapsed < 0.5)
	{
		begin_move(state, input, velocity, true, world, s, dt);
		elapsed += dt;
		const Vec3 next = planar_velocity(state, input, velocity, true, s, dt);
		CHECK((next.x < velocity.x) == (elapsed > s.landing_grace_time + 1e-9));
		velocity = next;
	}
	CHECK(velocity.x > s.sprint_speed && velocity.x < 11.0);
}

TEST(Move_TapStrafeCount)
{
	const PlayerSettings& s = test::live_data().player;
	FakeWorld world;
	MoveState state;
	MoveInput input;
	begin_move(state, input, {}, true, world, s, 0.01);
	int turned = 0;
	for (int i = 0; i < 8; ++i)
	{
		input.right = i % 2 == 0 ? 1 : -1;
		const MoveStep step = begin_move(state, input, {8.0, 0.0, 0.0}, false, world, s, 0.01);
		turned += std::abs(step.velocity.y) > 1.0;
		// 押し続けても、もう一度は曲がらない。
		CHECK_NEAR(begin_move(state, input, {8.0, 0.0, 0.0}, false, world, s, 0.01).velocity.y, 0.0, 1e-9);
	}
	CHECK(turned == s.tap_strafe_count);
}

TEST(Move_WallKickOncePerWall)
{
	const PlayerSettings& s = test::live_data().player;
	FakeWorld world;
	world.has_wall = true;
	MoveState state;
	MoveInput input;
	input.jump_pressed = true;
	const MoveStep first = begin_move(state, input, {3.0, 2.0, -1.0}, false, world, s, 0.01);
	CHECK_NEAR(first.velocity.x, -s.wall_jump_push_speed, 1e-9);
	CHECK_NEAR(first.velocity.y, 2.0, 1e-9);
	CHECK(first.velocity.z > 3.0);
	CHECK_NEAR(begin_move(state, input, {3.0, 0.0, -1.0}, false, world, s, 0.01).velocity.z, -1.0, 1e-9);
	// 着地すると、また蹴れる。
	input.jump_pressed = false;
	state.jump_buffer_left = 0.0;
	begin_move(state, input, {}, true, world, s, 0.01);
	input.jump_pressed = true;
	CHECK(begin_move(state, input, {3.0, 0.0, -1.0}, false, world, s, 0.01).velocity.z > 3.0);
}

TEST(Move_ClimbAndMantle)
{
	const PlayerSettings& s = test::live_data().player;
	for (const double dt : {1.0 / 30.0, 1.0 / 144.0})
	{
		FakeWorld world;
		world.has_wall = true;
		MoveState state;
		MoveInput input;
		input.forward = 1;
		input.jump_held = true;
		// 歩きの勢いでは登れない。
		begin_move(state, input, {s.wall_climb_min_speed - 0.1, 0.0, 1.0}, false, world, s, dt);
		CHECK(!state.climbing);
		Vec3 velocity{s.sprint_speed, 0.0, 1.0};
		double climbed = 0.0;
		for (int i = 0; i < 400; ++i)
		{
			velocity = begin_move(state, input, velocity, false, world, s, dt).velocity;
			climbed += state.climbing ? velocity.z * dt : 0.0;
			if (!state.climbing) { break; }
			const Vec3 planar = planar_velocity(state, input, velocity, false, s, dt);
			CHECK_NEAR(planar.x, 1.0, 1e-9);
			velocity = {planar.x, planar.y, velocity.z};
		}
		CHECK_NEAR(climbed, s.wall_climb_height, s.wall_climb_speed * dt + 1e-6);
		CHECK(velocity.z <= 0.0);
		// 手の届く高さに縁があれば、よじ登る。低い段は歩いて上るので、よじ登らない。
		for (const double top : {s.max_step_height - 0.05, s.mantle_reach - 0.05})
		{
			world.top = top;
			const MoveStep step = begin_move(state, input, {}, false, world, s, dt);
			CHECK(step.mantling == (top > s.max_step_height));
		}
		Vec3 feet;
		double time = 0.0;
		while (state.mantle_left > 0.0) { feet = mantle_position(state, s, dt); time += dt; }
		CHECK_NEAR(time, s.mantle_time, dt + 1e-9);
		CHECK_NEAR(feet.x, WallProbe + MantleDepth, 1e-9);
		CHECK_NEAR(feet.z, world.top + 0.01, 1e-9);
	}
}

TEST(Move_AimSlowsAndStopsSlide)
{
	const PlayerSettings& s = test::live_data().player;
	MoveState state;
	MoveInput input;
	input.forward = 1;
	input.sprint = true;
	input.aim_speed = s.aim_speed;
	Vec3 velocity;
	for (int i = 0; i < 60; ++i) { velocity = planar_velocity(state, input, velocity, true, s, 1.0 / 60.0); }
	CHECK_NEAR(velocity.length(), s.aim_speed, 1e-6);
}

TEST(Move_CrouchKeepsLowUnderCeiling)
{
	const PlayerSettings& s = test::live_data().player;
	MoveState state;
	MoveInput input;
	input.crouch = true;
	for (int i = 0; i < 20; ++i) { update_crouch(state, input, false, s, 0.01); }
	CHECK_NEAR(state.height, s.crouch_height, 1e-9);
	CHECK_NEAR(eye_height(state.height, s), s.crouch_eye_height, 1e-9);
	input.crouch = false;
	update_crouch(state, input, true, s, 0.01);
	CHECK(state.crouching);
	for (int i = 0; i < 20; ++i) { update_crouch(state, input, false, s, 0.01); }
	CHECK_NEAR(eye_height(state.height, s), StandEyeHeight, 1e-9);
}

TEST(Map_Load)
{
	for (const std::string& name : test::live_data().versus.maps)
	{
		MapData map;
		std::string error;
		CHECK_MSG(load_map(test::read_file("Content/Data/maps/" + name + ".json"), map, error), name + ": " + error);
		CHECK(map.shapes.size() > 20 && map.spawns.size() >= 8 && !map.guns.empty());
	}
	MapData map;
	std::string error;
	CHECK(!load_map("{\"shapes\": []}", map, error));
}
