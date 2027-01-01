// A year of wonders, curses and neighbours: hzmagic [seed] [days]
#include "horizon/region.h"
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int argc, char** argv) {
  RegionConfig cfg; cfg.seed = argc > 1 ? strtoull(argv[1], nullptr, 10) : 7; const int days = argc > 2 ? atoi(argv[2]) : 336; Region r(cfg); const Magic& w = r.magic();
  auto show = [&]() { for (int t = 0; t < r.size(); ++t) printf("  %-14s %-28s temper %4.0f fear %3.0f\n", r.town(t).name().c_str(), temperName(w.temper[(size_t)t]), w.temper[(size_t)t], w.fear[(size_t)t]);
    int n[kSchools][3] = {}; for (const Mage& g : w.mages) ++n[(int)g.school][(int)g.renown]; for (int g = 0; g < kSchools; ++g) printf("  %-22s hidden %d, whispered %d, known %d\n", schoolName((School)g), n[g][0], n[g][1], n[g][2]); printf("  haunts %zu, hexes %zu, dread %zu, exiles %zu\n", w.haunts.size(), w.hexes.size(), w.dread.size(), w.exiles.size()); };
  printf("%s, %zu gifted\n", r.name().c_str(), w.mages.size()); show(); std::vector<int32_t> last((size_t)r.size(), 0); int count[(int)Ev::Count] = {}, lines = 0;
  for (int d = 0; d < days; ++d) { r.advance(kDay); for (int t = 0; t < r.size(); ++t) for (const Event& e : r.town(t).events()) if (e.id > last[(size_t)t]) { last[(size_t)t] = e.id; if (e.origin >= 0) continue; ++count[(int)e.kind]; if (e.kind >= Ev::Wonder && e.kind != Ev::Blessed && lines < 90 && (e.kind != Ev::Wonder || count[(int)e.kind] % 9 == 0)) { ++lines; printf("day %3d %-12s %s\n", d, r.town(t).name().c_str(), r.town(t).describe(e).c_str()); } } }
  const char* names[] = {"wonders", "blessings", "curses", "accusations", "cleared", "banished", "came back", "hauntings", "laid"}; for (int i = 0; i < 9; ++i) printf("%s %d  ", names[i], count[(int)Ev::Wonder + i]);
  printf("murders %d\n", count[(int)Ev::Murdered]); show();
  for (int t = 0; t < r.size(); ++t) for (int i = 0; i < 5; ++i) if (r.town(t).people()[(size_t)(8 + i * 13)].alive) printf("%s: %s\n", r.town(t).name().c_str(), r.town(t).say(8 + i * 13, Topic::Magic).c_str());
}
