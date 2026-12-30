#pragma once
#include "CoreApi.h"
#include "Settings.h"

namespace riot
{
enum class FireResult { None, Fired, Empty };

// 残弾、予備、連射の間隔、リロード、熱、刃の回転を数える。settings はこの物より長く生きること。
class RIOTCORE_API WeaponState
{
public:
	explicit WeaponState(const WeaponSettings& weapon);

	int ammo = 0;
	int reserve = 0;
	double reload_left = 0.0;
	// これまでに撃った数。散り方の乱数の種に使い、サーバーとクライアントで同じ散り方にする
	int shots_fired = 0;
	double heat = 0.0;
	bool overheated = false;
	double spin = 0.0;
	// 溜めた時間 (秒)。0 なら溜めていない
	double charge = 0.0;
	// 技の効果。毎回の更新の前に Combat が入れるので、通信では送らない
	double fire_scale = 1.0;
	bool endless = false;

	bool is_reloading() const { return reload_left > 0.0; }
	double reload_progress() const { return is_reloading() ? 1.0 - reload_left / reload_total : 0.0; }
	// 上限を超える分は足さない。実際に足した数を返す。
	int add_reserve(int amount);
	// クリックを fire_buffer_time の間だけ覚えておく。
	void request_fire() { buffer_left = settings->fire_buffer_time; }
	// 次に撃てるまでを、少なくとも seconds 秒にする (持ち替えた直後など)。
	void delay(double seconds);
	void cancel_reload() { reload_left = 0.0; burst_left = 0; }
	double charge_share() const { return settings->uses_charge() ? charge / settings->trigger.charge_time : 0.0; }
	// 弾倉と予備を満たす。
	void fill();
	bool start_reload(double time_multiplier = 1.0);
	// 時間を進め、この瞬間に撃ったかを返す。held は連射の銃で押しっぱなしのときだけ true。
	// リロードが終わった瞬間を知りたいときは reload_finished を渡す (終わったら true が入る)。
	FireResult advance(double dt, bool held = false, bool* reload_finished = nullptr);
	double fire_rate() const;
	// 通信で送る、撃つ計算に要るすべての値。項目を足したらここにも足す。
	template <class Archive> void serialize(Archive& ar)
	{
		for (int* item : {&ammo, &reserve, &shots_fired}) { ar.value(*item); }
		for (double* item : {&reload_left, &reload_total, &cooldown, &buffer_left}) { ar.value(*item); }
		if (settings->uses_heat())
		{
			ar.value(heat);
			ar.value(overheated);
			ar.value(since_shot);
		}
		if (settings->uses_spin()) { ar.value(spin); }
		if (settings->uses_burst()) { ar.value(burst_left); }
		if (settings->uses_charge()) { ar.value(charge); }
	}
	const WeaponSettings& get_settings() const { return *settings; }

private:
	void advance_spin(double dt, bool held);
	void advance_heat(double dt);
	void add_heat();

	const WeaponSettings* settings;
	double cooldown = 0.0;
	double buffer_left = -1.0;
	double reload_total = 1.0;
	double since_shot = 0.0;
	// 1回の引き金で、まだ出ていない数
	int burst_left = 0;
};
} // namespace riot
