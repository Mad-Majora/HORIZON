#pragma once

// The old places from the inside: every hall of a ruin, a fort, a barrow, a lair or a holy house as a real room.
// The simulation says which halls there are, what joins them and what lies in them; this gives them walls.
// Plain C++ in metres, with Z up and the way in at height zero.

#include "HorizonFigure.h"

#include "horizon/region.h"

#include <vector>

namespace hz::depths
{
using figure::Mesh;
using figure::V3;

constexpr float Pitch = 13;  // from the middle of one hall to the next
constexpr float Drop = 7;    // from one level down to the one below

struct Chamber
{
	float x = 0, y = 0, w = 0, h = 0, floor = 0, tall = 3.2f;
	bool sky = false;  // its roof is long gone
	V3 middle() const { return {x + w / 2, y + h / 2, floor}; }
};
/** Steps from one hall to the one below: their middle on either floor, and where somebody stands at either end. */
struct Steps { int upper = 0, lower = 0, gap = 0; V3 top, foot, above, below; };
struct Plan
{
	std::vector<Chamber> halls;
	std::vector<Steps> steps;
	V3 door;  // just inside the way in, which is in the north wall of the first hall
	/** The hall that contains this spot, or -1 in the passages between them. */
	int hallAt(V3 feet) const;
};
Plan plan(const Delve& delve);

struct Box { V3 low, high; bool rock = false; };  // rock is there to be seen, in the joints between the stones; the rest only stops a body
struct Lamp { V3 at, colour; float strong = 1; int hall = 0; };
/** Hull is what stops a body, as plain boxes. Glow shines by itself. */
struct Built { Mesh stone, glow, water; std::vector<Box> hull; std::vector<Lamp> lamps; };
Built build(const Delve& delve, MarkKind kind, uint32_t seed);

/** What can be taken, what moves about, and who is lying there. Band is the animal that has noticed the player in hall `at`, or null. */
struct Litter { Mesh things, glow; };
Litter litter(const Delve& delve, uint32_t seed, int at, const Band* band, const std::vector<int>& trapped, int roused = -1);
/** Where each of them is in its hall. The one that is roused is drawn by whoever moves it. */
std::vector<V3> hauntSpots(const Plan& plan, const Haunt& haunt);
/** Where one of the relics lies. */
V3 relicSpot(const Plan& plan, const Delve& delve, int relic);
}  // namespace hz::depths
