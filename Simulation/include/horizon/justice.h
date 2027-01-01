// Crime after the deed is done. Whoever did it leaves something behind: a hair, a footprint, the dust
// of their trade, a habit. Anyone can read those, and ask who was where. The watch does its best, and
// its best is sometimes wrong. Then there is a trial, where what counts is who saw it, and who is liked.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class CaseStage : uint8_t { Open, Charged, Closed };
enum class Verdict : uint8_t { None, Guilty, Innocent, Cold };
enum class Sentence : uint8_t { None, Fine, Mend, Stocks, Labour, Prison, BloodPrice, Exile, Noose, Count };
enum class ClueKind : uint8_t { Hair, Tread, Trade, Habit, Count };
enum class Answer : uint8_t { Deny, Confess, Bribe, Blame };     // what the player can say for themselves
constexpr int kHabits = 8;
constexpr int kVerdictAt = 10 * 60 + 40;                        // the minute of the day when the others hear theirs

struct Clue { ClueKind kind = ClueKind::Hair; uint8_t value = 0; bool found = false, watch = false; };  // found: by the player; watch: by the watch
struct Statement { Id who = None, named = None; bool saw = false; };  // saw: `who` says it was `named`. Otherwise `who` says they were with `named` at the time, elsewhere
struct Case {
  int32_t id = 0, event = 0; int16_t town = 0; Ev kind = Ev::Theft;
  Id culprit = None, victim = None, suspect = None, place = None;   // culprit is the truth, and nobody is told it
  CaseStage stage = CaseStage::Open; Verdict verdict = Verdict::None; Sentence sentence = Sentence::None;
  Minute when = 0; int32_t opened = 0, trial = 0, closed = 0, until = 0;  // until: the last day of a prison sentence
  std::vector<Clue> clues; std::vector<Statement> said;
  float word = 0; bool spoken = false, accuser = false;             // what the player told the court, and whether the charge was theirs
  bool wrong = false;                                               // found guilty of something they did not do
  std::string account;                                              // how the trial went
};

struct Justice {
  std::vector<Case> list;                                           // oldest first
  std::vector<int32_t> seen;                                        // the last event in each town that has been looked at
  int32_t next = 1, tried = 0, guilty = 0, wronged = 0, righted = 0, solved = 0;  // solved: by the player
  uint64_t dice = 1;
  const Case* find(int32_t id) const { for (const Case& c : list) if (c.id == id) return &c; return nullptr; }
};

uint8_t habitOf(const Person& p);                                   // small thing about somebody that anyone can notice
const char* habitText(int habit);                                   // "smells of pipe smoke"
uint8_t treadOf(const Person& p);                                   // 0 small, 1 ordinary, 2 large, 3 clawed
uint8_t hairOf(const Person& p, int age);                           // 0..5 as Person::hair, 6 grey, 7 none to speak of
const char* hairText(int hair);                                     // "red"
bool fits(const Clue& c, const Person& p, int age);                 // whether it could be theirs; trades are checked by whoever knows their work
const char* sentenceName(Sentence s);

}  // namespace hz
