// HORIZON simulation core: basic types, random numbers, calendar.
// Engine-independent C++20. No exceptions, no RTTI, no globals with state.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cmath>
#include <deque>
#include <string>
#include <vector>

namespace hz {

using Id = int32_t;
constexpr Id None = -1;
using Minute = int64_t;  // minutes since the start of the simulated calendar

constexpr int kDay = 1440;
constexpr int kDaysPerWeek = 7;
constexpr int kDaysPerSeason = 84;
constexpr int kDaysPerYear = 336;  // 4 seasons of 12 weeks

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int hm(int h, int m = 0) { return h * 60 + m; }

inline uint64_t mix64(uint64_t z) {
  z += 0x9e3779b97f4a7c15ULL;
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

// Every random choice in a town comes from one of these, so a seed fully
// determines a town's history on every platform. Never draw twice inside one call or
// expression, such as f(r.unit(), r.unit()): compilers differ on which goes first.
struct Rng {
  uint64_t s = 1;
  explicit Rng(uint64_t seed = 1) : s(mix64(seed)) {}
  uint64_t next() { s += 0x9e3779b97f4a7c15ULL; return mix64(s); }
  float unit() { return static_cast<float>(next() >> 40) * (1.0f / 16777216.0f); }
  float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
  int below(int n) { return n <= 0 ? 0 : static_cast<int>((next() >> 33) % static_cast<uint64_t>(n)); }
  int between(int lo, int hi) { return lo + below(hi - lo + 1); }  // inclusive
  bool chance(float p) { return unit() < p; }
  float bell() { float a = unit(); a += unit(); a += unit(); return a * 2.0f - 3.0f; }  // about N(0,1), bounded to +-3
};

struct Vec2 { float x = 0, y = 0; };

enum class Season : uint8_t { Spring, Summer, Autumn, Winter };

struct Date {
  int year, dayOfYear, dayOfSeason, weekday, minute;
  Season season;
};
inline Date dateOf(Minute t) {
  Date d{};
  int64_t day = t / kDay;
  d.minute = static_cast<int>(t % kDay);
  d.year = static_cast<int>(day / kDaysPerYear);
  d.dayOfYear = static_cast<int>(day % kDaysPerYear);
  d.season = static_cast<Season>(d.dayOfYear / kDaysPerSeason);
  d.dayOfSeason = d.dayOfYear % kDaysPerSeason;
  d.weekday = static_cast<int>(day % kDaysPerWeek);
  return d;
}
constexpr int kMarketDay = 2, kRestDay = 6;

// True when minute-of-day m lies in [a, b), where the window may cross midnight.
inline bool inWindow(int m, int a, int b) {
  a = (a % kDay + kDay) % kDay; b = (b % kDay + kDay) % kDay;
  return a <= b ? (m >= a && m < b) : (m >= a || m < b);
}
inline int minutesUntil(int m, int target) { int d = (target - m) % kDay; return d <= 0 ? d + kDay : d; }

}  // namespace hz
