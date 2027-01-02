// What lies under the marks on the map, and what happens to whoever goes down there.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
struct HallInfo { const char* name; float w, h; bool sky; };
const HallInfo kHall[static_cast<int>(HallKind::Count)] = {
  {"The way in", 7, 6, true}, {"The old street", 9, 5, true}, {"A house", 6, 6, true}, {"The forge", 7, 6, true}, {"A barn", 8, 7, true}, {"The temple", 8, 9, true}, {"A cellar", 6, 5, false}, {"The crypt", 8, 6, false}, {"A passage", 8, 3, false},
  {"The shaft", 5, 5, false}, {"A gallery", 9, 4, false}, {"The gatehouse", 7, 5, true}, {"The yard", 9, 9, true}, {"The great hall", 9, 8, false}, {"The barracks", 8, 6, false}, {"The armoury", 6, 5, false}, {"The chapel", 6, 7, false}, {"The cells", 8, 5, false}, {"The stores", 7, 6, false},
  {"The mound", 5, 6, true}, {"The ring", 9, 9, false}, {"Graves", 8, 6, false}, {"The deep tomb", 8, 8, false}, {"The mouth", 7, 6, true}, {"A tunnel", 8, 4, false}, {"A cavern", 9, 8, false}, {"The pool", 9, 8, false}, {"The bone floor", 8, 7, false}, {"The den", 9, 8, false}, {"The hoard", 6, 6, false},
  {"The porch", 6, 5, true}, {"The nave", 9, 9, false}, {"The cloister", 9, 6, true}, {"The ossuary", 7, 6, false}, {"The shrine", 6, 6, false}, {"A hidden room", 5, 5, false}};
const HallInfo& info(HallKind k) { return kHall[static_cast<int>(k)]; }
std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
std::string many(int n, const char* one, const char* more) { static const char* const w[] = {"no", "one", "two", "three", "four", "five", "six", "seven", "eight"}; return (n >= 0 && n <= 8 ? std::string(w[n]) : std::to_string(n)) + " " + (n == 1 ? one : more); }
std::string bearing(float dx, float dy) { const float ax = std::fabs(dx), ay = std::fabs(dy); const std::string ns = dy < 0 ? "north" : "south", ew = dx < 0 ? "west" : "east"; return ay > ax * 2.4f ? ns : ax > ay * 2.4f ? ew : ns + "-" + ew; }
constexpr float kSlot = 10;
constexpr int kWide = 5, kTall = 7;

// How a place ended decides what is lying about in it.
enum class End { Fire, Sickness, Hunger, Water, Collapse, Leaving, Battle, Siege, Beast, Saint };

float power(const Haunt& h) { const float n = static_cast<float>(h.count); switch (h.kind) { case HauntKind::Rats: return 0.12f * n; case HauntKind::Bats: return 0.05f * n; case HauntKind::Spiders: return 1.2f * n; case HauntKind::Dead: return 1.5f * n; default: return 6; } }
}  // namespace

static const char* nothingHere(int n) { static const char* const t[] = {"Dust, and more dust. You may have missed something.", "Nothing but a draught, coming from everywhere at once.", "You turn over what can be turned over. Nothing.", "Somebody has looked here before you, long ago, and was more thorough.", "A button. A nail. Another nail."}; return t[n % 5]; }
const char* hallName(HallKind k) { return info(k).name; }

struct Delving {
  Region& r; Depths& w; Rng rng; const History& h;
  explicit Delving(Region& region) : r(region), w(*region.depths_), h(*region.history_) { rng.s = w.dice; }
  ~Delving() { w.dice = rng.s; }
  Delving(const Delving&) = delete;
  Delving& operator=(const Delving&) = delete;
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }

  End endOf(const Mark& m) const {
    if (m.kind == MarkKind::Battlefield) return End::Battle;
    if (m.kind == MarkKind::Fort) return End::Siege;
    if (m.kind == MarkKind::Lair) return End::Beast;
    if (m.kind == MarkKind::Shrine) return End::Saint;
    if (m.event < 0) return End::Leaving;
    const Past& e = h.events[ix(m.event)]; if (e.kind == PastKind::Razed) return End::Fire;
    if (e.cause < 0) return End::Leaving;
    switch (h.events[ix(e.cause)].kind) { case PastKind::Plague: return End::Sickness; case PastKind::Famine: return End::Hunger; case PastKind::Flood: return End::Water; case PastKind::MineFall: return End::Collapse; default: return End::Leaving; }
  }
  int placeOf(const Mark& m) const { return m.event >= 0 ? h.events[ix(m.event)].place : -1; }
  int yearOf(const Mark& m) const { return m.event >= 0 ? h.events[ix(m.event)].year : h.from + 40; }

  // ---------------------------------------------------------------- laying it out

  int put(Delve& d, HallKind k, int level, int gx, int gy) {
    Hall a; a.kind = k; a.level = static_cast<int8_t>(level); a.gx = static_cast<int8_t>(gx); a.gy = static_cast<int8_t>(gy); a.look = static_cast<uint8_t>(rng.below(200)); const HallInfo& q = info(k);
    a.w = std::max(3.0f, q.w * rng.range(0.8f, 1.0f)); a.h = std::max(3.0f, q.h * rng.range(0.8f, 1.0f)); const float sx = (kSlot - a.w) * 0.3f, sy = (kSlot - a.h) * 0.3f; const float jx = rng.range(-sx, sx), jy = rng.range(-sy, sy);
    a.x = static_cast<float>(gx) * kSlot + (kSlot - a.w) * 0.5f + jx; a.y = static_cast<float>(gy) * kSlot + (kSlot - a.h) * 0.5f + jy; d.halls.push_back(a); return static_cast<int>(d.halls.size()) - 1;
  }
  static bool vacant(const Delve& d, int level, int gx, int gy) { if (gx < 0 || gy < 0 || gx >= kWide || gy >= kTall) return false; for (const Hall& a : d.halls) if (a.level == level && a.gx == gx && a.gy == gy) return false; return true; }
  void join(Delve& d, int a, int b, GapKind k) { d.gaps.push_back({static_cast<int16_t>(a), static_cast<int16_t>(b), k, k == GapKind::Rubble || k == GapKind::Locked || k == GapKind::Hidden}); }
  // A new hall beside `from`, or beside something near it when that side is full.
  int grow(Delve& d, HallKind k, int from, GapKind g = GapKind::Open) {
    static const int dx[] = {0, 1, 0, -1}, dy[] = {1, 0, -1, 0}; const int level = d.halls[ix(from)].level;
    for (int i = -1; i < static_cast<int>(d.halls.size()); ++i) {
      const int at = i < 0 ? from : static_cast<int>(d.halls.size()) - 1 - i; const Hall a = d.halls[ix(at)]; if (a.level != level || (i >= 0 && at == from) || a.kind == HallKind::Secret) continue;
      const int turn = rng.below(4); for (int q = 0; q < 4; ++q) { const int s = (turn + q) % 4; if (!vacant(d, level, a.gx + dx[s], a.gy + dy[s])) continue; const int n = put(d, k, level, a.gx + dx[s], a.gy + dy[s]); join(d, at, n, g); return n; }
    }
    return from;
  }
  int below(Delve& d, HallKind k, int from) {
    const Hall a = d.halls[ix(from)]; if (vacant(d, a.level - 1, a.gx, a.gy)) { const int n = put(d, k, a.level - 1, a.gx, a.gy); join(d, from, n, GapKind::Stair); return n; }
    for (size_t i = 0; i < d.halls.size(); ++i) if (d.halls[i].level == a.level - 1) return grow(d, k, static_cast<int>(i));
    return from;
  }
  GapKind maybe(float rubble, float locked = 0) { const float p = rng.unit(); return p < rubble ? GapKind::Rubble : p < rubble + locked ? GapKind::Locked : GapKind::Open; }
  void loops(Delve& d) {
    const size_t n = d.halls.size(); for (size_t i = 0; i < n; ++i) for (size_t j = i + 1; j < n; ++j) {
      const Hall &a = d.halls[i], &b = d.halls[j]; if (a.level != b.level || std::abs(a.gx - b.gx) + std::abs(a.gy - b.gy) != 1 || a.kind == HallKind::Secret || b.kind == HallKind::Secret) continue;
      bool has = false; for (const Gap& g : d.gaps) has = has || (g.a == static_cast<int>(i) && g.b == static_cast<int>(j)) || (g.a == static_cast<int>(j) && g.b == static_cast<int>(i));
      if (!has && rng.chance(info(a.kind).sky && info(b.kind).sky ? 0.5f : 0.14f)) join(d, static_cast<int>(i), static_cast<int>(j), GapKind::Open);
    }
  }

  // ---------------------------------------------------------------- filling it

  int32_t someone(int place, int year, int within, bool dead) {  // from that place, around that time
    std::vector<int32_t> v; for (const Figure& f : h.figures) if (f.home == place && f.born + 12 < year && (f.died == 0 || f.died + within >= year) && (!dead || (f.died > 0 && f.died <= year))) v.push_back(f.id);
    if (v.empty()) for (const Figure& f : h.figures) if (f.born + 16 < year && f.died > 0 && f.died >= year - 12 && f.died <= year + within) v.push_back(f.id);
    if (v.empty()) return -1;
    return v[ix(rng.below(static_cast<int>(v.size())))];
  }
  int leave(Delve& d, RelicKind k, int hall, float worth, int32_t figure, float hide) {  // the dice for hiding are rolled in here, never among the arguments
    Relic q; q.kind = k; q.hall = static_cast<int16_t>(hall); q.worth = std::floor(worth); q.figure = figure; q.house = figure >= 0 ? h.figures[ix(figure)].house : static_cast<int16_t>(-1); q.hidden = hide >= 1 || (hide > 0 && rng.chance(hide)); q.look = static_cast<uint8_t>(rng.below(200)); d.relics.push_back(q); return static_cast<int>(d.relics.size()) - 1;
  }
  void haunt(Delve& d, HauntKind k, int hall, int count, int32_t figure = -1) { if (hall == 0) return; for (const Haunt& q : d.haunts) if (q.hall == hall) return; Haunt q; q.kind = k; q.hall = static_cast<int16_t>(hall); q.count = static_cast<int16_t>(count); q.figure = figure; d.haunts.push_back(q); }
  int deepest(const Delve& d) const { int best = 0; for (size_t i = 0; i < d.halls.size(); ++i) { const HallKind k = d.halls[i].kind; if (k == HallKind::Tomb || k == HallKind::Den || k == HallKind::Shrine) return static_cast<int>(i); if (k != HallKind::Secret && d.halls[i].level <= d.halls[ix(best)].level) best = static_cast<int>(i); } return best; }
  int anywhere(const Delve& d, bool under) { std::vector<int> v; for (size_t i = 1; i < d.halls.size(); ++i) if (!under || d.halls[i].level < 0 || !info(d.halls[i].kind).sky) v.push_back(static_cast<int>(i)); if (v.empty()) return static_cast<int>(d.halls.size()) - 1; return v[ix(rng.below(static_cast<int>(v.size())))]; }

  void ruin(Delve& d, const Mark& m, End end) {
    const int p = placeOf(m); const OldPlace* o = p >= 0 ? &h.places[ix(p)] : nullptr; const int year = yearOf(m); const bool mine = o && o->living == Living::Mining;
    const int gate = put(d, HallKind::Gate, 0, 2, 0); const int street = grow(d, HallKind::Street, gate); std::vector<int> homes; const int n = rng.between(2, 4);
    for (int i = 0; i < n; ++i) homes.push_back(grow(d, HallKind::Cottage, street, maybe(end == End::Fire ? 0.35f : 0.2f)));
    const int temple = grow(d, HallKind::Temple, street); const int work = grow(d, o && o->living == Living::Farming ? HallKind::Barn : HallKind::Forge, street);
    const int crypt = below(d, HallKind::Crypt, temple); const int cellar = below(d, HallKind::Cellar, homes[0]); if (rng.chance(0.6f)) below(d, HallKind::Cellar, homes[1]);
    const int pass = grow(d, HallKind::Passage, crypt, maybe(0.3f, 0.3f)); const int secret = grow(d, HallKind::Secret, rng.chance(0.5f) ? cellar : pass, GapKind::Hidden);
    int deep = crypt; if (mine) { const int shaft = below(d, HallKind::Shaft, work); const int g1 = grow(d, HallKind::Gallery, shaft); const int g2 = grow(d, HallKind::Gallery, g1, GapKind::Rubble); d.halls[ix(g2)].trap = TrapKind::Air; d.halls[ix(g1)].trap = TrapKind::Stones; leave(d, RelicKind::Tools, g1, 22, someone(p, year, 4, false), 0); deep = g2; } else if (rng.chance(0.6f)) deep = grow(d, HallKind::Graves, pass);
    const int32_t founder = o ? o->hero : -1; int32_t first = founder; if (first < 0 && p >= 0) for (const Past& e : h.events) if (e.kind == PastKind::Founded && e.place == p) first = e.who;
    leave(d, RelicKind::Stone, gate, 0, first, 0); const int32_t last = someone(p, year, 0, false); leave(d, RelicKind::Book, cellar, 24, last, 1);
    leave(d, RelicKind::Letter, homes[1], 6, someone(p, year, 0, false), 0.4f); { const float v = rng.range(45, 120); leave(d, RelicKind::Ring, homes.back(), v, someone(p, year, 0, true), 1); } leave(d, RelicKind::Toy, homes[0], 2, someone(p, year, 0, false), 0.5f);
    { const float v = rng.range(60, 130); leave(d, RelicKind::Cup, crypt, v, someone(p, year, 0, true), 0.4f); } { const float v = rng.range(50, 150); leave(d, RelicKind::Coins, secret, v, last, 0); } { const float v = rng.range(8, 30); leave(d, RelicKind::Coins, anywhere(d, true), v, -1, 1); }
    const int32_t dead = someone(p, year, 0, true); if (dead >= 0 && (end == End::Fire || end == End::Collapse || h.figures[ix(dead)].heart < 0 || rng.chance(0.35f))) keeper(d, deep, dead, temple);
    if (end == End::Sickness || end == End::Fire) haunt(d, HauntKind::Dead, crypt, rng.between(1, 3));
    { const HauntKind k = rng.chance(0.6f) ? HauntKind::Rats : HauntKind::Bats; haunt(d, k, cellar, rng.between(5, 14)); } if (rng.chance(0.4f)) haunt(d, HauntKind::Spiders, pass, 1);
    d.halls[ix(homes[1])].trap = TrapKind::Floor; if (rng.chance(0.4f)) d.halls[ix(pass)].trap = TrapKind::Stones;
  }
  void fort(Delve& d, const Mark& m) {
    const int year = yearOf(m), p = placeOf(m); const int32_t held = m.event >= 0 ? h.events[ix(m.event)].who : -1;
    const int gate = put(d, HallKind::Gatehouse, 0, 2, 0); const int yard = grow(d, HallKind::Yard, gate, maybe(0.3f)); const int hall = grow(d, HallKind::GreatHall, yard); const int beds = grow(d, HallKind::Barracks, yard); const int arms = grow(d, HallKind::Armoury, beds, GapKind::Locked); const int pray = grow(d, HallKind::Chapel, hall, maybe(0.3f));
    const int store = below(d, HallKind::Store, hall); const int cells = grow(d, HallKind::Cells, store, maybe(0, 0.6f)); const int way = grow(d, HallKind::Passage, cells, maybe(0.4f)); const int vault = grow(d, HallKind::Secret, store, GapKind::Hidden); const int tomb = grow(d, HallKind::Tomb, way);
    leave(d, RelicKind::Stone, gate, 0, held, 0); leave(d, RelicKind::Letter, beds, 10, someone(p, year, 6, false), 0.5f); leave(d, RelicKind::Book, cells, 26, someone(p, year, 2, false), 0);
    { const float v = rng.range(70, 160); leave(d, RelicKind::Sword, arms, v, held >= 0 ? held : someone(p, year, 0, true), 0); } leave(d, RelicKind::Tools, arms, 20, -1, 1); { const float v = rng.range(60, 160); leave(d, RelicKind::Coins, vault, v, -1, 0); } { const float v = rng.range(50, 110); leave(d, RelicKind::Cup, pray, v, someone(p, year, 0, true), 1); } { const float v = rng.range(40, 90); leave(d, RelicKind::Ring, tomb, v, someone(p, year, 0, true), 0); }
    const int32_t dead = someone(p, year, 0, true); if (dead >= 0 && rng.chance(0.65f)) keeper(d, tomb, dead, pray); else haunt(d, HauntKind::Dead, tomb, rng.between(1, 3));
    haunt(d, HauntKind::Bats, hall, rng.between(8, 20)); { const HauntKind k = rng.chance(0.5f) ? HauntKind::Spiders : HauntKind::Rats; haunt(d, k, store, rng.between(1, 2)); } d.halls[ix(arms)].trap = TrapKind::Bolt; d.halls[ix(way)].trap = TrapKind::Stones; if (rng.chance(0.5f)) d.halls[ix(hall)].trap = TrapKind::Floor;
  }
  void barrow(Delve& d, const Mark& m) {
    const Past* e = m.event >= 0 ? &h.events[ix(m.event)] : nullptr; const int year = yearOf(m), p = placeOf(m); const int32_t led = e ? e->who : -1; const bool fell = led >= 0 && h.figures[ix(led)].died == year;
    const int mound = put(d, HallKind::Mound, 0, 2, 0); const int pass = below(d, HallKind::Passage, mound); const int ring = grow(d, HallKind::Ring, pass, maybe(0.25f)); std::vector<int> g; const int n = rng.between(2, 4); for (int i = 0; i < n; ++i) g.push_back(grow(d, HallKind::Graves, ring, maybe(0.35f))); const int tomb = grow(d, HallKind::Tomb, ring, GapKind::Locked); const int secret = rng.chance(0.6f) ? grow(d, HallKind::Secret, tomb, GapKind::Hidden) : tomb;
    leave(d, RelicKind::Stone, mound, 0, led, 0); std::vector<int32_t> dead; for (const Figure& f : h.figures) if (f.died == year && f.id != led && year - f.born > 15) dead.push_back(f.id); auto one = [&]() { return dead.empty() ? someone(p, year, 0, true) : dead[ix(rng.below(static_cast<int>(dead.size())))]; };
    leave(d, RelicKind::Letter, g[0], 8, one(), 1); { const float v = rng.range(50, 100); leave(d, RelicKind::Ring, g[1], v, one(), 0.5f); } { const float v = rng.range(60, 140); leave(d, RelicKind::Sword, g.back(), v, one(), 0); } { const float v = rng.range(110, 220); leave(d, RelicKind::Chain, tomb, v, fell ? led : one(), 0); } { const float v = rng.range(40, 120); leave(d, RelicKind::Coins, secret, v, -1, secret == tomb ? 1.0f : 0.0f); }
    const int32_t rests = fell ? led : one(); if (rests >= 0) keeper(d, tomb, rests, pass); haunt(d, HauntKind::Dead, g[0], rng.between(1, 3)); if (rng.chance(0.5f)) haunt(d, HauntKind::Dead, g.back(), rng.between(1, 2)); if (rng.chance(0.4f)) haunt(d, HauntKind::Rats, pass, rng.between(4, 9)); d.halls[ix(ring)].trap = TrapKind::Stones;
  }
  void lair(Delve& d, const Mark& m) {
    const Past* e = m.event >= 0 ? &h.events[ix(m.event)] : nullptr; const int year = yearOf(m), p = placeOf(m); int32_t killer = -1; if (e) for (const Past& o : h.events) if (o.kind == PastKind::Slain && o.cause == e->id) killer = o.who;
    const int mouth = put(d, HallKind::Mouth, 0, 2, 0); const int t1 = grow(d, HallKind::Tunnel, mouth); const int cave = grow(d, HallKind::Cavern, t1); const int t2 = grow(d, HallKind::Tunnel, t1, maybe(0.5f)); const int pool = below(d, HallKind::Pool, cave); const int bones = grow(d, HallKind::Bones, pool); const int den = grow(d, HallKind::Den, bones); const int hoard = grow(d, HallKind::Hoard, den, maybe(0.3f)); if (rng.chance(0.6f)) grow(d, HallKind::Cavern, t2);
    if (killer >= 0) leave(d, RelicKind::Stone, mouth, 0, killer, 0);
    leave(d, RelicKind::Letter, bones, 6, someone(p, year, 3, true), 1); { const float v = rng.range(80, 200); leave(d, RelicKind::Coins, hoard, v, -1, 0); } { const float v = rng.range(70, 150); leave(d, RelicKind::Cup, hoard, v, someone(p, year, 3, true), 0); } { const float v = rng.range(50, 120); leave(d, RelicKind::Ring, bones, v, someone(p, year, 3, true), 1); } { const float v = rng.range(60, 130); leave(d, RelicKind::Sword, den, v, killer >= 0 ? killer : someone(p, year, 3, true), 0.4f); } leave(d, RelicKind::Toy, bones, 2, someone(p, year, 3, true), 0);
    haunt(d, HauntKind::Bats, cave, rng.between(10, 30)); haunt(d, HauntKind::Spiders, t2, rng.between(1, 2)); if (rng.chance(0.4f)) haunt(d, HauntKind::Spiders, pool, 1); d.halls[ix(t1)].trap = TrapKind::Floor; if (rng.chance(0.5f)) d.halls[ix(hoard)].trap = TrapKind::Stones;
  }
  void holy(Delve& d, const Mark& m) {
    const int32_t saint = m.event >= 0 ? h.events[ix(m.event)].who : -1; const int year = yearOf(m), p = placeOf(m);
    const int porch = put(d, HallKind::Porch, 0, 2, 0); const int nave = grow(d, HallKind::Nave, porch); const int walk = grow(d, HallKind::Cloister, nave); const int cell = grow(d, HallKind::Cottage, walk, maybe(0.3f)); const int crypt = below(d, HallKind::Crypt, nave); const int bones = grow(d, HallKind::Ossuary, crypt, maybe(0.3f, 0.2f)); const int rest = grow(d, HallKind::Shrine, bones, GapKind::Locked); if (rng.chance(0.5f)) { const int s = grow(d, HallKind::Secret, crypt, GapKind::Hidden); const float v = rng.range(40, 90); leave(d, RelicKind::Coins, s, v, -1, 0); }
    leave(d, RelicKind::Stone, porch, 0, saint, 0); leave(d, RelicKind::Book, cell, 34, saint, 0.4f); leave(d, RelicKind::Letter, bones, 8, someone(p, year, 0, true), 1); { const float v = rng.range(60, 130); leave(d, RelicKind::Cup, nave, v, someone(p, year, 2, false), 1); } leave(d, RelicKind::Bone, rest, 140, saint, 0);
    if (rng.chance(0.5f)) haunt(d, HauntKind::Dead, bones, rng.between(1, 3));
    haunt(d, HauntKind::Rats, crypt, rng.between(4, 10)); d.halls[ix(crypt)].trap = TrapKind::Floor;
  }
  // Somebody who will not lie still. Their name is always written somewhere else in the same place.
  void keeper(Delve& d, int hall, int32_t who, int elsewhere) { haunt(d, HauntKind::Keeper, hall, 1, who); const bool made = !d.haunts.empty() && d.haunts.back().hall == hall && d.haunts.back().kind == HauntKind::Keeper; if (made) leave(d, RelicKind::Stone, elsewhere, 0, who, 0); }

  void keys(Delve& d) {  // every lock has a key, dropped somewhere on the near side of it
    const size_t n = d.gaps.size(); for (size_t i = 0; i < n; ++i) if (d.gaps[i].kind == GapKind::Locked) {
      std::vector<int> near; for (int a = 1; a < d.gaps[i].b; ++a) if (d.halls[ix(a)].kind != HallKind::Secret && a != d.gaps[i].b) near.push_back(a);
      if (near.empty()) near.push_back(d.gaps[i].a);
      const int q = near[ix(rng.below(static_cast<int>(near.size())))]; const bool under = rng.chance(0.6f); const int k = leave(d, RelicKind::Key, q, 0, -1, under ? 1.0f : 0.0f); d.relics[ix(k)].look = static_cast<uint8_t>(i);
    }
  }
  void begin() {
    for (const Mark& m : h.marks) {
      Delve d; const End end = endOf(m); switch (m.kind) { case MarkKind::Ruin: ruin(d, m, end); break; case MarkKind::Fort: fort(d, m); break; case MarkKind::Battlefield: barrow(d, m); break; case MarkKind::Lair: lair(d, m); break; default: holy(d, m); break; }
      loops(d); keys(d); w.delves.push_back(d);
    }
  }

  // ---------------------------------------------------------------- people who go, and who do not come back

  Vec2 at(int delve) const { const Mark& m = h.marks[ix(delve)]; return {static_cast<float>(m.x) + 0.5f, static_cast<float>(m.y) + 0.5f}; }
  float far(int town, int delve) const { const Site& s = r.sites_[ix(town)]; const Vec2 p = at(delve); const float dx = p.x - static_cast<float>(s.x) - 0.5f, dy = p.y - static_cast<float>(s.y) - 0.5f; return std::sqrt(dx * dx + dy * dy); }
  int walk(int town, int delve) const { return static_cast<int>(far(town, delve) * kCellKm * 19) + 10; }
  // Whatever animal has made this place its own, if it is at home.
  int32_t tenant(int delve) const {
    const Vec2 p = at(delve); const int hour = static_cast<int>(r.now_ % kDay) / 60; const bool dark = hour >= 21 || hour < 5;
    for (const Band& b : r.wilds_->bands) { if (b.count < 1 || !dangerous(b.kind) || b.denX != static_cast<int16_t>(p.x) || b.denY != static_cast<int16_t>(p.y)) continue; const float dx = b.x - p.x, dy = b.y - p.y; if (dx * dx + dy * dy < 2.6f && (b.kind != Beast::Wight || !dark)) return b.id; }
    return -1;
  }
  int32_t event(int t, Ev k, Id a, Id b, int amount, int weight) { Town& c = r.at(t); const Id gate = c.findPlace(PlaceKind::Gate, None); const int32_t e = c.happen(k, a, b, gate, static_cast<float>(amount), weight); c.witness(e, gate); return e; }
  void tellHome(int t, Id who, int32_t e) { Town& c = r.at(t); const Person& p = c.P(who); const Event ev = *c.findEvent(e); if (p.household >= 0) for (Id i : c.houseOf(p).members) if (c.P(i).inTown && i != who) c.learn(c.P(i), e, ev.a, None, 0, 1); }
  void bury(size_t i) {
    const Missing q = w.missing[i]; w.missing.erase(w.missing.begin() + static_cast<std::ptrdiff_t>(i)); Town& c = r.at(q.town); Person& p = c.P(q.who); if (!p.alive) return;
    const int32_t e = event(q.town, Ev::Perished, None, q.who, q.delve, 3); c.noteLife(q.who, e); tellHome(q.town, q.who, e); p.away = false; c.die(p); ++w.perished;
  }
  void lose(int t, Id who, int delve, int hall, bool dead) { Missing q; q.town = static_cast<int16_t>(t); q.delve = static_cast<int16_t>(delve); q.hall = static_cast<int16_t>(hall); q.who = who; q.since = today(); q.until = today() + (dead ? 3 : 5); q.dead = dead; w.missing.push_back(q); }
  void saved(size_t i, Id by) { const Missing q = w.missing[i]; w.missing.erase(w.missing.begin() + static_cast<std::ptrdiff_t>(i)); r.homecome(q.town, q.who); r.harm(q.town, q.who, 0.2f); const int32_t e = event(q.town, Ev::Rescued, by, q.who, q.delve, 3); r.at(q.town).noteLife(q.who, e); tellHome(q.town, q.who, e); ++w.rescued; }

  void outcome(Venture& v) {
    Delve& d = w.delves[ix(v.delve)]; Town& c = r.at(v.town); v.back = true; v.homeT = r.now_ + walk(v.town, v.delve); d.lastDay = today(); ++d.visits;
    float us = 0, them = 1.6f; for (Id i : v.party) us += r.mettle(v.town, i) * 1.55f;
    for (const Haunt& q : d.haunts) if (!q.gone && q.kind != HauntKind::Keeper) them += power(q) * 0.45f;
    const int32_t beast = tenant(v.delve); if (beast >= 0) them += r.mightOf(beast) * 0.8f;
    const float q = us / them; const bool well = rng.chance(q * q / (q * q + 0.7f));
    if (well) {
      const int want = 1 + rng.below(2); int got = 0; for (Relic& x : d.relics) if (got < want && x.held == Held::There && !x.hidden && x.worth >= 20 && !(w.inside == v.delve)) { x.held = Held::Gone; v.coin += x.worth * 0.6f; ++got; }
      v.result = static_cast<int8_t>(got > 0); for (Haunt& x : d.haunts) if (!x.gone && x.kind == HauntKind::Rats && rng.chance(0.5f)) x.gone = true;
      if (rng.chance(0.2f)) { const Id i = v.party[ix(rng.below(static_cast<int>(v.party.size())))]; r.harm(v.town, i, 0.2f); }
      return;
    }
    v.result = 3; const size_t k = ix(rng.below(static_cast<int>(v.party.size()))); const Id who = v.party[k]; const float luck = rng.unit(); r.harm(v.town, who, 0.35f);
    if (v.party.size() < 2 || luck < 0.32f || c.age(c.P(who)) < 18) return;
    std::vector<int> in; for (size_t i = 1; i < d.halls.size(); ++i) if (d.halls[i].level < 0 && d.halls[i].kind != HallKind::Secret) in.push_back(static_cast<int>(i));
    if (in.empty()) return;
    const int hall = in[ix(rng.below(static_cast<int>(in.size())))]; lose(v.town, who, v.delve, hall, luck > 0.78f); v.party.erase(v.party.begin() + static_cast<std::ptrdiff_t>(k));
  }
  void returned(const Venture& v) {
    Town& c = r.at(v.town); for (Id i : v.party) r.homecome(v.town, i);
    float coin = v.coin; for (Business& b : c.businesses_) if (b.open && b.kind == BizKind::Store && coin > 0) { const float pay = std::min(coin, b.coin * 0.4f); b.coin -= pay; for (Id i : v.party) c.houseOf(c.P(i)).coin += pay / static_cast<float>(v.party.size()); coin = 0; }
    const int32_t e = event(v.town, Ev::Delved, v.party[0], None, v.delve * 8 + v.result, v.result == 1 ? 2 : 1); for (Id i : v.party) c.learn(c.P(i), e, v.party[0], None, 0, 1); if (v.result == 1) c.noteLife(v.party[0], e);
    for (Missing& q : w.missing) if (q.town == v.town && q.delve == v.delve && !q.found) { q.found = true; const int32_t g = event(v.town, Ev::Vanished, None, q.who, v.delve, 3); tellHome(v.town, q.who, g); for (Id i : v.party) c.learn(c.P(i), g, None, None, 0, 1); }
  }
  void morning() {
    for (size_t i = 0; i < w.missing.size(); ++i) {
      Missing& q = w.missing[i]; if (q.until <= 0) continue;  // the player is bringing them home
      if (!q.dead && today() >= q.until) { q.dead = true; q.until = today() + 3; }
      if (q.dead) { if (today() >= q.until && !(w.inside == q.delve)) { bury(i); --i; } continue; }
      if (today() - q.since < 2 || w.inside == q.delve || !rng.chance(0.22f)) continue;
      const std::vector<Id> by = r.companions(q.town, 1, true); if (!by.empty()) { saved(i, by[0]); --i; }  // someone could not leave it alone
    }
    for (int t = 0; t < r.size(); ++t) {
      if (!rng.chance(r.sites_[ix(t)].kind == SiteKind::City ? 0.012f : 0.005f)) continue;
      int best = -1; float top = 0; for (int k = 0; k < static_cast<int>(w.delves.size()); ++k) { const float d = far(t, k); if (d > 42 || today() - w.delves[ix(k)].lastDay < 30) continue; bool lost = false; for (const Missing& q : w.missing) lost = lost || q.delve == k; const float s = (42 - d) * rng.range(0.4f, 1.0f); if (!lost && s > top) { top = s; best = k; } }
      if (best < 0) continue;
      const int want = rng.between(2, 3); Venture v; v.party = r.companions(t, want, false); if (v.party.size() < 2) continue;
      v.id = w.next++; v.town = static_cast<int16_t>(t); v.delve = static_cast<int16_t>(best); v.departT = r.now_; v.thereT = r.now_ + walk(t, best) + 60 * rng.between(2, 5); for (Id i : v.party) r.depart(t, i, Why::Delve); w.ventures.push_back(v);
    }
    if (dateOf(r.now_).dayOfSeason == 10) for (Delve& d : w.delves) for (Haunt& q : d.haunts) if (q.gone && q.kind <= HauntKind::Spiders && rng.chance(0.6f)) { q.gone = q.seen = false; q.count = static_cast<int16_t>(q.kind == HauntKind::Spiders ? 1 : rng.between(4, 10)); }
  }
  void hourly() {
    for (Venture& v : w.ventures) if (!v.back && r.now_ >= v.thereT) outcome(v);
    for (size_t i = 0; i < w.ventures.size(); ++i) if (w.ventures[i].back && r.now_ >= w.ventures[i].homeT) { const Venture v = w.ventures[i]; w.ventures.erase(w.ventures.begin() + static_cast<std::ptrdiff_t>(i--)); if (!v.party.empty()) returned(v); }
    if (static_cast<int>(r.now_ % kDay) / 60 == 8) morning();
    if (w.inside >= 0 && r.now_ - w.since > 3 * kDay) home();  // nobody stays down there on an empty stomach
  }

  // ---------------------------------------------------------------- the player inside

  Delve& here() { return w.delves[ix(w.inside)]; }
  Hall& hall() { return here().halls[ix(w.at)]; }
  Person& me() { Town& c = r.at(r.player_); return c.P(c.player_); }
  bool dark() const { const Hall& a = w.delves[ix(w.inside)].halls[ix(w.at)]; const int m = static_cast<int>(r.now_ % kDay); return (!info(a.kind).sky || a.level < 0 || m < hm(5) || m > hm(21)) && w.light <= 0; }
  void burn(int mins) { const Hall& a = hall(); const int m = static_cast<int>(r.now_ % kDay); if (!info(a.kind).sky || a.level < 0 || m < hm(5) || m > hm(21)) w.light = std::max(0, w.light - mins); }
  void see(int i) { Delve& d = here(); d.halls[ix(i)].seen = d.halls[ix(i)].been = true; for (const Gap& g : d.gaps) if (!g.shut && (g.a == i || g.b == i)) d.halls[ix(g.a == i ? g.b : g.a)].seen = true; }
  int hauntAt(int i) { const std::vector<Haunt>& v = here().haunts; for (size_t k = 0; k < v.size(); ++k) if (v[k].hall == i && !v[k].gone) return static_cast<int>(k); return -1; }
  int tenantAt(int i) { if (i != deepest(here())) return -1; const int32_t b = tenant(w.inside); return b; }
  float company() const { float s = 0; for (Id i : w.party) s += r.mettle(r.player_, i) * 1.5f; return s; }
  std::string foeName(bool sure) {
    if (w.band >= 0) { const Band* b = r.wilds_->find(w.band); if (!b) return "something"; return b->legend >= 0 ? r.wilds_->legends[ix(b->legend)] : beastGroup(b->kind, b->count); }
    if (w.haunt < 0) return "something";
    return hauntName(here().haunts[ix(w.haunt)], sure);
  }
  std::string hauntName(const Haunt& q, bool sure) const {
    switch (q.kind) { case HauntKind::Rats: return "a swarm of rats"; case HauntKind::Bats: return "a ceiling full of bats"; case HauntKind::Spiders: return q.count > 1 ? "spiders the size of dogs" : "a spider the size of a dog"; case HauntKind::Dead: return many(q.count, "of the dead", "of the dead"); default: return sure && q.figure >= 0 ? "what is left of " + h.nameOf(q.figure) : "someone who should have been buried long ago"; }
  }
  std::string wound(float hit, bool mine = false) {  // whoever is in front takes it, unless it is known to be the player
    if (!mine && !w.party.empty() && rng.chance(0.55f)) {
      const size_t k = ix(rng.below(static_cast<int>(w.party.size()))); const Id v = w.party[k]; Town& c = r.at(r.player_); const std::string n = c.P(v).given;
      if (hit > 0.3f && rng.chance(0.13f)) { const std::string full = c.fullName(v); lose(r.player_, v, w.inside, w.at, true); w.missing.back().until = 0; w.missing.back().found = true; w.party.erase(w.party.begin() + static_cast<std::ptrdiff_t>(k)); return " " + full + " does not get up again."; }
      r.harm(r.player_, v, hit); return " " + n + " is hurt.";
    }
    hit = r.turned(hit); Person& p = me(); p.injury = clampf(p.injury + hit, 0, 0.95f); p.health = std::max(5.0f, p.health - hit * 25); return hit > 0.35f ? " You are badly hurt." : " You are hurt.";
  }
  bool spent() { return me().injury > 0.82f; }

  // Back through the gate, with whatever and whoever is left.
  std::string home() {
    if (w.inside < 0) return "";
    const int t = r.player_, delve = w.inside; Town& c = r.at(t); Person& p = me(); const Id gate = c.findPlace(PlaceKind::Gate, None); std::string text; int got = 0;
    const bool wild = r.outside_;  // they walked here themselves, and come out where they went in
    if (!wild) { p.inTown = true; p.away = false; p.act = {}; p.act.place = gate; c.L(gate).occupants.push_back(p.id); p.from = None; p.departT = p.arriveT = c.now_; p.endT = INT64_MAX; }
    if (wild) { w.company = w.party; w.together = w.delved = !w.party.empty(); } else for (Id i : w.party) r.homecome(t, i);  // those who walked here with the player walk back with them
    for (const Relic& q : here().relics) got += q.held == Held::Carried && q.worth >= 20;
    const int result = w.rested ? 2 : got > 0 ? 1 : p.injury > 0.3f ? 3 : 0; const int weight = result == 1 || result == 2 ? 2 : 1;
    const int32_t e = wild ? c.happen(Ev::Delved, c.player_, None, gate, static_cast<float>(delve * 8 + result), weight) : event(t, Ev::Delved, c.player_, None, delve * 8 + result, weight); const std::vector<Id> party = w.party; for (Id i : party) c.learn(c.P(i), e, c.player_, None, 0, 1);
    here().lastDay = today(); w.inside = -1; w.at = w.was = 0; w.haunt = w.band = -1; w.party.clear(); w.light = 0; w.rested = false; const std::vector<int32_t> kills = w.slain; w.slain.clear();
    if (wild) { for (int32_t k : kills) if (r.trophies_.size() < 50) r.trophies_.push_back(k); }  // paid for at the next gate
    else for (int32_t k : kills) { const float coin = r.celebrate(k, party); if (coin >= 1) text += " There was a price on it, and " + coinText(coin) + " are yours."; }
    for (size_t i = 0; i < w.missing.size(); ++i) if (w.missing[i].until == 0) { bury(i); --i; }  // you bring the news yourself
    for (size_t i = 0; i < w.missing.size(); ++i) if (w.missing[i].until == -1) { const Missing q = w.missing[i]; if (q.town == t) { saved(i, c.player_); --i; } else { const Id as = r.meetPlayer(q.town); saved(i, as); --i; } text += " " + r.at(q.town).P(q.who).given + (wild ? " sets off for home, and will tell everyone who came for them." : " is home, and everyone knows who brought them."); }
    return text;
  }
  // Too hurt to go on: what you carried from here stays here.
  std::string collapse() { for (Relic& q : here().relics) if (q.held == Held::Carried && q.kind != RelicKind::Key) { if (rng.chance(0.5f)) { q.held = Held::There; q.hidden = false; q.hall = w.at; } } w.haunt = w.band = -1; me().injury = 0.8f; if (!w.party.empty()) return " You don't remember getting out. You remember " + r.at(r.player_).P(w.party[0]).given + "'s voice, telling you to keep moving your feet.";
    return " You don't remember getting out. You remember crawling, and then the gate."; }
};

// ---------------------------------------------------------------- the region's side of it

void Region::openDepths() { depths_ = std::make_unique<Depths>(); depths_->dice = rng_.s ^ 0x44454550ULL; for (auto& t : towns_) t->depths_ = depths_.get(); Delving(*this).begin();
  int troll = 0; for (Band& b : wilds_->bands) if (b.kind == Beast::Troll && b.legend < 0) for (; troll < static_cast<int>(history_->marks.size()); ++troll) { const Mark& m = history_->marks[ix(troll)]; if (m.kind != MarkKind::Fort && m.kind != MarkKind::Ruin) continue; float d = 1e9f; for (const Site& s : sites_) d = std::min(d, static_cast<float>(std::abs(s.x - m.x) + std::abs(s.y - m.y))); if (d < 12) continue; b.denX = m.x; b.denY = m.y; b.x = b.px = static_cast<float>(m.x) + 0.5f; b.y = b.py = static_cast<float>(m.y) + 0.5f; ++troll; break; }
}
void Region::underground() {
  // Whoever is out with somebody who is no longer out, for whatever reason, goes home.
  if (depths_ && !outside_ && depths_->inside < 0 && depths_->together && !depths_->company.empty() && player_ >= 0 && depths_->companyTown >= 0) { const Person& p = town(depths_->companyTown).P(depths_->company[0]); if (p.away) { depths_->delved = true; disband(); } }
  if (depths_ && !depths_->delves.empty()) Delving(*this).hourly(); }
int Region::delveMinutes(int mark) const { return player_ < 0 || mark < 0 || mark >= static_cast<int>(depths_->delves.size()) ? 0 : trek(Delving(const_cast<Region&>(*this)).walk(player_, mark)); }
Vec2 Region::where(const Venture& v, double t) const {
  const Site& s = sites_[ix(v.town)]; const Mark& m = history_->marks[ix(v.delve)]; const float sx = static_cast<float>(s.x) + 0.5f, sy = static_cast<float>(s.y) + 0.5f, mx = static_cast<float>(m.x) + 0.5f, my = static_cast<float>(m.y) + 0.5f; const int walk = delveWalk(v.town, v.delve);
  const double k = v.back ? (static_cast<double>(v.homeT) - t) / walk : (t - static_cast<double>(v.departT)) / walk; const float f = clampf(static_cast<float>(k), 0, 1); return {sx + (mx - sx) * f, sy + (my - sy) * f};
}
int Region::delveWalk(int town, int mark) const { return Delving(const_cast<Region&>(*this)).walk(town, mark); }

DeedResult Region::enter(int mark, int helpers, int torches) {
  sync(); if (player_ < 0 || mark < 0 || mark >= static_cast<int>(depths_->delves.size())) return {false, "There is nothing there."};
  Depths& w = *depths_; if (w.inside >= 0) return {false, "You are already inside " + history_->marks[ix(w.inside)].name + "."};
  if (wilds_->facing >= 0) return {false, "Something is standing in your way."};
  const Mark& there = history_->marks[ix(mark)]; const bool near = outside_ && std::fabs(static_cast<float>(there.x) + 0.5f - cell_.x) < 1.5f && std::fabs(static_cast<float>(there.y) + 0.5f - cell_.y) < 1.5f;
  if (outside_ && (!near || helpers > 0)) return {false, near ? "There is nobody here to go with you." : "Set out from a town."};  // whoever came along comes in unasked
  Town& c = at(player_); const Id self = c.player_; helpers = clampi(helpers, 0, 4); torches = clampi(torches, 0, 12); if (c.P(self).injury > 0.6f) return {false, "You are too badly hurt to go anywhere."};
  const int mins = outside_ ? 0 : delveMinutes(mark); if (mins > 720) return {false, "That is more than a day's walk. Get closer first."};
  const float fee = 25.0f * static_cast<float>(helpers), wax = 2.0f * static_cast<float>(torches); if (c.houseOf(c.P(self)).coin < fee + wax) return {false, "That would cost " + coinText(fee + wax) + ", and you don't have it."};
  std::vector<Id> party; if (helpers > 0) { party = companions(player_, helpers, true); if (static_cast<int>(party.size()) < helpers) return {false, party.empty() ? "Nobody here will go with you at this hour." : "Only " + std::to_string(party.size()) + " would come with you."}; }
  Household& mine = c.houseOf(c.P(self)); mine.coin -= fee + wax; for (Id i : party) c.houseOf(c.P(i)).coin += 25; bool paid = false; for (Business& b : c.businesses_) if (!paid && b.kind == BizKind::Store) { b.coin += wax; paid = true; }
  if (!outside_) { Person& p = c.P(self); std::vector<Id>& o = c.L(p.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), self), o.end()); p.inTown = false; p.away = true; p.act.place = c.findPlace(PlaceKind::Gate, None); }
  for (Id i : party) depart(player_, i, Why::Delve);
  if (outside_ && depths_->together && depths_->companyTown == player_) party = depths_->company;
  sights_->list[ix(mark)].seen = 1;
  w.party = party; w.inside = static_cast<int16_t>(mark); w.at = w.was = 0; w.light = torches * 60 + static_cast<int>(120 * charmed(School::Fire)); w.haunt = w.band = -1; w.since = now_ + mins; w.rested = false; w.slain.clear();
  advance(mins); Delving g(*this); g.see(0); ++g.here().visits; if (outside_) return {true, "You go in."}; return {true, "You walk " + std::to_string(std::max(1, static_cast<int>(static_cast<float>(mins) / 19 + 0.5f))) + " km, and there it is."};
}

float Region::deepOdds(Stance s) const {
  const Depths& w = *depths_; if (w.inside < 0 || player_ < 0 || (w.haunt < 0 && w.band < 0)) return 0;
  Delving g(const_cast<Region&>(*this)); const Haunt* q = w.haunt >= 0 ? &w.delves[ix(w.inside)].haunts[ix(w.haunt)] : nullptr;
  if (s == Stance::Fight) { const float us = (1.4f + w.nerve * 0.05f + magic_->known[static_cast<int>(School::Fire)] * 0.015f + armed() + beside(true)) * (1 - g.me().injury) * (magic_->blessed > static_cast<int32_t>(now_ / kDay) ? 1.1f : 1.0f) + g.company(), them = q ? power(*q) : mightOf(w.band); const float k = us / std::max(0.3f, them); return clampf(k * k / (k * k + 1), 0.01f, 0.97f); }
  if (s == Stance::Run) return q ? (q->kind == HauntKind::Spiders ? 0.45f : q->kind == HauntKind::Bats ? 0.9f : 0.7f) : 0.4f;
  if (s == Stance::Hide) return clampf(0.35f + w.nerve * 0.005f - static_cast<float>(w.party.size()) * 0.07f, 0.05f, 0.9f);
  return q ? (q->kind == HauntKind::Rats ? 0.9f : q->kind == HauntKind::Spiders ? 0.6f : 0.02f) : 0.6f;
}

DeedResult Region::step(int to, bool careful) {
  sync(); Depths& w = *depths_; if (w.inside < 0) return {false, "You are not inside anything."};
  if (w.haunt >= 0 || w.band >= 0) return {false, "Not with that in front of you."};
  std::string text; bool out = false; int mins = careful ? 9 : 3;
  { Delving g(*this); Delve& d = g.here(); if (to < 0 || to >= static_cast<int>(d.halls.size()) || to == w.at) return {false, "You can't get there from here."};
    const Gap* way = nullptr; bool shut = false; for (const Gap& q : d.gaps) if ((q.a == w.at && q.b == to) || (q.b == w.at && q.a == to)) { if (!q.shut) way = &q; else shut = shut || q.kind != GapKind::Hidden; }
    if (!way) return {false, shut ? "The way is blocked." : "You can't get there from here."};
    w.was = w.at; w.at = static_cast<int16_t>(to); g.see(to); g.burn(mins); const bool blind = g.dark(); if (blind) mins += 6; Hall& a = g.hall();
    if (a.trap != TrapKind::None && !a.sprung && !a.trapSeen) {
      const bool spots = g.rng.chance((careful ? 0.55f : 0.12f) * (blind ? 0.3f : 1.0f) + w.nerve * 0.004f);
      if (spots) { a.trapSeen = true; w.nerve = std::min(100.0f, w.nerve + 1); text = a.trap == TrapKind::Floor ? "You stop with one foot in the air. The boards ahead are rotten through, and there is nothing under them. You go round by the wall." : a.trap == TrapKind::Stones ? "Dust is running from a crack over the doorway. You go through one at a time, without touching anything." : a.trap == TrapKind::Bolt ? "There is a wire at ankle height. It still has some pull in it. You step over." : "The flame burns low and blue. You keep your head up and don't stay long in the dips."; }
      else if (g.rng.chance(0.75f)) { a.sprung = true; const float hit = g.rng.range(0.12f, 0.38f); text = std::string(a.trap == TrapKind::Floor ? "The floor goes." : a.trap == TrapKind::Stones ? "Something shifts overhead, and the roof comes down in pieces." : a.trap == TrapKind::Bolt ? "Something clicks under your foot. Whoever set it has been dead a long time, and it still works." : "The air is bad here. Your knees go before you understand why.") + g.wound(hit); }
    }
    const int q = g.hauntAt(to); const int32_t b = g.tenantAt(to);
    if (q >= 0 || b >= 0) {
      const float notice = (careful ? 0.38f : 0.8f) - w.nerve * 0.003f + static_cast<float>(w.party.size()) * 0.05f + (blind ? 0.1f : 0.0f);
      if (g.rng.chance(notice)) { if (b >= 0) w.band = b; else { w.haunt = q; d.haunts[ix(q)].seen = true; } text += (text.empty() ? "" : " ") + capital(g.foeName(false)) + (b < 0 && d.haunts[ix(q)].count > 1 && d.haunts[ix(q)].kind >= HauntKind::Spiders ? " have" : " has") + " noticed you."; }
      else { if (q >= 0) d.haunts[ix(q)].seen = true; if (b >= 0) w.band = -1; }
    }
    for (Missing& m : w.missing) if (m.delve == w.inside && m.hall == to && m.until > 0) text += (text.empty() ? "" : " ") + std::string(m.dead ? "Someone is lying here. " + at(m.town).fullName(m.who) + ", from " + sites_[ix(m.town)].name + ". You are too late." : "A voice says, \"Who's there?\" It is " + at(m.town).fullName(m.who) + ", from " + sites_[ix(m.town)].name + ", trapped and very much alive.");
    if (g.spent()) { text += g.collapse(); out = true; } }
  advance(mins); if (out) text += goHome();
  return {true, text};
}

DeedResult Region::search() {
  sync(); Depths& w = *depths_; if (w.inside < 0) return {false, "You are not inside anything."};
  if (w.haunt >= 0 || w.band >= 0) return {false, "Not with that in front of you."};
  std::string text; bool out = false;
  { Delving g(*this); Delve& d = g.here(); Hall& a = g.hall(); const bool blind = g.dark(); g.burn(25); int found = 0; a.searched = static_cast<uint8_t>(std::min(250, a.searched + 1)); const float p = (blind ? 0.2f : 0.62f) + w.nerve * 0.0035f + static_cast<float>(w.party.size()) * 0.05f;
    for (size_t i = 0; i < d.relics.size(); ++i) if (d.relics[i].hall == w.at && d.relics[i].hidden && d.relics[i].held == Held::There && g.rng.chance(p)) { d.relics[i].hidden = false; ++found; text += (text.empty() ? "You find " : ", and ") + relicName(relicId(w.inside, static_cast<int>(i))); }
    if (!text.empty()) text += ".";
    for (Gap& q : d.gaps) if (q.kind == GapKind::Hidden && q.shut && (q.a == w.at || q.b == w.at) && g.rng.chance(p * 0.8f)) { q.shut = false; ++found; g.see(w.at); text += std::string(text.empty() ? "" : " ") + (info(a.kind).sky ? "Under the weeds there is a trapdoor." : "One of the stones moves when you lean on it. There is a room behind the wall."); }
    if (a.trap != TrapKind::None && !a.trapSeen && !a.sprung && g.rng.chance(p)) { a.trapSeen = true; text += std::string(text.empty() ? "" : " ") + "You also find what would have killed you if you had walked two steps to the left."; }
    if (found) w.nerve = std::min(100.0f, w.nerve + 1.5f);
    if (text.empty()) text = blind ? "You feel along the walls in the dark. You would need a light to do this properly." : a.searched > 2 ? "You have been through every corner of this room." : nothingHere(a.look + a.searched);
    const int q = g.hauntAt(w.at); const int32_t b = g.tenantAt(w.at); if ((q >= 0 || b >= 0) && g.rng.chance(0.4f)) { if (b >= 0) w.band = b; else w.haunt = q; text += " And now " + g.foeName(false) + (q >= 0 && b < 0 && d.haunts[ix(q)].count > 1 && d.haunts[ix(q)].kind >= HauntKind::Spiders ? " have" : " has") + " heard you."; } }
  advance(25); if (out) text += goHome();
  return {true, text};
}

DeedResult Region::force(int gap) {
  sync(); Depths& w = *depths_; if (w.inside < 0) return {false, "You are not inside anything."};
  if (w.haunt >= 0 || w.band >= 0) return {false, "Not with that in front of you."};
  std::string text; int mins = 5; bool ok = true;
  { Delving g(*this); Delve& d = g.here(); if (gap < 0 || gap >= static_cast<int>(d.gaps.size())) return {false, "There is nothing to open."};
    Gap& q = d.gaps[ix(gap)]; if ((q.a != w.at && q.b != w.at) || !q.shut || q.kind == GapKind::Hidden) return {false, "There is nothing to open."};
    if (q.kind == GapKind::Rubble) { mins = 60 / (1 + static_cast<int>(w.party.size())) + 15; q.shut = false; text = "You shift stones until there is a gap wide enough to crawl through."; }
    else { bool key = false; for (const Relic& k : d.relics) key = key || (k.kind == RelicKind::Key && k.look == gap && k.held == Held::Carried);
      if (key) { q.shut = false; text = "The key turns as if it had been used yesterday."; }
      else { mins = 35; if (g.rng.chance(0.3f + w.nerve * 0.004f + static_cast<float>(w.party.size()) * 0.1f)) { q.shut = false; text = "The hinges give before the lock does."; } else { ok = false; text = "It will not move. There must have been a key."; } } }
    g.burn(mins); if (!q.shut) g.see(w.at); }
  advance(mins); return {ok, text};
}

DeedResult Region::take(int id) {
  sync(); Depths& w = *depths_; if (w.inside < 0 || id / 256 != w.inside || id < 0) return {false, "There is nothing like that here."};
  Delve& d = w.delves[ix(w.inside)]; const int i = id % 256; if (i >= static_cast<int>(d.relics.size())) return {false, "There is nothing like that here."};
  Relic& q = d.relics[ix(i)]; if (q.hall != w.at || q.hidden || q.held != Held::There) return {false, "There is nothing like that here."};
  if (w.haunt >= 0 || w.band >= 0) return {false, "Not with that in front of you."};
  if (q.kind == RelicKind::Stone) return {false, "It is not going anywhere."};
  Town& c = at(player_); ++w.found; if (q.kind == RelicKind::Coins) { q.held = Held::Gone; c.houseOf(c.P(c.player_)).coin += q.worth; return {true, "You take " + coinText(q.worth) + ". Nobody has spent one like it in a hundred years."}; }
  q.held = Held::Carried; return {true, "You take " + relicName(id) + "."};
}

DeedResult Region::readRelic(int id) {
  Depths& w = *depths_; if (id < 0 || id / 256 >= static_cast<int>(w.delves.size()) || id % 256 >= static_cast<int>(w.delves[ix(id / 256)].relics.size())) return {false, ""};
  Relic& q = w.delves[ix(id / 256)].relics[ix(id % 256)]; const bool here = w.inside == id / 256 && q.hall == w.at && !q.hidden && q.held == Held::There; if (!here && q.held != Held::Carried) return {false, "There is nothing like that here."};
  if (w.inside >= 0) { Delving g(*this); if (g.dark()) return {false, "It is too dark to read."}; }
  if (!q.read) { q.read = true; w.nerve = std::min(100.0f, w.nerve + 0.5f); }
  return {true, relicText(id)};
}

DeedResult Region::stand(Stance s) {
  sync(); Depths& w = *depths_; if (w.inside < 0 || (w.haunt < 0 && w.band < 0)) return {false, "Nothing has noticed you."};
  std::string text; bool ok = false, out = false;
  { Delving g(*this); Delve& d = g.here(); if (w.band >= 0 && !wilds_->find(w.band)) { w.band = -1; return {true, "It has gone."}; }
    Haunt* q = w.haunt >= 0 ? &d.haunts[ix(w.haunt)] : nullptr; Town& c = at(player_); Household& mine = c.houseOf(c.P(c.player_)); const float p = deepOdds(s);
    if (s == Stance::Feed) { int food = -1; for (Good f : {Good::Meat, Good::Fish, Good::Bread}) if (food < 0 && mine.pantry[static_cast<int>(f)] >= 1) food = static_cast<int>(f); if (food < 0) return {false, "You have nothing to throw."}; mine.pantry[food] -= 1; }
    ok = g.rng.chance(p); const std::string foe = g.foeName(false); const float bite = q ? (q->kind == HauntKind::Rats ? 0.1f : q->kind == HauntKind::Bats ? 0.04f : q->kind == HauntKind::Keeper ? 0.4f : 0.24f) : 0.42f; const float hit = bite * g.rng.range(0.6f, 1.4f);
    if (ok && s == Stance::Fight) { w.nerve = std::min(100.0f, w.nerve + (q && q->kind <= HauntKind::Bats ? 1.0f : 5.0f)); if (q) { q->gone = true; text = q->kind == HauntKind::Rats ? "You stamp and swing the torch until the last of them is gone down a hole." : q->kind == HauntKind::Bats ? "You wave your arms until they pour out over your head and away." : q->kind == HauntKind::Spiders ? "It folds up on itself like a hand closing. You wait a while before you go near it." : q->kind == HauntKind::Dead ? "They come apart as if they had only been waiting for someone to do it." : "It takes everything you have. When it falls there is only an old coat, and some bones, and quiet."; } else { w.slain.push_back(cullBand(w.band)); text = "You don't know how long it lasts. When it is over you are standing, and " + foe + (foe.rfind("a pair", 0) == 0 || foe.rfind("a few", 0) == 0 ? " are" : " is") + " not."; } w.haunt = w.band = -1; }
    else if (ok) { text = s == Stance::Run ? "You run, and don't stop until there is a wall between you." : s == Stance::Hide ? "You put the light behind you and stand quite still. After a long time it loses interest." : "It goes for the food, and you are not there when it looks up."; if (s != Stance::Hide) { w.at = w.was; g.see(w.at); } if (s == Stance::Feed && q && q->kind == HauntKind::Rats) q->gone = true; w.haunt = w.band = -1; w.nerve = std::min(100.0f, w.nerve + 1); }
    else { text = std::string(s == Stance::Fight ? "It goes badly." : s == Stance::Run ? "You are not fast enough." : s == Stance::Hide ? "It was never using its eyes." : "It doesn't want food.") + g.wound(hit); if (s == Stance::Fight || s == Stance::Run) { w.at = w.was; g.see(w.at); w.haunt = w.band = -1; text += " You get back the way you came."; } if (q && q->kind == HauntKind::Bats && w.light > 0) { w.light = std::max(0, w.light - 30); text += " Half your torches are out."; } }
    g.burn(5); if (g.spent()) { text += g.collapse(); out = true; } }
  advance(5); if (out) text += goHome();
  return {ok, text};
}

float Region::deepMauled(float hit, std::string& text) {
  Depths& w = *depths_; if (w.inside < 0 || player_ < 0) return 0; Delving g(*this); text += g.wound(hit, true);
  if (w.haunt >= 0 && g.here().haunts[ix(w.haunt)].kind == HauntKind::Bats) w.light = std::max(0, w.light - 6);
  return g.me().injury;
}
float Region::deepStruck(Id who, float hit, std::string& text) {
  Depths& w = *depths_; if (player_ < 0 || !w.together || std::find(w.company.begin(), w.company.end(), who) == w.company.end()) return 0;
  Town& c = at(player_); Person& p = c.P(who); const float was = p.injury; harm(player_, who, hit);
  if (w.inside >= 0 && was <= 0.75f && p.injury > 0.75f) {
    Delving g(*this);
    if (hit > 0.1f && g.rng.chance(0.1f)) {
      text = c.fullName(who) + " does not get up again."; g.lose(player_, who, w.inside, w.at, true); w.missing.back().until = 0; w.missing.back().found = true;
      for (std::vector<Id>* v : {&w.party, &w.company}) v->erase(std::remove(v->begin(), v->end(), who), v->end());
      w.together = !w.company.empty(); return -1;
    }
    text = p.given + " is down.";
  }
  return p.injury;
}

const std::vector<Id>& Region::company() const { return depths_->company; }
bool Region::companyOut() const { return depths_->together && outside_; }
int Region::companyTown() const { return depths_->companyTown; }
float Region::companyFee(Id who) const { if (player_ < 0) return 0; const Town& c = town(player_); const Rel* q = c.findRel(who, c.player()); return q && q->affection >= 40 ? 0.0f : 25.0f; }

DeedResult Region::askAlong(Id who) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "There is nobody here to ask."};
  Depths& w = *depths_; Town& c = at(player_); if (who < 0 || who >= static_cast<Id>(c.people_.size()) || who == c.player_) return {false, "There is nobody here to ask."};
  const Person& p = c.P(who); const int age = c.age(p); if (!p.alive || !p.inTown) return {false, "They are not here."};
  if (w.companyTown != player_) { w.company.clear(); w.companyTown = static_cast<int16_t>(player_); }
  if (std::find(w.company.begin(), w.company.end(), who) != w.company.end()) return {false, "\"I said I'd come. Whenever you're ready.\""};
  if (w.company.size() >= 3) return {false, "\"You've got three already. Any more and we'd be a parade.\""};
  if (age < 18) return {false, "\"I'd love to! I'm not allowed.\""};
  if (age > 60) return {false, "\"Thirty years ago I'd have been out of the gate before you.\""};
  if (who == c.mayor_) return {false, "\"And who would they all complain to while I was gone?\""};
  if (p.injury >= 0.3f) return {false, "\"Like this? I can hardly manage the stairs.\""};
  if (!canGo(player_, p)) return {false, "\"I can't get away. Not now.\""};
  const Rel* q = c.findRel(who, c.player_); const float warm = q ? q->affection : 0;
  const float heart = p.trait[Courage] * 1.5f + (p.hobby == Hobby::Foraging ? 0.8f : 0.0f) + (p.business < 0 ? 0.9f : 0.0f) + (p.business >= 0 && c.B(p.business).kind == BizKind::Watch ? 1.2f : 0.0f) + warm / 35;
  if (warm < -20) return {false, "\"With you? No.\""};
  if (heart < 0.9f) return {false, p.trait[Courage] < -0.3f ? "\"Down there? In the dark? I have nightmares about the cellar.\"" : "\"I hardly know you, and I do know what's in those places. Ask somebody who has less to lose.\""};
  w.company.push_back(who); w.companyDay = static_cast<int32_t>(now_ / kDay); w.delved = false; const float fee = companyFee(who);
  return {true, fee > 0 ? "\"All right. " + coinText(fee) + ", at the gate, and I'm not going first. Walk out when you're ready, and I'll be behind you.\"" : "\"Did you think I'd let you go by yourself? Walk out when you're ready. I'll be right behind you.\""};
}
DeedResult Region::sendBack(Id who) {
  Depths& w = *depths_; const auto at_ = std::find(w.company.begin(), w.company.end(), who); if (at_ == w.company.end() || w.inside >= 0) return {false, "They are not with you."};
  w.company.erase(at_); const std::string name = town(w.companyTown).P(who).given; if (town(w.companyTown).P(who).away) homecome(w.companyTown, who); if (w.company.empty()) w.together = false;
  return {true, outside_ ? name + " nods, and turns back for home." : "\"Another time, then.\""};
}
// Somebody who can't come after all stays at home, and so does somebody who can't be paid.
void Region::musterCompany() {
  Depths& w = *depths_; if (w.company.empty()) return; if (w.companyTown != player_ || now_ / kDay - w.companyDay > 2) { w.company.clear(); w.together = false; return; }
  Town& c = at(player_); Household& mine = c.houseOf(c.P(c.player_)); std::vector<Id> come;
  for (Id i : w.company) {
    Person& p = c.P(i); if (!p.alive || !p.inTown || !canGo(player_, p)) continue;
    const float fee = w.together ? 0.0f : companyFee(i); if (mine.coin < fee) continue;
    mine.coin -= fee; c.houseOf(p).coin += fee; depart(player_, i, Why::Delve); come.push_back(i);
  }
  w.company = come; w.together = !come.empty(); w.delved = false;
}
std::string Region::disband() {
  Depths& w = *depths_; if (!w.together || w.company.empty()) return ""; const int t = w.companyTown; Town& c = at(t); std::string names; const size_t n = w.company.size();
  for (size_t k = 0; k < n; ++k) { const Id i = w.company[k]; homecome(t, i); names += (k == 0 ? "" : k + 1 == n ? " and " : ", ") + c.P(i).given;
    if (w.delved && t == player_) { Rel& q = c.rel(i, c.player_); q.affection = clampf(q.affection + 8, -100, 100); q.trust = clampf(q.trust + 10, -100, 100); q.respect = clampf(q.respect + 8, -100, 100); q.familiarity = clampf(q.familiarity + 12, 0, 100); } }
  // If all they did was step outside for a moment, the promise still stands, and has been paid for.
  const bool over = w.delved || t != player_; w.delved = false; if (!over) return "";
  w.company.clear(); w.together = false; return t == player_ ? names + (n > 1 ? " stop" : " stops") + " at the gate with you for a while. Nobody says much. It is good to see the lamps." : names + (n > 1 ? " turn" : " turns") + " back for home from here.";
}

DeedResult Region::deepSlip(int hall) {
  sync(); Depths& w = *depths_; if (w.inside < 0 || (w.haunt < 0 && w.band < 0)) return {false, "Nothing has noticed you."};
  { Delving g(*this); bool open = false; for (const Gap& q : g.here().gaps) open = open || (!q.shut && ((q.a == w.at && q.b == hall) || (q.b == w.at && q.a == hall))); if (!open) return {false, "You can't get there from here."};
    w.was = w.at; w.at = static_cast<int16_t>(hall); g.see(hall); w.haunt = w.band = -1; w.nerve = std::min(100.0f, w.nerve + 1); g.burn(5); }
  advance(2); return {true, "It doesn't follow you out of there."};
}
DeedResult Region::deepThrow() {
  Depths& w = *depths_; if (w.inside < 0 || player_ < 0 || (w.haunt < 0 && w.band < 0)) return {false, "Nothing has noticed you."};
  Delving g(*this); Town& c = at(player_); Household& mine = c.houseOf(c.P(c.player_)); int food = -1; for (Good f : {Good::Meat, Good::Fish, Good::Bread}) if (food < 0 && mine.pantry[static_cast<int>(f)] >= 1) food = static_cast<int>(f); if (food < 0) return {false, "You have nothing to throw."};
  mine.pantry[food] -= 1; return g.rng.chance(deepOdds(Stance::Feed)) ? DeedResult{true, ""} : DeedResult{false, "It doesn't want food."};
}
DeedResult Region::deepFaced(Bout how) {
  sync(); Depths& w = *depths_; if (w.inside < 0 || (w.haunt < 0 && w.band < 0)) return {false, "Nothing has noticed you."};
  std::string text; bool out = false;
  { Delving g(*this); Haunt* q = w.haunt >= 0 ? &g.here().haunts[ix(w.haunt)] : nullptr;
    if (how == Bout::Down) { text = "You go down." + g.collapse(); out = true; }
    else if (how == Bout::Won) {
      w.nerve = std::min(100.0f, w.nerve + (q && q->kind <= HauntKind::Bats ? 1.0f : 5.0f));
      if (q) { q->gone = true; text = q->kind == HauntKind::Rats ? "The last of them goes down a hole." : q->kind == HauntKind::Bats ? "They pour out over your head and away." : q->kind == HauntKind::Spiders ? "It folds up on itself like a hand closing. You wait a while before you go near it." : q->kind == HauntKind::Dead ? "They come apart as if they had only been waiting for someone to do it." : "There is only an old coat, and some bones, and quiet."; }
      else { w.slain.push_back(cullBand(w.band)); text = "You are still standing, and nothing else is."; }
      w.haunt = w.band = -1; }
    else { if (q && q->kind == HauntKind::Rats) q->gone = true; w.haunt = w.band = -1; text = "It goes for the food, and forgets about you."; }
    g.burn(5); }
  advance(5); if (out) text += goHome();
  return {how != Bout::Down, text};
}

// The restless dead can be put down with a name, if you have found out whose it was.
std::vector<int32_t> Region::namesKnown() const {
  std::vector<int32_t> v; const Depths& w = *depths_; if (w.inside < 0) return v;
  for (const Relic& q : w.delves[ix(w.inside)].relics) if (q.read && q.figure >= 0 && std::find(v.begin(), v.end(), q.figure) == v.end()) v.push_back(q.figure);
  return v;
}
DeedResult Region::speakName(int32_t figure) {
  sync(); Depths& w = *depths_; if (w.inside < 0 || w.haunt < 0) return {false, "There is nobody to say it to."};
  const std::vector<int32_t> v = namesKnown(); if (std::find(v.begin(), v.end(), figure) == v.end()) return {false, "You don't know that name."};
  Haunt& q = w.delves[ix(w.inside)].haunts[ix(w.haunt)]; const std::string n = history_->nameOf(figure);
  if (q.kind != HauntKind::Keeper) { advance(2); return {false, "\"" + n + ",\" you say. Nothing here ever had a name, or it was not that one."}; }
  if (q.figure != figure) { advance(2); return {false, "\"" + n + ",\" you say. It stops, and listens, and takes another step."}; }
  q.gone = true; w.haunt = -1; w.rested = true; w.nerve = std::min(100.0f, w.nerve + 12); float& ear = magic_->known[static_cast<int>(School::Dead)]; const bool woke = ear <= 0 && (figure + static_cast<int32_t>(now_ / 60)) % 2 == 0; if (woke) ear = 8; advance(10);
  return {true, (woke ? std::string("Your own voice comes back to you with somebody else's behind it. You have the beginnings of speaking with the dead. ") : std::string()) + "\"" + n + ",\" you say. It stops. You say it again, and tell it what year it is, and that it can stop now. It sits down against the wall the way a tired person does. After a while you are alone."};
}

DeedResult Region::freeTrapped() {
  sync(); Depths& w = *depths_; if (w.inside < 0 || w.haunt >= 0 || w.band >= 0) return {false, "Not now."};
  for (size_t i = 0; i < w.missing.size(); ++i) { Missing& m = w.missing[i]; if (m.delve != w.inside || m.hall != w.at || m.until <= 0) continue; const Town& c = at(m.town); const std::string n = c.P(m.who).given; const bool dead = m.dead;
    m.until = dead ? 0 : -1; m.found = true; { Delving g(*this); g.burn(40); } advance(40); return {true, dead ? "You cover " + n + " with your coat. Their people should know. You will have to be the one to tell them." : "It takes the best part of an hour to get the stones off. " + n + " can walk, more or less, and does not let go of your arm."}; }
  return {false, "There is nobody here to help."};
}

std::string Region::goHome() { const int mins = outside_ ? 0 : delveMinutes(depths_->inside); advance(mins); std::string s; { Delving g(*this); s = g.home(); } watchPlayer(); return s; }
DeedResult Region::leaveDeep() {
  sync(); Depths& w = *depths_; if (w.inside < 0) return {false, "You are not inside anything."};
  if (w.haunt >= 0 || w.band >= 0) return {false, "Not with that in front of you."};
  std::vector<int> d(w.delves[ix(w.inside)].halls.size(), -1); std::vector<int> q{w.at}; d[ix(w.at)] = 0; for (size_t k = 0; k < q.size(); ++k) for (const Gap& g : w.delves[ix(w.inside)].gaps) if (!g.shut && (g.a == q[k] || g.b == q[k])) { const int o = g.a == q[k] ? g.b : g.a; if (d[ix(o)] < 0) { d[ix(o)] = d[ix(q[k])] + 1; q.push_back(o); } }
  const std::string town = sites_[ix(player_)].name; advance(std::max(0, d[0]) * 3); if (w.inside < 0) return {true, outside_ ? "You are out again." : "You are back in " + town + "."};
  const std::string s = goHome(); return {true, (outside_ ? "You come out under the open sky." : "You walk back to " + town + ".") + s};
}

// ---------------------------------------------------------------- what came home with you

const Relic* Region::relic(int id) const { if (id < 0 || id / 256 >= static_cast<int>(depths_->delves.size())) return nullptr; const std::vector<Relic>& v = depths_->delves[ix(id / 256)].relics; return id % 256 < static_cast<int>(v.size()) ? &v[ix(id % 256)] : nullptr; }
DeedResult Region::sellRelic(int id) {
  sync(); const Relic* q = relic(id); if (!q || q->held != Held::Carried || player_ < 0 || depths_->inside >= 0 || outside_ || q->worth < 1) return {false, "You have nothing like that to sell."};
  Town& c = at(player_); const BizKind want = q->kind == RelicKind::Book || q->kind == RelicKind::Letter ? BizKind::School : q->kind == RelicKind::Bone ? BizKind::Temple : q->kind == RelicKind::Sword || q->kind == RelicKind::Tools ? BizKind::Smithy : BizKind::Store; Business* best = nullptr; float top = 0;
  for (Business& b : c.businesses_) if (b.open && (b.kind == want || b.kind == BizKind::Store)) { const float pay = std::floor(std::min(q->worth * (b.kind == want ? 1.0f : 0.7f), b.coin * 0.6f)); if (pay > top) { top = pay; best = &b; } }
  if (!best || top < std::min(5.0f, q->worth)) return {false, "Nobody in " + c.name_ + " can pay for it."};
  best->coin -= top; c.houseOf(c.P(c.player_)).coin += top; depths_->delves[ix(id / 256)].relics[ix(id % 256)].held = Held::Gone; return {true, capital(relicName(id)) + " goes to " + best->name + " for " + coinText(top) + "."};
}
DeedResult Region::giveRelic(int id, Id to) {
  sync(); const Relic* q = relic(id); if (!q || q->held != Held::Carried || player_ < 0 || depths_->inside >= 0 || q->kind == RelicKind::Key) return {false, "You have nothing like that to give."};
  Town& c = at(player_); const DeedResult near = c.approach(to); if (!near.ok) return near;
  Person& p = c.P(to); const Id spot = c.P(c.player_).act.place; if (c.asleep(p)) return {false, p.given + " is asleep."};
  const bool theirs = q->house >= 0 && p.house == q->house; const std::string what = relicName(id), whose = q->figure >= 0 ? history_->nameOf(q->figure) : ""; Rel& x = c.rel(to, c.player_); const float warm = theirs ? 34.0f : std::min(16.0f, 3 + q->worth * 0.08f);
  x.affection = clampf(x.affection + warm, -100, 100); x.trust = clampf(x.trust + warm * 0.6f, -100, 100); x.respect = clampf(x.respect + warm * 0.7f, -100, 100); x.familiarity = clampf(x.familiarity + 12, 0, 100); x.lastMetDay = c.today(); p.joy = clampf(p.joy + warm, 0, 100);
  c.houseOf(p).coin += 0; const int32_t e = c.happen(theirs ? Ev::Returned : Ev::Gift, c.player_, to, spot, theirs ? static_cast<float>(q->figure) : q->worth, theirs ? 2 : 1); c.witness(e, spot); if (theirs) c.noteLife(to, e); depths_->delves[ix(id / 256)].relics[ix(id % 256)].held = Held::Gone;
  std::string said = p.given + " turns it over and thanks you. It is clearly the strangest present they have had this year."; if (theirs) said = q->kind == RelicKind::Bone ? p.given + " kneels down, right there. \"" + whose + " is one of ours,\" they say at last. \"You brought them home.\"" : p.given + " says nothing for a while. \"" + whose + " was one of ours,\" they say. \"We only had the story.\" They hold " + what + " as if it might break.";
  sync(); return {true, said};
}

// ---------------------------------------------------------------- in words

std::string Region::relicName(int id) const {
  const Relic* q = relic(id); if (!q) return ""; const std::string of = q->figure >= 0 ? history_->nameOf(q->figure) : "", its = of.empty() ? "" : (of.back() == 's' ? of + "' " : of + "'s "); const int k = q->look % 4;
  static const char* const ring[] = {"silver ring", "garnet ring", "wedding ring", "signet ring"}; static const char* const cup[] = {"silver cup", "blue glass goblet", "brass lamp", "ivory comb"}; static const char* const toy[] = {"wooden horse", "rag doll", "clay whistle", "painted top"};
  auto a = [&](const char* s) { return its.empty() ? std::string("a ") + s : its + s; };
  switch (q->kind) {
    case RelicKind::Coins: return k == 0 ? "a pot of old coins" : k == 1 ? "a purse, gone stiff, with coins in it" : "a scatter of old coins"; case RelicKind::Ring: return a(ring[k]);
    case RelicKind::Cup: return k == 3 && its.empty() ? "an ivory comb" : a(cup[k]); case RelicKind::Chain: return a("chain of office");
    case RelicKind::Sword: return a(k % 2 ? "sword" : "long knife"); case RelicKind::Book: return a("journal"); case RelicKind::Letter: return its.empty() ? "a letter" : "a letter in " + its + "hand"; case RelicKind::Toy: return its.empty() ? std::string("a ") + toy[k] : "a " + std::string(toy[k]) + " with " + its + "name on it";
    case RelicKind::Tools: return "a bundle of good tools"; case RelicKind::Bone: return its.empty() ? "a saint's bones" : its + "bones, wrapped in silk"; case RelicKind::Key: return "an iron key"; default: return "words cut in stone";
  }
}

std::string Region::relicText(int id) const {
  const Relic* q = relic(id); if (!q) return ""; const Mark& m = history_->marks[ix(id / 256)]; const Delving g(const_cast<Region&>(*this)); const History& h = *history_; const End end = g.endOf(m); const int year = g.yearOf(m), p = g.placeOf(m); const bool two = q->look % 2;
  const std::string at = p >= 0 ? h.places[ix(p)].name : m.name; const Figure* f = q->figure >= 0 ? &h.figures[ix(q->figure)] : nullptr; const std::string who = f ? h.nameOf(q->figure) : "somebody";
  if (q->kind == RelicKind::Stone) {
    if (!f) return "The letters have worn away. You can feel that there were some.";
    if (q->hall != 0) return who + ", born " + std::to_string(f->born) + (f->died ? ", died " + std::to_string(f->died) : "") + (f->heart < -25 ? ". Under it someone has scratched: good." : f->heart > 40 ? ". The stone is worn smooth where people have touched it." : ". The rest of the stone was left blank, as if someone meant to come back and finish it.");
    if (m.kind == MarkKind::Ruin) return at + ". " + who + " set the first stone here in " + std::to_string(h.places[ix(p)].founded) + ". Below it, in a different hand: " + (end == End::Fire ? "burned " : end == End::Leaving ? "empty since " : "gone ") + std::to_string(year) + ".";
    if (m.kind == MarkKind::Battlefield) return "Here in " + std::to_string(year) + " " + who + " stood, and " + std::to_string(m.event >= 0 ? h.events[ix(m.event)].number : 20) + " more with " + (f->female ? "her" : "him") + ". Whoever you are, walk quietly.";
    if (m.kind == MarkKind::Fort) return who + " held this watch in " + std::to_string(year) + ". It was not taken.";
    if (m.kind == MarkKind::Lair) return who + " killed it here. If you are reading this and hear something, there was another one.";
    return who + " lies here, who nursed the sick when nobody else would go in. Leave something, or take nothing.";
  }
  if (q->kind == RelicKind::Book || q->kind == RelicKind::Letter) {
    const bool book = q->kind == RelicKind::Book; const std::string sign = f ? (book ? "" : " " + f->given + ".") : "";
    switch (end) {
      case End::Fire: return book ? two ? "The last page says: The smoke is two farms off. We have put the children in the cellar with the cheese and told them it is a game. The door holds if you lean on it." : "The last page says: They want the grain, so give them the grain, I said. They did not come for the grain." : "It was never sent. It says: Do not come home for the harvest. I can't explain it in a letter. Stay where you are." + sign;
      case End::Sickness: return book ? two ? "The last page says: Eleven today. I have stopped ringing the bell, because it frightens the ones who can still hear it." : "The last page says: I washed my hands until they bled. It makes no difference, but it is something to do." : "It says: We are leaving in the morning, those of us who can stand. I have left the key where you know. If you come and find this, don't sleep here." + sign;
      case End::Hunger: return book ? "The last page says: We ate the seed corn on Restday. Nobody said anything about it, before or after. There will be no reason to stay for spring now." : "It says: Your sister is thin, but she is well. We boiled the harness and it was not so bad. Send whatever you can." + sign;
      case End::Water: return book ? "The writing has run, but the last page says: It is on the third stair. It was on the second at supper." : "The ink has run. All you can make out is: not the river's fault." + sign;
      case End::Collapse: return book ? "The last page says: We knock on the pipe every hour, four and then one, so they know how many of us there are. Yesterday it was five." : "It says: If they ask, say the props were rotten, and that I told them so in the spring." + sign;
      case End::Leaving: return book ? two ? "The last page says: There are six of us now. We had the fair anyway. I won the pig, because nobody else wanted it." : "The last page says: I walked round and shut all the doors. It seemed rude to leave them open." : "It says: You were right to go. I am not saying I will follow you. I am saying I have looked at the cart." + sign;
      case End::Battle: return "It says: They say it will be tomorrow. I have good boots and a dry place to sleep, so do not worry. Tell the little one I found the red stone she wanted." + sign;
      case End::Siege: return book ? "The last page says: Day forty. The captain counts the arrows every night, out loud, so that we all hear it is enough. I counted them too. It is not." : "It says: From up here you can see our roof. I look at it every morning until the smoke comes out." + sign;
      case End::Beast: return "It is written very small, on the back of a bill. It says: It is asleep between me and the way out. I can hear it. If I go slowly I think I can" + std::string(two ? "." : " do it.") + sign;
      default: return book ? "The last page says: They have started to call me holy. I wish they would bring blankets instead." : "It says: I was only a voice in the dark, but someone held my hand all night and I lived. I wanted it written down." + sign;
    }
  }
  if (q->kind == RelicKind::Key) return "It is heavy and plain, and it fits something here.";
  if (q->kind == RelicKind::Coins) return "The head on them belongs to nobody anyone remembers.";
  int alive = 0; if (q->house >= 0) for (const auto& t : towns_) for (const Person& x : t->people()) alive += x.alive && !x.player && x.house == q->house && ((x.inTown && !x.visitor) || x.away);
  if (q->kind == RelicKind::Tools) return "Good steel under the grease. It would fetch about " + coinText(q->worth) + ".";
  std::string s = f && q->kind == RelicKind::Bone ? "These are the bones of " + who + ", who " + (f->died ? "died in " + std::to_string(f->died) : "was not heard of again") + ". " : f ? "It belonged to " + who + ", who " + (f->died ? "died in " + std::to_string(f->died) : "was not heard of again") + ". " : ""; const std::string fam = q->house >= 0 ? h.houses[ix(q->house)].name : "";
  if (fam.empty()) return s + "There is nothing on it to say whose it was.";
  return s + (alive == 0 ? "There are no " + fam + " left to give it to." : "The " + fam + " family is still here: " + many(alive, "of them is", "of them are") + " alive today.") + (q->worth < 5 ? "" : " It would fetch about " + coinText(q->worth) + ".");
}

std::string Region::delveText(int mark) const {
  if (mark < 0 || mark >= static_cast<int>(depths_->delves.size())) return "";
  const Mark& m = history_->marks[ix(mark)]; const Delving g(const_cast<Region&>(*this)); const Delve& d = depths_->delves[ix(mark)]; const End end = g.endOf(m); std::string s;
  switch (m.kind) {
    case MarkKind::Ruin: s = end == End::Fire ? "Black beams, and grass growing where the floors were." : end == End::Sickness ? "The doors are still marked with chalk. People walk round it, not through." : end == End::Water ? "Half of it is silt up to the windowsills." : end == End::Collapse ? "A village with a hole in the middle of it." : "Roofs fallen in, one chimney standing, an apple tree that still fruits."; break;
    case MarkKind::Battlefield: s = "A long green mound with a low stone door in the side of it."; break;
    case MarkKind::Fort: s = "A square tower on a rise, with half its battlements in the ditch."; break;
    case MarkKind::Lair: s = "A split in the hillside, wide enough for a cart. Nothing grows near it."; break;
    default: s = "A small stone holy house, left alone out of respect, and then just left alone."; break;
  }
  if (d.visits == 0) s += " Nobody has gone in for as long as anyone remembers."; else if (depths_->inside != mark) s += " Someone has been in, not long ago."; 
  return s;
}

std::string Region::hallText() const {
  const Depths& w = *depths_; if (w.inside < 0) return ""; const Mark& m = history_->marks[ix(w.inside)]; const Delve& d = w.delves[ix(w.inside)]; const Hall& a = d.halls[ix(w.at)]; Delving g(const_cast<Region&>(*this)); const End end = g.endOf(m); const bool two = a.look % 2;
  if (g.dark()) return "It is completely dark. You can hear water somewhere, and your own breathing.";
  std::string s;
  switch (a.kind) {
    case HallKind::Gate: s = "A gatepost, a name stone, and a road that stops being a road."; break;
    case HallKind::Street: s = two ? "One street, with a well in the middle. The bucket is still on its rope." : "Doorsteps on both sides, worn hollow by people who are gone."; break;
    case HallKind::Cottage: s = m.kind == MarkKind::Shrine ? "A single small room with a cot, a shelf, and a window that looks at a wall." : two ? "A table laid for four. Only the plates are left, and the forks." : "The bed has rotted down to its shape. There are pencil marks on the doorframe, each a little higher than the last."; break;
    case HallKind::Forge: s = "The anvil is still here, because nobody could lift it."; break;
    case HallKind::Barn: s = "Stalls, and a hay loft you would not want to stand under."; break;
    case HallKind::Temple: s = "The roof is open to the sky. Birds have nested in the arms of whoever this statue was."; break;
    case HallKind::Cellar: s = two ? "Shelves of jars. Whatever was in them has gone black." : "Barrels, burst from the inside, and a cold that comes up from the floor."; break;
    case HallKind::Crypt: s = "Stone shelves, four deep, with somebody on most of them."; break;
    case HallKind::Passage: s = two ? "A low passage. You go with one hand on the wall." : "A passage, cut by someone in a hurry."; break;
    case HallKind::Shaft: s = "A square hole going down, with a ladder that is mostly rungs."; break;
    case HallKind::Gallery: s = "The seam runs along the wall like a dark line drawn with a thumb. The props are bowed."; break;
    case HallKind::Gatehouse: s = "The gate has fallen flat, and makes a good bridge."; break;
    case HallKind::Yard: s = "An open yard gone to nettles. There are arrows in the ground, all leaning the same way."; break;
    case HallKind::GreatHall: s = "A long hall with a longer table. Someone has carved a game board into the end of it."; break;
    case HallKind::Barracks: s = "Two rows of bunks. Names are cut into the wood, some of them crossed out."; break;
    case HallKind::Armoury: s = "Empty racks, mostly. Rust in the shape of spears."; break;
    case HallKind::Chapel: s = "Room for twelve to kneel, and the stone shows that they did."; break;
    case HallKind::Cells: s = "Four doors with small windows. Somebody counted days on the wall and stopped at sixty."; break;
    case HallKind::Store: s = "Sacks that fall apart when you look at them, and a well under a grate."; break;
    case HallKind::Mound: s = "Grass above, stone below. The air from the door is colder than the day."; break;
    case HallKind::Ring: s = "A round chamber with a ring of standing stones, and doors between them."; break;
    case HallKind::Graves: s = two ? "They were buried in rows, in their boots." : "Shields laid over them, edge to edge like roof tiles."; break;
    case HallKind::Tomb: s = "A stone bed in the middle of the floor. The lid is off."; break;
    case HallKind::Mouth: s = "Bare rock, scraped smooth at about the height of your shoulder."; break;
    case HallKind::Tunnel: s = two ? "The tunnel narrows until you have to turn sideways." : "Claw marks along the wall, old and deep."; break;
    case HallKind::Cavern: s = "Your light does not reach the roof."; break;
    case HallKind::Pool: s = "Black water, perfectly still. Your reflection looks up at you."; break;
    case HallKind::Bones: s = "You are walking on bones. Sheep, mostly. Mostly."; break;
    case HallKind::Den: s = "A hollow the size of a house, packed hard and lined with fleece and hair."; break;
    case HallKind::Hoard: s = "Things that shone, pushed together in a heap by something that liked them."; break;
    case HallKind::Porch: s = "A bench for the tired, and hooks for their coats."; break;
    case HallKind::Nave: s = "Pews pushed against the walls to make room for beds."; break;
    case HallKind::Cloister: s = "A square walk around a herb garden that has looked after itself."; break;
    case HallKind::Ossuary: s = "Bones, sorted by kind and stacked with great care."; break;
    case HallKind::Shrine: s = "A small lamp hangs over a stone box. It cannot still be warm, but it is."; break;
    default: s = "A room nobody was meant to find, just big enough to sit down in."; break;
  }
  if (m.kind == MarkKind::Ruin && a.look % 3 == 0) s += end == End::Fire ? " Everything above knee height is charred." : end == End::Sickness ? " There is a chalk cross on the lintel." : end == End::Water ? " A tide line runs round the walls, higher than your head." : end == End::Hunger ? " Someone has peeled the bark off every beam they could reach." : "";
  if (a.trapSeen) s += a.trap == TrapKind::Floor ? " You keep to the wall, away from the bad boards." : a.trap == TrapKind::Stones ? " The roof is not to be trusted." : a.trap == TrapKind::Bolt ? " The wire is still stretched across the doorway." : " The air is bad in the low places.";
  if (a.sprung) s += a.trap == TrapKind::Floor ? " There is a hole in the floor with your shape in it." : a.trap == TrapKind::Stones ? " Fresh rubble lies everywhere." : "";
  for (const Haunt& q : d.haunts) if (q.hall == w.at && q.seen && !q.gone && w.haunt < 0) s += " You can see " + g.hauntName(q, false) + ". " + (q.count > 1 ? "They have" : "It has") + " not seen you.";
  if (w.haunt < 0 && w.band < 0) { const int32_t b = g.tenantAt(w.at); if (b >= 0) { const Band* q = wilds_->find(b); s += " " + capital(q->legend >= 0 ? wilds_->legends[ix(q->legend)] : beastGroup(q->kind, q->count)) + (q->count > 1 ? " are" : " is") + " asleep here."; } }
  for (const Relic& q : d.relics) if (q.kind == RelicKind::Stone && q.hall == w.at) { s += " There are words cut into the stone."; break; }
  return s;
}
std::string Region::deepFacing() const {
  const Depths& w = *depths_; if (w.inside < 0 || (w.haunt < 0 && w.band < 0)) return ""; Delving g(const_cast<Region&>(*this)); const std::string what = capital(g.foeName(false)); if (w.band >= 0) return what + ". This is where it lives, and you are standing in the doorway.";
  const Haunt& q = w.delves[ix(w.inside)].haunts[ix(w.haunt)];
  switch (q.kind) { case HauntKind::Rats: return what + ". They are not afraid of you, which is worse than the number of them."; case HauntKind::Bats: return what + ", and every one of them has just woken up."; case HauntKind::Spiders: return what + (q.count > 1 ? ", coming down the wall without a sound." : ", coming down the wall without a sound."); case HauntKind::Dead: return what + (q.count > 1 ? ". They turn their heads together." : ". It turns its head."); default: return what + ". It wears good clothes gone to threads, and it stands in the way as if that were its duty. It seems to be waiting for you to say something."; }
}

// What people say about the old places near them.
std::string Town::deepTalk(const Person& p) const {
  const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 131u + static_cast<uint64_t>(today() / 11)); if (!depths_ || depths_->delves.empty() || !past_) return "This is as old as it gets round here, and I'm the proof.";
  for (const Missing& q : depths_->missing) if (q.town == index_ && q.found && q.until > 0) { const Person& o = P(q.who); return (o.household == p.household ? std::string("It's " + o.given + ". They went to ") : fullName(q.who) + " went to ") + past_->marks[static_cast<size_t>(q.delve)].name + " and hasn't come back. " + (p.trait[Kindness] > 0 ? "If you're going that way, please look. Please." : "People say it's been too long. People say a lot of things."); }
  std::vector<std::pair<float, int>> near; for (size_t i = 0; i < past_->marks.size(); ++i) { const float dx = static_cast<float>(past_->marks[i].x) - homeCell_.x, dy = static_cast<float>(past_->marks[i].y) - homeCell_.y; near.push_back({dx * dx + dy * dy, static_cast<int>(i)}); } std::sort(near.begin(), near.end());
  const int k = near[static_cast<size_t>(s % std::min<size_t>(3, near.size()))].second; const Mark& m = past_->marks[static_cast<size_t>(k)]; const Delve& d = depths_->delves[static_cast<size_t>(k)]; const float dx = static_cast<float>(m.x) - homeCell_.x, dy = static_cast<float>(m.y) - homeCell_.y; const int km = static_cast<int>(std::sqrt(dx * dx + dy * dy) * kCellKm + 0.5f);
  const std::string way = (km < 2 ? "just " : std::to_string(km) + " km ") + bearing(dx, dy) + " of here"; if (age(p) < 12) return "There's " + m.name + ", " + way + ". My brother says he touched the door. He didn't.";
  std::string t = m.name + ", " + way + ". "; const Haunt* keep = nullptr; for (const Haunt& q : d.haunts) if (q.kind == HauntKind::Keeper && !q.gone) keep = &q;
  if (keep && (s >> 8) % 3 != 0) t += (s >> 8) % 3 == 1 ? "They say someone still walks there, someone who died badly. My grandmother said you could send them off if you called them by their right name." : "I heard a voice there once, asking who I was. I've thought since that it was asking who it was."; 
  else if (d.visits > 0 && today() - d.lastDay < 60) t += "Somebody went in lately and came out again. I'd not call that a recommendation.";
  else { bool gold = false; for (const Relic& q : d.relics) gold = gold || (q.held == Held::There && q.worth > 90); t += gold ? "There's good silver left in there, if you believe my uncle, and he owes me money." : "It's been picked over. There's nothing in there now but the walls and a cold feeling."; }
  if (p.trait[Worry] > 0.3f) t += " Take more torches than you think you need."; else if (p.trait[Courage] > 0.35f) t += " I'd go, if somebody asked me."; return t;
}

bool Region::depthsSound() const {
  const Depths& w = *depths_; const int n = static_cast<int>(w.delves.size()), figures = static_cast<int>(history_->figures.size()), houses = static_cast<int>(history_->houses.size()), t = size(); auto num = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; auto who = [&](int q, Id i) { return q >= 0 && q < t && i >= 0 && i < static_cast<Id>(town(q).people_.size()) && town(q).P(i).household >= 0; };
  if (n != static_cast<int>(history_->marks.size()) || !num(w.nerve, 0, 100) || w.inside < -1 || w.inside >= n || w.light < 0 || w.light > 10000 || (w.inside >= 0 && player_ < 0)) return false;
  for (const Delve& d : w.delves) { const int m = static_cast<int>(d.halls.size()); if (m < 1 || m > 100 || d.relics.size() > 200 || d.gaps.size() > 250) return false;
    for (const Hall& a : d.halls) if (a.kind >= HallKind::Count || a.trap > TrapKind::Air || !num(a.x, -10, 200) || !num(a.y, -10, 200) || !num(a.w, 1, 20) || !num(a.h, 1, 20)) return false;
    for (const Gap& q : d.gaps) if (q.a < 0 || q.a >= m || q.b < 0 || q.b >= m || q.kind > GapKind::Hidden) return false;
    for (const Relic& q : d.relics) if (q.kind >= RelicKind::Count || q.held > Held::Gone || q.hall < 0 || q.hall >= m || !num(q.worth, 0, 1e5f) || q.figure < -1 || q.figure >= figures || q.house < -1 || q.house >= houses) return false;
    for (const Haunt& q : d.haunts) if (q.kind >= HauntKind::Count || q.hall < 0 || q.hall >= m || q.count < 1 || q.count > 500 || q.figure < -1 || q.figure >= figures) return false; }
  if (w.inside >= 0) { const Delve& d = w.delves[ix(w.inside)]; const int m = static_cast<int>(d.halls.size()); if (w.at < 0 || w.at >= m || w.was < 0 || w.was >= m || w.haunt < -1 || w.haunt >= static_cast<int>(d.haunts.size())) return false; for (Id i : w.party) if (!who(player_, i)) return false; }
  else if (!w.party.empty() || w.haunt != -1 || w.band != -1) return false;
  if (w.companyTown < -1 || w.companyTown >= t || w.company.size() > 4 || (w.together && w.company.empty())) return false;
  for (Id i : w.company) if (!who(w.companyTown, i)) return false;
  for (const Venture& v : w.ventures) { if (v.delve < 0 || v.delve >= n || v.town < 0 || v.town >= t || v.result < 0 || v.result > 7 || !num(v.coin, 0, 1e6f)) return false; for (Id i : v.party) if (!who(v.town, i)) return false; }
  for (const Missing& q : w.missing) if (!who(q.town, q.who) || q.delve < 0 || q.delve >= n || q.hall < 0 || q.hall >= static_cast<int>(w.delves[ix(q.delve)].halls.size())) return false;
  for (int32_t c : w.slain) if (c < 0 || c >= 2 * kFatal || (c & (kFatal - 1)) % 16 >= kBeasts || (c & (kFatal - 1)) / 16 > static_cast<int>(wilds_->legends.size())) return false;
  return true;
}

}  // namespace hz
