// hzstory [seed] [years] [person]: one person's life and day, as text.
#include "horizon/town.h"
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int c, char** v) {
  TownConfig cfg; cfg.seed = c > 1 ? strtoull(v[1], nullptr, 10) : 1; int years = c > 2 ? atoi(v[2]) : 2;
  Town t(cfg); t.advance(years * kDaysPerYear * kDay + hm(20)); t.addPlayer("Ryn", "Ashford");
  Id who = c > 3 ? atoi(v[3]) : 5; while (!t.people()[who].alive || !t.people()[who].inTown) ++who;
  const Person& p = t.people()[who];
  printf("%s, %d, %s. %s. %s (%.0f)\n", t.fullName(who).c_str(), t.age(p), t.jobTitle(p).c_str(), t.personality(p).c_str(), t.moodText(p).c_str(), p.mood);
  printf("now: %s | %s\n--- life\n", t.activityText(p).c_str(), t.reasonText(p).c_str());
  for (auto& l : p.life) if (auto* e = t.findEvent(l.event)) printf("  y%d %s\n", dateOf(e->t).year, t.describe(*e).c_str());
  printf("--- day\n"); for (auto& d : p.diary) printf("  %s %s\n", clockText(d.t % kDay).c_str(), t.activityLine(d.act, p).c_str());
  printf("--- people\n"); int n = 0; for (auto& r : p.rels) if (std::fabs(r.affection) > 40 && n++ < 14) printf("  %-26s %-14s aff %.0f trust %.0f resp %.0f attr %.0f\n", t.fullName(r.other).c_str(), t.relationText(who, r.other).c_str(), r.affection, r.trust, r.respect, r.attraction);
  printf("--- memories\n"); for (auto& m : p.memories) if (auto* e = t.findEvent(m.event)) printf("  %.2f %+.2f %s [%s, told %d]\n", m.strength, m.feeling, t.describe(*e, m.blamed, who).c_str(), m.from < 0 ? "saw" : t.fullName(m.from).c_str(), m.retellings);
  t.goTo(t.households()[p.household].home >= 0 ? t.households()[p.household].home : 0);
  const char* tn[] = {"greet", "self", "work", "family", "feel", "news", "dream", "about", "town", "bye"};
  for (int k = 0; k < 10; ++k) for (int j = 0; j < (k == 5 ? 3 : 1); ++j) printf("[%s] %s\n", tn[k], t.talk(who, static_cast<Topic>(k), k == 7 && !p.rels.empty() ? p.rels[0].other : None).c_str());
  int foes = 0, friends = 0, wrong = 0, thefts = 0, un = 0; for (auto& q : t.people()) if (q.alive && q.inTown) { for (auto& r : q.rels) { foes += r.affection < -30; friends += r.affection > 45; } for (auto& m : q.memories) { auto* e = t.findEvent(m.event); if (e && e->kind == Ev::Theft) { ++thefts; un += m.blamed < 0; wrong += m.blamed >= 0 && m.blamed != e->a; } } }
  printf("town: friends %d foes %d | theft memories %d, culprit unknown %d, wrong person blamed %d\n", friends, foes, thefts, un, wrong);
  int cnt[(int)Ev::Count] = {}; for (auto& e : t.events()) ++cnt[(int)e.kind]; for (int i = 0; i < (int)Ev::Count; ++i) printf("%d:%d ", i, cnt[i]); printf("\n");
}
