#pragma once
#include "CoreApi.h"
#include "MapData.h"
#include <cstdint>
#include <vector>

// マップを上から見た格子。ます目ごとに、物がある高さの範囲を持つ。ミニマップと、ボットの道探しの元。
namespace riot
{
class RIOTCORE_API MapLayout
{
public:
	// 自分の足の高さから見た、ます目の種類
	enum class Cell : uint8_t { Empty, Lower, Floor, Low, Wall }; // Lower: 下の階、Low: 段や低い箱
	struct Span
	{
		double bottom = 0.0;
		double top = 0.0;
		// 上の面の傾き (1 m 進むと上がる高さ)
		double slope = 0.0;
	};

	MapLayout() = default;
	// with_blockers: 見えないが体を止める壁も数える (道探し用)。
	MapLayout(const MapData& map, double cell_size, bool with_blockers);

	double cell = 0.5;
	// 格子の、X と Y が最小の角
	Vec3 origin;
	int width = 0; // X の数
	int depth = 0; // Y の数

	int cell_x(double x) const { return static_cast<int>(std::floor((x - origin.x) / cell)); }
	int cell_y(double y) const { return static_cast<int>(std::floor((y - origin.y) / cell)); }
	bool contains(int x, int y) const { return x >= 0 && y >= 0 && x < width && y < depth; }
	// ます目の真ん中 (高さは 0)
	Vec3 center(int x, int y) const { return {origin.x + (x + 0.5) * cell, origin.y + (y + 0.5) * cell, 0.0}; }
	// 格子の外なら空。
	const std::vector<Span>& column(int x, int y) const;
	Cell kind(int x, int y, double feet) const;

private:
	std::vector<std::vector<Span>> columns;
};
} // namespace riot
