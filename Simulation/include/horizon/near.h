// What it is to be close to somebody: friends who ask the player to things and mind when they are forgotten, private
// truths told only to somebody trusted, and what each person hopes for, with the thing that stands in the way. Every
// invitation and every secret comes from something that is true in the simulation.
#pragma once
#include "horizon/types.h"

namespace hz {

// Stored in saves, so new ones go last in each of these.
enum class OutingKind : uint8_t { Supper, Drink, Hobby, Walk, SitWith, Grave, Lesson, Work, Count };
constexpr int kOutings = static_cast<int>(OutingKind::Count);
enum class OutingState : uint8_t { Asked, Agreed, Kept, Missed, Refused, Lapsed };  // Lapsed: nobody's fault, or never answered
struct Outing {
  int32_t id = 0; int16_t town = 0; Id who = None, other = None, place = None;      // other: who is ill, who died, whose child
  OutingKind kind = OutingKind::Supper; OutingState state = OutingState::Asked; Minute when = 0; int32_t asked = 0;
};

enum class SecretKind : uint8_t { Killing, Stealing, Gift, Devil, Outlaw, Hand, Love, Marriage, Debt, Small, Count };
enum class SecretState : uint8_t { Kept, Proven, Told, Found };   // Proven: kept so long that they have noticed; Found: they know who told
struct Confidence {
  int16_t town = 0; int32_t soul = -1; SecretKind kind = SecretKind::Small; int32_t ref = -1;   // ref: an event, a soul, or which small one
  int32_t day = 0, due = 0; SecretState state = SecretState::Kept; std::string text;             // due: the day it gets back to them
};
struct Hoped { int32_t soul = -1; Dream dream = Dream::QuietLife; int32_t day = 0, letter = 0; std::string name; };  // somebody the player helped towards what they wanted
struct NearNote { int32_t day = 0; std::string text; };
struct HopeWay { int way = 0; std::string label; Id other = None; };

struct Nearness {
  std::vector<Outing> outings; std::vector<Confidence> told; std::vector<Hoped> hoped; std::vector<NearNote> notes;  // oldest first
  int32_t next = 1; uint64_t dice = 1;
  const Outing* find(int32_t id) const { for (const Outing& o : outings) if (o.id == id) return &o; return nullptr; }
};

}  // namespace hz
