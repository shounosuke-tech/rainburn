#include "RiotCore/Bot.h"
#include "RiotCore/Ballistics.h"
#include "RiotCore/Projectile.h"
#include <algorithm>
#include <limits>

namespace riot
{
namespace
{
// 道を探し直す間隔 (秒)
constexpr double PathInterval = 0.3;
// 道の曲がり角、行き先に着いたとみなす距離 (m)
constexpr double CornerReached = 0.35;
constexpr double GoalReached = 1.2;
// 行き先がこれより動いたら、すぐ探し直す (m)
constexpr double GoalMoved = 0.5;
// 進もうとして、この時間ほとんど動けなければ (秒、m/s)、跳んでから行き先を変える
constexpr double StuckTime = 1.0;
// 狭い坂などで横に動けないとき、相手への道をたどる時間 (秒)
constexpr double PushTime = 1.2;
// 防壁などに行く手をふさがれたとき、下がる時間 (秒) と、真後ろからずらす最大の角度 (度)
constexpr double BackTime = 0.5;
constexpr double BackAngle = 60.0;
// これより高さが違えば、真上や真下でも着いたことにしない (m)
constexpr double GoalLevel = 2.0;
constexpr double StuckSpeed = 0.5;
// 弾倉と予備の合計がこれより少なければ、落ちている弾を拾いに行く
constexpr int LowAmmo = 8;
// 弾の箱の近くに着いてから、触れる所まで詰める時間と、拾えなかったときに箱をあきらめる時間 (秒)
constexpr double FetchTime = 1.0;
constexpr double FetchGiveUp = 5.0;
// 爆風の届く距離に足す余裕 (m)
constexpr double BlastMargin = 1.0;
// 投げる向きが合ったとみなすずれ (度)
constexpr double ThrowTolerance = 3.0;
// 飛ぶ弾で狙う、足元からの高さ (m)。外しても床の爆風が届く
constexpr double FeetAim = 0.3;
// 爆風の半径がこれより小さい弾 (m) は、足元ではなく体の真ん中を狙う
constexpr double DirectBlast = 1.0;
// 溜める銃は、ここまで溜まるまで、狙いが外れていても押し続ける
constexpr double ChargeBlind = 0.7;
// 逃げる必要のある高さの差 (m)
constexpr double DangerLevel = 2.5;
// 横歩きの向きを、時間が来たら変える割合
constexpr double StrafeFlip = 0.7;
// 見失った相手を見る高さ (m)
constexpr double ChestHeight = 1.2;
// 相手が近いときに使う技: 突進しない技の届く距離 (m) と、相手の方を向いているとみなす角度 (度)
constexpr double CloseInRange = 8.0;
constexpr double CloseInFacing = 15.0;

Vec3 flat(const Vec3& v) { return {v.x, v.y, 0.0}; }
double yaw_of(const Vec3& v) { return std::atan2(v.y, v.x); }
double pitch_of(const Vec3& v) { return std::atan2(v.z, std::hypot(v.x, v.y)); }
uint8_t pressed(uint8_t count) { return static_cast<uint8_t>((count + 1) & 3); }
} // namespace

double turn_toward(double current, double target, double step)
{
	return wrap_angle(current + std::clamp(wrap_angle(target - current), -step, step));
}

double BotBrain::random()
{
	return ballistics::random_unit(seed, drawn++);
}

void BotBrain::advance(double dt, bool sees)
{
	strafe_left -= dt;
	if (strafe_left <= 0.0)
	{
		strafe_left = lerp(settings->strafe_time_min, settings->strafe_time_max, random());
		strafe = random() < StrafeFlip ? -strafe : strafe;
	}
	error_left -= dt;
	if (error_left <= 0.0)
	{
		error_left = settings->aim_error_interval;
		const double error = deg_to_rad(settings->aim_error);
		yaw_error = lerp(-error, error, random());
		pitch_error = lerp(-error, error, random()) * 0.5;
	}
	if (sees)
	{
		state = State::Fight;
		seen_time += dt;
		unseen_time = 0.0;
		return;
	}
	seen_time = 0.0;
	if (state == State::Fight)
	{
		unseen_time += dt;
		if (unseen_time >= settings->lose_time)
		{
			unseen_time = 0.0;
			state = State::Search;
		}
	}
}

void BotBrain::alert()
{
	if (state != State::Fight) { state = State::Search; }
}

void BotBrain::lose()
{
	state = State::Search;
	unseen_time = 0.0;
}

void BotBrain::finish_search()
{
	if (state == State::Search) { state = State::Roam; }
}

Bot::Bot(const GameData& all, const NavGrid& nav, uint64_t seed) : brain(all.bot, seed), data(&all), grid(&nav) {}

void Bot::hurt(const Vec3& from)
{
	if (brain.state != BotBrain::State::Fight)
	{
		last_known = from;
		brain.alert();
	}
}

void Bot::reset()
{
	target = -1;
	goal.reset();
	path.clear();
	path_wait = stuck_time = push_left = back_left = ammo_skip = 0.0;
	fetching = false;
	brain.state = BotBrain::State::Roam;
}

const BotEnemy* Bot::find_target(const BotSenses& senses) const
{
	const double cos_view = std::cos(deg_to_rad(data->bot.field_of_view) * 0.5);
	const Vec3 ahead = Vec3{1.0, 0.0, 0.0}.rotated_yaw(senses.yaw);
	const BotEnemy* best = nullptr;
	double best_distance = std::numeric_limits<double>::infinity();
	for (size_t i = 0; i < senses.enemies.size(); ++i)
	{
		const BotEnemy& enemy = senses.enemies[i];
		const bool tracking = enemy.id == target;
		const double distance = (enemy.feet - senses.feet).length();
		if (distance > data->bot.sight_range || (!tracking && distance >= best_distance)) { continue; }
		// 狙っている最中の相手は、横へ抜けられても見失わない。
		if (!tracking && ahead.dot(flat(enemy.feet - senses.feet).normalized()) < cos_view) { continue; }
		if (!senses.is_clear(i)) { continue; }
		if (tracking) { return &enemy; }
		best_distance = distance;
		best = &enemy;
	}
	return best;
}

BotOrders Bot::think(const BotSenses& senses, double dt)
{
	BotOrders orders;
	orders.yaw = senses.yaw;
	orders.pitch = senses.pitch;
	const BotEnemy* seen = find_target(senses);
	if (seen)
	{
		target = seen->id;
		last_known = seen->feet;
	}
	brain.advance(dt, seen != nullptr);
	switch (brain.state)
	{
	case BotBrain::State::Fight: fight(senses, seen, dt, orders); break;
	case BotBrain::State::Search:
	{
		const Vec3 direction = follow_path(senses, last_known, dt);
		turn_to(direction, 0.0, 0.0, dt, orders);
		walk(direction, false, orders);
		if (direction.is_zero())
		{
			target = -1;
			brain.finish_search();
		}
		break;
	}
	case BotBrain::State::Roam: roam(senses, dt, orders); break;
	}
	throw_things(senses, seen, dt, orders);
	if (back_left > 0.0)
	{
		back_left -= dt;
		walk(back_way, false, orders);
	}
	avoid_dangers(senses, orders);
	check_stuck(senses, dt, orders);

	const Loadout& loadout = senses.combat->loadout;
	const WeaponState& gun = loadout.held();
	// 撃ち合っていない間に、弾倉を満たす。
	if (brain.state != BotBrain::State::Fight && !loadout.is_holstered() && gun.ammo < gun.get_settings().magazine_size && gun.reserve > 0 && !gun.is_reloading())
	{
		presses.reload_presses = pressed(presses.reload_presses);
	}
	// 刀の効果の間は、素手 (刀) のまま戦う。
	if (loadout.is_holstered() && !senses.combat->abilities.blade())
	{
		presses.select = 0;
		presses.select_presses = pressed(presses.select_presses);
	}
	choose_gun(senses, seen);
	use_abilities(senses, seen);
	presses.fire = orders.combat.fire;
	presses.pitch = orders.pitch;
	orders.combat = presses;
	orders.move.yaw = orders.yaw;
	return orders;
}

void Bot::fight(const BotSenses& senses, const BotEnemy* seen, double dt, BotOrders& orders)
{
	if (!seen)
	{
		// 見失った直後は、最後に見た所へ向かいながら、そちらを向く。
		turn_to(last_known + Vec3{0.0, 0.0, ChestHeight} - senses.eye, 0.0, 0.0, dt, orders);
		const Vec3 direction = follow_path(senses, last_known, dt);
		walk(direction, false, orders);
		// 着いてもいなければ、その場で待たずに次へ行く (近くで倒した後に立ち尽くさない)。
		if (direction.is_zero()) { brain.lose(); }
		return;
	}
	const WeaponState& gun = senses.combat->loadout.held();
	const ProjectileSettings* flying = senses.combat->loadout.is_holstered() ? nullptr : launched_by(gun);
	Vec3 aim = seen->center;
	if (flying)
	{
		// 弾が着くまでに相手が動く分だけ、先を狙う。爆風のある弾は足元へ。
		aim = (flying->blast_radius < DirectBlast ? seen->center : seen->feet + Vec3{0.0, 0.0, FeetAim}) + flat(seen->velocity) * ((seen->feet - senses.eye).length() / flying->speed);
	}
	Vec3 to = aim - senses.eye;
	bool lands = true;
	if (flying && flying->gravity > 0.0)
	{
		// 弧を描く弾は、落ちる分だけ上を狙う。
		const std::optional<double> pitch = throw_pitch(*flying, senses.eye, aim);
		lands = pitch.has_value();
		if (pitch) { to = Vec3{std::cos(*pitch), 0.0, std::sin(*pitch)}.rotated_yaw(yaw_of(to)); }
	}
	turn_to(to, brain.yaw_error, brain.pitch_error, dt, orders);
	const double distance = (seen->feet - senses.feet).length();
	// 届く距離の短い武器では、届く所まで近づく。
	const double reach = reach_of(*senses.combat);
	const double keep = std::min(data->bot.fight_distance, reach * data->bot.short_reach_share);
	const double band = std::min(data->bot.fight_band, keep * 0.5);
	orders.move.forward = distance > keep + band ? 1 : distance < keep - band ? -1 : 0;
	orders.move.right = brain.strafe;
	push_left = std::max(push_left - dt, 0.0);
	if (push_left > 0.0) { walk(follow_path(senses, seen->feet, dt), false, orders); }
	const double tolerance = deg_to_rad(data->bot.fire_tolerance);
	const bool aimed = std::abs(wrap_angle(yaw_of(to) + brain.yaw_error - orders.yaw)) <= tolerance && std::abs(pitch_of(to) + brain.pitch_error - orders.pitch) <= tolerance;
	const bool safe = !flying || distance > flying->blast_radius + BlastMargin;
	const bool charging = gun.charge > 0.0 && gun.charge_share() < ChargeBlind;
	if (brain.can_fire() && (aimed || charging) && lands && distance <= reach && safe)
	{
		presses.fire_presses = pressed(presses.fire_presses);
		orders.combat.fire = true;
	}
}

const ProjectileSettings* Bot::launched_by(const WeaponState& gun) const
{
	const std::string& name = gun.get_settings().projectile;
	return name.empty() ? nullptr : &data->projectiles.at(name);
}

void Bot::choose_gun(const BotSenses& senses, const BotEnemy* seen)
{
	const Loadout& loadout = senses.combat->loadout;
	const auto& other = loadout.slots[static_cast<size_t>(1 - loadout.hand)];
	if (loadout.is_holstered() || !other) { return; }
	const auto loaded = [](const WeaponState& gun) { return gun.get_settings().uses_heat() || gun.ammo + gun.reserve > 0; };
	const ProjectileSettings* flying = launched_by(loadout.held());
	bool wanted = false;
	if (flying)
	{
		const bool close = seen && (seen->feet - senses.feet).length() <= flying->blast_radius + BlastMargin;
		wanted = (close || !loaded(loadout.held())) && loaded(other->state);
	}
	else
	{
		// 離れてから持ち直す。撃ち合いの最中に行ったり来たりしない。
		wanted = brain.state != BotBrain::State::Fight && launched_by(other->state) && loaded(other->state);
	}
	if (wanted)
	{
		presses.select = 1 - loadout.hand;
		presses.select_presses = pressed(presses.select_presses);
	}
}

void Bot::throw_things(const BotSenses& senses, const BotEnemy* seen, double dt, BotOrders& orders)
{
	throw_wait = std::max(throw_wait - dt, 0.0);
	const ProjectileSettings* next = senses.combat->next_throwable();
	const ThrowSettings& rules = data->throwing;
	if (!next || throw_wait > 0.0 || brain.state != BotBrain::State::Fight || senses.combat->abilities.blade()) { return; }
	Vec3 at;
	switch (static_cast<ProjectileUse>(next->bot_use))
	{
	case ProjectileUse::Flush:
		if (seen) { return; }
		at = last_known;
		break;
	case ProjectileUse::Jam:
		if (!seen || !brain.can_fire()) { return; }
		at = seen->feet;
		break;
	case ProjectileUse::Cover:
		if (!seen || senses.health_share >= rules.bot_cover_health) { return; }
		at = (seen->feet + senses.feet) * 0.5;
		break;
	default: return;
	}
	const double distance = (last_known - senses.feet).length();
	if (distance < std::max(rules.bot_min_distance, next->blast_radius + BlastMargin) || distance > rules.bot_max_distance) { return; }
	const std::optional<double> pitch = throw_pitch(*next, senses.eye, at);
	if (!pitch) { return; }
	const double step = deg_to_rad(data->bot.turn_speed) * dt, limit = deg_to_rad(data->player.max_pitch);
	const double wanted_yaw = yaw_of(at - senses.eye), wanted_pitch = std::clamp(*pitch, -limit, limit);
	orders.yaw = turn_toward(senses.yaw, wanted_yaw, step);
	orders.pitch = turn_toward(senses.pitch, wanted_pitch, step);
	orders.combat.fire = false;
	const double tolerance = deg_to_rad(ThrowTolerance);
	if (std::abs(wrap_angle(wanted_yaw - orders.yaw)) > tolerance || std::abs(wanted_pitch - orders.pitch) > tolerance) { return; }
	presses.throw_presses = pressed(presses.throw_presses);
	throw_wait = rules.bot_interval * lerp(0.7, 1.3, brain.random());
}

void Bot::avoid_dangers(const BotSenses& senses, BotOrders& orders) const
{
	double nearest = std::numeric_limits<double>::infinity();
	Vec3 away;
	for (const BotDanger& danger : senses.dangers)
	{
		const Vec3 offset = senses.feet - danger.pos;
		const double distance = flat(offset).length();
		if (distance >= std::min(danger.radius, nearest) || std::abs(offset.z) > DangerLevel) { continue; }
		nearest = distance;
		away = distance > 0.01 ? flat(offset).normalized() : Vec3{1.0, 0.0, 0.0}.rotated_yaw(senses.yaw);
	}
	walk(away, true, orders);
}

double Bot::reach_of(const Combat& combat) const
{
	if (!combat.loadout.is_holstered()) { return combat.loadout.held().get_settings().max_range; }
	const AbilitySettings* blade = combat.abilities.blade();
	return data->fists.punch_range * (blade ? blade->melee_range_multiplier : 1.0);
}

bool Bot::wants(const BotSenses& senses, const BotEnemy* seen, const AbilitySettings& ability) const
{
	const bool fighting = brain.state == BotBrain::State::Fight && seen;
	const bool low = senses.health_share < ability.bot_health_share;
	switch (static_cast<BotUse>(ability.bot_use))
	{
	case BotUse::Fight: return fighting;
	case BotUse::CloseIn:
	{
		if (!fighting) { return false; }
		const Vec3 to = seen->feet - senses.feet;
		return to.length() <= (ability.dash_distance > 0.0 ? ability.dash_distance : CloseInRange) && std::abs(wrap_angle(yaw_of(to) - senses.yaw)) <= deg_to_rad(CloseInFacing);
	}
	case BotUse::LowHealth: return low;
	case BotUse::FightLowHealth: return fighting && low;
	case BotUse::Calm: return brain.state != BotBrain::State::Fight;
	}
	return false;
}

void Bot::use_abilities(const BotSenses& senses, const BotEnemy* seen)
{
	for (const AbilitySlot slot : {AbilitySlot::Skill, AbilitySlot::Ult})
	{
		const AbilitySettings& ability = senses.combat->abilities.settings(slot);
		if (!senses.combat->abilities.can_use(slot) || !wants(senses, seen, ability)) { continue; }
		uint8_t& count = slot == AbilitySlot::Skill ? presses.skill_presses : presses.ult_presses;
		count = pressed(count);
		if (ability.reveal_radius == 0.0 || brain.state == BotBrain::State::Fight) { continue; }
		// 探知で映った中で、いちばん近い相手の所へ向かう。
		double nearest = ability.reveal_radius < 0.0 ? std::numeric_limits<double>::infinity() : ability.reveal_radius;
		for (const BotEnemy& enemy : senses.enemies)
		{
			const double distance = (enemy.feet - senses.feet).length();
			if (distance > nearest) { continue; }
			nearest = distance;
			last_known = enemy.feet;
			brain.alert();
		}
	}
}

void Bot::roam(const BotSenses& senses, double dt, BotOrders& orders)
{
	roam_left -= dt;
	ammo_skip = std::max(ammo_skip - dt, 0.0);
	if (!goal || roam_left <= 0.0) { pick_goal(senses); }
	Vec3 direction = follow_path(senses, *goal, dt);
	if (direction.is_zero() && fetching)
	{
		// 着いたとみなす距離は、弾の箱に触れる距離より遠い。残りはまっすぐ詰める。
		fetch_left -= dt;
		if (fetch_left > 0.0) { direction = flat(*goal - senses.feet).normalized(); }
	}
	if (direction.is_zero())
	{
		if (fetching) { ammo_skip = FetchGiveUp; }
		goal.reset();
		return;
	}
	turn_to(direction, 0.0, 0.0, dt, orders);
	walk(direction, true, orders);
}

void Bot::pick_goal(const BotSenses& senses)
{
	roam_left = data->bot.roam_time;
	fetching = false;
	const WeaponState& gun = senses.combat->loadout.held();
	if (!senses.ammo.empty() && ammo_skip <= 0.0 && !gun.get_settings().uses_heat() && gun.ammo + gun.reserve < (launched_by(gun) ? 1 : LowAmmo))
	{
		goal = *std::min_element(senses.ammo.begin(), senses.ammo.end(), [&](const Vec3& a, const Vec3& b) { return (a - senses.feet).length() < (b - senses.feet).length(); });
		fetching = true;
		fetch_left = FetchTime;
		return;
	}
	goal = grid->random_point(brain.random());
}

Vec3 Bot::follow_path(const BotSenses& senses, const Vec3& to, double dt)
{
	if (flat(to - senses.feet).length() < GoalReached && std::abs(to.z - senses.feet.z) < GoalLevel) { return {}; }
	path_wait -= dt;
	if (path_wait <= 0.0 || (to - path_goal).length() > GoalMoved)
	{
		path_wait = PathInterval;
		path_goal = to;
		path = grid->find_path(senses.feet, to);
	}
	while (!path.empty() && flat(path.front() - senses.feet).length() < CornerReached) { path.erase(path.begin()); }
	// 木箱の上など、歩いて出られない所に乗ったときは、行き先の方へまっすぐ降りる。
	if (path.empty()) { return grid->is_reachable(senses.feet) ? Vec3{} : flat(to - senses.feet).normalized(); }
	return flat(path.front() - senses.feet).normalized();
}

void Bot::walk(const Vec3& direction, bool sprint, BotOrders& orders) const
{
	if (direction.is_zero()) { return; }
	// キーは前後左右だけなので、向いている方角から見て、8方向のいちばん近い物を押す。
	const double angle = wrap_angle(yaw_of(direction) - orders.yaw);
	const double edge = std::sin(Pi / 8.0);
	const double ahead = std::cos(angle), right = std::sin(angle);
	orders.move.forward = ahead > edge ? 1 : ahead < -edge ? -1 : 0;
	orders.move.right = right > edge ? 1 : right < -edge ? -1 : 0;
	orders.move.sprint = sprint;
}

void Bot::turn_to(const Vec3& direction, double yaw_error, double pitch_error, double dt, BotOrders& orders) const
{
	if (direction.is_zero()) { return; }
	const double step = deg_to_rad(data->bot.turn_speed) * dt, limit = deg_to_rad(data->player.max_pitch);
	orders.yaw = turn_toward(orders.yaw, yaw_of(direction) + yaw_error, step);
	orders.pitch = std::clamp(turn_toward(orders.pitch, pitch_of(direction) + pitch_error, step), -limit, limit);
}

void Bot::check_stuck(const BotSenses& senses, double dt, BotOrders& orders)
{
	if ((orders.move.forward == 0 && orders.move.right == 0) || senses.speed > StuckSpeed)
	{
		stuck_time = 0.0;
		return;
	}
	stuck_time += dt;
	if (stuck_time >= StuckTime)
	{
		stuck_time = path_wait = 0.0;
		// 撃ち合いでは、まず相手の方へ進む。それでも動けなければ下がる。
		if (brain.state != BotBrain::State::Fight || push_left > 0.0)
		{
			const Vec3 tried = Vec3{static_cast<double>(orders.move.forward), static_cast<double>(orders.move.right), 0.0}.rotated_yaw(orders.yaw);
			back_left = BackTime;
			back_way = tried.normalized().rotated_yaw(Pi + deg_to_rad(lerp(-BackAngle, BackAngle, brain.random())));
		}
		orders.move.jump_pressed = orders.move.jump_held = true;
		goal.reset();
		if (fetching) { ammo_skip = FetchGiveUp; }
		if (brain.state == BotBrain::State::Fight) { push_left = PushTime; }
		brain.finish_search();
	}
}
} // namespace riot
