#pragma once

// The two moons. The great one cracked long ago, and the dust of it became its ring. Plain C++, like the other shapes.

#include "HorizonFigure.h"

namespace hz::heavens
{
/** A moon ten metres in radius, with the side that people see towards +X. */
figure::Mesh moon(bool cracked);
/** The ring about the great moon, to the same scale. */
figure::Mesh ring();
/** All the stars, ten metres away in every direction. */
figure::Mesh stars();
}
