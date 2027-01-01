#pragma once

// A square on a festival day: lamps and flags overhead, long tables, something in the middle to dance round, and people doing so.
// Plain C++ in metres, in the town's own measure.

#include "HorizonMasonry.h"

namespace hz::feast
{
using figure::V3;
/** The square, by its middle and size. Season counts from spring. */
struct Ground { float x = 0, y = 0, w = 32, h = 24; int season = 0; uint32_t seed = 1; };
enum class Part : uint8_t { Dance, Sit, Watch };
/** Where somebody is, and which way they look, in radians. */
struct Guest { V3 at; float yaw = 0; Part part = Part::Watch; };
struct Box { V3 low, high; };
struct Light { V3 at; float strong = 1; bool fire = false; };

masonry::Work dress(const Ground& ground);
/** What people bump into. */
std::vector<Box> solid(const Ground& ground);
std::vector<Light> lights(const Ground& ground);
/** Where those who look on can stand, the first ones spread over the whole square. */
std::vector<V3> spots(const Ground& ground);
/** The dancers go round and round. Everybody else keeps their spot. */
Guest guest(const Ground& ground, const std::vector<V3>& spots, int which, float seconds);
}
