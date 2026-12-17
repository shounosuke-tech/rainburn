// キャラクターの技: 使う、持ち替え、突進、回復、通信、ボットの使い分け。Godot 版の _test_ability_state と _test_abilities の、世界が要らない部分に当たる。
#include "RiotCore/Bot.h"
#include "RiotCore/Combat.h"
#include "RiotCore/HitTest.h"
#include "RiotCore/MoveState.h"
#include "Test.h"

using namespace riot;
using namespace test;

namespace
{
constexpr double Step = 1.0 / 60.0;

int character_index(const std::string& name)
{
	const auto& all = live_data().versus.characters;
	return static_cast<int>(std::find(all.begin(), all.end(), name) - all.begin());
}
Combat make(const std::string& name)
{
	Combat combat(live_data());
	combat.set_character(character_index(name));
	return combat;
}
CombatEvents press(Combat& combat, CombatInput& input, AbilitySlot slot, bool can_use = true)
{
	uint8_t& count = slot == AbilitySlot::Skill ? input.skill_presses : input.ult_presses;
	count = static_cast<uint8_t>((count + 1) & 3);
	return combat.advance(input, true, false, Step, can_use);
}
void wait(Combat& combat, const CombatInput& input, double seconds)
{
	for (int i = 0; i < static_cast<int>(std::lround(seconds / Step)); ++i) { combat.advance(input, true, false, Step); }
}

struct OpenField : motion::MoveProbe
{
	bool find_wall(const Vec3&, double, Vec3&, double&) const override { return false; }
	bool find_ledge(double, const Vec3&, double&) const override { return false; }
	Vec3 feet() const override { return {}; }
};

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
} // namespace

TEST(Ability_Everyone)
{
	for (size_t i = 0; i < live_data().versus.characters.size(); ++i)
	{
		Combat combat(live_data());
		combat.set_character(static_cast<int>(i));
		const std::string& name = live_data().versus.characters[i];
		CombatInput input;
		CHECK_MSG(!press(combat, input, AbilitySlot::Ult).used[1], name + ": たまる前の ULT は使えない");
		CHECK_MSG(press(combat, input, AbilitySlot::Skill).used[0] == &combat.abilities.settings(AbilitySlot::Skill), name);
		CHECK_MSG(!press(combat, input, AbilitySlot::Skill).used[0], name + ": すぐには2回使えない");
		wait(combat, input, combat.abilities.settings(AbilitySlot::Skill).cooldown);
		CHECK_MSG(press(combat, input, AbilitySlot::Skill).used[0], name);
		combat.abilities.ult_charge = 1.0;
		CHECK_MSG(!press(combat, input, AbilitySlot::Ult, false).used[1] && combat.abilities.ult_charge == 1.0, name + ": 突進中は使えない");
		CHECK_MSG(press(combat, input, AbilitySlot::Ult).used[1], name);
		// 倒れると効果は消え、スキルの待ちと ULT のたまりは残る。生き返っても変わらない。
		const double left = combat.abilities.skill_left;
		combat.ignore(input, Step);
		combat.reset();
		CHECK_MSG(!combat.abilities.is_active(AbilitySlot::Ult) && combat.abilities.skill_left > left - Step * 2 && combat.abilities.skill_left > 0.0, name);
		const double charge = combat.abilities.ult_charge;
		CombatInput late = input;
		late.skill_presses = static_cast<uint8_t>((input.skill_presses + 1) & 3);
		for (int tick = 0; tick < 60; ++tick) { combat.ignore(late, Step); }
		CHECK_MSG(combat.abilities.ult_charge == charge && combat.abilities.skill_left < left - 0.9, name + ": 倒れている間は ULT がたまらず、スキルの待ちは進む");
		combat.abilities.skill_left = 0.0;
		CHECK_MSG(!combat.advance(late, true, false, Step).used[0], name + ": 倒れている間に押した分は効かない");
	}
	Combat wrong(live_data());
	wrong.set_character(99);
	CHECK(wrong.get_character() == 0);
}

TEST(Ability_Effects)
{
	CombatInput input;
	Combat runner = make("runner");
	const AbilitySettings& rush = runner.abilities.settings(AbilitySlot::Ult);
	const double walk = runner.speed_scale();
	runner.abilities.ult_charge = 1.0;
	press(runner, input, AbilitySlot::Ult);
	CHECK_NEAR(runner.speed_scale(), walk * rush.speed_multiplier, 1e-9);
	runner.loadout.held().ammo = 0;
	++input.reload_presses;
	runner.advance(input, true, false, Step);
	const WeaponSettings& gun = runner.loadout.held().get_settings();
	CHECK_NEAR(runner.loadout.held().reload_left, (gun.reload_time + gun.empty_reload_extra) * rush.reload_time_multiplier, Step * 1.5);

	input = {};
	Combat viper = make("viper");
	const AbilitySettings& blade = viper.abilities.settings(AbilitySlot::Ult);
	viper.abilities.ult_charge = 1.0;
	const CombatEvents drawn = press(viper, input, AbilitySlot::Ult);
	CHECK(drawn.drew && viper.loadout.is_holstered() && viper.abilities.blade() == &blade);
	wait(viper, input, blade.duration + Step);
	CHECK(!viper.abilities.blade());

	input = {};
	Combat medic = make("medic");
	CHECK(press(medic, input, AbilitySlot::Skill).heal == medic.abilities.settings(AbilitySlot::Skill).heal_amount);
	medic.abilities.ult_charge = 1.0;
	const CombatEvents repair = press(medic, input, AbilitySlot::Ult);
	int healed = repair.heal;
	for (int i = 0; i < 60 * 10; ++i) { healed += medic.advance(input, true, false, Step).heal; }
	const AbilitySettings& full = medic.abilities.settings(AbilitySlot::Ult);
	CHECK(repair.heal_full && std::abs(healed - full.heal_per_second * full.duration) <= 2.0);

	input = {};
	Combat bruiser = make("bruiser");
	CHECK(bruiser.abilities.reduce_damage(40) == 40);
	bruiser.abilities.ult_charge = 1.0;
	press(bruiser, input, AbilitySlot::Ult);
	CHECK(bruiser.abilities.reduce_damage(40) == 20 && bruiser.abilities.reduce_damage(1) == 1);
}

TEST(Ability_Dash)
{
	const AbilitySettings& dash = live_data().abilities.at("runner_dash");
	const AbilitySettings& ram = live_data().abilities.at("bruiser_ram");
	const PlayerSettings& player = live_data().player;
	for (const double rate : {30.0, 60.0, 144.0})
	{
		motion::MoveState state;
		motion::MoveInput input;
		input.right = 1;
		motion::start_dash(state, input, dash, 0);
		const double dt = 1.0 / rate;
		Vec3 at, velocity;
		for (double time = 0.0; state.is_dashing(); time += dt)
		{
			// 空中でも落ちず、逆のキーも効かない。
			input.right = -1;
			const motion::MoveStep step = motion::begin_move(state, input, velocity, false, OpenField(), player, dt);
			velocity = step.velocity;
			if (!state.is_dashing()) { break; }
			velocity = motion::planar_velocity(state, input, velocity, false, player, dt);
			at = at + velocity * dt;
			CHECK(time < 1.0);
		}
		CHECK_MSG(near_vec(at, {0, dash.dash_distance, 0}, 1e-6), text(at));
		CHECK_NEAR(velocity.length(), player.sprint_speed, player.air_acceleration * dt + 0.5);
	}
	motion::MoveState state;
	motion::MoveInput input;
	input.right = 1; // 突進は、キーに関係なく向いている向き
	motion::start_dash(state, input, ram, 0);
	CHECK(motion::dash_reaches(state, {1.0, 0.5, 0.2}, ram.hit_reach) && !motion::dash_reaches(state, {-1.0, 0, 0}, ram.hit_reach) && !motion::dash_reaches(state, {2.0, 0, 0}, ram.hit_reach));
	CHECK(near_vec(motion::stop_dash(state, player), {player.sprint_speed, 0, 0}, 1e-9) && !state.is_dashing());
	// 速さの倍率は歩きに効く。
	input = {};
	input.forward = 1;
	input.sprint = true;
	input.speed_scale = 1.4;
	state.ground_time = 1.0;
	Vec3 velocity;
	for (int i = 0; i < 120; ++i) { velocity = motion::planar_velocity(state, input, velocity, true, player, Step); }
	CHECK_NEAR(velocity.length(), player.sprint_speed * 1.4, 1e-6);
}

TEST(Ability_Net)
{
	CombatInput input;
	Combat room = make("glitch");
	press(room, input, AbilitySlot::Skill);
	room.abilities.ult_charge = 0.4;
	Tape tape;
	room.serialize(tape);
	tape.loading = true;
	Combat guest(live_data());
	guest.serialize(tape);
	CHECK(tape.at == tape.data.size());
	CHECK(guest.get_character() == room.get_character() && guest.digest() == room.digest());
	CHECK(guest.abilities.reveal_radius() == room.abilities.reveal_radius() && guest.abilities.ult_charge == 0.4);
	for (int i = 0; i < 60 * 4; ++i)
	{
		room.advance(input, true, false, Step);
		guest.advance(input, true, false, Step);
		CHECK(room.digest() == guest.digest());
	}
	CHECK(room.abilities.reveal_radius() == 0.0);
	// 使ったことと、効果が切れたことは、食い違いとして見つかる。
	const uint16_t before = room.digest();
	wait(room, input, 10.0);
	press(room, input, AbilitySlot::Skill);
	CHECK(room.digest() != before);
	CombatInput other = input;
	other.ult_presses = 1;
	CHECK(!other.same_buttons(input));
}

TEST(Ability_Bots)
{
	MapData map;
	MapShape ground;
	ground.pos = {0, 0, -0.25};
	ground.size = {60, 60, 0.5};
	ground.axes[0] = {1, 0, 0};
	ground.axes[1] = {0, 1, 0};
	ground.axes[2] = {0, 0, 1};
	map.shapes = {ground};
	const NavGrid grid(map, 0.35);
	// 1回だけ考えさせ、押した技を返す (1: スキル、2: ULT)。
	const auto choose = [&](const std::string& name, double enemy_at, double health) {
		Bot bot(live_data(), grid, 5);
		Combat combat = make(name);
		combat.abilities.ult_charge = 1.0;
		BotSenses senses;
		senses.combat = &combat;
		senses.health_share = health;
		senses.eye = {0, 0, 1.6};
		if (enemy_at > 0.0) { senses.enemies = {{1, {enemy_at, 0, 0}, {enemy_at, 0, 0.9}}}; }
		senses.is_clear = [](size_t) { return true; };
		const BotOrders orders = bot.think(senses, Step);
		return orders.combat.skill_presses + orders.combat.ult_presses * 2;
	};
	CHECK(choose("runner", 10, 1.0) == 3 && choose("runner", 0, 1.0) == 0);
	CHECK(choose("bruiser", 20, 1.0) == 0 && choose("bruiser", 4, 1.0) == 1 && choose("bruiser", 20, 0.5) == 2);
	CHECK(choose("medic", 0, 1.0) == 0 && choose("medic", 0, 0.5) == 1 && choose("medic", 0, 0.2) == 3);
	CHECK(choose("glitch", 10, 1.0) == 0 && choose("glitch", 0, 1.0) == 3);
	CHECK(choose("android", 10, 1.0) == 2 && choose("android", 10, 0.5) == 3);
	CHECK((choose("viper", 3, 1.0) & 1) == 1);

	// 探知を使うと、後ろの見えない相手へも向かう。
	Bot bot(live_data(), grid, 5);
	Combat glitch = make("glitch");
	BotSenses senses;
	senses.combat = &glitch;
	senses.eye = {0, 0, 1.6};
	senses.enemies = {{1, {-15, 0, 0}, {-15, 0, 0.9}}};
	senses.is_clear = [](size_t) { return false; };
	bot.think(senses, Step);
	CHECK(bot.brain.state == BotBrain::State::Search);
	// 目の前の相手を倒したら、そこで待たずに次へ行く。
	Bot hunter(live_data(), grid, 5);
	senses.enemies = {{1, {1.0, 0, 0}, {1.0, 0, 0.9}}};
	senses.is_clear = [](size_t) { return true; };
	hunter.think(senses, Step);
	CHECK(hunter.brain.state == BotBrain::State::Fight);
	senses.enemies.clear();
	for (int i = 0; i < 3; ++i) { hunter.think(senses, Step); }
	CHECK(hunter.brain.state == BotBrain::State::Roam);
	// 刀の効果の間は銃を持ち直さず、切れたら持ち直す。
	Combat viper = make("viper");
	CombatInput input;
	viper.abilities.ult_charge = 1.0;
	press(viper, input, AbilitySlot::Ult);
	senses.combat = &viper;
	senses.enemies.clear();
	Bot cutter(live_data(), grid, 5);
	CHECK(cutter.think(senses, Step).combat.select_presses == 0);
	viper.abilities.end_effects();
	CHECK(cutter.think(senses, Step).combat.select_presses == 1);
}

TEST(Ability_Shapes)
{
	// 体の大きさが当たりに効く。大きい人ほど当たりやすい。
	const auto shape = [](const std::string& name) { return hit_shape_of(live_data().characters.at(name)); };
	CHECK(shape("bruiser").body_radius > shape("glitch").body_radius * 1.3 && shape("bruiser").head_radius > shape("glitch").head_radius * 1.2);
	for (const auto& item : live_data().abilities)
	{
		const AbilitySettings& a = item.second;
		CHECK_MSG(a.deploy != static_cast<int>(Deploy::Wall) || a.wall_size.size() == 3, item.first);
		CHECK_MSG(a.deploy >= 0 && a.deploy <= 2 && a.bot_use >= 0 && a.bot_use <= 4 && !a.use_sound.empty(), item.first);
		CHECK_MSG(a.dash_distance <= 0.0 || a.dash_time > 0.0, item.first);
	}
}
