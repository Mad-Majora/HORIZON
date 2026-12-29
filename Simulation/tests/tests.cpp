// hztests <name>: each group is independent, so ctest can run them side by side.
#include "horizon/town.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
using namespace hz;

static int fails = 0, checks = 0;
#define CHECK(x, ...) do { ++checks; if (!(x)) { if (++fails <= 20) { printf("FAIL %s:%d %s | ", __FILE__, __LINE__, #x); printf("" __VA_ARGS__); printf("\n"); } } } while (0)
constexpr int kYear = kDaysPerYear * kDay;
static Town make(uint64_t seed, int pop = 330, bool aging = true) { TownConfig c; c.seed = seed; c.population = pop; c.aging = aging; return Town(c); }

// Things that must be true of any town at any moment.
static void invariants(const Town& t) {
  std::vector<int> seen(t.people().size(), 0);
  for (const Place& pl : t.places()) for (Id o : pl.occupants) { CHECK(o >= 0 && o < (Id)t.people().size()); ++seen[(size_t)o]; CHECK(t.people()[(size_t)o].act.place == pl.id, "%d", o); }
  for (const Person& p : t.people()) {
    bool here = p.alive && p.inTown;
    CHECK(seen[(size_t)p.id] == (here ? 1 : 0), "person %d counted %d times", p.id, seen[(size_t)p.id]);
    if (!here) { CHECK(p.business < 0); continue; }
    CHECK(p.household >= 0);
    const Household& h = t.households()[(size_t)p.household];
    CHECK(std::count(h.members.begin(), h.members.end(), p.id) == 1);
    CHECK(std::isfinite(h.coin) && h.coin > -1, "coin %f", h.coin);
    CHECK(std::isfinite(p.mood) && p.food >= 0 && p.food <= 100 && p.rest >= 0 && p.rest <= 100);
    if (p.partner >= 0) {
      const Person& q = t.people()[(size_t)p.partner];
      CHECK(q.partner == p.id && q.bond == p.bond && q.alive, "%d %d", p.id, q.id);
      CHECK(t.age(p) >= 18 && t.age(q) >= 18, "minor in a relationship");
      CHECK(p.mother != q.id && p.father != q.id && (p.mother < 0 || p.mother != q.mother), "relatives paired");
    }
    if (p.business >= 0) { const Business& b = t.businesses()[(size_t)p.business]; CHECK(std::count(b.staff.begin(), b.staff.end(), p.id) == 1); CHECK(t.age(p) >= 14); }
    if (!p.player) CHECK(p.endT > t.now() - 1 && p.endT < t.now() + kDay, "%d is stuck", p.id);
    for (const Memory& m : p.memories) CHECK(t.findEvent(m.event) != nullptr, "memory of a deleted event");
    std::set<Id> others; for (const Rel& r : p.rels) { CHECK(others.insert(r.other).second); CHECK(std::fabs(r.affection) <= 100.01f && std::fabs(r.trust) <= 100.01f, "%f %f", r.affection, r.trust); }
  }
  for (const Household& h : t.households()) if (h.home >= 0) CHECK(t.places()[(size_t)h.home].household == h.id);
  for (const Business& b : t.businesses()) for (float s : b.stock) CHECK(std::isfinite(s) && s > -0.01f);
}

static void world() {
  for (uint64_t seed = 1; seed <= 6; ++seed) {
    Town t = make(seed); int rooms = 0, homes = 0;
    for (const Place& pl : t.places()) {
      if (pl.id) CHECK(t.route(pl.id, 0).size() > 0 && t.route(pl.id, 0).back().x == (t.places()[0].doorX + 0.5f) * kTile, "%s cannot reach the square", pl.name.c_str());
      if (pl.outdoor) continue;
      if (pl.kind == PlaceKind::House) ++homes;
      rooms += (int)pl.rooms.size();
      // Walk the building from outside through doors and stairs.
      std::vector<bool> in(pl.rooms.size(), false); bool more = true;
      for (const Door& d : pl.doors) if (d.b < 0) in[(size_t)d.a] = true;
      while (more) { more = false;
        for (const Door& d : pl.doors) if (d.b >= 0 && in[(size_t)d.a] != in[(size_t)d.b]) { in[(size_t)d.a] = in[(size_t)d.b] = true; more = true; }
        for (const Stair& s : pl.stairs) if (in[(size_t)s.lower] != in[(size_t)s.upper]) { in[(size_t)s.lower] = in[(size_t)s.upper] = true; more = true; } }
      CHECK(std::all_of(in.begin(), in.end(), [](bool b) { return b; }), "seed %d %s has a sealed room", (int)seed, pl.name.c_str());
      for (const Room& r : pl.rooms) CHECK(r.x >= pl.tx * kTile - 0.01f && r.x + r.w <= (pl.tx + pl.tw) * kTile + 0.01f && r.w > 1.4f && r.h > 1.4f, "%s %s %.1fx%.1f", pl.name.c_str(), roomKindName(r.kind), r.w, r.h);
      for (const Furn& f : pl.furniture) { const Room& r = pl.rooms[(size_t)f.room]; CHECK(f.x >= r.x - 0.05f && f.y >= r.y - 0.05f && f.x + f.w <= r.x + r.w + 0.05f && f.y + f.h <= r.y + r.h + 0.05f, "furniture through a wall in %s", pl.name.c_str()); }
      for (const Stair& s : pl.stairs) for (int16_t ri : {s.lower, s.upper}) { const Room& r = pl.rooms[(size_t)ri]; CHECK(s.x >= r.x && s.x <= r.x + r.w && s.y >= r.y && s.y <= r.y + r.h); }
      for (const Place& o : t.places()) if (o.id > pl.id && !o.outdoor) CHECK(pl.tx + pl.tw <= o.tx || o.tx + o.tw <= pl.tx || pl.ty + pl.th <= o.ty || o.ty + o.th <= pl.ty, "buildings overlap");
    }
    std::set<int> kinds; for (const Business& b : t.businesses()) kinds.insert((int)b.kind);
    CHECK((int)kinds.size() == kBizKinds, "seed %d only has %zu kinds of business", (int)seed, kinds.size());
    invariants(t);
    if (seed == 1) printf("%d houses, %d rooms\n", homes, rooms);
  }
}

static void determinism() {
  Town a = make(7), b = make(7), c = make(8); a.advance(40 * kDay); for (int i = 0; i < 40 * 24; ++i) b.advance(60); c.advance(40 * kDay);
  CHECK(a.hash() == b.hash()); CHECK(a.hash() != c.hash());
  printf("seed 7 after 40 days: %016llx\n", (unsigned long long)a.hash());
}

static void save() {
  Town a = make(3); a.addPlayer("Ryn", "Ashford"); a.advance(30 * kDay + 611); a.igniteBuilding(60); a.advance(20);
  std::vector<uint8_t> bytes = a.save(); Town b; CHECK(b.load(bytes)); CHECK(a.hash() == b.hash());
  a.advance(100 * kDay); b.advance(100 * kDay); CHECK(a.hash() == b.hash(), "a loaded game drifted from the original");
  Town bad; CHECK(!bad.load({})); CHECK(!bad.load({1, 2, 3, 4, 5, 6, 7, 8, 9}));
  for (size_t cut = 0; cut < bytes.size(); cut += bytes.size() / 23) { std::vector<uint8_t> x(bytes.begin(), bytes.begin() + (long)cut); CHECK(!bad.load(x)); }
  printf("save size %.0f KB\n", bytes.size() / 1024.0);
}

static void longrunOf(uint64_t seed, int years, int pop) {
  Town t = make(seed, pop); for (int y = 1; y <= years; ++y) { t.advance(kYear); TownStats s = t.stats();
    CHECK(s.population > pop * 2 / 3 && s.population < std::max(330, pop) * 3 / 2, "year %d: %d people", y, s.population); CHECK(s.avgFood > 60, "year %d hungry: %f", y, s.avgFood);
    CHECK(s.medianCoin > 60 && s.medianCoin < 3000, "year %d median coin %f", y, s.medianCoin); CHECK(s.avgMood > -20 && s.avgMood < 45, "year %d mood %f", y, s.avgMood); CHECK(s.homeless < 25, "%d", s.homeless); }
  invariants(t); TownStats s = t.stats(); printf("%d years: %d people, %d born, %d died, %d weddings, %d thefts\n", years, s.population, s.births, s.deaths, s.weddings, s.thefts);
}

static void longrun_a() { longrunOf(11, 10, 330); }
static void longrun_b() { longrunOf(12, 10, 330); }
// A small town has the same number of workplaces, so settlers should fill it up and then level off.
static void longrun_c() { longrunOf(13, 25, 160); }

static void society() {
  Town t = make(21); for (int k = 0; k < 40; ++k) { t.advance(kDay * 9 + 97); invariants(t); }
  Town young = make(5, 330, false); int before = 0, n = 0; std::vector<int> ages; for (auto& p : young.people()) ages.push_back(young.age(p));
  young.advance(3 * kYear); for (size_t i = 0; i < ages.size(); ++i) { auto& p = young.people()[i]; if (!p.alive || !p.inTown) continue; ++n; if (ages[i] >= 24) before += young.age(p) != ages[i]; else CHECK(young.age(p) > ages[i] || ages[i] == 23, "%d %d", ages[i], young.age(p)); }
  CHECK(before == 0, "%d adults aged with aging off", before); invariants(young);
  // Routines: most people are asleep at 3 in the morning and most workers are at work at 10.
  Town d = make(9); d.advance(10 * kDay + hm(3)); int asleep = 0, all = 0; for (auto& p : d.people()) { ++all; asleep += p.act.kind == Act::Sleep; } CHECK(asleep > all * 85 / 100, "%d of %d", asleep, all);
  d.advance(hm(7)); int work = 0, jobs = 0; for (auto& p : d.people()) if (p.business >= 0 && inWindow(hm(10), p.shiftStart, p.shiftEnd)) { ++jobs; work += p.act.kind == Act::Work; } CHECK(work > jobs * 7 / 10, "%d of %d", work, jobs); printf("asleep at 3:00 %d/%d, at work at 10:00 %d/%d\n", asleep, all, work, jobs);
}

static int knowers(const Town& t, int32_t ev, Id blamed) { int n = 0; for (auto& p : t.people()) if (!p.player) for (auto& m : p.memories) if (m.event == ev && m.blamed == blamed) ++n; return n; }
static void gossip() {
  Town t = make(4); Id me = t.addPlayer("Ryn", "Ashford"); t.advance(3 * kDay + hm(19));
  Id tav = None; for (auto& p : t.places()) if (p.kind == PlaceKind::Tavern && (tav < 0 || p.occupants.size() > t.places()[(size_t)tav].occupants.size())) tav = p.id;
  Id target = None; t.goTo(tav); for (Id o : t.places()[(size_t)tav].occupants) if (o != me && t.people()[(size_t)o].arriveT <= t.now() && t.age(t.people()[(size_t)o]) > 17) target = o;
  CHECK(target >= 0); if (target < 0) return;
  CHECK(t.deed(Deed::Insult, target).ok); int32_t ev = 0; for (auto& e : t.events()) if (e.kind == Ev::Insult && e.a == me) ev = e.id;
  int first = knowers(t, ev, me); CHECK(first >= 1); t.advance(4 * kDay); int later = knowers(t, ev, me); CHECK(later > first, "word did not spread: %d then %d", first, later);
  int told = 0; for (auto& p : t.people()) for (auto& m : p.memories) if (m.event == ev) { if (!m.firsthand) { ++told; CHECK(m.from >= 0 && m.retellings > 0); } }
  CHECK(told > 0); printf("insult known to %d at once, %d after four days\n", first, later);
}

static void player() {
  Town t = make(6); Id me = t.addPlayer("Ryn", "Ashford"); t.advance(kDay + hm(12)); int tried = 0;
  for (Id i = 0; i < 60 && tried < 12; ++i) { const Person& p = t.people()[(size_t)i]; if (t.age(p) < 18 || p.act.kind == Act::Sleep || !t.approach(i).ok || p.act.kind == Act::Sleep) continue; ++tried;
    t.talk(i, Topic::Greeting); float a = t.findRel(i, me) ? t.findRel(i, me)->affection : 0; DeedResult g = t.deed(Deed::Gift, i, None, 5); if (!g.ok) continue; float b = t.findRel(i, me)->affection; CHECK(b > a, "gift did not help"); if (!t.deed(Deed::Insult, i).ok) continue; CHECK(t.findRel(i, me)->affection < b); 
    for (int k = 0; k < 10; ++k) CHECK(!t.say(i, (Topic)k, 3).empty()); }
  CHECK(tried >= 8); float coin = t.households()[(size_t)t.people()[(size_t)me].household].coin; CHECK(coin >= 0);
  for (auto& p : t.people()) if (t.age(p) < 18 && !p.player && p.act.kind != Act::Sleep) { CHECK(!t.deed(Deed::Flirt, p.id).ok); break; }
  invariants(t);
}

static void disaster() {
  Town a = make(12), b = make(12); a.advance(20 * kDay); b.advance(20 * kDay); b.failHarvest(); a.advance(70 * kDay); b.advance(70 * kDay);
  CHECK(b.price(Good::Grain) > a.price(Good::Grain) * 1.1f, "grain %.2f against %.2f", b.price(Good::Grain), a.price(Good::Grain)); printf("grain %.2f normally, %.2f after a failed harvest; bread %.2f and %.2f\n", a.price(Good::Grain), b.price(Good::Grain), a.price(Good::Bread), b.price(Good::Bread));
  Town f = make(13); f.advance(5 * kDay + hm(14)); Id home = None; for (auto& p : f.places()) if (p.kind == PlaceKind::House && p.household >= 0) { home = p.id; break; }
  f.igniteBuilding(home); int hands = 0; for (int i = 0; i < 60; ++i) { f.advance(5); int n = 0; for (auto& p : f.people()) n += p.act.kind == Act::FightFire; hands = std::max(hands, n); } CHECK(hands > 5, "%d came", hands); CHECK(f.places()[(size_t)home].fire <= 0); CHECK(f.places()[(size_t)home].damage > 0); invariants(f); printf("%d people fought the fire, damage %.2f\n", hands, f.places()[(size_t)home].damage);
  Town s = make(14), c = make(14); s.startFever(); s.advance(30 * kDay); c.advance(30 * kDay); int si = 0, ci = 0; for (auto& e : s.events()) si += e.kind == Ev::FellIll; for (auto& e : c.events()) ci += e.kind == Ev::FellIll; CHECK(si > ci * 3 + 5, "%d %d", si, ci); printf("%d fell ill in the fever month, %d in a normal one\n", si, ci);
}

static void fuzz() {
  Rng r(99); Town t = make(31, 200); t.addPlayer("Ryn", "Ashford");
  for (int i = 0; i < 6000; ++i) {
    Id who = r.below((int)t.people().size()), other = r.below((int)t.people().size()), pl = r.below((int)t.places().size());
    switch (r.below(8)) { case 0: t.advance(r.below(300)); break; case 1: t.talk(who, (Topic)r.below(10), other); break; case 2: case 3: t.deed((Deed)r.below(13), who, other, r.below(20)); break; case 4: t.goTo(pl); break; case 5: if (r.chance(0.02f)) t.igniteBuilding(pl); break; case 6: t.deed(Deed::Steal, pl); break; default: t.view(who, (double)t.now() + 0.5); t.activityText(t.people()[(size_t)who]); t.reasonText(t.people()[(size_t)who]); break; }
    if (i % 500 == 0) invariants(t);
  }
  for (auto& e : t.events()) CHECK(!t.describe(e).empty()); invariants(t);
}

int main(int c, char** v) {
  struct { const char* n; void (*f)(); } all[] = {{"world", world}, {"determinism", determinism}, {"save", save}, {"longrun_a", longrun_a}, {"longrun_b", longrun_b}, {"longrun_c", longrun_c}, {"society", society}, {"gossip", gossip}, {"player", player}, {"disaster", disaster}, {"fuzz", fuzz}};
  for (auto& t : all) if (c < 2 || !strcmp(v[1], t.n)) t.f();
  printf("%d checks, %d failed\n", checks, fails); return fails ? 1 : 0;
}
