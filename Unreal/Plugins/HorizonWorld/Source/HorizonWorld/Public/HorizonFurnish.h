#pragma once

// What stands in the rooms of a house. The simulation says where each thing is; this gives it its shape.
// Plain C++ in metres, in the town's own measure.
#include "HorizonMasonry.h"

namespace hz::masonry
{
/** One piece, standing at the origin with its back towards minus Y: so long, so deep. Loose barrels are not made here. */
Work furnish(FurnKind kind, float along, float deep, uint32_t seed);
/** Where a piece stands, with its back to the nearest wall, how far it is turned in radians, and how long and deep it is seen that way. */
struct Standing { V3 at; float turn = 0, along = 1, deep = 1; };
Standing stand(const Furn& piece, const Room& room);

/** Lamps on chains, in rooms that have no hearth to light them: two or more in a hall. */
std::vector<V3> lampsOf(const Place& place);
void hangLamp(Work& to, V3 at);
}  // namespace hz::masonry
