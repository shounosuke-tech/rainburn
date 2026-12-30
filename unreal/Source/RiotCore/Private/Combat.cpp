#include "RiotCore/Combat.h"
#include "RiotCore/Ballistics.h"
#include "RiotCore/Vec3.h"

namespace riot
{
namespace
{
std::vector<const WeaponSettings*> guns_of(const GameData& data)
{
	std::vector<const WeaponSettings*> guns;
	for (const std::string& name : data.versus.weapons)
	{
		guns.push_back(&data.weapons.at(name));
	}
	return guns;
}
const CharacterSettings& character_at(const GameData& data, int index)
{
	return data.characters.at(data.versus.characters[static_cast<size_t>(index)]);
}
AbilityState abilities_of(const GameData& data, int index)
{
	const CharacterSettings& who = character_at(data, index);
	return AbilityState(data.abilities.at(who.skill), data.abilities.at(who.ult), who.role.skill_cooldown_multiplier);
}
} // namespace

void Loadout::put(int index, int gun, int reserve, int ammo)
{
	Slot slot{gun, WeaponState(*guns[static_cast<size_t>(gun)])};
	slot.state.reserve = reserve;
	if (ammo >= 0)
	{
		slot.state.ammo = std::min(ammo, slot.state.get_settings().magazine_size);
	}
	slots[static_cast<size_t>(index)] = slot;
}

void Loadout::reset(int gun, int reserve)
{
	slots = {};
	put(0, gun, reserve);
	current = hand = 0;
}

bool Loadout::select(int index)
{
	if (index == current || index < Holstered || index >= SlotCount || (index != Holstered && !slots[static_cast<size_t>(index)]))
	{
		return false;
	}
	current = index;
	if (index != Holstered)
	{
		hand = index;
	}
	return true;
}

int Loadout::find(int gun) const
{
	for (int i = 0; i < SlotCount; ++i)
	{
		if (slots[static_cast<size_t>(i)] && slots[static_cast<size_t>(i)]->gun == gun) { return i; }
	}
	return -1;
}

Loadout::Take Loadout::take(int gun, int reserve, int ammo)
{
	if (const int owned = find(gun); owned >= 0)
	{
		WeaponState& state = slots[static_cast<size_t>(owned)]->state;
		return state.add_reserve(found(state.get_settings().pickup_ammo)) > 0 ? Take::Ammo : Take::None;
	}
	for (int i = 0; i < SlotCount; ++i)
	{
		if (!slots[static_cast<size_t>(i)])
		{
			put(i, gun, reserve, ammo);
			return Take::Added;
		}
	}
	return Take::NeedsSwap;
}

int Loadout::found(int rounds) const { return static_cast<int>(std::lround(rounds * found_scale)); }

std::optional<Loadout::Slot> Loadout::swap(int gun, int reserve, int ammo)
{
	if (find(gun) >= 0)
	{
		return std::nullopt;
	}
	const std::optional<Slot> dropped = slots[static_cast<size_t>(hand)];
	put(hand, gun, reserve, ammo);
	current = hand;
	return dropped;
}

Combat::Combat(const GameData& data)
	: loadout(guns_of(data)), abilities(abilities_of(data, 0)), all(&data), player(&data.player), fists(&data.fists), start_reserve(data.versus.spawn_reserve)
{
	set_character(0);
	reset();
}

void Combat::reset()
{
	loadout.reset(0, start_reserve);
	carried = 0;
	const std::vector<std::string>& kinds = all->throwing.throwables;
	take_throwable(static_cast<int>(std::find(kinds.begin(), kinds.end(), all->throwing.start) - kinds.begin()));
	throw_left = 0.0;
	abilities.clear_ailments();
	aiming = reload_from_empty = false;
	aim = draw_left = draw_total = melee_cooldown = 0.0;
	melee_buffer = -1.0;
}

const ProjectileSettings* Combat::next_throwable() const
{
	return carried > 0 ? &all->projectiles.at(all->throwing.throwables[static_cast<size_t>(pouch[static_cast<size_t>(carried - 1)])]) : nullptr;
}

bool Combat::take_throwable(int kind)
{
	if (carried >= std::min(all->throwing.max_carry, PouchLimit) || kind < 0 || kind >= static_cast<int>(all->throwing.throwables.size())) { return false; }
	pouch[static_cast<size_t>(carried++)] = kind;
	return true;
}

void Combat::repair_pouch()
{
	carried = std::clamp(carried, 0, PouchLimit);
	for (int& item : pouch) { item = std::clamp(item, 0, std::max(static_cast<int>(all->throwing.throwables.size()) - 1, 0)); }
}

void Combat::throw_next(CombatEvents& events)
{
	if (carried <= 0 || throw_left > 0.0) { return; }
	events.thrown = pouch[static_cast<size_t>(--carried)];
	++throws;
	// 投げる間は撃てない。手元では、銃を下げて戻す動きになる。
	throw_left = draw_left = draw_total = all->throwing.throw_time;
	if (loadout.is_holstered())
	{
		melee_cooldown = std::max(melee_cooldown, throw_left);
		return;
	}
	loadout.held().cancel_reload();
	loadout.held().delay(throw_left);
}

void Combat::set_character(int index)
{
	character = index >= 0 && index < static_cast<int>(all->versus.characters.size()) ? index : 0;
	abilities = abilities_of(*all, character);
	loadout.found_scale = get_character_settings().role.ammo_found_multiplier;
}

const CharacterSettings& Combat::get_character_settings() const { return character_at(*all, character); }

void Combat::ignore(const CombatInput& input, double dt)
{
	see(input);
	abilities.end_effects();
	abilities.advance(dt, false);
}

void Combat::see(const CombatInput& input)
{
	seen_fire = input.fire_presses;
	seen_reload = input.reload_presses;
	seen_select = input.select_presses;
	seen_skill = input.skill_presses;
	seen_ult = input.ult_presses;
	seen_throw = input.throw_presses;
}

void Combat::repair()
{
	const auto valid = [this](int index) { return index >= 0 && index < Loadout::SlotCount && loadout.slots[static_cast<size_t>(index)]; };
	if (!valid(loadout.hand) || (loadout.current != Holstered && !valid(loadout.current)))
	{
		reset();
	}
}

double Combat::aim_speed() const
{
	return aiming ? player->aim_speed * loadout.held().get_settings().ads_move_multiplier : 0.0;
}

void Combat::start_draw()
{
	for (auto& slot : loadout.slots)
	{
		if (slot)
		{
			// 持ち替えるとリロードはやめ、しまった刃は止まる。
			slot->state.cancel_reload();
			slot->state.spin = 0.0;
		}
	}
	draw_total = draw_left = loadout.is_holstered() ? fists->draw_time : loadout.held().get_settings().draw_time;
	if (loadout.is_holstered())
	{
		melee_cooldown = std::max(melee_cooldown, draw_total);
		melee_buffer = -1.0;
	}
	else
	{
		loadout.held().delay(draw_total);
	}
}

void Combat::equip(int index, int gun, int reserve, int ammo)
{
	loadout.put(index, gun, reserve, ammo);
	loadout.current = loadout.hand = index;
	start_draw();
}

std::optional<Loadout::Slot> Combat::swap(int gun, int reserve, int ammo)
{
	const std::optional<Loadout::Slot> old = loadout.swap(gun, reserve, ammo);
	if (old)
	{
		start_draw();
	}
	return old;
}

bool Combat::start_reload()
{
	const bool empty = loadout.held().ammo == 0;
	if (!loadout.held().start_reload(abilities.reload_time_multiplier() * get_character_settings().role.reload_time_multiplier))
	{
		return false;
	}
	reload_from_empty = empty;
	return true;
}

void Combat::use(AbilitySlot slot, CombatEvents& events)
{
	const AbilitySettings* used = abilities.use(slot);
	if (!used)
	{
		return;
	}
	events.used[static_cast<size_t>(slot)] = used;
	events.heal_full |= used->heal_amount < 0;
	events.heal += std::max(used->heal_amount, 0);
	if (used->extra.resupply)
	{
		for (auto& item : loadout.slots)
		{
			if (item && !item->state.get_settings().is_heavy()) { item->state.fill(); }
		}
	}
	if (used->blade && loadout.select(Holstered))
	{
		start_draw();
		events.drew = true;
	}
}

CombatEvents Combat::advance(const CombatInput& input, bool can_aim, bool in_air, double dt, bool can_use)
{
	const CombatEvents events = step(input, can_aim, in_air, dt, can_use);
	if (events.fired || events.thrown >= 0 || events.melee != Melee::None) { abilities.end_cloak(); }
	return events;
}

CombatEvents Combat::step(const CombatInput& input, bool can_aim, bool in_air, double dt, bool can_use)
{
	CombatEvents events;
	abilities.advance(dt, true);
	if (can_use && input.skill_presses != seen_skill) { use(AbilitySlot::Skill, events); }
	if (can_use && input.ult_presses != seen_ult) { use(AbilitySlot::Ult, events); }
	events.heal += abilities.heal_over_time(dt);
	const bool pressed = input.fire_presses != seen_fire;
	const bool reload = input.reload_presses != seen_reload;
	const bool throwing = can_use && input.throw_presses != seen_throw;
	if (input.select_presses != seen_select)
	{
		// しまった状態でもう一度しまうと、最後に持っていた銃を出す。
		const int target = input.select == Holstered && loadout.is_holstered() ? loadout.hand : input.select;
		if (loadout.select(target))
		{
			start_draw();
			events.drew = true;
		}
	}
	see(input);

	draw_left = std::max(draw_left - dt, 0.0);
	throw_left = std::max(throw_left - dt, 0.0);
	if (throwing) { throw_next(events); }
	aiming = input.aim && can_aim && !loadout.is_holstered();
	const double step = dt / loadout.held().get_settings().ads_time;
	aim = aiming ? std::min(aim + step, 1.0) : std::max(aim - step, 0.0);

	if (loadout.is_holstered())
	{
		melee_cooldown = std::max(melee_cooldown - dt, 0.0);
		if (pressed)
		{
			melee_buffer = fists->buffer_time;
		}
		if (melee_buffer >= 0.0 && melee_cooldown <= 1e-5)
		{
			melee_buffer = -1.0;
			events.melee = in_air ? Melee::Kick : Melee::Punch;
			melee_cooldown = in_air ? fists->kick_interval : fists->punch_interval;
		}
		melee_buffer = std::max(melee_buffer - dt, -1.0);
		return events;
	}
	WeaponState& gun = loadout.held();
	if (pressed)
	{
		gun.request_fire();
	}
	if (reload)
	{
		events.reload_started = start_reload();
	}
	const bool boosted = !gun.get_settings().is_heavy();
	gun.fire_scale = boosted ? abilities.fire_rate_multiplier() : 1.0;
	gun.endless = boosted && abilities.endless_ammo();
	const bool was_overheated = gun.overheated;
	switch (gun.advance(dt, input.fire && gun.get_settings().automatic, &events.reload_finished))
	{
	case FireResult::Fired:
		events.fired = true;
		events.overheated = gun.overheated && !was_overheated;
		break;
	case FireResult::Empty:
		events.empty = true;
		events.reload_started = start_reload();
		break;
	case FireResult::None:
		break;
	}
	return events;
}

uint16_t Combat::digest() const
{
	uint32_t mix = static_cast<uint32_t>(loadout.current + 1);
	const auto add = [&mix](int value) { mix = (mix ^ static_cast<uint32_t>(value)) * 16777619u; };
	add(character);
	add(abilities.skill_uses);
	add(abilities.ult_uses);
	// 部屋だけが決める妨害と、拾った投げ物。違えば、部屋の状態が届く。
	add(abilities.is_silenced());
	add(abilities.is_slowed());
	add(throws);
	add(carried);
	for (int i = 0; i < carried; ++i) { add(pouch_at(i)); }
	add(abilities.is_active(AbilitySlot::Skill));
	add(abilities.is_active(AbilitySlot::Ult));
	for (const auto& slot : loadout.slots)
	{
		add(slot ? slot->gun : -1);
		if (slot)
		{
			add(slot->state.ammo);
			add(slot->state.reserve);
			add(slot->state.shots_fired);
			add(slot->state.is_reloading());
			add(slot->state.overheated);
		}
	}
	return static_cast<uint16_t>(mix ^ (mix >> 16));
}

Recoil::Turn Recoil::kick(const WeaponSettings& gun, int shot, double aim_amount)
{
	const double steady = lerp(1.0, gun.ads_recoil_multiplier, aim_amount);
	const double up = gun.recoil_angle * steady;
	offset += up * (1.0 - gun.recoil_climb);
	recovery = gun.recoil_recovery_time;
	return {up * gun.recoil_climb, ballistics::recoil_side(gun, shot) * steady};
}

void Recoil::advance(double dt)
{
	offset *= std::exp(-dt / recovery);
}
} // namespace riot
