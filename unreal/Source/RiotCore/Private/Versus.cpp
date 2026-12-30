#include "RiotCore/Versus.h"
#include <limits>

namespace riot
{
int VersusRules::add_player()
{
	scores.push_back(0);
	return static_cast<int>(scores.size()) - 1;
}

bool VersusRules::advance(double dt)
{
	if (!finished)
	{
		time_left = std::max(time_left - dt, 0.0);
		finished = time_left <= 0.0;
	}
	return finished;
}

void VersusRules::on_kill(int killer, int victim)
{
	if (finished)
	{
		return;
	}
	if (killer < 0 || killer == victim)
	{
		--scores[static_cast<size_t>(victim)];
		return;
	}
	finished = ++scores[static_cast<size_t>(killer)] >= score_limit;
}

std::vector<int> VersusRules::ranking() const
{
	std::vector<int> order(scores.size());
	for (size_t i = 0; i < order.size(); ++i)
	{
		order[i] = static_cast<int>(i);
	}
	std::stable_sort(order.begin(), order.end(), [this](int a, int b) { return score(a) > score(b); });
	return order;
}

int VersusRules::rank_of(int id) const
{
	return 1 + static_cast<int>(std::count_if(scores.begin(), scores.end(), [&](int other) { return other > score(id); }));
}

int choose_spawn(const std::vector<Vec3>& spawns, const std::vector<Vec3>& others)
{
	int best = -1;
	double best_distance = -1.0;
	for (size_t i = 0; i < spawns.size() && !others.empty(); ++i)
	{
		double nearest = std::numeric_limits<double>::infinity();
		for (const Vec3& other : others)
		{
			nearest = std::min(nearest, (spawns[i] - other).length());
		}
		if (nearest > best_distance)
		{
			best_distance = nearest;
			best = static_cast<int>(i);
		}
	}
	return best;
}

HealthRegen::HealthRegen(const VersusSettings& versus, const CharacterSettings& character)
	: delay(versus.regen_delay * character.regen_delay_multiplier), rate(versus.regen_per_second * character.regen_rate_multiplier)
{
}

int HealthRegen::advance(double dt, int health, int max_health)
{
	calm += dt;
	if (health <= 0 || health >= max_health || calm < delay)
	{
		carry = 0.0;
		return 0;
	}
	carry += rate * dt;
	const int whole = static_cast<int>(std::floor(carry));
	carry -= whole;
	return std::min(whole, max_health - health);
}

void AbilityState::advance(double dt, bool alive)
{
	skill_left = std::max(skill_left - dt, 0.0);
	silence_left = std::max(silence_left - dt, 0.0);
	slow_left = std::max(slow_left - dt, 0.0);
	for (double& left : effect_left)
	{
		left = std::max(left - dt, 0.0);
	}
	if (alive && !is_active(AbilitySlot::Ult))
	{
		ult_charge = std::min(ult_charge + dt / ult->charge_time, 1.0);
	}
}

void AbilityState::add_damage(double amount)
{
	if (amount > 0.0 && !is_active(AbilitySlot::Ult))
	{
		ult_charge = std::min(ult_charge + amount / ult->charge_damage, 1.0);
	}
}

bool AbilityState::can_use(AbilitySlot slot) const
{
	if (is_silenced()) { return false; }
	return slot == AbilitySlot::Skill ? skill_left <= 0.0 : ult_charge >= 1.0 && !is_active(AbilitySlot::Ult);
}

const AbilitySettings* AbilityState::use(AbilitySlot slot)
{
	if (!can_use(slot))
	{
		return nullptr;
	}
	const AbilitySettings* used = slot == AbilitySlot::Skill ? skill : ult;
	if (slot == AbilitySlot::Skill)
	{
		skill_left = skill_cooldown();
		++skill_uses;
	}
	else
	{
		ult_charge = 0.0;
		++ult_uses;
	}
	effect_left[static_cast<size_t>(slot)] = used->duration;
	return used;
}

std::vector<const AbilitySettings*> AbilityState::active() const
{
	std::vector<const AbilitySettings*> list;
	if (is_active(AbilitySlot::Skill))
	{
		list.push_back(skill);
	}
	if (is_active(AbilitySlot::Ult))
	{
		list.push_back(ult);
	}
	return list;
}

double AbilityState::speed_multiplier() const
{
	double value = is_slowed() ? slow_scale : 1.0;
	for (const AbilitySettings* ability : active())
	{
		value *= ability->speed_multiplier;
	}
	return value;
}

void AbilityState::slow(double seconds, double scale)
{
	if (is_slowed() && scale >= slow_scale && slow_left > seconds * 0.5) { return; }
	slow_scale = is_slowed() ? std::min(slow_scale, scale) : scale;
	slow_left = std::max(slow_left, seconds);
}

void AbilityState::end_cloak()
{
	if (skill->extra.cloak_distance > 0.0) { effect_left[0] = 0.0; }
	if (ult->extra.cloak_distance > 0.0) { effect_left[1] = 0.0; }
}

double AbilityState::cloak_distance() const
{
	double value = 0.0;
	for (const AbilitySettings* ability : active()) { value = std::max(value, ability->extra.cloak_distance); }
	return value;
}

bool AbilityState::xray() const
{
	const auto list = active();
	return std::any_of(list.begin(), list.end(), [](const AbilitySettings* ability) { return ability->extra.xray; });
}

double AbilityState::fire_rate_multiplier() const
{
	double value = 1.0;
	for (const AbilitySettings* ability : active()) { value *= ability->extra.fire_rate_multiplier; }
	return value;
}

bool AbilityState::endless_ammo() const
{
	const auto list = active();
	return std::any_of(list.begin(), list.end(), [](const AbilitySettings* ability) { return ability->extra.endless_ammo; });
}

double AbilityState::reload_time_multiplier() const
{
	double value = 1.0;
	for (const AbilitySettings* ability : active())
	{
		value *= ability->reload_time_multiplier;
	}
	return value;
}

double AbilityState::damage_taken_multiplier() const
{
	double value = 1.0;
	for (const AbilitySettings* ability : active())
	{
		value *= ability->damage_taken_multiplier;
	}
	return value;
}

double AbilityState::heal_per_second() const
{
	double value = 0.0;
	for (const AbilitySettings* ability : active())
	{
		value += ability->heal_per_second;
	}
	return value;
}

int AbilityState::heal_over_time(double dt)
{
	const double rate = heal_per_second();
	heal_carry = rate > 0.0 ? heal_carry + rate * dt : 0.0;
	const int whole = static_cast<int>(std::floor(heal_carry));
	heal_carry -= whole;
	return whole;
}

int AbilityState::reduce_damage(int amount) const
{
	return std::max(static_cast<int>(std::lround(amount * damage_taken_multiplier())), 1);
}

double AbilityState::reveal_radius() const
{
	double value = 0.0;
	for (const AbilitySettings* ability : active())
	{
		if (ability->reveal_radius < 0.0)
		{
			return -1.0;
		}
		value = std::max(value, ability->reveal_radius);
	}
	return value;
}

const AbilitySettings* AbilityState::blade() const
{
	for (const AbilitySettings* ability : active())
	{
		if (ability->blade)
		{
			return ability;
		}
	}
	return nullptr;
}
} // namespace riot
