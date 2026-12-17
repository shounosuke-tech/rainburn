#pragma once
#include "CoreApi.h"
#include "Settings.h"
#include "Vec3.h"
#include <deque>
#include <optional>

// 体の位置の記録と、巻き戻した体への弾の当たり。物理の世界は使わない。
namespace riot
{
struct Pose
{
	double time = 0.0;
	// 足元の中心
	Vec3 position;
	double yaw = 0.0;
	double pitch = 0.0;
	// 移動の当たりの高さ (m)。立つと 1.8、しゃがむと crouch_height
	double height = 1.8;
	bool alive = true;
	// 生き返るたびに増える番号。違う命の記録の間は補間しない
	int life = 0;
};

class RIOTCORE_API PoseHistory
{
public:
	void add(const Pose& pose);
	void clear() { poses.clear(); }
	bool is_empty() const { return poses.empty(); }
	std::optional<Pose> latest() const;
	// time の時点。記録より前なら最初、後なら最後の記録を返す。
	std::optional<Pose> sample(double time) const;

private:
	std::deque<Pose> poses;
};

// 撃たれる当たり判定の大きさ。キャラクターの体の大きさを反映する。
struct HitShape
{
	double head_radius = 0.22;
	double body_radius = 0.35;
	double height_scale = 1.0;
};
RIOTCORE_API HitShape hit_shape_of(const CharacterSettings& character);
// 頭の中心と胴の上端の、足元からの高さ。見た目の体もこの高さに合わせる。
RIOTCORE_API double head_height(double pose_height, const HitShape& shape);
RIOTCORE_API double body_top(double pose_height, const HitShape& shape);

struct BodyHit
{
	double distance = 0.0;
	bool weak = false;
};
// dir は長さ 1。当たらなければ空。
RIOTCORE_API std::optional<BodyHit> hit_body(const Vec3& from, const Vec3& dir, double max_distance, const Pose& pose, const HitShape& shape);

// 弾を撃った人が見ていた時刻へ戻す。未来と、max_rewind より前へは戻さない。
RIOTCORE_API double rewind_time(double view_time, double now, double max_rewind);
} // namespace riot
