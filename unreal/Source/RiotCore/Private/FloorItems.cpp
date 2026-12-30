#include "RiotCore/FloorItems.h"
#include <algorithm>

namespace riot
{
namespace
{
// 触れる範囲: 横 (体の半径を含む) と、物から見た足元の高さ (m)
constexpr double TouchReach = 1.0;
constexpr double TouchBelow = 1.5;
constexpr double TouchAbove = 1.6;
// pickup_ammo のない銃が、弾の箱から受け取る数
constexpr int BoxAmmo = 4;
} // namespace

bool FloorItem::is_touched(const Vec3& feet) const
{
	const Vec3 away = feet - pos;
	return available && std::abs(away.x) <= TouchReach && std::abs(away.y) <= TouchReach && away.z >= -TouchBelow && away.z <= TouchAbove;
}

bool FloorItem::can_swap(const Loadout& loadout, const Vec3& feet) const
{
	const bool full = std::all_of(loadout.slots.begin(), loadout.slots.end(), [](const auto& slot) { return slot.has_value(); });
	return is_gun() && full && loadout.find(gun) < 0 && is_touched(feet);
}

void FloorItems::reset(const MapData& map)
{
	items.clear();
	const std::vector<std::string>& names = data->versus.weapons;
	for (const MapGun& gun : map.guns)
	{
		const auto found = std::find(names.begin(), names.end(), gun.gun);
		const std::vector<std::string>& kinds = data->throwing.throwables;
		const auto kind = std::find(kinds.begin(), kinds.end(), gun.gun);
		if (found == names.end() && kind == kinds.end()) { continue; }
		FloorItem item;
		item.id = next_id++;
		item.gun = found != names.end() ? static_cast<int>(found - names.begin()) : FloorItem::FirstThrowable + static_cast<int>(kind - kinds.begin());
		item.pos = gun.pos;
		items.push_back(item);
	}
}

void FloorItems::advance(double dt)
{
	for (FloorItem& item : items)
	{
		// 弾の箱は、拾われるまで残る。
		const bool waiting = item.dropped ? item.gun != FloorItem::AmmoBox : !item.available;
		if (waiting && (item.time_left -= dt) <= 0.0)
		{
			item.available = !item.dropped;
		}
	}
	std::erase_if(items, [](const FloorItem& item) { return item.dropped && !item.available; });
}

FloorItems::Rounds FloorItems::rounds_for_taker(const FloorItem& item) const
{
	const WeaponSettings& gun = data->weapons.at(data->versus.weapons[static_cast<size_t>(item.gun)]);
	if (item.rounds < 0) { return {gun.magazine_size, gun.start_reserve}; }
	const int ammo = std::min(item.rounds, gun.magazine_size);
	return {ammo, item.rounds - ammo};
}

void FloorItems::take(size_t index)
{
	if (items[index].dropped)
	{
		items.erase(items.begin() + static_cast<std::ptrdiff_t>(index));
		return;
	}
	items[index].available = false;
	items[index].time_left = data->versus.gun_respawn_time;
}

void FloorItems::drop(int gun, const Vec3& pos, int rounds, double time_left)
{
	FloorItem item;
	item.id = next_id++;
	item.gun = gun;
	item.pos = pos;
	item.dropped = true;
	item.rounds = rounds;
	item.time_left = time_left;
	items.push_back(item);
}

FloorItems::Took FloorItems::touch(Combat& combat, const Vec3& feet)
{
	for (size_t i = 0; i < items.size(); ++i)
	{
		const FloorItem& item = items[i];
		if (!item.is_touched(feet)) { continue; }
		if (item.gun == FloorItem::AmmoBox)
		{
			// 手に持っている銃の弾になる。
			WeaponState& held = combat.loadout.held();
			const int amount = held.get_settings().pickup_ammo;
			if (held.add_reserve(combat.loadout.found(amount > 0 ? amount : BoxAmmo)) <= 0) { continue; }
			take(i);
			return Took::Ammo;
		}
		if (item.is_throwable())
		{
			if (!combat.take_throwable(item.gun - FloorItem::FirstThrowable)) { continue; }
			take(i);
			return Took::Throwable;
		}
		const Rounds rounds = rounds_for_taker(item);
		const Loadout::Take result = combat.loadout.take(item.gun, rounds.reserve, rounds.ammo);
		if (result == Loadout::Take::Added || result == Loadout::Take::Ammo)
		{
			take(i);
			return result == Loadout::Take::Added ? Took::Gun : Took::Ammo;
		}
	}
	return Took::None;
}

bool FloorItems::swap(Combat& combat, const Vec3& feet)
{
	for (size_t i = 0; i < items.size(); ++i)
	{
		if (!items[i].can_swap(combat.loadout, feet)) { continue; }
		const Rounds rounds = rounds_for_taker(items[i]);
		const std::optional<Loadout::Slot> old = combat.swap(items[i].gun, rounds.reserve, rounds.ammo);
		take(i);
		if (old) { drop(old->gun, feet, old->state.ammo + old->state.reserve, data->versus.dropped_gun_time); }
		return true;
	}
	return false;
}
} // namespace riot
