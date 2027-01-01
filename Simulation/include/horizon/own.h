// The player's own life: a home, a trade, a family, and whoever carries on after them.
#pragma once
#include "horizon/types.h"

namespace hz {

// Kept by the town the player lives in.
struct Hearth {
  bool bought = false, hopes = true, regular = true;   // hopes: they would welcome a child. regular: they keep their hours at work without being told
  int32_t rentDue = 0, missed = 0;                     // the day the rent is due, and how many weeks are owing
  int32_t shiftDay = -1, shifts = 0, lastWorked = 0, byHand = 0;  // byHand: minutes worked piece by piece that day
  int32_t eveningDay = -1, teachDay = -1, adoptDay = -999;
};

struct Forebear { int32_t soul = -1; std::string name, heir; int32_t born = 0, ended = 0; int16_t town = 0; bool died = true; };
struct Life {
  int32_t dying = 0, chosen = -1;                      // the day it ends, once they have felt it coming; and the soul of whoever they named
  std::vector<Forebear> line;                          // everyone the player has been, oldest first
  uint64_t dice = 1;
};

struct Heir { int16_t town = 0; Id who = None; int32_t soul = -1; std::string how; };
enum class Suit : uint8_t { AskOut, Evening, Propose, PartWays };

}  // namespace hz
