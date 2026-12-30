// 飛ぶ弾、爆風、煙、投げ物の持ち方と、それを使うボット。
#include "RiotCore/Bot.h"
#include "RiotCore/FloorItems.h"
#include "RiotCore/Projectile.h"
#include "Test.h"

using namespace riot;
using namespace test;

namespace
{
constexpr double Step = 1.0 / 60.0;
const ProjectileSettings& projectile(const std::string& name) { return live_data().projectiles.at(name); }
int kind_of(const std::string& name)
{
	const auto& all = live_data().throwing.throwables;
	return static_cast<int>(std::find(all.begin(), all.end(), name) - all.begin());
}
int gun_index(const std::string& name)
{
	const auto& all = live_data().versus.weapons;
	return static_cast<int>(std::find(all.begin(), all.end(), name) - all.begin());
}
// 高さ 0 の床と、x = wall の壁だけの世界。
FlightResolve room(double wall, double radius)
{
	return [wall, radius](const Vec3& from, const Vec3& to) {
		FlightHit best;
		double nearest = 2.0;
		const auto plane = [&](double a, double b, const Vec3& normal) {
			if (a < 0.0 || b >= 0.0) { return; }
			const double t = a / (a - b);
			if (t < nearest) { nearest = t; best = {true, from + (to - from) * t, normal}; }
		};
		plane(from.z - radius, to.z - radius, {0, 0, 1});
		plane(wall - radius - from.x, wall - radius - to.x, {-1, 0, 0});
		return best;
	};
}
struct Tape
{
	std::vector<double> data;
	size_t at = 0;
	bool loading = false;
	bool is_loading() const { return loading; }
	template <class T> void value(T& item)
	{
		if (loading) { item = static_cast<T>(data[at++]); } else { data.push_back(static_cast<double>(item)); }
	}
};
NavGrid plain()
{
	MapData map;
	MapShape floor;
	floor.pos = {0, 0, -0.25};
	floor.size = {80, 80, 0.5};
	floor.axes[0] = {1, 0, 0};
	floor.axes[1] = {0, 1, 0};
	floor.axes[2] = {0, 0, 1};
	map.shapes = {floor};
	return NavGrid(map, 0.35);
}
// 動かないボットと、前にいる相手。
struct Guard
{
	explicit Guard(const NavGrid& grid, double distance) : combat(live_data()), bot(live_data(), grid, 5)
	{
		senses.eye = {0, 0, 1.6};
		senses.combat = &combat;
		senses.enemies = {{1, {distance, 0, 0}, {distance, 0, 0.9}, {}}};
		senses.is_clear = [this](size_t) { return sees; };
	}
	CombatEvents step()
	{
		orders = bot.think(senses, Step);
		senses.yaw = orders.yaw;
		senses.pitch = orders.pitch;
		return combat.advance(orders.combat, true, false, Step);
	}
	Combat combat;
	Bot bot;
	BotSenses senses;
	BotOrders orders;
	bool sees = true;
};
} // namespace

TEST(Data_Projectiles)
{
	const GameData& data = live_data();
	const Json file = read_json("Content/Data/projectiles.json");
	for (const auto& [gun, name] : file["guns"].object) { CHECK_MSG(data.weapons.count(gun) == 1 && data.weapons.at(gun).projectile == name.string, gun); }
	CHECK(data.throwing.max_carry >= 1 && data.throwing.max_carry <= Combat::PouchLimit);
	for (const auto& [name, item] : data.projectiles)
	{
		CHECK_MSG(item.speed > 0.0 && item.fuse > 0.0 && item.radius > 0.0, name);
		CHECK_MSG(item.blast_full <= item.blast_radius && item.blast_edge >= 0.0 && item.blast_edge <= 1.0, name + ": 爆風の範囲");
		CHECK_MSG(item.cloud_time <= 0.0 || (item.cloud_radius > 0.0 && item.cloud_interval > 0.0), name + ": 残る煙や炎の大きさ");
		CHECK_MSG(item.bot_use >= 0 && item.bot_use <= static_cast<int>(ProjectileUse::Cover), name);
	}
	for (const std::string& name : data.throwing.throwables) { CHECK_MSG(!projectile(name).name_key.empty() && projectile(name).bot_use > 0, name); }
}

TEST(Flight_SameAtAnyFrameRate)
{
	for (const auto& [name, item] : live_data().projectiles)
	{
		std::vector<Vec3> ends;
		for (const double rate : {30.0, 60.0, 144.0})
		{
			Flight flight(item, {0, 0, 1.6}, Vec3{1, 0.2, 0.1}.normalized());
			for (int i = 0; i < static_cast<int>(rate * 6.0) && !flight.burst; ++i) { flight.advance(1.0 / rate, room(9.0, item.radius)); }
			CHECK_MSG(flight.burst, name + ": 破裂しない");
			ends.push_back(flight.position);
		}
		CHECK_MSG(near_vec(ends[0], ends[1], 1e-6) && near_vec(ends[0], ends[2], 1e-6), name + ": 更新の速さで道が変わる");
	}
}

TEST(Flight_BounceAndFuse)
{
	const ProjectileSettings& frag = projectile("frag");
	Flight flight(frag, {0, 0, 1.6}, {1, 0, 0});
	double time = 0.0, lowest = 9.0, farthest = 0.0;
	while (!flight.advance(Step, room(8.0, frag.radius)))
	{
		time += Step;
		lowest = std::min(lowest, flight.position.z);
		farthest = std::max(farthest, flight.position.x);
	}
	CHECK_NEAR(time, frag.fuse, Step * 2.0);
	CHECK(flight.bounces >= 2 && lowest > 0.0 && farthest < 8.0 && flight.position.x < 7.9);
	// 床に落ちた後は、いつか止まる。
	ProjectileSettings slow = frag;
	slow.fuse = 20.0;
	Flight rolling(slow, {0, 0, 1.6}, {1, 0, 0});
	for (int i = 0; i < 60 * 8; ++i) { rolling.advance(Step, room(100.0, slow.radius)); }
	CHECK(rolling.resting && rolling.position.z < slow.radius + 0.02);
	// ロケットはまっすぐ飛び、触れた所で破裂する。
	const ProjectileSettings& rocket = projectile("rocket");
	Flight straight(rocket, {0, 0, 1.6}, {1, 0, 0});
	for (time = 0.0; !straight.advance(Step, room(15.0, rocket.radius)); time += Step) {}
	CHECK_NEAR(straight.position.z, 1.6, 1e-9);
	CHECK_NEAR(straight.position.x, 15.0 - rocket.radius, 0.01);
	CHECK_NEAR(time, 15.0 / rocket.speed, Step * 2.0);
}

TEST(Blast_Damage)
{
	const ProjectileSettings& rocket = projectile("rocket");
	CHECK(blast_damage(rocket, 0.0, false) == rocket.damage && blast_damage(rocket, rocket.blast_radius + 0.01, false) == 0);
	CHECK_NEAR(static_cast<double>(blast_damage(rocket, 0.0, true)), rocket.damage * rocket.self_damage, 0.6);
	int last = rocket.damage;
	for (double at = 0.0; at <= rocket.blast_radius; at += 0.1)
	{
		const int now = blast_damage(rocket, at, false);
		CHECK(now <= last && now > 0);
		last = now;
	}
	CHECK(blast_damage(projectile("smoke"), 0.0, false) == 0);
	// 標準の体力は1発で倒れず、2発で倒れる。
	CHECK(rocket.damage < live_data().versus.player_health && rocket.damage * 2 >= live_data().versus.player_health);
	Pose pose;
	const HitShape shape;
	CHECK_NEAR(body_distance({0, 0, 0.9}, pose, shape), 0.0, 1e-9);
	CHECK_NEAR(body_distance({2, 0, 0.9}, pose, shape), 2.0 - shape.body_radius, 1e-9);
	CHECK_NEAR(body_distance({0, 0, -1.0}, pose, shape), 1.0, 1e-6);
	// 足元の爆風は、体を上へ飛ばす。
	const Vec3 push = blast_push(rocket, {0.1, 0, 0.05}, {0, 0, 0.9}, 0.0);
	CHECK(push.z > rocket.blast_push * 0.9 && push.length() <= rocket.blast_push + 1e-9);
	// 頭の高さで直撃しても、床へ押し付けず、後ろへ飛ばす。
	const Vec3 back = blast_push(rocket, {-0.4, 0, 1.6}, {0, 0, 0.9}, 0.0);
	CHECK(back.x > rocket.blast_push * 0.9 && back.z > 0.0);
	CHECK(stands_in({0, 0, 0}, 2.6, {1, 1, 0}) && !stands_in({0, 0, 0}, 2.6, {3, 0, 0}) && !stands_in({0, 0, 0}, 2.6, {0, 0, 3}));
}

// オーメン: 見える速さの玉。触れれば誰でも倒れ、本人は傷つかない。
TEST(Omen_Orb)
{
	const GameData& data = live_data();
	const ProjectileSettings& orb = projectile("omen");
	const ProjectileSettings& rocket = projectile("rocket");
	CHECK(orb.speed > data.player.sprint_speed && orb.speed < rocket.speed * 0.5 && orb.gravity == 0.0);
	for (const auto& [name, who] : data.characters) { CHECK_MSG(blast_damage(orb, orb.radius + 0.01, false) * 0.25 > who.max_health, name); }
	CHECK(blast_damage(orb, 0.0, true) == 0);
	CHECK(orb.blast_radius > orb.radius && orb.blast_radius < orb.radius + 0.3); // 触れた人だけで、爆風で巻き込まない

	// 出たばかりは小さく、すぐ決めた大きさになる。小さい弾は初めから変わらない。
	CHECK(grown_radius(orb, 0.0) < 0.1 && grown_radius(orb, 1.0) == orb.radius && grown_radius(rocket, 0.0) == rocket.radius);

	// 玉の太さの分だけ、体の横を通っても当たる。
	const HitShape shape;
	Pose pose;
	pose.position = {5, 0, 0};
	const auto pass = [&](double side) { return touch_body({4.0, side, 1.0}, {6.0, side, 1.0}, orb.radius, pose, shape); };
	const std::optional<double> middle = pass(0.0);
	CHECK(middle && std::abs(*middle - (1.0 - shape.body_radius - orb.radius)) < 1e-6);
	CHECK(pass(shape.body_radius + orb.radius - 0.02) && !pass(shape.body_radius + orb.radius + 0.02));
	// 触れた所では、いつも爆風の中にいる。頭の横でも同じ。
	for (const double height : {0.3, 1.0, 1.6, 1.8})
	{
		const std::optional<double> at = touch_body({3.0, 0.0, height}, {7.0, 0.0, height}, orb.radius, pose, shape);
		CHECK(at && body_distance({3.0 + *at, 0.0, height}, pose, shape) < orb.blast_radius);
	}
	// 横から玉に入った人にも、すぐ当たる。
	const std::optional<double> inside = touch_body({4.6, 0.1, 1.0}, {4.7, 0.1, 1.0}, orb.radius, pose, shape);
	CHECK(inside && *inside == 0.0);
	pose.alive = false;
	CHECK(!pass(0.0));
}

TEST(Smoke_Sight)
{
	const Vec3 center{5, 0, 1};
	CHECK(is_smoked({0, 0, 1.6}, {10, 0, 1.0}, center, 3.5, 2.0));
	CHECK(!is_smoked({0, 6, 1.6}, {10, 6, 1.0}, center, 3.5, 2.0));
	CHECK(!is_smoked({0, 0, 1.6}, {1.2, 0, 1.0}, center, 3.5, 2.0));
	CHECK(is_smoked({5, 0, 1.6}, {15, 0, 1.0}, center, 3.5, 2.0)); // 煙の中からも見えない
	CHECK(!is_smoked({5, 0, 1.6}, {6.5, 0, 1.0}, center, 3.5, 2.0)); // すぐ近くは見える
}

TEST(Throw_Pitch)
{
	for (const char* name : {"frag", "fire", "emp"})
	{
		const ProjectileSettings& item = projectile(name);
		for (const double distance : {7.0, 11.0, 14.0})
		{
			const std::optional<double> pitch = throw_pitch(item, {0, 0, 1.6}, {distance, 0, item.radius});
			CHECK_MSG(pitch.has_value(), std::string(name) + " " + std::to_string(distance));
			if (!pitch) { continue; }
			ProjectileSettings landing = item;
			landing.burst_on_hit = true;
			Flight flight(landing, {0, 0, 1.6}, {std::cos(*pitch), 0, std::sin(*pitch)});
			while (!flight.advance(Step, room(100.0, item.radius))) {}
			CHECK_NEAR(flight.position.x, distance, 0.4);
		}
	}
	CHECK(!throw_pitch(projectile("frag"), {0, 0, 1.6}, {80, 0, 0}));
}

TEST(Pouch_Throw)
{
	const GameData& data = live_data();
	Combat combat(data);
	CHECK(combat.pouch_count() == 1 && combat.next_throwable() == &projectile(data.throwing.start));
	CHECK(combat.take_throwable(kind_of("smoke")) && !combat.take_throwable(kind_of("emp")) && !combat.take_throwable(99));
	CombatInput input;
	input.throw_presses = 1;
	CHECK(combat.advance(input, true, false, Step).thrown == kind_of("smoke")); // 後で拾った物から
	CHECK(combat.draw_share() > 0.9 && combat.throw_count() == 1);
	input.throw_presses = 2;
	input.fire_presses = 1;
	CombatEvents events = combat.advance(input, true, false, Step);
	CHECK(events.thrown == -1 && !events.fired); // 投げ終わるまで、次は投げられず、撃てない
	for (double time = 0.0; time < data.throwing.throw_time + 0.1; time += Step) { CHECK(!combat.advance(input, true, false, Step).fired); }
	input.throw_presses = 3;
	CHECK(combat.advance(input, true, false, Step).thrown == kind_of("frag") && combat.pouch_count() == 0);
	for (double time = 0.0; time < data.throwing.throw_time + 0.1; time += Step) { combat.advance(input, true, false, Step); }
	input.throw_presses = 0;
	CHECK(combat.advance(input, true, false, Step).thrown == -1 && combat.throw_count() == 2);
	// 投げるとリロードはやめる。倒れている間に押した分は、生き返ってから効かない。
	combat.reset();
	combat.loadout.held().ammo = 1;
	input.reload_presses = 1;
	combat.advance(input, true, false, Step);
	CHECK(combat.loadout.held().is_reloading());
	input.throw_presses = 1;
	CHECK(combat.advance(input, true, false, Step).thrown >= 0 && !combat.loadout.held().is_reloading());
	combat.reset();
	input.throw_presses = 2;
	combat.ignore(input, Step);
	CHECK(combat.advance(input, true, false, Step).thrown == -1 && combat.pouch_count() == 1);
	// 突進中は投げられない。
	input.throw_presses = 3;
	CHECK(combat.advance(input, true, false, Step, false).thrown == -1);

	// 送って戻しても同じ。持ち物が違えば、短い値も違う。
	combat.take_throwable(kind_of("emp"));
	combat.abilities.silence(3.0);
	Tape tape;
	combat.serialize(tape);
	tape.loading = true;
	Combat copy(data);
	CHECK(copy.digest() != combat.digest());
	copy.serialize(tape);
	CHECK(tape.at == tape.data.size() && copy.digest() == combat.digest() && copy.next_throwable() == combat.next_throwable());
	CHECK(copy.abilities.is_silenced());
}

TEST(Silence_StopsAbilities)
{
	Combat combat(live_data());
	combat.abilities.ult_charge = 1.0;
	combat.abilities.silence(2.0);
	CombatInput input;
	input.skill_presses = input.ult_presses = 1;
	const CombatEvents events = combat.advance(input, true, false, Step);
	CHECK(!events.used[0] && !events.used[1] && combat.abilities.ult_charge == 1.0);
	for (double time = 0.0; time < 2.1; time += Step) { combat.advance(input, true, false, Step); }
	input.skill_presses = input.ult_presses = 2;
	const CombatEvents after = combat.advance(input, true, false, Step);
	CHECK(after.used[0] && after.used[1]);
	combat.abilities.silence(5.0);
	combat.reset();
	CHECK(!combat.abilities.is_silenced());
}

TEST(Floor_Throwables)
{
	MapData map;
	map.guns = {{"emp", {0, 0, 0}}, {"fire", {10, 0, 0}}, {"rocket", {20, 0, 0}}};
	FloorItems floor(live_data());
	floor.reset(map);
	CHECK(floor.items.size() == 3 && floor.items[0].is_throwable() && !floor.items[0].is_gun() && floor.items[2].is_gun());
	Combat combat(live_data());
	CHECK(floor.touch(combat, {0, 0, 0}) == FloorItems::Took::Throwable && combat.pouch_count() == 2 && !floor.items[0].available);
	CHECK(combat.next_throwable() == &projectile("emp"));
	CHECK(floor.touch(combat, {10, 0, 0}) == FloorItems::Took::None && floor.items[1].available); // もう持てない
	CHECK(floor.touch(combat, {20, 0, 0}) == FloorItems::Took::Gun && combat.loadout.find(gun_index("rocket")) == 1);
	CHECK(!floor.items[1].can_swap(combat.loadout, {10, 0, 0}) && !floor.swap(combat, {10, 0, 0}));
	floor.advance(live_data().versus.gun_respawn_time + 0.1);
	CHECK(floor.items[0].available);
}

TEST(Bot_Rocket)
{
	const NavGrid grid = plain();
	const double blast = projectile("rocket").blast_radius;
	// 離れた相手には撃ち、足元を狙う。
	Guard far(grid, 12.0);
	far.combat.equip(1, gun_index("rocket"), 3);
	int fired = 0;
	for (double time = 0.0; time < 4.0; time += Step)
	{
		if (far.step().fired)
		{
			++fired;
			CHECK(far.combat.loadout.hand == 1 && far.orders.pitch < 0.0);
		}
	}
	CHECK(fired >= 1);
	// 爆風のほとんどない玉は、足元ではなく体の真ん中を狙う。
	Guard orb(grid, 9.0);
	orb.combat.equip(1, gun_index("omen"), 2);
	fired = 0;
	for (double time = 0.0; time < 4.0; time += Step) { fired += orb.step().fired && orb.combat.loadout.hand == 1; }
	CHECK(fired >= 2 && orb.orders.pitch > std::atan2(0.5 - 1.6, 9.0));
	// 近ければ撃たず、もう1つの銃に替える。
	Guard close(grid, blast);
	close.combat.equip(1, gun_index("rocket"), 3);
	for (double time = 0.0; time < 2.0; time += Step)
	{
		const bool shot = close.step().fired;
		CHECK(!shot || close.combat.loadout.hand == 0);
	}
	CHECK(close.combat.loadout.hand == 0);
	// 撃ち尽くしても替える。
	Guard dry(grid, 12.0);
	dry.combat.equip(1, gun_index("rocket"), 0, 0);
	for (int i = 0; i < 10; ++i) { dry.step(); }
	CHECK(dry.combat.loadout.hand == 0);
}

TEST(Bot_SpecialTriggers)
{
	const NavGrid grid = plain();
	const auto shots = [&](const char* name, double distance) {
		Guard guard(grid, distance);
		guard.combat.equip(1, gun_index(name), 6);
		int fired = 0;
		for (double time = 0.0; time < 6.0; time += Step) { fired += guard.step().fired && guard.combat.loadout.hand == 1; }
		return std::make_pair(fired, guard.orders.pitch);
	};
	CHECK(shots("burst", 9.0).first >= 6);
	CHECK(shots("railgun", 9.0).first >= 2);
	// 弧を描く弾は、同じ距離のまっすぐな弾より上を狙う。
	const auto lob = shots("launcher", 14.0), flat = shots("rocket", 14.0);
	CHECK(lob.first >= 2 && lob.second > flat.second + 0.05);
}

TEST(Bot_Throws)
{
	const NavGrid grid = plain();
	const auto thrown = [&](const char* kind, bool hides, double health, double distance) {
		Guard guard(grid, distance);
		guard.combat.advance(CombatInput{}, true, false, Step);
		CombatInput empty;
		empty.throw_presses = 1;
		guard.combat.advance(empty, true, false, Step); // 最初の1個を捨てる
		for (double time = 0.0; time < 1.0; time += Step) { guard.combat.advance(CombatInput{empty}, true, false, Step); }
		guard.combat.ignore(CombatInput{}, Step);
		guard.combat.take_throwable(kind_of(kind));
		guard.senses.health_share = health;
		int count = 0;
		for (double time = 0.0; time < 3.0; time += Step)
		{
			guard.sees = !hides || time < 0.6;
			count += guard.step().thrown >= 0;
		}
		return count;
	};
	CHECK(thrown("frag", true, 1.0, 12.0) == 1 && thrown("frag", false, 1.0, 12.0) == 0);
	CHECK(thrown("frag", true, 1.0, 3.0) == 0); // 近すぎる
	CHECK(thrown("fire", true, 1.0, 12.0) == 1);
	CHECK(thrown("emp", false, 1.0, 12.0) == 1);
	CHECK(thrown("smoke", false, 0.3, 12.0) == 1 && thrown("smoke", false, 1.0, 12.0) == 0);

	// 転がってきた投げ物から離れる。
	Guard guard(grid, 60.0);
	guard.senses.dangers = {{{1.0, 0, 0}, 5.0}};
	guard.step();
	const double way = guard.senses.yaw + std::atan2(guard.orders.move.right, guard.orders.move.forward);
	CHECK(std::cos(way) < -0.7 && guard.orders.move.sprint);
}
