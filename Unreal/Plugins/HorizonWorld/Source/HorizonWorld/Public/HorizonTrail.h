#pragma once

// Following an animal: the line it took across country, and the marks it left. Plain C++ in metres.

#include <string>
#include <vector>

#include "HorizonFigure.h"
#include "horizon/wild.h"

namespace hz { class Country; }

namespace hz::trail
{
struct Mark { float x = 0, y = 0, yaw = 0; bool wet = false; };  // yaw in radians. Wet: under water, where nothing shows

/** False for what swims or flies, and leaves nothing to follow. */
bool leaves(Beast kind);

/** Laid a little at a time, just ahead of whoever follows, so that it always leads to where the animals have got to since. */
struct Trail
{
	int band = -1;
	Beast kind = Beast::Deer;
	std::vector<Mark> marks;
	int best = 0;  // how far along it somebody has come

	static constexpr float Step = 1.7f;    // between one mark and the next
	static constexpr float Close = 20.0f;  // it ends this far from where they are

	/** Begins just outside the nearest settlement to these feet, on the side where the animals are, or underfoot in open country. */
	void begin(const Country& country, int of, Beast what, Vec2 feet, Vec2 quarry);
	void follow(const Country& country, Vec2 feet, Vec2 quarry);
	/** The mark nearest these feet, and how far off it is. */
	int nearest(Vec2 feet, float& away) const;
	/** What somebody who stands here can tell. */
	std::string read(Vec2 feet, Vec2 quarry, int count) const;
};

/** What one animal or a few of them leave in a step or two, along x, flat on the ground. */
figure::Mesh print(Beast kind);
}  // namespace hz::trail
