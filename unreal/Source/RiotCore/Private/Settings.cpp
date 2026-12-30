#include "RiotCore/Settings.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace riot
{
namespace
{
struct Binder
{
	const Json& source;
	std::string where;
	std::vector<std::string>& errors;

	void fail(const std::string& key, const char* reason) { errors.push_back(where + "." + key + ": " + reason); }

	const Json* need(const char* key, Json::Type type)
	{
		const Json* value = source.find(key);
		if (!value)
		{
			fail(key, "項目がない");
			return nullptr;
		}
		if (value->type != type)
		{
			fail(key, "型が違う");
			return nullptr;
		}
		return value;
	}

	void bind(const char* key, double& out)
	{
		if (const Json* value = need(key, Json::Type::Number))
		{
			out = value->number;
		}
	}

	void bind(const char* key, int& out)
	{
		if (const Json* value = need(key, Json::Type::Number))
		{
			if (value->number != std::floor(value->number) || std::abs(value->number) > 1e9)
			{
				fail(key, "整数でない");
				return;
			}
			out = static_cast<int>(value->number);
		}
	}

	void bind(const char* key, bool& out)
	{
		if (const Json* value = need(key, Json::Type::Bool))
		{
			out = value->boolean;
		}
	}

	void bind(const char* key, std::string& out)
	{
		if (const Json* value = need(key, Json::Type::String))
		{
			out = value->string;
		}
	}

	void bind(const char* key, std::vector<double>& out)
	{
		if (const Json* value = need(key, Json::Type::Array))
		{
			for (const Json& item : value->array)
			{
				if (item.type != Json::Type::Number)
				{
					fail(key, "数値の並びでない");
					return;
				}
				out.push_back(item.number);
			}
		}
	}

	void bind(const char* key, std::vector<std::string>& out)
	{
		if (const Json* value = need(key, Json::Type::Array))
		{
			for (const Json& item : value->array)
			{
				if (item.type != Json::Type::String)
				{
					fail(key, "名前の並びでない");
					return;
				}
				out.push_back(item.string);
			}
		}
	}

	void reject_unknown(const std::vector<std::string>& known)
	{
		for (const auto& item : source.object)
		{
			if (std::find(known.begin(), known.end(), item.first) == known.end())
			{
				fail(item.first, "知らない項目");
			}
		}
	}
};

#define RIOT_BIND(type, name) binder.bind(#name, out.name);
#define RIOT_NAME(type, name) #name,
#define RIOT_READER(Struct, FIELDS) \
	void read(const Json& source, const std::string& where, Struct& out, std::vector<std::string>& errors) \
	{ \
		Binder binder{source, where, errors}; \
		FIELDS(RIOT_BIND) \
		binder.reject_unknown({FIELDS(RIOT_NAME)}); \
	}
RIOT_READER(PlayerSettings, RIOT_PLAYER_FIELDS)
RIOT_READER(WeaponSettings, RIOT_WEAPON_FIELDS)
RIOT_READER(AbilitySettings, RIOT_ABILITY_FIELDS)
RIOT_READER(AbilityExtra, RIOT_ABILITY_EXTRA_FIELDS)
RIOT_READER(ClassSettings, RIOT_CLASS_FIELDS)
RIOT_READER(CharacterSettings, RIOT_CHARACTER_FIELDS)
RIOT_READER(VersusSettings, RIOT_VERSUS_FIELDS)
RIOT_READER(FistSettings, RIOT_FIST_FIELDS)
RIOT_READER(BotSettings, RIOT_BOT_FIELDS)
RIOT_READER(NetSettings, RIOT_NET_FIELDS)
RIOT_READER(ProjectileSettings, RIOT_PROJECTILE_FIELDS)
RIOT_READER(ThrowSettings, RIOT_THROW_FIELDS)
RIOT_READER(MusicSettings, RIOT_MUSIC_FIELDS)
RIOT_READER(TriggerSettings, RIOT_TRIGGER_FIELDS)
RIOT_READER(FootstepSettings, RIOT_FOOTSTEP_FIELDS)
RIOT_READER(SwaySettings, RIOT_SWAY_FIELDS)
RIOT_READER(GunMotionSettings, RIOT_GUN_MOTION_FIELDS)
#undef RIOT_READER
#undef RIOT_NAME
#undef RIOT_BIND

template <class T>
void read_all(const Json& source, const std::string& where, std::map<std::string, T>& out, std::vector<std::string>& errors)
{
	for (const auto& item : source.object)
	{
		read(item.second, where + "." + item.first, out[item.first], errors);
	}
}

template <class T>
void need_reference(const std::map<std::string, T>& all, const std::string& name, const std::string& where, std::vector<std::string>& errors)
{
	if (all.count(name) == 0)
	{
		errors.push_back(where + ": 「" + name + "」がない");
	}
}

void need_size(const std::vector<double>& list, size_t size, const std::string& where, std::vector<std::string>& errors)
{
	if (list.size() != size) { errors.push_back(where + ": 数値を " + std::to_string(size) + " 個並べる"); }
}
} // namespace

std::map<std::string, std::string> ability_text_values(const AbilitySettings& ability)
{
	// 小数点以下が 0 なら整数で、それ以外は小数1桁で書く。
	const auto text = [](double value) {
		char out[32];
		std::snprintf(out, sizeof(out), std::abs(value - std::round(value)) < 1e-6 ? "%.0f" : "%.1f", value);
		return std::string(out);
	};
	return {{"distance", text(ability.dash_distance)}, {"damage", text(ability.hit_damage)}, {"duration", text(ability.duration)},
		{"speed_up", text(std::round((ability.speed_multiplier - 1.0) * 100.0))}, {"reload", text(std::round(ability.reload_time_multiplier * 100.0))},
		{"guard", text(std::round((1.0 - ability.damage_taken_multiplier) * 100.0))}, {"radius", text(ability.reveal_radius)},
		{"melee", text(ability.melee_damage_multiplier)}, {"reach", text(ability.melee_range_multiplier)}, {"heal", text(ability.heal_amount)},
		{"per_second", text(ability.heal_per_second)}, {"time", text(ability.deploy_time)}, {"health", text(ability.deploy_health)},
		{"shock", text(ability.extra.shock_radius)}, {"shock_damage", text(ability.extra.shock_damage)}, {"silence", text(ability.extra.shock_silence)},
		{"field", text(ability.extra.field_radius)}, {"field_damage", text(ability.extra.field_interval > 0.0 ? ability.extra.field_damage / ability.extra.field_interval : 0.0)},
		{"slow", text(std::round((1.0 - ability.extra.slow_scale) * 100.0))}, {"slow_time", text(ability.extra.slow_time)}, {"cloak", text(ability.extra.cloak_distance)},
		{"rate", text(std::round((ability.extra.fire_rate_multiplier - 1.0) * 100.0))}};
}

std::string data_fingerprint(const std::map<std::string, std::string>& files)
{
	// FNV-1a。改行の書き方 (CR) の違いは、中身の違いに数えない。
	uint64_t hash = 14695981039346656037ull;
	const auto add = [&hash](const std::string& bytes) {
		for (const char letter : bytes)
		{
			if (letter != '\r') { hash = (hash ^ static_cast<unsigned char>(letter)) * 1099511628211ull; }
		}
		hash = (hash ^ 0xff) * 1099511628211ull;
	};
	for (const auto& [name, bytes] : files)
	{
		add(name);
		add(bytes);
	}
	char out[17];
	std::snprintf(out, sizeof(out), "%016llx", static_cast<unsigned long long>(hash));
	return out;
}

const std::vector<std::string>& game_data_files()
{
	static const std::vector<std::string> Files = {
		"player.json", "versus.json", "fists.json", "bot.json", "net.json", "music.json", "gun_motion.json", "weapons.json", "characters.json", "abilities.json", "projectiles.json", "gun_triggers.json", "footsteps.json", "classes.json", "ability_effects.json"};
	return Files;
}

GameData load_game_data(const std::map<std::string, std::string>& files, std::vector<std::string>& errors)
{
	std::map<std::string, Json> parsed;
	for (const std::string& name : game_data_files())
	{
		const auto file = files.find(name);
		std::string error;
		if (file == files.end())
		{
			errors.push_back(name + ": ファイルがない");
		}
		else if (!Json::parse(file->second, parsed[name], error))
		{
			errors.push_back(name + ": " + error);
		}
		else if (parsed[name].type != Json::Type::Object)
		{
			errors.push_back(name + ": 一番外側は { } にする");
		}
	}
	GameData data;
	if (!errors.empty())
	{
		return data;
	}

	read(parsed["player.json"], "player", data.player, errors);
	read(parsed["versus.json"], "versus", data.versus, errors);
	read(parsed["fists.json"], "fists", data.fists, errors);
	read(parsed["bot.json"], "bot", data.bot, errors);
	read(parsed["net.json"], "net", data.net, errors);
	read(parsed["music.json"], "music", data.music, errors);
	Binder motion{parsed["gun_motion.json"], "gun_motion", errors};
	const Json* sway = motion.need("sway", Json::Type::Object);
	const Json* guns = motion.need("guns", Json::Type::Object);
	motion.reject_unknown({"sway", "guns"});
	if (sway) { read(*sway, "gun_motion.sway", data.sway, errors); }
	if (guns) { read_all(*guns, "gun_motion.guns", data.gun_motion, errors); }
	need_size(data.sway.run_pose, 6, "gun_motion.sway.run_pose", errors);
	need_size(data.sway.slide_pose, 6, "gun_motion.sway.slide_pose", errors);
	for (const auto& [name, gun] : data.gun_motion)
	{
		const std::string where = "gun_motion.guns." + name + ".";
		need_size(gun.mag_grip, 3, where + "mag_grip", errors);
		need_size(gun.mag_pull, 3, where + "mag_pull", errors);
		need_size(gun.bolt_grip, 3, where + "bolt_grip", errors);
		if (!gun.bolt_turn.empty()) { need_size(gun.bolt_turn, 3, where + "bolt_turn", errors); }
		need_size(gun.reload_pose, 6, where + "reload_pose", errors);
		need_size(gun.rack_pose, 6, where + "rack_pose", errors);
		if (gun.weight <= 0.0) { errors.push_back(where + "weight: 0 より大きくする"); }
	}
	read_all(parsed["weapons.json"], "weapons", data.weapons, errors);
	read_all(parsed["characters.json"], "characters", data.characters, errors);
	read_all(parsed["abilities.json"], "abilities", data.abilities, errors);

	std::map<std::string, AbilityExtra> extras;
	read_all(parsed["ability_effects.json"], "ability_effects", extras, errors);
	for (const auto& [name, extra] : extras)
	{
		// 技とキャラクターの名前の書き間違いは、単体テスト (Data_Classes) が見つける。
		if (const auto found = data.abilities.find(name); found != data.abilities.end()) { found->second.extra = extra; }
	}
	std::map<std::string, ClassSettings> classes;
	Binder roles{parsed["classes.json"], "classes", errors};
	std::vector<std::string> order;
	roles.bind("order", order);
	const Json* role_list = roles.need("classes", Json::Type::Object);
	roles.reject_unknown({"order", "classes"});
	if (role_list) { read_all(*role_list, "classes.classes", classes, errors); }
	for (const std::string& name : order)
	{
		need_reference(classes, name, "classes.order", errors);
		data.classes.push_back(classes[name]);
		for (const std::string& member : classes[name].members)
		{
			if (const auto found = data.characters.find(member); found != data.characters.end()) { found->second.role = classes[name]; }
		}
	}

	Binder flying{parsed["projectiles.json"], "projectiles", errors};
	const Json* rules = flying.need("rules", Json::Type::Object);
	const Json* launchers = flying.need("guns", Json::Type::Object);
	const Json* projectiles = flying.need("projectiles", Json::Type::Object);
	flying.reject_unknown({"rules", "guns", "projectiles"});
	if (rules) { read(*rules, "projectiles.rules", data.throwing, errors); }
	if (projectiles) { read_all(*projectiles, "projectiles.projectiles", data.projectiles, errors); }
	if (launchers)
	{
		for (const auto& [gun, projectile] : launchers->object)
		{
			need_reference(data.projectiles, projectile.string, "projectiles.guns." + gun, errors);
			// 銃の名前の書き間違いは、単体テスト (Data_Projectiles) が見つける。
			if (const auto found = data.weapons.find(gun); found != data.weapons.end()) { found->second.projectile = projectile.string; }
		}
	}
	std::map<std::string, TriggerSettings> triggers;
	read_all(parsed["gun_triggers.json"], "gun_triggers", triggers, errors);
	for (const auto& [gun, trigger] : triggers)
	{
		// 銃の名前の書き間違いは、単体テスト (Data_Triggers) が見つける。
		if (const auto found = data.weapons.find(gun); found != data.weapons.end()) { found->second.trigger = trigger; }
	}
	read(parsed["footsteps.json"], "footsteps", data.footsteps, errors);
	if (data.footsteps.surfaces.empty()) { errors.push_back("footsteps.surfaces: 1つ以上書く"); }
	for (const std::string& name : data.throwing.throwables) { need_reference(data.projectiles, name, "projectiles.rules.throwables", errors); }
	if (std::find(data.throwing.throwables.begin(), data.throwing.throwables.end(), data.throwing.start) == data.throwing.throwables.end()) { errors.push_back("projectiles.rules.start: throwables にない"); }

	for (const std::string& name : data.versus.weapons)
	{
		need_reference(data.weapons, name, "versus.weapons", errors);
		need_reference(data.gun_motion, name, "gun_motion.guns", errors);
	}
	for (const std::string& name : data.versus.characters)
	{
		need_reference(data.characters, name, "versus.characters", errors);
	}
	for (const auto& item : data.characters)
	{
		need_reference(data.abilities, item.second.skill, "characters." + item.first + ".skill", errors);
		need_reference(data.abilities, item.second.ult, "characters." + item.first + ".ult", errors);
	}
	return data;
}
} // namespace riot
