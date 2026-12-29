#pragma once
#include "CoreApi.h"
#include "Settings.h"
#include "Vec3.h"
#include <optional>

// 足音。体の足元の動きだけから、いつ、どの大きさで鳴るかを決める。どの PC でも手元で計算し、通信しない。
namespace riot
{
struct StepInput
{
	Vec3 feet;
	bool alive = true;
	bool grounded = true;
	bool sliding = false;
	bool crouched = false;
	// 手元の銃の揺れが数えた歩数。渡すと、揺れと同じ瞬間に鳴る
	std::optional<int> footfalls;
};

struct StepSound
{
	enum class Kind { None, Step, Land, Slide };
	Kind kind = Kind::None;
	double volume = 0.0;
	// 聞こえる距離 (m)
	double distance = 0.0;
	// これまでに鳴った数。音の種類と高さを替えるのに使う
	int count = 0;
};

class RIOTCORE_API Footsteps
{
public:
	StepSound advance(double dt, const FootstepSettings& settings, const StepInput& in);

private:
	std::optional<Vec3> last;
	double speed = 0.0;
	// 次の一歩までの進み具合 (0〜1)
	double stride = 0.0;
	double highest = 0.0;
	bool was_grounded = true;
	bool was_sliding = false;
	std::optional<int> last_footfalls;
	int count = 0;
};
} // namespace riot
