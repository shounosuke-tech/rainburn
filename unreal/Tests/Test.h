#pragma once
// 単体テストの最小の仕組み。TEST で書き、CHECK と CHECK_NEAR で確かめる。
#include "RiotCore/Json.h"
#include "RiotCore/Settings.h"
#include "RiotCore/Vec3.h"
#include <string>

namespace test
{
using Body = void (*)();
struct Register { Register(const char* name, Body body); };
void fail(const char* file, int line, const std::string& message);
void count_check();

// unreal/ からの相対パス。
std::string read_file(const std::string& path);
riot::Json read_json(const std::string& path);
// Godot から書き出した時点の数値。移植の照合にだけ使い、調整しても変わらない。
const riot::GameData& golden_data();
// 今の数値 (Content/Data)。
const riot::GameData& live_data();

riot::Vec3 vec(const riot::Json& value);
bool near_vec(const riot::Vec3& a, const riot::Vec3& b, double tolerance);
std::string text(const riot::Vec3& v);
} // namespace test

#define TEST(name) \
	static void name(); \
	static const test::Register register_##name(#name, name); \
	static void name()
#define CHECK_MSG(ok, message) \
	do { test::count_check(); if (!(ok)) { test::fail(__FILE__, __LINE__, message); } } while (false)
#define CHECK(ok) CHECK_MSG(ok, #ok)
#define CHECK_NEAR(a, b, tolerance) \
	CHECK_MSG(std::abs((a) - (b)) <= (tolerance), std::string(#a " と " #b ": ") + std::to_string(a) + " / " + std::to_string(b))
