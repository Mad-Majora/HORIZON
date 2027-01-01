// A settlement the player starts from nothing. It begins as a camp on bare ground, and what it
// becomes depends on who can be talked into coming, whether they are fed, and how it is run.
#pragma once
#include "horizon/types.h"

namespace hz {

struct Asked { int32_t soul = 0, day = 0; };             // whoever has been asked to come, and lately said no

struct Colony {
  int16_t town = 0; int32_t begun = 0;                   // which settlement, and the day it was founded
  uint8_t stage = 0;                                     // 0 a camp, 1 a hamlet, 2 a village
  bool led = true;                                       // the player still decides; false once the people have chosen somebody else
  uint8_t tax = 1; bool open = true, pot = true;         // tax: none, light or heavy. open: anyone may come. pot: the chest feeds whoever is hungry
  float word = 60;                                       // how much it is being talked about elsewhere, 0..100
  float plenty = 12;                                     // days' food for one person that the wild country round it gives in a day
  Id project = None; float hours = 0, done = 0; bool chosen = false;  // what is being raised, and whether the player chose it
  float hired = 0;                                       // coins paid yesterday to carpenters from elsewhere
  int32_t hungry = 0;                                    // days running that somebody has gone short
  int32_t shiftDay = -1, shifts = 0;
  std::vector<Asked> asked;
  std::vector<std::string> diary;                        // the newest last
};
struct Realm { std::vector<Colony> list; uint64_t dice = 1; int32_t changes = 0; };  // changes: goes up whenever something new stands somewhere, or a road is made

const char* colonyStage(int stage);                      // "camp"

}  // namespace hz
