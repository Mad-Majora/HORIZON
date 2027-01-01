#pragma once

#include "HorizonFigure.h"

#include <vector>

/** How things act on each other: what burns, what spills, what puts it out. Metres and seconds. Plain C++. */
namespace hz::react
{
using figure::V3;

enum class Stuff : uint8_t { Wood, Straw, Clay, Glass, Count };
enum class Fill : uint8_t { None, Water, Oil, Spirits, Count };  // spirits burn faster than oil, and are gone sooner

/** Something loose. Heat is 1 where wood catches, wet and oil are how much it is soaked with, fuel is what is left to burn. */
struct Body
{
	int id = 0;
	V3 at;
	float size = 0.3f, mass = 10;
	Stuff stuff = Stuff::Wood;
	bool roofed = false, moved = true;  // what nobody has moved is used to standing by its hearth
	float lasts = 1;                    // how much longer than its weight says it burns
	float heat = 0, wet = 0, oil = 0, fuel = 1;
	bool burning = false;
};

/** Something spilt. Left runs from 1 to 0 as it burns or dries up. */
struct Pool
{
	V3 at;
	float size = 0, full = 0.6f;  // across, now and when it has run out
	Fill what = Fill::Water;
	bool roofed = false, burning = false, ice = false;
	float heat = 0, left = 1;
};

/** A fire that is not ours to feed: a hearth, or a house. */
struct Flame { V3 at; float reach = 1, strong = 1; bool hearth = false; };

struct Event
{
	enum Kind : uint8_t { Caught, Out, Gone, Hiss } kind;
	int body = -1;  // or -1 for something spilt
	V3 at;
};

struct Air { float rain = 0, windX = 0, windY = 0, warmth = 12; };  // wind in metres a second

struct Scene
{
	std::vector<Body> bodies;
	std::vector<Pool> pools;
	std::vector<Flame> flames;
	std::vector<Event> events;  // since they were last taken away

	void step(float dt, const Air& air);
	/** So many litres poured out here. Water puts out what it reaches, except burning oil, which it spreads. */
	void spill(V3 at, Fill what, float litres, bool roofed, bool alight = false);
	/** Sudden heat, as from a spell. */
	void scorch(V3 at, float reach, float heat);
	/** How much is burning within reach, for whatever stands there. */
	float blaze(V3 at, float reach) const;
};

/** Things to carry and use. */
enum class Ware : uint8_t { Crate, Barrel, Bale, OilJar, Jug, Pail, Lamp, Bottle, Torch, Count };
struct WareInfo { const char* name; Stuff stuff; Fill fill; float litres, kilograms, radius, height; bool breaks; };  // in metres
const WareInfo& ware(Ware which);
/** What it looks like, in centimetres, standing on its foot. Empty for the plain boxes and barrels. */
figure::Mesh wareShape(Ware which);
/** A flat puddle one metre across, with a ragged edge. */
figure::Mesh puddle(int which);
figure::Mesh shard(int which, bool glass);
}  // namespace hz::react
