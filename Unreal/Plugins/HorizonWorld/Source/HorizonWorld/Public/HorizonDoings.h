#pragma once

// What the player can do at this moment, as short lists to choose from. Plain C++, so it can be tried without Unreal.

#include "horizon/region.h"

#include <functional>
#include <string>
#include <vector>

namespace hz
{
struct Doing
{
	std::string label;
	std::function<DeedResult()> act;
	bool dark = false;  // people will hold it against you
};

struct Sheet
{
	std::string title, note;
	std::vector<Doing> list;  // never more than nine
};

/** With the person in front of the player. `other` is somebody else they may speak of, or None. */
std::vector<Sheet> doingsWith(Region& region, Id person, Id other);
/** With nobody in front of them. `landmark` is the one they stand at, or -1, and `plot` the empty building plot, or None. */
std::vector<Sheet> doingsHere(Region& region, int landmark, Id plot = None);
}
