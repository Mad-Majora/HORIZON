// All magic draws on one source, the Mana. Anyone can learn it: about one in ten tries, one in a
// hundred is any good, and one in a thousand is a proper mage. Kind magic pulls the Mana towards the
// Light and cruel magic towards the Dark, for everybody, and whichever way it leans makes that kind
// of magic stronger. What a town makes of it depends on its past, its temple and what it has seen
// lately, and a frightened town does not always blame the right person.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class School : uint8_t { Mend, Sight, Weather, Dead, Curse, Fire, Enchant, Ward, Grow, Glamour, Count };
constexpr int kSchools = static_cast<int>(School::Count);
enum class Renown : uint8_t { Hidden, Whispered, Known };

struct Mage { int32_t soul = -1; School school = School::Mend; Renown renown = Renown::Hidden; float power = 20, strain = 0; int32_t since = 0; int16_t wonders = 0, harms = 0; float reach = 60; int32_t taughtBy = -1; };  // reach: as good as they will ever be; taughtBy: who showed them, or -1 for a book
struct Haunting { int32_t id = 0; int16_t town = 0; Id who = None, place = None, by = None; int32_t since = 0; bool known = false; };  // by: whoever killed them, which only they can say
struct Hex { int16_t town = 0; Id who = None; int32_t by = -1, until = 0; };
struct Warding { int16_t town = 0; Id place = None; int32_t until = 0; float power = 0; };  // no fire, ill wish or restless dead gets in easily
struct Spell { std::string name; School a = School::Mend, b = School::Mend; float skill = 10; int32_t cast = 0; };  // one the player made up
struct Dread { int16_t town = 0; int32_t soul = -1; float heat = 0; };                                          // what a town suspects somebody of
struct Charge { int16_t town = 0; int32_t soul = -1, accuser = -1, due = 0; };
struct Exile { int16_t town = 0; int32_t soul = -1; int16_t mark = -1; int32_t since = 0, until = 0; };  // mark: the old place they live at now

struct Magic {
  std::vector<Mage> mages; std::vector<Haunting> haunts; std::vector<Hex> hexes; std::vector<Dread> dread; std::vector<Charge> charges; std::vector<Exile> exiles;
  std::vector<float> temper;                  // each settlement: -100 drives them out .. 100 kneels to them
  std::vector<float> fear;                    // 0..100, how badly it wants somebody to blame
  std::vector<int32_t> seen;                  // last event in each town that has been weighed up
  float mana = 0;                             // -100 all Dark .. 100 all Light, and never quite either
  std::vector<Warding> wards;
  int32_t next = 1; uint64_t dice = 1;
  // the player
  float known[kSchools] = {}; float strain = 0; // how much of each gift they have, 0..100
  int32_t blessed = 0, lesson = 0;            // blessed until this day; the day they were last taught
  std::vector<Spell> spells;
  int32_t shining = 0; float shine = 0;       // a glamour on the player, until this minute's hour, and how strong
  int32_t wonders = 0, laid = 0, banished = 0, cleared = 0;
  const Mage* find(int32_t soul) const { for (const Mage& g : mages) if (g.soul == soul) return &g; return nullptr; }
  const Exile* exile(int32_t soul) const { for (const Exile& e : exiles) if (e.soul == soul) return &e; return nullptr; }
  const Exile* banned(int32_t soul, int town) const { for (const Exile& e : exiles) if (e.soul == soul && e.town == town) return &e; return nullptr; }
};

enum class Plea : uint8_t { Deny, Confess, Pay };
float schoolLean(School g);                   // which way it pulls the Mana: 1 Light, -1 Dark
float potency(School g, float mana);          // how much better or worse it works just now
const char* manaName(float mana);             // what the Mana-warden chalks up in the square
std::string threads(School g);                // what anyone can see before it lands
const char* schoolName(School g);                 // "mending"
const char* schoolText(School g);                 // what it does, and what it costs
const char* temperName(float temper);

}  // namespace hz
