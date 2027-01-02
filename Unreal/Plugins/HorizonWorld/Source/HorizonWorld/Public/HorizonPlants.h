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
struct Plant { Mesh wood, leaf, glow; };  // glow shines by itself, at night

enum class Tree : uint8_t { Oak, Birch, Pine, Fir, Snag, Count };
constexpr int Trees = static_cast<int>(Tree::Count);
constexpr int Shapes = 3;  // how many different ones there are of each
/** About ten metres tall. Far ones are simple enough to draw by the thousand. */
Plant tree(Tree kind, int which, bool far);

enum class Herb : uint8_t { Grass, Bush, Fern, Flower, Reed, Count };
constexpr int Herbs = static_cast<int>(Herb::Count);
Plant herb(Herb kind, int which);

/** A wide tuft of glowgrass, with colours for a light of its own. */
Mesh glowgrass(int which);

/** Something seen from far away that people steer by. In the order of hz::LandmarkKind. */
enum class Sight : uint8_t { Ruin, Spears, Bones, Rest, Watch, Horn, Needles, Arch, Falls, Elder, Table, Stack, SkyStone, StoneWood, Terraces, Ring, Stair, Giant, Colossus, Beacon, Bell, Span, Tomb, Harp, Lantern, Count };
constexpr int Sights = static_cast<int>(Sight::Count);
/**
 * Stands on level ground and reaches some metres below it. Each looks the way landmarkText() in the simulation tells it,
 * which has two or three ways for most kinds, chosen by look. X runs along a bridge, and away from the cliff of a waterfall.
 */
Plant sight(Sight kind, int look, bool ruined);
/** The room at the top of the Lantern Spire, in its own metres: its floor, the head of the stair, where somebody who has come up it stands, and where they stand below, outside the door. The hollow is in the middle. */
inline constexpr float SpireFloor = 64.3f, SpireStair = 2.1f, SpireArrives = 1.3f, SpireDoor = 10.9f;
/** Which look and state make a different shape, so that alike ones are only made once. */
int sightShape(Sight kind, int look, bool ruined);
}  // namespace hz::plants
