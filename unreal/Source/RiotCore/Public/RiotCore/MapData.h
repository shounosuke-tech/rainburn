#pragma once
#include "CoreApi.h"
#include "Vec3.h"
#include <string>
#include <string_view>
#include <vector>

// Content/Data/maps/*.json。当たりのある形、復活地点、銃の置き場所。
namespace riot
{
struct MapShape
{
	enum class Kind { Box, Cylinder, Blocker }; // Blocker: 見えず、体だけを止める
	std::string name;
	Kind kind = Kind::Box;
	bool solid = true;
	Vec3 pos;
	Vec3 axes[3]; // 前、右、上
	Vec3 size;    // 前、右、上の長さ
};
struct MapSpawn { Vec3 pos; double yaw = 0.0; }; // 足元。yaw はラジアン
// gun は銃か投げ物の名前
struct MapGun { std::string gun; Vec3 pos; };
struct MapData
{
	std::vector<MapShape> shapes;
	std::vector<MapSpawn> spawns;
	std::vector<MapGun> guns;
};
// 失敗したら false を返し、error に理由を入れる。
RIOTCORE_API bool load_map(std::string_view text, MapData& out, std::string& error);
} // namespace riot
