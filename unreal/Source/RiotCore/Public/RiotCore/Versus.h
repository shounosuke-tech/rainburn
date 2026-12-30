#pragma once
#include "CoreApi.h"
#include "Settings.h"
#include "Vec3.h"
#include <array>
#include <vector>

// 対戦の決まり、自然回復、スキルと ULT。
namespace riot
{
// 個人戦の得点、時間、順位。参加者は 0 からの番号で区別する。
class RIOTCORE_API VersusRules
{
public:
	explicit VersusRules(const VersusSettings& versus) : time_left(versus.time_limit), score_limit(versus.score_limit) {}

	double time_left;
	bool finished = false;

	int add_player();
	int score(int id) const { return scores[static_cast<size_t>(id)]; }
	// 試合が終わったら true。
	bool advance(double dt);
	// killer が負 (誰でもない) か victim 自身なら、victim を -1 点にする。
	void on_kill(int killer, int victim);
	// 得点の高い順。同点なら番号の小さい順。
	std::vector<int> ranking() const;
	// 1 から。同点なら同じ順位。
	int rank_of(int id) const;

private:
	int score_limit;
	std::vector<int> scores;
};

// いちばん近い他の人までの距離が、最も遠い復活地点の番号。誰もいなければ -1 (呼ぶ側が無作為に選ぶ)。
RIOTCORE_API int choose_spawn(const std::vector<Vec3>& spawns, const std::vector<Vec3>& others);

class RIOTCORE_API HealthRegen
{
public:
	HealthRegen(const VersusSettings& versus, const CharacterSettings& character);
	// ダメージを受けた、または生き返った。回復を待ち直す。
	void reset() { calm = carry = 0.0; }
	// 今回戻す体力。満タンなら 0。
	int advance(double dt, int health, int max_health);

private:
	double delay;
	double rate;
	double calm = 0.0;
	double carry = 0.0;
};

enum class AbilitySlot { Skill, Ult };
// abilities.json の deploy と bot_use の値
enum class Deploy { None, Wall, Turret };
enum class BotUse { Fight, CloseIn, LowHealth, FightLowHealth, Calm };

// スキルは使うと cooldown の間使えない。ULT は時間と与えたダメージでたまり、効果が続く間はたまらない。
class RIOTCORE_API AbilityState
{
public:
	// cooldown_multiplier はクラスの特性。スキルの待ち時間に掛ける。
	AbilityState(const AbilitySettings& skill_settings, const AbilitySettings& ult_settings, double cooldown_multiplier = 1.0) : skill(&skill_settings), ult(&ult_settings), cooldown_scale(cooldown_multiplier) {}

	double skill_left = 0.0;
	double ult_charge = 0.0;
	// 使った回数。通信で、サーバーと手元のどちらが新しいかを比べる
	int skill_uses = 0;
	int ult_uses = 0;
	// 電磁グレネードで技を使えない残り (秒)
	double silence_left = 0.0;

	bool is_silenced() const { return silence_left > 0.0; }
	void silence(double seconds) { silence_left = std::max(silence_left, seconds); }
	// 相手の技や床で足が遅くなっている残り (秒) と、速さの倍率
	double slow_left = 0.0;
	double slow_scale = 1.0;
	bool is_slowed() const { return slow_left > 0.0; }
	// 遅い床の上では何度も呼ばれる。残りが半分を切るまで延ばさず、部屋と参加者の食い違いを減らす。
	void slow(double seconds, double scale);
	// 妨害と遅さを消す (生き返ったとき)。
	void clear_ailments() { silence_left = slow_left = 0.0; }
	double skill_cooldown() const { return skill->cooldown * cooldown_scale; }
	const AbilitySettings& settings(AbilitySlot slot) const { return slot == AbilitySlot::Skill ? *skill : *ult; }
	double time_left(AbilitySlot slot) const { return effect_left[static_cast<size_t>(slot)]; }

	// alive が false なら、ULT は時間ではたまらない。
	void advance(double dt, bool alive);
	void add_damage(double amount);
	bool can_use(AbilitySlot slot) const;
	// 使えなければ nullptr。
	const AbilitySettings* use(AbilitySlot slot);
	bool is_active(AbilitySlot slot) const { return effect_left[static_cast<size_t>(slot)] > 0.0; }
	// 倒れたとき。クールダウンとたまった分は残る。
	void end_effects() { effect_left = {0.0, 0.0}; }
	// 姿を消す技の残り。撃つ、投げる、殴ると解ける。
	void end_cloak();
	// 姿が見える距離 (m)。0 なら消えていない。
	double cloak_distance() const;
	bool xray() const;
	double fire_rate_multiplier() const;
	bool endless_ammo() const;

	double speed_multiplier() const;
	double reload_time_multiplier() const;
	double damage_taken_multiplier() const;
	double heal_per_second() const;
	// 続く回復で、今回戻す体力。
	int heal_over_time(double dt);
	// 装甲などを掛けた、受けるダメージ。最低 1。
	int reduce_damage(int amount) const;
	// 0 なら映さない、負ならマップ全体。
	double reveal_radius() const;
	// 刀の効果が続いていれば、その技。なければ nullptr。
	const AbilitySettings* blade() const;

	// 通信。Combat::serialize と同じ形。
	template <class Archive> void serialize(Archive& ar)
	{
		for (double* item : {&skill_left, &ult_charge, &silence_left, &slow_left, &slow_scale, &effect_left[0], &effect_left[1]}) { ar.value(*item); }
		for (int* item : {&skill_uses, &ult_uses}) { ar.value(*item); }
	}

private:
	std::vector<const AbilitySettings*> active() const;

	const AbilitySettings* skill;
	const AbilitySettings* ult;
	std::array<double, 2> effect_left{0.0, 0.0};
	double heal_carry = 0.0;
	double cooldown_scale = 1.0;
};
} // namespace riot
