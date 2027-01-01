// The war for the crown, when it comes up the road. Each house puts one army into the Vale. It eats
// what it is standing on, asks towns to open their gates, and sits down outside when they don't.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class March : uint8_t { Camp, Road, Siege };
struct Host {                                        // an army. At most one for each house
  int8_t side = 0; March doing = March::Camp; bool her = false; std::string captain;
  float men = 0, hurt = 0, cheer = 70, bread = 14;  // hurt: too badly to fight. bread: how many days it will last
  uint8_t guns = 0; int16_t at = 0, to = 0; int32_t since = 0; Minute departT = 0, arriveT = 0;
  float regard = 0; int32_t gentle = 0;              // what the captain thinks of the player, and until when they have promised to pay for what they take
};
struct Hold {                                        // what the war has made of one settlement
  int8_t banner = -1, by = -1; bool shut = false;    // whose flag flies there, who is at the gate, and whether it is shut against them
  int32_t since = 0; float walls = 100, nerve = 60, dead = 0, sway = 0;  // dead: lying unburied. sway: what the player has said about the gate
};
struct Clash { int16_t town = 0; bool storm = false; int8_t side = 0; Minute at = 0; float edge[2] = {}; };  // a battle that everybody can see coming. A storm is an army against a wall

enum class WarDeed : uint8_t { Enlist, Leave, Line, Bow, Stretcher, Champion, LetIn, KeepOut, Walls, Smuggle, Slip, OpenGate, Supply, Plead, Heal, Bury, Terms, Count };
constexpr int kWarDeeds = static_cast<int>(WarDeed::Count);
struct Fought { int32_t day = -1; int16_t town = -1; int8_t won = -1; int32_t dead = 0, folk = 0; bool storm = false; };  // the last battle in the Vale

struct Campaign {
  std::vector<Host> hosts; std::vector<Hold> holds; std::vector<Clash> clashes; int32_t next[2] = {};  // next: when each house can send another
  int32_t fought = 0, taken = 0, stormed = 0, sieges = 0, lifted = 0, folk = 0, raised = 0;  // since it began. folk: townspeople killed
  Fought last; uint64_t dice = 1;
  // --- the player
  int8_t sworn = -1; uint8_t rank = 0, missed = 0; int32_t battles = 0, saved = 0; int8_t part = -1, partSide = -1; int32_t done[kWarDeeds] = {};  // part: how they mean to spend the battle that is about to begin
  const Host* host(int side) const { for (const Host& h : hosts) if (h.side == side) return &h; return nullptr; }
  const Host* in(int town) const { for (const Host& h : hosts) if (h.doing != March::Road && h.at == town) return &h; return nullptr; }
  Hold hold(int town) const { return town >= 0 && town < static_cast<int>(holds.size()) ? holds[static_cast<size_t>(town)] : Hold{}; }
  const Clash* clash(int town) const { for (const Clash& c : clashes) if (c.town == town) return &c; return nullptr; }
};
const char* warRank(int rank);
const char* warDeedName(WarDeed k);                  // "Stand in the front line"

}  // namespace hz
