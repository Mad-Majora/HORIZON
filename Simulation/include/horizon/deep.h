// The old places: what is left of lost villages, watchtowers, holy houses, graves and lairs.
// Each is laid out room by room from who built it and how it ended, and is the same place
// for everyone: what one person takes from it is gone, and whoever is lost there can be found.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class HallKind : uint8_t { Gate, Street, Cottage, Forge, Barn, Temple, Cellar, Crypt, Passage, Shaft, Gallery, Gatehouse, Yard, GreatHall, Barracks, Armoury, Chapel, Cells, Store,
  Mound, Ring, Graves, Tomb, Mouth, Tunnel, Cavern, Pool, Bones, Den, Hoard, Porch, Nave, Cloister, Ossuary, Shrine, Secret, Count };
enum class GapKind : uint8_t { Open, Stair, Rubble, Locked, Hidden };
enum class TrapKind : uint8_t { None, Floor, Stones, Bolt, Air };
enum class RelicKind : uint8_t { Coins, Ring, Cup, Chain, Sword, Book, Letter, Toy, Tools, Bone, Key, Stone, Count };  // stones are read where they stand
enum class HauntKind : uint8_t { Rats, Bats, Spiders, Dead, Keeper, Count };
enum class Held : uint8_t { There, Carried, Gone };

struct Hall { HallKind kind = HallKind::Passage; int8_t level = 0, gx = 0, gy = 0; uint8_t look = 0; float x = 0, y = 0, w = 6, h = 6;  // metres
  TrapKind trap = TrapKind::None; bool trapSeen = false, sprung = false, seen = false, been = false; uint8_t searched = 0; };
struct Gap { int16_t a = 0, b = 0; GapKind kind = GapKind::Open; bool shut = false; };                 // shut: rubble, a lock, or a door nobody has noticed
struct Relic { RelicKind kind = RelicKind::Coins; int16_t hall = 0; bool hidden = false, read = false; Held held = Held::There; float worth = 0; int32_t figure = -1; int16_t house = -1; uint8_t look = 0; };
struct Haunt { HauntKind kind = HauntKind::Rats; int16_t hall = 0, count = 1; int32_t figure = -1; bool seen = false, gone = false; };
struct Delve { std::vector<Hall> halls; std::vector<Gap> gaps; std::vector<Relic> relics; std::vector<Haunt> haunts; int32_t visits = 0, lastDay = 0; };

// People of the settlements who go to see for themselves, and those who do not come back.
struct Venture { int32_t id = 0; int16_t town = 0, delve = 0; std::vector<Id> party; Minute departT = 0, thereT = 0, homeT = 0; bool back = false; int8_t result = 0; float coin = 0; };
struct Missing { int16_t town = 0, delve = 0, hall = 0; Id who = None; int32_t since = 0, until = 0; bool dead = false, found = false; };

struct Depths {
  std::vector<Delve> delves;                  // one for each of the chronicle's marks
  std::vector<Venture> ventures; std::vector<Missing> missing;
  int32_t next = 1; uint64_t dice = 1;
  // the player, when they are inside one
  int16_t inside = -1, at = 0, was = 0;       // which place, which hall, and the hall before it
  std::vector<Id> party; int32_t light = 0;   // companions from the player's town, and minutes of torchlight left
  int32_t haunt = -1, band = -1;              // what has noticed them
  Minute since = 0;
  std::vector<int32_t> slain;                 // beasts killed inside; nobody hears of it until the player is home
  bool rested = false;                        // laid someone to rest
  float nerve = 5;                            // how good at this the player has become, 0..100
  int32_t found = 0, perished = 0, rescued = 0;
  // Those who have said they will come along when the player walks out of town, and are with them once they have. Kept apart from party, who are inside with them.
  std::vector<Id> company; int16_t companyTown = -1; int32_t companyDay = 0;
  bool together = false, delved = false;      // out with the player, and been inside something with them
};

constexpr int relicId(int delve, int relic) { return delve * 256 + relic; }
const char* hallName(HallKind k);

}  // namespace hz
