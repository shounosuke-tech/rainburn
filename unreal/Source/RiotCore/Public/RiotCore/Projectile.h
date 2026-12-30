#pragma once
#include "CoreApi.h"
#include "HitTest.h"
#include "Settings.h"
#include "Vec3.h"
#include <functional>
#include <optional>

// 飛ぶ弾 (ロケット、投げ物) と、爆風、煙、炎の計算。世界への当たりは呼ぶ側が調べる。
// 弾の種類は projectiles.json の部品 (信管、跳ね返り、爆風、残る煙や炎) の組み合わせで作り、名前で分岐しない。
namespace riot
{
struct FlightHit
{
	bool hit = false;
	// 弾の中心が触れた位置
	Vec3 position;
	Vec3 normal;
};
// from から to まで弾を動かして、最初に触れる物。
using FlightResolve = std::function<FlightHit(const Vec3& from, const Vec3& to)>;

// 1発の飛び方。決まった刻みで進めるので、更新の速さが違っても同じ道を通る (部屋と参加者の画面がそろう)。
class RIOTCORE_API Flight
{
public:
	Flight(const ProjectileSettings& projectile, const Vec3& from, const Vec3& aim);

	Vec3 position;
	Vec3 velocity;
	double age = 0.0;
	bool resting = false;
	bool burst = false;
	// 跳ね返った回数 (音を鳴らすため)
	int bounces = 0;

	// 破裂したら true。その後は動かない。
	bool advance(double dt, const FlightResolve& resolve);
	const ProjectileSettings& get_settings() const { return *settings; }

private:
	void step(const FlightResolve& resolve);

	const ProjectileSettings* settings;
	double carry = 0.0;
};

// 出てからの時間での、弾の半径 (m)。大きい弾は小さく出て、すぐに広がる。撃った人の前をふさがず、近くの壁や天井にもかからない。
RIOTCORE_API double grown_radius(const ProjectileSettings& projectile, double age);
// 太さのある弾が from から to へ動く間に、体に触れるまでの距離 (m)。始めから触れていれば 0。触れなければ空。
RIOTCORE_API std::optional<double> touch_body(const Vec3& from, const Vec3& to, double radius, const Pose& pose, const HitShape& shape);
// 爆風の効く割合 (0〜1)。distance は体の表面までの距離 (m)。
RIOTCORE_API double blast_share(const ProjectileSettings& projectile, double distance);
// 届かなければ 0、届けば最低 1。
RIOTCORE_API int blast_damage(const ProjectileSettings& projectile, double distance, bool self);
// 体に足す速度 (m/s)。
RIOTCORE_API Vec3 blast_push(const ProjectileSettings& projectile, const Vec3& from, const Vec3& body_center, double distance);
// 点から体の表面までの距離。中にあれば 0。
RIOTCORE_API double body_distance(const Vec3& point, const Pose& pose, const HitShape& shape);
// 床に残る炎の中に立っているか。center は床の高さ。
RIOTCORE_API bool stands_in(const Vec3& center, double radius, const Vec3& feet);
// from から to までの線が、煙の玉を通るか。near より近い相手は、煙の中でも見える。
RIOTCORE_API bool is_smoked(const Vec3& from, const Vec3& to, const Vec3& center, double radius, double near_sight);
// 目から target へ投げ込むときの、画面の上下の向き (ラジアン)。届かなければ空。
RIOTCORE_API std::optional<double> throw_pitch(const ProjectileSettings& projectile, const Vec3& eye, const Vec3& target);
} // namespace riot
