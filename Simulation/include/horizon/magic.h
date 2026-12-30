// A few people can do what cannot be done. It costs them, it runs in families, and it frightens
// the neighbours. What a town makes of it depends on its past, its temple and what it has seen lately,
// and a frightened town does not always blame the right person.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class Gift : uint8_t { Mend, Sight, Weather, Dead, Curse, Fire, Count };
constexpr int kGifts = static_cast<int>(Gift::Count);
enum class Renown : uint8_t { Hidden, Whispered, Known };

struct Gifted { int32_t soul = -1; Gift gift = Gift::Mend; Renown renown = Renown::Hidden; float power = 20, strain = 0; int32_t since = 0; int16_t wonders = 0, harms = 0; };
struct Haunting { int32_t id = 0; int16_t town = 0; Id who = None, place = None, by = None; int32_t since = 0; bool known = false; };  // by: whoever killed them, which only they can say
struct Hex { int16_t town = 0; Id who = None; int32_t by = -1, until = 0; };
struct Dread { int16_t town = 0; int32_t soul = -1; float heat = 0; };                                          // what a town suspects somebody of
struct Charge { int16_t town = 0; int32_t soul = -1, accuser = -1, due = 0; };
struct Exile { int16_t town = 0; int32_t soul = -1; int16_t mark = -1; int32_t since = 0, until = 0; };  // mark: the old place they live at now

struct Magic {
  std::vector<Gifted> gifted; std::vector<Haunting> haunts; std::vector<Hex> hexes; std::vector<Dread> dread; std::vector<Charge> charges; std::vector<Exile> exiles;
  std::vector<float> temper;                  // each settlement: -100 drives them out .. 100 kneels to them
  std::vector<float> fear;                    // 0..100, how badly it wants somebody to blame
  std::vector<int32_t> seen;                  // last event in each town that has been weighed up
  int32_t next = 1; uint64_t dice = 1;
  // the player
  float known[kGifts] = {}; float strain = 0; // how much of each gift they have, 0..100
  int32_t blessed = 0, lesson = 0;            // blessed until this day; the day they were last taught
  int32_t wonders = 0, laid = 0, banished = 0, cleared = 0;
  const Gifted* find(int32_t soul) const { for (const Gifted& g : gifted) if (g.soul == soul) return &g; return nullptr; }
  const Exile* exile(int32_t soul) const { for (const Exile& e : exiles) if (e.soul == soul) return &e; return nullptr; }
  const Exile* banned(int32_t soul, int town) const { for (const Exile& e : exiles) if (e.soul == soul && e.town == town) return &e; return nullptr; }
};

enum class Plea : uint8_t { Deny, Confess, Pay };
const char* giftName(Gift g);                 // "mending"
const char* giftText(Gift g);                 // what it does, and what it costs
const char* temperName(float temper);

}  // namespace hz
