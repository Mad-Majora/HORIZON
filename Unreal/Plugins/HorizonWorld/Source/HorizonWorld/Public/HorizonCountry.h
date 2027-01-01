#pragma once

// The country between settlements, worked out in detail from the simulation's coarse map.
// Plain C++ with no Unreal in it, so it can be drawn and tested on its own.
// Metres throughout. The origin is the corner of the home settlement's own map, X runs east, Y south, Z up,
// and height zero is the ground floor of that settlement's houses.
#include "horizon/region.h"

#include <cstdint>
#include <vector>

// Unreal sets this to share a function with the game. Outside Unreal it means nothing.
#ifndef HORIZONWORLD_API
#define HORIZONWORLD_API
#endif

namespace hz
{
class Country
{
public:
	struct Point { float x = 0, y = 0, z = 0, half = 0; };  // half: half the width there
	using Line = std::vector<Point>;
	struct Settlement { float x = 0, y = 0, w = 0, h = 0, level = 0, inner = 0, outer = 0; };  // corner, size, floor height, flat ground and where it ends
	struct Bridge { float x = 0, y = 0, z = 0, turn = 0, length = 0, width = 0; };
	/** Where one of the region's landmarks stands, with the same number, and how large. Look and ruined decide its shape. */
	struct Landmark { int kind = 0, look = 0; bool ruined = false; float x = 0, y = 0, z = 0, turn = 0, size = 1, flat = 0, pool = 0, reach = 0; };  // flat: level ground about it. pool: water about it, just below that. reach: how far off it is seen
	struct Colour { float r = 0, g = 0, b = 0, white = 0; };  // white: snow that never melts

	/** The country is drawn at this many metres to a map cell. The simulation thinks of a cell as 300 m, which would make every walk three times as long. */
	static constexpr float DefaultScale = 100.0f;
	/** Streets lie this far below ground floors. */
	static constexpr float Street = 0.15f;

	Country(const Region& region, int home, float metresPerCell = DefaultScale);

	float height(float x, float y) const;
	Land land(float x, float y) const;
	/** Steepness is 0 for level ground and 1 for a wall. */
	Colour colour(float x, float y, float z, float steepness) const;
	/** Metres to the edge of the nearest road, river or lake and settlement; large when nothing is near. */
	float toRoad(float x, float y) const;
	float toWater(float x, float y) const;
	float toSettlement(float x, float y) const;
	/** Chance, 0 to 1, that a spot of about 60 square metres has a tree. */
	HORIZONWORLD_API float trees(float x, float y) const;
	/** Which kind of tree grows here, counting as hz::plants::Tree does, and the colour of its leaves. Luck runs from 0 to 1. */
	int treeKind(float x, float y, float z, float luck) const;
	Colour leaves(int kind, float x, float y, float luck) const;
	/** Height of the water's surface where there is a river, a lake or the sea, else -10000. */
	float waterAt(float x, float y) const;
	/** The surface of the pool about a landmark that has one. */
	static float poolLevel(const Landmark& l) { return l.z + 2.4f; }
	/** From the simulation's map cells to metres, and back. */
	Vec2 place(Vec2 cell) const { return {(cell.x - centreX_) * scale_ + offsetX_, (cell.y - centreY_) * scale_ + offsetY_}; }
	Vec2 cell(Vec2 metres) const { return {(metres.x - offsetX_) / scale_ + centreX_, (metres.y - offsetY_) / scale_ + centreY_}; }

	float sea = 0;           // height of the sea
	float left = 0, top = 0, size = 0;  // the whole map
	std::vector<Settlement> settlements;
	std::vector<Line> rivers, roads;
	std::vector<Bridge> bridges;
	std::vector<Landmark> landmarks;

private:
	struct Near { float d = 1e9f, z = 0, half = 0; };
	struct Bit { float ax, ay, bx, by, az, bz, ah, bh; };
	struct Index { int n = 0; std::vector<std::vector<Bit>> cells; };

	RegionMap map_;
	uint64_t seed_ = 0;
	float scale_ = 0, centreX_ = 0, centreY_ = 0, offsetX_ = 0, offsetY_ = 0, rise_ = 0, base_ = 0;
	Index riverIndex_, roadIndex_;
	std::vector<std::vector<int>> sights_;  // the landmarks near each map cell

	float natural(float x, float y) const;
	float settled(float x, float y) const;
	float banked(float x, float y, const Near& river) const;
	void lay(Index& index, const Line& line) const;
	Near nearest(const Index& index, float x, float y) const;
	void around(Line& line, int skipFirst, int skipLast) const;
	void traceRivers();
	void traceRoads(const Region& region);
	void placeLandmarks(const Region& region);
	float graded(float x, float y) const;
	void townStreams(const Region& region);
};
}  // namespace hz
