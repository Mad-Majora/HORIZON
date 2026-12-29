// hzhistory [seed] [weight]: prints a region's chronicle, its families, and what a few people today make of it.
#include "horizon/region.h"
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int c, char** v) {
  RegionConfig cfg; cfg.seed = c > 1 ? strtoull(v[1], nullptr, 10) : 7; const int least = c > 2 ? atoi(v[2]) : 2;
  Region r(cfg); const History& h = r.history();
  printf("%s, years %d to %d: %zu people remembered, %zu events\n", h.region.c_str(), h.from, h.to, h.figures.size(), h.events.size());
  for (const Past& e : h.events) if (e.weight >= least) printf("%d  %s.%s\n", e.year, h.tell(e).c_str(), e.cause >= 0 ? ("  [from " + h.whyIt(h.events[(size_t)e.cause]) + ", " + std::to_string(h.events[(size_t)e.cause].year) + "]").c_str() : "");
  puts("\nLandmarks"); for (const Mark& m : h.marks) printf("  %s (%d, %d)\n", m.name.c_str(), m.x, m.y);
  puts("\nRoads and squares"); for (const std::string& n : h.roads) printf("  %s\n", n.c_str()); for (int i = 0; i < r.size(); ++i) printf("  %s, in %s\n", h.places[(size_t)i].square.c_str(), r.town(i).name().c_str());
  puts("\nFeuds today"); for (int a = 0; a < (int)h.houses.size(); ++a) for (int b = a + 1; b < (int)h.houses.size(); ++b) if (h.grudge(a, b) > 35) printf("  %s and %s, %.0f: %s\n", h.houses[(size_t)a].name.c_str(), h.houses[(size_t)b].name.c_str(), h.grudge(a, b), h.whyIt(h.events[(size_t)h.lastBetween(a, b)]).c_str());
  puts("\nWhat people say");
  for (int i = 0; i < r.size(); ++i) { const Town& t = r.town(i); for (Id p = 3; p < 90; p += 17) { const Person& q = t.people()[(size_t)p]; if (!q.alive || t.age(q) < 7) continue; printf("  %s, %d, of %s\n", t.fullName(p).c_str(), t.age(q), t.name().c_str()); std::string line; for (int32_t f : t.ancestors(q)) line += f < 0 ? " > (living memory)" : " > " + h.nameOf(f) + " b." + std::to_string(h.figures[(size_t)f].born); printf("     line%s\n", line.c_str()); for (int n = 0; n < 3; ++n) printf("     - %s\n", t.say(p, Topic::Past, n).c_str()); printf("     family: %s\n", t.say(p, Topic::Family).c_str()); } }
}
