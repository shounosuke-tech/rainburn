#pragma once
#include "CoreApi.h"
#include "Settings.h"
#include "Versus.h"
#include "WeaponState.h"
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

// 持っている銃、持ち替え、撃つ、殴る、のぞき込み、キャラクターの技。1回の移動の更新ごとに advance を1回呼ぶ。
// 部屋と参加者が同じ入力と同じ dt で呼び、同じ結果になる。世界への当たりは呼ぶ側が調べる。
namespace riot
{
struct CombatInput
{
	bool fire = false;
	bool aim = false;
	// 押した回数の下2ビット。押した瞬間を送ると、その1回が届かないと失われるため、回数で送る。
	uint8_t fire_presses = 0;
	uint8_t reload_presses = 0;
	uint8_t select_presses = 0;
	uint8_t skill_presses = 0;
	uint8_t ult_presses = 0;
	uint8_t throw_presses = 0;
	// 持ち替える先の枠。-1 ならしまう
	int select = 0;
	// 反動を含む上下の向き (ラジアン、上が正) と、画面に映っていた相手の時刻
	double pitch = 0.0;
	double view_time = 0.0;

	// 失うと困る操作が同じか。向きと時刻の違いは数えない。
	bool same_buttons(const CombatInput& o) const
	{
		return fire == o.fire && aim == o.aim && fire_presses == o.fire_presses && reload_presses == o.reload_presses && select_presses == o.select_presses
			&& skill_presses == o.skill_presses && ult_presses == o.ult_presses && throw_presses == o.throw_presses;
	}
};

constexpr int Holstered = -1;

// 銃は2丁まで。銃は guns の番号で区別する。
class RIOTCORE_API Loadout
{
public:
	static constexpr int SlotCount = 2;
	enum class Take { None, Added, Ammo, NeedsSwap };
	struct Slot
	{
		int gun;
		WeaponState state;
	};

	explicit Loadout(std::vector<const WeaponSettings*> all_guns) : guns(std::move(all_guns)) {}

	std::array<std::optional<Slot>, SlotCount> slots;
	// 手に持っている枠。しまっていれば Holstered
	int current = 0;
	// 最後に手に持っていた枠
	int hand = 0;
	// 拾う弾に掛ける倍率 (クラスの特性)
	double found_scale = 1.0;
	int found(int rounds) const;

	// 1丁だけ持った状態にする (生き返ったとき)。
	void reset(int gun, int reserve);
	bool is_holstered() const { return current == Holstered; }
	// 最後に手に持っていた銃。しまっている間も返す。
	WeaponState& held() { return slots[static_cast<size_t>(hand)]->state; }
	const WeaponState& held() const { return slots[static_cast<size_t>(hand)]->state; }
	int held_gun() const { return slots[static_cast<size_t>(hand)]->gun; }
	// 空の枠や、今と同じなら false。
	bool select(int index);
	// gun を持っている枠。なければ -1。
	int find(int gun) const;
	// ammo が負なら弾倉は満タン。
	Take take(int gun, int reserve, int ammo = -1);
	// 手に持っている銃と入れ替え、置いた銃を返す。同じ銃を持っていれば空。
	std::optional<Slot> swap(int gun, int reserve, int ammo = -1);
	void put(int index, int gun, int reserve, int ammo = -1);
	const std::vector<const WeaponSettings*>& all() const { return guns; }

private:
	std::vector<const WeaponSettings*> guns;
};

enum class Melee : uint8_t { None, Punch, Kick };

// この更新で起きたこと。
struct CombatEvents
{
	bool fired = false;
	bool empty = false;
	bool overheated = false;
	bool drew = false;
	bool reload_started = false;
	bool reload_finished = false;
	Melee melee = Melee::None;
	// 投げた物。projectiles.json の throwables の番号。投げなければ -1
	int thrown = -1;
	// 使った技。[スキル, ULT]。使わなければ nullptr
	std::array<const AbilitySettings*, 2> used{};
	// 技で戻す体力。heal_full なら満タンまで。部屋だけが使う
	int heal = 0;
	bool heal_full = false;
};

class RIOTCORE_API Combat
{
public:
	explicit Combat(const GameData& data);

	Loadout loadout;
	AbilityState abilities;

	// versus.json の一覧の番号。替えると技は最初の状態に戻る。範囲の外なら 0 にする。
	void set_character(int index);
	int get_character() const { return character; }
	const CharacterSettings& get_character_settings() const;
	// 歩く速さに掛ける倍率 (キャラクターと技)。
	double speed_scale() const { return get_character_settings().speed_multiplier * abilities.speed_multiplier(); }

	// 持っている投げ物 (throwables の番号)。最後に拾った物から投げる。
	static constexpr int PouchLimit = 4;
	int pouch_count() const { return carried; }
	int pouch_at(int index) const { return pouch[static_cast<size_t>(index)]; }
	// 次に投げる物。なければ nullptr。
	const ProjectileSettings* next_throwable() const;
	// これ以上持てなければ false。
	bool take_throwable(int kind);
	// これまでに投げた数。部屋と参加者の画面で、同じ1発を見分ける番号にする
	int throw_count() const { return throws; }

	// 最初の銃 (versus.json の一覧の先頭) と最初の投げ物だけを持つ。技のたまり具合は残る。
	void reset();
	// 動けない間 (倒れている、試合の後)。押した回数だけ追い付かせ、後でまとめて効かないようにする。続く効果は消える。
	void ignore(const CombatInput& input, double dt);
	// can_aim: よじ登り中などは false。in_air なら素手はキックになる。can_use: 突進中は false で、次の技を使えない。
	CombatEvents advance(const CombatInput& input, bool can_aim, bool in_air, double dt, bool can_use = true);

	bool is_aiming() const { return aiming; }
	double aim_amount() const { return aim; }
	// のぞき込み中の歩く速さの上限 (m/s)。のぞいていなければ 0。
	double aim_speed() const;
	// 持ち替えの残りの割合 (1 → 0)。
	double draw_share() const { return draw_total > 0.0 ? draw_left / draw_total : 0.0; }
	bool is_reload_from_empty() const { return reload_from_empty; }
	// 枠 index の銃を gun に替えて持つ (拾う、入れ替える、試し撃ち)。
	void equip(int index, int gun, int reserve, int ammo = -1);
	// 手の銃と入れ替えて持ち、置いた銃を返す。同じ銃を持っていれば空。
	std::optional<Loadout::Slot> swap(int gun, int reserve, int ammo = -1);

	// 部屋と参加者の食い違いを見つけるための短い値。
	uint16_t digest() const;

	// 通信。Archive は value(double&)、value(int&)、value(bool&)、bool is_loading() を持つ。
	template <class Archive> void serialize(Archive& ar)
	{
		int who = character;
		ar.value(who);
		if (ar.is_loading() && who != character) { set_character(who); }
		abilities.serialize(ar);
		for (auto& slot : loadout.slots)
		{
			int gun = slot ? slot->gun : -1;
			ar.value(gun);
			if (ar.is_loading())
			{
				slot.reset();
				if (gun >= 0 && gun < static_cast<int>(loadout.all().size())) { slot.emplace(Loadout::Slot{gun, WeaponState(*loadout.all()[static_cast<size_t>(gun)])}); }
			}
			if (slot) { slot->state.serialize(ar); }
		}
		ar.value(loadout.current);
		ar.value(loadout.hand);
		if (ar.is_loading()) { repair(); }
		for (int& item : pouch) { ar.value(item); }
		ar.value(carried);
		ar.value(throws);
		ar.value(throw_left);
		if (ar.is_loading()) { repair_pouch(); }
		int seen[6] = {seen_fire, seen_reload, seen_select, seen_skill, seen_ult, seen_throw};
		for (int& item : seen) { ar.value(item); }
		seen_fire = static_cast<uint8_t>(seen[0] & 3);
		seen_reload = static_cast<uint8_t>(seen[1] & 3);
		seen_select = static_cast<uint8_t>(seen[2] & 3);
		seen_skill = static_cast<uint8_t>(seen[3] & 3);
		seen_ult = static_cast<uint8_t>(seen[4] & 3);
		seen_throw = static_cast<uint8_t>(seen[5] & 3);
		ar.value(aiming);
		ar.value(reload_from_empty);
		ar.value(aim);
		ar.value(draw_left);
		ar.value(draw_total);
		ar.value(melee_cooldown);
		ar.value(melee_buffer);
	}

private:
	CombatEvents step(const CombatInput& input, bool can_aim, bool in_air, double dt, bool can_use);
	void see(const CombatInput& input);
	void use(AbilitySlot slot, CombatEvents& events);
	void start_draw();
	bool start_reload();
	// 届いた番号がおかしければ、最初の銃だけの状態に戻す。
	void repair();
	void repair_pouch();
	void throw_next(CombatEvents& events);

	const GameData* all;
	int character = 0;
	const PlayerSettings* player;
	const FistSettings* fists;
	int start_reserve;
	uint8_t seen_fire = 0;
	uint8_t seen_reload = 0;
	uint8_t seen_select = 0;
	uint8_t seen_skill = 0;
	uint8_t seen_ult = 0;
	uint8_t seen_throw = 0;
	std::array<int, PouchLimit> pouch{};
	int carried = 0;
	int throws = 0;
	// 次に投げられるまで (秒)
	double throw_left = 0.0;
	bool aiming = false;
	bool reload_from_empty = false;
	double aim = 0.0;
	double draw_left = 0.0;
	double draw_total = 0.0;
	double melee_cooldown = 0.0;
	double melee_buffer = -1.0;
};

// 撃った人の視点の反動 (度)。戻らない分は呼ぶ側が向きそのものに足し、offset は映すときと撃つときに足す。
struct RIOTCORE_API Recoil
{
	double offset = 0.0;
	double recovery = 0.1;

	struct Turn { double pitch = 0.0; double yaw = 0.0; };
	Turn kick(const WeaponSettings& gun, int shot, double aim_amount);
	void advance(double dt);
};
} // namespace riot
