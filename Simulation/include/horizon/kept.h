// Animals that live with people, and how they come to. Each has its own nature, remembers how it has been treated,
// and belongs to somebody: a dog waits for an owner who does not come home. Wild ones can be won over a little at a
// time, or taken by force, which is quicker and is paid back later. Gryphons have to be raised from the egg.
#pragma once
#include "horizon/wild.h"

namespace hz {

// Stored in saves, so new ones go last.
enum class Kin : uint8_t { Dog, Cat, Horse, Falcon, Pig, Wolf, Bear, Boar, Deer, Goat, Aurochs, Gryphon, Serpent, Count };
constexpr int kKins = static_cast<int>(Kin::Count);
const char* kinName(Kin k);                         // "dog"
std::string kinGroup(int kind);                     // "a dog"
bool ridden(Kin k);                                 // big enough to carry somebody
Kin kinOf(Beast b);                                 // Count when it can never be tamed

enum class Care : uint8_t { Feed, Sit, Train, Strike, Count };
enum class Manner : uint8_t { Bait, Patience, Rope, Count };  // how to go up to a wild one

struct Animal {
  int32_t id = 0; Kin kind = Kin::Dog; std::string name; bool female = false; uint8_t coat = 0;
  float bold = 0, warm = 0;                         // its nature, -1..1: how much it dares, and how easily it takes to people
  int32_t born = 0; int32_t owner = -1;             // owner: a soul, or -1 for nobody
  int16_t town = 0;                                 // where it lives; one that is with the player is wherever they are
  float trust = 50, fed = 80, skill = 0, grudge = 0, hurt = 0;  // 0..100, but hurt is 0..1. Trust is in its owner
  float drawn = 0;                                  // how far the player has won over one that is waiting for somebody else
  int32_t waits = -1, since = 0;                    // the soul it is waiting for, and from what day
  int32_t careDay = -1; uint8_t cared = 0;          // what has been done for it that day, one bit for every Care
  bool with = false;                                // following the player
};
struct Wooing { int32_t band = 0; float trust = 0; int32_t day = 0; };

struct Animals {
  std::vector<Animal> list; std::vector<Wooing> wooed;
  int32_t next = 1, riding = -1, hatches = 0;       // riding: the animal under the player. hatches: the day their egg does, or 0
  std::string news;                                 // the last thing that happened to one of the player's
  int32_t newsDay = -1000;
  uint64_t dice = 1;
  const Animal* find(int32_t id) const { for (const Animal& a : list) if (a.id == id) return &a; return nullptr; }
};
struct AnimalSale { Kin kind = Kin::Dog; int price = 0; };

}  // namespace hz
