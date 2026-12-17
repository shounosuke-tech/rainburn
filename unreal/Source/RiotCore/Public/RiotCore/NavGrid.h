#pragma once
#include "MapLayout.h"
#include <array>

// ボットの道探し。マップの形だけから、立てる所とつながりを作る。エンジンの経路探索は使わない
// (マップは JSON から組み立てるので、焼き込みが要らず、エンジンなしでテストできる)。
namespace riot
{
class RIOTCORE_API NavGrid
{
public:
	NavGrid() = default;
	// max_climb: 歩いて上れる段差 (m)
	NavGrid(const MapData& map, double max_climb);

	bool is_empty() const { return nodes.empty(); }
	// feet から to までの曲がり角と、終わりの点。たどり着けなければ空。
	std::vector<Vec3> find_path(const Vec3& feet, const Vec3& to) const;
	// 遊ぶ場所 (復活地点から歩いて行ける所) の中の点。unit は 0 以上 1 未満。
	Vec3 random_point(double unit) const;
	// いちばん近い、立てる点。なければ feet。
	Vec3 closest(const Vec3& feet) const;
	// 遊ぶ場所に入っているか (近くに立てる所がなければ false)。
	bool is_reachable(const Vec3& feet) const;

private:
	struct Node
	{
		int x = 0, y = 0;
		double z = 0.0;
		std::array<int, 8> next{-1, -1, -1, -1, -1, -1, -1, -1};
		int room = -1;
	};
	// 近くの立てる所。なければ -1。
	int nearest(const Vec3& feet) const;
	Vec3 position(int node) const;
	// a から b へ、まっすぐ歩けるか。
	bool is_straight(int a, int b) const;

	MapLayout layout;
	std::vector<Node> nodes;
	// ます目ごとの nodes の範囲 (first[i] から first[i + 1] の前まで)
	std::vector<int> first;
	// 遊ぶ場所の番号と、その nodes の番号
	int main_room = -1;
	std::vector<int> play_area;
	// 探すときの使い回しの場所
	struct Mark { int round = 0; double cost = 0.0; int from = -1; bool closed = false; };
	mutable std::vector<Mark> marks;
	mutable int round = 0;
};
} // namespace riot
