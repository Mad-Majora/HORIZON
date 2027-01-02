// The first written quest: the night the Lantern Spire went out. Everybody in it already lives in the Vale. What people
// forget is really gone from them, and so is whatever the light is given to burn. Nobody hurries the player, leaving it
// dark is an ending too, and nobody ever learns who kept it lit before.
#pragma once
#include "horizon/types.h"

namespace hz {

// Stored in saves, so new ones go last in each of these.
enum class SpireStage : uint8_t { Lit, Dark, Known, Left, Relit };      // Left: dark, and the player has said so. They can change their mind
enum class SpireEnd : uint8_t { None, Own, Friend, Many };              // whose memory it burns
enum class LossKind : uint8_t { Tune, Way, Grave, Grudge, You, Craft, Promise, Count };
enum class Blame : uint8_t { Ghost, TwoHouses, Grudge, Silence, Mages, Temple, Stranger, Count };

struct Loss { int32_t soul = -1, about = -1, day = 0; LossKind kind = LossKind::Tune; bool given = false; };  // given: they meant to
struct Stranger { int32_t soul = -1, day = 0; uint8_t met = 0; };       // somebody the player gave up; met: how often they have met since
struct SpireAsk { int32_t soul = -1, day = 0; };
struct SpireNote { int32_t day = 0; std::string text; };

constexpr int kSmallNeed = 12, kSmallTowns = 3, kMeetings = 5;

const char* lossText(LossKind k);             // "has lost a tune"

struct Vigil {
  SpireStage stage = SpireStage::Lit; SpireEnd end = SpireEnd::None;
  int32_t dark = -1, known = -1, relit = -1;                            // the days it went out, was understood, and was lit again
  bool climbed = false, met = false, shown = false;                     // met: has talked to somebody who has lost something
  std::string opening, closing;                                         // the night itself, and the night it was lit again, as the player saw them
  std::vector<uint8_t> heard;                                           // per settlement: whether the player knows who it blames
  std::vector<Loss> losses; std::vector<Stranger> strangers;            // oldest first
  int32_t friend_ = -1, about = -1, offered = 0;                        // somebody who has offered theirs, and whom they would lose
  int32_t gave = -1, gone = -1;                                         // whose memory it burns, and of whom
  std::vector<int32_t> willing; std::vector<SpireAsk> asked; std::vector<SpireNote> notes;
  uint64_t dice = 1;
  bool lit() const { return stage == SpireStage::Lit || stage == SpireStage::Relit; }
  const Stranger* stranger(int32_t soul) const { for (const Stranger& s : strangers) if (s.soul == soul) return &s; return nullptr; }
  const Loss* lost(int32_t soul) const { for (size_t i = losses.size(); i-- > 0;) if (losses[i].soul == soul) return &losses[i]; return nullptr; }
};

}  // namespace hz
