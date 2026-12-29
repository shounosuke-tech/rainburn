#include "RiotCore/UserSettings.h"
#include "RiotCore/Json.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace riot
{
namespace
{
constexpr int MaxBots = 7;

const UserSettings::Action* find_action(const std::string& name)
{
	for (const UserSettings::Action& action : UserSettings::actions())
	{
		if (action.name == name)
		{
			return &action;
		}
	}
	return nullptr;
}

double snap(double value, double low, double high)
{
	return std::isfinite(value) ? std::clamp(std::round(value / UserSettings::Step) * UserSettings::Step, low, high) : 1.0;
}

std::string quoted(const std::string& text)
{
	std::string out = "\"";
	for (const char letter : text)
	{
		if (letter == '"' || letter == '\\') { out += '\\'; }
		if (static_cast<unsigned char>(letter) >= 0x20) { out += letter; }
	}
	return out + "\"";
}

std::string number(double value)
{
	char text[32];
	std::snprintf(text, sizeof(text), "%.1f", value);
	return text;
}
} // namespace

const std::vector<UserSettings::Action>& UserSettings::actions()
{
	static const std::vector<Action> All = {
		{"move_forward", "W", false}, {"move_forward_alt", "", true}, {"move_back", "S", false}, {"move_left", "A", false}, {"move_right", "D", false},
		{"sprint", "LeftShift", false}, {"jump", "SpaceBar", false}, {"jump_alt", "", true}, {"crouch", "LeftControl", false},
		{"shoot", "LeftMouseButton", false}, {"aim", "RightMouseButton", false}, {"reload", "R", false}, {"interact", "F", false},
		{"weapon_1", "One", false}, {"weapon_2", "Two", false}, {"holster", "Three", false}, {"throw", "G", false}, {"skill", "Q", false}, {"ult", "Z", false}};
	return All;
}

UserSettings::UserSettings() { reset_controls(); }

void UserSettings::reset_controls()
{
	for (const Action& action : actions())
	{
		keys[action.name] = action.default_key;
	}
	mouse_scale = ads_mouse_scale = sound_volume = music_volume = 1.0;
	left_handed = false;
}

const std::string& UserSettings::key_of(const std::string& action) const
{
	static const std::string None;
	const auto found = keys.find(action);
	return found == keys.end() ? None : found->second;
}

bool UserSettings::can_bind(const std::string& action, const std::string& key)
{
	const Action* wanted = find_action(action);
	if (!wanted || key.empty() || key == "Escape")
	{
		return false;
	}
	return wanted->wheel || (key != "MouseScrollUp" && key != "MouseScrollDown");
}

std::string UserSettings::bind(const std::string& action, const std::string& key)
{
	if (!can_bind(action, key))
	{
		return {};
	}
	const std::string previous = key_of(action);
	std::string swapped;
	for (auto& [other, used] : keys)
	{
		if (other != action && used == key)
		{
			// ホイールなど、渡せないキーなら、相手は割り当てなしにする。
			used = can_bind(other, previous) ? previous : std::string();
			swapped = other;
		}
	}
	keys[action] = key;
	return swapped;
}

double UserSettings::snap_scale(double value) { return snap(value, ScaleMin, ScaleMax); }
double UserSettings::snap_volume(double value) { return snap(value, 0.0, 1.0); }

std::string UserSettings::to_json() const
{
	std::string out = "{\n\t\"mouse_scale\": " + number(mouse_scale) + ",\n\t\"ads_mouse_scale\": " + number(ads_mouse_scale) + ",\n\t\"left_handed\": " + (left_handed ? "true" : "false")
		+ ",\n\t\"sound_volume\": " + number(sound_volume) + ",\n\t\"music_volume\": " + number(music_volume) + ",\n\t\"language\": " + quoted(language) + ",\n\t\"character\": " + quoted(character) + ",\n\t\"map\": " + quoted(map)
		+ ",\n\t\"bots\": " + std::to_string(bots) + ",\n\t\"keys\": {";
	const char* between = "\n";
	for (const Action& action : actions())
	{
		out += between + ("\t\t" + quoted(action.name)) + ": " + quoted(key_of(action.name));
		between = ",\n";
	}
	return out + "\n\t}\n}\n";
}

UserSettings UserSettings::from_json(std::string_view text)
{
	UserSettings out;
	Json source;
	std::string error;
	if (!Json::parse(text, source, error) || source.type != Json::Type::Object)
	{
		return out;
	}
	const auto read = [&source](const char* key, Json::Type type) {
		const Json* value = source.find(key);
		return value && value->type == type ? value : nullptr;
	};
	if (const Json* value = read("mouse_scale", Json::Type::Number)) { out.mouse_scale = snap_scale(value->number); }
	if (const Json* value = read("ads_mouse_scale", Json::Type::Number)) { out.ads_mouse_scale = snap_scale(value->number); }
	if (const Json* value = read("left_handed", Json::Type::Bool)) { out.left_handed = value->boolean; }
	if (const Json* value = read("sound_volume", Json::Type::Number)) { out.sound_volume = snap_volume(value->number); }
	if (const Json* value = read("music_volume", Json::Type::Number)) { out.music_volume = snap_volume(value->number); }
	if (const Json* value = read("language", Json::Type::String); value && (value->string == "ja" || value->string == "en")) { out.language = value->string; }
	if (const Json* value = read("character", Json::Type::String)) { out.character = value->string; }
	if (const Json* value = read("map", Json::Type::String)) { out.map = value->string; }
	if (const Json* value = read("bots", Json::Type::Number)) { out.bots = static_cast<int>(std::clamp(value->number, 0.0, static_cast<double>(MaxBots))); }
	if (const Json* value = read("keys", Json::Type::Object))
	{
		for (const Action& action : actions())
		{
			const Json* key = value->find(action.name);
			if (key && key->type == Json::Type::String && (key->string.empty() || can_bind(action.name, key->string))) { out.keys[action.name] = key->string; }
		}
		// 後から足した操作は、保存した設定にない。初期設定のキーを別の操作が使っていたら、割り当てなしにする。
		for (const Action& action : actions())
		{
			const std::string& mine = out.keys[action.name];
			if (value->find(action.name) || mine.empty()) { continue; }
			for (const auto& [other, used] : out.keys)
			{
				if (other != action.name && used == mine) { out.keys[action.name].clear(); break; }
			}
		}
	}
	return out;
}
} // namespace riot
