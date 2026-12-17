#include "RiotCore/MapData.h"
#include "RiotCore/Json.h"

namespace riot
{
namespace
{
Vec3 read_vec(const Json& value, bool& ok)
{
	ok = ok && value.size() == 3;
	return {value.at(0).number, value.at(1).number, value.at(2).number};
}
} // namespace

bool load_map(std::string_view text, MapData& out, std::string& error)
{
	Json root;
	if (!Json::parse(text, root, error))
	{
		return false;
	}
	out = {};
	bool ok = true;
	for (const Json& item : root["shapes"].array)
	{
		MapShape shape;
		shape.name = item["name"].string;
		const std::string& kind = item["kind"].string;
		if (kind != "box" && kind != "cylinder" && kind != "blocker")
		{
			error = shape.name + ": 知らない形 " + kind;
			return false;
		}
		shape.kind = kind == "box" ? MapShape::Kind::Box : kind == "cylinder" ? MapShape::Kind::Cylinder : MapShape::Kind::Blocker;
		shape.solid = item["solid"].boolean;
		shape.pos = read_vec(item["pos"], ok);
		shape.size = read_vec(item["size"], ok);
		for (size_t i = 0; i < 3; ++i)
		{
			shape.axes[i] = read_vec(item["axes"].at(i), ok);
		}
		out.shapes.push_back(shape);
	}
	for (const Json& item : root["spawns"].array)
	{
		out.spawns.push_back({read_vec(item["pos"], ok), deg_to_rad(item["yaw"].number)});
	}
	for (const Json& item : root["guns"].array)
	{
		out.guns.push_back({item["gun"].string, read_vec(item["pos"], ok)});
	}
	if (!ok || out.shapes.empty() || out.spawns.empty())
	{
		error = "形か復活地点が足りないか、3つ組でない値がある";
		return false;
	}
	return true;
}
} // namespace riot
