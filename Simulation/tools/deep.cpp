// Prints what is left of the old places in a region, room by room, and who went there: hzdeep [seed] [days]
#include "horizon/region.h"
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int argc, char** argv) {
  RegionConfig c; c.seed = argc > 1 ? static_cast<uint64_t>(atoll(argv[1])) : 7; Region r(c); const Depths& w = r.depths();
  for (size_t i = 0; i < w.delves.size(); ++i) {
    const Delve& d = w.delves[i]; printf("\n%s. %s\n", r.history().marks[i].name.c_str(), r.delveText((int)i).c_str());
    for (int lv = 0; lv >= -2; --lv) { bool any = false; for (const Hall& a : d.halls) any |= a.level == lv; if (!any) continue; printf("  level %d\n", lv); for (int y = 0; y < 7; ++y) { std::string s; bool row = false; for (int x = 0; x < 5; ++x) { int k = -1; for (size_t h = 0; h < d.halls.size(); ++h) if (d.halls[h].level == lv && d.halls[h].gx == x && d.halls[h].gy == y) k = (int)h; char b[32]; snprintf(b, sizeof b, "%-16s", k < 0 ? "" : (std::to_string(k) + " " + hallName(d.halls[(size_t)k].kind)).c_str()); s += b; row |= k >= 0; } if (row) printf("    %s\n", s.c_str()); } }
    printf("  ways:"); for (const Gap& g : d.gaps) printf(" %d-%d%s", g.a, g.b, g.kind == GapKind::Open ? "" : g.kind == GapKind::Stair ? " stair" : g.kind == GapKind::Rubble ? " rubble" : g.kind == GapKind::Locked ? " locked" : " hidden"); printf("\n");
    for (size_t k = 0; k < d.relics.size(); ++k) { const int id = relicId((int)i, (int)k); printf("  [%d]%s %s: %s\n", d.relics[k].hall, d.relics[k].hidden ? " (hidden)" : "", r.relicName(id).c_str(), r.relicText(id).c_str()); }
    for (const Haunt& h : d.haunts) printf("  [%d] haunt %d x%d %s\n", h.hall, (int)h.kind, h.count, h.figure >= 0 ? r.history().nameOf(h.figure).c_str() : "");
  }
  const int days = argc > 2 ? atoi(argv[2]) : 336; std::vector<int32_t> last((size_t)r.size(), 0); int n[5] = {};
  for (int k = 0; k < days; ++k) { r.advance(kDay); for (int t = 0; t < r.size(); ++t) for (const Event& e : r.town(t).events()) if (e.id > last[(size_t)t]) { last[(size_t)t] = e.id; if (e.origin < 0 && e.kind >= Ev::Delved && e.kind <= Ev::Returned) { ++n[(int)e.kind - (int)Ev::Delved]; if (k < 500) printf("day %d, %s: %s\n", k, r.town(t).name().c_str(), r.town(t).describe(e).c_str()); } } }
  printf("\ntrips %d, lost %d, dead %d, saved %d\n", n[0], n[1], n[2], n[3]);
  for (int t = 0; t < r.size(); ++t) for (int i = 0; i < 3; ++i) printf("%s: %s\n", r.town(t).name().c_str(), r.town(t).say(20 + i * 17, Topic::Depths).c_str());
}
