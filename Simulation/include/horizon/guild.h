// The Five Hands: thieves, assassins, mercenaries, mages and merchants, in every settlement large enough to
// need them. Each is a handful of real people, and each lives on contracts. Nobody invents a contract: somebody
// hates a neighbour, is owed money, has been robbed or is ill, and has the coin to do something about it.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class Hand : uint8_t { Black, Red, Gray, Blue, Gold, Count };
constexpr int kHands = static_cast<int>(Hand::Count);
const char* handName(Hand h);                       // "the Black Hand"
const char* handTrade(Hand h);                      // "thieves"
constexpr bool hiddenHand(Hand h) { return h == Hand::Black || h == Hand::Red; }
const char* handRank(int rank);                     // 1 newcomer, 2 trusted, 3 inner circle

enum class JobKind : uint8_t { Steal, Kill, Guard, Find, Mend, Curse, Carry, Collect, Count };
constexpr Hand handOf(JobKind k) { return k == JobKind::Steal ? Hand::Black : k == JobKind::Kill ? Hand::Red : k == JobKind::Guard || k == JobKind::Find ? Hand::Gray : k == JobKind::Mend || k == JobKind::Curse ? Hand::Blue : Hand::Gold; }
enum class JobState : uint8_t { Open, Taken, Done, Failed };

struct HandMember { int32_t soul = -1; Hand hand = Hand::Black; uint8_t rank = 1; int32_t since = 0, done = 0; };
struct Job {
  int32_t id = 0; JobKind kind = JobKind::Steal; JobState state = JobState::Open; int16_t town = 0, to = -1;  // to: where a parcel is going
  int32_t client = -1, target = -1, taker = -1;     // souls; no client means the Hand itself wants it done
  Id place = None; int32_t ref = -1;                // ref: the case that somebody wants solved
  float pay = 0, sum = 0;                           // pay is already in the Hand's keeping; sum is the debt, or what the parcel is worth
  int32_t posted = 0, due = 0, tried = -1; uint8_t missed = 0;  // tried: the last day the player had a go
};
struct HandNote { int32_t day = 0; std::string text; };   // what the player has heard about their own dealings

struct Guilds {
  std::vector<HandMember> members; std::vector<Job> jobs; std::vector<HandNote> notes; int32_t next = 1, lastKilling = 0;
  float purse[kHands] = {}; int32_t done[kHands] = {}, killed = 0, foiled = 0;  // done: contracts finished by anyone
  // --- the player
  float standing[kHands] = {}; uint8_t rank[kHands] = {}; int32_t mine[kHands] = {};  // mine: contracts the player finished
  std::vector<uint8_t> found;                       // in each town, a bit for every hidden Hand they have been introduced to
  uint64_t dice = 1;
  const Job* find(int32_t id) const { for (const Job& j : jobs) if (j.id == id) return &j; return nullptr; }
  const HandMember* member(int32_t soul) const { for (const HandMember& m : members) if (m.soul == soul) return &m; return nullptr; }
};

}  // namespace hz
