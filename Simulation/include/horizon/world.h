// The world of Primordia, as its designer wrote it in the lore workbook. Every name that
// comes from there is here or in world.cpp and nowhere else, so that any of them can be
// changed in one place. Nothing here is decided by chance.
#pragma once
#include "horizon/types.h"

namespace hz::lore {

constexpr int kYear = 227;              // of the fifth era, when play begins
constexpr int kFreed = 168;             // the year the Lizardfolk were freed
extern const char* const kWorld;        // "Primordia"
extern const char* const kEra;          // "the Concord"
extern const char* const kLand;         // "Bretonnia"
extern const char* const kRegion;       // "the Vale of Embers"
extern const char* const kCity;         // "Aldermoor"
constexpr int kTowns = 3;
struct NamedTown { const char* name; Living living; const char* habit; };
extern const NamedTown kTown[kTowns];
extern const char* const kQueen;        // who is dying
extern const char* const kSpire;        // the region's own landmark
extern const char* const kNoble[6];     // the first two are the houses that both claim the crown
constexpr int kFoes = 5;
extern const char* const kFoe[kFoes];   // who the wars of this era were with
extern const char* const kGuild[3];     // merchants
extern const char* const kHand[3];      // workers
extern const char* const kOrder[3];     // temple orders
extern const char* const kCreed[3];     // what each order believes, in a sentence
extern const char* const kGang[4];

// Nine gods, and nine who want the same things by a worse road.
constexpr int kPairs = 9;
struct Pair { const char *deity, *title; bool her; const char* of; const char *devil, *mask, *craving; };
extern const Pair kPair[kPairs];
enum God : uint8_t { Lamp, Hearth, Shield, Green, Scale, Tide, Page, Anvil, Quiet };  // the deities in order; a devil is its mirror plus nine
constexpr int kGods = kPairs * 2;
constexpr bool isDevil(int g) { return g >= kPairs; }
constexpr int mirrorOf(int g) { return g < kPairs ? g + kPairs : g - kPairs; }
const char* godName(int g);             // "Solenne"
std::string godFull(int g);             // "Solenne, the Lamp"

// Tales older than the Concord, that everybody has some version of.
struct Tale { const char *who, *told, *child; };
constexpr int kTales = 7;
extern const Tale kTale[kTales];

}  // namespace hz::lore
