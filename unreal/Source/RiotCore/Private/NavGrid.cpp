#include "RiotCore/NavGrid.h"
#include "RiotCore/MoveState.h"
#include <algorithm>
#include <limits>
#include <queue>

namespace riot
{
namespace
{
constexpr double CellSize = 0.25;
// 壁から体の中心を離す距離 (m)
constexpr double Clearance = motion::BodyRadius + 0.05;
// 歩ける坂 (45 度と少し)
constexpr double MaxSlope = 1.02;
constexpr double Tiny = 1e-3;
// 体のいる所から、立てる所を探す範囲 (ます目) と、高さの違いの重み
constexpr int SearchCells = 8;
constexpr double HeightWeight = 3.0;
// 壁際を少し遠回りとみなす割合。角に体をこすらない
constexpr double EdgeCost = 1.0;
// 0〜7: X、Y の順の8方向。奇数は斜め
constexpr int WayX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr int WayY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

int way_of(int dx, int dy)
{
	for (int i = 0; i < 8; ++i)
	{
		if (WayX[i] == dx && WayY[i] == dy) { return i; }
	}
	return -1;
}
} // namespace

NavGrid::NavGrid(const MapData& map, double max_climb) : layout(map, CellSize, true)
{
	const int reach = static_cast<int>(std::ceil(Clearance / CellSize));
	const auto can_stand = [&](int x, int y, double z) {
		for (int dy = -reach; dy <= reach; ++dy)
		{
			for (int dx = -reach; dx <= reach; ++dx)
			{
				const double away = std::hypot(dx, dy) * CellSize;
				if (away > Clearance) { continue; }
				for (const MapLayout::Span& span : layout.column(x + dx, y + dy))
				{
					// 坂は、離れた分だけ高くなっていてよい。
					const double step = dx == 0 && dy == 0 ? 0.0 : max_climb + (span.slope <= MaxSlope ? span.slope * away : 0.0);
					if (span.bottom < z + motion::StandHeight && span.top > z + step + Tiny) { return false; }
				}
			}
		}
		return true;
	};
	first.push_back(0);
	for (int y = 0; y < layout.depth; ++y)
	{
		for (int x = 0; x < layout.width; ++x)
		{
			for (const MapLayout::Span& span : layout.column(x, y))
			{
				// 上に薄く重なった物 (坂の板の端など) があれば、その上に立つ。
				double z = span.top;
				for (const MapLayout::Span& other : layout.column(x, y))
				{
					if (other.bottom <= span.top && other.top <= span.top + max_climb) { z = std::max(z, other.top); }
				}
				const bool twin = std::any_of(nodes.begin() + first.back(), nodes.end(), [&](const Node& node) { return std::abs(node.z - z) < Tiny; });
				if (!twin && span.slope <= MaxSlope && can_stand(x, y, z))
				{
					Node node;
					node.x = x;
					node.y = y;
					node.z = z;
					nodes.push_back(node);
				}
			}
			first.push_back(static_cast<int>(nodes.size()));
		}
	}
	marks.resize(nodes.size());
	const auto neighbor = [this](int node, size_t way) { return node < 0 ? -1 : nodes[static_cast<size_t>(node)].next[way % 8]; };
	// 隣どうしをつなぐ。斜めは、両側の隣を通って同じ所へ着けるときだけ。
	for (Node& node : nodes)
	{
		for (size_t way = 0; way < 8; way += 2)
		{
			const int x = node.x + WayX[way], y = node.y + WayY[way];
			if (!layout.contains(x, y)) { continue; }
			const size_t cell = static_cast<size_t>(y) * static_cast<size_t>(layout.width) + static_cast<size_t>(x);
			for (int i = first[cell]; i < first[cell + 1]; ++i)
			{
				if (std::abs(nodes[static_cast<size_t>(i)].z - node.z) <= max_climb + Tiny) { node.next[way] = i; }
			}
		}
	}
	for (Node& node : nodes)
	{
		for (size_t way = 1; way < 8; way += 2)
		{
			const int a = neighbor(node.next[way - 1], way + 1), b = neighbor(node.next[(way + 1) % 8], way - 1);
			if (a == b) { node.next[way] = a; }
		}
	}
	// つながった所ごとに分ける。復活地点のいちばん多い所が、遊ぶ場所 (天井や屋根の上も、広さだけなら勝つ)。
	std::vector<std::vector<int>> rooms;
	for (size_t i = 0; i < nodes.size(); ++i)
	{
		if (nodes[i].room >= 0) { continue; }
		std::vector<int> room{static_cast<int>(i)};
		nodes[i].room = static_cast<int>(rooms.size());
		for (size_t at = 0; at < room.size(); ++at)
		{
			for (const int next : nodes[static_cast<size_t>(room[at])].next)
			{
				if (next >= 0 && nodes[static_cast<size_t>(next)].room < 0)
				{
					nodes[static_cast<size_t>(next)].room = static_cast<int>(rooms.size());
					room.push_back(next);
				}
			}
		}
		rooms.push_back(std::move(room));
	}
	std::vector<int> votes(rooms.size());
	for (const MapSpawn& spawn : map.spawns)
	{
		if (const int at = nearest(spawn.pos); at >= 0) { ++votes[static_cast<size_t>(nodes[static_cast<size_t>(at)].room)]; }
	}
	if (!votes.empty())
	{
		main_room = static_cast<int>(std::max_element(votes.begin(), votes.end()) - votes.begin());
		play_area = std::move(rooms[static_cast<size_t>(main_room)]);
	}
}

Vec3 NavGrid::position(int node) const
{
	const Node& at = nodes[static_cast<size_t>(node)];
	Vec3 found = layout.center(at.x, at.y);
	found.z = at.z;
	return found;
}

int NavGrid::nearest(const Vec3& feet) const
{
	const int x = layout.cell_x(feet.x), y = layout.cell_y(feet.y);
	int best = -1;
	double best_distance = std::numeric_limits<double>::infinity();
	for (int cy = std::max(y - SearchCells, 0); cy <= std::min(y + SearchCells, layout.depth - 1); ++cy)
	{
		for (int cx = std::max(x - SearchCells, 0); cx <= std::min(x + SearchCells, layout.width - 1); ++cx)
		{
			const size_t cell = static_cast<size_t>(cy) * static_cast<size_t>(layout.width) + static_cast<size_t>(cx);
			for (int i = first[cell]; i < first[cell + 1]; ++i)
			{
				Vec3 gap = position(i) - feet;
				gap.z *= HeightWeight;
				if (gap.length() < best_distance)
				{
					best_distance = gap.length();
					best = i;
				}
			}
		}
	}
	return best;
}

bool NavGrid::is_straight(int a, int b) const
{
	const Vec3 from = position(a), gap = position(b) - from;
	const int steps = std::max(static_cast<int>(std::ceil(std::hypot(gap.x, gap.y) / (CellSize * 0.25))), 1);
	int at = a;
	for (int i = 1; i <= steps; ++i)
	{
		const Vec3 point = from + gap * (static_cast<double>(i) / steps);
		const Node& node = nodes[static_cast<size_t>(at)];
		const int dx = layout.cell_x(point.x) - node.x, dy = layout.cell_y(point.y) - node.y;
		if (dx == 0 && dy == 0) { continue; }
		const int way = way_of(dx, dy);
		at = way < 0 ? -1 : node.next[static_cast<size_t>(way)];
		if (at < 0) { return false; }
	}
	return at == b;
}

std::vector<Vec3> NavGrid::find_path(const Vec3& feet, const Vec3& to) const
{
	const int start = nearest(feet), goal = nearest(to);
	if (start < 0 || goal < 0 || nodes[static_cast<size_t>(start)].room != nodes[static_cast<size_t>(goal)].room)
	{
		return {};
	}
	const Node& end = nodes[static_cast<size_t>(goal)];
	const auto left = [&](int node) {
		const double dx = std::abs(nodes[static_cast<size_t>(node)].x - end.x), dy = std::abs(nodes[static_cast<size_t>(node)].y - end.y);
		return (std::max(dx, dy) + (std::sqrt(2.0) - 1.0) * std::min(dx, dy)) * CellSize;
	};
	++round;
	const auto mark = [this](int node) -> Mark& {
		Mark& found = marks[static_cast<size_t>(node)];
		if (found.round != round) { found = {round, std::numeric_limits<double>::infinity(), -1, false}; }
		return found;
	};
	using Entry = std::pair<double, int>;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
	mark(start).cost = 0.0;
	open.push({left(start), start});
	while (!open.empty())
	{
		const int at = open.top().second;
		open.pop();
		if (at == goal) { break; }
		if (mark(at).closed) { continue; }
		mark(at).closed = true;
		const Node& node = nodes[static_cast<size_t>(at)];
		for (size_t way = 0; way < 8; ++way)
		{
			const int next = node.next[way];
			if (next < 0) { continue; }
			const auto& around = nodes[static_cast<size_t>(next)].next;
			const double edge = static_cast<double>(std::count(around.begin(), around.end(), -1)) / 8.0;
			const double cost = mark(at).cost + (way % 2 ? std::sqrt(2.0) : 1.0) * CellSize * (1.0 + EdgeCost * edge);
			if (cost < mark(next).cost)
			{
				mark(next).cost = cost;
				mark(next).from = at;
				open.push({cost + left(next), next});
			}
		}
	}
	std::vector<int> chain;
	for (int at = goal; at >= 0; at = mark(at).from) { chain.push_back(at); }
	std::reverse(chain.begin(), chain.end());
	// まっすぐ歩ける所は、途中の点を省く。
	std::vector<Vec3> path;
	size_t anchor = 0;
	for (size_t i = 2; i < chain.size(); ++i)
	{
		if (!is_straight(chain[anchor], chain[i]))
		{
			anchor = i - 1;
			path.push_back(position(chain[anchor]));
		}
	}
	path.push_back(position(goal));
	return path;
}

Vec3 NavGrid::random_point(double unit) const
{
	return play_area.empty() ? Vec3{} : position(play_area[std::min(static_cast<size_t>(unit * static_cast<double>(play_area.size())), play_area.size() - 1)]);
}

Vec3 NavGrid::closest(const Vec3& feet) const
{
	const int at = nearest(feet);
	return at < 0 ? feet : position(at);
}

bool NavGrid::is_reachable(const Vec3& feet) const
{
	const int at = nearest(feet);
	return at >= 0 && (position(at) - feet).length() < 1.0 && nodes[static_cast<size_t>(at)].room == main_room;
}
} // namespace riot
