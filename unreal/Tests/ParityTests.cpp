// Godot 版の GDScript が出した値 (Tests/golden) と、C++ の移植の結果を比べる。
// Godot の Vector3 は単精度なので、位置と速度は小さな差を許す。
#include "RiotCore/Ballistics.h"
#include "RiotCore/HitTest.h"
#include "RiotCore/Motion.h"
#include "RiotCore/Versus.h"
#include "RiotCore/WeaponState.h"
#include "Test.h"

using namespace riot;
using namespace test;

namespace
{
constexpr double VectorTolerance = 1e-4;

void check_vec(const char* label, size_t row, const Vec3& actual, const Json& expected)
{
	CHECK_MSG(near_vec(actual, vec(expected), VectorTolerance),
		std::string(label) + " [" + std::to_string(row) + "] " + text(actual) + " / 正解 " + text(vec(expected)));
}
} // namespace

TEST(Parity_Motion)
{
	const PlayerSettings& s = golden_data().player;
	const Json rows = read_json("Tests/golden/motion.json");
	CHECK(rows.size() == 400);
	for (size_t i = 0; i < rows.size(); ++i)
	{
		const Json& r = rows[i];
		const Vec3 v = vec(r["v"]);
		const double dt = r["dt"].number;
		const Vec3 wish = motion::wish_direction(r["forward"].number, r["right"].number, r["yaw"].number);
		check_vec("wish", i, wish, r["wish"]);
		check_vec("ground", i, motion::ground_velocity(v, wish, r["speed"].number, s, dt), r["ground"]);
		check_vec("air", i, motion::air_velocity(v, wish, s, dt), r["air"]);
		check_vec("tap", i, motion::tap_strafe_velocity(v, vec(r["tap_dir"]), s), r["tap"]);
		check_vec("wall_jump", i, motion::wall_jump_velocity(v, vec(r["wall"]), s.wall_jump_push_speed), r["wall_jump"]);
		check_vec("slide", i, motion::slide_velocity(v, wish, s, dt), r["slide"]);
	}
}

TEST(Parity_Weapons)
{
	const Json all = read_json("Tests/golden/weapons.json");
	CHECK(all.object.size() == golden_data().weapons.size());
	for (const auto& [name, golden] : all.object)
	{
		const WeaponSettings& gun = golden_data().weapons.at(name);
		WeaponState state(gun);
		int fired = 0;
		for (size_t tick = 0; tick < golden["ops"].size(); ++tick)
		{
			const int op = static_cast<int>(golden["ops"][tick].number);
			if (op & 2) { state.request_fire(); }
			if (op & 4) { state.start_reload(); }
			if (op & 8) { state.add_reserve(gun.pickup_ammo); }
			if (op & 16) { state.cancel_reload(); state.delay(gun.draw_time); }
			const FireResult result = state.advance(golden["dt"].number, (op & 1) && gun.automatic);
			fired += result == FireResult::Fired;
			const Json& row = golden["rows"][tick];
			const bool same = static_cast<int>(result) == static_cast<int>(row.at(0).number) && state.ammo == static_cast<int>(row.at(1).number)
				&& state.reserve == static_cast<int>(row.at(2).number) && std::abs(state.reload_left - row.at(3).number) < 1e-9
				&& std::abs(state.heat - row.at(4).number) < 1e-9 && std::abs(state.spin - row.at(5).number) < 1e-9;
			CHECK_MSG(same, name + " " + std::to_string(tick) + " 回目の更新");
		}
		CHECK_MSG(fired > 5, name + ": ほとんど撃っていない (照合になっていない)");
		for (const Json& pair : golden["falloff"].array)
		{
			CHECK_NEAR(ballistics::falloff(gun, pair.at(0).number), pair.at(1).number, 1e-9);
		}
	}
}

TEST(Parity_Regen)
{
	for (const Json& golden : read_json("Tests/golden/regen.json").array)
	{
		const CharacterSettings& character = golden_data().characters.at(golden["character"].string);
		HealthRegen regen(golden_data().versus, character);
		int health = 1;
		for (size_t tick = 0; tick < golden["rows"].size(); ++tick)
		{
			health += regen.advance(golden["dt"].number, health, character.max_health);
			if (tick == static_cast<size_t>(golden["hurt_tick"].number))
			{
				health = std::max(health - static_cast<int>(golden["hurt"].number), 1);
				regen.reset();
			}
			CHECK_MSG(health == static_cast<int>(golden["rows"][tick].number), golden["character"].string + " " + std::to_string(tick));
		}
	}
}

TEST(Parity_Abilities)
{
	for (const Json& golden : read_json("Tests/golden/abilities.json").array)
	{
		const CharacterSettings& character = golden_data().characters.at(golden["character"].string);
		AbilityState state(golden_data().abilities.at(character.skill), golden_data().abilities.at(character.ult));
		size_t next = 0;
		for (size_t tick = 0; tick < golden["ops"].size(); ++tick)
		{
			const int op = static_cast<int>(golden["ops"][tick].number);
			if (op & 1) { state.use(AbilitySlot::Skill); }
			if (op & 2) { state.use(AbilitySlot::Ult); }
			if (op & 4) { state.add_damage(27.0); }
			if (op & 8) { state.end_effects(); }
			state.advance(golden["dt"].number, (op & 16) != 0);
			const Json& row = golden["rows"][next];
			if (static_cast<size_t>(row.at(0).number) != tick || next >= golden["rows"].size()) { continue; }
			++next;
			const double actual[] = {state.skill_left, state.ult_charge, static_cast<double>(state.skill_uses), static_cast<double>(state.ult_uses),
				state.speed_multiplier(), state.damage_taken_multiplier(), state.heal_per_second(), state.reveal_radius()};
			for (size_t i = 0; i < 8; ++i)
			{
				CHECK_MSG(std::abs(actual[i] - row.at(i + 1).number) < 1e-9, golden["character"].string + " " + std::to_string(tick) + " 項目 " + std::to_string(i));
			}
		}
		CHECK(next == golden["rows"].size());
		CHECK(state.ult_uses > 0);
	}
}

TEST(Parity_Hits)
{
	int heads = 0, bodies = 0, misses = 0;
	const Json rows = read_json("Tests/golden/hits.json");
	for (size_t i = 0; i < rows.size(); ++i)
	{
		const Json& r = rows[i];
		Pose pose;
		pose.height = r["height"].number;
		// 元の計算は標準の体の大きさだけを扱う。
		const auto hit = hit_body(vec(r["from"]), vec(r["dir"]), 100.0, pose, HitShape{});
		const bool expected = r["hit"].size() == 2;
		CHECK_MSG(hit.has_value() == expected, "当たり外れが違う [" + std::to_string(i) + "]");
		if (!hit || !expected) { ++misses; continue; }
		// かすめた弾では、単精度の誤差が距離に大きく出る。
		CHECK_NEAR(hit->distance, r["hit"].at(0).number, 2e-3);
		CHECK(hit->weak == r["hit"].at(1).boolean);
		++(hit->weak ? heads : bodies);
	}
	CHECK(heads > 20 && bodies > 20 && misses > 20);
}
