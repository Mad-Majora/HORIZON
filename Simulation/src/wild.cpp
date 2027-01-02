// The life of the country between settlements, and what happens where it meets people.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
struct Nature { const char *one, *many, *group; float size, power, need, hunger, speed; int herd, bands; float births, deadly; float likes[7]; };  // likes: sea, river, plain, meadow, forest, hill, mountain
const Nature kNature[kBeasts] = {
  {"hare", "hares", "some ", 0.12f, 0, 0, 0, 3, 24, 20, 1.5f, 0, {0, 0.1f, 0.8f, 1, 0.4f, 0.3f, 0}},
  {"deer", "deer", "a herd of ", 1, 0.2f, 0, 0, 6, 26, 42, 0.55f, 0, {0, 0.2f, 0.4f, 0.8f, 1, 0.4f, 0}},
  {"boar", "boar", "a sounder of ", 0.9f, 1.2f, 0, 0, 4, 14, 18, 0.7f, 0.04f, {0, 0.1f, 0.2f, 0.3f, 1, 0.2f, 0}},
  {"wild goat", "wild goats", "a band of ", 0.5f, 0.1f, 0, 0, 5, 24, 16, 0.5f, 0, {0, 0, 0.1f, 0.2f, 0.1f, 1, 0.9f}},
  {"aurochs", "aurochs", "a herd of ", 4, 2.5f, 0, 0, 4, 30, 8, 0.3f, 0.08f, {0, 0.2f, 1, 0.9f, 0.2f, 0.1f, 0}},
  {"wolf", "wolves", "a pack of ", 0.4f, 0.9f, 0.12f, 0.24f, 9, 7, 9, 0.45f, 0.10f, {0, 0.1f, 0.4f, 0.4f, 1, 0.8f, 0.3f}},
  {"bear", "bears", "", 1.5f, 4, 0.5f, 0.2f, 5, 1, 9, 0.25f, 0.14f, {0, 0.5f, 0.2f, 0.3f, 1, 0.8f, 0.3f}},
  {"troll", "trolls", "", 3, 9, 1.4f, 0.3f, 4, 1, 3, 0, 0.30f, {0, 0.3f, 0.2f, 0.2f, 0.5f, 1, 0.9f}},
  {"gryphon", "gryphons", "a pair of ", 2, 6, 0.7f, 0.25f, 22, 2, 2, 0.1f, 0.18f, {0, 0.2f, 0.3f, 0.3f, 0.2f, 0.9f, 1}},
  {"barrow-wight", "barrow-wights", "", 0, 1.8f, 0, 0, 3, 4, 3, 0, 0.30f, {0, 0.1f, 1, 1, 1, 1, 0.3f}},
  {"wyrm", "wyrms", "", 9, 24, 4, 0.13f, 30, 1, 1, 0, 0.45f, {0, 0.2f, 0.3f, 0.3f, 0.3f, 0.9f, 1}},
  {"lake serpent", "lake serpents", "", 7, 16, 2, 0.15f, 9, 1, 1, 0, 0.25f, {0, 1, 0, 0, 0, 0, 0}}};
const Nature& nature(Beast k) { return kNature[static_cast<int>(k)]; }
bool grazes(Beast k) { return k <= Beast::Aurochs; }
bool swims(Beast k) { return k == Beast::Serpent; }
bool flies(Beast k) { return k == Beast::Gryphon || k == Beast::Wyrm; }
size_t ix(int i) { return static_cast<size_t>(i); }
constexpr int kBlock = 4;
std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
std::string article(const std::string& s) { return std::string(s.find_first_of("aeiou") == 0 ? "an " : "a ") + s; }
std::string bearing(float dx, float dy) {  // y grows to the south
  const float ax = std::fabs(dx), ay = std::fabs(dy); const std::string ns = dy < 0 ? "north" : "south", ew = dx < 0 ? "west" : "east";
  return ay > ax * 2.4f ? ns : ax > ay * 2.4f ? ew : ns + "-" + ew;
}
}  // namespace

const char* beastName(Beast k, bool many) { return many ? nature(k).many : nature(k).one; }
std::string beastGroup(Beast k, int count) {
  if (count <= 1) return article(nature(k).one);
  return std::string(*nature(k).group ? nature(k).group : count < 5 ? "a few " : "many ") + nature(k).many;
}
bool dangerous(Beast k) { return k >= Beast::Wolf || k == Beast::Boar; }
bool monstrous(Beast k) { return k >= Beast::Troll; }

// Everything that moves out there. It borrows the region for the length of a call.
struct Wildlife {
  Region& r; Wilds& w; Rng rng; float plenty[kBeasts] = {};  // how many there are, against how many the land can carry
  explicit Wildlife(Region& region) : r(region), w(*region.wilds_) { rng.s = w.dice; for (const Band& b : w.bands) plenty[static_cast<int>(b.kind)] += static_cast<float>(b.count); for (int k = 0; k < kBeasts; ++k) plenty[k] /= static_cast<float>(kNature[k].bands * kNature[k].herd); }
  ~Wildlife() { w.dice = rng.s; }
  Wildlife(const Wildlife&) = delete;
  Wildlife& operator=(const Wildlife&) = delete;

  int hour() const { return static_cast<int>(r.now_ % kDay) / 60; }
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  Season season() const { return dateOf(r.now_).season; }
  bool night() const { return hour() >= 21 || hour() < 5; }
  int side() const { return r.map_.n / kBlock; }
  float& grass(float x, float y) { const int s = side(); return w.grass[ix(clampi(static_cast<int>(y) / kBlock, 0, s - 1) * s + clampi(static_cast<int>(x) / kBlock, 0, s - 1))]; }
  Land land(float x, float y) const { return x < 0 || y < 0 ? Land::Sea : r.map_.at(static_cast<int>(x), static_cast<int>(y)); }
  float likes(Beast k, Land l) const { return nature(k).likes[static_cast<int>(l)]; }
  static float apart(float x, float y, float u, float v) { return std::sqrt((x - u) * (x - u) + (y - v) * (y - v)); }
  float toTown(float x, float y, int t) const { const Site& s = r.sites_[ix(t)]; return apart(x, y, static_cast<float>(s.x) + 0.5f, static_cast<float>(s.y) + 0.5f); }
  int nearTown(float x, float y, float& d) const { int best = 0; d = 1e9f; for (int t = 0; t < r.size(); ++t) { const float q = toTown(x, y, t); if (q < d) { d = q; best = t; } } return best; }
  float edge(int t) const { return r.sites_[ix(t)].kind == SiteKind::City ? 3.0f : r.sites_[ix(t)].kind == SiteKind::Town ? 2.0f : 1.4f; }  // how far the houses reach
  Band* find(int32_t id) { for (Band& b : w.bands) if (b.id == id) return &b; return nullptr; }
  int code(const Band& b, bool fatal) const { return beastCode(b.kind, b.legend, fatal); }

  Band& add(Beast k, float x, float y, int count) {
    Band b; b.id = w.next++; b.kind = k; b.x = b.px = x; b.y = b.py = y; b.denX = static_cast<int16_t>(x); b.denY = static_cast<int16_t>(y); b.count = count; b.fed = rng.range(55, 95);
    w.bands.push_back(b); return w.bands.back();
  }
  bool spot(Beast k, float& x, float& y, bool border) {
    const int n = r.map_.n; float best = 0; bool ok = false;
    if (swims(k)) { for (int b = 3; b < n - 3; ++b) for (int a = 3; a < n - 3; ++a) if (r.map_.at(a, b) == Land::River) { const float u = static_cast<float>(a) + 0.5f, v = static_cast<float>(b) + 0.5f; float d; nearTown(u, v, d); const float s = static_cast<float>(r.map_.flow[ix(b * n + a)]) + rng.range(0, 40); if (d > 5 && s > best) { best = s; x = u; y = v; ok = true; } } return ok; }  // the deepest water there is
    for (int i = 0; i < 60; ++i) {
      int a = rng.between(3, n - 4), b = rng.between(3, n - 4); if (border) { const int s = rng.below(4); (s < 2 ? a : b) = s % 2 ? n - 4 : 3; }
      const float u = static_cast<float>(a) + 0.5f, v = static_cast<float>(b) + 0.5f; float d; nearTown(u, v, d); if (d < (dangerous(k) ? 9 : 4)) continue;
      const float s = likes(k, land(u, v)) + rng.range(0, 0.5f); if (likes(k, land(u, v)) > 0.25f && s > best) { best = s; x = u; y = v; ok = true; }
    }
    return ok;
  }
  void name(Band& b) {
    static const char* const a[] = {"Old Ragged", "Greymaw", "The Lame One", "Split-Ear", "Black Meg", "Bonechewer", "The Widow", "One-Eye", "Grindle", "Hob's Bane", "Long Tooth", "The Grey Lady", "Rattlejaw", "Cold Anna", "Thornback", "The Tithe-Taker", "Old Hunger", "Whitefoot", "Marrowlock", "The Quiet One"};
    for (int i = 0; i < 40; ++i) { std::string s = a[rng.below(20)]; if (i >= 20) s += " the Younger"; if (std::find(w.legends.begin(), w.legends.end(), s) == w.legends.end()) { b.legend = static_cast<int16_t>(w.legends.size()); w.legends.push_back(s); return; } }
  }

  void begin() {
    w.grass.assign(ix(side() * side()), 60); w.dread.assign(ix(r.size()), 0);
    for (int k = 0; k < kBeasts; ++k) {
      const Beast kind = static_cast<Beast>(k); if (kind == Beast::Wight || kind == Beast::Wyrm) continue;
      const Nature& q = nature(kind); for (int i = 0; i < q.bands; ++i) { float x = 0, y = 0; if (spot(kind, x, y, false)) { const int c = q.herd <= 2 ? q.herd : rng.between(q.herd / 2, q.herd); add(kind, x, y, c); } }
    }
    // Whatever nobody ever killed is still out there, and the dead of old battles do not all lie still.
    const History& h = *r.history_; int wights = 0; bool wyrm = false;
    for (const Mark& m : h.marks) {
      const float x = static_cast<float>(m.x) + 0.5f, y = static_cast<float>(m.y) + 0.5f; float d; nearTown(x, y, d);
      if (m.kind == MarkKind::Lair && m.event >= 0) {
        const Past& e = h.events[ix(m.event)]; bool slain = false; for (const Past& o : h.events) if (o.kind == PastKind::Slain && o.cause == e.id) slain = true;
        if (slain) continue;
        Band& b = add(e.shade % 3 == 0 ? Beast::Wyrm : e.shade % 3 == 1 ? Beast::Boar : Beast::Wolf, x, y, 1); wyrm = wyrm || b.kind == Beast::Wyrm;
        const std::string s = e.shade % 3 == 0 ? "the Wyrm of " + m.name : e.shade % 3 == 1 ? "the Black Boar" : "the Winter Wolf"; b.legend = static_cast<int16_t>(w.legends.size()); w.legends.push_back(s); b.kills = e.number;
      } else if ((m.kind == MarkKind::Battlefield || m.kind == MarkKind::Ruin) && d > 6 && wights < nature(Beast::Wight).bands) { add(Beast::Wight, x, y, rng.between(2, 4)); ++wights; }
    }
    if (!wyrm && rng.chance(0.5f)) { float x = 0, y = 0; if (spot(Beast::Wyrm, x, y, false)) add(Beast::Wyrm, x, y, 1); }
  }

  // ---------------------------------------------------------------- moving about

  void walk(Band& b, float tx, float ty, float speed) {
    float dx = tx - b.x, dy = ty - b.y; const float d = std::sqrt(dx * dx + dy * dy); if (d < 0.05f) return;
    const float s = std::min(speed, d); dx *= s / d; dy *= s / d;
    static const float turn[5][2] = {{1, 0}, {0.707f, 0.707f}, {0.707f, -0.707f}, {0, 1}, {0, -1}};
    for (const float* t : turn) {
      const float x = b.x + dx * t[0] - dy * t[1], y = b.y + dx * t[1] + dy * t[0]; const float hi = static_cast<float>(r.map_.n) - 1.5f;
      if (x < 1.5f || y < 1.5f || x > hi || y > hi) continue;
      if (!flies(b.kind) && land(x, y) == Land::Sea) continue;
      if (swims(b.kind) && land(x, y) != Land::River) continue;
      float near; const int q = nearTown(x, y, near); if (near < edge(q) && toTown(b.x, b.y, q) > near) continue;  // nothing walks in among the houses
      b.x = x; b.y = y; return;
    }
    b.goX = b.goY = -1;
  }
  void seek(Band& b, int reach) {  // somewhere better
    const bool eats = grazes(b.kind); float best = -1e9f; b.goX = b.goY = -1;
    for (int i = 0; i < (swims(b.kind) ? 80 : 9); ++i) {
      const int x = clampi(static_cast<int>(b.x) + rng.between(-reach, reach), 2, r.map_.n - 3), y = clampi(static_cast<int>(b.y) + rng.between(-reach, reach), 2, r.map_.n - 3); const float u = static_cast<float>(x) + 0.5f, v = static_cast<float>(y) + 0.5f;
      const float like = likes(b.kind, land(u, v)); if (like <= 0) continue;
      float d; nearTown(u, v, d); float s = like * 2 + (eats ? grass(u, v) * 0.02f : 0) + rng.range(0, 0.4f);
      if (d < 5) s -= eats && b.fed < 30 ? -0.8f : 1.6f;  // hunger makes them bold
      if (!eats) s -= apart(u, v, static_cast<float>(b.denX), static_cast<float>(b.denY)) * 0.06f;
      if (s > best) { best = s; b.goX = static_cast<int16_t>(x); b.goY = static_cast<int16_t>(y); }
    }
  }
  bool go(Band& b, float speed) {
    if (b.goX < 0) return false;
    const float x = static_cast<float>(b.goX) + 0.5f, y = static_cast<float>(b.goY) + 0.5f; walk(b, x, y, speed);
    if (apart(b.x, b.y, x, y) < 0.6f) b.goX = b.goY = -1;
    return true;
  }

  void graze(Band& b) {
    const Nature& q = nature(b.kind); const Band* threat = nullptr; float near = 2.6f;
    for (const Band& o : w.bands) if (o.act == Roam::Hunt && !grazes(o.kind) && o.count > 0) { const float d = apart(o.x, o.y, b.x, b.y); if (d < near) { near = d; threat = &o; } }
    if (threat && b.kind != Beast::Aurochs) { b.act = Roam::Flee; b.goX = b.goY = -1; walk(b, b.x * 2 - threat->x + rng.range(-1, 1), b.y * 2 - threat->y + 0.1f, q.speed * 0.8f); return; }
    if (night() && b.kind != Beast::Hare) { b.act = Roam::Rest; b.fed = std::max(0.0f, b.fed - 0.5f); return; }
    if (b.goX >= 0) { b.act = Roam::Travel; go(b, q.speed * 0.4f); b.fed = std::max(0.0f, b.fed - 0.6f); return; }
    b.act = Roam::Graze; float& g = grass(b.x, b.y); const float want = static_cast<float>(b.count) * q.size * 0.05f;
    if (g > 8) { g = std::max(0.0f, g - want); b.fed = std::min(100.0f, b.fed + 2.6f); } else b.fed = std::max(0.0f, b.fed - 1.0f);
    if (g < 14 || rng.chance(0.03f)) seek(b, g < 14 ? 16 : 8);
    else { const float dx = rng.range(-0.5f, 0.5f), dy = rng.range(-0.5f, 0.5f); walk(b, b.x + dx, b.y + dy, 0.4f); }
  }

  void prowl(Band& b) {
    const Nature& q = nature(b.kind);
    if (b.kind == Beast::Wight) {  // they keep to their graves, and walk only after dark
      const float x = static_cast<float>(b.denX) + 0.5f, y = static_cast<float>(b.denY) + 0.5f;
      if (!night()) { b.act = Roam::Den; walk(b, x, y, q.speed); return; }
      b.act = Roam::Prowl; const float dx = rng.range(-4, 4), dy = rng.range(-4, 4); walk(b, x + dx, y + dy, 1.5f); return;
    }
    if (b.kind == Beast::Bear && season() == Season::Winter) { b.act = Roam::Den; return; }
    b.fed = std::max(0.0f, b.fed - q.hunger);
    if (b.kind == Beast::Bear && b.fed < 55 && likes(Beast::Bear, land(b.x, b.y)) > 0.4f) b.fed += 0.45f;  // roots, berries and fish
    if (swims(b.kind) && b.fed < 70) b.fed += 0.35f;  // fish, mostly
    if (b.fed < 60 || b.act == Roam::Hunt) {
      Band* prey = nullptr; float near = b.fed < 25 ? 26.0f : 15.0f;
      for (Band& o : w.bands) if (grazes(o.kind) && o.count > 0 && o.legend < 0 && (o.kind != Beast::Aurochs || b.count > 5 || monstrous(b.kind)) && (o.kind != Beast::Hare || b.kind == Beast::Wolf)) { const float d = apart(o.x, o.y, b.x, b.y); if (d < near) { near = d; prey = &o; } }
      // Sheep are slower than deer.
      if (b.fed < 38 && (night() || monstrous(b.kind))) {
        float d; const int t = nearTown(b.x, b.y, d);
        if (d < (monstrous(b.kind) ? 24.0f : 15.0f) && (!prey || near > 5 || rng.chance(0.2f))) {
          const Site& s = r.sites_[ix(t)]; b.act = Roam::Prowl; walk(b, static_cast<float>(s.x) + 0.5f, static_cast<float>(s.y) + 0.5f, std::min(q.speed, std::max(0.0f, d - edge(t) - 0.3f)));
          if (toTown(b.x, b.y, t) < edge(t) + 1.0f) steal(b, t);
          return;
        }
      }
      if (prey) {
        b.act = Roam::Hunt; b.goX = b.goY = -1; walk(b, prey->x, prey->y, q.speed);
        if (apart(b.x, b.y, prey->x, prey->y) < 0.8f && rng.chance(0.36f * clampf(plenty[static_cast<int>(prey->kind)] * 1.5f - 0.35f, 0.02f, 1))) {
          const int n = std::min(prey->count, prey->kind == Beast::Hare ? 3 : 1 + rng.below(1 + b.count / 5)); prey->count -= n; w.eaten += n; b.fed = std::min(100.0f, b.fed + 90 * static_cast<float>(n) * nature(prey->kind).size / (static_cast<float>(b.count) * q.need)); b.act = Roam::Rest;
        }
        return;
      }
    }
    if (b.fed > 82 && rng.chance(0.5f)) { b.act = Roam::Rest; return; }
    if (b.goX < 0 && rng.chance(0.25f)) seek(b, b.kind == Beast::Wolf ? 18 : 12);
    b.act = b.goX >= 0 ? Roam::Travel : Roam::Rest; go(b, q.speed * 0.4f);
  }

  // ---------------------------------------------------------------- where they meet people

  int32_t event(int t, Ev k, Id a, Id b, Id place, int amount, int weight) { return r.at(t).happen(k, a, b, place, static_cast<float>(amount), weight); }
  void blame(Band& b, int t, float harm) {
    b.harm += harm; b.foe = static_cast<int16_t>(t); w.dread[ix(t)] = clampf(w.dread[ix(t)] + harm * (monstrous(b.kind) ? 7.0f : 4.0f), 0, 100); report(t, b);
    if (b.legend < 0 && b.kind != Beast::Wight && b.harm > (monstrous(b.kind) ? 5.0f : 9.0f)) name(b);
  }
  void report(int t, const Band& b) {
    for (Report& o : w.reports) if (o.town == t && o.band == b.id) { o.x = static_cast<int16_t>(b.x); o.y = static_cast<int16_t>(b.y); o.day = today(); o.code = code(b, false); return; }
    int n = 0; for (const Report& o : w.reports) n += o.town == t; if (n >= 10) for (size_t i = 0; i < w.reports.size(); ++i) if (w.reports[i].town == t) { w.reports.erase(w.reports.begin() + static_cast<std::ptrdiff_t>(i)); break; }
    w.reports.push_back({static_cast<int16_t>(t), b.id, code(b, false), static_cast<int16_t>(b.x), static_cast<int16_t>(b.y), today()});
  }

  void steal(Band& b, int t) {
    Town& c = r.at(t); Business* pen = nullptr;
    for (Business& s : c.businesses_) if (s.open && s.kind == BizKind::Pasture && s.stock[static_cast<int>(Good::Livestock)] >= 1 && (!pen || s.stock[static_cast<int>(Good::Livestock)] > pen->stock[static_cast<int>(Good::Livestock)])) pen = &s;
    if (!pen || !rng.chance(0.5f)) { b.fed = std::max(b.fed, 24.0f); return; }
    float& have = pen->stock[static_cast<int>(Good::Livestock)]; const float n = std::min(have, b.kind == Beast::Wyrm ? 6.0f : b.kind == Beast::Wolf ? 1.0f + static_cast<float>(b.count / 4) : 2.0f); have -= n;
    b.fed = std::min(100.0f, b.fed + 90 * n * 1.2f / (static_cast<float>(b.count) * nature(b.kind).need)); b.act = Roam::Rest;
    const int32_t e = event(t, Ev::Preyed, None, pen->owner, pen->place, code(b, false), 2); for (Id i : pen->staff) if (c.P(i).inTown) c.learn(c.P(i), e, None, None, 0, 0.95f);
    if (pen->owner >= 0 && c.P(pen->owner).inTown) c.learn(c.P(pen->owner), e, None, None, 0, 1);
    blame(b, t, 1);
  }

  float strength(const Town& c, Id i) const { const Person& p = c.P(i); const int a = c.age(p); if (a < 15) return 0.1f; return std::max(0.3f, (1.0f + p.trait[Courage] * 0.45f + (p.business >= 0 && c.B(p.business).kind == BizKind::Watch ? 0.9f : 0.0f) + (p.hobby == Hobby::Foraging ? 0.25f : 0.0f)) * (a > 55 ? 0.6f : 1.0f) * (1 - p.injury)); }
  float might(const Band& b) const { return nature(b.kind).power * static_cast<float>(b.count) * (b.legend >= 0 ? 1.35f : 1.0f); }
  bool wins(float us, float them) { const float q = us / std::max(0.2f, them); return rng.chance(q * q / (q * q + 1)); }
  void wound(Person& p, float v) { p.injury = clampf(p.injury + v, 0, 0.95f); p.health = std::max(5.0f, p.health - v * 25); }

  // Somebody on the road walks into something.
  void meet(Journey& j, Band& b) {
    Town& home = r.at(j.from); bool young = j.errand == Errand::Moving; float us = j.errand == Errand::Trade ? 1.2f : 0.4f; std::vector<Id> grown;
    for (Id i : j.party) { us += strength(home, i); if (home.age(home.P(i)) < 16) young = true; else grown.push_back(i); }
    if (grown.empty()) return;
    if (wins(us, might(b) * 0.7f)) { j.met = code(b, false); j.hurt = -1; b.goX = b.goY = -1; if (b.kind == Beast::Wolf && b.count > 1 && rng.chance(0.4f)) --b.count; seek(b, 20); report(j.stage == Stage::Out ? j.to : j.from, b); return; }
    const Id v = grown[ix(rng.below(static_cast<int>(grown.size())))]; const bool dies = !young && rng.chance(nature(b.kind).deadly);
    b.fed = std::min(100.0f, b.fed + 45); if (!j.cargo.empty()) for (Lot& l : j.cargo) l.qty *= 0.45f;
    blame(b, j.from, dies ? 5.0f : 2.0f); if (dies) ++b.kills;
    if (!dies) { const float hit = rng.range(0.25f, 0.65f); wound(home.P(v), hit); if (j.stage == Stage::Back) for (size_t k = 0; k < j.party.size(); ++k) if (j.party[k] == v) wound(r.at(j.to).P(j.there[k]), hit); j.met = code(b, false); j.hurt = v; return; }
    ++w.killed;
    w.lost.push_back({j.from, v, code(b, true), today() + 2 + rng.below(3)});
    for (size_t k = 0; k < j.party.size(); ++k) if (j.party[k] == v) { j.party.erase(j.party.begin() + static_cast<std::ptrdiff_t>(k)); if (k < j.there.size()) j.there.erase(j.there.begin() + static_cast<std::ptrdiff_t>(k)); break; }
    if (j.party.empty()) { j.cargo.clear(); j.stage = Stage::Done; } else { j.met = code(b, true); j.hurt = v; }
  }
  void roads() {
    for (Journey& j : r.journeys_) {
      if (j.stage != Stage::Out && j.stage != Stage::Back) continue;
      if (j.met >= 0) continue;
      const Vec2 at = r.where(j, static_cast<double>(r.now_));
      for (Band& b : w.bands) {
        if (!dangerous(b.kind) || b.count < 1 || b.act == Roam::Den) continue;
        const float d = apart(at.x, at.y, b.x, b.y); if (d > 3.2f) continue;
        if (b.kind >= Beast::Wolf && rng.chance(0.5f)) report(j.stage == Stage::Out ? j.to : j.from, b);
        if (d > 1.5f) continue;
        const float p = b.kind == Beast::Wolf ? (b.fed < 40 ? 0.35f : 0.02f) : b.kind == Beast::Bear ? 0.06f : b.kind == Beast::Boar ? (b.legend >= 0 ? 0.3f : 0.012f) : b.kind == Beast::Troll ? 0.4f : b.kind == Beast::Gryphon ? 0.12f : b.kind == Beast::Wight ? (night() ? 0.4f : 0.0f) : b.kind == Beast::Serpent ? 0.06f : 0.45f;
        if (rng.chance(p)) { meet(j, b); break; }
      }
    }
  }
  // People who work past the last house.
  void fields() {
    for (Band& b : w.bands) {
      if (b.count < 1 || (!dangerous(b.kind) && b.kind != Beast::Deer) || b.kind == Beast::Wight || b.act == Roam::Den) continue;
      float d; const int t = nearTown(b.x, b.y, d); if (d > edge(t) + 3.5f) continue;
      Town& c = r.at(t);
      if (b.kind == Beast::Deer || (b.kind == Beast::Boar && b.legend < 0 && !rng.chance(0.2f))) {  // the crop is better eating than the grass
        if ((season() != Season::Summer && season() != Season::Autumn) || !rng.chance(0.05f)) continue;
        for (Business& f : c.businesses_) if (f.open && f.kind == BizKind::Farm && rng.chance(0.5f)) {
          float& g = f.stock[static_cast<int>(rng.chance(0.5f) ? Good::Vegetables : Good::Grain)]; if (g < 20) continue; g *= 0.88f; b.fed = std::min(100.0f, b.fed + 20);
          if (rng.chance(0.35f)) { const int32_t e = event(t, Ev::Trampled, None, f.owner, f.place, code(b, false), 1); for (Id i : f.staff) if (c.P(i).inTown) c.learn(c.P(i), e, None, None, 0, 0.8f); report(t, b); }
          break;
        }
        continue;
      }
      if (hour() < 7 || hour() > 17 || !rng.chance(b.kind == Beast::Wolf ? (b.fed < 35 ? 0.05f : 0.0f) : b.kind == Beast::Boar || b.kind == Beast::Bear ? 0.02f : 0.07f)) continue;
      std::vector<Id> out; for (const Place& p : c.places_) if (p.outdoor && (p.kind == PlaceKind::Woods || p.kind == PlaceKind::Meadow || p.kind == PlaceKind::Field)) for (Id i : p.occupants) if (c.awakeHere(c.P(i), p.id) && c.age(c.P(i)) >= 14 && !c.P(i).player && !c.P(i).visitor) out.push_back(i);
      if (out.empty()) continue;
      const Id v = out[ix(rng.below(static_cast<int>(out.size())))]; const Id place = c.P(v).act.place; float us = 0; for (Id i : c.L(place).occupants) if (c.awakeHere(c.P(i), place)) us += strength(c, i) * 0.6f;
      if (wins(us, might(b) * 0.6f)) { seek(b, 20); const int32_t e = event(t, Ev::Faced, v, None, place, code(b, false), 1); c.learn(c.P(v), e, v, None, 0, 1); c.witness(e, place); report(t, b); continue; }
      const bool dies = c.age(c.P(v)) >= 16 && rng.chance(nature(b.kind).deadly * 0.6f); const int32_t e = event(t, Ev::Mauled, None, v, place, code(b, dies), dies ? 3 : 2); c.witness(e, place); if (!dies) c.learn(c.P(v), e, None, None, 0, 1); c.noteLife(v, e);
      const float hit = rng.range(0.25f, 0.7f); wound(c.P(v), hit); blame(b, t, dies ? 5.0f : 2.0f); if (dies) { ++b.kills; ++w.killed; c.die(c.P(v)); }
    }
  }
  void mourn(const Lost& l) {
    Town& c = r.at(l.town); Person& p = c.P(l.who); if (!p.alive) return;
    const Id gate = c.findPlace(PlaceKind::Gate, None); const int32_t e = event(l.town, Ev::Mauled, None, l.who, gate, l.code, 3); c.noteLife(l.who, e); c.witness(e, gate); p.away = false; c.die(p);
    if (p.household >= 0) for (Id i : c.houseOf(p).members) if (c.P(i).inTown) c.learn(c.P(i), e, None, None, 0, 1);
  }

  // ---------------------------------------------------------------- hunters

  void setOut(int t, Id i, Why why = Why::Hunt) {
    Town& c = r.at(t); Person& p = c.P(i); std::vector<Id>& o = c.L(p.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), i), o.end());
    c.settle(p); p.inTown = false; p.away = true; p.act = {}; p.act.kind = Act::Away; p.act.why = why; p.act.place = c.findPlace(PlaceKind::Gate, None); p.from = None;
  }
  void bringHome(int t, Id i) {
    Town& c = r.at(t); Person& p = c.P(i); if (!p.alive) return; const Id gate = c.findPlace(PlaceKind::Gate, None);
    p.inTown = true; p.away = false; p.act = {}; p.act.place = gate; c.L(gate).occupants.push_back(i); p.from = None; p.departT = p.arriveT = p.settledT = c.now_; p.food = std::max(45.0f, p.food - 10); p.rest = std::max(35.0f, p.rest - 20); p.joy = clampf(p.joy + 8, 0, 100); c.scheduleWake(p, c.now_ + 2);
  }
  int minutes(float d) const { return static_cast<int>(d * kCellKm * 19) + 10; }  // across country, on foot
  bool launch(int t, const Band& b, const std::vector<Id>& party, bool paid) {
    if (party.empty()) return false;
    Hunt h; h.id = w.next++; h.town = static_cast<int16_t>(t); h.band = b.id; h.party = party; h.x = b.x; h.y = b.y; h.paid = paid; h.departT = r.now_; h.thereT = r.now_ + minutes(toTown(b.x, b.y, t)) + 60 * rng.between(1, 3);
    for (Id i : party) setOut(t, i);
    w.hunts.push_back(h); return true;
  }
  float sellMeat(int t, float meat) {  // to whoever has a use for it
    Town& c = r.at(t); float got = 0; const float unit = c.price_[static_cast<int>(Good::Meat)] * 0.6f;
    for (Business& s : c.businesses_) if (meat > 0.5f && s.open && (s.kind == BizKind::Butcher || s.kind == BizKind::Tavern || s.kind == BizKind::Store) && s.coin > 60) { const float q = std::min(meat, (s.coin - 50) * 0.5f / unit); s.stock[static_cast<int>(s.kind == BizKind::Tavern ? Good::Meat : Good::Meat)] += q; s.coin -= q * unit; got += q * unit; meat -= q; }
    return got;
  }
  void cull(Band& b, int n) { b.count = std::max(0, b.count - n); }
  float reward(int32_t band, bool pay, int& town) {
    for (size_t i = 0; i < w.bounties.size(); ++i) if (w.bounties[i].band == band) { const Bounty q = w.bounties[i]; if (pay) { town = q.town; const float c = std::min(q.coin, std::max(0.0f, r.at(q.town).treasury_)); r.at(q.town).treasury_ -= c; w.bounties.erase(w.bounties.begin() + static_cast<std::ptrdiff_t>(i)); return c; } return q.coin; }
    return 0;
  }
  void strike(Hunt& h) {
    Town& c = r.at(h.town); Band* b = find(h.band); h.back = true; h.homeT = r.now_ + minutes(toTown(h.x, h.y, h.town));
    if (!b || b->count < 1 || apart(b->x, b->y, h.x, h.y) > 9) return;  // cold tracks
    h.x = b->x; h.y = b->y; h.homeT = r.now_ + minutes(toTown(h.x, h.y, h.town)); const Nature& q = nature(b->kind);
    if (!h.paid) { if (!rng.chance(0.62f)) { seek(*b, 12); return; } const int n = std::min(b->count, b->kind == Beast::Hare ? 4 : 1); cull(*b, n); w.taken += n; h.meat = static_cast<float>(n) * q.size * 11; h.slain = code(*b, false); seek(*b, 14); return; }
    float us = 0; for (Id i : h.party) us += strength(c, i) * 1.55f;  // armed, and expecting it
    const float them = might(*b); const bool won = wins(us, them); const int hurt = won ? rng.below(2) : 1 + rng.below(2);
    for (int k = 0; k < hurt && !h.party.empty(); ++k) {
      const size_t v = ix(rng.below(static_cast<int>(h.party.size()))); const float hit = rng.range(0.25f, 0.65f); wound(c.P(h.party[v]), hit);
      if (h.party.size() > 1 && rng.chance(q.deadly * (won ? 0.5f : 1.0f))) { ++w.killed; ++b->kills; b->harm += 3; w.lost.push_back({h.town, h.party[v], code(*b, true), today()}); h.party.erase(h.party.begin() + static_cast<std::ptrdiff_t>(v)); }
    }
    if (won) { h.slain = code(*b, false); if (b->kind == Beast::Wolf && b->count > 3 && rng.chance(0.4f)) { cull(*b, b->count / 2 + 1); b->harm = 0; b->fed = 50; seek(*b, 26); } else cull(*b, b->count); }
    else { w.dread[ix(h.town)] = clampf(w.dread[ix(h.town)] + 6, 0, 100); seek(*b, 16); }
  }
  void returned(Hunt& h) {
    Town& c = r.at(h.town); for (Id i : h.party) bringHome(h.town, i);
    for (size_t i = 0; i < w.lost.size(); ++i) if (w.lost[i].town == h.town && w.lost[i].due <= today()) { const Lost l = w.lost[i]; w.lost.erase(w.lost.begin() + static_cast<std::ptrdiff_t>(i)); mourn(l); --i; }
    if (h.party.empty()) return;
    const Id gate = c.findPlace(PlaceKind::Gate, None); Id best = h.party[0]; for (Id i : h.party) if (strength(c, i) > strength(c, best)) best = i;
    float coin = 0;
    if (h.meat > 0) { const float keep = std::min(h.meat, 3.0f * static_cast<float>(h.party.size())); for (Id i : h.party) c.houseOf(c.P(i)).pantry[static_cast<int>(Good::Meat)] += keep / static_cast<float>(h.party.size()); coin = sellMeat(h.town, h.meat - keep); }
    if (h.slain >= 0 && h.paid) { int t = h.town; coin += reward(h.band, true, t); triumph(h.town, best, h.slain, gate, h.party); }
    for (Id i : h.party) c.houseOf(c.P(i)).coin += coin / static_cast<float>(h.party.size());
    if (!h.paid || h.slain >= 0) return;
    const int32_t e = event(h.town, Ev::Fled, best, None, gate, w.find(h.band) ? code(*find(h.band), false) : beastCode(Beast::Wolf, -1, false), 2); for (Id i : h.party) c.learn(c.P(i), e, None, None, 0, 1); c.witness(e, gate);
  }
  void triumph(int t, Id hero, int what, Id place, const std::vector<Id>& party) {
    Town& c = r.at(t); const Beast k = static_cast<Beast>(what % 16); const int32_t e = event(t, Ev::Slain, hero, None, place, what, monstrous(k) || what >= 16 ? 3 : 2); c.noteLife(hero, e); for (Id i : party) c.learn(c.P(i), e, hero, None, 0, 1); c.witness(e, place);
    w.dread[ix(t)] *= 0.35f;
  }

  std::vector<Id> volunteers(int t, int want, bool bold) {
    const Town& c = r.at(t); std::vector<std::pair<float, Id>> all;
    for (const Person& p : c.people_) { if (!r.canGo(t, p) || c.age(p) < 18 || c.age(p) > 56 || p.id == c.mayor_ || p.act.kind == Act::Sleep) continue; const float s = p.trait[Courage] * 1.5f + (p.hobby == Hobby::Foraging ? 0.8f : 0.0f) + (p.business < 0 ? 0.9f : 0.0f) + (bold && p.business >= 0 && c.B(p.business).kind == BizKind::Watch ? 1.2f : 0.0f) + rng.range(0, 0.8f); if (s > (bold ? 0.9f : 1.1f)) all.push_back({s, p.id}); }
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    std::vector<Id> out; for (size_t i = 0; i < all.size() && static_cast<int>(out.size()) < want; ++i) out.push_back(all[i].second); return out;
  }
  void morning() {
    for (int t = 0; t < r.size(); ++t) {
      const float size = r.sites_[ix(t)].kind == SiteKind::City ? 0.45f : r.sites_[ix(t)].kind == SiteKind::Town ? 0.3f : 0.16f;
      if (rng.chance(size * (1 - w.dread[ix(t)] * 0.006f))) {  // someone goes out for the pot
        const Band* pick = nullptr; float near = 15; for (const Band& b : w.bands) if (grazes(b.kind) && b.legend < 0 && b.count > 3 && b.kind != Beast::Aurochs && plenty[static_cast<int>(b.kind)] > 0.35f) { const float d = toTown(b.x, b.y, t) + (b.kind == Beast::Hare ? 5.0f : 0.0f); if (d < near) { near = d; pick = &b; } }
        if (pick) { const Band b = *pick; const int k = rng.between(1, 3); launch(t, b, volunteers(t, k, false), false); }
      }
    }
    for (Bounty& q : w.bounties) {
      const Band* b = find(q.band); if (!b || today() - q.day < 2 || !rng.chance(0.16f)) continue;
      bool busy = false; for (const Hunt& h : w.hunts) busy = busy || h.band == q.band; if (busy) continue;
      const float d = toTown(b->x, b->y, q.town); if (d > 34) continue;
      const std::vector<Id> party = volunteers(q.town, clampi(static_cast<int>(might(*b) * 1.1f) + 2, 3, 10), true); float us = 0; for (Id i : party) us += strength(r.at(q.town), i) * 1.55f;
      if (party.size() < 3 || us < might(*b) * 0.55f) continue;  // nobody will go
      const Band copy = *b; launch(q.town, copy, party, true);
    }
  }

  // ---------------------------------------------------------------- the turning year

  void daily() {
    const Date d = dateOf(r.now_); const Season s = d.season; const float grow = s == Season::Spring ? 5.0f : s == Season::Summer ? 4.0f : s == Season::Autumn ? 2.0f : 0.5f;
    for (int y = 0; y < side(); ++y) for (int x = 0; x < side(); ++x) {
      const Land l = r.map_.at(x * kBlock + 2, y * kBlock + 2); const float rich = l == Land::Meadow ? 1.3f : l == Land::Sea ? 0.0f : l == Land::Mountain ? 0.4f : 1.0f; float& g = w.grass[ix(y * side() + x)]; g = std::min(100 * std::min(1.0f, rich + 0.2f), g + grow * rich);
    }
    for (float& f : w.dread) f *= 0.975f;
    int total[kBeasts] = {}; for (const Band& b : w.bands) total[static_cast<int>(b.kind)] += b.count;
    for (Band& b : w.bands) {
      b.harm = std::max(0.0f, b.harm * 0.985f - 0.02f); const Nature& q = nature(b.kind); const float cap = static_cast<float>(q.bands * q.herd) * 1.1f;
      if (b.fed <= 4 && !monstrous(b.kind) && b.legend < 0) { b.count -= std::max(1, b.count / 14); b.fed = 8; }
      if (b.fed <= 4) b.fed = 12;
      if (d.dayOfYear == 20 + b.id % 25 && b.legend < 0 && q.births > 0 && (b.count > 1 || b.kind == Beast::Bear)) {
        const float room = clampf(1.15f - static_cast<float>(total[static_cast<int>(b.kind)]) / cap, 0, 1), born = static_cast<float>(b.count) * q.births * clampf(b.fed / 80, 0.2f, 1.1f) * room * (grazes(b.kind) ? 2.6f : 2.2f * clampf((plenty[1] + plenty[2] + plenty[3]) / 3, 0, 1)); const float part = born - std::floor(born); b.count += static_cast<int>(born) + (rng.chance(part) ? 1 : 0);
      }
    }
    // Herds that grow too large divide, and stragglers find company.
    const size_t n = w.bands.size();
    for (size_t i = 0; i < n; ++i) {
      const Band b = w.bands[i]; const Nature& q = nature(b.kind); if (b.legend >= 0 || b.count < 1) continue;
      if (b.count > q.herd * 5 / 4) { const int half = q.herd == 1 ? b.count - 1 : b.count / 2; w.bands[i].count -= half; Band& o = add(b.kind, b.x, b.y, half); o.fed = b.fed; seek(o, 30); if (o.goX >= 0) { o.denX = o.goX; o.denY = o.goY; } continue; }
      if (q.herd > 6 && b.count < 4) for (Band& o : w.bands) if (o.id != b.id && o.kind == b.kind && o.count > 0 && o.legend < 0 && o.count + b.count <= q.herd && apart(o.x, o.y, b.x, b.y) < 22) { o.count += b.count; w.bands[i].count = 0; break; }
    }
    if (d.weekday == 1) for (int k = 0; k < kBeasts; ++k) {  // others wander in from beyond the hills
      const Beast kind = static_cast<Beast>(k); const Nature& q = nature(kind); if (kind == Beast::Wight || kind == Beast::Wyrm) continue;
      const float wants = static_cast<float>(q.bands * q.herd); if (static_cast<float>(total[k]) < wants * 0.45f && rng.chance(monstrous(kind) ? 0.03f : 0.22f)) { float x = 0, y = 0; if (spot(kind, x, y, true)) { const int c = std::max(1, q.herd / 2); add(kind, x, y, c); } }
    }
    if (d.dayOfYear == 3 * kDaysPerSeason + 62) {  // Longnight, when old graves open
      int have = 0; for (const Band& b : w.bands) have += b.kind == Beast::Wight && b.count > 0;
      for (const Mark& m : r.history_->marks) { const float x = static_cast<float>(m.x) + 0.5f, y = static_cast<float>(m.y) + 0.5f; float far; nearTown(x, y, far); bool taken = false; for (const Band& b : w.bands) taken = taken || (b.kind == Beast::Wight && b.denX == m.x && b.denY == m.y); if (have < 3 && !taken && far > 6 && (m.kind == MarkKind::Battlefield || m.kind == MarkKind::Ruin)) { const int c = rng.between(2, 4); add(Beast::Wight, x, y, c); ++have; } }
    }
    councils();
    for (size_t i = 0; i < w.lost.size(); ++i) if (w.lost[i].due <= today()) { const Lost l = w.lost[i]; w.lost.erase(w.lost.begin() + static_cast<std::ptrdiff_t>(i)); mourn(l); --i; }
    w.reports.erase(std::remove_if(w.reports.begin(), w.reports.end(), [&](const Report& q) { return today() - q.day > 45; }), w.reports.end());
  }
  void councils() {
    for (Band& b : w.bands) {
      if (b.harm < (monstrous(b.kind) ? 1.6f : 2.6f) || b.foe < 0 || b.count < 1) continue;
      bool out = false; for (const Bounty& q : w.bounties) out = out || q.band == b.id; if (out) continue;
      Town& c = r.at(b.foe); const float price = std::min(30 + might(b) * 14, c.treasury_ * 0.3f); if (price < 30 || c.mayor_ < 0) continue;
      w.bounties.push_back({b.foe, b.id, std::floor(price / 5) * 5, today()}); const Id hall = c.byKind_[static_cast<size_t>(PlaceKind::Hall)].empty() ? c.findPlace(PlaceKind::Square, None) : c.findPlace(PlaceKind::Hall, None); const int32_t e = event(b.foe, Ev::Bounty, c.mayor_, None, hall, code(b, false), 2); c.witness(e, hall); c.witness(e, c.findPlace(PlaceKind::Square, None));
    }
    w.bounties.erase(std::remove_if(w.bounties.begin(), w.bounties.end(), [&](const Bounty& q) { if (q.band <= -2) return today() - q.day > 90; const Band* b = find(q.band); return !b || b->count < 1 || (b->harm < 0.3f && today() - q.day > 60); }), w.bounties.end());
  }

  void hourly() {
    for (Hunt& h : w.hunts) if (!h.back && r.now_ >= h.thereT) strike(h);
    for (size_t i = 0; i < w.hunts.size(); ++i) if (w.hunts[i].back && r.now_ >= w.hunts[i].homeT) { Hunt h = w.hunts[i]; w.hunts.erase(w.hunts.begin() + static_cast<std::ptrdiff_t>(i--)); returned(h); }
    for (Band& b : w.bands) { b.px = b.x; b.py = b.y; if (b.count < 1) continue; if (grazes(b.kind) && b.legend < 0) graze(b); else if (grazes(b.kind)) { b.fed = 50; if (b.goX < 0 && rng.chance(0.1f)) seek(b, 14); b.act = go(b, 2) ? Roam::Prowl : Roam::Rest; } else prowl(b); }
    roads(); fields();
    if (hour() == 4) daily();
    if (hour() == 7) morning();
    tidy();
  }
  void tidy() {  // the player's own quarry must not vanish from under them
    w.bands.erase(std::remove_if(w.bands.begin(), w.bands.end(), [&](const Band& b) { return b.count < 1; }), w.bands.end()); if (w.facing >= 0 && !find(w.facing)) w.facing = -1;
  }
};

void Region::fillWilds() {
  wilds_ = std::make_unique<Wilds>(); wilds_->dice = rng_.s ^ 0x57494c44ULL; for (auto& t : towns_) t->wilds_ = wilds_.get();
  Wildlife(*this).begin();
}
void Region::wilderness() { if (wilds_ && !wilds_->grass.empty()) Wildlife(*this).hourly(); }

Vec2 Region::where(const Band& b, double t) const { const double from = static_cast<double>(now_ / 60 * 60); const float k = clampf(static_cast<float>((t - from) / 60), 0, 1); return {b.px + (b.x - b.px) * k, b.py + (b.y - b.py) * k}; }
Vec2 Region::where(const Hunt& h, double t) const {
  const Site& s = sites_[ix(h.town)]; const float sx = static_cast<float>(s.x) + 0.5f, sy = static_cast<float>(s.y) + 0.5f;
  const double a = static_cast<double>(h.departT), b = static_cast<double>(h.thereT), c = static_cast<double>(h.homeT); float k = h.back ? static_cast<float>((c - t) / std::max(1.0, c - b)) : static_cast<float>((t - a) / std::max(1.0, b - a)); k = clampf(k, 0, 1);
  return {sx + (h.x - sx) * k, sy + (h.y - sy) * k};
}

// Whoever was on the road tells what they met there, wherever they first arrive.
void Region::toldOfBeasts(Journey& j, int t, const std::vector<Id>& here) {
  if (j.met < 0 || here.empty()) { j.met = j.hurt = -1; return; }
  Town& c = at(t); const Id gate = c.findPlace(PlaceKind::Gate, None); const bool fatal = j.met >= kFatal; Id b = None; if (j.hurt >= 0) b = mirror(j.from, j.hurt, t, 0);
  if (!fatal || t != j.from) { const int32_t e = j.hurt < 0 ? c.happen(Ev::Faced, here[0], None, gate, static_cast<float>(j.met), 1) : c.happen(Ev::Mauled, None, b, gate, static_cast<float>(j.met), fatal ? 3 : 2); for (Id i : here) c.learn(c.P(i), e, j.hurt < 0 ? here[0] : None, None, 0, 1); c.witness(e, gate); }
  if (fatal && t == j.from) for (Lost& l : wilds_->lost) if (l.town == t && l.who == j.hurt) l.due = 0;  // the survivors bring the news home
  if (fatal && t == j.from) { Wildlife g(*this); for (size_t i = 0; i < wilds_->lost.size(); ++i) if (wilds_->lost[i].due == 0) { const Lost l = wilds_->lost[i]; wilds_->lost.erase(wilds_->lost.begin() + static_cast<std::ptrdiff_t>(i)); g.mourn(l); --i; } }
  j.met = j.hurt = -1;
}

// What the rest of the region needs from it.
void Region::sweepWilds() { Wildlife(*this).tidy(); }
std::vector<Id> Region::companions(int t, int want, bool bold) { return Wildlife(*this).volunteers(t, want, bold); }
void Region::depart(int t, Id who, Why why) { Wildlife(*this).setOut(t, who, why); }
void Region::homecome(int t, Id who) { Wildlife(*this).bringHome(t, who); }
float Region::mettle(int t, Id who) const { return Wildlife(const_cast<Region&>(*this)).strength(town(t), who); }
void Region::riseNear(int t) { Wildlife g(*this); const Site& s = sites_[ix(t)]; for (int i = 0; i < 40; ++i) { const float x = static_cast<float>(s.x) + g.rng.range(-6, 7), y = static_cast<float>(s.y) + g.rng.range(-6, 7); if (g.toTown(x, y, t) < g.edge(t) + 1) continue; const Land l = map_.at(static_cast<int>(x), static_cast<int>(y)); if (l == Land::Sea || l == Land::River) continue; const int n = g.rng.between(1, 3); g.add(Beast::Wight, x, y, n); return; } }
void Region::harm(int t, Id who, float by) { Wildlife(*this).wound(at(t).P(who), by); }
float Region::mightOf(int32_t band) const { const Band* b = wilds_->find(band); return b ? Wildlife(const_cast<Region&>(*this)).might(*b) : 0; }
int32_t Region::cullBand(int32_t band) { Wildlife g(*this); Band* b = g.find(band); if (!b) return beastCode(Beast::Wight, -1, false); const int32_t c = g.code(*b, false); int by = 0; const float coin = g.reward(band, false, by); if (coin > 0) for (Bounty& q : wilds_->bounties) if (q.band == band) q.band = -2 - c; g.cull(*b, b->count); return c; }
float Region::celebrate(int32_t slain, const std::vector<Id>& party) { Wildlife g(*this); Town& c = at(player_); int by = player_; const float coin = g.reward(-2 - slain, true, by); c.houseOf(c.P(c.player_)).coin += coin; g.triumph(player_, c.player_, slain, c.findPlace(PlaceKind::Gate, None), party); return coin; }

// ---------------------------------------------------------------- the player

float Region::odds(int32_t band, Way how, int helpers) const {
  const Band* b = wilds_->find(band); if (!b || player_ < 0) return 0;
  const float craft = wilds_->craft; const Person& me = town(player_).P(town(player_).player_);
  if (!dangerous(b->kind)) return clampf((how == Way::Stalk ? 0.38f : how == Way::Trap ? 0.45f : 0.12f) + craft * 0.0055f + armed() * (how == Way::Trap ? 0.0f : 0.09f) + static_cast<float>(helpers) * 0.06f + (how == Way::Trap ? 0.0f : 0.14f * noses(Kin::Dog) + (b->kind == Beast::Hare ? 0.25f * noses(Kin::Falcon) : 0.0f)), 0.05f, 0.95f);
  const float us = (1.3f + craft * 0.055f + armed()) * (1 - me.injury) * (how == Way::Stalk ? 1.5f : how == Way::Trap ? 1.35f : 1.0f) + static_cast<float>(helpers) * 1.6f + beside(false), q = us / (nature(b->kind).power * static_cast<float>(b->count) * (b->legend >= 0 ? 1.35f : 1.0f)); return clampf(q * q / (q * q + 1), 0.01f, 0.97f);
}
int Region::huntMinutes(int32_t band, Way how) const { const Band* b = wilds_->find(band); if (!b || player_ < 0) return 0; const Site& s = sites_[ix(player_)]; const float d = Wildlife::apart(b->x, b->y, static_cast<float>(s.x) + 0.5f, static_cast<float>(s.y) + 0.5f); return 2 * trek(static_cast<int>(d * kCellKm * 19) + 10) + (how == Way::Trap ? 420 : how == Way::Stalk ? 150 : 45); }

DeedResult Region::hunt(int32_t band, Way how, int helpers) {
  sync(); if (player_ < 0 || !wilds_) return {false, ""};
  Wilds& w = *wilds_; const Band* seen = w.find(band); if (!seen) return {false, "They have moved on."};
  if (w.facing >= 0) return {false, "Something is standing in your way."};
  if (depths_->inside >= 0) return {false, "Not from in here."};
  if (outside_) return {false, "Set out from a town."};
  const Band was = *seen; const int t = player_; Town& c = at(t); const Id me = c.player_; helpers = clampi(helpers, 0, 6);
  if (c.P(me).injury > 0.6f) return {false, "You are too badly hurt to go anywhere."};
  const int mins = huntMinutes(band, how); if (mins > 1200) return {false, "That is more than a day away. Get closer first."};
  std::vector<Id> party; const float fee = monstrous(was.kind) ? 40.0f : 15.0f;
  if (helpers > 0) {
    if (c.houseOf(c.P(me)).coin < fee * static_cast<float>(helpers)) return {false, "You can't pay that many. They want " + coinText(fee) + " each."};
    { Wildlife g(*this); party = g.volunteers(t, helpers, true); } if (static_cast<int>(party.size()) < helpers) return {false, party.empty() ? "Nobody here will go with you at this hour." : "Only " + std::to_string(party.size()) + " would come with you."};
    for (Id i : party) { c.houseOf(c.P(me)).coin -= fee; c.houseOf(c.P(i)).coin += fee; }
  }
  { Person& p = c.P(me); std::vector<Id>& o = c.L(p.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), me), o.end()); p.inTown = false; p.away = true; p.act.place = c.findPlace(PlaceKind::Gate, None); }
  { Wildlife g(*this); for (Id i : party) g.setOut(t, i); }
  advance(mins * 3 / 5);
  std::string text; float meat = 0; int slain = -1; std::vector<Id> dead;
  { Wildlife g(*this); Band* b = g.find(band); Person& p = c.P(me); const std::string what = b ? beastGroup(b->kind, b->count) : "";
    const float chance = b ? odds(band, how, helpers) : 0; const float up = (1 - w.craft / 110);
    if (!b) text = "You find the place, but whatever was there has gone.";
    else if (g.rng.chance(chance)) {
      const Nature& q = nature(b->kind); int n = grazes(b->kind) && b->legend < 0 ? std::min(b->count, b->kind == Beast::Hare ? 3 + helpers : 1 + helpers / 2) : b->count;
      if (b->kind == Beast::Wolf && b->legend < 0 && b->count > 4) n = b->count * 2 / 3;
      slain = g.code(*b, false); meat = b->kind == Beast::Wight || !grazes(b->kind) ? 0 : static_cast<float>(n) * q.size * 11; g.cull(*b, n); w.taken += n; w.craft = std::min(100.0f, w.craft + (dangerous(b->kind) ? 5 : 3) * up);
      const std::string got = b->legend >= 0 ? w.legends[ix(b->legend)] : n == 1 ? article(nature(b->kind).one) : std::to_string(n) + " " + nature(b->kind).many;
      text = (how == Way::Trap ? "Your snares hold. You take " : how == Way::Stalk ? "You come up against the wind, and wait. You take " : "It is quick and ugly. You kill ") + got + ".";
      if (b->count > 0) { b->harm *= 0.3f; g.seek(*b, 22); }
    } else {
      w.craft = std::min(100.0f, w.craft + 1.2f * up);
      if (!dangerous(b->kind) || (how != Way::Fight && g.rng.chance(0.55f))) { text = how == Way::Trap ? "You wait half the day. Nothing comes near the snares." : "A twig, a gust of wind, and " + std::string(b->count > 1 ? "they are" : "it is") + " gone."; g.seek(*b, 14); }
      else {
        const float hit = g.rng.range(0.25f, 0.6f); text = capital(b->legend >= 0 ? w.legends[ix(b->legend)] : what) + (b->count > 1 ? " turn on you." : " turns on you.");
        if (!party.empty() && g.rng.chance(0.6f)) { const Id v = party[ix(g.rng.below(static_cast<int>(party.size())))]; if (g.rng.chance(nature(b->kind).deadly)) { dead.push_back(v); w.lost.push_back({static_cast<int16_t>(t), v, g.code(*b, true), 0}); ++w.killed; ++b->kills; text += " " + c.fullName(v) + " does not get up again."; } else { g.wound(c.P(v), hit); text += " " + c.P(v).given + " is hurt, and you drag each other out of there."; } }
        else { const float took = shielded(turned(hit), text); g.wound(p, took); text += took > 0.45f ? " You get away, but badly hurt." : " You get away bleeding."; }
        slain = -2;
      }
    }
    g.tidy();
  }
  advance(mins - mins * 3 / 5);
  { Wildlife g(*this); for (Id i : party) if (std::find(dead.begin(), dead.end(), i) == dead.end()) g.bringHome(t, i);
    for (size_t i = 0; i < w.lost.size(); ++i) if (w.lost[i].town == t && w.lost[i].due == 0) { const Lost l = w.lost[i]; w.lost.erase(w.lost.begin() + static_cast<std::ptrdiff_t>(i)); g.mourn(l); --i; }
    Person& p = c.P(me); const Id gate = c.findPlace(PlaceKind::Gate, None); p.inTown = true; p.away = false; p.act = {}; p.act.place = gate; c.L(gate).occupants.push_back(me); p.from = None; p.departT = p.arriveT = c.now_; p.endT = INT64_MAX;
    Household& h = c.houseOf(p);
    if (meat > 0) { const float keep = std::min(meat, 4.0f); h.pantry[static_cast<int>(Good::Meat)] += keep; const float coin = g.sellMeat(t, meat - keep); h.coin += coin; if (coin >= 1) text += " The meat you don't keep brings " + coinText(coin) + "."; }
    if (slain >= 0 && dangerous(was.kind)) { int by = t; const float coin = g.reward(band, true, by); h.coin += coin; if (coin >= 1) text += " " + sites_[ix(by)].name + " pays you the " + coinText(coin) + " it promised."; g.triumph(t, me, slain, gate, party); }
    if (slain == -2 && dead.empty()) { const int32_t e = g.event(t, Ev::Fled, me, None, gate, beastCode(was.kind, was.legend, false), 1); c.witness(e, gate); } }
  watchPlayer(); return {true, text};
}

static bool hostile(const Band& b, bool dark) { return dangerous(b.kind) && (b.kind != Beast::Wight || dark) && (b.act != Roam::Den || b.kind == Beast::Wight) && (b.kind != Beast::Wolf || b.fed <= 70); }

// Called as the player sets out for somewhere: the first thing dangerous enough to stop them. Hunters come to the road from a
// couple of kilometres off, so about one journey in eleven is stopped.
bool Region::waylaid(int to) {
  Wilds& w = *wilds_; Journey j; j.from = static_cast<int16_t>(player_); j.to = static_cast<int16_t>(to); if (!setPath(j, player_, to)) return false;
  const int hours = static_cast<int>((j.arriveT - j.departT) / 60) + 1; Wildlife g(*this);
  for (int k = 0; k <= hours * 2; ++k) {
    const Vec2 p = where(j, static_cast<double>(j.departT) + k * 30.0); const int hour = static_cast<int>((now_ + k * 30) % kDay) / 60; const bool dark = hour >= 21 || hour < 5;
    for (const Band& b : w.bands) { if (!hostile(b, dark)) continue; if (Wildlife::apart(p.x, p.y, b.x, b.y) > (b.kind == Beast::Boar || swims(b.kind) ? 2.0f : 6.0f)) continue; if (g.rng.chance(b.kind == Beast::Boar || swims(b.kind) ? 0.05f : 0.16f)) { w.facing = b.id; w.bound = static_cast<int16_t>(to); return true; } }
  }
  return false;
}
// The same chance for somebody the game is walking across the map, minute by minute, wherever they have got to.
void Region::noticed(Minute until) {
  Wilds& w = *wilds_; Wildlife g(*this);
  for (Minute t = now_ + 1; t <= until; ++t) {
    if (w.facing >= 0) { const Band* b = w.find(w.facing); if (b) { const Vec2 q = where(*b, static_cast<double>(t)); if (Wildlife::apart(cell_.x, cell_.y, q.x, q.y) <= 9) continue; } w.facing = -1; }  // gone, or left behind
    if (t < wary_) continue;
    if (byHand_) { footpads(t); if (foes_.why != Quarrel::None) return; }
    const int hour = static_cast<int>(t % kDay) / 60; const bool dark = hour >= 21 || hour < 5;
    for (const Band& b : w.bands) { if (!hostile(b, dark)) continue; const Vec2 q = where(b, static_cast<double>(t)); if (Wildlife::apart(cell_.x, cell_.y, q.x, q.y) > (b.kind == Beast::Boar || swims(b.kind) ? 2.0f : 6.0f)) continue; if (g.rng.chance((b.kind == Beast::Boar || swims(b.kind) ? 0.05f : 0.16f) / 30)) { w.facing = b.id; w.bound = -1; break; } }
  }
}
std::string Region::facingText() const {
  const Band* b = wilds_->facing >= 0 ? wilds_->find(wilds_->facing) : nullptr; if (!b) return "";
  const std::string what = b->legend >= 0 ? capital(wilds_->legends[ix(b->legend)]) : capital(beastGroup(b->kind, b->count));
  static const char* const how[kBeasts] = {"", "", " breaks out of the undergrowth ahead of you, head down.", "", "", " step out onto the road. They are thin, and in no hurry.", " stands up on its hind legs in the middle of the road, and looks at you.", " is sitting on the bridge stones, breaking something open. It has not finished eating, but it has seen you.", " drop out of the sun and land on the road between you and where you are going.", " are standing along both sides of the road, quite still. It has gone very cold.", " lies across the road like a fallen wall. One eye opens.", " raises its head out of the water beside the road, higher than a house, and looks down at you."};
  static const char* const open[kBeasts] = {"", "", " breaks out of the undergrowth, head down.", "", "", " come out of the long grass, spread wide. They are thin, and in no hurry.", " stands up on its hind legs, and looks at you.", " is sitting on a rock, breaking something open. It has not finished eating, but it has seen you.", " drop out of the sun and land in front of you.", " are standing all around you, quite still. It has gone very cold.", " lies along the ground like a fallen wall. One eye opens.", " raises its head out of the water, higher than a house, and looks down at you."};
  return what + (outside_ ? open : how)[static_cast<int>(b->kind)];
}
static int larder(const Household& h) { for (Good f : {Good::Meat, Good::Fish, Good::Livestock}) if (h.pantry[static_cast<int>(f)] >= 2) return static_cast<int>(f); return -1; }
static float faceOdds(const Region& r, const Band& b, Stance s) {
  const Beast k = b.kind; return s == Stance::Fight ? r.odds(b.id, Way::Fight, 0) : s == Stance::Run ? std::min(0.96f, (flies(k) || k == Beast::Wolf ? 0.3f : swims(k) ? 0.8f : 0.62f) + 0.2f * (r.ridePace() - 1)) : s == Stance::Hide ? 0.45f + r.wilds().craft * 0.004f : k == Beast::Wight ? 0.05f : k == Beast::Wyrm ? 0.4f : 0.86f;
}
static std::string faceText(Stance s, bool through, bool many) {
  const std::string it = many ? "they" : "it";
  if (through) return s == Stance::Fight ? "You fight, and somehow you are the one still standing." : s == Stance::Run ? "You run until your lungs burn. Nothing follows you far." : s == Stance::Hide ? "You lie flat in a ditch and count your breaths until " + it + (many ? " have" : " has") + " gone." : capital(it) + (many ? " take" : " takes") + " the food, and you walk past without looking back.";
  return s == Stance::Fight ? "You fight, and you lose." : s == Stance::Run ? "You run, and " + it + (many ? " are" : " is") + " faster." : s == Stance::Hide ? capital(it) + (many ? " find" : " finds") + " you." : capital(it) + (many ? " want" : " wants") + " more than that.";
}
DeedResult Region::faceOutside(Stance s) {
  Wilds& w = *wilds_; if (w.facing < 0 || !w.find(w.facing)) { w.facing = -1; return {false, "There is nothing there."}; }
  Town& c = at(player_); const Id me = c.player_; Household& h = c.houseOf(c.P(me)); std::string text; bool through = false;
  { Wildlife g(*this); Band* b = g.find(w.facing); const Beast k = b->kind; const bool many = b->count > 1; const int food = larder(h); if (s == Stance::Feed && food < 0) return {false, "You have no meat or fish to throw."};
    const float p = faceOdds(*this, *b, s); if (s == Stance::Feed) h.pantry[food] -= 2;
    through = g.rng.chance(p); text = faceText(s, through, many);
    if (through) { w.craft = std::min(100.0f, w.craft + (s == Stance::Fight ? 6.0f : 1.0f)); if (s != Stance::Fight) g.seek(*b, 16); }
    else { const float hit = g.rng.range(0.25f, 0.6f); g.wound(c.P(me), shielded(turned(hit), text)); mauled_ = g.code(*b, false); b->harm += 2; text += " You get away in the end, bleeding."; if (!monstrous(k) || flies(k)) g.seek(*b, 16); } }
  if (through && s == Stance::Fight) { const int32_t what = cullBand(w.facing); if (trophies_.size() < 50) trophies_.push_back(what); Wildlife(*this).tidy(); }
  w.facing = -1; w.bound = -1; wary_ = now_ + 90; return {through, text};
}
bool Region::rouse(int32_t band) {
  sync(); const Band* b = wilds_->find(band); if (!b || b->count < 1 || player_ < 0 || !outside_ || depths_->inside >= 0) return false;
  if (dangerous(b->kind)) { wilds_->facing = band; wilds_->bound = -1; }
  return true;
}
int Region::inHand() const { const Thing* t = craft_ && craft_->wield >= 0 ? craft_->find(craft_->wield) : nullptr; return t ? static_cast<int>(t->form) : -1; }
float Region::force() const { return 1 + armed() * 0.9f + wilds_->craft * 0.004f; }
float Region::mauled(float hit, std::string& text) { if (player_ < 0) return 0; Town& c = at(player_); harm(player_, c.player_, shielded(turned(hit), text)); return c.P(c.player_).injury; }
DeedResult Region::throwFood() {
  const Band* b = wilds_->facing >= 0 ? wilds_->find(wilds_->facing) : nullptr; if (!b || !outside_ || player_ < 0) return {false, "There is nothing there."};
  Town& c = at(player_); Household& h = c.houseOf(c.P(c.player_)); const int food = larder(h); if (food < 0) return {false, "You have no meat or fish to throw."};
  h.pantry[food] -= 2; Wildlife g(*this); const bool through = g.rng.chance(faceOdds(*this, *b, Stance::Feed)), many = b->count > 1;
  return {through, through ? std::string(many ? "They stop, and look at it, and look at you. They would rather have that." : "It stops, and looks at it, and looks at you. It would rather have that.") : faceText(Stance::Feed, false, many)};
}
DeedResult Region::faced(int32_t band, int felled, bool down) {
  sync(); Wilds& w = *wilds_; const Band* seen = w.find(band); if (w.facing == band) { w.facing = -1; w.bound = -1; } wary_ = now_ + 90; if (!seen || player_ < 0) return {false, ""};
  std::string text; const Beast k = seen->kind; felled = clampi(felled, 0, seen->count); Town& c = at(player_); const Id me = c.player_; const float up = 1 - w.craft / 110;
  { Wildlife g(*this); Band* b = g.find(band); const bool whole = felled >= b->count; const int32_t what = g.code(*b, false);
    if (felled > 0) {
      // Most of a pack is as good as all of it, to whoever promised the money.
      const bool done = dangerous(k) && (whole || felled * 2 >= b->count); int by = 0;
      if (done && g.reward(band, false, by) > 0) for (Bounty& q : w.bounties) if (q.band == band) q.band = -2 - what;
      if (done && trophies_.size() < 50) trophies_.push_back(what);
      g.cull(*b, felled); w.taken += felled; w.craft = std::min(100.0f, w.craft + (done ? 6.0f : 3.0f) * up); b->harm *= 0.3f;
      if (grazes(k)) { const float meat = std::min(static_cast<float>(felled) * nature(k).size * 11, 6.0f); c.houseOf(c.P(me)).pantry[static_cast<int>(Good::Meat)] += meat; text = meat >= 5 ? "You take as much of the meat as you can carry, and leave the rest to the crows." : "You take the meat. There will be something in the pot."; }
      else if (down) text = "";
      else text = b->legend >= 0 && whole ? capital(w.legends[ix(b->legend)]) + " is dead. They are going to want to hear about this." : whole ? (felled > 1 ? "That was the last of them." : "It is dead.") : "The rest of them have had enough.";
    } else if (!down && dangerous(k)) { w.craft = std::min(100.0f, w.craft + up); }
    if (down) { mauled_ = what; b->harm += 2; }
    if (b->count > 0) g.seek(*b, 16);
    g.tidy(); }
  if (down) { wary_ = now_ + 300; advance(150); if (w.facing >= 0) { w.facing = -1; w.bound = -1; } wary_ = now_ + 120; text = "You lie where you fell. When you open your eyes, hours have gone by, and whatever it was has gone too. Everything hurts."; }
  return {!down, text};
}
std::string Region::homeFromTheWild() {
  std::string text; Town& c = at(player_); const Id gate = c.findPlace(PlaceKind::Gate, None);
  if (mauled_ >= 0) { const int32_t code = mauled_; mauled_ = -1; Wildlife g(*this); const int32_t e = g.event(player_, Ev::Mauled, None, c.player_, gate, code, 2); c.witness(e, gate); }
  float coin = 0; const std::vector<int32_t> won = std::move(trophies_); trophies_.clear(); for (int32_t code : won) coin += celebrate(code, {});
  if (coin >= 1) text = "There was a price on what you killed, and " + coinText(coin) + " are yours.";
  if (const std::string bye = disband(); !bye.empty()) text += (text.empty() ? "" : " ") + bye;
  return text;
}
DeedResult Region::face(Stance s) {
  if (outside_) return faceOutside(s);
  Wilds& w = *wilds_; const Band* seen = w.facing >= 0 ? w.find(w.facing) : nullptr; const int to = w.bound; if (!seen || player_ < 0 || to < 0 || to == player_) { w.facing = -1; return {false, "The road is clear."}; }
  Town& c = at(player_); const Id me = c.player_; Household& h = c.houseOf(c.P(me)); std::string text; bool through = false; const Id gate = c.findPlace(PlaceKind::Gate, None);
  { Wildlife g(*this); Band* b = g.find(w.facing); const bool many = b->count > 1; const int food = larder(h);
    if (s == Stance::Feed && food < 0) return {false, "You have no meat or fish to throw."};
    const float p = faceOdds(*this, *b, s);
    if (s == Stance::Feed) h.pantry[food] -= 2;
    through = g.rng.chance(p); text = faceText(s, through, many);
    if (through && s == Stance::Fight) { const int what = g.code(*b, false); g.cull(*b, b->count); int by = player_; const float coin = g.reward(b->id, true, by); h.coin += coin; w.craft = std::min(100.0f, w.craft + 6); g.triumph(player_, me, what, gate, {}); text += (coin >= 1 ? " There was a price on " + std::string(many ? "their heads" : "its head") + ", and " + coinText(coin) + " are yours." : std::string("")); }
    else if (through) { w.craft = std::min(100.0f, w.craft + 1); g.seek(*b, 16); }
    else { const float hit = g.rng.range(0.25f, 0.6f); g.wound(c.P(me), shielded(turned(hit), text)); const float drop = std::floor(h.coin * 0.2f); h.coin -= drop; text += std::string(" You crawl back to ") + c.name_ + " bleeding" + (drop >= 1 ? ", and " + coinText(drop) + " lighter" : "") + "."; const int32_t e = g.event(player_, Ev::Mauled, None, me, gate, g.code(*b, false), 2); c.witness(e, gate); g.blame(*b, player_, 2); }
    g.tidy(); }
  w.facing = -1; w.bound = -1;
  if (!through) { advance(90); return {false, text}; }
  const DeedResult go = walkTo(to); return {go.ok, text + " " + go.text};
}

std::string Region::beastPlace(int32_t band, int from) const { const Band* b = wilds_->find(band); if (!b) return ""; const Site& s = sites_[ix(from)]; const float dx = b->x - static_cast<float>(s.x) - 0.5f, dy = b->y - static_cast<float>(s.y) - 0.5f; const int km = static_cast<int>(std::sqrt(dx * dx + dy * dy) * kCellKm + 0.5f); return km < 1 ? "just outside " + s.name : std::to_string(km) + " km " + bearing(dx, dy) + " of " + s.name; }

bool Region::wildsSound() const {
  const Wilds& w = *wilds_; const int t = size(), side = map_.n / kBlock, l = static_cast<int>(w.legends.size()); auto num = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; const float n = static_cast<float>(map_.n);
  auto codeOk = [&](int c) { const int b = c & (kFatal - 1); return c >= 0 && c < 2 * kFatal && b % 16 < kBeasts && b / 16 <= l; }; auto who = [&](int q, Id i) { return q >= 0 && q < t && i >= 0 && i < static_cast<Id>(town(q).people_.size()); };
  if (outside_ && (player_ < 0 || town(player_).player_ < 0 || !town(player_).P(town(player_).player_).away || !num(cell_.x, 0, n) || !num(cell_.y, 0, n))) return false;
  if (trophies_.size() > 50 || (mauled_ != -1 && !codeOk(mauled_))) return false;
  for (int32_t q : trophies_) if (!codeOk(q)) return false;
  if (w.grass.size() != ix(side * side) || w.dread.size() != ix(t) || !num(w.craft, 0, 100) || w.bound < -1 || w.bound >= t || l > 2000 || w.bands.size() > 5000) return false;
  for (float g : w.grass) if (!num(g, 0, 101)) return false;
  for (float g : w.dread) if (!num(g, 0, 101)) return false;
  for (const Band& b : w.bands) if (b.kind >= Beast::Count || b.act > Roam::Prowl || !num(b.x, 0, n) || !num(b.y, 0, n) || !num(b.px, 0, n) || !num(b.py, 0, n) || b.goX < -1 || b.goX >= map_.n || b.goY < -1 || b.goY >= map_.n || b.denX < 0 || b.denX >= map_.n || b.denY < 0 || b.denY >= map_.n || b.count < 1 || b.count > 500 || !num(b.fed, 0, 101) || !num(b.harm, 0, 1e6f) || b.foe < -1 || b.foe >= t || b.legend < -1 || b.legend >= l) return false;
  for (const Hunt& h : w.hunts) { if (h.town < 0 || h.town >= t || !num(h.x, 0, n) || !num(h.y, 0, n) || !num(h.meat, 0, 1e5f) || (h.slain != -1 && !codeOk(h.slain))) return false; for (Id i : h.party) if (!who(h.town, i) || town(h.town).P(i).household < 0) return false; }
  for (const Bounty& q : w.bounties) if (q.town < 0 || q.town >= t || !num(q.coin, 0, 1e6f)) return false;
  for (const Report& q : w.reports) if (q.town < 0 || q.town >= t || !codeOk(q.code)) return false;
  for (const Lost& q : w.lost) if (!who(q.town, q.who) || !codeOk(q.code) || town(q.town).P(q.who).household < 0) return false;
  for (const Journey& j : journeys_) if ((j.met != -1 && !codeOk(j.met)) || (j.hurt != -1 && !who(j.from, j.hurt))) return false;
  return true;
}

// ---------------------------------------------------------------- what people say about it

std::string Town::beastText(int code, bool sure) const {
  const int c = code & (kFatal - 1), l = c / 16 - 1; const Beast k = static_cast<Beast>(clampi(c % 16, 0, kBeasts - 1));
  if (wilds_ && l >= 0 && l < static_cast<int>(wilds_->legends.size())) return wilds_->legends[static_cast<size_t>(l)];
  const bool one = k == Beast::Bear || k == Beast::Troll || k == Beast::Wyrm || k == Beast::Boar || k == Beast::Gryphon || k == Beast::Serpent; return one ? article(beastName(k, false)) : sure ? std::string("the ") + beastName(k, true) : beastName(k, true);
}

std::string Town::wildTalk(const Person& p) const {
  const int a = age(p); const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 97u + static_cast<uint64_t>(today() / 9)); std::string t;
  if (!wilds_ || wilds_->grass.empty()) return "Foxes, mostly.";
  if (a < 12) return s % 3 == 0 ? "There's a troll in the hills and it eats bad children. And some good ones." : s % 3 == 1 ? "I saw a wolf once. It might have been Hob's dog." : "If you hear howling you have to pull the blanket up. That's the rule.";
  for (const Memory& m : p.memories) if (const Event* e = findEvent(m.event)) if ((e->kind == Ev::Mauled || e->kind == Ev::Preyed) && m.strength > 0.25f) { t = describe(*e, m.blamed, p.id) + ". "; break; }
  const bool out = p.hobby == Hobby::Foraging || (p.business >= 0 && (B(p.business).kind == BizKind::Woodcutter || B(p.business).kind == BizKind::Pasture || B(p.business).kind == BizKind::Farm || B(p.business).kind == BizKind::Watch));
  std::vector<const Report*> known; for (const Report& q : wilds_->reports) if (q.town == index_) known.push_back(&q);
  std::sort(known.begin(), known.end(), [](const Report* x, const Report* y) { return x->day != y->day ? x->day > y->day : x->band < y->band; }); if (known.size() > 3) known.resize(3);
  if (known.empty()) return t + (s % 3 == 0 ? "It's been quiet. Deer, mostly, and they don't bite." : s % 3 == 1 ? "Nothing's come down off the hills lately. Touch wood." : "I don't go far past the gate, so I'm the wrong one to ask.");
  if (!out && s % 3 == 0) return t + (p.trait[Worry] > 0.1f ? "I don't go past the gate any more. Ask someone who does." : "Ask the shepherds. They're the ones who count what's missing.");
  const Report& q = *known[static_cast<size_t>(s / 3 % known.size())]; const std::string what = beastText(q.code, false); const int days = today() - q.day; const Vec2 here = homeCell_; const float dx = static_cast<float>(q.x) - here.x, dy = static_cast<float>(q.y) - here.y; const int km = static_cast<int>(std::sqrt(dx * dx + dy * dy) * kCellKm + 0.5f);
  t += capital(what) + ((q.code % 16 == static_cast<int>(Beast::Wolf) || q.code % 16 == static_cast<int>(Beast::Wight)) && q.code / 16 == 0 ? " were" : " was") + " seen " + (km < 1 ? "right outside the last houses" : "to the " + bearing(dx, dy) + ", " + (km == 1 ? "a kilometre or so" : std::to_string(km) + " km") + " out") + (days < 1 ? ", only today." : days < 2 ? " yesterday." : ", " + std::to_string(days) + " days ago.");
  for (const Bounty& b : wilds_->bounties) if (b.band == q.band) { t += " There's " + coinText(b.coin) + " for whoever deals with it."; return t; }
  return t + (out ? (p.trait[Courage] > 0.2f ? " I still go out. You keep your back to a tree, and you don't run." : " I go in company now.") : p.trait[Worry] > 0.2f ? " I've not slept well since." : "");
}

}  // namespace hz
