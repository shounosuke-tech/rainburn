#pragma once
#include "Combat.h"
#include "MapData.h"

// 床の銃と、倒れた人が落とした弾の箱。部屋だけが進める。
namespace riot
{
struct RIOTCORE_API FloorItem
{
	static constexpr int AmmoBox = -1;
	// これ以上の番号は投げ物 (FirstThrowable + throwables の番号)
	static constexpr int FirstThrowable = 1000;

	int id = 0;
	// 銃の番号 (versus.json の並び)、AmmoBox (弾の箱)、FirstThrowable 以上 (投げ物)
	int gun = AmmoBox;
	Vec3 pos;
	// 人が置いていった物。マップの銃と違い、また現れない
	bool dropped = false;
	// 置いていった銃の、弾倉と予備の合計。負なら新品
	int rounds = -1;
	bool available = true;
	// また現れるまで、または消えるまでの残り (秒)
	double time_left = 0.0;

	bool is_gun() const { return gun >= 0 && gun < FirstThrowable; }
	bool is_throwable() const { return gun >= FirstThrowable; }

	// 足元が feet の人が、触れているか。
	bool is_touched(const Vec3& feet) const;
	// 2丁持っている人が、F で手の銃と入れ替えられるか。
	bool can_swap(const Loadout& loadout, const Vec3& feet) const;
};

class RIOTCORE_API FloorItems
{
public:
	explicit FloorItems(const GameData& all) : data(&all) {}

	std::vector<FloorItem> items;

	enum class Took { None, Gun, Ammo, Throwable };

	// 試合の始め: マップの銃だけを出す。
	void reset(const MapData& map);
	// また現れる、消える。
	void advance(double dt);
	// 歩いて触れた物を拾う。
	Took touch(Combat& combat, const Vec3& feet);
	// F: 手の銃と入れ替え、持っていた銃を足元に置く。
	bool swap(Combat& combat, const Vec3& feet);
	void drop_ammo(const Vec3& pos) { drop(FloorItem::AmmoBox, pos, 0, 0.0); }

private:
	struct Rounds { int ammo; int reserve; };
	Rounds rounds_for_taker(const FloorItem& item) const;
	void drop(int gun, const Vec3& pos, int rounds, double time_left);
	void take(size_t index);

	const GameData* data;
	int next_id = 0;
};
} // namespace riot
