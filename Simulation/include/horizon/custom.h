// How people do things: what they say at the door, what happens when a child is born, how they marry,
// and what they compete at when there is a festival. Every people brought its own ways to the Vale.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class Culture : uint8_t { Bretonnia, Nordheim, Imperium, Exalia, Shadowvale, Hyboria, Qairi, Aetherhold, Genas, Everton, Count };
Culture cultureOf(Folk f);                          // whose ways they keep
struct Ways { const char *hello, *bye, *insult, *birth, *grown, *wed, *music, *verse, *food; };
const Ways& waysOf(Culture l);
const char* festivalName(Season s);
constexpr int festivalDay(Season s) { return s == Season::Autumn ? 69 : s == Season::Winter ? 62 : 41; }  // of the season

enum class Contest : uint8_t { Race, Bout, Dice, Story, Music, Duel, Count };   // Duel is between mages, and harmless if it goes well
constexpr int kContests = static_cast<int>(Contest::Count);
const char* contestName(Contest c);           // "the storytelling"
constexpr int contestHour(Contest c) { return c == Contest::Race ? 16 : c == Contest::Bout ? 17 : c == Contest::Dice ? 18 : c == Contest::Story ? 19 : c == Contest::Music ? 20 : 17; }

struct Win { int32_t day = 0; int16_t town = 0; Contest what = Contest::Race; int32_t soul = -1; uint8_t field = 0; std::string name; };  // field: how many took part
struct Oath { int32_t a = -1, b = -1, day = 0; };                                // two people who swore themselves kin
struct Customs {
  std::vector<Win> wins;                      // the newest last
  std::vector<Oath> kin;
  float knack[kContests] = {};                // how good the player has become, 0..100
  int32_t entered[kContests] = {}, won[kContests] = {};  // entered: the day they put their name down
  int32_t shown = -1; std::vector<int32_t> heard;         // the day they last performed, and how often each town has heard them
  uint64_t dice = 1;
  bool sworn(int32_t a, int32_t b) const { for (const Oath& o : kin) if ((o.a == a && o.b == b) || (o.a == b && o.b == a)) return true; return false; }
};
struct Invite { int index = 0; GatherKind kind = GatherKind::Festival; Id place = None, a = None, b = None; Minute start = 0, end = 0; bool close = false; };  // close: somebody there would mind if you didn't come

}  // namespace hz
