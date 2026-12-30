// 仕様 (docs/GDD.md) から決まる性質と、今の数値 (Content/Data) の健全さを確かめる。
#include "RiotCore/Ballistics.h"
#include "RiotCore/HitTest.h"
#include "RiotCore/Motion.h"
#include "RiotCore/Versus.h"
#include "RiotCore/WeaponState.h"
#include "Test.h"
#include <algorithm>
#include <set>

using namespace riot;
using namespace test;

TEST(Data_Live)
{
	const GameData& data = live_data();
	CHECK(!data.versus.maps.empty());
	CHECK(data.versus.characters.size() == 10);
	CHECK(data.versus.bot_count < data.net.max_players);
	CHECK(data.player.crouch_height > data.player.crouch_eye_height);
	CHECK(data.player.slide_enter_speed > data.player.walk_speed && data.player.slide_enter_speed < data.player.sprint_speed);
	for (const auto& [name, gun] : data.weapons)
	{
		CHECK_MSG(gun.damage > 0 && gun.shots_per_second > 0.0 && gun.magazine_size > 0 && gun.pellets > 0, name);
		CHECK_MSG(gun.start_reserve <= gun.max_reserve, name + ": 予備の最初の数が上限を超える");
		CHECK_MSG(gun.ads_spread <= gun.hip_spread, name + ": のぞくと広がる");
		CHECK_MSG(gun.falloff_start <= gun.falloff_end, name + ": 威力の低下の範囲が逆");
	}
	for (const auto& [name, ability] : data.abilities)
	{
		CHECK_MSG(ability.charge_time > 0.0 && ability.charge_damage > 0.0, name);
		CHECK_MSG(ability.deploy == 0 || ability.wall_size.size() == 3, name + ": wall_size は3つ");
	}
}

TEST(Data_Maps)
{
	for (const std::string& name : live_data().versus.maps)
	{
		const Json map = read_json("Content/Data/maps/" + name + ".json");
		CHECK_MSG(map["spawns"].size() >= 8, name + ": 復活地点は8か所以上 (GDD 9章)");
		CHECK_MSG(map["shapes"].size() > 10 && map["guns"].size() > 0, name);
		for (const Json& gun : map["guns"].array)
		{
			const auto& throwables = live_data().throwing.throwables;
			CHECK_MSG(live_data().weapons.count(gun["gun"].string) == 1 || std::find(throwables.begin(), throwables.end(), gun["gun"].string) != throwables.end(), name + ": 床の物 " + gun["gun"].string);
		}
		for (const Json& shape : map["shapes"].array)
		{
			const Vec3 x = vec(shape["axes"].at(0)), y = vec(shape["axes"].at(1)), z = vec(shape["axes"].at(2));
			// Unreal は左手系なので、軸の組は X × Y = Z のまま (外積の式は同じ)。裏返った組を見つける。
			CHECK_MSG(near_vec(x.cross(y), z, 1e-3), name + ": 軸が裏返っている " + shape["name"].string);
		}
	}
}

TEST(Data_RejectsMistakes)
{
	std::map<std::string, std::string> files;
	for (const std::string& name : game_data_files()) { files[name] = read_file("Content/Data/" + name); }
	const auto errors_with = [&](const std::string& from, const std::string& to)
	{
		auto broken = files;
		std::string& content = broken["player.json"];
		const size_t at = content.find(from);
		CHECK(at != std::string::npos);
		content.replace(at, from.size(), to);
		std::vector<std::string> errors;
		load_game_data(broken, errors);
		return errors.size();
	};
	CHECK(errors_with("walk_speed", "walk_speed") == 0);
	CHECK(errors_with("\"walk_speed\"", "\"walk_sped\"") == 2); // 足りない項目と、知らない項目
	CHECK(errors_with("\"walk_speed\": ", "\"walk_speed\": \"x\", \"y\": ") == 2);
	CHECK(errors_with("{", "") >= 1);
	files.erase("net.json");
	std::vector<std::string> errors;
	load_game_data(files, errors);
	CHECK(errors.size() == 1);
}

TEST(Motion_Invariants)
{
	const PlayerSettings& s = live_data().player;
	// 空中で向きを変え続けても、速さは増えない (バニーホップで加速しない)。
	Vec3 v{s.sprint_speed, 0.0, 0.0};
	for (int i = 0; i < 600; ++i)
	{
		v = motion::air_velocity(v, motion::wish_direction(0.0, 1.0, i * 0.02), s, 1.0 / 60.0);
	}
	CHECK(v.length() <= s.sprint_speed + 1e-6);
	// 入力をやめてから 0.1 秒以内に止まる (GDD 4章)。
	Vec3 stop{s.sprint_speed, 0.0, 0.0};
	for (int i = 0; i < 6; ++i) { stop = motion::ground_velocity(stop, {}, 0.0, s, 1.0 / 60.0); }
	CHECK(stop.is_zero());
	// 重力を移動の前後に半分ずつ加えると、更新の速さが変わっても跳ぶ高さは同じ。
	for (const double rate : {30.0, 60.0, 144.0})
	{
		double z = 0.0, top = 0.0, up = motion::jump_velocity(s.jump_height, s.gravity);
		while (z >= 0.0)
		{
			up -= s.gravity / rate * 0.5;
			z += up / rate;
			up -= s.gravity / rate * 0.5;
			top = std::max(top, z);
		}
		CHECK_NEAR(top, s.jump_height, 0.01);
	}
}

TEST(Weapon_FireRateIndependentOfTick)
{
	const WeaponSettings& gun = live_data().weapons.at("smg");
	for (const double rate : {30.0, 60.0, 144.0})
	{
		WeaponState state(gun);
		int fired = 0;
		for (int i = 0; i < static_cast<int>(rate * 2.0); ++i) { fired += state.advance(1.0 / rate, true) == FireResult::Fired; }
		CHECK_NEAR(static_cast<double>(fired), gun.shots_per_second * 2.0, 1.0);
	}
}

TEST(Ballistics_Spread)
{
	const Vec3 aim = Vec3{1.0, 0.3, -0.2}.normalized();
	double widest = 0.0;
	std::set<double> different;
	for (int shot = 0; shot < 2000; ++shot)
	{
		const Vec3 d = ballistics::spread_direction(aim, 5.0, ballistics::seed_for(shot, 0));
		CHECK_NEAR(d.length(), 1.0, 1e-9);
		widest = std::max(widest, std::acos(std::min(d.dot(aim), 1.0)) * 180.0 / Pi);
		different.insert(d.x);
	}
	CHECK(widest <= 5.0 + 1e-6 && widest > 4.8);
	CHECK(different.size() > 1990);
	CHECK(near_vec(ballistics::spread_direction(aim, 5.0, 7), ballistics::spread_direction(aim, 5.0, 7), 0.0));
	CHECK(near_vec(ballistics::spread_direction(aim, 0.0, 7), aim, 0.0));
	// 真上を狙っても壊れない。
	CHECK_NEAR(ballistics::spread_direction({0.0, 0.0, 1.0}, 5.0, 3).length(), 1.0, 1e-9);
}

TEST(Ballistics_Bounce)
{
	// x = 10 の壁と x = 0 の壁の間で跳ね返る。
	const auto walls = [](const Vec3& from, const Vec3& to, bool) -> ballistics::RayHit
	{
		const Vec3 step = to - from;
		const double wall = step.x > 0.0 ? 10.0 : 0.0;
		const double t = (wall - from.x) / step.x;
		if (t < 0.0 || t > 1.0) { return {}; }
		ballistics::RayHit hit;
		hit.hit = true;
		hit.position = from + step * t;
		hit.normal = {step.x > 0.0 ? -1.0 : 1.0, 0.0, 0.0};
		return hit;
	};
	const auto path = ballistics::trace(walls, {5.0, 0.0, 1.0}, {1.0, 0.0, 0.0}, 80.0, 3);
	CHECK(path.size() == 4);
	CHECK_NEAR(path[0].distance, 5.0, 1e-9);
	CHECK_NEAR(path[3].distance, 35.0, 0.05);
	const auto short_path = ballistics::trace(walls, {5.0, 0.0, 1.0}, {1.0, 0.0, 0.0}, 8.0, 3);
	CHECK(short_path.size() == 2 && !short_path[1].hit.hit);
	CHECK_NEAR(short_path[1].distance, 8.0, 1e-9);
}

TEST(Hit_CharacterSize)
{
	// 大きい体は、標準の体を外れる弾にも当たる (Godot 版の遅れ補正は体の大きさを見ていなかった)。
	const HitShape big = hit_shape_of(live_data().characters.at("bruiser"));
	const Vec3 from{-5.0, big.body_radius - 0.02, 1.0};
	CHECK(hit_body(from, {1.0, 0.0, 0.0}, 50.0, Pose{}, big).has_value());
	CHECK(!hit_body(from, {1.0, 0.0, 0.0}, 50.0, Pose{}, HitShape{}).has_value());
	Pose dead;
	dead.alive = false;
	CHECK(!hit_body({-5.0, 0.0, 1.0}, {1.0, 0.0, 0.0}, 50.0, dead, big).has_value());
	CHECK(!hit_body({-5.0, 0.0, 1.0}, {1.0, 0.0, 0.0}, 3.0, Pose{}, big).has_value());
}

TEST(Hit_History)
{
	PoseHistory history;
	CHECK(!history.sample(0.0));
	Pose a, b;
	a.time = 1.0;
	a.yaw = 3.0;
	b.time = 2.0;
	b.position = {4.0, 0.0, 0.0};
	b.yaw = -3.0;
	history.add(a);
	history.add(b);
	history.add(a); // 古い記録は捨てる
	CHECK_NEAR(history.sample(1.5)->position.x, 2.0, 1e-9);
	CHECK_NEAR(std::abs(wrap_angle(history.sample(1.5)->yaw)), Pi, 1e-6); // 近い方へ回る
	CHECK_NEAR(history.sample(9.0)->position.x, 4.0, 1e-9);
	Pose reborn = b;
	reborn.time = 2.1;
	reborn.life = 1;
	reborn.position = {50.0, 0.0, 0.0};
	history.add(reborn);
	CHECK_NEAR(history.sample(2.05)->position.x, 50.0, 1e-9); // 違う命の間は補間しない
	CHECK_NEAR(rewind_time(0.0, 10.0, 0.2), 9.8, 1e-9);
	CHECK_NEAR(rewind_time(99.0, 10.0, 0.2), 10.0, 1e-9);
	CHECK_NEAR(rewind_time(std::nan(""), 10.0, 0.2), 10.0, 1e-9);
}

TEST(Versus_Rules)
{
	VersusSettings settings = live_data().versus;
	settings.score_limit = 2;
	settings.time_limit = 10.0;
	VersusRules rules(settings);
	for (int i = 0; i < 3; ++i) { CHECK(rules.add_player() == i); }
	rules.on_kill(1, 0);
	rules.on_kill(2, 2);
	rules.on_kill(-1, 2);
	CHECK(rules.score(1) == 1 && rules.score(2) == -2);
	CHECK((rules.ranking() == std::vector<int>{1, 0, 2}));
	CHECK(rules.rank_of(0) == 2);
	CHECK(!rules.advance(9.0));
	rules.on_kill(1, 0);
	CHECK(rules.finished);
	rules.on_kill(0, 1);
	CHECK(rules.score(0) == 0); // 終わった後は数えない
	VersusRules timed(settings);
	CHECK(timed.advance(10.0));
	CHECK(choose_spawn({{0, 0, 0}, {10, 0, 0}, {30, 0, 0}}, {{0, 0, 0}, {29, 0, 0}}) == 1);
	CHECK(choose_spawn({{0, 0, 0}}, {}) == -1);
}
