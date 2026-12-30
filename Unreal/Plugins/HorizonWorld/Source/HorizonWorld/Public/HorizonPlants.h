#pragma once

// Trees, bushes, flowers, rocks and the great landmarks, as painted shapes.
// Plain C++ with no Unreal in it, so it can be drawn and tested on its own.
// Metres. Z is up and the ground is at zero. Colours are multiplied by the dye of each copy where a shape is a leaf.
#include "HorizonFigure.h"

namespace hz::plants
{
using figure::Mesh;
using figure::V3;

/** Wood has colours of its own. Leaves are painted around white, for a dye. */
struct Plant { Mesh wood, leaf; };

enum class Tree : uint8_t { Oak, Birch, Pine, Fir, Snag, Count };
constexpr int Trees = static_cast<int>(Tree::Count);
constexpr int Shapes = 3;  // how many different ones there are of each
/** About ten metres tall. Far ones are simple enough to draw by the thousand. */
Plant tree(Tree kind, int which, bool far);

enum class Herb : uint8_t { Grass, Bush, Fern, Flower, Reed, Count };
constexpr int Herbs = static_cast<int>(Herb::Count);
Plant herb(Herb kind, int which);

/** Something seen from far away that people steer by. */
enum class Sight : uint8_t { Keep, Ring, Ribs, Obelisk, Arch, Needles, GreatTree, Count };
constexpr int Sights = static_cast<int>(Sight::Count);
/** Stands on level ground and reaches some metres below it. Dice makes each one different. */
Plant sight(Sight kind, uint32_t dice);
}  // namespace hz::plants
