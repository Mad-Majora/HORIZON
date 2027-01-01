// What everybody in the Vale is afraid of. An old queen is dying without naming an heir, two
// houses want her chair, and a neighbour on either side would like a say in it. Nobody is
// simply right, and how it ends is different in every world.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class Reign : uint8_t { Dying, Empty, War, Settled };
enum class Ending : uint8_t { None, Named, Wed, Yielded, Won };   // how the next ruler came to be chosen
enum class Cause : uint8_t { Valcourt, Ysmere, Peace, Count };    // what somebody can stand up and speak for
constexpr int kBanners = 4;                                       // who a soldier is fighting for: Valcourt, Ysmere, the Empire, the Union

struct Soldier { int32_t soul = 0; int16_t town = 0; Id who = None; uint8_t banner = 0; int32_t since = 0; };
struct Word { int32_t day = 0; int16_t town = -1; std::string text; };  // news of the crown. town -1: it concerns everyone

struct Strife {
  Reign reign = Reign::Dying; Ending ending = Ending::None; int8_t heir = -1;  // heir: 0 Valcourt, 1 Ysmere
  float queen = 60;                                               // what is left of her, 0..100
  float heat = 60;                                                // how close it feels, 0..100
  float arms[2] = {40, 40};                                       // what each house could put in the field, 0..100
  int32_t since = 0, nextBattle = 0, battles[2] = {};             // the day the present state of things began
  int16_t pew[2] = {-1, -1};                                      // the two great families of the region, and which side each is on
  std::vector<Soldier> gone; std::vector<Word> words;
  int32_t dead = 0, home = 0; float levied = 0;                   // since the beginning
  float regard[2] = {}; int32_t spoke = -9;                       // what the two houses think of the player
  uint64_t dice = 1;
};

const char* causeName(int cause);                                 // "House Valcourt"
const char* bannerName(int banner);

}  // namespace hz
