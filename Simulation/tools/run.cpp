// Headless runner: hzrun [seed] [years] [population]
#include "horizon/town.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int c, char** v) {
  TownConfig cfg; cfg.seed = c > 1 ? strtoull(v[1], nullptr, 10) : 1; int years = c > 2 ? atoi(v[2]) : 5; if (c > 3) cfg.population = atoi(v[3]);
  auto t0 = std::chrono::steady_clock::now(); Town t(cfg); auto t1 = std::chrono::steady_clock::now();
  auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
  printf("%s: %zu people, %zu places, built in %.0f ms\n", t.name().c_str(), t.people().size(), t.places().size(), ms(t0, t1));
  printf("yr  pop kids jobs idle sick hmls | born died wed in out thft | mood food fdays medcoin treas closed | bread tools\n");
  for (int y = 0; y <= years; ++y) {
    TownStats s = t.stats(); int closed = 0; for (auto& b : t.businesses()) closed += !b.open;
    printf("%2d %4d %3d %4d %4d %3d %4d | %3d %3d %3d %3d %3d %4d | %5.1f %4.0f %5.1f %6.0f %6.0f %2d | %.1f %.0f\n", y, s.population, s.children, s.employed, s.jobless, s.sick, s.homeless, s.births, s.deaths, s.weddings, s.arrivals, s.departures, s.thefts, s.avgMood, s.avgFood, s.foodDays, s.medianCoin, t.treasury(), closed, t.price(Good::Bread), t.price(Good::Tools));
    if (y < years) t.advance(kDaysPerYear * kDay);
  }
  if (c > 4) for (auto& b : t.businesses()) { printf("%-26s %s staff %zu/%d coin %6.0f wage %.2f inc %5.0f |", b.name.c_str(), b.open ? "open  " : "CLOSED", b.staff.size(), b.slots, b.coin, b.wage, b.incomeAvg); for (int g = 0; g < kGoods; ++g) if (b.stock[g] > 0.5f) printf(" %s %.0f", goodInfo(static_cast<Good>(g)).name, b.stock[g]); printf("\n"); }
  if (c > 4) { int hist[10] = {}; for (auto& p : t.people()) if (p.alive && p.inTown) ++hist[clampi(static_cast<int>((p.mood + 100) / 20), 0, 9)]; printf("mood"); for (int h : hist) printf(" %d", h); printf("\n"); }
  if (c > 4) for (int g = 0; g < kGoods; ++g) printf("%s %.1f/%.1f  ", goodInfo(static_cast<Good>(g)).name, t.price(static_cast<Good>(g)), goodInfo(static_cast<Good>(g)).base);
  auto t2 = std::chrono::steady_clock::now(); if (years) printf("%.1f ms per town-day\n", ms(t1, t2) / (years * kDaysPerYear));
}
