// What lives between the settlements. Herds graze and move on, packs follow them, and a few
// older things keep to the hills and the ruins. They are fed, hungry, bold or afraid, and
// what they do to people is remembered, priced and sometimes avenged.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class Beast : uint8_t { Hare, Deer, Boar, Goat, Aurochs, Wolf, Bear, Troll, Gryphon, Wight, Wyrm, Serpent, Count };
constexpr int kBeasts = static_cast<int>(Beast::Count);
enum class Roam : uint8_t { Graze, Travel, Flee, Hunt, Rest, Den, Prowl };

struct Band {                     // animals that live together
  int32_t id = 0; Beast kind = Beast::Deer; Roam act = Roam::Graze;
  float x = 0, y = 0, px = 0, py = 0;         // in cells: where they will be at the end of this hour, and where they began it
  int16_t denX = 0, denY = 0, goX = -1, goY = -1;
  int32_t count = 1; float fed = 70;
  float harm = 0; int16_t foe = -1;           // what they have lately done to people, and the settlement that suffered most
  int32_t kills = 0; int16_t legend = -1;     // the name people gave it
};

struct Hunt { int32_t id = 0; int16_t town = 0; int32_t band = 0; std::vector<Id> party; float x = 0, y = 0; Minute departT = 0, thereT = 0, homeT = 0; bool back = false, paid = false; float meat = 0; int32_t slain = -1; };  // slain: what they brought down, or -1
struct Bounty { int16_t town = 0; int32_t band = 0; float coin = 0; int32_t day = 0; };
struct Report { int16_t town = 0; int32_t band = 0, code = 0; int16_t x = 0, y = 0; int32_t day = 0; };  // where people last heard it was
struct Lost { int16_t town = 0; Id who = None; int32_t code = 0, due = 0; };                          // dead on the road, and nobody at home knows yet

enum class Way : uint8_t { Stalk, Trap, Fight };
enum class Stance : uint8_t { Fight, Run, Hide, Feed };

struct Wilds {
  std::vector<Band> bands; std::vector<Hunt> hunts; std::vector<Bounty> bounties; std::vector<Report> reports; std::vector<Lost> lost;
  std::vector<std::string> legends;
  std::vector<float> grass;                   // 0..100 for every block of land
  std::vector<float> dread;                   // how afraid each settlement is of the road, 0..100
  int32_t next = 1; uint64_t dice = 1;
  float craft = 5;                            // how good a hunter the player has become, 0..100
  int32_t facing = -1; int16_t bound = -1;    // what stands in the player's way, and where they were going
  int32_t eaten = 0, taken = 0, killed = 0;   // by predators, by hunters, and people killed by beasts
  const Band* find(int32_t id) const { for (const Band& b : bands) if (b.id == id) return &b; return nullptr; }
};

constexpr int kFatal = 1 << 16;
inline int beastCode(Beast k, int legend, bool fatal) { return static_cast<int>(k) + (legend + 1) * 16 + (fatal ? kFatal : 0); }
const char* beastName(Beast k, bool many);                                    // "wolf", "wolves"
std::string beastGroup(Beast k, int count);                                   // "a pack of wolves"
bool dangerous(Beast k);
bool monstrous(Beast k);

}  // namespace hz
