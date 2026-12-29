#pragma once
#include "Combat.h"
#include "MoveState.h"
#include "NavGrid.h"
#include <functional>

// ボット。人と同じ体を、人と同じ入力だけで動かす。ここは見た物から入力を決めるだけで、世界は呼ぶ側が調べる。
namespace riot
{
// 歩き回る、撃ち合う、見失った相手を探す、の切り替えと、狙いのずれ。
class RIOTCORE_API BotBrain
{
public:
	enum class State { Roam, Fight, Search };

	BotBrain(const BotSettings& bot, uint64_t bot_seed) : settings(&bot), seed(bot_seed) {}

	State state = State::Roam;
	// 横歩きの向き (-1: 左、1: 右)
	int strafe = 1;
	// 狙いのずれ (ラジアン)
	double yaw_error = 0.0;
	double pitch_error = 0.0;

	void advance(double dt, bool sees);
	// 見つけてから反応の時間がたったか。
	bool can_fire() const { return state == State::Fight && seen_time >= settings->reaction_time; }
	// 撃たれた。相手の来た方へ探しに行く。
	void alert();
	// 見失った所まで行っても、相手がいなかった。
	void lose();
	// 探していた場所に着いた。
	void finish_search();
	// 0 以上 1 未満の、次の無作為な値。
	double random();

private:
	const BotSettings* settings;
	uint64_t seed;
	int drawn = 0;
	double seen_time = 0.0;
	double unseen_time = 0.0;
	double strafe_left = 0.0;
	double error_left = 0.0;
};

struct BotEnemy
{
	int id = 0;
	Vec3 feet;
	// 狙う点 (胴の真ん中)
	Vec3 center;
	// 動いている速度 (m/s)。飛ぶ弾で先を狙うのに使う
	Vec3 velocity;
};

// 近づいてはいけない所: 転がっている投げ物の爆風、燃えている床
struct BotDanger
{
	Vec3 pos;
	double radius = 0.0;
};

// ボットに見える世界。位置は m、角度はラジアン。
struct BotSenses
{
	Vec3 feet;
	Vec3 eye;
	double yaw = 0.0;
	double pitch = 0.0;
	// 水平の速さ (m/s)
	double speed = 0.0;
	const Combat* combat = nullptr;
	// 体力の割合 (0〜1)
	double health_share = 1.0;
	// 狙ってよい相手 (倒れている人と、無敵の人を除く)
	std::vector<BotEnemy> enemies;
	// 目から enemies の番号の相手まで、壁がないか。近くて正面の相手だけを聞く。
	std::function<bool(size_t)> is_clear;
	// 落ちている弾の箱の場所
	std::vector<Vec3> ammo;
	std::vector<BotDanger> dangers;
};

struct BotOrders
{
	motion::MoveInput move;
	CombatInput combat;
	double yaw = 0.0;
	double pitch = 0.0;
};

class RIOTCORE_API Bot
{
public:
	Bot(const GameData& data, const NavGrid& grid, uint64_t seed);

	BotBrain brain;
	// 狙っている相手。いなければ -1
	int target = -1;

	BotOrders think(const BotSenses& senses, double dt);
	// 撃たれた。from は撃った人の足元。
	void hurt(const Vec3& from);
	// 倒れた。行き先と相手を忘れる。
	void reset();

private:
	const BotEnemy* find_target(const BotSenses& senses) const;
	void fight(const BotSenses& senses, const BotEnemy* seen, double dt, BotOrders& orders);
	void roam(const BotSenses& senses, double dt, BotOrders& orders);
	void pick_goal(const BotSenses& senses);
	// 次に進む水平の向き。着いたか、道がなければ 0。
	Vec3 follow_path(const BotSenses& senses, const Vec3& to, double dt);
	void walk(const Vec3& direction, bool sprint, BotOrders& orders) const;
	void turn_to(const Vec3& direction, double yaw_error, double pitch_error, double dt, BotOrders& orders) const;
	void use_abilities(const BotSenses& senses, const BotEnemy* seen);
	// この場面で、その技を使いたいか。
	bool wants(const BotSenses& senses, const BotEnemy* seen, const AbilitySettings& ability) const;
	double reach_of(const Combat& combat) const;
	// 手の銃が飛ぶ弾を撃つなら、その弾。
	const ProjectileSettings* launched_by(const WeaponState& gun) const;
	// 爆風が自分に届く近さなら、もう1つの銃に替える。
	void choose_gun(const BotSenses& senses, const BotEnemy* seen);
	void throw_things(const BotSenses& senses, const BotEnemy* seen, double dt, BotOrders& orders);
	void avoid_dangers(const BotSenses& senses, BotOrders& orders) const;
	void check_stuck(const BotSenses& senses, double dt, BotOrders& orders);

	const GameData* data;
	const NavGrid* grid;
	std::optional<Vec3> goal;
	Vec3 last_known;
	std::vector<Vec3> path;
	Vec3 path_goal;
	double path_wait = 0.0;
	double roam_left = 0.0;
	double stuck_time = 0.0;
	// 撃ち合い中に動けないとき、左右に動く代わりに相手への道をたどる残り時間
	double push_left = 0.0;
	// 行く手をふさがれて下がる残り時間と、その向き
	double back_left = 0.0;
	Vec3 back_way;
	double throw_wait = 0.0;
	// 弾の箱を取りに行く途中か、触れる所まで詰める残り時間と、箱をあきらめている残り時間
	bool fetching = false;
	double fetch_left = 0.0;
	double ammo_skip = 0.0;
	// 押した回数 (CombatInput と同じ下2ビット)
	CombatInput presses;
};

// current を target へ、短い方の回りで最大 step だけ近づける。
RIOTCORE_API double turn_toward(double current, double target, double step);
} // namespace riot
