#pragma once
#include "CoreApi.h"
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace riot
{
// 数値ファイルを読むための最小の JSON。例外は使わない (Unreal のビルドでは無効のため)。
struct RIOTCORE_API Json
{
	enum class Type { Null, Bool, Number, String, Array, Object };

	Type type = Type::Null;
	bool boolean = false;
	double number = 0.0;
	std::string string;
	std::vector<Json> array;
	std::map<std::string, Json> object;

	// 失敗したら false を返し、error に理由を入れる。
	static bool parse(std::string_view text, Json& out, std::string& error);

	const Json* find(const std::string& key) const;
	// 無いキーや範囲外は空の値を返す。テストで使う。必須の値は bind (Settings.h) で読む。
	const Json& operator[](const std::string& key) const;
	const Json& operator[](size_t index) const;
	const Json& at(size_t index) const { return (*this)[index]; }
	size_t size() const { return array.size(); }
};
} // namespace riot
