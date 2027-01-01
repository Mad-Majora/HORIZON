// What happened here before anyone now alive was born. The centuries are lived out
// year by year: families marry, quarrel, rule and die, and one thing leads to
// another. What people say about it today depends on whose grandchildren they are.
#pragma once
#include "horizon/types.h"

namespace hz {

struct RegionMap;
struct Site;
struct Road;

constexpr int kHouses = 50;       // families with descendants today; a few more died out
int familyIndex(const std::string& family);          // or -1
const char* familyName(int i);
const char* givenName(bool female, Rng& r);

struct Figure {                   // someone from the past
  int32_t id = 0; std::string given; int16_t house = 0; bool female = false;
  int16_t born = 0, died = 0;     // died 0: left the region and was not heard from again
  int32_t mother = -1, father = -1, spouse = -1;
  int16_t home = 0;               // an index into History::places
  int8_t heart = 0;               // -100 cruel .. 100 kind
  uint8_t epithet = 0; int16_t ruledFrom = 0, ruledTo = 0;
};

struct House { std::string name; int16_t seat = 0, since = 0, gone = 0; int32_t founder = -1; float standing = 0; bool ruled = false; };

struct OldPlace {                 // the settlements of today come first, then the ones that were lost
  std::string name; SiteKind kind = SiteKind::Village; Living living = Living::Farming;
  int16_t x = 0, y = 0, founded = 0, lost = 0; int32_t hero = -1; std::string square;
};

enum class PastKind : uint8_t { Founded, HouseCame, Crowned, Usurped, Council, War, Battle, Siege, Razed, Peace, Plague, Famine, Flood,
  GreatFire, MineFall, Beast, Slain, Abandoned, FeudBegan, Murder, Duel, Burning, MadePeace, Eloped, Revolt, Built, RoadMade, Saint, Song, Recent, Gate, Freed, Count };

struct Past {
  int32_t id = 0; PastKind kind = PastKind::Founded; int16_t year = 0;
  int16_t place = -1; int32_t who = -1, foe = -1; int16_t house = -1, rival = -1;
  int16_t mark = -1; int32_t cause = -1; int32_t number = 0; uint8_t shade = 0, weight = 1;
  std::string text; int16_t town = -1; int32_t soul = -1;   // for things that happened in living memory
};

enum class MarkKind : uint8_t { Ruin, Battlefield, Lair, Shrine, Fort };
struct Mark { MarkKind kind = MarkKind::Ruin; std::string name; int16_t x = 0, y = 0; int32_t event = -1; };

// Whoever is telling a story, and what they would bend.
struct Teller { int house = -1, place = -1; int born = 0; bool child = false; uint64_t wobble = 0; std::vector<int32_t> line; };  // line: parent, grandparent, ...

struct History {
  int from = 0, to = 0;           // years covered before play began
  std::string region;
  std::vector<OldPlace> places; std::vector<House> houses; std::vector<Figure> figures; std::vector<Past> events; std::vector<Mark> marks;
  std::vector<std::string> roads; // a name for each road
  std::vector<float> grudges;     // house by house, 0..100

  void make(uint64_t seed, const RegionMap& map, const std::vector<Site>& sites, const std::vector<Road>& ways, const std::string& name, int year);
  float grudge(int a, int b) const { return a < 0 || b < 0 || a == b || houses.empty() ? 0 : grudges[static_cast<size_t>(a) * houses.size() + static_cast<size_t>(b)]; }
  void setGrudge(int a, int b, float v) { v = clampf(v, 0, 100); grudges[static_cast<size_t>(a) * houses.size() + static_cast<size_t>(b)] = v; grudges[static_cast<size_t>(b) * houses.size() + static_cast<size_t>(a)] = v; }
  bool siblings(int32_t a, int32_t b) const;
  int32_t lastBetween(int a, int b) const;                   // the latest thing that set two families against each other
  std::string lived(const Figure& f) const;                  // "31 to 84", or "before the Concord to 34"
  std::string nameOf(int32_t figure, bool full = true) const;
  std::string tell(const Past& e, const Teller* t = nullptr) const;  // no teller: the chronicle
  std::string whyIt(const Past& e) const;                    // short title, "the feud over the mill race"
  std::vector<int32_t> stories(const Teller& t, int max) const;      // what this person would tell first
  int32_t parentFor(Rng& r, int house, int place, int bornYear, int32_t notThis);  // finds or adds someone to descend from
  std::vector<uint8_t> linked;    // how many people of today each figure is a parent of; not saved
};

}  // namespace hz
