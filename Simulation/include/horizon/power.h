// Who holds power, and what they do to keep it. A power is made of real people: it has
// a leader, sworn members in several settlements, a purse, enemies and a reputation. It acts
// only through its members, and what the public knows of that is only what somebody saw.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class PowerKind : uint8_t { House, Guild, Hands, Temple, Outlaw, Count };
enum class Plot : uint8_t { None, Alms, Feast, Recruit, Bribe, Racket, Buyout, Slander, Burn, Raid, Beating, Murder, Pact, Truce, Strike, Seize, Topple, Count };
constexpr int kPlots = static_cast<int>(Plot::Count);
enum Rank : uint8_t { RankNone, Sworn, Captain, RightHand, Leader };

struct Power {
  PowerKind kind = PowerKind::House; std::string name; bool standing = true;  // the name as it reads mid-sentence: "House Thorne", "the Crows"
  int16_t house = -1, mark = -1, seat = 0; int16_t since = 0;                 // mark: where outlaws hide
  int32_t lead = -1; float coin = 0, heat = 0;                                // heat: how badly the watch wants them
  int32_t members = 0, fellDay = 0; std::vector<int32_t> last;                // the day each kind of plot was last tried
  std::vector<float> hold;                                                    // share of each settlement they have a grip on, 0..100
  std::vector<float> stance;                                                  // towards every other power, -100..100
};

struct Scheme { int32_t id = 0; Plot plot = Plot::None; int16_t by = 0, town = 0, foe = -1; int32_t agent = -1, target = -1; int32_t place = -1; int32_t due = 0; bool ordered = false, betrayed = false; };
struct Racket { int16_t by = 0, town = 0; int32_t business = -1; };

// What happened, as the power itself knows it. `open`: the public knows it too.
struct Deedlog { int32_t day = 0; int16_t by = -1, town = -1, foe = -1; uint8_t weight = 1; bool open = false; std::string text; };

enum class TaskKind : uint8_t { None, Message, Threaten, Whisper, Give, Steal };
struct Task { TaskKind kind = TaskKind::None; int16_t town = 0; int32_t soul = -1, place = -1, given = 0, due = 0; };

struct Powers {
  std::vector<Power> list; std::vector<Scheme> schemes; std::vector<Racket> rackets; std::vector<Deedlog> log;
  std::vector<int16_t> ruler;                  // who has the strongest grip on each settlement, or -1
  std::vector<int16_t> pocket; std::vector<int32_t> pocketed;  // whose money each mayor has taken, and which mayor that was
  int16_t crown = -1; int32_t lord = -1; int32_t crownDay = 0;  // whoever sits in the High Hall
  int32_t nextScheme = 1, lastFire = 0, lastKilling = 0;
  uint64_t dice = 1;
  // --- the player
  int16_t mine = -1; uint8_t rank = 0; float favour = 0; std::vector<float> regard; Task task;
  std::vector<int32_t> seen;                   // last event in each town checked for the player's doings

  bool rules(int power, int town) const { return power >= 0 && ruler[static_cast<size_t>(town)] == power; }
  float stance(int a, int b) const { return a < 0 || b < 0 || a == b ? 0 : list[static_cast<size_t>(a)].stance[static_cast<size_t>(b)]; }
};

const char* plotName(Plot p);
const char* powerKindName(PowerKind k);
const char* rankName(PowerKind k, int rank);

}  // namespace hz
