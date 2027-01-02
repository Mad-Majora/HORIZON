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
	int school = -1, other = -1;  // for magic: which kinds, so that it can be seen
	Id on = None;                 // and who it is cast on
	int quarry = -1;              // the band whose trail this takes up
};

struct Sheet
{
	std::string title, note;
	std::vector<Doing> list;  // never more than nine
};

/** What the player has taken out to work on, kept from one choice to the next. */
struct Bench
{
	std::vector<int32_t> things;  // 0 is water
	int verb = -1, carried = 0, ways = 0, books = 0;  // the way of working that was picked, and how far each long list has been turned
	std::string next;  // the title of the sheet to show next, when a choice leads to one
};

/** With the person in front of the player. `other` is somebody else they may speak of, or None. */
std::vector<Sheet> doingsWith(Region& region, Id person, Id other);
/** With nobody in front of them. `landmark` is the one they stand at, or -1, and `plot` the empty building plot, or None. */
std::vector<Sheet> doingsHere(Region& region, int landmark, Id plot = None, Bench* bench = nullptr);
}
