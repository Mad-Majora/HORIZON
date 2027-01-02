// The country between settlements: its shape, where people settled, the roads
// they wore into it, and the clock that keeps every town in step.
#include "horizon/region.h"
#include <algorithm>
#include <queue>

namespace hz {
namespace {
float lattice(uint64_t seed, int x, int y) { return static_cast<float>(mix64(seed + static_cast<uint64_t>(static_cast<uint32_t>(x)) * 73856093u + static_cast<uint64_t>(static_cast<uint32_t>(y)) * 19349663u) >> 40) / 16777216.0f; }
float noise(uint64_t seed, float x, float y) {
  int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y)); float fx = x - static_cast<float>(ix), fy = y - static_cast<float>(iy);
  fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  float a = lattice(seed, ix, iy), b = lattice(seed, ix + 1, iy), c = lattice(seed, ix, iy + 1), d = lattice(seed, ix + 1, iy + 1);
  return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
float layers(uint64_t seed, float x, float y) { return noise(seed, x, y) * 0.52f + noise(seed + 11, x * 2, y * 2) * 0.27f + noise(seed + 23, x * 4, y * 4) * 0.14f + noise(seed + 37, x * 8, y * 8) * 0.07f; }
float stepOver(Land l) { switch (l) { case Land::Plain: case Land::Meadow: return 1; case Land::Forest: return 1.7f; case Land::Hill: return 2.2f; case Land::Mountain: return 6; case Land::River: return 5; default: return 0; } }
const int kX[8] = {1, 0, -1, 0, 1, -1, -1, 1}, kY[8] = {0, 1, 0, -1, 1, 1, -1, -1};
using Spot = std::pair<float, int>;
using Frontier = std::priority_queue<Spot, std::vector<Spot>, std::greater<Spot>>;
}  // namespace

void Region::shapeLand(Rng& rng) {
  const int n = map_.n = 128; const size_t all = static_cast<size_t>(n * n);
  map_.land.assign(all, Land::Plain); map_.height.assign(all, 0); map_.flow.assign(all, 0);
  const uint64_t s = rng.next(); const int side = rng.below(4);
  std::vector<float> h(all);
  for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
    // The land climbs from a coast on one side to mountains on the other.
    float u = static_cast<float>(side == 0 ? x : side == 1 ? n - 1 - x : side == 2 ? y : n - 1 - y) / static_cast<float>(n);
    float fx = static_cast<float>(x) / 27.0f, fy = static_cast<float>(y) / 27.0f;
    h[static_cast<size_t>(y * n + x)] = clampf(u * 0.78f + (layers(s, fx, fy) - 0.5f) * 0.85f + 0.07f, 0, 1);
  }
  const float sea = 0.2f;
  for (size_t i = 0; i < all; ++i) {
    const int x = static_cast<int>(i) % n, y = static_cast<int>(i) / n;
    const float wet = layers(s + 101, static_cast<float>(x) / 17.0f, static_cast<float>(y) / 17.0f);
    map_.height[i] = static_cast<uint8_t>(h[i] * 255);
    map_.land[i] = h[i] < sea ? Land::Sea : h[i] > 0.80f ? Land::Mountain : h[i] > 0.66f ? Land::Hill : wet > 0.56f ? Land::Forest : wet < 0.42f ? Land::Meadow : Land::Plain;
  }
  // Rivers: every cell knows its way down to the sea, and springs in the hills follow it.
  std::vector<int> down(all, -1); std::vector<bool> seen(all, false); Frontier f;
  for (size_t i = 0; i < all; ++i) if (map_.land[i] == Land::Sea) { seen[i] = true; f.push({h[i], static_cast<int>(i)}); }
  while (!f.empty()) {
    auto [level, c] = f.top(); f.pop();
    for (int k = 0; k < 4; ++k) {
      int x = c % n + kX[k], y = c / n + kY[k]; if (x < 0 || y < 0 || x >= n || y >= n) continue;
      size_t i = static_cast<size_t>(y * n + x); if (seen[i]) continue;
      seen[i] = true; down[i] = c; f.push({std::max(level, h[i]) + 0.0004f + lattice(s + 7, x, y) * 0.004f, static_cast<int>(i)});
    }
  }
  std::vector<int> springs;
  for (int tries = 0; tries < 4000 && springs.size() < 7; ++tries) {
    int x = rng.between(4, n - 5), y = rng.between(4, n - 5), c = y * n + x; if (h[static_cast<size_t>(c)] < 0.62f) continue;
    bool far = true; for (int o : springs) if (std::abs(o % n - x) + std::abs(o / n - y) < 26) far = false;
    if (far) springs.push_back(c);
  }
  for (int c : springs) for (int guard = 0; c >= 0 && map_.land[static_cast<size_t>(c)] != Land::Sea && guard < n * n; ++guard) { size_t i = static_cast<size_t>(c); map_.land[i] = Land::River; map_.flow[i] = static_cast<uint8_t>(std::min(9, map_.flow[i] + 1)); c = down[i]; }
}

void Region::settle(Rng& rng, int towns, int villages) {
  const int n = map_.n;
  static const char* const a[] = {"Ash", "Wether", "Hollow", "Elder", "Stone", "Marrow", "Bright", "Fern", "Oaken", "Willow", "Amber", "Hearth", "Lark", "Salt", "Copper", "Wren", "Frost"};
  static const char* const b[] = {"ford", "mere", "wick", "stead", "brook", "haven", "bury", "dale", "combe", "ferry", "holt", "ness"};
  constexpr int kFirst = 17; name_ = lore::kRegion;
  std::vector<int> first, last; for (int i = 0; i < kFirst; ++i) first.push_back(i); for (int i = 0; i < 12; ++i) last.push_back(i);
  for (size_t i = kFirst - 1; i > 0; --i) std::swap(first[i], first[static_cast<size_t>(rng.below(static_cast<int>(i) + 1))]);
  for (size_t i = 11; i > 0; --i) std::swap(last[i], last[static_cast<size_t>(rng.below(static_cast<int>(i) + 1))]);
  // Only the largest piece of land, so that every settlement can be reached.
  std::vector<int> part(static_cast<size_t>(n * n), -1); int best = -1, bestSize = 0, parts = 0;
  for (int c = 0; c < n * n; ++c) {
    if (part[static_cast<size_t>(c)] >= 0 || map_.land[static_cast<size_t>(c)] == Land::Sea) continue;
    std::vector<int> stack{c}; part[static_cast<size_t>(c)] = parts; int count = 0;
    while (!stack.empty()) { int q = stack.back(); stack.pop_back(); ++count; for (int k = 0; k < 4; ++k) { int x = q % n + kX[k], y = q / n + kY[k]; if (map_.at(x, y) == Land::Sea) continue; int i = y * n + x; if (part[static_cast<size_t>(i)] < 0) { part[static_cast<size_t>(i)] = parts; stack.push_back(i); } } }
    if (count > bestSize) { bestSize = count; best = parts; }
    ++parts;
  }
  auto count = [&](int x, int y, int r, Land l) { int k = 0; for (int j = -r; j <= r; ++j) for (int i = -r; i <= r; ++i) if (map_.at(x + i, y + j) == l && x + i >= 0 && y + j >= 0 && x + i < n && y + j < n) ++k; return static_cast<float>(k); };
  auto place = [&](SiteKind kind, Living living, const std::string& name) {
    float top = -1e9f; int bx = n / 2, by = n / 2;
    for (int y = 7; y < n - 7; ++y) for (int x = 7; x < n - 7; ++x) {
      const Land l = map_.at(x, y);
      if (part[static_cast<size_t>(y * n + x)] != best || l == Land::River || l == Land::Mountain) continue;
      float near = 1e9f; for (const Site& o : sites_) { float dx = static_cast<float>(o.x - x), dy = static_cast<float>(o.y - y); near = std::min(near, std::sqrt(dx * dx + dy * dy)); }
      const float gap = kind == SiteKind::Village ? 13 : 23; if (!sites_.empty() && near < gap) continue;
      float s = lattice(rng_.s, x, y) * 5 - (l == Land::Hill ? 5.0f : 0.0f);
      const float river = count(x, y, 2, Land::River), shore = count(x, y, 2, Land::Sea);
      s += river + shore > 0 ? 9.0f : 0.0f;  // people settle where there is water
      if (!sites_.empty()) s -= std::max(0.0f, near - gap - 7) * 0.8f;
      const float mid = static_cast<float>(std::abs(x - n / 2) + std::abs(y - n / 2));
      if (kind == SiteKind::City) s += (river > 0 ? 14.0f : 0.0f) + (count(x, y, 7, Land::Sea) > 4 ? 9.0f : 0.0f) - mid * 0.28f;
      switch (living) {
        case Living::Farming: s += (count(x, y, 4, Land::Plain) + count(x, y, 4, Land::Meadow) * 0.6f) * 0.28f; break;
        case Living::Fishing: s += shore > 0 ? 28.0f : river > 0 ? 4.0f : -20.0f; break;
        case Living::Mining: s += (count(x, y, 4, Land::Mountain) * 1.2f + count(x, y, 4, Land::Hill) * 0.5f) * 0.55f; break;
        case Living::Logging: s += count(x, y, 4, Land::Forest) * 0.38f; break;
        case Living::Herding: s += (count(x, y, 4, Land::Meadow) + count(x, y, 4, Land::Hill)) * 0.32f; break;
        default: break;
      }
      if (s > top) { top = s; bx = x; by = y; }
    }
    sites_.push_back({name, kind, living, bx, by});
  };
  size_t named = 0;
  auto next = [&]() { std::string t = std::string(a[first[named % kFirst]]) + b[last[named % 12]]; ++named; return t; };
  place(SiteKind::City, Living::Market, lore::kCity);
  const Living townLiving[] = {Living::Fishing, Living::Mining, Living::Farming, Living::Herding, Living::Logging};
  const Living villageLiving[] = {Living::Mining, Living::Fishing, Living::Herding, Living::Farming, Living::Mining, Living::Fishing, Living::Farming, Living::Logging};  // what the three towns do not do
  for (int i = 0; i < towns; ++i) { if (i < lore::kTowns) place(SiteKind::Town, lore::kTown[i].living, lore::kTown[i].name); else place(SiteKind::Town, townLiving[i % 5], next()); }
  for (int i = 0; i < villages; ++i) place(SiteKind::Village, villageLiving[i % 8], next());
}

void Region::layRoads() {
  const int n = map_.n, k = static_cast<int>(sites_.size()); std::vector<bool> worn(static_cast<size_t>(n * n), false);
  std::vector<bool> built(static_cast<size_t>(n * n), false); for (const Site& s : sites_) built[static_cast<size_t>(s.y * n + s.x)] = true;
  // The easiest way across country. Existing roads are easier still, so new ones join them.
  auto walk = [&](int from, int to, std::vector<int32_t>* path) -> float {
    std::vector<float> d(static_cast<size_t>(n * n), 1e9f); std::vector<int> back(static_cast<size_t>(n * n), -1); Frontier f;
    int s = sites_[static_cast<size_t>(from)].y * n + sites_[static_cast<size_t>(from)].x, e = sites_[static_cast<size_t>(to)].y * n + sites_[static_cast<size_t>(to)].x;
    d[static_cast<size_t>(s)] = 0; f.push({0, s});
    while (!f.empty()) {
      auto [c, i] = f.top(); f.pop(); if (c > d[static_cast<size_t>(i)]) continue; if (i == e) break;
      for (int q = 0; q < 8; ++q) {
        int x = i % n + kX[q], y = i / n + kY[q]; if (x < 1 || y < 1 || x >= n - 1 || y >= n - 1) continue;
        float w = stepOver(map_.at(x, y)); if (w <= 0) continue; size_t j = static_cast<size_t>(y * n + x);
        if (worn[j]) w = std::min(w, 1.0f) * 0.45f;
        if (built[j] && static_cast<int>(j) != e) w += 30;  // through traffic goes by the settlement's own roads
        float nd = c + w * (q < 4 ? 1.0f : 1.42f); if (nd < d[j]) { d[j] = nd; back[j] = i; f.push({nd, static_cast<int>(j)}); }
      }
    }
    if (path) { path->clear(); for (int i = e; i >= 0; i = back[static_cast<size_t>(i)]) path->push_back(i); std::reverse(path->begin(), path->end()); }
    return d[static_cast<size_t>(e)];
  };
  auto build = [&](int a, int b) {
    Road r; r.a = static_cast<int16_t>(a); r.b = static_cast<int16_t>(b); walk(a, b, &r.cells);
    for (size_t i = 1; i < r.cells.size(); ++i) {
      int p = r.cells[i - 1], q = r.cells[i]; float len = p % n != q % n && p / n != q / n ? 1.42f : 1.0f; Land l = map_.land[static_cast<size_t>(q)];
      r.km += len * kCellKm; r.effort += len * kCellKm * (l == Land::Hill ? 1.4f : l == Land::Mountain ? 2.0f : 1.0f);
    }
    for (int32_t c : r.cells) worn[static_cast<size_t>(c)] = true;
    roads_.push_back(std::move(r));
  };
  struct Pair { float d; int a, b; }; std::vector<Pair> pairs;
  for (int a = 0; a < k; ++a) for (int b = a + 1; b < k; ++b) pairs.push_back({walk(a, b, nullptr), a, b});
  std::sort(pairs.begin(), pairs.end(), [](const Pair& x, const Pair& y) { return x.d != y.d ? x.d < y.d : x.a != y.a ? x.a < y.a : x.b < y.b; });
  std::vector<int> group; for (int i = 0; i < k; ++i) group.push_back(i);
  for (const Pair& p : pairs) { int x = group[static_cast<size_t>(p.a)], y = group[static_cast<size_t>(p.b)]; if (x == y) continue; build(p.a, p.b); for (int& g : group) if (g == y) g = x; }
  // A few more where the way round is much longer than the way across.
  for (const Pair& p : pairs) { float round = 0; std::vector<int16_t> r = route(p.a, p.b); for (size_t i = 1; i < r.size(); ++i) for (const Road& o : roads_) if ((o.a == r[i] && o.b == r[i - 1]) || (o.b == r[i] && o.a == r[i - 1])) { round += o.effort; break; } if (round > p.d * kCellKm * 1.55f && roads_.size() < static_cast<size_t>(k + k / 2)) build(p.a, p.b); }
}

// Across country from a cell to the settlement that is easiest to reach. Going along a road that is already there costs little.
int Region::trackTo(int x0, int y0, int from, Road& out) const {
  const int n = map_.n; std::vector<bool> worn(static_cast<size_t>(n * n), false); std::vector<int> town(static_cast<size_t>(n * n), -1); std::vector<float> d(static_cast<size_t>(n * n), 1e9f); std::vector<int> back(static_cast<size_t>(n * n), -1); Frontier f;
  for (const Road& r : roads_) for (int32_t c : r.cells) worn[static_cast<size_t>(c)] = true;
  for (size_t i = 0; i < sites_.size(); ++i) { bool joined = static_cast<int>(i) == from; for (const Road& r : roads_) joined = joined || (from >= 0 && ((r.a == from && r.b == static_cast<int>(i)) || (r.b == from && r.a == static_cast<int>(i)))); town[static_cast<size_t>(sites_[i].y * n + sites_[i].x)] = joined ? -2 : static_cast<int>(i); }
  const int s = y0 * n + x0; d[static_cast<size_t>(s)] = 0; f.push({0, s}); int end = -1;
  while (!f.empty()) {
    auto [c, i] = f.top(); f.pop(); if (c > d[static_cast<size_t>(i)]) continue;
    if (i != s && town[static_cast<size_t>(i)] >= 0) { end = i; break; }
    if (i != s && town[static_cast<size_t>(i)] == -2) continue;
    for (int q = 0; q < 8; ++q) {
      const int x = i % n + kX[q], y = i / n + kY[q]; if (x < 1 || y < 1 || x >= n - 1 || y >= n - 1) continue;
      float w = stepOver(map_.at(x, y)); if (w <= 0) continue;
      const size_t j = static_cast<size_t>(y * n + x); if (worn[j]) w = std::min(w, 1.0f) * 0.7f;
      const float nd = c + w * (q < 4 ? 1.0f : 1.42f); if (nd < d[j]) { d[j] = nd; back[j] = i; f.push({nd, static_cast<int>(j)}); }
    }
  }
  if (end < 0) return -1;
  out = Road{}; for (int i = end; i >= 0; i = back[static_cast<size_t>(i)]) out.cells.push_back(i);
  std::reverse(out.cells.begin(), out.cells.end()); out.b = static_cast<int16_t>(town[static_cast<size_t>(end)]);
  for (size_t i = 1; i < out.cells.size(); ++i) { const int p = out.cells[i - 1], q = out.cells[i]; const float len = p % n != q % n && p / n != q / n ? 1.42f : 1.0f; const Land l = map_.land[static_cast<size_t>(q)]; out.km += len * kCellKm; out.effort += len * kCellKm * (worn[static_cast<size_t>(q)] ? 1.0f : 1.2f) * (l == Land::Hill ? 1.4f : l == Land::Mountain ? 2.0f : 1.0f); }
  return out.b;
}

std::vector<int16_t> Region::route(int a, int b, bool shut) const {
  const size_t k = sites_.size(); std::vector<float> d(k, 1e9f); std::vector<int> back(k, -1); std::vector<bool> done(k, false);
  if (a < 0 || b < 0 || a >= static_cast<int>(k) || b >= static_cast<int>(k)) return {};
  const int32_t today = static_cast<int32_t>(now_ / kDay); d[static_cast<size_t>(a)] = 0;
  for (size_t step = 0; step < k; ++step) {
    int c = -1; for (size_t i = 0; i < k; ++i) if (!done[i] && d[i] < 1e8f && (c < 0 || d[i] < d[static_cast<size_t>(c)])) c = static_cast<int>(i);
    if (c < 0) break;
    done[static_cast<size_t>(c)] = true;
    for (const Road& r : roads_) { if ((!shut && r.closedUntil > today) || (r.a != c && r.b != c)) continue; size_t o = static_cast<size_t>(r.a == c ? r.b : r.a); float nd = d[static_cast<size_t>(c)] + r.effort; if (nd < d[o]) { d[o] = nd; back[o] = c; } }
  }
  if (d[static_cast<size_t>(b)] > 1e8f) return {};
  std::vector<int16_t> out; for (int c = b; c >= 0; c = back[static_cast<size_t>(c)]) out.push_back(static_cast<int16_t>(c));
  std::reverse(out.begin(), out.end()); return out;
}

int Region::minutesBetween(int a, int b) const {
  if (a == b) return 0;
  std::vector<int16_t> r = route(a, b); if (r.empty()) return -1;
  float e = 0; const int32_t today = static_cast<int32_t>(now_ / kDay);
  for (size_t i = 1; i < r.size(); ++i) { float best = 1e9f; for (const Road& o : roads_) if (o.closedUntil <= today && ((o.a == r[i] && o.b == r[i - 1]) || (o.b == r[i] && o.a == r[i - 1]))) best = std::min(best, o.effort); e += best; }
  const Weather& w = town(a).weather();
  return static_cast<int>(e * 12.5f * (w.rain > 0.3f ? (w.snow ? 1.4f : 1.15f) : 1.0f)) + 5;  // a steady walk
}

Vec2 Region::where(const Journey& j, double t) const {
  std::vector<int32_t> cells;
  for (size_t i = 1; i < j.via.size(); ++i) for (const Road& r : roads_) {
    const bool fwd = r.a == j.via[i - 1] && r.b == j.via[i]; if (!fwd && !(r.b == j.via[i - 1] && r.a == j.via[i])) continue;
    if (fwd) cells.insert(cells.end(), r.cells.begin(), r.cells.end()); else cells.insert(cells.end(), r.cells.rbegin(), r.cells.rend());
    break;
  }
  if (cells.empty()) return {};
  double k = j.stage == Stage::There ? 1 : (t - static_cast<double>(j.departT)) / static_cast<double>(std::max<Minute>(1, j.arriveT - j.departT)); k = k < 0 ? 0 : k > 1 ? 1 : k;
  const float at = static_cast<float>(k) * static_cast<float>(cells.size() - 1); size_t i = static_cast<size_t>(at), n = std::min(i + 1, cells.size() - 1); const float f = at - static_cast<float>(i);
  auto x = [&](size_t q) { return static_cast<float>(cells[q] % map_.n) + 0.5f; }; auto y = [&](size_t q) { return static_cast<float>(cells[q] / map_.n) + 0.5f; };
  return {x(i) + (x(n) - x(i)) * f, y(i) + (y(n) - y(i)) * f};
}

Region::Region(const RegionConfig& cfg) {
  rng_ = Rng(cfg.seed ^ 0x524547494fULL); Rng land(cfg.seed ^ 0x4c414e44ULL);
  shapeLand(land); settle(land, cfg.towns, cfg.villages); layRoads();
  history_ = std::make_unique<History>(); history_->make(cfg.seed, map_, sites_, roads_, name_, cfg.startYear);
  std::vector<std::string> names; for (const Site& s : sites_) names.push_back(s.name);
  for (size_t i = 0; i < sites_.size(); ++i) {
    TownConfig c; c.seed = mix64(cfg.seed * 1000003u + i); c.startYear = cfg.startYear; c.aging = cfg.aging; c.walkMetresPerMinute = cfg.walkMetresPerMinute; c.kind = sites_[i].kind; c.living = sites_[i].living; c.name = sites_[i].name; c.index = static_cast<int>(i); c.inRegion = true; c.past = history_.get();
    c.population = c.kind == SiteKind::City ? 900 : c.kind == SiteKind::Town ? 300 : 90; c.population += land.between(-c.population / 12, c.population / 12);
    towns_.push_back(std::make_unique<Town>(c)); towns_.back()->siteNames_ = names;
  }
  now_ = towns_[0]->now(); flow_.assign(sites_.size() * sites_.size() * static_cast<size_t>(kGoods), 0);
  for (int i = 0; i < size(); ++i) at(i).homeCell_ = {static_cast<float>(sites_[static_cast<size_t>(i)].x) + 0.5f, static_cast<float>(sites_[static_cast<size_t>(i)].y) + 0.5f};
  bindFamilies(); tracePeople(); commemorate(); raisePowers(); fillWilds(); openDepths(); wakeMagic();
  life_ = std::make_unique<Life>(); life_->dice = mix64(cfg.seed ^ 0x4c494645ULL); for (auto& t : towns_) t->life_ = life_.get();
  raiseLandmarks(cfg.seed); craft_ = std::make_unique<Craft>(); craft_->dice = mix64(cfg.seed ^ 0x4352414654ULL); for (auto& t : towns_) t->craft_ = craft_.get(); homestead_ = std::make_unique<Homestead>(); homestead_->dice = mix64(cfg.seed ^ 0x484f555345ULL); realm_ = std::make_unique<Realm>(); realm_->dice = mix64(cfg.seed ^ 0x5245414c4dULL);
  stirStrife(cfg.seed); openCourts(cfg.seed); openCustoms(cfg.seed); openHands(cfg.seed); openKept(cfg.seed); raiseWar(cfg.seed); openNear(cfg.seed); openVigil(cfg.seed); openOmen(cfg.seed);
}

Minute Region::nextStop(Minute end) const { Minute s = (now_ / 60 + 1) * 60; const Minute v = now_ - now_ % kDay + kVerdictAt; if (now_ < v) s = std::min(s, v); return std::min(s, end); }

void Region::advance(int minutes) {
  sync();
  const Minute end = now_ + std::max(0, minutes);
  while (now_ < end) {
    const Minute stop = nextStop(end);
    for (auto& t : towns_) if (t->now() < stop) t->advance(static_cast<int>(stop - t->now()));
    if (outside_ && depths_->inside < 0) noticed(stop);
    now_ = stop;
    if (now_ % 60 == 0) hourly(); else if (now_ % kDay == kVerdictAt) verdicts();
  }
}

// Deeds and conversations move only the player's own town forward; everyone else catches up here.
void Region::sync() {
  Minute far = now_; for (const auto& t : towns_) far = std::max(far, t->now());
  while (now_ < far) {
    const Minute stop = nextStop(far);
    for (auto& t : towns_) if (t->now() < stop) t->advance(static_cast<int>(stop - t->now()));
    if (outside_ && depths_->inside < 0) noticed(stop);
    now_ = stop;
    if (now_ % 60 == 0) hourly(); else if (now_ % kDay == kVerdictAt) verdicts();
  }
  watchPlayer();
}

void Region::hourly() {
  wilderness(); underground(); enchantment(); mortality();
  for (Journey& j : journeys_) {
    if (j.stage == Stage::Out && now_ >= j.arriveT) arrive(j);
    else if (j.stage == Stage::There && now_ >= j.leaveT) turnBack(j);
    else if (j.stage == Stage::Back && now_ >= j.arriveT) comeHome(j);
  }
  journeys_.erase(std::remove_if(journeys_.begin(), journeys_.end(), [](const Journey& j) { return j.stage == Stage::Done; }), journeys_.end());
  const int hour = static_cast<int>(now_ % kDay) / 60; const Date d = dateOf(now_);
  if (hour == 0) for (float& f : flow_) f *= 6.0f / 7.0f;
  if (hour == 3) intrigue();
  if (hour == 2) keepChronicle();
  if (hour == 6) sendCarts();
  if (hour == 7) { visits(); if (d.weekday == kMarketDay) marketDay(); }
  if (hour == 8) movers();
  if (hour == 11) strifeDaily();
  courts(hour); revels(hour); handsHourly(hour); tending(hour); campaigning(hour); neighbourly(hour); vigilHourly(hour); omenHourly(hour);
  if (hour == 17) homesteads();
  if (hour == 6 || hour == 8 || hour == 9 || hour == 18) settlements();
  if (hour == 1 && d.weekday == 0) for (size_t i = 0; i < towns_.size(); ++i) { if (sites_[i].kind != SiteKind::City) towns_[0]->treasury_ += towns_[i]->crown_; towns_[i]->crown_ = 0; }  // the crown spends in its city
  if (hour == 2 && d.weekday % 3 == 0) for (size_t i = 1; i < towns_.size(); ++i) {  // and sends relief where people go hungry
    if (towns_[i]->founder_) continue;  // nobody asked the crown before starting it
    const TownStats s = towns_[i]->stats(); if (s.avgFood > 68 || towns_[i]->treasury_ > 1500 * towns_[i]->scale_) continue;
    const float aid = std::min(towns_[0]->treasury_ * 0.2f, static_cast<float>(s.population) * 7); towns_[0]->treasury_ -= aid; towns_[i]->treasury_ += aid;
  }
}

std::vector<RegionNews> Region::news(int max) const {
  std::vector<RegionNews> out;
  for (int i = 0; i < size(); ++i) { int k = 0; const std::vector<Event>& ev = town(i).events(); for (size_t e = ev.size(); e-- > 0 && k < max;) if (ev[e].weight >= 2 && ev[e].origin < 0) { out.push_back({ev[e].t, i, ev[e].id}); ++k; } }
  std::sort(out.begin(), out.end(), [](const RegionNews& a, const RegionNews& b) { return a.t != b.t ? a.t > b.t : a.town != b.town ? a.town < b.town : a.event > b.event; });
  if (static_cast<int>(out.size()) > max) out.resize(static_cast<size_t>(max));
  return out;
}

void Region::closeRoad(int road, int days) { if (road >= 0 && road < static_cast<int>(roads_.size())) roads_[static_cast<size_t>(road)].closedUntil = days > 0 ? static_cast<int32_t>(now_ / kDay) + days : 0; }

}  // namespace hz
