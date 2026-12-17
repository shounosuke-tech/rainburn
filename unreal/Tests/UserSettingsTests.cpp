// 遊ぶ人の設定と、画面の文章。
#include "RiotCore/UserSettings.h"
#include "Test.h"
#include <set>

using namespace riot;
using namespace test;

TEST(User_BindSwaps)
{
	UserSettings user;
	CHECK(user.bind("jump", "E").empty() && user.key_of("jump") == "E");
	// 使っているキーを選ぶと、2つを入れ替える。
	CHECK(user.bind("reload", "F") == "interact");
	CHECK(user.key_of("reload") == "F" && user.key_of("interact") == "R");
	// 同じキーを選び直しても、何も変わらない。
	CHECK(user.bind("reload", "F").empty() && user.key_of("reload") == "F");
	// Esc とホイールは、決めた操作にしか使えない。
	CHECK(user.bind("jump", "Escape").empty() && user.bind("jump", "MouseScrollUp").empty() && user.key_of("jump") == "E");
	CHECK(user.bind("jump_alt", "MouseScrollUp").empty() && user.key_of("jump_alt") == "MouseScrollUp");
	// ホイールを渡せない相手は、割り当てなしになる。
	CHECK(user.bind("jump_alt", "Q") == "skill" && user.key_of("skill").empty());
	CHECK(user.bind("nothing", "Q").empty() && user.keys.count("nothing") == 0);
	user.mouse_scale = 2.0;
	user.character = "medic";
	user.reset_controls();
	CHECK(user.key_of("skill") == "Q" && user.key_of("jump_alt").empty() && user.mouse_scale == 1.0 && user.character == "medic");
}

TEST(User_DefaultsAreUnique)
{
	std::set<std::string> used;
	for (const UserSettings::Action& action : UserSettings::actions())
	{
		const std::string key = action.default_key;
		CHECK_MSG(key.empty() ? action.wheel : UserSettings::can_bind(action.name, key) && used.insert(key).second, action.name);
	}
}

TEST(User_SaveAndLoad)
{
	UserSettings user;
	user.bind("jump_alt", "MouseScrollDown");
	user.bind("reload", "F");
	user.mouse_scale = UserSettings::snap_scale(0.72);
	user.ads_mouse_scale = UserSettings::snap_scale(9.0);
	user.sound_volume = UserSettings::snap_volume(-1.0);
	user.music_volume = UserSettings::snap_volume(0.34);
	user.left_handed = true;
	user.language = "en";
	user.character = "viper";
	user.map = "arena";
	user.bots = 3;
	const UserSettings back = UserSettings::from_json(user.to_json());
	CHECK(back.keys == user.keys);
	CHECK_NEAR(back.mouse_scale, 0.7, 1e-9);
	CHECK_NEAR(back.ads_mouse_scale, 3.0, 1e-9);
	CHECK_NEAR(back.sound_volume, 0.0, 1e-9);
	CHECK_NEAR(back.music_volume, 0.3, 1e-9);
	CHECK(back.left_handed && back.language == "en" && back.character == "viper" && back.map == "arena" && back.bots == 3);
	// 壊れていても、読める所だけ使う。
	const UserSettings broken = UserSettings::from_json(R"({"bots": 99, "language": "xx", "mouse_scale": "fast", "keys": {"jump": "MouseScrollUp", "skill": 3, "reload": "T"}})");
	CHECK(broken.bots == 7 && broken.language.empty() && broken.mouse_scale == 1.0);
	CHECK(broken.key_of("jump") == "SpaceBar" && broken.key_of("skill") == "Q" && broken.key_of("reload") == "T");
	CHECK(UserSettings::from_json("{ broken").keys == UserSettings().keys);
}

TEST(Data_Fingerprint)
{
	const std::string one = data_fingerprint({{"a", "1\n2"}, {"b", "3"}});
	CHECK(one.size() == 16 && one == data_fingerprint({{"a", "1\r\n2"}, {"b", "3"}}));
	CHECK(one != data_fingerprint({{"a", "1\n2"}, {"b", "4"}}) && one != data_fingerprint({{"a", "1\n23"}, {"b", ""}}));
}

namespace
{
// "キー","文" の並び。文の中の "" は " を表す。
std::map<std::string, std::string> read_texts(const std::string& path)
{
	const std::string file = read_file(path);
	std::map<std::string, std::string> found;
	std::vector<std::string> row(1);
	bool inside = false;
	for (size_t i = 0; i < file.size(); ++i)
	{
		const char letter = file[i];
		if (letter == '"' && inside && i + 1 < file.size() && file[i + 1] == '"') { row.back() += file[++i]; }
		else if (letter == '"') { inside = !inside; }
		else if (inside) { row.back() += letter; }
		else if (letter == ',') { row.emplace_back(); }
		else if (letter == '\n')
		{
			if (row.size() == 2) { CHECK_MSG(found.emplace(row[0], row[1]).second, path + ": 同じキーが2つある: " + row[0]); }
			else { CHECK_MSG(row.size() == 1 && row[0].empty(), path + ": 2列でない行: " + row[0]); }
			row.assign(1, "");
		}
	}
	return found;
}

std::set<std::string> holes(const std::string& sentence)
{
	std::set<std::string> found;
	for (size_t at = sentence.find('{'); at != std::string::npos; at = sentence.find('{', at + 1)) { found.insert(sentence.substr(at, sentence.find('}', at) - at)); }
	return found;
}
} // namespace

TEST(Text_LanguagesMatch)
{
	const auto ja = read_texts("Content/Data/text/ui_ja.csv"), en = read_texts("Content/Data/text/ui_en.csv");
	CHECK(ja.size() > 100);
	for (const auto& [key, sentence] : ja)
	{
		const auto other = en.find(key);
		CHECK_MSG(other != en.end() && !other->second.empty(), "英語がない: " + key);
		if (other != en.end()) { CHECK_MSG(holes(sentence) == holes(other->second), "{ } の中が違う: " + key); }
	}
	for (const auto& [key, sentence] : en)
	{
		CHECK_MSG(ja.count(key) == 1, "日本語がない: " + key);
		for (const char letter : sentence) { CHECK_MSG(static_cast<unsigned char>(letter) < 0x80, "英語に全角の字: " + key); }
	}
	// 数値ファイルが指す文章がそろっている。
	const GameData& data = live_data();
	const auto need = [&ja](const std::string& key) { CHECK_MSG(ja.count(key) == 1, "文章がない: " + key); };
	for (const auto& [name, gun] : data.weapons) { need(gun.name_key); }
	for (const auto& [name, person] : data.characters) { need(person.name_key); need(person.role_key); }
	for (const std::string& map : data.versus.maps)
	{
		std::string key = "MAP_";
		for (const char letter : map) { key += static_cast<char>(letter >= 'a' && letter <= 'z' ? letter - 32 : letter); }
		need(key);
	}
	for (const UserSettings::Action& action : UserSettings::actions())
	{
		std::string key = "ACTION_";
		for (const char* letter = action.name; *letter; ++letter) { key += static_cast<char>(*letter >= 'a' && *letter <= 'z' ? *letter - 32 : *letter); }
		need(key);
	}
	for (const auto& [name, ability] : data.abilities)
	{
		need(ability.name_key);
		need(ability.description_key);
		const auto values = ability_text_values(ability);
		for (const std::string& hole : holes(ja.at(ability.description_key))) { CHECK_MSG(values.count(hole.substr(1)) == 1, ability.description_key + ": 入れる値がない " + hole); }
	}
}
