#include "RiotCore/WeaponState.h"
#include "RiotCore/Vec3.h"

namespace riot
{
namespace
{
// 撃てるまでの残りが、これ以下なら撃てる (秒)。足し引きの誤差を吸収する
constexpr double CooldownEpsilon = 0.0001;
} // namespace

WeaponState::WeaponState(const WeaponSettings& weapon)
	: ammo(weapon.magazine_size), reserve(weapon.start_reserve), settings(&weapon)
{
}

int WeaponState::add_reserve(int amount)
{
	const int added = std::clamp(settings->max_reserve - reserve, 0, std::max(amount, 0));
	reserve += added;
	return added;
}

void WeaponState::delay(double seconds)
{
	cooldown = std::max(cooldown, seconds);
	burst_left = 0;
	charge = 0.0;
}

bool WeaponState::start_reload(double time_multiplier)
{
	if (settings->uses_heat() || is_reloading() || ammo >= settings->magazine_size || reserve <= 0)
	{
		return false;
	}
	reload_total = settings->reload_time;
	if (ammo == 0 && !settings->reload_one_by_one)
	{
		reload_total += settings->empty_reload_extra;
	}
	reload_total *= time_multiplier;
	reload_left = reload_total;
	buffer_left = -1.0;
	burst_left = 0;
	charge = 0.0;
	return true;
}

FireResult WeaponState::advance(double dt, bool held, bool* reload_finished)
{
	// 連射の間隔が更新の間隔で割り切れなくても速さが変わらないよう、1回分の端数は持ち越す。
	cooldown -= dt;
	advance_heat(dt);
	advance_spin(dt, held);
	// 1発ずつ込める銃は、弾が残っていれば、撃とうとした時点で込めるのをやめる。
	if (settings->reload_one_by_one && is_reloading() && (buffer_left >= 0.0 || held) && ammo > 0)
	{
		reload_left = 0.0;
	}
	if (is_reloading())
	{
		reload_left = std::max(reload_left - dt, 0.0);
		if (!is_reloading())
		{
			int moved = std::min(settings->magazine_size - ammo, reserve);
			if (settings->reload_one_by_one)
			{
				moved = std::min(moved, 1);
			}
			ammo += moved;
			reserve -= moved;
			if (settings->reload_one_by_one && ammo < settings->magazine_size && reserve > 0)
			{
				reload_left = reload_total;
			}
			else if (reload_finished)
			{
				*reload_finished = true;
			}
		}
	}
	FireResult result = FireResult::None;
	if (settings->uses_charge())
	{
		charge = held && ammo > 0 && !is_reloading() && cooldown <= CooldownEpsilon ? std::min(charge + dt, settings->trigger.charge_time) : 0.0;
		// 軽く押しただけでは撃てない。弾切れの空撃ちだけは、押した瞬間に起きる。
		if (ammo > 0) { buffer_left = -1.0; }
	}
	const bool charged = !settings->uses_charge() || charge >= settings->trigger.charge_time - CooldownEpsilon;
	const bool wants = buffer_left >= 0.0 || burst_left > 0 || (held && ammo > 0 && charged);
	if (wants && !is_reloading() && cooldown <= CooldownEpsilon)
	{
		buffer_left = -1.0;
		if (settings->uses_heat() && overheated)
		{
			return FireResult::None;
		}
		if (settings->uses_heat() || ammo > 0)
		{
			if (endless) {}
			else if (settings->uses_heat())
			{
				add_heat();
			}
			else
			{
				--ammo;
			}
			++shots_fired;
			charge = 0.0;
			burst_left = ammo <= 0 ? 0 : (burst_left > 0 ? burst_left : settings->trigger.burst_count) - 1;
			burst_left = settings->uses_burst() ? std::max(burst_left, 0) : 0;
			// 撃ち続けているときだけ端数を持ち越す。しばらく撃っていなければ持ち越さない。
			cooldown = (cooldown > -dt ? cooldown : 0.0) + 1.0 / (burst_left > 0 ? settings->trigger.burst_rate * fire_scale : fire_rate());
			result = FireResult::Fired;
		}
		else
		{
			result = FireResult::Empty;
		}
	}
	buffer_left = std::max(buffer_left - dt, -1.0);
	return result;
}

void WeaponState::fill()
{
	cancel_reload();
	ammo = settings->magazine_size;
	reserve = std::max(reserve, settings->max_reserve);
	heat = 0.0;
	overheated = false;
}

double WeaponState::fire_rate() const
{
	if (!settings->uses_spin())
	{
		return settings->shots_per_second * fire_scale;
	}
	return settings->shots_per_second * fire_scale * lerp(settings->spin_start_rate, 1.0, spin);
}

void WeaponState::advance_spin(double dt, bool held)
{
	if (!settings->uses_spin())
	{
		return;
	}
	if (held && ammo > 0 && !is_reloading())
	{
		spin = std::min(spin + dt / settings->spin_up_time, 1.0);
	}
	else
	{
		spin = std::max(spin - dt / settings->spin_down_time, 0.0);
	}
}

void WeaponState::advance_heat(double dt)
{
	if (!settings->uses_heat())
	{
		return;
	}
	since_shot += dt;
	if (overheated)
	{
		heat = std::max(heat - settings->overheat_cool_per_second * dt, 0.0);
		overheated = heat > 0.0;
	}
	else if (since_shot >= settings->heat_cool_delay)
	{
		heat = std::max(heat - settings->heat_cool_per_second * dt, 0.0);
	}
}

void WeaponState::add_heat()
{
	since_shot = 0.0;
	heat = std::min(heat + settings->heat_per_shot, 1.0);
	if (heat >= 1.0 - CooldownEpsilon)
	{
		heat = 1.0;
		overheated = true;
	}
}
} // namespace riot
