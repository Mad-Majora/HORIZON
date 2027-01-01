// The peoples of the world: how long they live, what they are called, how they name their
// children, what they are good at, and what they say about each other.
#pragma once
#include "horizon/types.h"
#include <string>

namespace hz {

struct FolkInfo {
  const char *one, *many, *adj;   // "a half-elf", "half-elves", "half-elven"
  float pace;                     // how many years one grown year takes: a half-elf of 100 is as old as a human of 66
  float hunger, sleep;            // how fast they need food and rest, beside a human
  float height;                   // beside a human
  BizKind craft[2];               // work many of them are raised to
  bool shares;                    // children carry the family's name
};

const FolkInfo& folkInfo(Folk f);
inline bool isElf(Folk f) { return f == Folk::HighElf || f == Folk::WoodElf || f == Folk::DarkElf; }
inline bool bretonnian(Folk f) { return f == Folk::Human || f == Folk::HalfElf; }  // the two that share the old family names here

int bodyAge(Folk f, int daysLived);          // the age their body is, in a human's years
int daysLivedAt(Folk f, int bodyYears);      // and back again
Folk childFolk(Folk mother, Folk father, Rng& r);
bool couldBeParent(Folk parent, Folk child);
float folkView(Folk eyes, Folk seen);        // what one people says about another, -1..1, before anybody has met
std::string folkGiven(Folk f, bool female, Rng& r);
std::string folkFamily(Folk f, Rng& r);      // a name of their own kind, for somebody who arrives with one
std::string orcName(const std::string& family, bool female);  // the same mother, for a daughter or a son
std::string anFolk(Folk f);                  // "a dwarf", "an orc"

}  // namespace hz
