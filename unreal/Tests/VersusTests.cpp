// 対戦のボット、道探し、上から見た形、床の銃。Godot 版の _test_bot_brain、_test_map_layout、_test_versus_match の一部に当たる。
#include "RiotCore/Ballistics.h"
#include "RiotCore/Bot.h"
#include "RiotCore/FloorItems.h"
#include "RiotCore/HitTest.h"
#include "Test.h"

#include <cmath>

using namespace riot;
using namespace test;

namespace
{
constexpr double Step = 1.0 / 60.0;

MapShape box(const Vec3& pos, const Vec3& size)
{
	MapShape shape;
	shape.pos = pos;
	shape.size = size;
	shape.axes[0] = {1, 0, 0};
	shape.axes[1] = {0, 1, 0};
	shape.axes[2] = {0, 0, 1};
	return shape;
}
// 前へ進むほど高くなる坂の板
MapShape ramp(const Vec3& pos, const Vec3& size, double degrees)
{
	MapShape shape = box(pos, size);
	const double c = std::cos(deg_to_rad(degrees)), s = std::sin(deg_to_rad(degrees));
	shape.axes[0] = {c, 0, s};
	shape.axes[2] = {-s, 0, c};
	return shape;
}
MapData live_map(const std::string& name)
{
	MapData map;
	std::string error;
	CHECK_MSG(load_map(read_file("Content/Data/maps/" + name + ".json"), map, error), error);
	return map;
}
int gun_index(const std::string& name)
{
	const auto& all = live_data().versus.weapons;
	return static_cast<int>(std::find(all.begin(), all.end(), name) - all.begin());
}
double length_of(const Vec3& from, const std::vector<Vec3>& path)
{
	double total = 0.0;
	Vec3 at = from;
	for (const Vec3& point : path)
	{
		total += (point - at).length();
		at = point;
	}
	return total;
}
} // namespace

TEST(Layout_FromAbove)
{
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {10, 10, 0.5}), box({3, 0, 1.5}, {1, 10, 3}), box({-2, 0, 0.2}, {1, 1, 0.4})};
	MapShape ghost = box({-4, -4, 1}, {1, 1, 2});
	ghost.solid = false;
	map.shapes.push_back(ghost);
	MapShape blocker = box({-4, 4, 1}, {1, 1, 2});
	blocker.kind = MapShape::Kind::Blocker;
	map.shapes.push_back(blocker);
	const MapLayout layout(map, 0.5, false);
	using Cell = MapLayout::Cell;
	const auto kind = [&](double x, double y, double feet) { return layout.kind(layout.cell_x(x), layout.cell_y(y), feet); };
	CHECK(layout.width == 20 && layout.depth == 20);
	CHECK(kind(0.2, 0.2, 0.0) == Cell::Floor && kind(3.0, 0.2, 0.0) == Cell::Wall && kind(-2.0, 0.2, 0.0) == Cell::Low);
	CHECK(kind(-4.0, -4.0, 0.0) == Cell::Floor); // 当たりのない物は描かない
	CHECK(kind(-4.0, 4.0, 0.0) == Cell::Floor);  // 見えない壁も描かない
	CHECK(kind(3.0, 0.2, 3.0) == Cell::Floor && kind(0.2, 0.2, 3.0) == Cell::Lower);
	CHECK(kind(99.0, 0.0, 0.0) == Cell::Empty);
}

TEST(Nav_Shapes)
{
	// 真ん中の壁は右の端だけが開いている。奥に、坂で上る高さ 2 m の台と、上れない高さ 2 m の台。
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {20, 20, 0.5}), box({0, -2, 1.5}, {0.5, 16, 3}), box({8, 0, 1}, {4, 20, 2}), box({-8, 8, 1}, {3, 3, 2})};
	map.shapes.push_back(ramp({4, 4, 0.8}, {5, 3, 0.4}, 30.0));
	map.spawns = {{{-5, 0, 0}, 0.0}};
	const NavGrid grid(map, 0.35);
	const Vec3 from{-5, 0, 0}, to{4, -5, 0};
	const std::vector<Vec3> path = grid.find_path(from, to);
	CHECK(!path.empty() && (path.back() - to).length() < 0.3);
	CHECK(length_of(from, path) > 15.0 && length_of(from, path) < 24.0); // 壁の端 (y = 6) を回る
	for (const Vec3& corner : path) { CHECK(std::abs(corner.x) > 0.6 || corner.y > 6.3); }
	CHECK(path.size() <= 6); // まっすぐな所の点は省く
	const std::vector<Vec3> up = grid.find_path(from, {8, -5, 2});
	CHECK(!up.empty() && near_vec(up.back(), {8, -5, 2}, 0.3));
	CHECK(grid.is_reachable({8, -5, 2}) && !grid.is_reachable({-8, 8, 2}));
	CHECK(grid.find_path(from, {-8, 8, 2}).empty());
}

TEST(Nav_ThinWalls)
{
	// ます目より薄い壁や手すりも、どこに立っていても突き抜けない。
	for (double at = 0.0; at < 0.25; at += 0.03)
	{
		MapData map;
		map.shapes = {box({0, 0, -0.25}, {12, 12, 0.5}), box({at, -1, 0.5}, {0.1, 10, 1.0})};
		map.spawns = {{{-3, 0, 0}, 0.0}};
		const NavGrid grid(map, 0.35);
		CHECK_MSG(length_of({-3, -4, 0}, grid.find_path({-3, -4, 0}, {3, -4, 0})) > 12.0, std::to_string(at));
	}
}

TEST(Nav_Maps)
{
	for (const std::string& name : live_data().versus.maps)
	{
		const MapData map = live_map(name);
		const NavGrid grid(map, live_data().player.max_step_height);
		for (size_t i = 0; i < map.spawns.size(); ++i)
		{
			const Vec3& spawn = map.spawns[i].pos;
			CHECK_MSG(grid.is_reachable(spawn), name + ": 復活地点 " + text(spawn) + " から歩いて出られない");
			CHECK_MSG(!grid.find_path(spawn, map.spawns[(i + 1) % map.spawns.size()].pos).empty(), name + ": 復活地点の間に道がない " + text(spawn));
		}
		// 階段室の上のように、よじ登って取る銃は1つまで。
		int climbed = 0;
		for (const MapGun& gun : map.guns) { climbed += !grid.is_reachable(gun.pos); }
		CHECK_MSG(climbed <= 1, name + ": 歩いて取りに行けない銃 " + std::to_string(climbed));
		// 重なって置くと、片方が見えず、まとめて拾える。
		for (size_t i = 0; i < map.guns.size(); ++i)
		{
			for (size_t j = i + 1; j < map.guns.size(); ++j)
			{
				const Vec3& a = map.guns[i].pos;
				const Vec3& b = map.guns[j].pos;
				const double apart = std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
				CHECK_MSG(apart >= 2.5, name + ": " + map.guns[i].gun + " と " + map.guns[j].gun + " が近すぎる " + text(a));
			}
		}
		for (int i = 0; i < 50; ++i) { CHECK_MSG(grid.is_reachable(grid.random_point(i / 50.0)), name); }
	}
}

TEST(Bot_Brain)
{
	const BotSettings& settings = live_data().bot;
	BotBrain brain(settings, 1);
	brain.advance(settings.reaction_time * 0.5, true);
	CHECK(brain.state == BotBrain::State::Fight && !brain.can_fire());
	brain.advance(settings.reaction_time, true);
	CHECK(brain.can_fire());
	brain.advance(0.1, false);
	CHECK(!brain.can_fire() && brain.state == BotBrain::State::Fight);
	brain.advance(settings.lose_time, false);
	CHECK(brain.state == BotBrain::State::Search);
	brain.finish_search();
	CHECK(brain.state == BotBrain::State::Roam);
	CHECK_NEAR(turn_toward(3.0, -3.0, 0.1), 3.1, 1e-9);
	double widest = 0.0;
	int flips = 0, before = brain.strafe;
	for (int i = 0; i < 60 * 60; ++i)
	{
		brain.advance(Step, true);
		widest = std::max(widest, std::abs(brain.yaw_error));
		flips += brain.strafe != before;
		before = brain.strafe;
	}
	CHECK(widest > deg_to_rad(settings.aim_error) * 0.8 && widest <= deg_to_rad(settings.aim_error));
	CHECK(flips > 60 / settings.strafe_time_max * 0.4 && flips < 60 / settings.strafe_time_min);
}

namespace
{
// 体の代わりの点。壁との当たりはなく、床の高さは道の点に合わせる。
struct Walker
{
	explicit Walker(const NavGrid& nav, uint64_t seed) : grid(nav), bot(live_data(), grid, seed), combat(live_data()) { senses.combat = &combat; }

	const NavGrid& grid;
	Bot bot;
	Combat combat;
	BotSenses senses;
	CombatEvents events;
	bool frozen = false;

	BotOrders step(double dt)
	{
		senses.eye = senses.feet + Vec3{0, 0, motion::StandEyeHeight};
		const BotOrders orders = bot.think(senses, dt);
		const double speed = orders.move.sprint ? live_data().player.sprint_speed : live_data().player.walk_speed;
		const Vec3 move = Vec3{static_cast<double>(orders.move.forward), static_cast<double>(orders.move.right), 0.0}.normalized().rotated_yaw(orders.yaw) * speed;
		senses.yaw = orders.yaw;
		senses.pitch = orders.pitch;
		senses.speed = frozen ? 0.0 : move.length();
		if (!frozen)
		{
			senses.feet = senses.feet + move * dt;
			senses.feet.z = grid.closest(senses.feet).z;
		}
		events = combat.advance(orders.combat, true, false, dt);
		return orders;
	}
};
} // namespace

TEST(Bot_Roams)
{
	// 歩き回って、マップのあちこちへ行く。壁にこすれず歩けるかは、体のある Riot.Match で確かめる。
	const MapData map = live_map("arena");
	const NavGrid grid(map, live_data().player.max_step_height);
	for (const double dt : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0})
	{
		Walker walker(grid, 7);
		walker.senses.feet = map.spawns.front().pos;
		walker.senses.yaw = map.spawns.front().yaw;
		double walked = 0.0, farthest = 0.0;
		for (double time = 0.0; time < 60.0; time += dt)
		{
			const Vec3 before = walker.senses.feet;
			walker.step(dt);
			walked += (walker.senses.feet - before).length();
			farthest = std::max(farthest, (walker.senses.feet - map.spawns.front().pos).length());
		}
		CHECK_MSG(walked > 60.0 * live_data().player.sprint_speed * 0.8, std::to_string(walked));
		CHECK_MSG(farthest > 12.0, std::to_string(farthest));
	}
}

TEST(Bot_LeavesCrate)
{
	// 歩いて降りる道のない木箱の上でも、立ち尽くさずに端から降りる。
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {30, 30, 0.5}), box({0, 0, 0.5}, {1, 1, 1})};
	map.spawns = {{{8, 0, 0}, 0.0}};
	const NavGrid grid(map, live_data().player.max_step_height);
	Walker walker(grid, 3);
	walker.senses.feet = {0, 0, 1};
	CHECK(!grid.is_reachable(walker.senses.feet));
	for (double time = 0.0; time < 2.0; time += Step) { walker.step(Step); }
	CHECK_MSG(walker.senses.feet.length() > 2.0, text(walker.senses.feet));
}

TEST(Bot_FetchesAmmo)
{
	// 弾が尽きたら、弾の箱に触れる所まで行く。手前で着いたことにして立ち尽くさない。
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {30, 30, 0.5})};
	const NavGrid grid(map, live_data().player.max_step_height);
	Walker walker(grid, 5);
	walker.combat.loadout.held().ammo = walker.combat.loadout.held().reserve = 0;
	FloorItem item;
	item.pos = {6, 3, 0};
	walker.senses.ammo = {item.pos};
	bool touched = false;
	for (double time = 0.0; time < 4.0 && !touched; time += Step)
	{
		walker.step(Step);
		touched = item.is_touched(walker.senses.feet);
	}
	CHECK_MSG(touched, text(walker.senses.feet));

	// 触れない所の箱 (台の上など) は、しばらくあきらめて歩き回る。
	walker.senses.ammo = {{6, 3, 1.5}};
	walker.senses.feet = {6, 3, 0};
	double farthest = 0.0;
	for (double time = 0.0; time < 6.0; time += Step)
	{
		walker.step(Step);
		farthest = std::max(farthest, (walker.senses.feet - Vec3{6, 3, 0}).length());
	}
	CHECK_MSG(farthest > 4.0, std::to_string(farthest));
}

TEST(Bot_Fights)
{
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {60, 60, 0.5})};
	const NavGrid grid(map, 0.35);
	const WeaponSettings& gun = live_data().weapons.at("handgun");
	int shots = 0, hits = 0;
	double first_shot = -1.0;
	for (uint64_t seed = 1; seed <= 20; ++seed)
	{
		Walker walker(grid, seed);
		Pose enemy;
		enemy.position = {20, 0, 0};
		walker.senses.enemies = {{3, enemy.position, enemy.position + Vec3{0, 0, 0.9}}};
		walker.senses.is_clear = [](size_t) { return true; };
		for (double time = 0.0; time < 6.0; time += Step)
		{
			const BotOrders orders = walker.step(Step);
			if (walker.events.fired)
			{
				if (seed == 1 && first_shot < 0.0) { first_shot = time; }
				++shots;
				const Vec3 aim{std::cos(orders.yaw) * std::cos(orders.pitch), std::sin(orders.yaw) * std::cos(orders.pitch), std::sin(orders.pitch)};
				hits += hit_body(walker.senses.eye, aim, gun.max_range, enemy, {}).has_value();
			}
		}
		const double distance = (walker.senses.feet - enemy.position).length();
		CHECK_MSG(distance < live_data().bot.fight_distance + live_data().bot.fight_band + 1.0 && distance > live_data().bot.fight_distance - live_data().bot.fight_band - 1.0, std::to_string(distance));
		CHECK(walker.bot.target == 3);
	}
	CHECK(first_shot >= live_data().bot.reaction_time - Step * 2);
	// 当て過ぎず、外し過ぎない。
	CHECK_MSG(shots > 100 && hits > shots * 0.3 && hits < shots * 0.95, std::to_string(shots) + " 発中 " + std::to_string(hits));
}

TEST(Bot_PushesOn)
{
	// 両側がふさがれて横に動けない撃ち合いでは、押し続けずに相手の方へ進む。
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {60, 60, 0.5})};
	const NavGrid grid(map, 0.35);
	Walker walker(grid, 2);
	walker.frozen = true;
	const Vec3 enemy{live_data().bot.fight_distance, 0, 0};
	walker.senses.enemies = {{3, enemy, enemy + Vec3{0, 0, 0.9}}};
	walker.senses.is_clear = [](size_t) { return true; };
	int ahead = 0;
	for (double time = 0.0; time < 3.0; time += Step) { ahead += walker.step(Step).move.forward > 0; }
	CHECK_MSG(ahead > 30, std::to_string(ahead));

	// 真上の階から撃たれたら、真下にいるだけで着いたことにして忘れない。
	const NavGrid two(live_map("chemical"), live_data().player.max_step_height);
	const Vec3 above = two.closest({-1.0, 5.0, 4.0});
	Walker below(two, 1);
	below.frozen = true;
	below.senses.feet = two.closest({above.x, above.y, 0.0});
	CHECK(above.z > 3.5 && below.senses.feet.z < 0.5 && !two.find_path(below.senses.feet, above).empty());
	below.bot.hurt(above);
	for (int i = 0; i < 10; ++i) { below.step(Step); }
	CHECK(below.bot.brain.state != BotBrain::State::Roam);
}

TEST(Bot_BacksOff)
{
	// 道にない物 (防壁や砲台) が行く手をふさいでも、押し続けずに下がって回り込む。
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {60, 60, 0.5})};
	const NavGrid grid(map, 0.35);
	for (uint64_t seed = 1; seed <= 20; ++seed)
	{
		Walker walker(grid, seed);
		// x が 0 より先へは進めない。
		double pressed_on = 0.0, longest = 0.0;
		walker.senses.feet = {-1, 0, 0};
		walker.bot.hurt({9, 0, 0});
		for (double time = 0.0; time < 8.0; time += Step)
		{
			const Vec3 before = walker.senses.feet;
			walker.step(Step);
			if (walker.senses.feet.x > 0.0 && std::abs(walker.senses.feet.y) < 1.2) { walker.senses.feet = before; }
			const double moved = (walker.senses.feet - before).length();
			walker.senses.speed = moved / Step;
			pressed_on = moved < 0.005 ? pressed_on + Step : 0.0;
			longest = std::max(longest, pressed_on);
		}
		CHECK_MSG(longest < 2.5, std::to_string(longest));
	}
}

TEST(Bot_Senses)
{
	MapData map;
	map.shapes = {box({0, 0, -0.25}, {80, 80, 0.5})};
	const NavGrid grid(map, 0.35);
	const auto meet = [&](const Vec3& enemy, bool clear) {
		Walker walker(grid, 3);
		walker.frozen = true;
		walker.senses.enemies = {{1, enemy, enemy + Vec3{0, 0, 0.9}}};
		walker.senses.is_clear = [clear](size_t) { return clear; };
		walker.step(Step);
		return walker.bot.target == 1;
	};
	CHECK(meet({10, 0, 0}, true) && !meet({10, 0, 0}, false));
	CHECK(!meet({-10, 0, 0}, true) && !meet({0, 10, 0}, true) && meet({10, 14, 0}, true)); // 正面 120 度
	CHECK(!meet({live_data().bot.sight_range + 1.0, 0, 0}, true));

	// 後ろから撃たれると、そちらへ向かう。
	Walker walker(grid, 3);
	walker.bot.hurt({-15, 0, 0});
	for (int i = 0; i < 60; ++i) { walker.step(Step); }
	CHECK(walker.senses.feet.x < -2.0);
	// 進めなければ跳ぶ。
	Walker stuck(grid, 3);
	stuck.frozen = true;
	bool jumped = false;
	for (int i = 0; i < 90; ++i) { jumped |= stuck.step(Step).move.jump_pressed; }
	CHECK(jumped);
	// 銃をしまわされていたら、持ち直す。
	Walker empty(grid, 3);
	empty.combat.loadout.select(Holstered);
	empty.step(Step);
	CHECK(!empty.combat.loadout.is_holstered());
	// 弾が少なければ、落ちている弾へ向かう。
	Walker hungry(grid, 3);
	hungry.combat.loadout.held().reserve = 0;
	hungry.combat.loadout.held().ammo = 2;
	hungry.senses.ammo = {{30, 30, 0}, {-12, 5, 0}};
	for (int i = 0; i < 60 * 4; ++i)
	{
		hungry.step(Step);
		if ((hungry.senses.feet - hungry.senses.ammo[1]).length() < 1.3) { break; }
	}
	CHECK_MSG((hungry.senses.feet - hungry.senses.ammo[1]).length() < 1.3, text(hungry.senses.feet));
}

TEST(Floor_Items)
{
	const GameData& data = live_data();
	const int smg = gun_index("smg"), rifle = gun_index("rifle"), handgun = gun_index("handgun");
	MapData map;
	map.guns = {{"smg", {0, 0, 0}}, {"rifle", {10, 0, 0}}};
	FloorItems floor(data);
	floor.reset(map);
	Combat combat(data);
	CHECK(floor.items.size() == 2);
	CHECK(floor.touch(combat, {1.5, 0, 0}) == FloorItems::Took::None);
	CHECK(floor.touch(combat, {0, 0, -3.0}) == FloorItems::Took::None); // 下の階
	CHECK(floor.touch(combat, {0.5, 0, 0}) == FloorItems::Took::Gun);
	CHECK(combat.loadout.find(smg) == 1 && combat.loadout.held_gun() == handgun && !floor.items[0].available);
	CHECK(floor.touch(combat, {0.5, 0, 0}) == FloorItems::Took::None);
	floor.advance(data.versus.gun_respawn_time - 0.1);
	CHECK(!floor.items[0].available);
	floor.advance(0.2);
	CHECK(floor.items[0].available);
	// 同じ銃なら弾だけ。
	const int before = combat.loadout.slots[1]->state.reserve;
	CHECK(floor.touch(combat, {0, 0, 0}) == FloorItems::Took::Ammo && combat.loadout.slots[1]->state.reserve == before + data.weapons.at("smg").pickup_ammo);

	// 2丁持っていれば、触れただけでは拾わず、入れ替えると手の銃を足元に置く。
	CHECK(floor.touch(combat, {10, 0, 0}) == FloorItems::Took::None && floor.items[1].can_swap(combat.loadout, {10, 0, 0}));
	combat.loadout.held().ammo = 2;
	combat.loadout.held().reserve = 9;
	CHECK(floor.swap(combat, {10.5, 0, 0}) && combat.loadout.held_gun() == rifle && combat.draw_share() > 0.9);
	CHECK(floor.items.size() == 3 && floor.items[2].dropped && floor.items[2].gun == handgun && floor.items[2].rounds == 11);
	CHECK(!floor.swap(combat, {50, 0, 0}));
	// 置いた銃は残りの弾を持ち、拾った人は弾倉から満たす。
	Combat other(data);
	other.equip(0, rifle, 0);
	CHECK(floor.touch(other, {10.5, 0, 0}) == FloorItems::Took::Gun);
	CHECK(other.loadout.slots[1]->state.ammo == 7 && other.loadout.slots[1]->state.reserve == 4 && floor.items.size() == 2);
	// 置いた銃は時間で消え、弾の箱は残る。
	floor.advance(data.versus.gun_respawn_time);
	CHECK(floor.swap(combat, {0, 0, 0}) == false); // サブマシンガンはもう持っている
	combat.loadout.select(1);
	combat.loadout.slots[0]->state.reserve = 0;
	FloorItems again(data);
	again.reset(map);
	Combat third(data);
	third.equip(1, gun_index("sniper"), 5);
	CHECK(again.swap(third, {0, 0, 0}) && again.items.size() == 3);
	again.drop_ammo({-20, 0, 0});
	again.advance(data.versus.dropped_gun_time + 0.1);
	CHECK(again.items.size() == 3 && again.items[2].gun == FloorItem::AmmoBox);
	third.loadout.held().reserve = 0;
	CHECK(again.touch(third, {-20, 0, 0}) == FloorItems::Took::Ammo && third.loadout.held().reserve == third.loadout.held().get_settings().pickup_ammo && again.items.size() == 2);
}
