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
// Who somebody was before they were the player. Stored in saves, so new ones go last.
enum class Origin : uint8_t { Cart, Native, LastName, Apprentice, Woods, Soldier, Runaway, Novice, Household, Count };
const char* originName(Origin o);                      // "Off the cart"
const char* originText(Origin o);                      // what it is like, in a sentence or two
struct Start {
  Origin origin = Origin::Cart; Folk folk = Folk::Human; bool female = false, loves = false;  // loves: for a household, whether the other one is a woman
  int age = 24; int16_t town = 0;                      // age: how old they look, in a human's years
  BizKind trade = BizKind::Count;                      // for an apprentice; Count lets the world choose
  std::string given, family;                           // empty ones are chosen from their people's own names
};
// What is about to end the player: their years, somebody in the night, or the law.
enum class DeathBy : uint8_t { Years, Knife, Rope, Count };
struct Life {
  Origin origin = Origin::Count; int32_t began = 0, tie = -1; int16_t where = 0;  // tie: the soul of whoever mattered most at the start, or -1
  std::string opening, odd;                            // how it began, and the one thing about it that nobody could explain
  int32_t dying = 0, chosen = -1;                      // the day it ends, once they have felt it coming; and the soul of whoever they named
  std::vector<Forebear> line;                          // everyone the player has been, oldest first
  uint64_t dice = 1;
  bool returns = false;                                // chosen by the player: dying is not the end of them, and they get up again
  DeathBy how = DeathBy::Years; int32_t back = 0, backDay = -999;  // how often they have, and the last time
  std::string word;                                    // how it was, the last time
};

struct Heir { int16_t town = 0; Id who = None; int32_t soul = -1; std::string how; };
enum class Suit : uint8_t { AskOut, Evening, Propose, PartWays };

}  // namespace hz
