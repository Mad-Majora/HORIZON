// A house the player raises: a plot, a plan, what it is made of, and whoever turns up to help.
#pragma once
#include "horizon/matter.h"

namespace hz {

enum class Chamber : uint8_t { Bedroom, Kitchen, Storeroom, Workshop, Forge, Loom, Study, GuestRoom, Count };  // what a room is for
constexpr int kChambers = static_cast<int>(Chamber::Count);
const char* chamberName(Chamber c);

struct Plan {
  std::vector<Chamber> ground{Chamber::Bedroom, Chamber::Kitchen}, upper;  // behind the main room, and upstairs; no upstairs when empty
  bool cellar = false;
  Stuff walls = Stuff::Oak, roof = Stuff::Reed;
};
enum class Need : uint8_t { Walls, Roof, Inside, Count };                 // what has to be brought, in the order it is used

struct Dwelling {
  int16_t town = 0; Id place = None; Plan plan;
  float have[3] = {}, work = 0, craft = 0;                                 // materials brought, hours done, and how well (hours times skill)
  int16_t hands = 0; bool done = false;
  int32_t begun = 0, finished = -1, shiftDay = -1, shifts = 0;
  std::vector<Thing> shown;                                                // what is out on the shelves
  std::vector<std::string> diary;                                          // the newest last
};
struct Homestead { std::vector<Dwelling> houses; uint64_t dice = 1; int32_t changes = 0; };  // changes: goes up whenever rooms somewhere are not what they were

}  // namespace hz
