#pragma once

// How a people builds. The simulation says where the walls, doors and windows of a house are; this dresses it.
// Plain C++ in metres, in the town's own measure: the ground floor is at zero and streets a little below.

#include "HorizonFigure.h"

#include "horizon/town.h"

#include <vector>

namespace hz::masonry
{
using figure::Mesh;
using figure::V3;

/** The crown is whatever falls in with the roof. Glow shines by itself after dark. */
struct Work { Mesh walls, crown, glow; };

constexpr float Storey = 3.0f, Street = -0.15f;
constexpr float Pitch = 1.05f;  // how far a roof rises for each metre towards its ridge
constexpr float Eaves = 0.4f;   // how far it stands out

/** A building of the Vale: heavy walls by people, slender towers and pointed arches by elves, a lamp in every window. */
Work dress(const Place& place);
/** Somewhere that a building will stand: pegged out with string at first, and a whole frame with its rafters up when far is 1. */
Mesh site(const Place& place, float far);
/** Canvas over a pole, for a household that has no roof. It stands on `at`. */
Mesh tent(V3 at, float turn, uint32_t seed);
/** A ring of stones with a fire in it, and logs to sit on. */
void campfire(Work& to, V3 at);
void join(Mesh& to, const Mesh& from);
/** The town wall, where there is one. */
Work ramparts(const TownMap& map);
/** A lamp hung in a tree, for finding the way home by. */
void treeLamp(Work& to, V3 at, uint32_t seed);
}  // namespace hz::masonry
