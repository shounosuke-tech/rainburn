#pragma once
#include "CoreApi.h"
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace riot
{
// 遊ぶ人が変える設定。基本値 (Content/Data) とは別に PC へ保存し、感度などは基本値に掛ける。
// キーは Unreal のキーの名前 (LeftShift など)。空なら割り当てなし。
class RIOTCORE_API UserSettings
{
public:
	// 割り当てを変えられる操作。並びは設定画面の並び。
	struct Action
	{
		const char* name;
		const char* default_key;
		// ホイールの回転を割り当てられる (押し続けられないので、1回だけで済む操作だけ)
		bool wheel;
	};
	static const std::vector<Action>& actions();
	// 1行にまとめると、MSVC が dll の指定を2重に付けて失敗する。
	static constexpr double ScaleMin = 0.1;
	static constexpr double ScaleMax = 3.0;
	static constexpr double Step = 0.1;

	UserSettings();

	std::map<std::string, std::string> keys;
	double mouse_scale = 1.0;
	// のぞき込んでいる間だけ、さらに掛ける
	double ads_mouse_scale = 1.0;
	bool left_handed = false;
	double sound_volume = 1.0;
	double music_volume = 1.0;
	// ja か en。空なら PC の言語に合わせる
	std::string language;
	// 対戦の選び方
	std::string character = "runner";
	std::string map = "alley";
	int bots = 7;

	const std::string& key_of(const std::string& action) const;
	static bool can_bind(const std::string& action, const std::string& key);
	// 割り当てる。別の操作が同じキーを使っていたら入れ替え、その操作の名前を返す。なければ空。割り当てられないキーなら何もしない。
	std::string bind(const std::string& action, const std::string& key);
	// 操作と音だけを戻す。言語と対戦の選び方は残す。
	void reset_controls();
	// 10% 刻みと範囲に収める。
	static double snap_scale(double value);
	static double snap_volume(double value);

	std::string to_json() const;
	// 壊れた値や知らない名前は、その項目だけ初期設定のままにする。
	static UserSettings from_json(std::string_view text);
};
} // namespace riot
