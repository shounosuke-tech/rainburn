#include "RiotCore/MapLayout.h"
#include <algorithm>
#include <limits>

namespace riot
{
namespace
{
// 足の高さから見て、低い物、壁とみなす高さ (m)。下の階とみなす深さ (m)
constexpr double LowFrom = 0.15;
constexpr double WallFrom = 0.6;
constexpr double WallTo = 2.0;
constexpr double FloorBelow = 1.0;
constexpr double Flat = 1e-6;

// (x, y) を通る縦の線が、形の中にある高さの範囲。通らなければ false。
// least より薄い壁や手すりは、least の半分まで太らせて調べる。ます目の間に落ちて、通れることになるのを防ぐ。
bool vertical_span(const MapShape& shape, double x, double y, double least, MapLayout::Span& out)
{
	const Vec3 start = Vec3{x, y, 0.0} - shape.pos;
	double low = -std::numeric_limits<double>::infinity(), high = -low;
	const double half[3] = {shape.size.x * 0.5, shape.size.y * 0.5, shape.size.z * 0.5};
	const bool round = shape.kind == MapShape::Kind::Cylinder;
	// 円柱は立っている物だけを扱う。
	if (round && std::hypot(start.dot(shape.axes[0]), start.dot(shape.axes[1])) > half[0])
	{
		return false;
	}
	for (int i = round ? 2 : 0; i < 3; ++i)
	{
		const double at = start.dot(shape.axes[i]), up = shape.axes[i].z;
		if (std::abs(up) < Flat)
		{
			if (std::abs(at) > std::max(half[i], least * 0.5)) { return false; }
			continue;
		}
		const double a = (-half[i] - at) / up, b = (half[i] - at) / up;
		low = std::max(low, std::min(a, b));
		if (std::max(a, b) < high)
		{
			high = std::max(a, b);
			out.slope = std::sqrt(std::max(1.0 - up * up, 0.0)) / std::abs(up);
		}
	}
	out.bottom = low;
	out.top = high;
	return low < high;
}
} // namespace

MapLayout::MapLayout(const MapData& map, double cell_size, bool with_blockers) : cell(cell_size)
{
	struct Solid { const MapShape* shape; Vec3 from, to; };
	std::vector<Solid> solids;
	Vec3 low{1e9, 1e9, 0.0}, high{-1e9, -1e9, 0.0};
	for (const MapShape& shape : map.shapes)
	{
		if (!shape.solid || (shape.kind == MapShape::Kind::Blocker && !with_blockers))
		{
			continue;
		}
		Vec3 reach;
		for (int i = 0; i < 3; ++i)
		{
			const double half = (i == 0 ? shape.size.x : i == 1 ? shape.size.y : shape.size.z) * 0.5;
			reach = reach + Vec3{std::abs(shape.axes[i].x), std::abs(shape.axes[i].y), 0.0} * half;
		}
		solids.push_back({&shape, shape.pos - reach, shape.pos + reach});
		low = {std::min(low.x, solids.back().from.x), std::min(low.y, solids.back().from.y), 0.0};
		high = {std::max(high.x, solids.back().to.x), std::max(high.y, solids.back().to.y), 0.0};
	}
	if (solids.empty())
	{
		return;
	}
	origin = low;
	width = static_cast<int>(std::ceil((high.x - low.x) / cell - Flat));
	depth = static_cast<int>(std::ceil((high.y - low.y) / cell - Flat));
	columns.resize(static_cast<size_t>(width) * static_cast<size_t>(depth));
	for (const Solid& solid : solids)
	{
		for (int y = std::max(cell_y(solid.from.y), 0); y <= std::min(cell_y(solid.to.y), depth - 1); ++y)
		{
			for (int x = std::max(cell_x(solid.from.x), 0); x <= std::min(cell_x(solid.to.x), width - 1); ++x)
			{
				const Vec3 at = center(x, y);
				Span span;
				if (vertical_span(*solid.shape, at.x, at.y, cell, span))
				{
					columns[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)].push_back(span);
				}
			}
		}
	}
}

const std::vector<MapLayout::Span>& MapLayout::column(int x, int y) const
{
	static const std::vector<Span> none;
	return contains(x, y) ? columns[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] : none;
}

MapLayout::Cell MapLayout::kind(int x, int y, double feet) const
{
	const std::vector<Span>& spans = column(x, y);
	Cell found = spans.empty() ? Cell::Empty : Cell::Lower;
	for (const Span& span : spans)
	{
		if (span.bottom < feet + WallTo && span.top > feet + WallFrom)
		{
			return Cell::Wall;
		}
		if (span.bottom < feet + WallFrom && span.top > feet + LowFrom)
		{
			found = Cell::Low;
		}
		else if (found == Cell::Lower && span.top <= feet + LowFrom && span.top >= feet - FloorBelow)
		{
			found = Cell::Floor;
		}
	}
	return found;
}
} // namespace riot
