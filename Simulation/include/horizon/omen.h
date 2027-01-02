// Black dogs. One is seen at night, walking behind somebody, and it never touches anyone. Whoever it follows is in danger
// soon: from a knife that has been paid for, a power that wants them gone, an illness, or only the road. The danger is
// real before the dog is seen, or becomes real with it, and nobody in the world can say which. The player can try to change it.
#pragma once
#include "horizon/types.h"

namespace hz {

// Stored in saves, so new ones go last in each of these.
enum class Doom : uint8_t { Hand, Plot, Sick, Road, Count };
enum class DogState : uint8_t { None, Near, Turned, Fell, Gone };   // Turned: the player changed it. Gone: it came to nothing by itself
struct OmenNote { int32_t day = 0; std::string text; };

struct Omen {
  DogState state = DogState::None; Doom doom = Doom::Road; int32_t soul = -1, ref = -1;   // soul: whom it follows; the player's own number if it is them. ref: a contract or a scheme
  int32_t seen = -1, due = -1, ended = -1, tried = -1, walked = -1;                       // days. tried: last asked to be careful. walked: last followed
  bool known = false, shown = false; std::string opening;                                 // known: the player has followed it, and seen where it goes
  int32_t met = 0, turned = 0, fell = 0; std::vector<OmenNote> notes; uint64_t dice = 1;
};

}  // namespace hz
