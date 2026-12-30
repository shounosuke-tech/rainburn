#include "Test.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

namespace test
{
namespace
{
struct Case { const char* name; Body body; };
std::vector<Case>& cases() { static std::vector<Case> list; return list; }
int checks = 0;
int failures = 0;
int failures_in_case = 0;

riot::GameData load(const std::string& folder)
{
	std::map<std::string, std::string> files;
	// 音楽、手元の動き、飛ぶ弾の数値は Godot 版の凍結より後にできたので、正解のフォルダにはない。
	for (const std::string& name : riot::game_data_files()) { files[name] = read_file((name == "music.json" || name == "gun_motion.json" || name == "projectiles.json" || name == "gun_triggers.json" || name == "footsteps.json" || name == "classes.json" || name == "ability_effects.json" ? "Content/Data/" : folder) + name); }
	std::vector<std::string> errors;
	riot::GameData data = riot::load_game_data(files, errors);
	for (const std::string& error : errors) { fail(folder.c_str(), 0, error); }
	return data;
}
} // namespace

Register::Register(const char* name, Body body) { cases().push_back({name, body}); }
void count_check() { ++checks; }

void fail(const char* file, int line, const std::string& message)
{
	++failures;
	// 1つのテストで大量に出さない。最初の数件で原因は分かる。
	if (++failures_in_case <= 5) { std::printf("  %s(%d): %s\n", file, line, message.c_str()); }
}

std::string read_file(const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream content;
	content << file.rdbuf();
	if (!file) { fail(path.c_str(), 0, "読めない"); }
	return content.str();
}

riot::Json read_json(const std::string& path)
{
	riot::Json out;
	std::string error;
	if (!riot::Json::parse(read_file(path), out, error)) { fail(path.c_str(), 0, error); }
	return out;
}

const riot::GameData& golden_data() { static const riot::GameData data = load("Tests/golden/data/"); return data; }
const riot::GameData& live_data() { static const riot::GameData data = load("Content/Data/"); return data; }
riot::Vec3 vec(const riot::Json& v) { return {v.at(0).number, v.at(1).number, v.at(2).number}; }
bool near_vec(const riot::Vec3& a, const riot::Vec3& b, double tolerance) { return (a - b).length() <= tolerance; }
std::string text(const riot::Vec3& v) { return "(" + std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z) + ")"; }
} // namespace test

// 引数を渡すと、名前にその文字を含むテストだけを実行する。
int main(int argc, char** argv)
{
	const std::string filter = argc > 1 ? argv[1] : "";
	int ran = 0;
	for (const test::Case& item : test::cases())
	{
		if (std::string(item.name).find(filter) == std::string::npos) { continue; }
		++ran;
		test::failures_in_case = 0;
		item.body();
		std::printf("%s %s\n", test::failures_in_case ? "FAIL" : "OK  ", item.name);
	}
	std::printf("%d tests, %d checks, %d failures\n", ran, test::checks, test::failures);
	// 絞り込みの書き間違いで 0 件になったときも失敗にする。
	return ran == 0 || test::failures > 0 ? 1 : 0;
}
