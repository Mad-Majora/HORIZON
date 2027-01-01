// The things people steer by: what stands on the skyline, who put it there, and what is said about it.
// The simulation decides which landmarks there are and where. How they look is up to whoever draws them.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class LandmarkKind : uint8_t {
  Ruin, Spears, Bones, Rest, Watch,                                                  // the old places, in the order of MarkKind
  Horn, Needles, Arch, Falls, Elder, Table, Stack, SkyStone, StoneWood, Terraces,    // the land's own
  Ring, Stair, Giant,                                                                // older than anybody's memory
  Colossus, Beacon, Bell, Span, Tomb, Harp,                                          // built, by a family, in a year
  Spire,                                                                             // the Lantern Spire; there is one
  Count };
constexpr int kLandmarkKinds = static_cast<int>(LandmarkKind::Count);
const char* landmarkKindName(LandmarkKind k);        // "standing stones"
constexpr bool landsOwn(LandmarkKind k) { return k >= LandmarkKind::Horn && k <= LandmarkKind::Terraces; }
constexpr bool raised(LandmarkKind k) { return k >= LandmarkKind::Colossus && k <= LandmarkKind::Harp; }

struct Landmark {
  int32_t id = 0;                    // its place in the list; the first ones are the old places, with the same numbers
  LandmarkKind kind = LandmarkKind::Ruin; std::string name;
  int16_t x = 0, y = 0;              // a map cell
  int16_t year = -1, house = -1;     // when it was built and by which family; -1 when nobody knows, or nobody did
  int32_t figure = -1, event = -1;   // whoever it remembers, and what made them build it
  bool ruined = false;
  uint8_t reach = 0;                 // 0: seen from about 3 km. 1: from about 6 km. 2: from half the region
  int16_t town = -1;                 // the settlement that calls it its own
  uint8_t look = 0;                  // any number, for telling two of a kind apart
  uint8_t seen = 0;                  // 1 once the player has stood there
};

struct Sights { std::vector<Landmark> list; };
constexpr float landmarkReach(int reach) { return reach == 0 ? 10.0f : reach == 1 ? 20.0f : 45.0f; }  // in cells

}  // namespace hz
