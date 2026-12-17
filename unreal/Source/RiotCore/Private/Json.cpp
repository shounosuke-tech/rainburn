#include "RiotCore/Json.h"
#include <cstdlib>

namespace riot
{
namespace
{
const Json Empty;
constexpr int MaxDepth = 64;

struct Reader
{
	std::string_view text;
	size_t at = 0;
	std::string error;

	bool fail(const char* reason)
	{
		if (error.empty())
		{
			error = std::string(reason) + " (" + std::to_string(at) + " バイト目)";
		}
		return false;
	}

	void skip()
	{
		while (at < text.size() && (text[at] == ' ' || text[at] == '\t' || text[at] == '\n' || text[at] == '\r'))
		{
			++at;
		}
	}

	bool take(char c)
	{
		skip();
		if (at < text.size() && text[at] == c)
		{
			++at;
			return true;
		}
		return false;
	}

	bool word(std::string_view expected)
	{
		if (text.substr(at, expected.size()) != expected)
		{
			return fail("知らない語");
		}
		at += expected.size();
		return true;
	}

	bool read_string(std::string& out)
	{
		if (!take('"'))
		{
			return fail("文字列が必要");
		}
		while (at < text.size() && text[at] != '"')
		{
			char c = text[at++];
			if (c == '\\')
			{
				if (at >= text.size())
				{
					break;
				}
				c = text[at++];
				switch (c)
				{
				case 'n': c = '\n'; break;
				case 't': c = '\t'; break;
				case '"': case '\\': case '/': break;
				default: return fail("使えないエスケープ (日本語は UTF-8 のまま書く)");
				}
			}
			out.push_back(c);
		}
		return at < text.size() ? (++at, true) : fail("文字列が閉じていない");
	}

	bool read(Json& out, int depth)
	{
		if (depth > MaxDepth)
		{
			return fail("入れ子が深すぎる");
		}
		skip();
		if (at >= text.size())
		{
			return fail("途中で終わっている");
		}
		switch (text[at])
		{
		case '{':
			out.type = Json::Type::Object;
			++at;
			if (take('}'))
			{
				return true;
			}
			do
			{
				std::string key;
				if (!read_string(key) || (!take(':') && !fail("':' が必要")))
				{
					return false;
				}
				if (out.object.count(key) != 0)
				{
					return fail("同じキーが2つある");
				}
				if (!read(out.object[key], depth + 1))
				{
					return false;
				}
			} while (take(','));
			return take('}') || fail("'}' が必要");
		case '[':
			out.type = Json::Type::Array;
			++at;
			if (take(']'))
			{
				return true;
			}
			do
			{
				out.array.emplace_back();
				if (!read(out.array.back(), depth + 1))
				{
					return false;
				}
			} while (take(','));
			return take(']') || fail("']' が必要");
		case '"':
			out.type = Json::Type::String;
			return read_string(out.string);
		case 't':
			out.type = Json::Type::Bool;
			out.boolean = true;
			return word("true");
		case 'f':
			out.type = Json::Type::Bool;
			return word("false");
		case 'n':
			return word("null");
		default:
		{
			const std::string digits(text.substr(at, 40));
			char* end = nullptr;
			out.type = Json::Type::Number;
			out.number = std::strtod(digits.c_str(), &end);
			if (end == digits.c_str())
			{
				return fail("値が必要");
			}
			at += static_cast<size_t>(end - digits.c_str());
			return true;
		}
		}
	}
};
} // namespace

bool Json::parse(std::string_view text, Json& out, std::string& error)
{
	// メモ帳などが付ける BOM は読み飛ばす。
	if (text.substr(0, 3) == "\xEF\xBB\xBF")
	{
		text.remove_prefix(3);
	}
	Reader reader{text};
	out = Json{};
	bool ok = reader.read(out, 0);
	reader.skip();
	if (ok && reader.at != text.size())
	{
		ok = reader.fail("余分な文字がある");
	}
	error = reader.error;
	return ok;
}

const Json* Json::find(const std::string& key) const
{
	const auto found = object.find(key);
	return found == object.end() ? nullptr : &found->second;
}

const Json& Json::operator[](const std::string& key) const
{
	const Json* found = find(key);
	return found ? *found : Empty;
}

const Json& Json::operator[](size_t index) const
{
	return index < array.size() ? array[index] : Empty;
}
} // namespace riot
