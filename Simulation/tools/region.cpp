// hzregion [seed] [days] [m]: grows a region, lets it live, and prints how it is doing. "m" draws the map.
#include "horizon/region.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int c, char** v) {
  RegionConfig cfg; cfg.seed = c > 1 ? strtoull(v[1], nullptr, 10) : 7; const int days = c > 2 ? atoi(v[2]) : 60;
  auto t0 = std::chrono::steady_clock::now(); auto ms = [&]() { auto t = std::chrono::steady_clock::now(); double d = std::chrono::duration<double, std::milli>(t - t0).count(); t0 = t; return d; };
  Region r(cfg); printf("%s, grown in %.0f ms\n", r.name().c_str(), ms());
  if (c > 3) {
    std::vector<bool> road(r.map().land.size()); for (const Road& o : r.roads()) for (int32_t x : o.cells) road[(size_t)x] = true;
    for (int y = 0; y < r.map().n; y += 2) { for (int x = 0; x < r.map().n; ++x) { char ch = "~=., ^A"[(int)r.map().at(x, y)]; if (r.map().at(x, y) == Land::Forest) ch = 't'; if (road[(size_t)(y * r.map().n + x)] || (y + 1 < r.map().n && road[(size_t)((y + 1) * r.map().n + x)])) ch = '#'; for (size_t i = 0; i < r.sites().size(); ++i) if (r.sites()[i].x == x && r.sites()[i].y / 2 == y / 2) ch = (char)('0' + i); putchar(ch); } putchar('\n'); }
  }
  for (const Road& o : r.roads()) printf("%s to %s, %.1f km\n", r.sites()[(size_t)o.a].name.c_str(), r.sites()[(size_t)o.b].name.c_str(), o.km);
  int trips[5] = {}; int32_t last = 0;
  for (int d = 0; d < days; ++d) { for (int h = 0; h < 24; ++h) { r.advance(60); for (const Journey& j : r.journeys()) if (j.id > last) { ++trips[(int)j.errand]; last = j.id; } } }
  printf("%d days in %.0f ms; journeys: %d carts, %d family visits, %d to market, %d moves\n", days, ms(), trips[1], trips[2], trips[3], trips[4]);
  const char* kinds[] = {"village", "town", "city"}; const char* liv[] = {"market", "farming", "fishing", "mining", "logging", "herding"};
  for (int i = 0; i < r.size(); ++i) { const Town& t = r.town(i); TownStats s = t.stats(); int free = 0, open = 0, shut = 0, news = 0, slots = 0; for (const Place& p : t.places()) free += p.kind == PlaceKind::House && p.usable() && p.household < 0; for (const Business& b : t.businesses()) { open += b.open; shut += !b.open; if (b.open) slots += b.slots - (int)b.staff.size(); } for (const Event& e : t.events()) news += e.origin >= 0;
    printf("%d %-12s %-7s %-8s pop %4d jobs %3d idle %3d vacant %3d homes %2d homeless %d | food %5.1f mood %5.1f fed %4.0f coin %5.0f treasury %6.0f | shops %d shut %d | grain %.1f bread %.1f wood %.1f tools %.0f clothes %.0f | visitors %d away %d foreign news %d thefts %d\n", i, t.name().c_str(), kinds[(int)t.kind()], liv[(int)t.living()], s.population, s.employed, s.jobless, slots, free, s.homeless, s.foodDays, s.avgMood, s.avgFood, s.medianCoin, t.treasury(), open, shut, t.price(Good::Grain), t.price(Good::Bread), t.price(Good::Wood), t.price(Good::Tools), t.price(Good::Clothes), s.visitors, s.away, news, s.thefts); }
  for (int i = 0; i < r.size(); ++i) { std::string l; for (const Business& b : r.town(i).businesses()) if (!b.open) l += std::string(" ") + placeKindName(b.kind) + "@" + std::to_string(b.closedDay % 336 - 20); if (!l.empty()) printf("%s shut:%s\n", r.town(i).name().c_str(), l.c_str()); }
  for (int a = 0; a < r.size(); ++a) { std::string line; for (int g = 0; g < kGoods; ++g) { float q = 0; for (int b = 0; b < r.size(); ++b) q += r.traded(a, b, (Good)g); if (q >= 1) line += std::string(" ") + goodInfo((Good)g).name + " " + std::to_string((int)q); } printf("%s sends:%s\n", r.town(a).name().c_str(), line.c_str()); }
  printf("save %.1f MB, %016llx\n", r.save().size() / 1048576.0, (unsigned long long)r.hash());
}
