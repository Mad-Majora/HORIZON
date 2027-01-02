#pragma once

// The small things that live in the old places: rats, bats and spiders. Plain C++ with no Unreal in it.
#include "HorizonFigure.h"

namespace hz::vermin
{
enum class Part : uint8_t { Rat, Bat, Wing, Spider, Leg, Count };
constexpr int Parts = static_cast<int>(Part::Count);
/** Centimetres, around the joint. X is forward. A wing and a leg reach out along Y. */
figure::Mesh shape(Part part);
constexpr int Legs = 8;
/** Where each leg of a spider is. Stride counts full steps, ready and swipe are as in figure::assemble. */
figure::Joint leg(int which, float stride, float pace, float ready, float swipe);
/** The left wing, or the right. */
figure::Joint wing(int side, float beat);
}  // namespace hz::vermin
