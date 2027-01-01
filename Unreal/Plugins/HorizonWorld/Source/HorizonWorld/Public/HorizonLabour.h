#pragma once

// A day's work, done by hand: what each trade does, one thing after another, and how well a stroke falls.
// Plain C++ in metres, in the town's own measure.

#include <cstdint>
#include <vector>

#include "HorizonFigure.h"
#include "horizon/types.h"

namespace hz { class Town; }

namespace hz::labour
{
using figure::Mesh;
using figure::V3;
/** Strike: press as the mark crosses the middle. Hold: keep it pressed, and let go in time. Carry: only walk there. */
enum class Move : uint8_t { Strike, Hold, Carry };
enum class Tool : uint8_t { None, Hammer, Knife, Spade, Axe, Broom, Ladle, Sack, Count };
/** What flies off when a stroke lands. */
enum class Dust : uint8_t { None, Sparks, Flour, Chips, Earth, Water, Glint, Count };
struct Step
{
	const char* what;   // "hammer it flat"
	const char* where;  // "the anvil"
	FurnKind at;        // Count is out of doors
	Move move;
	int times;
	float pace;         // seconds for the mark to cross, or to fill
	Tool tool;
	Dust dust;
};
/** What a trade does, in order, and then over again. */
const std::vector<Step>& craft(BizKind trade);

/** Somewhere to do it: the middle of the top, and the corners of what has to be reached. */
struct Spot { V3 at, low, high; };
/** All the places for it in a workplace. Out of doors there can be hundreds. */
std::vector<Spot> spots(const Town& town, Id workplace, BizKind trade, const Step& step);

/** One step while it is being done. */
struct Bout
{
	Step step{};
	float skill = 0, clock = 0, total = 0, last = 0;  // skill from 0 to 100, scores from 0 to 1
	int done = 0;
	bool held = false, going = false;

	void begin(const Step& what, float skilled);
	/** Returns true when a stroke ended by itself, held for too long. */
	bool tick(float seconds);
	/** Each returns true when a stroke ended. Its score is in last. */
	bool press();
	bool release();
	float mark() const;    // where the mark is, from 0 to 1
	float low() const;     // and where it should be
	float high() const;
	bool over() const { return going && done >= step.times; }
	float care() const { return done > 0 ? total / static_cast<float>(done) : 0; }
private:
	bool land(float where);
};

/** The handle runs up from the hand at the middle of things, and the working end is at the top, facing forward along x. */
Mesh shape(Tool tool);
}
