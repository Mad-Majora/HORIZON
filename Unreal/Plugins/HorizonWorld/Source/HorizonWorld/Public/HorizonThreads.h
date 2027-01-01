#pragma once

// What casting looks like. Threads of Mana are drawn out of the air to the hands, and then become the thing itself.
// Light magic is pale gold and slow. Dark magic is violet with black edges, and jerks. The rest takes the colour of what it touches.
// Plain C++ with no Unreal in it. Metres, Z up.

#include "HorizonFigure.h"

namespace hz::weaving
{
struct Cast
{
	int a = 0, b = 0;            // schools of magic, in the order of hz::School. A spell of one's own can have two
	uint32_t seed = 1;
	figure::V3 hands, ahead{1, 0, 0};  // ahead: level, and one metre long
	figure::V3 aim;              // the middle of whoever it is for, or the ground it is for
	figure::V3 self;             // the ground the caster stands on
	bool fails = false;          // it gets as far as the fingertips
};
/** Ribbons that face the viewer. Across runs from 0 to 1 over a ribbon's width, and dark is how black its edges are. */
struct Ribbons { std::vector<figure::V3> at, colour; std::vector<float> fade, across, dark; std::vector<int32_t> faces; };

inline constexpr float Gather = 1.5f, Whole = 4.6f;  // seconds: until the spell leaves the hands, and until nothing is left of it

Ribbons weave(const Cast& cast, float seconds, figure::V3 eye);
/** The colour a school's threads have, and how hard its light shines at a moment, from 0 to 1. */
figure::V3 colour(int school);
float shine(float seconds);
/** Where the light of it is just then: at the hands, and later where it lands. */
figure::V3 heart(const Cast& cast, float seconds);
bool isDark(int school);
}
