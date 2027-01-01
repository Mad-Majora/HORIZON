#pragma once

// A hall on the day of a trial: who stands where, and who is speaking. Plain C++ in metres, in the town's own measure.

#include <vector>

#include "HorizonFigure.h"
#include "horizon/types.h"

namespace hz { class Town; struct Case; }

namespace hz::court
{
using figure::V3;
enum class Part : uint8_t { Judge, Accused, Guard, Victim, Witness, Watch };
/** What somebody does just now. Hush is standing still and listening, Bow is looking at the floor. */
enum class Way : uint8_t { Sit, Speak, Hush, Bow };
struct Guest { V3 at; float yaw = 0; Way way = Way::Hush; };

/** The long table down the middle of the hall, and the side of it that the street door is on. */
struct Room
{
	bool good = false;
	float x = 0, y = 0, w = 0, h = 0;  // the corner and the size
	V3 middle, toBench, along;         // the middle of the table, the way to the judge's side, and the way down the table
	float half = 0.7f, reach = 4.5f;   // half the table's width and length
	V3 door;
	std::vector<V3> spots;             // for those who came to look, the best first
	/** Two cases can be heard at once, one at each half of the table. */
	float seat(int of, int cases) const { return cases < 2 ? 0 : (of ? 1.0f : -1.0f) * reach * 0.5f; }
};
Room room(const Place& hall, int cases);
Part part(const Town& town, const Case& about, Id who);
/** Which counts those of the same part. Minutes are since the court sat down, and it ends with the verdict. */
Guest guest(const Room& room, Part part, int which, int of, int cases, float minutes, float verdict);
}
