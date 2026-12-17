#pragma once
#include "CoreApi.h"
#include "Settings.h"
#include "Vec3.h"
#include <cstdint>
#include <functional>
#include <vector>

// 弾の散り方、距離による威力の低下、跳ね返り。世界への光線は呼ぶ側が resolve で渡す。
namespace riot::ballistics
{
// 発射ごと、粒ごとの乱数の種。サーバーとクライアントで同じ値になる。
RIOTCORE_API uint64_t seed_for(int shot, int pellet);
// 種から決まる 0 以上 1 未満の値。index を変えると別の値になる。
RIOTCORE_API double random_unit(uint64_t seed, int index);

// aim (長さ 1) から、最大 degrees 度の円の中へ均等に散らした向き。
RIOTCORE_API Vec3 spread_direction(const Vec3& aim, double degrees, uint64_t seed);
// のぞき込みの割合 (0〜1) に合わせた散る角度 (度)。
RIOTCORE_API double spread_at(const WeaponSettings& gun, double aim_amount);
// 反動の左右のぶれ (度、正なら右)。
RIOTCORE_API double recoil_side(const WeaponSettings& gun, int shot);
// distance (m) 先での威力の倍率。
RIOTCORE_API double falloff(const WeaponSettings& gun, double distance);

// 1粒のダメージ。distance は跳ね返りを含む道のり (m)。最低 1。
RIOTCORE_API int shot_damage(const WeaponSettings& gun, double distance, bool weak);

struct RayHit
{
	bool hit = false;
	Vec3 position;
	Vec3 normal;
	// 人や置いた物。弾が止まる
	bool body = false;
	// 呼ぶ側が当たった物を見分ける番号
	int target = -1;
	bool weak = false;
};

struct Segment
{
	Vec3 from;
	Vec3 to;
	RayHit hit;
	// 撃った所から to までの道のり (跳ね返りを含む)。威力の低下はこれで計算する
	double distance = 0.0;
};

// bounced が true の区間 (跳ね返った後) は、撃った本人にも当たり得る。
using Resolve = std::function<RayHit(const Vec3& from, const Vec3& to, bool bounced)>;

// 壁で最大 bounces 回まで鏡のように跳ね返る。max_range は跳ね返った後の道のりも含む。
RIOTCORE_API std::vector<Segment> trace(const Resolve& resolve, const Vec3& from, const Vec3& direction, double max_range, int bounces);
} // namespace riot::ballistics
