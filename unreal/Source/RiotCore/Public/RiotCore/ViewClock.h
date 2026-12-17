#pragma once
#include "CoreApi.h"

// 参加者の画面で、他の人の体をいつの時点の位置で映すかを決める時計。
// 部屋の時刻が付いた記録が届くたびに、手元の時計との差を合わせる。
namespace riot
{
class RIOTCORE_API ViewClock
{
public:
	// sent: 部屋が記録した時刻、local: 届いた時の手元の時刻。
	void observe(double sent, double local);
	bool is_ready() const { return ready; }
	// 届いた中でいちばん新しい記録の時刻の見積もり。
	double latest(double local) const { return local + offset; }

private:
	bool ready = false;
	double offset = 0.0;
};
} // namespace riot
