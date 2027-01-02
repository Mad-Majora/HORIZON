#pragma once

// What whoever did it left behind, lying where they left it. Plain C++ in metres, in the town's own measure.

#include <vector>

#include "HorizonFigure.h"
#include "horizon/types.h"

namespace hz { struct Case; struct Clue; }

namespace hz::clue
{
using figure::V3;
struct Spot { V3 at; float yaw = 0; };  // yaw in radians. What was caught on a door post faces the street

/** One for each clue of the case, always the same for the same case: by the door, on the post, or a few steps in. Street is how high the ground outside is. */
std::vector<Spot> spots(const Place& place, const Case& about, float street);
/** Lying on the ground round its middle, or fixed to a post that looks along x. Empty for what can only be smelt. */
figure::Mesh shape(const Clue& clue);
/** "look at the footprint" */
const char* ask(const Clue& clue);
}  // namespace hz::clue
