#include "RiotCore/ViewClock.h"
#include <cmath>

namespace riot
{
namespace
{
// 早く届いた記録にはすぐ合わせ、遅れて届いた記録にはゆっくり合わせる。揺れる通信で、時計が前後しないようにするため。
constexpr double EarlyShare = 0.2;
constexpr double LateShare = 0.01;
// これ以上ずれたら (秒)、合わせ直す
constexpr double ResetGap = 0.5;
} // namespace

void ViewClock::observe(double sent, double local)
{
	if (!std::isfinite(sent))
	{
		return;
	}
	const double gap = sent - local - offset;
	if (!ready || std::abs(gap) > ResetGap)
	{
		ready = true;
		offset = sent - local;
		return;
	}
	offset += gap * (gap > 0.0 ? EarlyShare : LateShare);
}
} // namespace riot
