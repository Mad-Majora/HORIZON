// hzpower [seed] [days]: lets a region live and prints who holds power and what they did to get it.
#include "horizon/region.h"
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int c, char** v) {
  RegionConfig cfg; cfg.seed = c > 1 ? strtoull(v[1], nullptr, 10) : 7; const int days = c > 2 ? atoi(v[2]) : 168; Region r(cfg); const Powers& w = r.powers();
  auto show = [&]() {
    for (size_t f = 0; f < w.list.size(); ++f) { const Power& p = w.list[f]; const int h = p.lead < 0 || p.lead == kPlayerSoul ? -1 : p.lead >> 20; std::string lead = "nobody"; for (int t = 0; h >= 0 && t < r.size(); ++t) for (const Person& q : r.town(t).people()) if (q.soul == p.lead && (q.inTown || q.away) && !q.visitor) lead = r.town(t).fullName(q.id) + " of " + r.town(t).name() + ", " + r.town(t).personality(q);
      printf("%zu %-24s %-20s since %d, %3d members, %5.0f coins, led by %s\n   hold", f, p.name.c_str(), powerKindName(p.kind), p.since, p.members, p.coin, lead.c_str()); for (int t = 0; t < r.size(); ++t) printf(" %3.0f%s", p.hold[(size_t)t], w.ruler[(size_t)t] == (int)f ? "*" : " "); printf("  loved"); for (int t = 0; t < r.size(); ++t) printf(" %3.0f", r.town(t).opinion((int)f)); printf("  stance"); for (float s : p.stance) printf(" %4.0f", s); printf("\n"); }
    printf("crown %d, %zu rackets\n", w.crown, w.rackets.size()); };
  show(); size_t past = r.history().events.size(); int n[kPlots] = {}; int32_t last = 0;
  for (int d = 0; d < days; ++d) { r.advance(kDay); for (const Scheme& s : w.schemes) if (s.id > last) { ++n[(int)s.plot]; last = s.id; } }
  printf("\nafter %d days\n", days); show(); for (int p = 1; p < kPlots; ++p) if (n[p]) printf("%s %d, ", plotName((Plot)p), n[p]); printf("\n\n");
  size_t k = 0; const size_t skip = w.log.size() > 70 ? w.log.size() - 70 : 0; for (const Deedlog& l : w.log) if (k++ >= skip || l.weight > 1) printf("%3d%s %s\n", (int)(l.day - r.now() / kDay), l.open ? " " : "~", l.text.c_str());
  printf("\n"); for (; past < r.history().events.size(); ++past) printf("chronicle: %s\n", r.history().events[past].text.c_str());
  for (int t = 0; t < 3; ++t) for (Id p = 10; p < 60; p += 9) if (r.town(t).people()[(size_t)p].alive) printf("%s: %s\n", r.town(t).fullName(p).c_str(), r.town(t).say(p, Topic::Power).c_str());
}
