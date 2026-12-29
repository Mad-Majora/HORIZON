// hzwild [seed] [days]: lets a region live and prints what lives in it, and what it did to people.
#include "horizon/region.h"
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int c, char** v) {
  RegionConfig cfg; cfg.seed = c > 1 ? strtoull(v[1], nullptr, 10) : 7; const int days = c > 2 ? atoi(v[2]) : 168; Region r(cfg); const Wilds& w = r.wilds();
  auto show = [&](int d) {
    int n[kBeasts] = {}, g[kBeasts] = {}; float fed[kBeasts] = {}; for (const Band& b : w.bands) { n[(int)b.kind] += b.count; ++g[(int)b.kind]; fed[(int)b.kind] += b.fed; }
    int pop = 0; for (int t = 0; t < r.size(); ++t) pop += r.town(t).stats().population + r.town(t).stats().away; float grass = 0; for (float x : w.grass) grass += x; printf("day %3d people %d grass %.0f dread", d, pop, grass / (float)w.grass.size()); for (float x : w.dread) printf(" %.0f", x); printf(" |"); for (int k = 0; k < kBeasts; ++k) printf(" %s %d/%d(%.0f)", beastName((Beast)k, true), n[k], g[k], g[k] ? fed[k] / (float)g[k] : 0.0f); printf(" | eaten %d hunted %d people %d, %zu hunts %zu bounties %zu reports\n", w.eaten, w.taken, w.killed, w.hunts.size(), w.bounties.size(), w.reports.size()); };
  show(0); int count[(int)Ev::Count] = {}; std::vector<int32_t> last((size_t)r.size(), 0); std::vector<std::string> lines;
  for (int d = 1; d <= days; ++d) {
    r.advance(kDay); if (d % (days / 6 + 1) == 0) show(d);
    for (int t = 0; t < r.size(); ++t) { for (const Event& e : r.town(t).events()) if (e.id > last[(size_t)t]) { last[(size_t)t] = e.id; if (e.origin >= 0) continue; ++count[(int)e.kind]; if (e.kind >= Ev::Mauled) lines.push_back(std::to_string(d) + " " + r.town(t).name() + ": " + r.town(t).describe(e)); } }
  }
  show(days); const char* names[] = {"mauled", "preyed", "trampled", "faced", "fled", "bounty", "slain"}; for (int k = 0; k < 7; ++k) printf("%s %d, ", names[k], count[(int)Ev::Mauled + k]); printf("\n");
  for (size_t i = lines.size() > 70 ? lines.size() - 70 : 0; i < lines.size(); ++i) printf("%s\n", lines[i].c_str());
  for (const std::string& s : w.legends) printf("legend: %s\n", s.c_str());
  for (int t = 0; t < 3; ++t) for (Id p = 10; p < 90; p += 9) if (r.town(t).people()[(size_t)p].alive) printf("%s: %s\n", r.town(t).fullName(p).c_str(), r.town(t).say(p, Topic::Wilds).c_str());
}
