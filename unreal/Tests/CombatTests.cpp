// 持ち替え、撃つ、殴る、反動、画面の時計。Godot 版の _test_loadout、_test_weapons_in_hand、_test_recoil に当たる。
#include "RiotCore/Ballistics.h"
#include "RiotCore/Combat.h"
#include "RiotCore/ViewClock.h"
#include "Test.h"

using namespace riot;
using namespace test;

namespace
{
constexpr double Step = 1.0 / 60.0;

int gun_index(const std::string& name)
{
	const auto& all = live_data().versus.weapons;
	return static_cast<int>(std::find(all.begin(), all.end(), name) - all.begin());
}
const WeaponSettings& gun(const std::string& name) { return live_data().weapons.at(name); }

struct Tally { int fired = 0, empty = 0, melee = 0; CombatEvents last; };
Tally run(Combat& combat, const CombatInput& input, double seconds, double dt = Step, bool in_air = false)
{
	Tally tally;
	for (int i = 0; i < static_cast<int>(std::lround(seconds / dt)); ++i)
	{
		tally.last = combat.advance(input, true, in_air, dt);
		tally.fired += tally.last.fired;
		tally.empty += tally.last.empty;
		tally.melee += tally.last.melee != Melee::None;
	}
	return tally;
}

// 書いて読み戻すだけの入れ物。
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

TEST(Combat_Loadout)
{
	Combat combat(live_data());
	Loadout& loadout = combat.loadout;
	const int smg = gun_index("smg"), rifle = gun_index("rifle"), handgun = gun_index("handgun");
	CHECK(loadout.held_gun() == handgun && !loadout.slots[1] && loadout.held().reserve == live_data().versus.spawn_reserve);
	CHECK(!loadout.select(1) && loadout.current == 0);
	CHECK(loadout.take(smg, 60) == Loadout::Take::Added && loadout.slots[1]->state.ammo == gun("smg").magazine_size);
	CHECK(loadout.take(smg, 60) == Loadout::Take::Ammo && loadout.slots[1]->state.reserve == 60 + gun("smg").pickup_ammo);
	loadout.slots[1]->state.reserve = gun("smg").max_reserve;
	CHECK(loadout.take(smg, 60) == Loadout::Take::None);
	CHECK(loadout.take(rifle, 60) == Loadout::Take::NeedsSwap && loadout.find(rifle) < 0);
	CHECK(loadout.select(Holstered) && loadout.is_holstered() && loadout.held_gun() == handgun);
	const auto dropped = loadout.swap(rifle, 5, 3);
	CHECK(dropped && dropped->gun == handgun && loadout.current == 0 && loadout.held().ammo == 3 && loadout.held().reserve == 5);
	CHECK(!loadout.swap(smg, 0));
	CHECK(loadout.select(1) && loadout.hand == 1 && loadout.held_gun() == smg);
	combat.reset();
	CHECK(loadout.held_gun() == handgun && !loadout.slots[1] && loadout.current == 0);
}

TEST(Combat_PressesAndDraw)
{
	Combat combat(live_data());
	CombatInput input;
	// 1回押すと1発。押したままでも、単発の銃は続けて出ない。
	input.fire = true;
	input.fire_presses = 1;
	CHECK(run(combat, input, 1.0).fired == 1);
	CHECK(combat.loadout.held().ammo == gun("handgun").magazine_size - 1);
	// 持ち替えた直後は撃てない。連射の銃は押している間撃つ。
	combat.equip(1, gun_index("rifle"), 60);
	CHECK(run(combat, input, gun("rifle").draw_time - 0.05).fired == 0);
	const int fired = run(combat, input, 1.05).fired;
	CHECK_MSG(std::abs(fired - 10) <= 1, "1秒の発射数 " + std::to_string(fired));
	// 1 で戻る。もう一度 1 を押しても何も起きない。
	input.fire = false;
	input.select_presses = 1;
	CHECK(combat.advance(input, true, false, Step).drew && combat.loadout.held_gun() == gun_index("handgun"));
	input.select_presses = 2;
	CHECK(!combat.advance(input, true, false, Step).drew);
}

TEST(Combat_ReloadAndSwitch)
{
	Combat combat(live_data());
	CombatInput input;
	combat.loadout.held().ammo = 0;
	combat.equip(1, gun_index("smg"), 60);
	run(combat, input, 1.0);
	combat.loadout.held().ammo = 5;
	input.reload_presses = 1;
	CHECK(combat.advance(input, true, false, Step).reload_started && !combat.is_reload_from_empty());
	input.select_presses = 1; // 1つ目の銃へ
	combat.advance(input, true, false, Step);
	CHECK(!combat.loadout.slots[1]->state.is_reloading() && combat.loadout.slots[1]->state.ammo == 5);
	// 空で引き金を引くと、空撃ちの後に自動でリロードが始まり、満タンになる。
	run(combat, input, 0.5);
	input.fire_presses = 1;
	const CombatEvents events = combat.advance(input, true, false, Step);
	CHECK(events.empty && events.reload_started && combat.is_reload_from_empty());
	run(combat, input, gun("handgun").reload_time + gun("handgun").empty_reload_extra + 0.05);
	CHECK(combat.loadout.held().ammo == gun("handgun").magazine_size);
}

TEST(Combat_Aim)
{
	Combat combat(live_data());
	CombatInput input;
	input.aim = true;
	run(combat, input, 0.3);
	CHECK(combat.is_aiming() && combat.aim_amount() == 1.0);
	CHECK_NEAR(combat.aim_speed(), live_data().player.aim_speed, 1e-9);
	combat.advance(input, false, false, Step); // よじ登り中
	CHECK(!combat.is_aiming() && combat.aim_speed() == 0.0);
	input.select = Holstered;
	input.select_presses = 1;
	run(combat, input, 0.3);
	CHECK(combat.loadout.is_holstered() && !combat.is_aiming() && combat.aim_amount() == 0.0);
	input.select_presses = 2;
	run(combat, input, 0.3);
	CHECK(!combat.loadout.is_holstered() && combat.is_aiming());
}

TEST(Combat_Fists)
{
	const FistSettings& fists = live_data().fists;
	Combat combat(live_data());
	CombatInput input;
	input.select = Holstered;
	input.select_presses = 1;
	run(combat, input, fists.draw_time + 0.05);
	input.fire_presses = 1;
	CHECK(combat.advance(input, true, false, Step).melee == Melee::Punch);
	input.fire_presses = 2; // まだ振れない。覚えておく時間も過ぎる
	CHECK(run(combat, input, fists.punch_interval + 0.1).melee == 0);
	input.fire_presses = 3;
	CHECK(combat.advance(input, true, true, Step).melee == Melee::Kick);
	CHECK(combat.loadout.held().ammo == gun("handgun").magazine_size);
}

TEST(Combat_SerializeAndReplay)
{
	// 途中の状態を送り、同じ入力をやり直すと、同じ結果になる。すべての銃で確かめる。
	for (int index = 0; index < static_cast<int>(live_data().versus.weapons.size()); ++index)
	{
		Combat a(live_data());
		// リロードの特性がない人で試す。
		a.set_character(4);
		a.equip(1, index, 30);
		const auto input_at = [](int i)
		{
			CombatInput input;
			input.fire = i % 100 < 70;
			input.fire_presses = static_cast<uint8_t>(i / 9 & 3);
			input.reload_presses = static_cast<uint8_t>(i / 400 & 3);
			input.aim = i % 50 < 25;
			return input;
		};
		int shots = 0;
		for (int i = 0; i < 900; ++i)
		{
			if (i % 130 == 60)
			{
				Tape tape;
				a.serialize(tape);
				tape.loading = true;
				Combat b(live_data());
				b.serialize(tape);
				CHECK(tape.at == tape.data.size() && a.digest() == b.digest());
				for (int j = i; j < i + 60; ++j)
				{
					const CombatEvents x = a.advance(input_at(j), true, false, Step), y = b.advance(input_at(j), true, false, Step);
					CHECK_MSG(x.fired == y.fired && a.digest() == b.digest(), live_data().versus.weapons[static_cast<size_t>(index)]);
				}
				i += 59;
				continue;
			}
			shots += a.advance(input_at(i), true, false, Step).fired;
		}
		// 弾倉の小さい銃は数が少ない。溜める銃と、2発で込め直す遅い銃は、さらに少ない。
		const std::string& name = live_data().versus.weapons[static_cast<size_t>(index)];
		const WeaponSettings& gun = live_data().weapons.at(name);
		CHECK_MSG(shots > (gun.uses_charge() || gun.magazine_size == 2 ? 1 : gun.magazine_size > 3 ? 5 : 2), "撃っていない: " + name);
	}
	// 壊れた番号が届いても、撃てる状態に戻る。
	Combat broken(live_data());
	Tape tape;
	broken.serialize(tape);
	tape.data[0] = 99.0;
	tape.loading = true;
	broken.serialize(tape);
	CHECK(broken.loadout.slots[0] && broken.loadout.held_gun() == 0);
}

TEST(Combat_Recoil)
{
	const WeaponSettings& rifle = gun("rifle");
	Recoil hip, aimed;
	double climb = 0.0, side = 0.0;
	for (int shot = 1; shot <= 10; ++shot)
	{
		const Recoil::Turn turn = hip.kick(rifle, shot, 0.0);
		climb += turn.pitch;
		side += std::abs(turn.yaw);
	}
	CHECK_NEAR(climb, rifle.recoil_angle * rifle.recoil_climb * 10.0, 1e-9);
	CHECK(side > 0.0);
	CHECK_NEAR(aimed.kick(rifle, 1, 1.0).pitch, rifle.recoil_angle * rifle.recoil_climb * rifle.ads_recoil_multiplier, 1e-9);
	hip.advance(3.0);
	CHECK(hip.offset < 0.01);
}

TEST(Combat_FirePower)
{
	// 撃ち続けた時の、胴の1秒あたりのダメージを近くそろえる。1発の重さで戦う銃 (体力 200 の頭を1発で倒すか、爆風で当てる物) は、別に釣り合いを取る。
	const GameData& data = live_data();
	double lowest = 1e9, highest = 0.0;
	for (const auto& [name, item] : data.weapons)
	{
		const bool heavy = item.magazine_size > 1 && item.weak_point_multiplier < 2.0 && item.damage * item.weak_point_multiplier >= data.versus.player_health;
		if (heavy || !item.projectile.empty()) { continue; }
		const int burst = std::max(item.trigger.burst_count, 1);
		const double cycle = 1.0 / item.shots_per_second + (burst > 1 ? (burst - 1) / item.trigger.burst_rate : 0.0);
		const double power = item.damage * item.pellets * burst / cycle;
		CHECK_MSG(power >= 155.0 && power <= 255.0, name + " " + std::to_string(power));
		if (name != data.versus.weapons.front() && name != "handgun_solo") { lowest = std::min(lowest, power); }
		highest = std::max(highest, power);
	}
	// 最初から持つ銃を除けば、いちばん強い銃でも 1.35 倍まで。
	CHECK_MSG(highest / lowest <= 1.35, std::to_string(lowest) + " " + std::to_string(highest));
}

TEST(Combat_Damage)
{
	const WeaponSettings& smg = gun("smg");
	CHECK(ballistics::shot_damage(smg, 1.0, false) == smg.damage);
	CHECK(ballistics::shot_damage(smg, 1.0, true) == std::lround(smg.damage * smg.weak_point_multiplier));
	// バウンサー: 頭はどのキャラクターも1発、胴は1発では倒れない。
	for (const auto& [name, who] : live_data().characters) { CHECK_MSG(ballistics::shot_damage(gun("ricochet"), 1.0, true) >= who.max_health && ballistics::shot_damage(gun("ricochet"), 1.0, false) < who.max_health, name); }
	// レールガン: 胴でもどのキャラクターも1発。ダメージを減らす技の間は、頭でも1発は耐える。
	for (const auto& [name, who] : live_data().characters)
	{
		CHECK_MSG(ballistics::shot_damage(gun("railgun"), 1.0, false) >= who.max_health, name);
		const double taken = live_data().abilities.at(who.ult).damage_taken_multiplier;
		CHECK_MSG(taken >= 1.0 || ballistics::shot_damage(gun("railgun"), 1.0, true) * taken < who.max_health, name);
	}
	CHECK(ballistics::shot_damage(smg, 99.0, false) == std::lround(smg.damage * smg.falloff_min_multiplier));
}

TEST(Net_ViewClock)
{
	// 部屋の時計は 100 秒進んでいて、50〜70 ミリ秒遅れて届く。見積もりは、いちばん早く届く物に近い。
	ViewClock clock;
	double previous = 0.0;
	for (int i = 0; i < 600; ++i)
	{
		const double sent = 100.0 + i / 60.0;
		const double delay = 0.05 + 0.02 * ballistics::random_unit(7, i);
		clock.observe(sent, i / 60.0 + delay);
		const double shown = clock.latest(i / 60.0 + 0.07);
		CHECK_MSG(i < 1 || shown > previous, "時計が戻った");
		previous = shown;
	}
	CHECK_NEAR(clock.latest(20.0), 120.0 - 0.052, 0.006);
	clock.observe(std::nan(""), 20.0);
	CHECK(std::isfinite(clock.latest(20.0)));
}
