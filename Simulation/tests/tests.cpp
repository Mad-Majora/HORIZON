// hztests <name>: each group is independent, so ctest can run them side by side.
#include "horizon/region.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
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
    if (!here) { CHECK(p.business < 0 || p.away || p.player); continue; }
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
  Rng g(17); for (int k = 0; k < 60; ++k) { std::vector<uint8_t> x = bytes; const size_t at = (size_t)g.below((int)x.size()); x[at] ^= (uint8_t)(1 << g.below(8)); CHECK(!bad.load(x), "damage at %zu went unnoticed", at); }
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
  Town young = make(5, 330, false); int before = 0, n = 0; std::vector<int> ages, born; for (auto& p : young.people()) { ages.push_back(young.age(p)); born.push_back(young.trueAge(p)); }
  young.advance(3 * kYear); for (size_t i = 0; i < ages.size(); ++i) { auto& p = young.people()[i]; if (!p.alive || !p.inTown) continue; ++n; if (ages[i] >= 24) before += young.age(p) != ages[i]; else CHECK(young.trueAge(p) > born[i] || ages[i] == 23, "%d %d", ages[i], young.age(p)); }
  CHECK(n > 100); CHECK(before == 0, "%d adults aged with aging off", before); invariants(young);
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

// Everyone is in exactly one place in the world, whoever else remembers them.
static void wholeRegion(const Region& r) {
  std::map<int32_t, int> lives, stands;
  for (int i = 0; i < r.size(); ++i) {
    const Town& t = r.town(i); invariants(t); CHECK(t.now() == r.now(), "clocks apart");
    for (const Person& p : t.people()) { if (p.player) { stands[p.soul] += p.inTown; continue; } if (!p.alive) continue; CHECK(!(p.visitor && p.away)); if (p.inTown) ++stands[p.soul]; if ((p.inTown && !p.visitor) || p.away) { ++lives[p.soul]; CHECK(p.livesIn == i, "%s in %d says %d", p.given.c_str(), i, p.livesIn); } }
  }
  for (auto& [s, n] : stands) { CHECK(n <= 1, "someone is in %d places", n); if (s != kPlayerSoul) CHECK(lives[s] == 1, "a visitor from nowhere"); }
  for (auto& [s, n] : lives) CHECK(n == 1, "someone lives in %d places", n);
  std::set<int32_t> gone; for (const Journey& j : r.journeys()) { CHECK(j.stage != Stage::Done); for (const Lot& l : j.cargo) CHECK(std::isfinite(l.qty) && l.qty >= 0); for (Id p : j.party) { const Person& q = r.town(j.from).people()[(size_t)p]; CHECK(q.away); CHECK(gone.insert(q.soul).second, "on two journeys at once"); } }
  auto out = [&](int t, Id p) { const Person& q = r.town(t).people()[(size_t)p]; if (!q.alive) return; CHECK(q.away); CHECK(gone.insert(q.soul).second, "hunting and travelling at once"); };
  for (const Hunt& h : r.wilds().hunts) for (Id p : h.party) out(h.town, p);
  for (const Lost& l : r.wilds().lost) out(l.town, l.who);
  for (const Venture& v : r.depths().ventures) for (Id p : v.party) out(v.town, p);
  for (const Missing& m : r.depths().missing) out(m.town, m.who);
  for (Id p : r.depths().party) out(r.playerTown(), p);
  for (const Soldier& s : r.strife().gone) out(s.town, s.who);
  if (r.companyOut() && r.depths().inside < 0) for (Id i : r.company()) out(r.companyTown(), i);
  for (const Exile& x : r.magic().exiles) if (x.soul != kPlayerSoul) for (const Person& p : r.town(x.town).people()) if (p.soul == x.soul) out(x.town, p.id);
  int away = 0; for (int i = 0; i < r.size(); ++i) for (const Person& p : r.town(i).people()) away += p.alive && p.away && !p.player; CHECK(away == (int)gone.size(), "%d away, %zu travelling", away, gone.size());
}
static Region region(uint64_t seed) { RegionConfig c; c.seed = seed; return Region(c); }

static void land() {
  for (uint64_t seed = 1; seed <= 8; ++seed) {
    Region r = region(seed); int wall = 0; std::set<std::string> names;
    for (int a = 0; a < r.size(); ++a) { names.insert(r.town(a).name()); for (int b = 0; b < r.size(); ++b) if (a != b) CHECK(r.minutesBetween(a, b) > 20 && r.minutesBetween(a, b) < 1300, "seed %d: %d minutes from %d to %d", (int)seed, r.minutesBetween(a, b), a, b); }
    CHECK(names.size() == (size_t)r.size(), "two places share a name");
    for (const Road& o : r.roads()) for (int32_t c : o.cells) CHECK(r.map().land[(size_t)c] != Land::Sea, "a road under the sea");
    for (int i = 0; i < r.size(); ++i) {
      const Town& t = r.town(i); invariants(t); int homes = 0; bool grave = false, square = false, gate = false, temple = false, tavern = false, store = false, farm = false;
      for (const Place& p : t.places()) { homes += p.kind == PlaceKind::House; grave |= p.kind == PlaceKind::Graveyard; square |= p.kind == PlaceKind::Square; gate |= p.kind == PlaceKind::Gate; temple |= p.kind == PlaceKind::Temple; tavern |= p.kind == PlaceKind::Tavern; store |= p.kind == PlaceKind::Store; farm |= p.kind == PlaceKind::Farm; if (p.id) CHECK(t.route(p.id, 0).back().x == (t.places()[0].doorX + 0.5f) * kTile && t.route(p.id, 0).back().y == (t.places()[0].doorY + 0.5f) * kTile, "seed %d %s: %s cannot reach the square", (int)seed, t.name().c_str(), p.name.c_str()); }
      CHECK(grave && square && gate && temple && tavern && store && farm, "seed %d %s lacks something", (int)seed, t.name().c_str()); CHECK(homes * 3 > (int)t.people().size() * 9 / 10, "%s: %d homes", t.name().c_str(), homes); CHECK(t.stats().homeless <= std::max(12, t.stats().population / 24), "seed %d %s: %d homeless of %d", (int)seed, t.name().c_str(), t.stats().homeless, t.stats().population); CHECK(t.mayor() >= 0);
      for (Tile x : t.map().tiles) wall += x == Tile::Wall;
    }
    CHECK(wall > 300, "the city has no walls");
  }
}

static void roadwise() {  // the same history however time is sliced, and after a save
  Region a = region(2), b = region(2), c = region(3); a.advance(12 * kDay); for (int i = 0; i < 12 * 24 * 60 / 45; ++i) b.advance(45); c.advance(12 * kDay);
  CHECK(a.hash() == b.hash()); CHECK(a.hash() != c.hash()); wholeRegion(a);
  a.advance(9 * kDay + 700); std::vector<uint8_t> s = a.save(); Region d; CHECK(d.load(s)); CHECK(d.hash() == a.hash()); a.advance(20 * kDay); d.advance(20 * kDay); CHECK(a.hash() == d.hash(), "a loaded region drifted"); wholeRegion(a);
  Region bad; for (size_t cut = 0; cut < s.size(); cut += s.size() / 11) { std::vector<uint8_t> x(s.begin(), s.begin() + (long)cut); CHECK(!bad.load(x)); }
  printf("region 2: %016llx, save %.1f MB\n", (unsigned long long)a.hash(), s.size() / 1048576.0);
}

// Goes there, dealing with whatever stands in the road on the way.
static DeedResult journey(Region& r, int to) {
  DeedResult go = r.travel(to); for (int k = 0; k < 12 && r.playerTown() != to; ++k) { if (!r.facingText().empty()) { CHECK(!go.ok && !go.text.empty()); r.face(k % 2 ? Stance::Feed : Stance::Run); } else go = r.travel(to); } return {r.playerTown() == to, go.text};
}

static void carried() {  // word of what the player did reaches places they have never been
  Region r = region(4); r.addPlayer(3, "Ryn", "Ashford"); r.advance(3 * kDay + hm(12)); int done = 0;
  for (Id i = 0; i < 200 && done < 6; ++i) { const Person& p = r.town(3).people()[(size_t)i]; if (!p.alive || !p.inTown || p.visitor || r.town(3).age(p) < 20 || !r.at(3).deed(Deed::Threaten, i).ok) continue; ++done; r.sync(); }
  CHECK(done >= 4); wholeRegion(r); int first = -1, places = 0, people = 0;
  for (int d = 1; d <= 25; ++d) { r.advance(kDay); places = people = 0; for (int t = 0; t < r.size(); ++t) { if (t == 3) continue; int n = 0; const Id me = r.town(t).player(); if (me >= 0) for (const Person& p : r.town(t).people()) if (p.alive && p.inTown && !p.visitor) { bool k = false; for (const Memory& m : p.memories) { const Event* e = r.town(t).findEvent(m.event); k |= m.blamed == me && e && e->origin == 3; } n += k; } places += n > 0; people += n; } if (first < 0 && places) first = d; }
  CHECK(places >= 2, "only %d places heard", places); printf("threats in one town: heard elsewhere after %d days, by %d people in %d other places after 25\n", first, people, places);
  const int to = r.roads()[0].a == 3 ? r.roads()[0].b : r.roads()[0].a; const Minute before = r.now(); DeedResult go = journey(r, to); CHECK(go.ok, "%s", go.text.c_str()); CHECK(r.playerTown() == to && r.now() > before); wholeRegion(r); CHECK(!r.travel(to).ok);
  const Id me = r.town(to).player(); CHECK(r.town(to).people()[(size_t)me].inTown); CHECK(journey(r, 3).ok); wholeRegion(r); CHECK(r.town(3).households()[(size_t)r.town(3).people()[(size_t)r.town(3).player()].household].coin > 0);
}

static void roads() {  // cutting a village off stops its trade and its visitors
  Region a = region(5); a.advance(25 * kDay); std::vector<uint8_t> s = a.save(); Region b; CHECK(b.load(s)); const int v = 6; for (size_t i = 0; i < b.roads().size(); ++i) if (b.roads()[i].a == v || b.roads()[i].b == v) b.closeRoad((int)i, 80);
  a.advance(40 * kDay); b.advance(40 * kDay); wholeRegion(b); auto into = [&](const Region& r) { float q = 0; for (int f = 0; f < r.size(); ++f) for (int g = 0; g < kGoods; ++g) q += r.traded(f, v, (Good)g); return q; };
  CHECK(into(a) > 5, "%f", into(a)); CHECK(into(b) < into(a) * 0.05f, "%f against %f", into(b), into(a)); CHECK(b.minutesBetween(0, v) < 0); printf("goods into %s in a week: %.0f with roads, %.1f cut off\n", a.town(v).name().c_str(), into(a), into(b));
  b.advance(45 * kDay); CHECK(b.minutesBetween(0, v) > 0); wholeRegion(b);
}

// The centuries before play have to hold together: nobody acts before birth or after death,
// every cause comes first, and everyone alive descends from somebody plausible.
static void past() {
  for (uint64_t seed = 1; seed <= 7; ++seed) {
    Region r = region(seed); const History& h = r.history(); auto F = [&](int32_t i) -> const Figure& { return h.figures[(size_t)i]; };
    CHECK(h.events.size() > 90 && h.events.size() < 500, "seed %d: %zu events", (int)seed, h.events.size()); int last = 0, great = 0, caused = 0; std::set<int> kinds;
    for (const Past& e : h.events) {
      CHECK(e.year >= last && e.year >= h.from && e.year <= h.to, "year %d after %d", e.year, last); last = e.year; great += e.weight == 3; kinds.insert((int)e.kind);
      if (e.cause >= 0) { ++caused; CHECK(e.cause < e.id && h.events[(size_t)e.cause].year <= e.year); }
      for (int32_t f : {e.who, e.foe}) if (f >= 0) CHECK(F(f).born < e.year, "%s acts in %d", h.nameOf(f).c_str(), e.year);
      if (e.who >= 0 && e.kind != PastKind::RoadMade && e.kind != PastKind::Built) CHECK(F(e.who).died == 0 || F(e.who).died >= e.year, "seed %d: dead in %d, %d: %s", (int)seed, F(e.who).died, e.year, h.tell(e).c_str());
      if (e.kind == PastKind::Murder || e.kind == PastKind::Duel) CHECK(F(e.foe).died == e.year && F(e.who).house != F(e.foe).house);
      if (e.kind == PastKind::Founded) CHECK(h.places[(size_t)e.place].founded == e.year, "%s", h.places[(size_t)e.place].name.c_str());
      const std::string s = h.tell(e); CHECK(s.size() > 12 && s.find("  ") == std::string::npos && s.find("omebody") == std::string::npos, "%s", s.c_str());
    }
    CHECK(great >= 10 && caused >= 30 && kinds.size() > 14, "seed %d: %d great, %d caused, %zu kinds", (int)seed, great, caused, kinds.size());
    for (const Figure& f : h.figures) {
      CHECK(f.died == 0 || (f.died >= f.born && f.died - f.born < 112), "%s lived from %d to %d", f.given.c_str(), f.born, f.died);
      for (int32_t p : {f.mother, f.father}) if (p >= 0) { const int a = f.born - F(p).born; CHECK(a >= 17 && a < 85, "seed %d: a parent of %d", (int)seed, a); CHECK(F(p).died == 0 || F(p).died + 1 >= f.born, "seed %d: born %d, parent died %d", (int)seed, f.born, F(p).died); }
    }
    for (int i = 0; i < r.size(); ++i) CHECK(h.places[(size_t)i].founded > 0 && h.places[(size_t)i].lost == 0 && h.places[(size_t)i].name == r.town(i).name());
    for (size_t i = (size_t)r.size(); i < h.places.size(); ++i) CHECK(h.places[i].founded == 0 || h.places[i].lost > h.places[i].founded, "%s", h.places[i].name.c_str());
    for (const Mark& m : h.marks) CHECK(m.event >= 0 && r.map().at(m.x, m.y) != Land::Sea && r.map().at(m.x, m.y) != Land::River);
    int rooted = 0, all = 0, shared = 0, n[2] = {}, murders = 0, argued = 0; double warm[2] = {};
    for (int i = 0; i < r.size(); ++i) {
      const Town& t = r.town(i);
      for (const Person& p : t.people()) {
        if (!p.inTown || !p.alive) continue;
        if (!bretonnian(p.folk)) continue;  // other peoples keep their own chronicles
        ++all; int old = 0; for (int32_t f : t.ancestors(p)) old += f >= 0;
        rooted += old > 0; if (p.forebear >= 0) { const Figure& f = F(p.forebear); const int a = p.birthDay / kDaysPerYear - f.born; CHECK(a >= 18 && a <= 57, "a parent of %d", a); CHECK(f.died > 0 && f.died <= h.to && f.died >= p.birthDay / kDaysPerYear - 1, "%d, born %d", f.died, p.birthDay / kDaysPerYear); }
        if (p.partner >= 0 && p.forebear >= 0) shared += h.siblings(p.forebear, t.people()[(size_t)p.partner].forebear);
        for (const Rel& q : p.rels) { const Person& o = t.people()[(size_t)q.other]; if (o.household == p.household) continue; const int k = h.grudge(p.house, o.house) > 50; warm[k] += q.affection; ++n[k]; }
      }
    }
    CHECK(rooted > all * 95 / 100, "%d of %d", rooted, all); CHECK(shared == 0, "%d couples are brother and sister", shared);
    CHECK(n[1] < 20 || warm[1] / n[1] < warm[0] / n[0] - 12, "feuds change nothing: %.1f and %.1f", warm[1] / std::max(1, n[1]), warm[0] / std::max(1, n[0]));
    for (const Past& e : h.events) if (e.kind == PastKind::Murder) { Teller a, b; a.house = e.house; b.house = e.rival; ++murders; argued += h.tell(e, &a) != h.tell(e, &b); }
    CHECK(argued == murders);
    if (seed == 1) {
      r.addPlayer(0, "Ryn", "Ashford"); const Town& t = r.town(0);
      for (Id p = 0; p < 200; ++p) { const Person& q = t.people()[(size_t)p]; if (!q.alive || t.age(q) < 6) continue; std::set<std::string> told; const int k = t.storiesKnown(q); for (int i = 0; i < k; ++i) told.insert(t.say(p, Topic::Past, i)); CHECK((int)told.size() == k, "%zu of %d", told.size(), k); }
    }
  }
}

// An old queen dies, and it ends differently in different worlds. Soldiers are real people who
// leave an empty chair, and come home to it or do not.
static void crownIn(uint64_t from, uint64_t to) {
  std::map<int, int> ends; int away = 0, dead = 0, home = 0;
  for (uint64_t seed = from; seed <= to; ++seed) {
    RegionConfig c; c.seed = seed; c.towns = 3; c.villages = 1; Region r(c); const Strife& w = r.strife(); CHECK(w.words.size() >= 5 && w.reign == Reign::Dying && w.heat > 50); int split = 0, homes = 0, adults = 0, strong = 0;
    for (int i = 0; i < r.size(); ++i) { const Town& t = r.town(i); for (const Person& p : t.people()) if (!p.player && p.alive && !p.visitor && (p.inTown || p.away) && t.age(p) >= 16) { ++adults; strong += std::abs((int)p.crown) > 30; CHECK(p.crown || p.elven || p.concord); } for (const Household& h : t.households()) { int lo = 0, hi = 0; for (Id m : h.members) { lo = std::min<int>(lo, t.people()[(size_t)m].elven); hi = std::max<int>(hi, t.people()[(size_t)m].elven); } homes += h.members.size() > 1; split += lo < -20 && hi > 20; } CHECK(t.strifeTalk(t.people()[5]).size() > 20); }
    CHECK(strong > adults / 5 && split > homes / 25, "%d of %d care, %d of %d homes are split", strong, adults, split, homes);
    r.addPlayer(0, "Ryn", "Ashford"); const float heat = w.heat; const DeedResult said = r.speakFor(Cause::Peace); CHECK(said.ok && w.heat <= heat && !r.speakFor(Cause::Peace).ok, "%s", said.text.c_str()); const float arms = w.arms[1]; CHECK(r.fund(Cause::Ysmere, 40).ok && w.arms[1] > arms && !r.fund(Cause::Peace, 5).ok && !r.fund(Cause::Ysmere, 1 << 20).ok);
    Reign was = w.reign; size_t most = 0; std::set<int32_t> went; bool loaded = false; int days = 0;
    for (; days < 640 && w.reign != Reign::Settled; days += 5) {
      r.advance(5 * kDay); CHECK(w.reign >= was); was = w.reign; most = std::max(most, w.gone.size());
      for (const Soldier& s : w.gone) { const Person& p = r.town(s.town).people()[(size_t)s.who]; went.insert(p.soul); if (p.alive) CHECK(p.away && !p.inTown, "%s is in two places", p.given.c_str()); }
      if (!loaded && w.gone.size() > 1) { loaded = true; Region q; CHECK(q.load(r.save()) && q.hash() == r.hash()); q.advance(10 * kDay); Region z; CHECK(z.load(r.save())); z.advance(10 * kDay); CHECK(q.hash() == z.hash()); }
    }
    for (int k = 0; k < 400; k += 20) { if (w.reign == Reign::Settled) break; r.advance(20 * kDay); days += 20; }
    CHECK(w.reign == Reign::Settled, "seed %d: no end to it", (int)seed); CHECK(w.gone.empty() && w.heir >= 0); wholeRegion(r); CHECK(!r.speakFor(Cause::Peace).ok); ++ends[(int)w.ending * 2 + w.heir]; away += (int)went.size(); dead += w.dead; home += w.home;
    for (int i = 0; i < r.size(); ++i) for (const Person& p : r.town(i).people()) if (went.count(p.soul) && p.alive && !p.visitor && p.livesIn == i) CHECK(!p.away || p.act.why != Why::Soldiering, "%s never came home", p.given.c_str());
    printf("seed %d, %d days: %s\n", (int)seed, days, w.words.back().text.c_str()); if (seed == from) for (const Word& q : w.words) printf("    day %d: %s\n", q.day - w.words[0].day, q.text.c_str());
    r.advance(10 * kDay); wholeRegion(r);
  }
  CHECK(ends.size() > 1, "it always ends the same way"); CHECK(away > 5 && home + dead > 0); printf("%d went for soldiers, %d died, %d came home\n", away, dead, home);
}
static void crown_a() { crownIn(1, 3); }
static void crown_b() { crownIn(6, 8); }

// The world is the one in the lore workbook: its places, its year, its gods and its old stories.
static void believing() {
  for (uint64_t seed = 1; seed <= 6; ++seed) {
    Region r = region(seed); const History& h = r.history(); CHECK(r.name() == lore::kRegion && r.town(0).name() == lore::kCity && dateOf(r.now()).year == lore::kYear);
    for (int i = 0; i < lore::kTowns; ++i) CHECK(r.town(i + 1).name() == lore::kTown[i].name && r.town(i + 1).kind() == SiteKind::Town);
    std::set<std::string> names; for (int i = 0; i < r.size(); ++i) CHECK(names.insert(r.town(i).name()).second, "two places called %s", r.town(i).name().c_str());
    CHECK(h.from == 1 && h.to == lore::kYear); int gates = 0, freed = 0, spires = 0; for (const Past& e : h.events) { gates += e.kind == PastKind::Gate; freed += e.kind == PastKind::Freed && e.year == 168; }
    for (const Landmark& m : r.landmarks()) if (m.kind == LandmarkKind::Spire) { ++spires; CHECK(m.town == 0 && m.reach == 2 && m.name == lore::kSpire && r.map().at(m.x, m.y) != Land::Sea); }
    CHECK(gates == 1 && freed == 1 && spires == 1, "seed %d: %d gates, %d freed, %d spires", (int)seed, gates, freed, spires);
    std::vector<int> with(lore::kGods, 0); int adults = 0, tithers = 0;
    for (int i = 0; i < r.size(); ++i) { const Town& t = r.town(i); for (Id p = 0; p < (Id)t.people().size(); ++p) { const Person& q = t.people()[(size_t)p]; CHECK(q.god < lore::kGods && !lore::isDevil(t.shownGod(q))); if (t.age(q) < 16) { CHECK(!lore::isDevil(q.god)); continue; } ++adults; ++with[q.god]; tithers += lore::isDevil(q.god);
      const std::string plain = t.faithTalk(q, false), told = t.faithTalk(q, true); CHECK(plain.size() > 20 && plain.find("  ") == std::string::npos); if (lore::isDevil(q.god)) CHECK(told != plain && told.find(lore::godName(q.god)) != std::string::npos); else CHECK(told == plain); } }
    for (int g = 0; g < lore::kPairs; ++g) CHECK(with[(size_t)g] > adults / 60, "only %d of %d pray to %s", with[(size_t)g], adults, lore::godName(g)); CHECK(tithers > 5 && tithers < adults / 12, "%d of %d", tithers, adults);
    if (seed == 1) { printf("%d adults, %d of them quietly pray to a Devil:", adults, tithers); for (int g = 0; g < lore::kPairs; ++g) printf(" %s %d", lore::godName(g), with[(size_t)g]); printf("\n");
      for (const Past& e : h.events) if (e.kind == PastKind::Gate || e.kind == PastKind::Freed || (e.kind == PastKind::Founded && e.place == 0)) { Teller a; a.house = e.house; Teller b; b.house = 1; b.born = 190; Teller c = b; c.child = true; printf("%d %s\n    %s\n    %s\n    %s\n", e.year, h.tell(e).c_str(), h.tell(e, &a).c_str(), h.tell(e, &b).c_str(), h.tell(e, &c).c_str()); } }
  }
  Region r = region(3); r.advance(40 * kDay); int lamps = 0; for (int i = 0; i < r.size(); ++i) for (const Event& e : r.town(i).events()) if (e.kind == Ev::LampCarried) { ++lamps; CHECK(e.amount >= 0 && e.amount < lore::kPairs); const bool ours = cultureOf(r.town(i).people()[(size_t)e.a].folk) == Culture::Bretonnia; CHECK((r.town(i).describe(e).find("lamp") != std::string::npos) == ours && !r.town(i).describe(e).empty()); } CHECK(lamps > 3, "%d", lamps);
}

// Every people ages at its own pace, marries whom it likes, and has the children the lore says it has.
static void peoples() {
  for (int f = 0; f < (int)Folk::Count; ++f) { int last = -1; for (int y = 0; y < 95; ++y) { const int days = daysLivedAt((Folk)f, y); CHECK(bodyAge((Folk)f, days) == y && days > last, "%s at %d is %d", folkInfo((Folk)f).one, y, bodyAge((Folk)f, days)); last = days; } }
  Rng g(4); std::set<Folk> both; for (int i = 0; i < 60; ++i) { CHECK(childFolk(Folk::WoodElf, Folk::Human, g) == Folk::HalfElf && childFolk(Folk::Human, Folk::Orc, g) == Folk::HalfOrc && childFolk(Folk::Gnome, Folk::Gnome, g) == Folk::Gnome); both.insert(childFolk(Folk::Dwarf, Folk::Halfling, g)); } CHECK(both.size() == 2);
  CHECK(orcName("Mogsdaughter", false) == "Mogson" && orcName("Mogson", true) == "Mogsdaughter" && orcName("Mogson", false) == "Mogson");
  auto fits = [](const Town& t, const char* when) {
    int mixed = 0; for (const Person& p : t.people()) { if (p.player) continue; CHECK(p.folk < Folk::Count && !p.given.empty() && !p.family.empty());
      if (p.folk == Folk::Orc) CHECK(orcName(p.family, p.female) == p.family, "%s", p.family.c_str()); if (p.mother < 0 || p.father < 0) continue;
      const Folk m = t.people()[(size_t)p.mother].folk, d = t.people()[(size_t)p.father].folk; bool could = false; Rng r(9); for (int i = 0; i < 20; ++i) could = could || childFolk(m, d, r) == p.folk; CHECK(could, "%s %s: %s from %s and %s", when, t.fullName(p.id).c_str(), folkInfo(p.folk).one, folkInfo(m).one, folkInfo(d).one); mixed += m != d && !(bretonnian(m) && bretonnian(d)); }
    return mixed; };
  for (uint64_t seed = 1; seed <= 4; ++seed) {
    Region r = region(seed); int n = 0, of[(size_t)Folk::Count] = {}, mixed = 0, elders = 0;
    for (int i = 0; i < r.size(); ++i) { const Town& t = r.town(i); mixed += fits(t, "at first"); for (const Person& p : t.people()) if (p.alive && p.inTown && !p.visitor) { ++n; ++of[(size_t)p.folk]; elders += t.trueAge(p) > lore::kYear; CHECK(t.age(p) < 90 && t.trueAge(p) < 1100); const std::string s = t.folkTalk(p); CHECK(s.size() > 15 && s.find("  ") == std::string::npos && s.find('%') == std::string::npos, "%s", s.c_str()); } }
    for (int f = 0; f < (int)Folk::Count; ++f) CHECK(of[f] > 0, "seed %d has no %s", (int)seed, folkInfo((Folk)f).many); CHECK(of[0] + of[1] > n * 6 / 10 && of[0] + of[1] < n * 9 / 10 && of[1] > n / 5 && mixed > 5 && elders > 10, "%d humans, %d half-elves of %d, %d of mixed parents, %d elders", of[0], of[1], n, mixed, elders);
  }
  Region r = region(3); r.addPlayer(0, "Ryn", "Quill"); r.setPlayerFolk(Folk::HighElf); const Town& c = r.town(0); CHECK(c.age(c.people()[(size_t)c.player()]) == 25 && c.trueAge(c.people()[(size_t)c.player()]) > 90); r.setPlayerFolk(Folk::Orc); CHECK(c.age(c.people()[(size_t)c.player()]) == 25);
  int born = 0; r.advance(300 * kDay); r.travel(1); const Town& there = r.town(1); CHECK(there.people()[(size_t)there.player()].folk == Folk::Orc);
  for (int i = 0; i < r.size(); ++i) { fits(r.town(i), "later"); for (const Person& p : r.town(i).people()) born += p.birthDay > r.town(i).today() - 300; } CHECK(born > 3, "%d born", born);
  Region q; CHECK(q.load(r.save()) && q.hash() == r.hash()); for (size_t i = 0; i < c.people().size(); ++i) CHECK(q.town(0).people()[i].folk == c.people()[i].folk);
}

// Powers act only through living members, money does not appear from nowhere, and the player
// can join, serve, rise, lead, betray and leave.
static void power() {
  for (uint64_t seed : {2, 7}) {
    Region r = region(seed); const Powers& w = r.powers(); const size_t n = w.list.size(); CHECK(n == 7);
    std::set<int> plots; int32_t last = 0; size_t most = 0; std::vector<uint8_t> mid;
    auto coins = [&]() { double c = 0; for (const Power& p : w.list) c += p.coin; for (int i = 0; i < r.size(); ++i) { const Town& t = r.town(i); c += t.treasury(); for (const Household& h : t.households()) c += h.coin; for (const Business& b : t.businesses()) c += b.coin; } return c; };
    double before = coins(), purse = 0;
    for (int d = 0; d < 230; ++d) {
      r.advance(kDay); for (const Scheme& s : w.schemes) if (s.id > last) { last = s.id; plots.insert((int)s.plot); } most = std::max(most, w.schemes.size());
      if (d % 23) continue;
      for (size_t f = 0; f < n; ++f) {
        const Power& p = w.list[f]; if (!p.standing) continue; CHECK(p.coin >= -1 && p.coin < 20000, "%s has %.0f", p.name.c_str(), p.coin); int seen = 0, leads = 0;
        for (int i = 0; i < r.size(); ++i) { CHECK(p.hold[(size_t)i] >= 0 && p.hold[(size_t)i] <= 100); CHECK(std::fabs(r.town(i).opinion((int)f)) <= 100); for (const Person& q : r.town(i).people()) if (q.alive && !q.player && q.faction == (int)f && ((q.inTown && !q.visitor) || q.away)) { ++seen; leads += q.rank == Leader; CHECK(r.town(i).age(q) >= 18, "a member of %d", r.town(i).age(q)); } }
        CHECK(seen >= 1 && leads <= 1, "%s: %d members, %d leaders", p.name.c_str(), seen, leads);
        for (size_t o = 0; o < n; ++o) if (o != f && w.list[o].standing) CHECK(std::fabs(p.stance[o] - w.list[o].stance[f]) < 0.01f);
      }
      for (int i = 0; i < r.size(); ++i) { double sum = 0; for (const Power& p : w.list) sum += p.hold[(size_t)i]; CHECK(sum <= 101, "%.1f", sum); }
      if (d == 115) mid = r.save();
    }
    CHECK(plots.size() >= 9, "only %zu kinds of plot", plots.size()); CHECK(most <= 14); for (const Power& p : w.list) purse += p.coin;
    // A new region grows richer for its first year and then levels off, powers or no powers, so what powers hold is judged against it.
    CHECK(purse < coins() * 0.05, "powers hold %.0f", purse); CHECK(coins() < before * 2.4 && coins() > before * 0.4, "%.0f from %.0f", coins(), before);
    std::set<int> rulers; for (int16_t f : w.ruler) if (f >= 0) rulers.insert(f); CHECK(rulers.size() >= 2, "one power has everything");
    for (const Deedlog& l : w.log) CHECK(l.text.size() > 8 && l.text.find("nobody ") == std::string::npos && l.text.find("  ") == std::string::npos, "%s", l.text.c_str());
    Region q; CHECK(q.load(mid)); q.advance((230 - 116) * kDay); CHECK(q.hash() == r.hash(), "a loaded region went its own way");
    // What people say depends on who they are.
    std::set<std::string> said; int kinds = 0; for (const Person& p : r.town(0).people()) if (p.alive && p.inTown && !p.visitor && r.town(0).age(p) > 20 && kinds < 200) { ++kinds; const std::string s = r.town(0).say(p.id, Topic::Power); CHECK(s.size() > 8 && s.find("  ") == std::string::npos, "%s", s.c_str()); said.insert(s); if (p.faction == 6) CHECK(s.find("I run with") == std::string::npos, "an outlaw told a stranger"); }
    CHECK(said.size() > 9, "%zu answers", said.size());  // fewer when everybody likes whoever is in charge
  }
}

// A career in the workers' brotherhood, from stranger to leader, and then one spent selling secrets.
static void career() {
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); const Powers& w = r.powers(); const int f = 4; r.advance(9 * 60);
  auto find = [&]() { Id best = None; for (const Person& p : r.town(r.playerTown()).people()) if (p.alive && p.inTown && !p.visitor && p.faction == f && p.act.kind != Act::Sleep && p.jailUntilDay <= r.town(0).today()) { best = p.id; if (p.rank == Captain) break; } return best; };
  Id friendly = find(); CHECK(friendly >= 0); if (friendly < 0) return;
  CHECK(!r.order({Plot::Feast, 0, -1}).ok); CHECK(!r.askTask(friendly).ok);
  for (int i = 0; i < 40 && w.mine < 0; ++i) { if (i % 6 == 5) r.advance(kDay); if (r.town(0).people()[(size_t)friendly].act.kind == Act::Sleep) r.advance(8 * 60); r.at(0).deed(Deed::Compliment, friendly); r.at(0).talk(friendly, Topic::Family); r.sync(); r.askToJoin(friendly); }
  CHECK(w.mine == f, "never let in"); if (w.mine != f) return;
  int doneTasks = 0;
  for (int i = 0; i < 120 && w.rank < RightHand; ++i) {
    if (r.wilds().facing >= 0) r.face(Stance::Hide);  // the road goes past a bear
    if (r.playerTown() != 0) r.travel(0);
    const int hour = (int)(r.now() % kDay) / 60; if (hour < 9 || hour > 17) r.advance(((33 - hour) % 24) * 60);
    if (w.task.kind == TaskKind::None) { const Id m = find(); if (m < 0) { r.advance(kDay); continue; } r.askTask(m); if (w.task.kind == TaskKind::None) { r.advance(300); continue; } CHECK(r.taskText().size() > 10); }
    const Task t = w.task; if (t.town != r.playerTown()) r.travel(t.town);
    Town& c = r.at(r.playerTown()); Id who = None; for (const Person& p : c.people()) if (p.soul == t.soul) who = p.id;
    if (t.kind == TaskKind::Message) c.talk(who, Topic::News); else if (t.kind == TaskKind::Give) c.deed(Deed::Gift, who, None, 5); else if (t.kind == TaskKind::Steal) c.deed(Deed::Steal, t.place); else c.deed(t.kind == TaskKind::Threaten ? Deed::Threaten : Deed::Chat, who);
    r.sync(); if (w.task.kind == TaskKind::None) ++doneTasks; else r.advance(180);
  }
  CHECK(w.rank == RightHand, "rank %d after %d tasks", (int)w.rank, doneTasks); CHECK(!r.order({Plot::Feast, 0, -1}).ok);
  // Nobody follows a stranger: win the members over before asking them to.
  int seat = 0, most = 0; for (int t = 0; t < r.size(); ++t) { int n = 0; for (const Person& p : r.town(t).people()) n += p.alive && p.inTown && !p.visitor && p.faction == f; if (n > most) { most = n; seat = t; } }
  for (int k = 0; k < 20 && r.playerTown() != seat; ++k) { if (r.wilds().facing >= 0) r.face(Stance::Hide); if (!r.travel(seat).ok && r.wilds().facing < 0) r.advance(5 * 60); }  // not in the dark, and not past a bear
  auto friends = [&]() { int n = 0; const Town& c = r.town(seat); for (const Person& p : c.people()) if (p.alive && !p.player && p.faction == f) for (const Rel& k : p.rels) n += k.other == c.player() && k.affection > 8; return n; };
  const int before = friends();
  for (int d = 0; d < 12; ++d) {
    const int hour = (int)(r.now() % kDay) / 60; r.advance(((33 - hour) % 24) * 60 + 60);
    for (Id i = 0; i < (Id)r.town(seat).people().size(); ++i) { const Person& p = r.town(seat).people()[(size_t)i]; if (p.alive && p.inTown && !p.visitor && !p.player && p.faction == f && p.act.kind != Act::Sleep) { r.at(seat).deed(Deed::Compliment, i); r.at(seat).talk(i, Topic::Family); } }
    r.sync();
  }
  CHECK(friends() > before + 4, "%d friends, then %d", before, friends()); CHECK(w.rank == RightHand);
  std::vector<uint8_t> save = r.save(); bool led = false, sold = false, caught = false;
  for (int k = 0; k < 12 && !led; ++k) { Region q; CHECK(q.load(save)); q.advance(k * kDay); q.challenge(); led = q.powers().rank == Leader; if (!led) { CHECK(q.powers().mine < 0 || q.powers().rank == RightHand); continue; }
    const Powers& v = q.powers(); CHECK(v.list[(size_t)f].lead == kPlayerSoul); const float had = v.list[(size_t)f].coin; int given = 0;
    for (int p = 1; p < kPlots; ++p) for (int foe : {-1, 0, 3}) { const Order o{(Plot)p, 0, foe}; const std::string no = q.chance(o); const DeedResult d = q.order(o); CHECK(no.empty() || !d.ok); CHECK(!d.text.empty()); given += d.ok; }
    CHECK(given >= 1 && given <= 3, "%d orders", given); CHECK(v.list[(size_t)f].coin <= had); q.advance(10 * kDay); CHECK(v.rank == Leader || v.mine < 0); Region z; CHECK(z.load(q.save())); CHECK(z.hash() == q.hash()); q.leavePower(); CHECK(q.powers().mine < 0 && q.powers().list[(size_t)f].lead != kPlayerSoul); q.advance(8 * kDay); }
  CHECK(led, "never won the lead");
  for (int k = 0; k < 40 && !(sold && caught); ++k) { r.advance(kDay); if (w.mine < 0) break; for (const Scheme& s : w.schemes) if (s.by == f && !s.betrayed) { const float had = r.town(r.playerTown()).households()[(size_t)r.town(r.playerTown()).people()[(size_t)r.town(r.playerTown()).player()].household].coin; const DeedResult d = r.betray(s.id); CHECK(d.ok && !d.text.empty()); sold = true; caught = w.mine < 0; CHECK(r.town(r.playerTown()).households()[(size_t)r.town(r.playerTown()).people()[(size_t)r.town(r.playerTown()).player()].household].coin >= had); break; } }
  CHECK(sold);
}

// Nobody has to climb over a shelf to get out of a room.
static void doorways() {
  for (uint64_t seed : {1, 7}) { TownConfig c; c.seed = seed; c.population = 420; const Town t(c); int doors = 0, bad = 0, pieces = 0;
    for (const Place& p : t.places()) { pieces += (int)p.furniture.size(); const bool ns = p.facing == 0 || p.facing == 2; for (const Door& d : p.doors) { ++doors; const float deep = d.a < 0 || d.b < 0 ? 1.55f : 0.8f, a = ns ? 0.3f : deep, b = ns ? deep : 0.3f; for (const Furn& f : p.furniture) if (p.rooms[(size_t)f.room].floor == d.floor && f.x < d.x + a && f.x + f.w > d.x - a && f.y < d.y + b && f.y + f.h > d.y - b) { ++bad; break; } } }
    CHECK(doors > 300 && bad == 0, "%d of %d doors blocked", bad, doors); CHECK(pieces > doors, "%d pieces", pieces); }
}

// Animals live, eat and breed without dying out or overrunning the place, and what they do to people leaves traces.
static void wilds() {
  std::set<int> seen; int peopleKilled = 0;
  for (uint64_t seed : {5, 7}) {
    Region r = region(seed); const Wilds& w = r.wilds(); std::vector<uint8_t> mid; int days = 200;
    auto count = [&](Beast k) { int c = 0; for (const Band& b : w.bands) if (b.kind == k) c += b.count; return c; };
    CHECK(count(Beast::Deer) > 300 && count(Beast::Wolf) > 20);
    for (int d = 0; d < days; ++d) {
      r.advance(kDay); if (d == 90) mid = r.save(); if (d % 5) continue;
      for (const Band& b : w.bands) { CHECK(b.count > 0 && b.count < 80, "%d %s", b.count, beastName(b.kind, true)); CHECK(b.fed >= 0 && b.fed <= 100); const Land l = r.map().at((int)b.x, (int)b.y); if (b.kind != Beast::Gryphon && b.kind != Beast::Wyrm) CHECK(l != Land::Sea, "%s in the sea", beastName(b.kind, true)); }
      for (const Hunt& h : w.hunts) for (Id i : h.party) { const Person& p = r.town(h.town).people()[(size_t)i]; CHECK(p.away && !p.inTown && r.town(h.town).age(p) >= 18, "a hunter who never left"); }
      for (int i = 0; i < r.size(); ++i) for (const Person& p : r.town(i).people()) if (p.away && p.alive) { bool out = false; for (const Journey& j : r.journeys()) if (j.from == i) for (Id q : j.party) out |= q == p.id; for (const Hunt& h : w.hunts) if (h.town == i) for (Id q : h.party) out |= q == p.id; for (const Lost& l : w.lost) out |= l.town == i && l.who == p.id; for (const Soldier& s : r.strife().gone) out |= s.town == i && s.who == p.id; for (const Venture& v : r.depths().ventures) if (v.town == i) for (Id q : v.party) out |= q == p.id; for (const Missing& l : r.depths().missing) out |= l.town == i && l.who == p.id; for (const Exile& x : r.magic().exiles) out |= x.town == i && x.soul == p.soul; CHECK(out, "%s is nowhere", r.town(i).fullName(p.id).c_str()); }
    }
    for (int i = 0; i < r.size(); ++i) for (const Event& e : r.town(i).events()) if (e.kind >= Ev::Mauled && e.kind <= Ev::Slain) { seen.insert((int)e.kind); const std::string s = r.town(i).describe(e); CHECK(s.size() > 12 && s.find("omeone") == std::string::npos && s.find("  ") == std::string::npos, "%s", s.c_str()); }
    peopleKilled += w.killed; CHECK(w.killed < 14, "%d people killed", w.killed); CHECK(count(Beast::Deer) > 90 && count(Beast::Deer) < 2500, "%d deer", count(Beast::Deer)); CHECK(count(Beast::Wolf) > 8 && count(Beast::Wolf) < 150); CHECK(count(Beast::Hare) > 50); CHECK(w.eaten > 100 && w.taken > 50);
    Region q; CHECK(q.load(mid)); q.advance((days - 91) * kDay); CHECK(q.hash() == r.hash(), "a loaded region went its own way");
    std::set<std::string> said; for (const Person& p : r.town(0).people()) if (p.alive && p.inTown && p.id < 260) { const std::string s = r.town(0).say(p.id, Topic::Wilds); CHECK(s.size() > 5 && s.find("  ") == std::string::npos, "%s", s.c_str()); said.insert(s); } CHECK(said.size() > 7, "%zu answers", said.size());
  }
  CHECK(seen.size() >= 5, "%zu kinds of trouble", seen.size());
}

// The player goes hunting, gets better at it, gets hurt, is paid for it, and meets things on the road.
static void hunter() {
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); const Wilds& w = r.wilds(); r.advance(8 * 60); int won = 0, lost = 0, met = 0, through = 0, turned = 0; std::set<int> ways;
  CHECK(!r.hunt(-5, Way::Stalk, 0).ok); CHECK(r.facingText().empty()); CHECK(!r.face(Stance::Run).ok); const float craft = w.craft;
  auto me = [&]() -> const Person& { const Town& t = r.town(r.playerTown()); return t.people()[(size_t)t.player()]; };
  for (int k = 0; k < 40; ++k) {
    int best = -1, mins = 1 << 20; const bool brave = k % 8 == 7; for (const Band& b : w.bands) if (dangerous(b.kind) == brave) { const int m = r.huntMinutes(b.id, Way::Stalk); if (m < mins) { mins = m; best = b.id; } } if (best < 0) continue;
    const float p = r.odds(best, Way::Stalk, 0); CHECK(p > 0 && p < 1); CHECK(r.odds(best, Way::Stalk, 3) >= p); const Minute t0 = r.now(); const int taken = w.taken; const DeedResult d = r.hunt(best, (Way)(k % 3), brave ? 0 : k % 5 == 4 ? 1 : 0); CHECK(!d.text.empty());
    if (d.ok) { CHECK(r.now() - t0 >= 60); (w.taken > taken ? won : lost)++; } CHECK(me().inTown && !me().away && me().alive); if (me().injury > 0.4f) r.advance(8 * kDay); r.advance(10 * 60);
  }
  CHECK(won >= 5 && lost >= 3, "%d good hunts, %d bad", won, lost); CHECK(w.craft > craft + 5);
  Region z; CHECK(z.load(r.save())); CHECK(z.hash() == r.hash());
  for (int k = 0; k < 260 && (through < 3 || turned < 2); ++k) {
    const int from = r.playerTown(), to = (from + 1 + k % (r.size() - 1)) % r.size(); if (from == to || r.minutesBetween(from, to) < 0) continue;
    const DeedResult d = r.travel(to); if (w.facing < 0) { CHECK(d.ok && r.playerTown() == to); continue; }
    ++met; CHECK(!d.ok && d.text.size() > 20 && r.playerTown() == from); CHECK(!r.travel(to).ok); Region y; CHECK(y.load(r.save())); CHECK(y.facingText() == r.facingText());
    DeedResult f = r.face((Stance)(met % 4)); if (w.facing >= 0) f = r.face(Stance::Hide); ways.insert(met % 4); CHECK(w.facing < 0 && !f.text.empty()); if (f.ok) { ++through; CHECK(r.playerTown() == to); } else { ++turned; CHECK(r.playerTown() == from && me().injury > 0.1f); r.advance(12 * kDay); } CHECK(me().inTown);
  }
  CHECK(met >= 4 && through >= 1 && turned >= 1, "met %d, got past %d, turned back %d", met, through, turned);
}

static void yearOf(uint64_t seed) {
  Region r = region(seed); int start = 0; for (int i = 0; i < r.size(); ++i) start += r.town(i).stats().population; int moved = 0;
  for (int q = 0; q < 4; ++q) { for (int d = 0; d < 84; ++d) r.advance(kDay); wholeRegion(r); for (int i = 0; i < r.size(); ++i) { TownStats s = r.town(i).stats(); CHECK(s.avgFood > 45, "season %d: %s goes hungry, %f", q, r.town(i).name().c_str(), s.avgFood); CHECK(s.population > (i ? 45 : 600), "%s has %d people", r.town(i).name().c_str(), s.population); CHECK(s.avgMood > -40 && s.avgMood < 45, "%f", s.avgMood); } }
  int now = 0; for (int i = 0; i < r.size(); ++i) { now += r.town(i).stats().population; for (const Person& p : r.town(i).people()) moved += p.alive && p.inTown && !p.visitor && (p.soul >> 20) != i; } CHECK(now > start * 85 / 100 && now < start * 115 / 100, "%d people became %d", start, now); CHECK(moved > 10); printf("region %d after a year: %d people, was %d; %d of them moved between places\n", (int)seed, now, start, moved);
}
// The same numbers from GCC, clang, MSVC and WebAssembly. If a deliberate change to the
// simulation moves them, put the new ones here; if only one compiler disagrees, that is a bug.
// One life, lived the slow way: a room, a job, somebody, a house, children, a shop.
struct Lived {
  Region& r; int nights = 0, shifts = 0, evenings = 0, refused = 0;
  int T() const { return r.playerTown(); } Town& c() { return r.at(T()); } const Town& c() const { return r.town(T()); }
  const Person& me() const { return c().people()[(size_t)c().player()]; } float& coin() { return const_cast<float&>(c().households()[(size_t)me().household].coin); }
  void until(int minute) { r.sync(); r.advance(minutesUntil((int)(r.now() % kDay), minute)); }
  Id house(bool big) const { Id best = None; for (const Place& p : c().places()) if (p.kind == PlaceKind::House && p.household < 0 && p.usable() && (best < 0 || (c().homePrice(p.id) > c().homePrice(best)) == big)) best = p.id; return best; }
  bool job() { for (const Business& b : c().businesses()) if (b.open && b.owner >= 0 && !b.civic && b.owner != c().player()) { until(hm(11)); if (c().deed(Deed::AskWork, b.owner).ok) { r.sync(); return true; } } return false; }
  Id sweetheart() {  // somebody who could love them back
    std::vector<Id> who; for (const Person& p : c().people()) if (p.alive && p.inTown && !p.visitor && p.partner < 0 && c().age(p) >= 20 && std::abs(c().age(p) - c().age(me())) <= 6 && (me().female ? p.likesWomen : p.likesMen)) who.push_back(p.id);
    for (Id w : who) for (int d = 0; d < 26; ++d) { until(hm(18)); const DeedResult g = r.at(T()).deed(Deed::Gift, w, None, 2); if (!g.ok && d > 6) break; c().talk(w, Topic::Feelings); c().deed(Deed::Compliment, w); c().deed(Deed::Flirt, w); r.sync(); if (d > 8) { const DeedResult a = r.suit(Suit::AskOut, w); CHECK(!a.text.empty()); if (a.ok) return w; ++refused; if (a.text.find("Not like that") != std::string::npos) break; } }
    return None; }
  bool marry(Id w) { for (int d = 0; d < 90 && me().partner == w; ++d) { until(hm(18, 30)); if (r.suit(Suit::Evening, w).ok) ++evenings; if (d > 14 && r.suit(Suit::Propose, w).ok) break; } if (me().bond != Bond::Betrothed) return false; for (int d = 0; d < 16 && me().bond == Bond::Betrothed; ++d) r.advance(kDay); return me().bond == Bond::Married; }
};

static Region hamlet(uint64_t seed);
static Vec2 wildSpot(const Region& r, int skip = 0);
static int peopleIn(const Town& c);
static void everywhere() {
  Region r = region(5); r.addPlayer(2, "Ryn", "Ashford"); r.advance(20 * kDay); r.travel(0); r.advance(5 * kDay);
  TownConfig k; k.seed = 7; Town t(k); t.advance(kDaysPerYear * kDay);
  const unsigned long long a = r.hash(), b = t.hash(); CHECK(a == 5037166458640765027ULL && b == 7079424981346328503ULL, "region %lluULL town %lluULL", a, b);
  Rng g(5); for (int m = 0; m < (int)r.depths().delves.size(); ++m) {  // and the same for everything a player can do in the old places
    r.enter(m, 0, 4); const Depths& w = r.depths(); for (int q = 0; q < 50 && w.inside >= 0; ++q) { if (w.haunt >= 0 || w.band >= 0) { r.stand((Stance)(q % 4)); continue; } r.search(); const int n = (int)w.delves[(size_t)w.inside].halls.size(), at = g.below(n); for (int i = 0; i < 12; ++i) r.take(relicId(m, i)); r.force(at); r.step(g.below(n), q % 3 != 0); }
    for (int q = 0; q < 40 && w.inside >= 0; ++q) { r.stand(Stance::Fight); r.leaveDeep(); } r.advance(6 * kDay);
  }
  const unsigned long long c = r.hash(); CHECK(r.depths().inside < 0 && c == 7814476488615890417ULL, "old places %lluULL", c);
  Magic& m = const_cast<Magic&>(r.magic()); for (float& v : m.known) v = 45;  // and for everything they can do that nobody else can
  for (int q = 0; q < 90; ++q) { const int town = r.playerTown(), people = (int)r.town(town).people().size(); const School what = (School)(q % kSchools); m.strain = 0; r.cast(what, what == School::Dead ? m.haunts.empty() ? 0 : m.haunts[0].id : g.below(people)); r.learnFrom(g.below(people)); r.answerCharge((Plea)(q % 3)); if (q % 15 == 5) { r.advance(kDay); m.strain = 0; r.invent((School)(q % 3), School::Ward, "Ryn's Folly"); m.strain = 0; r.castSpell(0, g.below(people)); } if (q % 9 == 0) r.askBlessing(); if (q % 20 == 0) r.visitHermit(0, true); if (q % 30 == 29) r.travel((town + 1) % r.size()); r.advance(700); }
  const unsigned long long d = r.hash(); CHECK(d == 2566113621524670638ULL, "magic %lluULL", d);
  Lived l{r}; r.advance(9 * 60); l.coin() = 3000; bool roof = r.takeHome(l.house(true), true).ok; for (int t = 0; t < r.size() && !roof; ++t) { r.travel(t); l.until(hm(9)); l.coin() = 3000; roof = l.house(true) >= 0 && r.takeHome(l.house(true), true).ok; } l.job();  /* all those curses can leave a town with no wish to have them */ l.until(hm(9)); l.c().workShift(); l.c().adopt(); r.sync(); int asked = 0; for (Id i = 0, n = (Id)l.c().people().size(); i < n; ++i) if (const Person& p = l.c().people()[(size_t)i]; asked < 25 && p.alive && p.inTown && !p.player) { ++asked; l.until(hm(18)); l.c().deed(Deed::Flirt, p.id); r.suit(Suit::AskOut, p.id); }  // and for an ordinary life, and the one after it
  for (const Business& x : l.c().businesses()) if (l.c().buyShop(x.id).ok) break;
  r.sync(); const_cast<Life&>(r.life()).dying = 1; r.advance(12 * kDay); const unsigned long long e = r.hash(); CHECK(roof && r.life().line.size() == 1 && e == 3285804967959475969ULL, "a life %lluULL", e);
  // and for whatever they do with their hands
  { Region k = hamlet(9); k.addPlayer(0, "Ash", "Vale"); k.advance(9 * 60); Rng z(3); for (int i = 0; i < 260; ++i) { if (i % 12 == 0) { k.gather((Ground)z.below(4)); continue; } if (i % 9 == 0) { const Town& c = k.town(0); k.at(0).goTo((Id)z.below((int)c.places().size())); k.sync(); const std::vector<Offer> o = k.offers(); if (!o.empty()) k.buyStuff(o[(size_t)z.below((int)o.size())].stuff, 3); continue; }
      const std::vector<Thing>& l = k.craft().things; std::vector<int32_t> on; const int n = 1 + z.below(3); for (int q = 0; q < n; ++q) { const int at = z.below((int)l.size() + 1); on.push_back(at == (int)l.size() ? 0 : l[(size_t)at].id); } const Verb v = (Verb)z.below(kVerbs); const std::vector<Form>& f = shapesFor(v); const Form form = f.empty() ? Form::Raw : f[(size_t)z.below((int)f.size())]; const Heat heat = (Heat)z.below(3); k.make(v, on, form, heat); if (i % 7 == 0 && !l.empty()) { const int32_t id = l[(size_t)z.below((int)l.size())].id; const Id who = (Id)z.below(60); if (!k.giveThing(id, who).ok) k.useThing(id); } }
    k.advance(2 * kDay); const unsigned long long h = k.hash(); CHECK(k.craft().book.size() > 10 && h == 14506444098978598903ULL, "hands %lluULL, %zu worked out", h, k.craft().book.size()); }
  { Region k = hamlet(6); k.addPlayer(0, "Ryn", "Ashford"); k.advance(8 * 60); Town& c = k.at(0); const_cast<Household&>(c.households()[(size_t)c.people()[(size_t)c.player()].household]).coin = 2000; Id plot = None; for (const Place& p : c.places()) if (plot < 0 && p.kind == PlaceKind::House && !p.built && k.roomsAcross(p.id) >= 2) plot = p.id; Plan a; a.upper = {Chamber::Study}; a.walls = Stuff::Pine; k.buyPlot(plot); k.planHouse(plot, a); for (int i = 0; i < 3; ++i) k.haulStuff(plot, (Need)i); k.hireHands(plot, 6);
    for (int i = 0; i < 8; ++i) { k.buildShift(plot); k.buildShift(plot); k.advance(16 * 60); } const unsigned long long h = k.hash(); CHECK(k.homestead().houses.size() == 1 && k.homestead().houses[0].done && h == 1763685589040806695ULL, "a house %lluULL", h); }
  { Region k = hamlet(6); k.addPlayer(0, "Ryn", "Ashford"); k.advance(8 * 60); Town& c = k.at(0); const_cast<Household&>(c.households()[(size_t)c.people()[(size_t)c.player()].household]).coin = 900; const Vec2 at = wildSpot(k); const bool ok = k.found(at, "Newstead", k.livingsAt(at).back()).ok; for (int i = 0; i < 50; ++i) { k.lendHand(); if (i % 9 == 0) k.chest(20); if (i == 20) k.setLaw(0, 0, true, false); k.advance(20 * 60); } const unsigned long long h = k.hash(); CHECK(ok && peopleIn(k.town(k.size() - 1)) > 2 && h == 13993519565346408137ULL, "a settlement %lluULL", h); }
}
// Crimes are opened, tried and answered for, and what happens in the hall follows from who saw what.
static void courtYears(uint64_t seed) {
  Region r = region(seed); r.addPlayer(0, "Ryn", "Ashford"); int by[9] = {}, cold = 0, free = 0, big = 0;
  for (int d = 0; d < kDaysPerYear; ++d) { r.advance(kDay); big = std::max(big, (int)r.justice().list.size());
    for (const Case& k : r.justice().list) { const Town& t = r.town(k.town); CHECK(t.findEvent(k.event) != nullptr); CHECK(k.stage != CaseStage::Charged || (k.suspect >= 0 && k.trial >= r.now() / kDay - 1), "a trial nobody held"); if (k.stage == CaseStage::Closed && k.verdict == Verdict::Guilty && k.closed == r.now() / kDay && k.sentence == Sentence::Noose) CHECK(!t.people()[(size_t)k.suspect].alive); CHECK(k.wrong == (k.verdict == Verdict::Guilty && k.suspect != k.culprit)); CHECK(!r.caseText(k.id).empty()); } }
  const Justice& j = r.justice(); for (const Case& k : j.list) { by[(int)k.sentence] += k.verdict == Verdict::Guilty; cold += k.verdict == Verdict::Cold; free += k.verdict == Verdict::Innocent; }
  CHECK(j.tried > 5 && j.guilty > 2 && j.guilty <= j.tried, "%d tried", j.tried); printf("cases %d tried %d guilty %d wronged %d cold %d free %d | fine %d mend %d stocks %d labour %d prison %d blood %d exile %d noose %d\n", j.next - 1, j.tried, j.guilty, j.wronged, cold, free, by[1], by[2], by[3], by[4], by[5], by[6], by[7], by[8]);
  for (int i = 0; i < r.size(); ++i) invariants(r.town(i)); Region s; CHECK(s.load(r.save()) && s.hash() == r.hash()); s.advance(3 * kDay); r.advance(3 * kDay); CHECK(s.hash() == r.hash());
}
// What people do when a child comes, when they marry, and when there is a festival.
static void toFestival(Region& r, int hour) { Season s{}; for (int i = 0; i < 200; ++i) { r.sync(); const int d = r.festivalDays(&s); if (d == 0) break; r.advance(std::max(1, d) * kDay - (i ? 0 : static_cast<int>(r.now() % kDay))); } r.sync(); const int m = static_cast<int>(r.now() % kDay); if (m < hm(hour)) r.advance(hm(hour) - m); }
static void festival() {
  RegionConfig g; g.seed = 5; Region r(g); r.addPlayer(0, "Wren", "Ashdown"); r.advance(kDay); CHECK(!r.compete(Contest::Race).ok && r.festivalNow(0) == nullptr); toFestival(r, 16); CHECK(r.festivalNow(0) != nullptr);
  CHECK(!r.compete(Contest::Race).ok);  // it is four already
  const size_t before = r.customs().wins.size(); int said = 0; for (Contest k : {Contest::Bout, Contest::Dice, Contest::Story, Contest::Music}) { CHECK(r.contestRefusal(k).empty()); const DeedResult d = r.compete(k); CHECK(!d.text.empty()); said += d.text.find("of you.") != std::string::npos ? 1 : 0; CHECK(!r.contestRefusal(k).empty()); }
  CHECK(said == 4 && r.customs().wins.size() > before + 20 && r.customs().knack[static_cast<size_t>(Contest::Story)] > 0);
  std::set<int> won; for (const Win& w : r.customs().wins) { CHECK(w.field >= 2 && w.field <= 12 && !w.name.empty()); if (w.town == 0) won.insert(static_cast<int>(w.what)); } CHECK(won.size() >= 4);
  const std::vector<uint8_t> b = r.save(); Region q; CHECK(q.load(b)); CHECK(q.hash() == r.hash()); q.advance(3 * kDay); r.advance(3 * kDay); CHECK(q.hash() == r.hash()); CHECK(r.festivalNow(0) == nullptr);
  // An evening in the tavern.
  const auto evening = [&](int h) { r.sync(); r.advance(minutesUntil(static_cast<int>(r.now() % kDay), hm(h))); }; evening(12); CHECK(!r.perform(Contest::Story).ok); int heard = 0; for (int i = 0; i < 6; ++i) { evening(19); const DeedResult d = r.perform(i % 2 ? Contest::Music : Contest::Story); CHECK(!d.text.empty()); heard += d.ok ? 1 : 0; if (d.ok) CHECK(!r.perform(Contest::Story).ok); } CHECK(heard >= 4);
  int won_ = 0, lost = 0, caught = 0; for (int i = 0; i < 40; ++i) { evening(20); Town& c = r.at(0); const_cast<Household&>(c.households()[static_cast<size_t>(c.people()[static_cast<size_t>(c.player())].household)]).coin = 200; const DeedResult d = r.dice(5, i >= 20); if (d.text.find("double") != std::string::npos) ++caught; else if (d.ok) ++won_; else if (d.text.find("sweeps") != std::string::npos) ++lost; }
  CHECK(won_ > 3 && lost > 3 && caught > 1); CHECK(!r.dice(0, false).ok && !r.dice(5000, false).ok);
}
static void kindred() {
  RegionConfig g; g.seed = 9; Region r(g); r.addPlayer(0, "Wren", "Ashdown"); int named = 0, lamps = 0, went = 0, wed = 0, grown = 0, sworn = 0; std::vector<int32_t> last(static_cast<size_t>(r.size()), 0);
  for (int d = 0; d < 150; ++d) {
    r.sync(); r.advance(minutesUntil(static_cast<int>(r.now() % kDay), hm(9))); for (const Place& p : r.town(0).places()) lamps += r.town(0).windowLamp(p.id) ? 1 : 0;
    { Town& c = r.at(0); for (const Gathering& k : c.gatherings()) if (k.kind != GatherKind::Festival && k.b >= 0) for (Id i : {k.a, k.b}) for (const Rel& l : c.people()[static_cast<size_t>(i)].rels) if (l.other == c.player()) { Rel& w = const_cast<Rel&>(l); w.affection = 60; w.familiarity = 60; } if (d % 5 == 0) for (const Gathering& k : c.gatherings()) if (k.a >= 0 && k.a != c.player() && c.people()[static_cast<size_t>(k.a)].alive) { c.talk(k.a, Topic::Self); break; } r.sync(); }
    for (const Invite& v : r.invitations()) if (v.start - r.now() < hm(5) && v.kind != GatherKind::Festival) { const DeedResult a = r.attend(v.index); CHECK(!a.text.empty()); went += a.ok ? 1 : 0; break; }
    for (int t = 0; t < r.size(); ++t) for (const Event& e : r.town(t).events()) if (e.id > last[static_cast<size_t>(t)]) { last[static_cast<size_t>(t)] = e.id; if (e.origin >= 0) continue; const std::string s = r.town(t).describe(e); CHECK(!s.empty()); named += e.kind == Ev::Named; wed += e.kind == Ev::Wedding; grown += e.kind == Ev::LampCarried; sworn += e.kind == Ev::SwornKin; }
  }
  CHECK(named > 15 && lamps > 10 && went > 0 && wed > 3 && grown > 3 && sworn > 0);
  // Sworn kin are kin. Nobody swears it to a stranger.
  r.sync(); r.advance(minutesUntil(static_cast<int>(r.now() % kDay), hm(12))); Town& c = r.at(r.playerTown()); Id who = None; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.visitor && !p.player && c.age(p) > 20 && p.act.kind != Act::Sleep && p.act.kind != Act::Jail && (who < 0 || !c.findRel(p.id, c.player()))) who = p.id;
  CHECK(who >= 0); CHECK(!r.swearKin(who).ok); c.talk(who, Topic::Self); for (const Rel& l : c.people()[static_cast<size_t>(who)].rels) if (l.other == c.player()) { const_cast<Rel&>(l).affection = 85; const_cast<Rel&>(l).trust = 80; } const DeedResult yes = r.swearKin(who); CHECK(yes.ok); CHECK(r.customs().sworn(kPlayerSoul, c.people()[static_cast<size_t>(who)].soul)); CHECK(!r.swearKin(who).ok);
  for (const Person& p : c.people()) if (p.alive && p.id % 7 == 0) for (Topic t : {Topic::Customs, Topic::Greeting, Topic::Farewell}) CHECK(!c.say(p.id, t).empty());
  // A dwarf couple's ring sometimes cracks. Then they wait a year, and marry.
  int cracked = 0, married = 0; for (uint64_t s = 1; s < 60 && !married; ++s) { TownConfig k; k.seed = s; k.population = 90; Town t(k); t.advance(static_cast<int>(20 * kDay)); Id a = None; for (int w = 0; w < 30 && a < 0; ++w) { t.advance(3 * kDay); for (const Gathering& x : t.gatherings()) if (x.kind == GatherKind::Wedding) a = x.a; } if (a < 0) continue; const Id b = t.people()[static_cast<size_t>(a)].partner; if (b < 0) continue;
    const_cast<Person&>(t.people()[static_cast<size_t>(a)]).folk = Folk::Dwarf; const_cast<Person&>(t.people()[static_cast<size_t>(b)]).folk = Folk::Dwarf; t.advance(16 * kDay); bool line = false; for (const Event& e : t.events()) line = line || (e.kind == Ev::RingCracked && e.a == a); if (!line) continue; ++cracked; CHECK(t.people()[static_cast<size_t>(a)].bond != Bond::Married); t.advance((kDaysPerYear + 2) * kDay); married += t.people()[static_cast<size_t>(a)].bond == Bond::Married ? 1 : 0; }
  CHECK(cracked > 0 && married > 0);
}
// The Five Hands: who they are, what they are asked to do, and what happens to whoever joins, crosses or hunts them.
static void rich(Region& r, float coin) { Town& c = r.at(r.playerTown()); const_cast<Household&>(c.households()[static_cast<size_t>(c.people()[static_cast<size_t>(c.player())].household)]).coin = coin; }
static void toHour(Region& r, int h) { r.sync(); r.advance(minutesUntil(static_cast<int>(r.now() % kDay), hm(h))); }
static void underworld() {
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); const Guilds& w = r.guilds(); int by[kHands] = {}; std::set<int32_t> souls; for (const HandMember& m : w.members) { ++by[static_cast<int>(m.hand)]; CHECK(souls.insert(m.soul).second); } for (int h = 0; h < kHands; ++h) CHECK(by[h] > 0, "nobody in %s", handName(static_cast<Hand>(h)));
  CHECK(r.handPeople(Hand::Red).empty() && r.handPeople(Hand::Black).empty() && !r.handPeople(Hand::Gray).empty()); CHECK(!r.seekHand(Hand::Gray).ok); CHECK(!r.joinHand(r.town(0).player()).ok);
  std::set<int> kinds; int done = 0, failed = 0; std::map<int32_t, JobState> was;
  for (int d = 0; d < 200; ++d) { r.advance(kDay); for (const Job& j : w.jobs) { kinds.insert(static_cast<int>(j.kind)); CHECK(j.pay >= 0 && !r.jobText(j.id).empty()); CHECK(j.state == JobState::Open || j.state == JobState::Taken || j.pay == 0); if (was[j.id] != j.state) { done += j.state == JobState::Done; failed += j.state == JobState::Failed; } was[j.id] = j.state; if (j.state == JobState::Taken) CHECK(j.taker >= 0 && j.taker != j.target && j.taker != kPlayerSoul); if (j.kind == JobKind::Kill && j.target != kPlayerSoul) { const Town& c = r.town(j.town); for (const Person& p : c.people()) if (p.soul == j.target) CHECK(c.age(p) >= 18); } } }
  CHECK(kinds.size() == static_cast<size_t>(JobKind::Count), "%zu kinds", kinds.size()); CHECK(done > 60 && failed > 20, "%d done %d failed", done, failed); CHECK(w.killed < 12, "%d killed", w.killed); for (int i = 0; i < r.size(); ++i) invariants(r.town(i));
  Region s; CHECK(s.load(r.save()) && s.hash() == r.hash()); s.advance(5 * kDay); r.advance(5 * kDay); CHECK(s.hash() == r.hash());
  for (const Person& p : r.town(0).people()) if (p.alive && p.id % 5 == 0) CHECK(!r.town(0).say(p.id, Topic::Hands).empty());
}
static void contracts() {
  Region r = region(3); r.addPlayer(0, "Ryn", "Ashford"); Guilds& w = const_cast<Guilds&>(r.guilds()); int tried[8] = {}, well[8] = {}; for (int h = 0; h < kHands; ++h) { w.rank[h] = 2; w.standing[h] = 50; } Magic& m = const_cast<Magic&>(r.magic()); for (float& k : m.known) k = 90;
  for (int d = 0; d < 260; ++d) {
    toHour(r, d % 2 ? 18 : 10); if (r.playerTown() != 0) r.travel(0); rich(r, 900); const_cast<Life&>(r.life()).dying = 0; { Town& c = r.at(r.playerTown()); Person& me = const_cast<Person&>(c.people()[static_cast<size_t>(c.player())]); me.injury = 0; me.jailUntilDay = 0; } m.strain = 0; for (float& x : w.standing) x = std::max(x, 50.0f); for (uint8_t& x : w.rank) x = std::max<uint8_t>(x, 2);
    if (r.summons() >= 0) { const Case* k = r.justice().find(r.summons()); if (k->trial > r.now() / kDay) continue; toHour(r, 12); r.standTrial(Answer::Bribe); continue; }
    std::vector<int32_t> jobs = r.jobsHere(); int32_t pick = -1; for (int32_t id : jobs) { const Job& j = *w.find(id); if (j.kind != JobKind::Find && j.tried != r.now() / kDay && (pick < 0 || tried[static_cast<int>(j.kind)] < tried[static_cast<int>(w.find(pick)->kind)])) pick = id; } if (pick < 0) continue;
    if (w.find(pick)->state == JobState::Open) { if (w.find(pick)->due <= r.now() / kDay) continue; CHECK(r.takeJob(pick).ok || r.jobsHere().size() > 3); } if (w.find(pick)->state != JobState::Taken) { for (int32_t id : r.jobsHere()) if (w.find(id)->state == JobState::Taken) { r.dropJob(id); break; } continue; }
    const Job j = *w.find(pick); const int k = static_cast<int>(j.kind); CHECK(!r.jobWays(pick).empty()); const int way = j.kind == JobKind::Carry ? d % 5 == 0 : j.kind == JobKind::Kill ? (d % 2 ? 1 : 2) : tried[k] % static_cast<int>(r.jobWays(pick).size()); if (j.kind == JobKind::Carry && way == 0) { if (!r.travel(j.to).ok) { r.dropJob(pick); continue; } toHour(r, 11); }
    if (!r.jobRefusal(pick, way).empty()) { CHECK(!r.workJob(pick, way).ok); ++tried[k]; if (tried[k] > 12) r.dropJob(pick); continue; }
    const int32_t finished = w.mine[static_cast<int>(handOf(j.kind))]; const DeedResult q = r.workJob(pick, way); CHECK(!q.text.empty()); ++tried[k]; well[k] += w.mine[static_cast<int>(handOf(j.kind))] > finished;
  }
  for (int k = 0; k < 8; ++k) { if (k == static_cast<int>(JobKind::Find)) continue; printf("%d: %d of %d\n", k, well[k], tried[k]); } int good = 0; for (int x : well) good += x > 0; CHECK(good >= 6, "only %d kinds of contract were ever finished", good);
  Region s; CHECK(s.load(r.save()) && s.hash() == r.hash()); s.advance(3 * kDay); r.advance(3 * kDay); CHECK(s.hash() == r.hash());
}
static void crossing() {
  // Found over a drink, joined after a theft, and then sold to the watch.
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); Guilds& w = const_cast<Guilds&>(r.guilds()); rich(r, 500); toHour(r, 12); CHECK(!r.seekHand(Hand::Black).ok); for (int i = 0; i < 20 && r.handPeople(Hand::Black).empty(); ++i) { toHour(r, 19); r.seekHand(Hand::Black); } CHECK(!r.handPeople(Hand::Black).empty()); CHECK(!r.joinRefusal(Hand::Black).empty());
  toHour(r, 12); for (const Business& b : r.town(0).businesses()) if (b.open && !b.civic && b.coin > 60 && r.at(0).deed(Deed::Steal, b.place).ok) break; r.sync(); CHECK(r.joinRefusal(Hand::Black).empty()); bool in = false; for (int i = 0; i < 10 && !in; ++i) { toHour(r, 12); for (Id x : r.handPeople(Hand::Black)) if (r.joinHand(x).ok) { in = true; break; } } CHECK(in && w.rank[0] == 1); if (r.summons() >= 0) const_cast<Justice&>(r.justice()).list.clear();
  size_t had = r.handPeople(Hand::Black).size(); bool sold = false; for (int i = 0; i < 10 && !sold; ++i) { toHour(r, 12); for (Id x : r.handPeople(Hand::Black)) if (r.turnIn(x).ok) { sold = true; break; } } CHECK(sold && w.rank[0] == 0 && w.standing[0] < -30); CHECK(r.handPeople(Hand::Black).size() < had);
  // They do not forget it.
  w.standing[0] = -90; w.found[0] = 3; int came = 0; for (int d = 0; d < 260 && came < 2; ++d) { { Town& c = r.at(0); Person& me = const_cast<Person&>(c.people()[static_cast<size_t>(c.player())]); me.injury = 0; } const_cast<Life&>(r.life()).dying = 0; const size_t n = w.notes.size(); r.advance(kDay); w.standing[0] = -90; for (size_t i = n; i < w.notes.size(); ++i) came += w.notes[i].text.find("in the night") != std::string::npos || w.notes[i].text.find("wake up on the floor") != std::string::npos; }
  CHECK(came > 0);
  // A warning is remembered too, by both sides.
  Region q = region(12); q.addPlayer(0, "Ryn", "Ashford"); Guilds& v = const_cast<Guilds&>(q.guilds()); v.rank[0] = v.rank[1] = 1; v.standing[0] = v.standing[1] = 20; bool warned = false; for (int d = 0; d < 250 && !warned; ++d) { toHour(q, 12); for (int32_t id : q.jobsHere()) if (handOf(v.find(id)->kind) != Hand::Gold) { const DeedResult a = q.warnOf(id); if (a.ok) { CHECK(v.find(id)->state == JobState::Failed); CHECK(!q.warnOf(id).ok); warned = true; break; } } } CHECK(warned);
  CHECK(!q.leaveHand(Hand::Blue).ok); if (v.rank[0]) { CHECK(q.leaveHand(Hand::Black).ok && v.rank[0] == 0); } CHECK(!q.takeJob(-1).ok && !q.workJob(99999, 0).ok && !q.dropJob(-5).ok && !q.takeJob(99999).ok);
}
// A trial has a room full of people, the accused in it, and a verdict that they hear.
static void assize() {
  Region r = region(3); r.addPlayer(0, "Ryn", "Ashford"); int held = 0, there = 0, judged = 0, most = 0, heard = 0, guards = 0, judges = 0; int64_t crowd = 0;
  for (int d = 0; d < 90; ++d) {
    r.sync(); r.advance(minutesUntil(static_cast<int>(r.now() % kDay), hm(9, 20))); if (heard < 2) for (const Invite& v : r.invitations()) if (v.kind == GatherKind::Trial && v.start - r.now() < hm(2)) { const DeedResult a = r.attend(v.index); r.sync(); CHECK(a.ok && (a.text.find("found guilty") != std::string::npos || a.text.find("front door") != std::string::npos), "%s", a.text.c_str()); if (!heard++) printf("%s\n", a.text.c_str()); break; }
    if (r.now() % kDay > hm(10, 35)) continue; r.advance(hm(10, 35) - static_cast<int>(r.now() % kDay)); std::vector<int32_t> now;
    for (int i = 0; i < r.size(); ++i) { const Town& c = r.town(i); for (const Gathering& g : c.gatherings()) { if (g.kind != GatherKind::Trial || g.start > r.now()) continue; const Case* k = r.justice().find(g.ref); if (!k || k->stage != CaseStage::Charged) continue; now.push_back(k->id); ++held; const auto in = [&](Id p) { const Person& q = c.people()[static_cast<size_t>(p)]; return q.inTown && q.act.kind == Act::Attend && q.act.place == g.place && q.arriveT <= r.now(); }; there += in(g.a); int n = 0; for (const Person& p : c.people()) if (p.alive && in(p.id)) { ++n; CHECK(!c.activityText(p).empty() && !c.reasonText(p).empty()); guards += p.business >= 0 && c.businesses()[static_cast<size_t>(p.business)].kind == BizKind::Watch; } judges += c.mayor() >= 0 && in(c.mayor()); crowd += n; most = std::max(most, n); } }
    r.advance(6); for (int32_t id : now) { const Case* k = r.justice().find(id); judged += !k || k->stage != CaseStage::Charged; }
  }
  printf("%d trials, accused there at %d, judge at %d, %d guards, %.1f in the room, %d at most\n", held, there, judges, guards, static_cast<double>(crowd) / std::max(1, held), most); CHECK(held > 20 && there > held * 9 / 10 && judged == held && crowd > held * 9 && crowd < held * 50 && heard > 0);
  for (int i = 0; i < r.size(); ++i) invariants(r.town(i)); Region s; CHECK(s.load(r.save()) && s.hash() == r.hash()); s.advance(3 * kDay); r.advance(3 * kDay); CHECK(s.hash() == r.hash());
}
// A year of other people's animals: born, kept, left behind, and taken in.
static void faithful() {
  Region r = region(3); r.addPlayer(0, "Ryn", "Ashford"); const Animals& w = r.kept(); const auto many = [&](Kin k) { int n = 0; for (const Animal& a : w.list) n += a.kind == k; return n; }; const int dogs = many(Kin::Dog), cats = many(Kin::Cat), horses = many(Kin::Horse); CHECK(dogs > 40 && cats > 40 && horses > 15, "%d %d %d", dogs, cats, horses);
  std::set<int32_t> waited; int longest = 0, told = 0, took = 0; std::vector<int32_t> last(static_cast<size_t>(r.size()), 0);
  for (int d = 0; d < kDaysPerYear; ++d) { r.advance(kDay); for (const Animal& a : w.list) { CHECK(a.owner != -2 && a.owner != kPlayerSoul && !r.animalText(a.id).empty()); if (d % 30 == 0) { const Id at = r.animalPlace(a.id); CHECK(at >= None && at < static_cast<Id>(r.town(a.town).places().size())); } if (a.owner == -1) { waited.insert(a.id); longest = std::max(longest, static_cast<int>(r.now() / kDay) - a.since); CHECK(a.waits >= 0); } } for (int t = 0; t < r.size(); ++t) for (const Event& e : r.town(t).events()) if (e.id > last[static_cast<size_t>(t)]) { last[static_cast<size_t>(t)] = e.id; if (e.origin >= 0) continue; if (e.kind == Ev::Waited || e.kind == Ev::TakenIn) { (e.kind == Ev::Waited ? told : took)++; if (told + took < 4) printf("%s\n", r.town(t).describe(e).c_str()); } } }
  printf("dogs %d to %d, cats %d to %d, horses %d to %d, %zu waited, %d days at most, %d told of, %d taken in\n", dogs, many(Kin::Dog), cats, many(Kin::Cat), horses, many(Kin::Horse), waited.size(), longest, told, took); CHECK(waited.size() > 2 && told > 0 && took > 0); CHECK(many(Kin::Dog) > dogs / 2 && many(Kin::Dog) < dogs * 2 && many(Kin::Cat) > cats / 2 && many(Kin::Cat) < cats * 2);
  for (const Person& p : r.town(0).people()) if (p.alive && p.id % 5 == 0) CHECK(!r.town(0).say(p.id, Topic::Pets).empty());
  for (int i = 0; i < r.size(); ++i) invariants(r.town(i)); Region s; CHECK(s.load(r.save()) && s.hash() == r.hash()); s.advance(3 * kDay); r.advance(3 * kDay); CHECK(s.hash() == r.hash());
}
// Everything the player can do with them: buy, feed, teach, ride, hurt, win over, raise from an egg, and be paid back.
static void taming() {
  const auto well = [](Region& r) { const_cast<Life&>(r.life()).dying = 0; Town& c = r.at(r.playerTown()); Person& me = const_cast<Person&>(c.people()[static_cast<size_t>(c.player())]); me.injury = 0; me.jailUntilDay = 0; Household& h = const_cast<Household&>(c.households()[static_cast<size_t>(me.household)]); h.coin = 900; for (Good g : {Good::Meat, Good::Fish, Good::Grain, Good::Vegetables}) h.pantry[static_cast<int>(g)] = 40; };
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); Animals& w = const_cast<Animals&>(r.kept()); int32_t horse = -1, dog = -1;
  for (int d = 0; d < 60 && (horse < 0 || dog < 0); ++d) { toHour(r, 10); well(r); for (const AnimalSale& q : r.animalsForSale()) if ((q.kind == Kin::Horse && horse < 0) || (q.kind == Kin::Dog && dog < 0)) { const DeedResult b = r.buyAnimal(q.kind); CHECK(b.ok, "%s", b.text.c_str()); (q.kind == Kin::Horse ? horse : dog) = r.myAnimals().back(); } r.advance(kDay); } CHECK(horse > 0 && dog > 0 && !r.buyAnimal(Kin::Gryphon).ok);
  CHECK(!r.ride(dog).ok && !r.ride(99999).ok && r.nameAnimal(dog, "Waffle") && !r.nameAnimal(dog, "") && w.find(dog)->name == "Waffle");
  for (int d = 0; d < 20; ++d) { toHour(r, 10); well(r); for (int32_t id : {horse, dog}) for (Care k : {Care::Feed, Care::Sit, Care::Train}) { const DeedResult q = r.careFor(id, k); CHECK(q.ok, "%s", q.text.c_str()); CHECK(!r.careFor(id, k).ok); } } CHECK(w.find(dog)->trust > 70 && w.find(dog)->skill > 40);
  const int walk = r.travelMinutes(1); for (int i = 0; i < 9 && !r.mount(); ++i) r.ride(horse); CHECK(r.mount() && r.ridePace() > 1.5f && r.travelMinutes(1) < walk * 2 / 3, "%d %d", walk, r.travelMinutes(1)); CHECK(r.minutesBetween(0, 1) == walk);
  toHour(r, 9); well(r); const DeedResult go = r.travel(1); if (go.ok) { CHECK(go.text.find("You rode") == 0, "%s", go.text.c_str()); CHECK(r.playerTown() == 1 && w.find(horse)->with); printf("%s\n", go.text.c_str()); }
  CHECK(r.takeAlong(dog, false).ok && !w.find(dog)->with); CHECK(r.ride(-1).ok && !r.mount());
  // Cruelty is quick, and is paid back.
  const float skill = w.find(horse)->skill; for (int d = 0; d < 6 && w.find(horse); ++d) { toHour(r, 12); well(r); r.careFor(horse, Care::Strike); } bool paid = !w.find(horse); CHECK(paid || w.find(horse)->skill > skill || w.find(horse)->skill >= 99); for (int d = 0; d < 200 && !paid; ++d) { r.advance(kDay); well(r); const Animal* a = w.find(horse); paid = !a || w.news.find("had not forgotten") != std::string::npos; if (a && !paid) const_cast<Animal*>(a)->grudge = 70; } CHECK(paid); printf("%s\n", w.news.c_str());
  // A wolf or a bear, a little at a time; a boar with a rope; and a gryphon only from the egg.
  int won = 0, roped = 0, visits = 0; std::set<int> kinds; for (uint64_t seed = 1; seed <= 4; ++seed) { Region q = region(seed); q.addPlayer(0, "Ryn", "Ashford"); int32_t band = -1;
    for (int d = 0; d < 90; ++d) { toHour(q, 7); well(q); if (q.playerTown() != 0) { q.travel(0); continue; } if (q.wilds().facing >= 0) q.face(Stance::Run); if (!q.wilds().find(band)) { int best = 1000; band = -1; for (const Band& b : q.wilds().bands) { const Kin k = kinOf(b.kind); if (k == Kin::Count || k == Kin::Gryphon) { CHECK(!q.approach(b.id, Manner::Patience).ok); continue; } if (seed < 4 && kinds.count(static_cast<int>(k))) continue; const int m = q.huntMinutes(b.id, Way::Stalk); if (m < best) { best = m; band = b.id; } } } if (band < 0) continue;
      const Manner how = seed == 4 ? Manner::Rope : d % 2 ? Manner::Bait : Manner::Patience; if (!q.approachRefusal(band, how).empty()) { if (q.huntMinutes(band, Way::Stalk) > 1200) band = -1; continue; } const size_t had = q.myAnimals().size(); const Kin k = kinOf(q.wilds().find(band)->kind); const DeedResult a = q.approach(band, how); ++visits; CHECK(!a.text.empty()); if (q.myAnimals().size() > had) { ++won; roped += how == Manner::Rope; kinds.insert(static_cast<int>(k)); printf("%s: %s\n", kinName(k), a.text.c_str()); band = -1; CHECK(how != Manner::Rope || q.kept().find(q.myAnimals().back())->grudge > 40); } }
    Region s; CHECK(s.load(q.save()) && s.hash() == q.hash()); s.advance(3 * kDay); q.advance(3 * kDay); CHECK(s.hash() == q.hash()); }
  printf("%d won over in %d visits, %d with a rope\n", won, visits, roped); CHECK(won >= 4 && roped > 0 && kinds.size() > 2 && visits > won * 3);
  Region g = region(2); g.addPlayer(0, "Ryn", "Ashford"); bool hatched = false; for (int d = 0; d < 2 * kDaysPerYear && !hatched; ++d) { toHour(g, 7); well(g); if (g.playerTown() != 0) { g.travel(0); continue; } if (dateOf(g.now()).season == Season::Spring && !g.kept().hatches) for (const Band& b : g.wilds().bands) if (b.kind == Beast::Gryphon && g.eggRefusal(b.id).empty()) { const DeedResult q = g.takeEgg(b.id); CHECK(!q.text.empty()); break; } for (int32_t id : g.myAnimals()) hatched = hatched || g.kept().find(id)->kind == Kin::Gryphon; g.advance(kDay / 2); }
  CHECK(hatched); if (hatched) { const int32_t id = g.myAnimals().back(); CHECK(!g.ride(id).ok); Animal& a = *const_cast<Animal*>(g.kept().find(id)); a.born -= 400; a.trust = 90; a.skill = 80; a.with = true; a.grudge = 0; CHECK(g.ride(id).ok && g.ridePace() > 3); printf("%s\n", g.animalText(id).c_str()); const_cast<Magic&>(g.magic()).known[static_cast<int>(School::Grow)] = 50; CHECK(g.speakWith(id).ok); CHECK(g.letGo(id).ok && !g.mount() && g.myAnimals().empty()); }
  // Somebody else's dog, waiting.
  Region h = region(3); h.addPlayer(0, "Ryn", "Ashford"); bool mine = false; for (int d = 0; d < kDaysPerYear && !mine; ++d) { toHour(h, 11); well(h); const std::vector<int32_t> l = h.waitingHere(); if (l.empty()) { h.advance(kDay / 2); continue; } h.careFor(l[0], Care::Feed); h.careFor(l[0], Care::Sit); mine = !h.myAnimals().empty(); h.advance(kDay / 2); } CHECK(mine);
}
// Friends who ask you to things, mind when you forget, tell you what they tell nobody, and want something from life.
static void friendship() {
  const auto living = [](const Person& p) { return p.alive && p.inTown && !p.visitor && !p.player; };
  int asked = 0, kept = 0, missed = 0, told = 0, repeated = 0, found = 0, helped = 0, came = 0; std::set<int> kinds, secrets, ways; std::set<std::string> habits;
  for (uint64_t seed = 1; seed <= 2; ++seed) {
    Region r = region(seed); r.addPlayer(0, "Ryn", "Ashford"); r.advance(kDay); const Nearness& w = r.nearness(); CHECK(r.outingsOpen().empty());
    const auto fine = [&] { const_cast<Life&>(r.life()).dying = 0; Town& c = r.at(r.playerTown()); Person& me = const_cast<Person&>(c.people()[static_cast<size_t>(c.player())]); me.injury = me.illness = 0; me.health = 100; me.jailUntilDay = 0; Household& h = const_cast<Household&>(c.households()[static_cast<size_t>(me.household)]); h.coin = std::max(h.coin, 400.0f); };
    std::vector<Id> circle; { Town& c = r.at(0); for (const Person& p : c.people()) if (living(p) && c.age(p) >= 16 && p.id % 5 == 0 && circle.size() < 60) circle.push_back(p.id); for (Id i : circle) { const int hour = dateOf(r.now()).minute / 60; if (hour < 9 || hour > 18) toHour(r, 9); c.deed(Deed::Compliment, i); for (Rel& l : const_cast<Person&>(c.people()[static_cast<size_t>(i)]).rels) if (l.other == c.player()) { l.affection = 80; l.trust = 80; l.familiarity = 60; } } }
    for (const Person& p : r.town(0).people()) for (int k : {0, 1}) { const std::string h = r.town(0).quirk(p, k); CHECK(h.empty() == (k == 1 && r.town(0).age(p) < 14)); habits.insert(h); }
    for (int d = 0; d < 130; ++d) {
      toHour(r, 7); r.advance(30); fine(); const std::vector<int32_t> l = r.outingsOpen(); CHECK(l.size() <= 6);
      for (int32_t id : l) {
        const Outing o = *w.find(id); CHECK(!r.outingText(id).empty() && r.outingText(id).find('%') == std::string::npos); if (o.state == OutingState::Asked) { ++asked; kinds.insert(static_cast<int>(o.kind)); CHECK(r.town(0).nearTalk(r.town(0).people()[static_cast<size_t>(o.who)]).size() > 20);
          if (id % 7 == 0) { const DeedResult q = r.answerOuting(id, false); CHECK(q.ok && w.find(id)->state == OutingState::Refused); continue; } CHECK(r.answerOuting(id, true).ok); }
        if (id % 5 == 0 || o.when / kDay != r.now() / kDay || o.when < r.now()) continue; while (r.outingRefusal(id).find("too early") != std::string::npos && o.when > r.now()) { r.advance(60); fine(); }
        const Rel before = *r.town(0).findRel(o.who, r.town(0).player()); const DeedResult q = r.keepOuting(id); if (!q.ok) { CHECK(!q.text.empty()); continue; } ++kept; CHECK(w.find(id)->state == OutingState::Kept && r.now() > o.when && r.now() < o.when + kDay / 2, "%d %lld", static_cast<int>(o.kind), static_cast<long long>(r.now() - o.when)); CHECK(r.town(0).findRel(o.who, r.town(0).player())->familiarity >= before.familiarity - 1); if (seed == 1 && kept % 9 == 1) printf("%s\n", q.text.c_str()); CHECK(!r.keepOuting(id).ok);
      }
      const Id who = circle[static_cast<size_t>(d) % circle.size()]; toHour(r, 15); fine(); if (living(r.town(0).people()[static_cast<size_t>(who)])) {
        const DeedResult q = r.confide(who); CHECK(!q.text.empty()); told += q.ok; if (q.ok && told % 9 == 1) printf("%s\n", q.text.c_str()); CHECK(!q.ok || !r.confide(who).ok);
        if (d % 4 == 1) { const DeedResult a = r.askAlong(who, d % 8 == 1 ? OutingKind::Drink : OutingKind::Walk); came += a.ok; CHECK(!r.askAlong(who, OutingKind::Grave).ok); }
        if (d % 3 < 2) { CHECK(r.town(0).age(r.town(0).people()[static_cast<size_t>(who)]) < 18 || !r.hopeText(who).empty()); const std::vector<HopeWay> v = r.hopeWays(who); if (!v.empty()) { fine(); const HopeWay h = v[static_cast<size_t>(d) % v.size()]; const DeedResult a = r.helpHope(who, h.way, h.other); if (a.ok) { ++helped; ways.insert(h.way); if (helped % 6 == 1) printf("%s: %s\n", h.label.c_str(), a.text.c_str()); CHECK(!r.helpHope(who, h.way, h.other).ok); } } }
      }
      if (d > 60 && d % 6 == 0) for (size_t i = 0; i < w.told.size(); ++i) { const Confidence q = w.told[i]; Id to = circle[i % circle.size()]; if (q.kind == SecretKind::Love && i % 2) for (const Person& p : r.town(0).people()) if (p.soul == q.ref) to = p.id; if (!r.betrayRefusal(static_cast<int>(i), to).empty()) continue; const DeedResult b = r.betray(static_cast<int>(i), to); if (b.ok) { ++repeated; CHECK(!r.betray(static_cast<int>(i), to).ok); if (repeated % 7 == 1) printf("%s\n", b.text.c_str()); } break; }
      if (d == 70) { Region s; CHECK(s.load(r.save()) && s.hash() == r.hash()); s.advance(2 * kDay); Region e; CHECK(e.load(r.save())); e.advance(2 * kDay); CHECK(s.hash() == e.hash()); }
    }
    for (const Outing& o : w.outings) missed += o.state == OutingState::Missed; for (const Confidence& q : w.told) { secrets.insert(static_cast<int>(q.kind)); CHECK(q.text.size() > 20 && q.text.find('%') == std::string::npos); found += q.state == SecretState::Found; }
    CHECK(!r.confide(-1).ok && !r.confide(99999).ok && !r.betray(-1, 0).ok && !r.betray(9999, 0).ok && !r.keepOuting(99999).ok && !r.answerOuting(-1, true).ok && !r.helpHope(99999, 0, -1).ok && !r.askAlong(99999, OutingKind::Walk).ok && r.outingText(99999).empty() && r.hopeText(99999).empty()); for (const NearNote& n : w.notes) if (n.day % 10 == 0) printf("  %s\n", n.text.c_str()); invariants(r.town(0));
  }
  printf("asked %d (%zu kinds), kept %d, missed %d, told %d (%zu kinds), repeated %d, found out %d, helped %d (%zu ways), came along %d, %zu habits\n", asked, kinds.size(), kept, missed, told, secrets.size(), repeated, found, helped, ways.size(), came, habits.size());
  CHECK(asked > 20 && kinds.size() >= 5 && kept > 15 && missed > 3 && told > 15 && secrets.size() >= 4 && repeated > 5 && found > 0 && helped > 15 && ways.size() >= 4 && came > 8 && habits.size() > 40);
}
// The night the Lantern Spire went out: what people forget is gone, and every way of ending it costs what it says it does.
static void lantern() {
  const auto local = [](const Town& c, int32_t soul) { for (const Person& p : c.people()) if (p.soul == soul) return p.id; return None; };
  const auto rel = [](Region& r, int t, Id a, Id b) { for (Rel& k : const_cast<Person&>(r.town(t).people()[static_cast<size_t>(a)]).rels) if (k.other == b) return &k; return static_cast<Rel*>(nullptr); };
  const auto fine = [](Region& r) { const_cast<Life&>(r.life()).dying = 0; for (int t = 0; t < r.size(); ++t) if (const Id me = r.town(t).player(); me >= 0) { Person& p = const_cast<Person&>(r.town(t).people()[static_cast<size_t>(me)]); p.injury = p.illness = 0; p.health = 100; p.jailUntilDay = 0; } const_cast<Wilds&>(r.wilds()).facing = -1; };
  Region r = region(3); r.addPlayer(0, "Ryn", "Ashford"); r.advance(12 * kDay); CHECK(r.vigil().stage == SpireStage::Lit && !r.askSpire(0).ok && !r.climbSpire().ok);  // nobody has begun a life here
  r = region(3); r.advance(2 * kDay + 540); Start s; s.origin = Origin::Native; s.given = "Wren"; s.age = 26; s.town = 1; std::string no = r.beginRefusal(s); while (!no.empty() && s.town < 5) { ++s.town; no = r.beginRefusal(s); } CHECK(r.begin(s).ok);
  const Vigil& v = r.vigil(); const int mark = r.spireMark(); CHECK(mark >= 0 && r.spireLook(true).empty() && r.landmarkText(mark).find("every night") != std::string::npos);
  int days = 0; while (v.stage == SpireStage::Lit && days < 12) { r.advance(kDay); fine(r); ++days; } CHECK(v.stage == SpireStage::Dark && days >= 3 && days <= 8 && v.opening.size() > 100 && !v.shown, "%d", days); printf("%s\n\n", v.opening.c_str());
  CHECK(r.landmarkText(mark).find("There isn't now") != std::string::npos && !r.giveOwn(5).ok && !r.takeOffer().ok && !r.leaveDark().ok && !r.askSmall(1).ok && !r.lightTogether().ok && r.spireDear().empty());
  // Every town is sure of something else.
  const int T = r.playerTown(); std::set<std::string> said; r.advance(kDay); toHour(r, 10); fine(r);
  int asked = 0; for (size_t i = 0; i < r.town(T).people().size() && asked < 12; ++i) { const Person& p = r.town(T).people()[i]; if (!p.alive || !p.inTown || p.visitor || p.player || p.act.kind == Act::Sleep || v.lost(p.soul)) continue; const DeedResult d = r.askSpire(p.id); if (d.ok) { ++asked; said.insert(d.text); CHECK(d.text.find('%') == std::string::npos && d.text.find('@') == std::string::npos); } } CHECK(asked == 12 && said.size() > 2 && !r.spireBlame(T).empty()); CHECK(!v.met);
  for (const std::string& x : said) printf("%s\n", x.c_str());
  const DeedResult up1 = r.climbSpire(); CHECK(up1.ok && v.climbed && r.playerTown() == T && v.stage == SpireStage::Dark, "%s", up1.text.c_str()); printf("\n%s\n\n", up1.text.c_str()); fine(r);
  toHour(r, 11); for (int k = 0; k < 6 && !v.met; ++k) { for (Id i : r.spireLost()) if (!v.met) { const DeedResult d = r.askSpire(i); if (d.ok) printf("%s\n", d.text.c_str()); } if (!v.met) { r.advance(kDay); toHour(r, 11); fine(r); } } CHECK(v.met && v.stage == SpireStage::Known && !r.spireHint().empty());
  // Somebody to love, and people to ask.
  toHour(r, 11); const Id me = r.town(T).player(); std::vector<Id> friends; for (const Person& p : r.town(T).people()) if (p.alive && p.inTown && !p.visitor && !p.player && r.town(T).age(p) >= 18 && p.act.kind != Act::Sleep && friends.size() < 20) friends.push_back(p.id);
  for (Id i : friends) { toHour(r, 11); r.at(T).deed(Deed::Compliment, i); r.sync(); if (Rel* k = rel(r, T, i, me)) { k->affection = 70; k->trust = 70; k->familiarity = 60; } } fine(r); CHECK(!r.spireDear().empty());
  const size_t before = v.losses.size(); r.advance(5 * kDay); fine(r); CHECK(v.losses.size() > before + 2, "%zu", v.losses.size() - before); for (const Loss& l : v.losses) if (l.kind == LossKind::Grave) { const Town& c = r.town(static_cast<int>(l.soul >> 20)); const Id a = local(c, l.soul), b = local(c, l.about); CHECK(a < 0 || b < 0 || !c.findRel(a, b)); }
  CHECK(v.friend_ >= 0 && r.offerText().size() > 40); printf("%s\n", r.offerText().c_str());
  const std::vector<uint8_t> at = r.save(); { Region a; CHECK(a.load(at) && a.hash() == r.hash()); a.advance(2 * kDay); Region b; CHECK(b.load(at)); b.advance(2 * kDay); CHECK(a.hash() == b.hash()); }
  { // on foot, from the top
    Region q; CHECK(q.load(at)); toHour(q, 10); fine(q); const Landmark& m = q.landmarks()[static_cast<size_t>(mark)]; const int32_t soul = q.spireDear()[0]; CHECK(q.placeOutside({static_cast<float>(m.x) + 6.5f, static_cast<float>(m.y) + 0.5f}) && !q.atSpire() && !q.spireRefusal().empty() && !q.climbSpire().ok);
    CHECK(q.placeOutside({static_cast<float>(m.x) + 0.9f, static_cast<float>(m.y) + 0.5f}) && q.atSpire() && q.spireRefusal().empty() && !q.takeOffer().ok); const Minute t0 = q.now(); const DeedResult up = q.climbSpire(); CHECK(up.ok && q.playerOutside() && q.now() - t0 < 30);
    const DeedResult d = q.giveOwn(soul); CHECK(d.ok && q.vigil().stage == SpireStage::Relit && q.playerOutside() && q.atSpire()); { Region z; CHECK(z.load(q.save()) && z.hash() == q.hash()); } CHECK(q.placePlayer(q.playerTown()).ok && !q.playerOutside()); }
  { // the player's own
    Region q; CHECK(q.load(at)); toHour(q, 10); fine(q); const int32_t soul = q.spireDear()[0]; const int H = static_cast<int>(soul >> 20); const Id i = local(q.town(H), soul), you = q.town(H).player(); const float was = q.town(H).findRel(i, you)->affection; const DeedResult d = q.giveOwn(soul); CHECK(d.ok, "%s", d.text.c_str()); printf("\n%s\n\n", d.text.c_str());
    CHECK(q.vigil().stage == SpireStage::Relit && q.vigil().end == SpireEnd::Own && !q.town(H).findRel(you, i) && q.town(H).findRel(i, you)->affection > was - 15 && !q.strangerText(i).empty() && !q.giveOwn(soul).ok); int met = 0;
    for (int k = 0; k < 20 && met < kMeetings; ++k) { toHour(q, 11); fine(q); const DeedResult m = q.meetAgain(i); if (m.ok) { ++met; printf("%s\n", m.text.c_str()); CHECK(!q.meetAgain(i).ok && m.text.find('%') == std::string::npos); } q.advance(kDay); } CHECK(met == kMeetings && q.town(H).findRel(you, i)->familiarity > 30);
    const size_t n = q.vigil().losses.size(); q.advance(10 * kDay); CHECK(q.vigil().losses.size() == n && q.landmarkText(mark).find("every night") != std::string::npos); CHECK(Region().load(q.save())); for (int t = 0; t < q.size(); ++t) invariants(q.town(t)); }
  { // a friend's
    Region q; CHECK(q.load(at)); const int32_t f = q.vigil().friend_, a = q.vigil().about; DeedResult d{false, ""}; for (int k = 0; k < 5 && !d.ok; ++k) { toHour(q, 10); fine(q); if (q.vigil().friend_ != f) break; d = q.takeOffer(); if (!d.ok) q.advance(kDay); } CHECK(d.ok, "%s", d.text.c_str()); printf("\n%s\n\n", d.text.c_str());
    const Town& c = q.town(T); const Id i = local(c, f), b = local(c, a); CHECK(q.vigil().end == SpireEnd::Friend && (!c.findRel(i, b) || c.findRel(i, b)->familiarity < 30) && c.people()[static_cast<size_t>(i)].inTown); std::set<std::string> t; for (int k = 0; k < 8; ++k) { t.insert(c.spireTalk(c.people()[static_cast<size_t>(i)])); q.advance(kDay); } for (const std::string& x : t) printf("%s\n", x.c_str()); CHECK(t.size() > 1); }
  { // nobody's
    Region q; CHECK(q.load(at)); CHECK(q.refuseOffer().ok && q.leaveDark().ok && q.vigil().stage == SpireStage::Left && !q.leaveDark().ok); const size_t n = q.vigil().losses.size(); for (int k = 0; k < 20; ++k) { q.advance(kDay); fine(q); } CHECK(q.vigil().losses.size() > n && q.vigil().stage == SpireStage::Left && !q.spireDear().empty()); }
  { // the long way
    Region q; CHECK(q.load(at)); int yes = 0, noes = 0; std::set<std::string> t; CHECK(!q.lightTogether().ok);
    for (int leg = 0; leg < 12 && (q.smallTowns() < 3 || static_cast<int>(q.vigil().willing.size()) < kSmallNeed); ++leg) { const int H = q.playerTown(); toHour(q, 10); fine(q); int here = 0; for (size_t i = 0; i < q.town(H).people().size() && here < 5; ++i) { if (!q.smallRefusal(static_cast<Id>(i)).empty()) continue; if (Rel* k = rel(q, H, static_cast<Id>(i), q.town(H).player())) { k->affection = std::max(k->affection, 30.0f); k->trust = std::max(k->trust, 30.0f); } const DeedResult d = q.askSmall(static_cast<Id>(i)); (d.ok ? yes : noes)++; here += d.ok; if (d.text.find("asleep") == std::string::npos) t.insert(d.text); CHECK(q.playerTown() == H); }
      fine(q); toHour(q, 8); for (int step = 1; step < q.size(); ++step) if (const int to = (H + step) % q.size(); q.minutesBetween(H, to) > 0 && q.minutesBetween(H, to) < 700 && q.travel(to).ok) break; fine(q); }
    DeedResult d{false, ""}; for (int k = 0; k < 9 && !d.ok; ++k) { toHour(q, 9); fine(q); d = q.lightTogether(); if (!d.ok) { printf("%s\n", d.text.c_str()); if (d.text.find("day's walk") != std::string::npos) q.travel(T); else q.advance(kDay); } } CHECK(d.ok && yes >= kSmallNeed && noes > 0, "%d %d", yes, noes); printf("\n%s\n\n", d.text.c_str()); for (const std::string& x : t) printf("%s\n", x.c_str()); CHECK(q.vigil().end == SpireEnd::Many && q.vigil().willing.empty()); int given = 0; for (const Loss& l : q.vigil().losses) given += l.given; CHECK(given >= kSmallNeed); CHECK(Region().load(q.save())); }
  { Region q; CHECK(q.load(at)); Vigil& w = const_cast<Vigil&>(q.vigil()); w.losses[0].soul = 999999999; CHECK(!Region().load(q.save())); w.losses.clear(); w.about = -1; CHECK(!Region().load(q.save())); }
  for (const SpireNote& n : v.notes) printf("  %s\n", n.text.c_str()); CHECK(!r.askSpire(-1).ok && !r.askSpire(99999).ok && !r.meetAgain(99999).ok && !r.askSmall(99999).ok && !r.giveOwn(-1).ok && r.strangerText(99999).empty() && r.spireBlame(99).empty());
}
// Black dogs: whoever one follows is in danger, and what the player does about it decides how it ends.
static void blackdog(uint64_t from, int days) {
  int met = 0, warned = 0, stayed = 0, refused = 0, fell = 0, turned = 0, forced = 0; std::set<int> dooms; std::set<std::string> said;
  for (uint64_t seed = from; seed < from + 2; ++seed) {
    Region r = hamlet(seed); r.advance(2 * kDay + 540); Start s; s.origin = Origin::Soldier; s.age = 30; s.town = 0; CHECK(r.begin(s).ok); const Omen& w = r.omen(); CHECK(!r.followDog().ok && !r.warnDog().ok && !r.stayBy().ok && r.dogText().empty()); int was = 0, mode = static_cast<int>(seed); bool counted = true;
    const auto fine = [&] { const_cast<Life&>(r.life()).dying = 0; Person& me = const_cast<Person&>(r.town(0).people()[static_cast<size_t>(r.town(0).player())]); me.injury = me.illness = 0; me.health = 100; me.jailUntilDay = 0; const_cast<Wilds&>(r.wilds()).facing = -1; };
    for (int d = 0; d < days; ++d) {
      toHour(r, 21); r.advance(30); fine(); Omen& o = const_cast<Omen&>(w); const Town& c = r.town(0);
      if (d == 20) { toHour(r, 12); int n = 0; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.visitor && !p.player && c.age(p) >= 18 && p.act.kind != Act::Sleep && ++n <= 60) r.at(0).talk(p.id, Topic::Greeting); toHour(r, 21); r.advance(30); fine(); }
      if (counted && w.state != DogState::Near && d > 30 && d % 40 == 35) { Guilds& g = const_cast<Guilds&>(r.guilds()); Id a = None, b = None; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.visitor && !p.player && c.age(p) > 20) { (a < 0 ? a : b) = p.id; if (b >= 0 && p.id > 40) break; } Job j; j.id = g.next++; j.kind = JobKind::Kill; j.state = JobState::Taken; j.town = 0; j.client = c.people()[static_cast<size_t>(a)].soul; j.taker = j.client; j.target = c.people()[static_cast<size_t>(b)].soul; j.posted = c.today(); j.due = c.today() + 6; g.jobs.push_back(j); o.ended = -1; ++forced; }
      if (w.met > was) { was = w.met; ++met; ++mode; counted = false; dooms.insert(static_cast<int>(w.doom)); CHECK(w.state != DogState::Near || (!w.opening.empty() && !r.dogText().empty() && w.due > c.today() - 1)); if (met <= 3) printf("%s\n\n", w.opening.c_str()); }
      if (w.state == DogState::Near) {
        for (const Person& p : c.people()) if (p.alive && p.inTown && !p.player && !p.visitor && p.id % 7 == 0) if (const std::string t = c.dogTalk(p); !t.empty()) said.insert(t);
        if (mode % 3 && !w.known) { const DeedResult f = r.followDog(); CHECK(f.ok && w.known && !r.followDog().ok, "%s", f.text.c_str()); printf("%s\n  %s\n\n", f.text.c_str(), r.dogText().c_str()); { Region q; CHECK(q.load(r.save()) && q.hash() == r.hash()); } }
        if (mode % 3 == 1 && w.state == DogState::Near) { toHour(r, 11); const DeedResult f = r.warnDog(); if (f.ok) { ++warned; CHECK(w.state == DogState::Turned); } else ++refused; printf("%s\n", f.text.c_str()); }
        if (mode % 3 == 2 && w.state == DogState::Near) { toHour(r, 18); const DeedResult f = r.stayBy(); if (f.ok) { ++stayed; CHECK(w.state == DogState::Turned); } printf("%s\n", f.text.c_str()); fine(); } }
      if (!counted && w.state != DogState::Near) { counted = true; fell += w.state == DogState::Fell; turned += w.state == DogState::Turned; CHECK(w.ended >= w.seen); if (w.state == DogState::Turned || w.doom == Doom::Road) o.ended = c.today() - 30; }
    }
    for (const OmenNote& n : w.notes) printf("  %d %s\n", n.day, n.text.c_str()); invariants(r.town(0)); { Omen& o = const_cast<Omen&>(w); o.state = DogState::Near; o.soul = 999999999; CHECK(!Region().load(r.save())); }
  }
  for (const std::string& x : said) printf("%s\n", x.c_str()); printf("met %d, warned %d, not heeded %d, stayed %d, turned %d, fell %d, %zu dooms, forced %d\n", met, warned, refused, stayed, turned, fell, dooms.size(), forced);
  CHECK(met >= 4 && turned >= 2 && dooms.size() >= 2 && said.size() > 3);
}
static void blackdog_a() { blackdog(5, 260); }
static void blackdog_b() { blackdog(9, 260); }
// Nine ways to begin, in several towns and as several peoples, both for somebody new and for a traveller who has done nothing yet.
static void beginning(int from, int step) {
  std::set<std::string> said; const Folk folks[] = {Folk::Human, Folk::Dwarf, Folk::HalfElf, Folk::Orc, Folk::Lizardfolk, Folk::HighElf};
  for (int k = from; k < 18; k += step) {
    const Origin o = static_cast<Origin>(k % 9); Region r = region(static_cast<uint64_t>(2 + k / 9 * 5)); if (k >= 9) r.addPlayer(0, "Traveller", ""); r.advance(3 * kDay + 540);
    Start s; s.origin = o; s.folk = o == Origin::LastName ? Folk::HalfElf : folks[k % 6]; s.female = k % 2; s.loves = k % 3 == 0; s.age = 26; s.town = static_cast<int16_t>(1 + k % 3); if (k < 9) s.given = "Wren"; if (o == Origin::Apprentice) s.trade = BizKind::Smithy;
    { Start bad = s; bad.age = 12; CHECK(!r.begin(bad).ok); bad = s; bad.given = "<b>"; CHECK(!r.begin(bad).ok); bad = s; bad.town = 99; CHECK(!r.begin(bad).ok); bad = s; bad.origin = Origin::Soldier; bad.age = 19; CHECK(!r.begin(bad).ok); bad = s; bad.origin = Origin::LastName; bad.folk = Folk::Goblin; CHECK(!r.begin(bad).ok); }
    std::string no = r.beginRefusal(s); while (!no.empty() && s.town < 5) { ++s.town; no = r.beginRefusal(s); } const DeedResult d = r.begin(s); CHECK(d.ok && d.text.size() > 80, "%s: %s", originName(o), no.c_str()); if (!d.ok) continue;
    CHECK(!r.begin(s).ok && r.playerTown() == s.town && r.life().origin == o && r.life().opening == d.text && !r.life().odd.empty()); const Town& c = r.town(s.town); { const Person& me = c.people()[static_cast<size_t>(c.player())]; CHECK(me.player && me.inTown && me.folk == s.folk && me.female == s.female && std::abs(c.age(me) - s.age) <= 1 && !me.given.empty() && !me.family.empty(), "%d", c.age(me)); for (float v : me.skill) CHECK(v >= 0 && v <= 100); CHECK(me.food > 50 && me.health > 90 && me.illness <= 0 && me.pregnantUntil == 0 && !me.visitor); if (k < 9) CHECK(me.given == "Wren");
      if (o == Origin::Household) { CHECK(me.partner >= 0 && me.children.size() == 2 && c.playerHome() >= 0 && c.hearth().bought && c.households()[static_cast<size_t>(me.household)].members.size() == 4); CHECK(!r.heirs().empty()); for (Id i : me.children) CHECK(c.age(c.people()[static_cast<size_t>(i)]) < 12); }
      if (o == Origin::Native && me.mother >= 0) { const Person& mum = c.people()[static_cast<size_t>(me.mother)]; CHECK(mum.birthDay < me.birthDay && std::find(mum.children.begin(), mum.children.end(), me.id) != mum.children.end() && c.findRel(mum.id, me.id)->affection > 40); CHECK(c.relationText(me.id, mum.id).find("mother") != std::string::npos, "%s", c.relationText(me.id, mum.id).c_str()); }
      if (o == Origin::Apprentice) CHECK(me.business >= 0 && c.businesses()[static_cast<size_t>(me.business)].kind == BizKind::Smithy);
      if (o == Origin::LastName) CHECK(c.hearth().bought && !c.ancestors(me).empty());
      if (o == Origin::Woods) CHECK(r.myAnimals().size() == 1 && r.craft().wield >= 0); if (o == Origin::Runaway) CHECK(r.guilds().standing[static_cast<size_t>(Hand::Black)] < -40); if (o == Origin::Novice) CHECK(r.magic().known[static_cast<size_t>(School::Mend)] > 20); }
    invariants(c); { Region a; CHECK(a.load(r.save()) && a.hash() == r.hash()); a.advance(2 * kDay); Region b; CHECK(b.load(r.save())); b.advance(2 * kDay); CHECK(a.hash() == b.hash()); }
    size_t talked = 0; for (int day = 0; day < 12; ++day) { r.advance(kDay); for (const Person& p : c.people()) if (p.alive && p.inTown && !p.player) if (const std::string t = c.originTalk(p); !t.empty()) { ++talked; said.insert(t); CHECK(t.find('%') == std::string::npos); } } CHECK(talked > 3, "%s %zu", originName(o), talked);
    if (r.life().line.empty()) { const DeedResult walk = r.travel(s.town == 1 ? 2 : 1); if (walk.ok) { const Town& w = r.town(r.playerTown()); const Person& me = w.people()[static_cast<size_t>(w.player())]; CHECK(me.folk == s.folk && me.family == c.people()[static_cast<size_t>(c.player())].family); } } for (int i = 0; i < r.size(); ++i) invariants(r.town(i));
  }
  printf("%zu things said about it\n", said.size());
}
static void begin_a() { beginning(0, 2); }
static void begin_b() { beginning(1, 2); }
// A war in the Vale, without anybody's help: armies march, towns shut their gates or open them, and it ends.
static void warring(uint64_t from) {
  int fought = 0, sieges = 0, stormed = 0, lifted = 0, opened = 0, folk = 0, longest = 0;
  for (uint64_t seed = from; seed < from + 2; ++seed) {
    Region r = region(seed); r.addPlayer(0, "Ryn", "Ashford"); Strife& s = const_cast<Strife&>(r.strife()); CHECK(r.warDeeds().empty() && r.warText(0).empty() && r.campaign().hosts.empty()); r.advance(kDay); s.reign = Reign::War; s.since = static_cast<int32_t>(r.now() / kDay); s.nextBattle = s.since + 15; s.heat = 95;
    const int before = r.town(0).stats().population; const Campaign& w = r.campaign(); int day = 0, shut = 0;
    for (; day < 340 && s.reign == Reign::War; ++day) {
      r.advance(kDay); CHECK(w.hosts.size() <= 2); bool any = false;
      for (const Host& h : w.hosts) { CHECK(h.men > 50 && h.men < 900 && h.cheer >= 0 && h.cheer <= 100); const Vec2 v = r.where(h, static_cast<double>(r.now())); CHECK(v.x > 0 && v.y > 0 && v.x < 128 && v.y < 128); CHECK(r.hostText(h.side).find(h.captain) != std::string::npos); }
      for (int t = 0; t < r.size(); ++t) { const Hold q = w.hold(t); CHECK(!q.shut || (q.by >= 0 && w.in(t))); any = any || q.shut; if (q.shut) { CHECK(r.minutesBetween(t, t ? 0 : 1) < 0); CHECK(!r.route(t, t ? 0 : 1, true).empty()); } if (w.clash(t)) { const float e = r.battleOdds(t); CHECK(e > 0 && e < 1); } if (q.by >= 0 || q.banner >= 0) CHECK(!r.warText(t).empty()); }
      shut = any ? shut + 1 : 0; longest = std::max(longest, shut); if (day == 25) { Region c; CHECK(c.load(r.save()) && c.hash() == r.hash()); c.advance(2 * kDay); Region e; CHECK(e.load(r.save())); e.advance(2 * kDay); CHECK(c.hash() == e.hash()); for (const Person& p : r.town(0).people()) if (p.alive && p.inTown && !p.player && p.id % 7 == 0) CHECK(!r.town(0).say(p.id, Topic::Crown).empty()); }
    }
    CHECK(s.reign == Reign::Settled && day > 12, "day %d", day); r.advance(2 * kDay); CHECK(w.hosts.empty() && w.clashes.empty() && w.sworn < 0); for (int t = 0; t < r.size(); ++t) { CHECK(w.hold(t).banner < 0 && !w.hold(t).shut); CHECK(t == 0 || r.minutesBetween(0, t) >= 0); invariants(r.town(t)); } CHECK(r.town(0).stats().population > before * 4 / 5);
    fought += w.fought; sieges += w.sieges; stormed += w.stormed; lifted += w.lifted; folk += w.folk; opened += w.taken; printf("%d days, %d battles, %d sieges, %d lifted, %d stormed, %d taken, %d townspeople killed\n", day, w.fought, w.sieges, w.lifted, w.stormed, w.taken, w.folk);
  }
  CHECK(fought >= 4 && sieges >= 2 && opened >= 6 && longest >= 4 && folk < 120, "%d %d %d %d", fought, sieges, opened, longest);
}
static void war_a() { warring(20); }
static void war_b() { warring(41); }
// Everything one person can do about it.
static void enlisted() {
  int did[kWarDeeds] = {}, asked[kWarDeeds] = {}; std::set<std::string> heard; bool ended = false;
  for (uint64_t seed = 1; seed <= 7; ++seed) {
    Region r = region(seed); r.addPlayer(0, "Ryn", "Ashford"); Strife& s = const_cast<Strife&>(r.strife()); Campaign& w = const_cast<Campaign&>(r.campaign()); r.advance(kDay); s.reign = Reign::War; s.since = static_cast<int32_t>(r.now() / kDay); s.nextBattle = s.since + 30; CHECK(!r.warDeed(WarDeed::Line).ok && !r.warDeed(WarDeed::Enlist).ok);
    for (int step = 0; step < 110 * 6 && s.reign == Reign::War; ++step) {
      Town& c = r.at(r.playerTown()); Person& me = const_cast<Person&>(c.people()[static_cast<size_t>(c.player())]); me.injury = 0; me.jailUntilDay = 0; const_cast<Life&>(r.life()).dying = 0; Household& h = const_cast<Household&>(c.households()[static_cast<size_t>(me.household)]); h.coin = 300; h.pantry[static_cast<int>(Good::Flour)] = 30; if (r.wilds().facing >= 0) r.face(Stance::Run);
      for (Host& x : w.hosts) x.regard = std::max(x.regard, seed > 4 ? 60.0f : -10.0f);
      if (!r.campaign().in(r.playerTown()) && !w.hosts.empty() && !r.playerOutside() && step % 6 == 2) { const Host& x = w.hosts[0]; if (x.doing != March::Road && r.minutesBetween(r.playerTown(), x.at) > 0) r.travel(x.at); }
      const auto l = r.warDeeds(); WarDeed pick = WarDeed::Count; for (WarDeed k : l) { const size_t n = static_cast<size_t>(k); ++asked[n]; if (!r.warRefusal(k).empty()) { const DeedResult no = r.warDeed(k); CHECK(!no.ok && !no.text.empty()); continue; } if (k == WarDeed::Leave && step % 90) continue; if (k == WarDeed::OpenGate && step % 9) continue; if (k == WarDeed::Slip && step % 7) continue; if (k == WarDeed::Champion && (!did[static_cast<int>(WarDeed::Line)] || !did[static_cast<int>(WarDeed::Bow)] || !did[static_cast<int>(WarDeed::Stretcher)])) continue; if (k == WarDeed::Enlist && seed % 2 == 0) continue; if (pick == WarDeed::Count || did[n] < did[static_cast<size_t>(pick)]) pick = k; }
      if (pick != WarDeed::Count) { const int was = r.playerTown(); const DeedResult x = r.warDeed(pick); CHECK(!x.text.empty()); if (x.ok) { ++did[static_cast<size_t>(pick)]; if (heard.insert(x.text).second && did[static_cast<size_t>(pick)] <= 2) printf("%s: %s\n", warDeedName(pick), x.text.c_str()); } CHECK(pick == WarDeed::Slip || pick == WarDeed::Terms || r.playerTown() == was); if (pick == WarDeed::Terms && s.reign == Reign::Settled) ended = true; }
      r.advance(240 - static_cast<int>(r.now() % 240));
    }
    for (int i = 0; i < r.size(); ++i) invariants(r.town(i)); Region a; CHECK(a.load(r.save()) && a.hash() == r.hash()); a.advance(2 * kDay); r.advance(2 * kDay); CHECK(a.hash() == r.hash());
  }
  for (int k = 0; k < kWarDeeds; ++k) { printf("%s: %d of %d\n", warDeedName(static_cast<WarDeed>(k)), did[k], asked[k]); CHECK(did[k] > 0, "nobody could ever: %s", warDeedName(static_cast<WarDeed>(k))); } CHECK(ended, "nobody ever made peace");
}
// The same battle, for a game in which the player walks out and stands in it.
static void stoodInLine() {
  for (const WarDeed how : {WarDeed::Line, WarDeed::Bow, WarDeed::Stretcher}) for (int there = 0; there < 2; ++there) {
    Region r = region(4); r.addPlayer(0, "Ryn", "Ashford"); Strife& s = const_cast<Strife&>(r.strife()); Campaign& w = const_cast<Campaign&>(r.campaign()); r.advance(kDay); s.reign = Reign::War; s.since = static_cast<int32_t>(r.now() / kDay); s.nextBattle = s.since + 30;
    const Minute day = r.now() - r.now() % kDay; for (int k = 0; k < 2; ++k) { Host h; h.side = static_cast<int8_t>(k); h.men = 200; h.captain = "Joss Fenwick"; h.at = h.to = 0; w.hosts.push_back(h); } w.clashes.push_back({0, false, 1, day + kDay + 600, {}}); w.next[0] = w.next[1] = 9999;
    CHECK(!r.byArmy() && r.joinRefusal(WarDeed::Walls).size() && !r.joinBattle(WarDeed::Line).ok); w.sworn = 0; const float regard = w.hosts[0].regard;
    Vec2 cell = r.playerCell(); CHECK(r.placeOutside({cell.x + 1.5f, cell.y}) && r.byArmy()); const std::vector<WarDeed> can = r.warDeeds(); CHECK(std::find(can.begin(), can.end(), WarDeed::Leave) != can.end() && std::find(can.begin(), can.end(), WarDeed::Slip) == can.end());
    const Minute was = r.now(); CHECK(r.joinRefusal(how).empty()); const DeedResult in = r.joinBattle(how); CHECK(in.ok && !in.text.empty() && r.now() == was && w.part == static_cast<int>(how) && w.partSide == 0); CHECK(!r.joinBattle(how).ok && !r.warDeed(how).ok);
    { Region c; CHECK(c.load(r.save()) && c.hash() == r.hash() && c.campaign().part == w.part); }
    r.advance(static_cast<int>(day + kDay + 605 - r.now())); CHECK(w.fought == 1 && w.clashes.empty() && w.part == static_cast<int>(how) && w.missed == 0); const Town& c = r.town(0); const float before = c.people()[static_cast<size_t>(c.player())].injury; if (there) { const float now = r.struck(0.1f); CHECK(now > before && now <= 0.95f); }
    const DeedResult out = r.leaveBattle(there, there ? 3 : 0, how == WarDeed::Stretcher ? 4 : 0); CHECK(out.ok && !out.text.empty() && w.part < 0 && w.battles == there && w.missed == 1 - there); if (how == WarDeed::Stretcher && there) CHECK(w.saved == 4); if (!there) { const Host* mine = w.host(0); CHECK(!mine || mine->regard < regard); } CHECK(!r.leaveBattle(true, 0, 0).ok);
    printf("%s, %s: %s\n", warDeedName(how), there ? "there" : "elsewhere", out.text.c_str()); invariants(r.town(0)); Region a; CHECK(a.load(r.save()) && a.hash() == r.hash()); a.advance(kDay); r.advance(kDay); CHECK(a.hash() == r.hash());
  }
}
static void onTheWall() {
  for (const WarDeed how : {WarDeed::Line, WarDeed::Bow, WarDeed::Stretcher}) {
    Region r = region(4); r.addPlayer(0, "Ryn", "Ashford"); Strife& s = const_cast<Strife&>(r.strife()); Campaign& w = const_cast<Campaign&>(r.campaign()); r.advance(kDay); s.reign = Reign::War; s.since = static_cast<int32_t>(r.now() / kDay); s.nextBattle = s.since + 30;
    const Minute day = r.now() - r.now() % kDay; Host h; h.side = 1; h.men = 200; h.captain = "Joss Fenwick"; h.at = h.to = 0; h.doing = March::Siege; w.hosts.push_back(h); w.holds[0].shut = true; w.holds[0].by = 1; w.clashes.push_back({0, true, 1, day + kDay + 600, {}}); w.next[0] = w.next[1] = 9999;
    w.sworn = 1; CHECK(!r.joinRefusal(how).empty() || how == WarDeed::Stretcher, "on both sides of the wall"); w.sworn = -1;
    CHECK(r.joinRefusal(how).empty()); const DeedResult in = r.joinBattle(how); CHECK(in.ok && !in.text.empty() && w.part == static_cast<int>(how) && w.partSide == 0);
    r.advance(static_cast<int>(day + kDay + 605 - r.now())); CHECK(w.fought == 1 && w.clashes.empty() && w.part == static_cast<int>(how)); const DeedResult out = r.leaveBattle(true, 5, 1); CHECK(out.ok && !out.text.empty() && w.part < 0 && w.battles == 1); printf("%s\n", out.text.c_str()); invariants(r.town(0)); Region a; CHECK(a.load(r.save()) && a.hash() == r.hash());
  }
  for (const WarDeed how : {WarDeed::Line, WarDeed::Bow, WarDeed::Stretcher}) {  // and from the other side of it
    Region r = region(4); r.addPlayer(0, "Ryn", "Ashford"); Strife& s = const_cast<Strife&>(r.strife()); Campaign& w = const_cast<Campaign&>(r.campaign()); r.advance(kDay); s.reign = Reign::War; s.since = static_cast<int32_t>(r.now() / kDay); s.nextBattle = s.since + 30;
    const Minute day = r.now() - r.now() % kDay; Host h; h.side = 1; h.men = 200; h.captain = "Joss Fenwick"; h.at = h.to = 0; h.doing = March::Siege; w.hosts.push_back(h); w.holds[0].shut = true; w.holds[0].by = 1; w.clashes.push_back({0, true, 1, day + kDay + 600, {}}); w.next[0] = w.next[1] = 9999;
    w.sworn = 1; Vec2 cell = r.playerCell(); CHECK(r.placeOutside({cell.x + 1.5f, cell.y}) && r.byArmy() && r.joinRefusal(how).empty()); const DeedResult in = r.joinBattle(how); CHECK(in.ok && !in.text.empty() && w.part == static_cast<int>(how) && w.partSide == 1);
    r.advance(static_cast<int>(day + kDay + 605 - r.now())); CHECK(w.fought == 1 && w.clashes.empty() && w.last.storm); const DeedResult out = r.leaveBattle(true, 3, 1); CHECK(out.ok && !out.text.empty() && w.part < 0 && w.battles == 1); printf("%s: %s\n", warDeedName(how), out.text.c_str()); invariants(r.town(0)); Region a; CHECK(a.load(r.save()) && a.hash() == r.hash());
  }
}
static void court_a() { courtYears(3); }
static void court_b() { courtYears(12); }

// Everything the player can do about a crime, their own or somebody else's.
static void verdicts() {
  int solved = 0, named = 0, clues = 0, asked = 0; for (uint64_t seed = 1; seed <= 3; ++seed) {
    Region r = region(seed); r.addPlayer(0, "Ryn", "Ashford"); Justice& j = const_cast<Justice&>(r.justice()); int32_t id = -1; for (int d = 0; d < 120 * 4 && id < 0; ++d) { r.advance(6 * 60); for (const Case& k : j.list) if (k.town == 0 && k.stage == CaseStage::Open && k.kind == Ev::Theft && r.now() - k.when < kDay) id = k.id; }
    CHECK(id > 0, "no theft"); if (id < 0) continue; while (r.now() % kDay / 60 != 11) r.advance(60); const Case* k = j.find(id); if (k->stage != CaseStage::Open) continue; const Id real = k->culprit;
    {  // somebody who sees each thing lying there misses none of it
      Region b; CHECK(b.load(r.save())); const Case* q = b.justice().find(id); CHECK(b.fresh(*q) && !b.pickOut(id, -1).ok && !b.pickOut(id, 99).ok); const int n = static_cast<int>(q->clues.size()); const Minute was = b.now();
      for (int i = n; i-- > 0;) { const DeedResult x = b.pickOut(id, i); CHECK(x.ok && x.text == b.clueText(*b.justice().find(id), b.justice().find(id)->clues[static_cast<size_t>(i)])); } CHECK(b.now() - was <= 3 * n + 3 && b.proof(id, real) >= std::min(1.0f, 0.2f * static_cast<float>(n)) - 0.01f); CHECK(!b.examine(id).ok, "nothing is left"); b.advance(14 * kDay); q = b.justice().find(id); CHECK(!q || !b.fresh(*q)); CHECK(!b.pickOut(id, 0).ok);
    }
    CHECK(r.proof(id, real) < 0.01f && !r.accuse(id, real).ok); for (int i = 0; i < 9; ++i) { const DeedResult x = r.examine(id); CHECK(!x.text.empty()); clues += x.ok; } k = j.find(id); for (const Clue& q : k->clues) CHECK(q.found || k->clues.size() > 3);
    CHECK(r.proof(id, real) >= 0.2f * (float)k->clues.size() - 0.45f); const Town& t = r.town(0); int fit = 0, all = 0; for (const Person& p : t.people()) if (p.alive && p.inTown && !p.visitor && !p.player && t.age(p) >= 14) { ++all; fit += r.proof(id, p.id) >= 0.35f; } CHECK(fit >= 1 && fit < all / 3, "%d of %d fit", fit, all);
    for (const Person& p : t.people()) { if (asked > 14 * (int)seed) break; if (!p.alive || !p.inTown || p.player || p.visitor || p.act.kind == Act::Sleep || (p.id != real && r.proof(id, p.id) < 0.35f)) continue; const DeedResult x = r.question(id, p.id); CHECK(!x.text.empty()); ++asked; }
    k = j.find(id); if (k->stage != CaseStage::Open || !t.people()[(size_t)real].inTown) continue; for (const Statement& q : k->said) named += q.saw; const DeedResult go = r.accuse(id, real); CHECK(go.ok, "%s", go.text.c_str()); if (!go.ok) continue; CHECK(r.testify(id, true).ok && !r.testify(id, true).ok); r.advance(4 * kDay); k = j.find(id); CHECK(k->verdict != Verdict::None, "%d", (int)k->stage); solved += k->verdict == Verdict::Guilty; CHECK(!k->account.empty());
  }
  CHECK(solved >= 1 && clues >= 4, "%d solved, %d clues, %d named", solved, clues, named);
  for (int way = 0; way < 6; ++way) {  // the player's own
    Region r = region(2); r.addPlayer(0, "Ryn", "Ashford"); r.advance(2 * kDay + 11 * 60); Town& c = r.at(0); Justice& j = const_cast<Justice&>(r.justice()); const Id me = c.player(); Id shop = None; for (const Business& b : c.businesses()) if (!b.civic && b.coin > 120 && shop < 0) shop = b.place; const_cast<Household&>(c.households()[(size_t)c.people()[(size_t)me].household]).coin = 400;
    CHECK(c.deed(Deed::Steal, shop).ok); r.sync(); r.advance(60); int32_t id = -1; for (const Case& k : j.list) if (k.culprit == me) id = k.id; CHECK(id > 0); if (id < 0) return; Case& k = const_cast<Case&>(*j.find(id)); if (k.stage != CaseStage::Charged) { k.stage = CaseStage::Charged; k.suspect = me; k.trial = (int32_t)(r.now() / kDay) + 2; } CHECK(r.summons() == id); CHECK(!r.standTrial(Answer::Deny).ok);
    if (way == 5) { r.advance(4 * kDay); CHECK(r.summons() < 0 && c.outcast() && j.find(id)->sentence == Sentence::Exile); continue; }
    while (r.now() / kDay < j.find(id)->trial || r.now() % kDay / 60 < 11) r.advance(60); Id other = None; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.player && !p.visitor && c.age(p) > 20) other = p.id; const DeedResult x = r.standTrial(way == 0 ? Answer::Confess : way == 1 ? Answer::Deny : way == 2 ? Answer::Bribe : Answer::Blame, way == 3 ? other : way == 4 ? me : None);
    if (way == 4) { CHECK(!x.ok); continue; } CHECK(x.ok && !x.text.empty(), "%s", x.text.c_str()); CHECK(r.summons() < 0); if (way == 0) CHECK(j.find(id)->verdict == Verdict::Guilty && !j.find(id)->wrong); printf("%d: %s\n", way, x.text.c_str()); invariants(r.town(0)); Region s; CHECK(s.load(r.save()) && s.hash() == r.hash());
  }
}
// Somebody punished for what they never did can be cleared by whoever finds out who did it.
static void righted() {
  Region r = region(4); r.addPlayer(0, "Ryn", "Ashford"); r.advance(20 * kDay + 11 * 60); Justice& j = const_cast<Justice&>(r.justice()); const Town& c = r.town(0); Id a = None, b = None, shop = None; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.player && !p.visitor && c.age(p) > 20 && c.age(p) < 60 && p.jailUntilDay == 0 && p.household >= 0) { if (a < 0) a = p.id; else if (b < 0 && habitOf(p) != habitOf(c.people()[(size_t)a]) && p.household != c.people()[(size_t)a].household) b = p.id; } for (const Event& e : c.events()) if (e.kind == Ev::Theft && e.origin < 0) shop = e.id;
  CHECK(a >= 0 && b >= 0 && shop >= 0); if (shop < 0) return; const int32_t day = (int32_t)(r.now() / kDay); Case k; k.id = j.next++; k.event = shop; k.culprit = a; k.suspect = b; k.stage = CaseStage::Closed; k.verdict = Verdict::Guilty; k.wrong = true; k.sentence = Sentence::Prison; k.until = day + 30; k.opened = day; k.when = r.now() - kDay; k.place = c.findEvent(shop)->place; for (ClueKind q : {ClueKind::Hair, ClueKind::Tread, ClueKind::Habit}) { const Person& p = c.people()[(size_t)a]; k.clues.push_back({q, q == ClueKind::Hair ? hairOf(p, c.age(p)) : q == ClueKind::Tread ? treadOf(p) : habitOf(p), true, true}); }
  j.list.push_back(k); const_cast<Person&>(c.people()[(size_t)b]).jailUntilDay = day + 30; CHECK(r.accuse(k.id, a).ok); CHECK(r.testify(j.list.back().id, true).ok); const_cast<Case&>(j.list.back()).word = 1; r.advance(3 * kDay); CHECK(j.righted == 1 && c.people()[(size_t)b].jailUntilDay == 0 && j.find(k.id)->verdict == Verdict::Innocent, "%d righted", j.righted);
}
// Every sentence there is gets handed down to somebody, and is carried out.
static void gallows() {
  std::set<int> given; for (uint64_t seed = 1; seed <= 3; ++seed) {
    Region r = region(seed); r.addPlayer(0, "Ryn", "Ashford"); r.advance(25 * kDay); Justice& j = const_cast<Justice&>(r.justice()); const Town& c = r.town(0); int32_t ev = -1; for (const Event& e : c.events()) if (e.kind == Ev::Theft && e.origin < 0) ev = e.id; if (ev < 0) continue; for (const Event& e : c.events()) if (e.id == ev) const_cast<Event&>(e).amount = seed == 1 ? 40.0f : seed == 2 ? 90.0f : 15.0f;  /* what was taken decides the sentence */ const int32_t day = (int32_t)(r.now() / kDay); int n = 0; std::vector<int32_t> mine;
    for (const Person& p : c.people()) { if (n >= 40 || !p.alive || !p.inTown || p.visitor || p.player || c.age(p) < 16 || p.household < 0 || p.jailUntilDay > day || p.id == c.mayor()) continue; Case k; k.id = j.next++; k.event = ev; k.kind = n % 4 == 3 ? Ev::Fire : n % 4 == 2 ? Ev::Theft : Ev::Murdered; k.culprit = k.suspect = p.id; for (const Person& q : c.people()) if (q.alive && q.id != p.id && q.partner >= 0 && n % 2) k.victim = q.id; k.place = c.findEvent(ev)->place; k.stage = CaseStage::Charged; k.opened = day; k.trial = day + 1; k.when = r.now(); k.word = 1; if (n % 2) const_cast<Household&>(c.households()[(size_t)p.household]).coin += 600; j.list.push_back(k); mine.push_back(k.id); ++n; }
    r.advance(2 * kDay); for (int32_t id : mine) { const Case* k = j.find(id); CHECK(k->stage == CaseStage::Closed); const Person& p = c.people()[(size_t)k->suspect]; if (k->verdict != Verdict::Guilty) continue; given.insert((int)k->sentence); if (k->sentence == Sentence::Noose) CHECK(!p.alive); if (k->sentence == Sentence::Exile) CHECK(p.away && r.magic().exile(p.soul)); if (k->sentence == Sentence::Prison) CHECK(p.jailUntilDay == k->until && k->until > day + 5); }
    invariants(c); for (int i = 0; i < 4; ++i) { r.advance(20 * kDay); invariants(c); } Region s; CHECK(s.load(r.save()) && s.hash() == r.hash());
  }
  for (int k = 1; k < (int)Sentence::Count; ++k) CHECK(given.count(k), "nobody was given %s", sentenceName((Sentence)k));
  bool hanged = false; for (uint64_t seed = 1; seed <= 12 && !hanged; ++seed) { Region r = hamlet(seed); r.addPlayer(0, "Ryn", "Ashford"); r.advance(2 * kDay + 11 * 60); Justice& j = const_cast<Justice&>(r.justice()); const Town& c = r.town(0); Case k; k.id = j.next++; k.event = c.events().back().id; k.kind = Ev::Murdered; k.culprit = k.suspect = c.player(); k.stage = CaseStage::Charged; k.opened = k.trial = (int32_t)(r.now() / kDay); k.when = r.now(); k.word = 1; j.list.push_back(k); const DeedResult x = r.standTrial(Answer::Deny); CHECK(x.ok, "%s", x.text.c_str()); if (j.find(k.id)->sentence != Sentence::Noose) continue; hanged = true; r.advance(5 * kDay); CHECK(r.life().line.size() == 1, "still here"); CHECK(r.town(r.playerTown()).player() >= 0); }
  CHECK(hanged);
}
static void year_a() { yearOf(6); }
static void year_b() { yearOf(11); }

// At a stroll of 7 metres a minute, which is what a two hour day needs to look natural, people still get to work, school and supper.
static void strolling() {
  TownConfig c; c.seed = 7; c.population = 600; Town usual(c); c.walkMetresPerMinute = 7; Town t(c); const Id far = (Id)t.places().size() - 1;
  CHECK(t.walkMetresPerMinute() == 7); CHECK(t.travelMinutes(0, far) > usual.travelMinutes(0, far) * 5, "%d and %d", t.travelMinutes(0, far), usual.travelMinutes(0, far));
  Town u = Town(c); u.setWalkMetresPerMinute(75); for (Id p = 0; p < far; p += 7) CHECK(u.travelMinutes(p, far) == usual.travelMinutes(p, far)); u.setWalkMetresPerMinute(-3); CHECK(u.walkMetresPerMinute() == 4);
  int shift = 0, there = 0, pupils = 0; t.advance(5 * kDay);
  for (int k = 0; k < 40 * 48; ++k) {
    t.advance(30); const int m = (int)(t.now() % kDay);
    for (const Person& p : t.people()) { if (!p.alive || !p.inTown) continue; const bool here = p.arriveT <= t.now(); pupils += p.act.kind == Act::School && here; if (p.business < 0 || dateOf(t.now()).weekday == kRestDay || p.illness > 0.3f || p.injury > 0.4f || p.shiftStart > hm(13) || !inWindow(m, p.shiftStart, p.shiftEnd)) continue; ++shift; there += p.act.kind == Act::Work && here; }
  }
  CHECK(there > shift * 8 / 10, "at work %d of %d", there, shift); CHECK(pupils > 5000, "%d", pupils); CHECK(t.stats().avgFood > 45, "%f", t.stats().avgFood);
  Town z; CHECK(z.load(t.save())); CHECK(z.travelMinutes(0, far) == t.travelMinutes(0, far)); z.advance(kDay); t.advance(kDay); CHECK(z.hash() == t.hash());
}

// A game that moves the player itself says where they stand, and talking to whoever is in front of them takes a minute, not a walk.
static void placing() {
  TownConfig c; c.seed = 7; c.population = 600; c.walkMetresPerMinute = 7; Town t(c); CHECK(!t.placePlayer(0)); const Id me = t.addPlayer("Ryn", "Ashford"); t.advance(9 * 60);
  CHECK(!t.placePlayer((Id)t.places().size())); CHECK(!t.playerIsPlaced());
  int still = 0, walking = 0, homeward = 0, seen = 0; auto where = [&]() { return t.people()[(size_t)me].act.place; };
  for (int k = 0; k < 400 && (still < 60 || walking < 60 || homeward < 1); ++k) {
    t.advance(k % 4 ? 7 : 13 * 60 / 4); const Id spot = (Id)(k * 7 % (int)t.places().size()); Minute t0 = t.now(); CHECK(t.placePlayer(spot)); CHECK(t.now() == t0 && where() == spot && t.playerIsPlaced());
    for (Id i = 0; i < (Id)t.people().size(); ++i) { const Person p = t.people()[(size_t)i]; if (i == me || !p.alive || !p.inTown || t.age(p) < 16) continue; const bool moving = p.arriveT > t.now(); if (!moving && (still > walking + 5 || (i + k) % 37)) continue;
      const Id to = p.act.place; const Minute lands = p.arriveT; t0 = t.now(); const std::string s = t.talk(i, Topic::Work); CHECK(t.now() - t0 <= 1, "%s took %d minutes", s.c_str(), (int)(t.now() - t0)); CHECK(!s.empty());
      if (moving) { ++walking; CHECK(where() == spot, "dragged along"); if (p.act.kind == Act::Sleep) { ++homeward; CHECK(s.find("asleep") == std::string::npos); } if (lands > t.now()) CHECK(t.people()[(size_t)i].arriveT == lands && t.people()[(size_t)i].act.place == to, "talk changed their way"); }
      else { ++still; CHECK(where() == to || t.now() != t0); }
      t0 = t.now(); const DeedResult d = t.deed(Deed::Insult, i); CHECK(t.now() - t0 <= 2); if (d.ok && moving && lands > t.now()) for (const Event& e : t.events()) if (e.kind == Ev::Insult && e.b == i && e.t == t0) { ++seen; CHECK(e.place == spot, "the insult happened somewhere else"); }
      break; }
  }
  CHECK(still > 20 && walking > 20 && homeward > 0 && seen > 5, "%d standing, %d walking, %d on the way to bed, %d", still, walking, homeward, seen); invariants(t);
  Town z; CHECK(z.load(t.save())); CHECK(z.playerIsPlaced() && z.hash() == t.hash()); CHECK(t.placePlayer(None)); CHECK(!t.playerIsPlaced());
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); r.advance(9 * 60); CHECK(r.at(0).placePlayer(0)); r.travel(1); for (int k = 0; k < 9 && !r.facingText().empty(); ++k) r.face(Stance::Hide); const int here = r.playerTown(); CHECK(r.town(here).playerIsPlaced()); if (here) CHECK(!r.at(0).placePlayer(1), "in two towns at once");
}

// A game that walks the player itself takes them out of one town, across the map, and into another.
static void roaming() {
  int met = 0, killed = 0, hurt = 0, away = 0, told = 0; float paid = 0;
  for (int seed : {7, 4, 6, 1}) {
    Region r = region(seed); CHECK(!r.placeOutside({5, 5})); CHECK(!r.placePlayer(0).ok); r.addPlayer(0, "Ryn", "Ashford"); r.advance(8 * 60);
    auto me = [&]() -> const Person& { const Town& t = r.town(r.playerTown()); return t.people()[(size_t)t.player()]; }; auto purse = [&]() { return r.town(r.playerTown()).households()[(size_t)me().household].coin; };
    const float n = (float)r.map().n; CHECK(!r.placeOutside({-1, 5})); CHECK(!r.placeOutside({5, n + 1})); CHECK(!r.placeOutside({NAN, 5})); CHECK(!r.playerOutside() && me().inTown);
    for (int trip = 0; trip < 16; ++trip) {
      const int from = r.playerTown(), to = (from + 1 + trip % (r.size() - 1)) % r.size(); const Site &a = r.sites()[(size_t)from], &b = r.sites()[(size_t)to]; const Minute t0 = r.now(); const float coin = purse();
      const Vec2 start = r.playerCell(); CHECK(std::fabs(start.x - (float)a.x) < 1 && std::fabs(start.y - (float)a.y) < 1); CHECK(r.placeOutside(start)); CHECK(r.now() == t0 && r.playerOutside() && r.playerTown() == from && !me().inTown && me().away && purse() == coin);
      for (const Place& p : r.town(from).places()) CHECK(std::find(p.occupants.begin(), p.occupants.end(), me().id) == p.occupants.end(), "still at home"); CHECK(!r.travel(to).ok); CHECK(!r.hunt(r.wilds().bands[0].id, Way::Stalk, 0).ok); CHECK(!r.enter(0, 0, 0).ok); CHECK(!r.at(from).goTo(0).ok);
      const int steps = 60; int faced = 0; for (int k = 1; k <= steps; ++k) {
        const float u = (float)k / steps; CHECK(r.placeOutside({(float)a.x + 0.5f + (float)(b.x - a.x) * u, (float)a.y + 0.5f + (float)(b.y - a.y) * u})); r.advance(4);
        if (r.facingText().empty()) continue; ++met; ++faced; CHECK(r.facingText().find("road") == std::string::npos, "%s", r.facingText().c_str());
        if (trip == 3) { Region z; CHECK(z.load(r.save())); CHECK(z.hash() == r.hash() && z.playerOutside() && z.facingText() == r.facingText()); }
        const float before = me().injury; const int had = r.wilds().killed; const Minute now = r.now(); DeedResult d = r.face((Stance)((met + faced) % 4)); if (!r.facingText().empty()) d = r.face(Stance::Fight); (void)had;
        CHECK(r.now() == now && r.playerOutside() && r.facingText().empty() && !d.text.empty()); if (!d.ok) { ++hurt; CHECK(me().injury > before); } else if (d.text.find("still standing") != std::string::npos) ++killed; r.advance(30); CHECK(r.facingText().empty(), "no rest at all");
      }
      const Minute t1 = r.now(); const float carried = purse(); const DeedResult d = r.placePlayer(to); CHECK(d.ok && r.now() == t1 && !r.playerOutside() && r.playerTown() == to && me().inTown && !me().away); CHECK(purse() >= carried); if (!d.text.empty()) CHECK(purse() > carried); CHECK(r.town(to).playerIsPlaced()); if (trip % 5 == 0) wholeRegion(r); CHECK(r.placePlayer(to).ok);
      if (trip % 6 == 5) { const int k = (to + 1) % r.size(); CHECK(r.placePlayer(k).ok && r.playerTown() == k && r.now() == t1); r.placeOutside({10, 10}); r.advance(0); CHECK(r.placePlayer(k).ok && me().inTown); }
      r.advance(4 * kDay); away += faced > 0;
    }
  }
  // Time in one piece or in many is the same time.
  Region x = region(4), y = region(4); for (Region* r : {&x, &y}) { r->addPlayer(0, "Ryn", "Ashford"); const Band* b = nullptr; for (const Band& q : r->wilds().bands) if (!b && q.kind == Beast::Wolf) b = &q; r->placeOutside({b->x, b->y}); }
  x.advance(900); for (int k = 0; k < 90; ++k) y.advance(10); CHECK(x.facingText() == y.facingText() && x.wilds().dice == y.wilds().dice); for (int t = 0; t < x.size(); ++t) CHECK(x.town(t).hash() == y.town(t).hash());
  // A beast with a price on it, killed out there, is paid for at the first gate and not before.
  Region h = region(7); h.addPlayer(0, "Ryn", "Ashford"); for (int k = 0; k < 200 && h.wilds().bounties.empty(); ++k) h.advance(kDay); CHECK(!h.wilds().bounties.empty()); const_cast<Wilds&>(h.wilds()).craft = 90;  /* whatever it is, they know what they are doing */ const std::vector<uint8_t> kept = h.save();
  for (int k = 0; k < 120 && !told; ++k) {
    Region q; CHECK(q.load(kept)); q.advance(k * 7); const Band* b = nullptr; for (const Bounty& w : q.wilds().bounties) if (!b) b = q.wilds().find(w.band); if (!b) continue; const int32_t id = b->id; auto purse = [&]() { const Town& t = q.town(q.playerTown()); return t.households()[(size_t)t.people()[(size_t)t.player()].household].coin; };
    q.placeOutside({b->x, b->y}); for (int m = 0; m < 60 && q.wilds().facing < 0; ++m) { q.advance(5); if (const Band* w = q.wilds().find(id)) q.placeOutside({w->x, w->y}); } if (q.wilds().facing != id) continue;
    const float before = purse(); if (!q.face(Stance::Fight).ok) continue; CHECK(purse() == before && !q.wilds().find(id)); const DeedResult d = q.placePlayer(q.playerTown()); CHECK(d.ok && !d.text.empty(), "nobody paid"); paid = purse() - before; CHECK(paid > 0); ++told;
  }
  CHECK(told == 1, "no bounty was ever earned");
  CHECK(met >= 5 && hurt >= 1, "met %d, hurt %d, killed %d", met, hurt, killed); printf("64 walks: met something on %d, %d meetings, hurt %d times, %d killed; a bounty of %.0f\n", away, met, hurt, killed, paid);
}

// Every old place can be walked, every lock can be opened from the near side, and every restless name can be learned.
static void depths() {
  std::set<std::string> texts; int places = 0, keepers = 0, trips = 0, lost = 0, dead = 0;
  for (int seed : {7, 3, 11, 5}) {
    const Region r = region(seed); const Depths& w = r.depths(); CHECK(w.delves.size() == r.history().marks.size()); CHECK(w.delves.size() >= 4);
    for (size_t i = 0; i < w.delves.size(); ++i) {
      const Delve& d = w.delves[i]; const int n = (int)d.halls.size(); ++places; CHECK(n >= 6 && n <= 30, "%d halls", n); texts.insert(r.delveText((int)i));
      for (int a = 0; a < n; ++a) for (int b = a + 1; b < n; ++b) CHECK(d.halls[(size_t)a].level != d.halls[(size_t)b].level || d.halls[(size_t)a].gx != d.halls[(size_t)b].gx || d.halls[(size_t)a].gy != d.halls[(size_t)b].gy, "two rooms in one place");
      for (const Gap& g : d.gaps) { const Hall &a = d.halls[(size_t)g.a], &b = d.halls[(size_t)g.b]; const int apart = std::abs(a.gx - b.gx) + std::abs(a.gy - b.gy); CHECK(g.kind == GapKind::Stair ? apart == 0 && std::abs(a.level - b.level) == 1 : apart == 1 && a.level == b.level); }
      auto reach = [&](int without) { std::vector<char> in((size_t)n, 0); in[0] = 1; for (bool more = true; more;) { more = false; for (size_t g = 0; g < d.gaps.size(); ++g) if ((int)g != without && in[(size_t)d.gaps[g].a] != in[(size_t)d.gaps[g].b]) { in[(size_t)d.gaps[g].a] = in[(size_t)d.gaps[g].b] = 1; more = true; } } return in; };
      for (char c : reach(-1)) CHECK(c, "a hall nobody can reach");
      for (size_t g = 0; g < d.gaps.size(); ++g) if (d.gaps[g].kind == GapKind::Locked) { int keys = 0; const auto in = reach((int)g); for (const Relic& q : d.relics) if (q.kind == RelicKind::Key && q.look == g) keys += in[(size_t)q.hall]; CHECK(keys == 1, "%d keys on the near side", keys); }
      for (const Haunt& q : d.haunts) { CHECK(q.hall > 0); if (q.kind != HauntKind::Keeper) continue; ++keepers; bool written = false; for (const Relic& x : d.relics) written |= x.kind == RelicKind::Stone && x.figure == q.figure && x.hall != q.hall; CHECK(written, "a name nobody could find"); }
      for (size_t k = 0; k < d.relics.size(); ++k) { const int id = relicId((int)i, (int)k); CHECK(!r.relicName(id).empty()); CHECK(!r.relicText(id).empty()); texts.insert(r.relicText(id)); const Relic& q = d.relics[k]; if (q.figure >= 0) CHECK(r.history().figures[(size_t)q.figure].house == q.house); }
    }
  }
  CHECK(places > 20 && keepers > 8, "%d places, %d keepers", places, keepers); CHECK(texts.size() > 120, "%zu texts", texts.size());
  Region r = region(7); std::vector<int32_t> last((size_t)r.size(), 0);
  for (int k = 0; k < 420; ++k) { r.advance(kDay); for (int t = 0; t < r.size(); ++t) for (const Event& e : r.town(t).events()) if (e.id > last[(size_t)t]) { last[(size_t)t] = e.id; if (e.kind < Ev::Delved || e.kind > Ev::Returned || e.origin >= 0) continue; trips += e.kind == Ev::Delved; lost += e.kind == Ev::Vanished; dead += e.kind == Ev::Perished; const std::string s = r.town(t).describe(e); CHECK(s.find("old places") == std::string::npos && s.find("Someone") == std::string::npos, "%s", s.c_str()); } if (k % 30 == 0) wholeRegion(r); }
  CHECK(trips >= 5, "%d trips", trips); CHECK(dead <= trips); std::set<std::string> said; for (int t = 0; t < r.size(); ++t) for (Id i = 0; i < 40; ++i) if (r.town(t).people()[(size_t)i].alive) said.insert(r.town(t).say(i, Topic::Depths)); CHECK(said.size() > 40, "%zu answers", said.size());
  printf("%d places, %d keepers, %zu texts; in 420 days %d trips, %d lost, %d dead, %zu things said\n", places, keepers, texts.size(), trips, lost, dead, said.size());
}

// What the gifted do to a region in a year, and what the region does to them.
static void magic() {
  int accused = 0, cleared = 0, banished = 0, back = 0, wonders = 0, curses = 0, haunted = 0, laid = 0, innocent = 0; std::set<std::string> said;
  for (int seed : {7, 3}) {
    Region r = region(seed); const Magic& w = r.magic(); std::set<int> kinds; for (const Mage& g : w.mages) kinds.insert((int)g.school); CHECK(kinds.size() == kSchools, "%zu gifts", kinds.size()); CHECK(w.exiles.size() == 1, "%zu exiles", w.exiles.size());
    float low = 100, high = -100; for (float t : w.temper) { low = std::min(low, t); high = std::max(high, t); } CHECK(high - low > 40, "towns that all think alike: %f to %f", low, high); std::vector<int32_t> last((size_t)r.size(), 0);
    for (int d = 0; d < 336; ++d) {
      r.advance(kDay);
      for (int t = 0; t < r.size(); ++t) for (const Event& e : r.town(t).events()) if (e.id > last[(size_t)t]) {
        last[(size_t)t] = e.id; if (e.kind < Ev::Wonder || e.origin >= 0) continue; const std::string s = r.town(t).describe(e); CHECK(s.size() > 12 && s.find("omeone") == std::string::npos && s.find("  ") == std::string::npos && s.find("omething happened") == std::string::npos, "%s", s.c_str());
        wonders += e.kind == Ev::Wonder; curses += e.kind == Ev::Cursed; accused += e.kind == Ev::Accused; cleared += e.kind == Ev::Cleared; banished += e.kind == Ev::Banished; back += e.kind == Ev::CameBack; haunted += e.kind == Ev::Haunted; laid += e.kind == Ev::Laid;
        if (e.kind == Ev::Banished) { const Person& p = r.town(t).people()[(size_t)e.b]; innocent += w.find(p.soul) == nullptr; CHECK(e.b != r.town(t).mayor() && r.town(t).age(p) >= 18 && p.away, "%s should not have been driven out", p.given.c_str()); CHECK(w.exile(p.soul) != nullptr); }
      }
      for (const Charge& c : w.charges) CHECK(c.due >= (int32_t)(r.now() / kDay)); if (d % 40 == 0) { wholeRegion(r); for (int t = 0; t < r.size(); ++t) for (Id i = 0; i < 60; ++i) { const Person& p = r.town(t).people()[(size_t)i]; if (p.alive && p.inTown) { const std::string s = r.town(t).say(i, Topic::Magic); CHECK(s.size() > 5 && s.find("  ") == std::string::npos, "%s", s.c_str()); said.insert(s); } } }
    }
    CHECK(w.mages.size() >= 8 && w.mages.size() < 40, "%zu gifted", w.mages.size());
  }
  CHECK(wonders > 30 && wonders < 700, "%d wonders", wonders); CHECK(curses >= 4 && curses < 70, "%d curses", curses); CHECK(accused >= 6 && accused < 70, "%d accused", accused); CHECK(cleared >= 2 && banished >= 2 && back >= 2, "%d cleared, %d banished, %d back", cleared, banished, back); CHECK(haunted >= 1 && laid >= 1, "%d hauntings, %d laid", haunted, laid); CHECK(said.size() > 90, "%zu answers", said.size());
  printf("two years: %d wonders, %d curses, %d accused, %d cleared, %d driven out (%d had no gift), %d let back, %d hauntings, %d laid, %zu things said\n", wonders, curses, accused, cleared, banished, innocent, back, haunted, laid, said.size());
}

// The player finds a teacher, learns, is seen, is accused, and answers for it.
static void gifted() {
  Region r = region(3); Magic& w = const_cast<Magic&>(r.magic()); int home = -1; Id teacher = None;
  for (int t = 0; t < r.size() && teacher < 0; ++t) for (const Person& p : r.town(t).people()) if (p.alive && p.inTown && !p.visitor && w.find(p.soul) && w.find(p.soul)->school == School::Mend) { home = t; teacher = p.id; const_cast<Mage*>(w.find(p.soul))->renown = Renown::Known; break; }
  CHECK(teacher >= 0, "nobody known to teach"); r.addPlayer(home, "Ryn", "Ashford"); r.advance(9 * 60); const Town& c = r.town(home); const Id me = c.player(); auto awake = [&](Id i) { return c.people()[(size_t)i].act.kind != Act::Sleep; };
  CHECK(!r.cast(School::Mend, teacher).ok, "a gift from nowhere"); CHECK(!r.learnFrom(teacher).ok, "a stranger was taught"); bool learned = false; int tries = 0;
  for (; tries < 60 && !learned; ++tries) { while (!awake(teacher)) r.advance(60); r.at(home).deed(tries % 3 ? Deed::Compliment : Deed::Gift, teacher, None, 3); r.sync(); learned = r.learnFrom(teacher).ok; r.advance(7 * 60); }
  CHECK(learned && w.known[0] > 0, "never taught in %d tries", tries); CHECK(!r.learnFrom(teacher).ok || w.lesson == c.today(), "taught twice in a day");
  // Mending somebody makes a friend of them, and tires whoever does it.
  int mended = 0, failed = 0; for (int d = 0; d < 60 && mended < 4; ++d) { r.advance(kDay); while (c.now() % kDay < hm(9) || c.now() % kDay > hm(17)) r.advance(60); Id ill = None; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.visitor && !p.player && p.id != teacher && p.illness > 0.3f && p.arriveT <= c.now()) { ill = p.id; break; } if (ill < 0) continue; const float before = c.people()[(size_t)ill].illness, strain = w.strain; const DeedResult a = r.cast(School::Mend, ill); r.sync(); if (a.ok) { ++mended; CHECK(c.people()[(size_t)ill].illness < before); CHECK(!a.text.empty()); } else ++failed; CHECK(w.strain >= strain); }
  CHECK(mended >= 2, "%d mended, %d not", mended, failed); CHECK(w.wonders == mended); while (w.strain <= 70) w.strain += 20; CHECK(!r.castRefusal(School::Mend).empty()); r.advance(5 * kDay); CHECK(r.castRefusal(School::Mend).empty(), "never recovered");
  for (float& v : w.known) v = 100;
  { w.strain = 0; bool any = false; for (int i = 0; i < 12 && !any; ++i) { w.strain = 0; any = c.weather().rain > 0.5f || r.cast(School::Weather, 0).ok; r.sync(); } CHECK(any && c.weather().rain > 0.4f, "it would not rain"); }
  { Id who = None; for (int k = 0; k < 24 && who < 0; ++k, r.advance(60)) for (const Person& p : c.people()) if (p.alive && p.inTown && !p.visitor && !p.player && c.age(p) > 20 && p.act.kind != Act::Sleep && p.arriveT <= c.now()) { who = p.id; break; } std::set<std::string> secrets; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.player && c.age(p) > 16 && p.arriveT <= c.now() && secrets.size() < 12) { w.strain = 0; const DeedResult a = r.cast(School::Sight, p.id); if (a.ok) secrets.insert(a.text); } CHECK(secrets.size() >= 6, "%zu secrets", secrets.size()); }
  { Id dead = None, house = None; for (const Person& p : c.people()) if (!p.alive && p.livesIn == home && p.household >= 0 && c.households()[(size_t)p.household].home >= 0) { dead = p.id; house = c.households()[(size_t)p.household].home; } if (dead >= 0) { w.haunts.clear(); Haunting x; x.id = w.next++; x.town = (int16_t)home; x.who = dead; x.place = house; x.by = teacher; x.known = true; w.haunts.push_back(x); DeedResult a; for (int i = 0; i < 20 && !a.ok; ++i) { w.strain = 0; a = r.cast(School::Dead, x.id); r.sync(); } CHECK(a.ok && w.haunts.empty(), "still here: %s", a.text.c_str()); CHECK(a.text.find(c.fullName(teacher)) != std::string::npos, "the dead kept quiet: %s", a.text.c_str()); } }
  // Somebody says it out loud.
  Id accuser = 5; while (!c.people()[(size_t)accuser].alive || accuser == me) ++accuser; auto charge = [&](Region& q) { Magic& m = const_cast<Magic&>(q.magic()); m.charges.clear(); m.charges.push_back({(int16_t)home, kPlayerSoul, q.town(home).people()[(size_t)accuser].soul, q.town(home).today() + 3}); }; const std::vector<uint8_t> before = r.save();
  charge(r); CHECK(r.chargeText().find("Ashford") == std::string::npos && r.chargeText().size() > 30); DeedResult a = r.answerCharge(Plea::Deny); CHECK(!a.text.empty() && r.chargeText().empty()); CHECK(a.ok != (w.banned(kPlayerSoul, home) != nullptr));
  { Region q; CHECK(q.load(before)); charge(q); const_cast<Magic&>(q.magic()).temper[(size_t)home] = -100; const_cast<Magic&>(q.magic()).dread.push_back({(int16_t)home, kPlayerSoul, 100}); CHECK(!q.answerCharge(Plea::Confess).ok, "a town that hates it forgave"); CHECK(q.town(home).outcast()); int shut = 0, all = 0; for (Id i = 0; i < 80; ++i) { const Person& p = q.town(home).people()[(size_t)i]; if (!p.alive || !p.inTown || q.town(home).age(p) < 5) continue; ++all; const std::string s = q.town(home).say(i, Topic::Work); shut += s.find("not to speak") != std::string::npos || s.find("told to go") != std::string::npos || s.find("straight through") != std::string::npos || s.find("people watching") != std::string::npos || s.find("temple might") != std::string::npos; } CHECK(shut * 10 > all * 7, "%d of %d", shut, all); Region z; CHECK(z.load(q.save())); CHECK(z.hash() == q.hash()); z.advance(3 * kDay); q.advance(3 * kDay); CHECK(z.hash() == q.hash()); q.advance(70 * kDay); CHECK(!q.town(home).outcast(), "never forgiven"); }
  { Region q; CHECK(q.load(before)); charge(q); q.advance(5 * kDay); CHECK(q.magic().banned(kPlayerSoul, home), "silence cost nothing"); wholeRegion(q); }
  // The one they drove out before all this lives alone, and will teach whoever comes up the hill.
  int taught = 0, visits = 0; for (int i = 0; i < (int)w.exiles.size(); ++i) if (w.exiles[(size_t)i].soul != kPlayerSoul && r.hermitMinutes(i) >= 0) { const Mage* g = w.find(w.exiles[(size_t)i].soul); if (g) w.known[(int)g->school] = 0; for (int k = 0; k < 4; ++k) { const Minute t0 = r.now(); const int n = (int)w.exiles.size(); if (i >= n) break; const int far = r.hermitMinutes(i); const DeedResult v = r.visitHermit(i, true); CHECK(!v.text.empty()); if (far > 720) break; ++visits; CHECK(r.now() - t0 >= 2 * far, "a short walk"); taught += v.ok; CHECK(c.people()[(size_t)me].inTown && !c.people()[(size_t)me].away); r.advance(4 * kDay); } break; }
  wholeRegion(r); printf("taught after %d tries, %d mended and %d not, %d visits to a hermit and %d lessons\n", tries, mended, failed, visits, taught);
}

// The Mana leans with what people do, leans back, and never goes all the way. Anyone can learn, from a book or a teacher,
// and put what they know into things, houses and spells of their own.
static void mana() {
  for (int g = 0; g < kSchools; ++g) { const School s = (School)g; CHECK(std::fabs(potency(s, 0) - 1) < 1e-6f && potency(s, 99) < 1.51f && potency(s, 99) > 0.49f && (potency(s, 99) > potency(s, -99)) == (schoolLean(s) > 0)); CHECK(!threads(s).empty() && schoolText(s)[0]); }
  int proper = 0, inclined = 0, grown = 0; float low = 0, high = 0;
  for (uint64_t seed = 1; seed <= 4; ++seed) { Region r = region(seed); const Magic& w = r.magic(); std::set<int> kinds; for (const Mage& g : w.mages) { ++inclined; proper += g.power > 75; kinds.insert((int)g.school); CHECK(g.reach >= g.power && g.taughtBy != g.soul); } CHECK(kinds.size() == (size_t)kSchools, "%zu schools", kinds.size());
    for (int t = 0; t < r.size(); ++t) for (const Person& p : r.town(t).people()) grown += p.alive && p.inTown && !p.visitor; CHECK(r.town(0).manaWarden() >= 0 && r.town(0).jobTitle(r.town(0).people()[(size_t)r.town(0).manaWarden()]) == "Mana-warden" && r.town(0).say(r.town(0).manaWarden(), Topic::Magic).find("chalk") != std::string::npos);
    if (seed < 3) for (int d = 0; d < 120; ++d) { r.advance(kDay); low = std::min(low, w.mana); high = std::max(high, w.mana); CHECK(std::fabs(w.mana) < 99); } }
  CHECK(inclined > grown / 160 && inclined < grown / 70 && proper >= 4 && proper < grown / 500, "%d mages of %d, %d of them proper", inclined, grown, proper);
  Region r = region(3); r.addPlayer(0, "Ryn", "Ashford"); r.advance(9 * 60); Magic& w = const_cast<Magic&>(r.magic()); Town& c = r.at(0); const Id me = c.player(); Household& purse = const_cast<Household&>(c.households()[(size_t)c.people()[(size_t)me].household]); purse.coin = 500;
  // Books cost money once, teach once a day, and run out.
  CHECK(!r.cast(School::Ward, 0).ok && !r.study(School::Count).ok); const float coin = purse.coin; CHECK(r.study(School::Ward).ok && w.known[(int)School::Ward] > 0 && purse.coin == coin - 18 && !r.study(School::Ward).ok); int nights = 1; for (; nights < 200; ++nights) { r.advance(kDay); purse.coin = 500; if (!r.study(School::Ward).ok) break; } CHECK(nights > 10 && nights < 60 && w.known[(int)School::Ward] <= 45, "a book lasted %d nights", nights);
  auto until = [&](auto f) { DeedResult a; for (int i = 0; i < 30 && !a.ok; ++i) { w.strain = 0; a = f(); CHECK(!a.text.empty()); } return a; };
  for (float& k : w.known) k = 80; auto find = [&](PlaceKind k) { for (const Place& p : c.places()) if (p.kind == k && (p.outdoor || p.usable())) return p.id; return (Id)None; }; const Id square = find(PlaceKind::Square), temple = find(PlaceKind::Temple), farm = find(PlaceKind::Farm);
  c.goTo(square); CHECK(!r.cast(School::Ward, 0).ok, "walls round a square"); CHECK(!r.cast(School::Grow, 0).ok); c.goTo(temple); const float was = w.mana; const DeedResult a = until([&] { return r.cast(School::Ward, 0); }); CHECK(a.ok && a.text.find("gold") != std::string::npos && c.warded(temple) > 0.5f && w.mana > was, "%s", a.text.c_str());
  int lit = 0; for (int i = 0; i < 40; ++i) { c.igniteBuilding(temple); const Place& pl = c.places()[(size_t)temple]; lit += pl.fire > 0; const_cast<Place&>(pl).fire = 0; } CHECK(lit < 25, "a ward let %d of 40 fires in", lit);
  if (farm >= 0) { c.goTo(farm); const Business& b = c.businesses()[(size_t)c.places()[(size_t)farm].business]; const float before = b.stock[(int)Good::Vegetables]; CHECK(until([&] { return r.cast(School::Grow, 0); }).ok && b.stock[(int)Good::Vegetables] > before + 5); }
  CHECK(until([&] { return r.cast(School::Glamour, 0); }).ok && w.shining > (int)(r.now() / 60)); r.advance(8 * 60); CHECK(w.shining < (int)(r.now() / 60));
  // Something made, with something in it.
  Craft& k = const_cast<Craft&>(r.craft()); Thing t; t.form = Form::Cloak; t.parts = {{Stuff::Wool, 1}}; t.count = 2; t.work = 0.6f; t.id = k.next++; k.things.push_back(t); const int id = t.id; CHECK(!r.enchant(id, School::Enchant).ok && !r.enchant(9999, School::Ward).ok); const DeedResult e = until([&] { return r.enchant(id, School::Ward); }); CHECK(e.ok && k.things.size() == 2 && k.find(id)->count == 1, "%s", e.text.c_str()); const int charm = k.things.back().id;
  CHECK(k.find(charm)->charm == (int8_t)School::Ward && r.charmed(School::Ward) <= 0); r.useThing(charm); CHECK(r.charmed(School::Ward) > 0.3f && r.charmed(School::Fire) <= 0); CHECK(!r.enchant(charm, School::Fire).ok, "two charms in one cloak");
  // A spell nobody has cast before.
  CHECK(!r.invent(School::Dead, School::Mend, "No").ok && !r.invent(School::Mend, School::Weather, "").ok); DeedResult made; for (int i = 0; i < 30 && !made.ok; ++i) { r.advance(kDay); w.strain = 0; made = r.invent(School::Ward, School::Glamour, "Good Neighbours"); } CHECK(made.ok && w.spells.size() == 1 && !r.invent(School::Glamour, School::Ward, "Again").ok); CHECK(!r.castSpell(3, 0).ok);
  while (c.now() % kDay < hm(10) || c.now() % kDay > hm(12)) r.advance(60); c.goTo(temple); w.wards.clear(); w.shining = 0; const DeedResult both = until([&] { return r.castSpell(0, -1); }); CHECK(both.ok && c.warded(temple) > 0 && w.shining > 0 && w.spells[0].skill > 40, "%s", both.text.c_str());
  // Cruelty pulls it one way and kindness the other, and it gets harder the further it goes.
  w.mana = 0; Id foe = None; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.visitor && !p.player && c.age(p) > 20 && p.act.kind != Act::Sleep) { foe = p.id; break; } CHECK(until([&] { return r.cast(School::Curse, foe); }).ok && w.mana < -0.5f, "%f", w.mana);
  Region q; CHECK(q.load(r.save()) && q.hash() == r.hash() && q.charmed(School::Ward) > 0.3f && q.magic().spells.size() == 1); q.advance(3 * kDay); r.advance(3 * kDay); CHECK(q.hash() == r.hash()); wholeRegion(q);
  w.mana = -95; for (int d = 0; d < 80; ++d) r.advance(kDay); CHECK(w.mana > -90, "the Keepers did nothing: %f", w.mana);
  printf("%d mages among %d people, %d of them proper; the Mana went from %.0f to %.0f; a book lasted %d nights\n%s\n%s\n", inclined, grown, proper, low, high, nights, a.text.c_str(), both.text.c_str());
}

// Someone goes into everything within reach, carefully, and lives by what they find.
static void delver() {
  Region r = region(5); r.addPlayer(0, "Ryn", "Ashford"); r.advance(8 * 60); const Depths& w = r.depths(); int entered = 0, halls = 0, fights = 0, named = 0, wrong = 0, sold = 0, given = 0, opened = 0, saved = 0, hurt = 0; float top = 0;
  auto me = [&]() -> const Person& { const Town& t = r.town(r.playerTown()); return t.people()[(size_t)t.player()]; };
  CHECK(!r.enter(-1, 0, 0).ok); CHECK(!r.enter(999, 0, 0).ok); CHECK(!r.step(1, true).ok); CHECK(!r.search().ok); CHECK(!r.stand(Stance::Run).ok); CHECK(!r.leaveDeep().ok); CHECK(r.hallText().empty());
  auto face = [&]() {
    for (int k = 0; k < 6 && w.inside >= 0 && (w.haunt >= 0 || w.band >= 0); ++k) {
      CHECK(!r.deepFacing().empty()); CHECK(!r.step(0, false).ok); CHECK(!r.leaveDeep().ok); for (int s = 0; s < 4; ++s) { const float p = r.deepOdds((Stance)s); CHECK(p > 0 && p < 1); }
      const std::vector<int32_t> names = r.namesKnown(); const bool keeper = w.haunt >= 0 && w.delves[(size_t)w.inside].haunts[(size_t)w.haunt].kind == HauntKind::Keeper; bool quiet = false;
      if (keeper) for (int32_t f : names) { const DeedResult d = r.speakName(f); CHECK(!d.text.empty()); if (d.ok) { ++named; quiet = true; break; } ++wrong; }
      if (quiet) break;
      ++fights; r.stand(r.deepOdds(Stance::Fight) > 0.45f ? Stance::Fight : k % 2 ? Stance::Run : Stance::Hide);
    }
  };
  for (int place = 0; place < (int)w.delves.size() * 2 && place < 60; ++place) {
    const int mark = place % (int)w.delves.size(); if (me().injury > 0.25f) { const float was = me().injury; r.advance(12 * kDay); CHECK(me().injury < was - 0.2f, "wounds never close"); } { const int h = (int)(r.now() % kDay) / 60; if (h < 8 || h > 12) r.advance(((33 - h) % 24) * 60); }
    int near = -1, best = 1 << 20; for (int t = 0; t < r.size(); ++t) if (t != r.playerTown() && r.minutesBetween(r.playerTown(), t) > 0 && r.minutesBetween(r.playerTown(), t) < best) { best = r.minutesBetween(r.playerTown(), t); near = t; }
    if (r.delveMinutes(mark) > 420) { if (place % 5 == 0 && near >= 0) { r.travel(near); for (int k = 0; k < 4 && !r.facingText().empty(); ++k) r.face(Stance::Run); } continue; }
    const float coin = r.town(r.playerTown()).households()[(size_t)me().household].coin; const DeedResult in = r.enter(mark, coin > 200 ? 2 : 0, coin > 30 ? 6 : 0); if (!in.ok) { CHECK(!in.text.empty()); continue; }
    ++entered; CHECK(w.inside == mark && !me().inTown && me().away); wholeRegion(r); CHECK(!r.travel(near).ok); CHECK(!r.at(r.playerTown()).goTo(0).ok);
    if (entered == 2) { Region z; CHECK(z.load(r.save())); CHECK(z.hash() == r.hash()); z.advance(300); Region y; CHECK(y.load(r.save())); y.advance(300); CHECK(z.hash() == y.hash()); z.advance(5 * kDay); CHECK(z.depths().inside < 0, "still inside after five days"); wholeRegion(z); }
    const Delve& d = w.delves[(size_t)mark]; std::set<int> done;
    for (int turn = 0; turn < 90 && w.inside >= 0; ++turn) {
      face(); if (w.inside < 0) break; if (w.haunt >= 0 || w.band >= 0) continue;
      if (done.insert(w.at).second) { ++halls; CHECK(r.hallText().size() > 20); for (int k = 0; k < 2 && w.inside >= 0 && w.haunt < 0 && w.band < 0; ++k) r.search(); if (w.inside < 0) break; face(); if (w.inside < 0) break; if (r.freeTrapped().ok) ++saved; }
      if (w.haunt >= 0 || w.band >= 0) continue;
      for (size_t k = 0; k < d.relics.size(); ++k) if (d.relics[k].hall == w.at && !d.relics[k].hidden && d.relics[k].held == Held::There) { r.readRelic(relicId(mark, (int)k)); if (d.relics[k].kind != RelicKind::Stone) CHECK(r.take(relicId(mark, (int)k)).ok); }
      for (size_t g = 0; g < d.gaps.size() && w.inside >= 0; ++g) if (d.gaps[g].shut && d.gaps[g].kind != GapKind::Hidden && (d.gaps[g].a == w.at || d.gaps[g].b == w.at)) opened += r.force((int)g).ok;
      if (w.inside < 0) break; if (me().injury > 0.5f || w.light < 30) break;
      // the nearest hall not yet looked into, by open ways
      std::vector<int> from(d.halls.size(), -2), q{w.at}; from[(size_t)w.at] = -1; int goal = -1; for (size_t k = 0; k < q.size() && goal < 0; ++k) for (const Gap& g : d.gaps) if (!g.shut && (g.a == q[k] || g.b == q[k])) { const int o = g.a == q[k] ? g.b : g.a; if (from[(size_t)o] != -2) continue; from[(size_t)o] = q[k]; q.push_back(o); if (!done.count(o)) { goal = o; break; } }
      if (goal < 0) break; while (from[(size_t)goal] != w.at) goal = from[(size_t)goal]; const DeedResult s = r.step(goal, turn % 4 != 3); CHECK(s.ok, "%s", s.text.c_str());
    }
    for (int k = 0; k < 40 && w.inside >= 0; ++k) { face(); if (w.inside >= 0 && r.leaveDeep().ok) break; }
    CHECK(w.inside < 0, "never got out"); CHECK(me().inTown && !me().away && me().alive); wholeRegion(r); hurt += me().injury > 0.3f;
    for (int i = 0; i < (int)w.delves.size(); ++i) for (size_t k = 0; k < w.delves[(size_t)i].relics.size(); ++k) { const Relic& q = w.delves[(size_t)i].relics[k]; const int id = relicId(i, (int)k); if (q.held != Held::Carried || q.kind == RelicKind::Key) continue;
      Id kin = None; const Town& t = r.town(r.playerTown()); if (q.house >= 0) for (const Person& p : t.people()) if (p.alive && p.inTown && !p.visitor && !p.player && p.house == q.house && p.act.kind != Act::Sleep && t.age(p) > 15) { kin = p.id; break; }
      if (kin >= 0 && k % 2 == 0) { const Rel* b = t.findRel(kin, t.player()); const float was = b ? b->affection : 0; if (r.giveRelic(id, kin).ok) { ++given; const Rel* a = r.town(r.playerTown()).findRel(kin, t.player()); CHECK(a && a->affection > std::min(was + 15, 90.0f)); CHECK(q.held == Held::Gone); CHECK(!r.giveRelic(id, kin).ok); } }
      else { const float had = t.households()[(size_t)me().household].coin; if (r.sellRelic(id).ok) { ++sold; CHECK(t.households()[(size_t)me().household].coin > had); CHECK(!r.sellRelic(id).ok); } } }
    top = std::max(top, w.nerve);
  }
  CHECK(entered >= 8 && halls > 60, "%d places, %d halls", entered, halls); CHECK(named >= 1, "nobody laid to rest, %d wrong names", wrong); CHECK(sold >= 3 && given >= 2, "%d sold, %d given", sold, given); CHECK(opened >= 3); CHECK(top > 15); Region z; CHECK(z.load(r.save())); CHECK(z.hash() == r.hash());
  printf("%d places entered, %d halls, %d fights, %d laid to rest, %d opened, %d sold, %d given back, %d saved, %d times badly hurt, nerve %.0f\n", entered, halls, fights, named, opened, sold, given, saved, hurt, top);
}

// The same places, for somebody the game has already walked to the door. They come out where they went in.
static void wayfarer() {
  Region r = region(5); r.addPlayer(0, "Ryn", "Ashford"); r.advance(8 * 60); const Depths& w = r.depths(); int entered = 0, halls = 0, out = 0;
  auto me = [&]() -> const Person& { const Town& t = r.town(r.playerTown()); return t.people()[(size_t)t.player()]; }; auto flee = [&]() { for (int k = 0; k < 8 && !r.facingText().empty(); ++k) r.face(Stance::Run); return r.facingText().empty(); };
  for (int mark = 0; mark < (int)w.delves.size() && entered < 14; ++mark) {
    const Mark& m = r.history().marks[(size_t)mark]; if (me().injury > 0.2f) { CHECK(r.placePlayer(0).ok); r.advance(12 * kDay); } const Vec2 door{(float)m.x + 0.9f, (float)m.y + 0.2f}; CHECK(r.placeOutside({door.x > 4 ? door.x - 3 : door.x + 3, door.y})); CHECK(!r.enter(mark, 0, 0).ok, "from far off"); CHECK(r.placeOutside(door));
    if (!flee()) continue;
    const float coin = r.town(r.playerTown()).households()[(size_t)me().household].coin; const int torches = coin > 20 ? 4 : 0; const Minute t0 = r.now(); CHECK(!r.enter(mark, 1, 0).ok, "helpers out of nowhere"); const DeedResult in = r.enter(mark, 0, torches); if (!in.ok) { CHECK(!in.text.empty()); continue; }
    ++entered; CHECK(w.inside == mark && r.now() == t0 && r.playerOutside() && me().away && !me().inTown); CHECK(!r.placeOutside(door) && !r.placePlayer(0).ok); wholeRegion(r);
    { Region z; CHECK(z.load(r.save()) && z.hash() == r.hash()); z.advance(300); r.advance(300); CHECK(z.hash() == r.hash() && r.facingText().empty(), "met by something from outside"); if (entered == 2) { z.advance(5 * kDay); CHECK(z.depths().inside < 0 && z.playerOutside()); wholeRegion(z); } }
    const Delve& d = w.delves[(size_t)mark];
    for (int turn = 0; turn < 60 && w.inside >= 0; ++turn) { if (w.haunt >= 0 || w.band >= 0) { r.stand(r.deepOdds(Stance::Fight) > 0.45f ? Stance::Fight : turn % 2 ? Stance::Run : Stance::Hide); continue; } const int k = turn * 7 % (int)d.gaps.size(); const Gap g = d.gaps[(size_t)k]; if (g.a != w.at && g.b != w.at) continue; if (g.shut) { r.force(k); continue; } halls += r.step(g.a == w.at ? g.b : g.a, true).ok; }
    for (int k = 0; k < 60 && w.inside >= 0; ++k) { if (w.haunt >= 0 || w.band >= 0) { r.stand(k % 2 ? Stance::Run : Stance::Hide); continue; } out += r.leaveDeep().ok; }
    CHECK(w.inside < 0 && r.playerOutside() && me().away && !me().inTown && me().alive); CHECK(std::fabs(r.playerCell().x - door.x) < 0.01f); wholeRegion(r); CHECK(r.placeOutside(door));
  }
  CHECK(r.placePlayer(1).ok && !r.playerOutside() && me().inTown); wholeRegion(r); CHECK(entered >= 8 && halls > 8 && out > 4, "%d entered, %d halls, %d left", entered, halls, out); printf("%d places entered on foot, %d halls, walked out of %d\n", entered, halls, out);
}

// People who say they will come along, walk out of the gate with the player, go down with them, and are home again afterwards.
static void fellows() {
  Region r = region(5); r.addPlayer(0, "Ryn", "Ashford"); r.advance(9 * 60); const Depths& w = r.depths(); const Town& c = r.town(0); auto me = [&]() -> const Person& { return c.people()[(size_t)c.player()]; };
  auto coin = [&]() -> float& { return const_cast<float&>(c.households()[(size_t)me().household].coin); }; coin() = 500; auto ask = [&](size_t want) { int no = 0; for (size_t i = 0; i < c.people().size() && w.company.size() < want; ++i) { const DeedResult d = r.askAlong((Id)i); CHECK(!d.text.empty()); no += !d.ok; } return no; };
  CHECK(!r.askAlong(c.player()).ok && !r.askAlong(-1).ok && !r.askAlong(99999).ok); const int no = ask(3); CHECK(w.company.size() == 3 && no > 3, "%d said no", no); CHECK(!r.askAlong(w.company[0]).ok && !r.companyOut()); for (Id i : w.company) CHECK(c.people()[(size_t)i].inTown); wholeRegion(r);
  CHECK(r.sendBack(w.company[2]).ok && w.company.size() == 2); const std::vector<Id> two = w.company; float fee = 0; for (Id i : two) fee += r.companyFee(i); const float had = coin();
  // One step outside and back again costs nothing more, and breaks no promise.
  const Mark& m = r.history().marks[0]; const Vec2 door{(float)m.x + 0.9f, (float)m.y + 0.2f}; CHECK(r.placeOutside(door) && r.companyOut() && w.company == two); CHECK(std::fabs(had - fee - coin()) < 0.01f); for (Id i : two) CHECK(c.people()[(size_t)i].away); wholeRegion(r);
  CHECK(r.placePlayer(0).ok && !r.companyOut() && w.company == two); for (Id i : two) CHECK(c.people()[(size_t)i].inTown && !c.people()[(size_t)i].away); wholeRegion(r); { Region z; CHECK(z.load(r.save()) && z.hash() == r.hash() && z.sendBack(two[0]).ok); wholeRegion(z); }
  CHECK(r.placeOutside(door)); CHECK(std::fabs(had - fee - coin()) < 0.01f, "paid twice"); for (int k = 0; k < 8 && !r.facingText().empty(); ++k) r.face(Stance::Run);
  const DeedResult in = r.enter(0, 0, 4); CHECK(in.ok && w.party == two, "%s", in.text.c_str()); if (!in.ok) return; wholeRegion(r); std::string said; const float sore = r.deepStruck(two[0], 0.2f, said); CHECK(sore > 0.15f && sore < 0.5f && said.empty()); CHECK(r.deepStruck(me().id, 0.2f, said) == 0); const float mine = me().injury; r.deepMauled(0.1f, said); CHECK(me().injury > mine, "somebody else was hurt instead");
  { Region z; CHECK(z.load(r.save()) && z.hash() == r.hash()); int dead = 0, down = 0; for (int k = 0; k < 40; ++k) { Region q; CHECK(q.load(r.save())); q.advance(k); std::string t; float h = 0; const_cast<Depths&>(q.depths()).dice += (uint64_t)k * 977; for (int j = 0; j < 9 && h >= 0 && h <= 0.75f; ++j) h = q.deepStruck(two[1], 0.2f, t); dead += h < 0; down += h > 0.75f; CHECK(!t.empty()); for (int j = 0; j < 40 && q.depths().inside >= 0; ++j) { if (q.depths().haunt >= 0 || q.depths().band >= 0) q.stand(Stance::Run); else q.leaveDeep(); } wholeRegion(q); CHECK(q.placePlayer(0).ok); CHECK(q.depths().company.empty()); q.advance(2 * kDay); wholeRegion(q); CHECK(q.town(0).people()[(size_t)two[1]].alive == (h >= 0)); } CHECK(down > 20 && dead > 0 && dead < 12, "%d down, %d dead", down, dead); z.advance(5 * kDay); CHECK(z.depths().inside < 0 && z.companyOut()); wholeRegion(z); }
  for (int k = 0; k < 60 && w.inside >= 0; ++k) { if (w.haunt >= 0 || w.band >= 0) r.stand(k % 2 ? Stance::Run : Stance::Hide); else r.leaveDeep(); }
  CHECK(w.inside < 0 && r.companyOut() && !w.company.empty()); const Id one = w.company[0]; const Rel* q = c.findRel(one, c.player()); const float was = q ? q->affection : 0; const DeedResult back = r.placePlayer(0); CHECK(back.ok && back.text.find("gate") != std::string::npos, "%s", back.text.c_str()); CHECK(w.company.empty() && c.people()[(size_t)one].inTown && c.findRel(one, c.player())->affection > was); wholeRegion(r); r.advance(5 * kDay); wholeRegion(r);
  // Somebody from another town goes home when the player walks into this one. A promise doesn't last for ever, and nobody comes who can't be paid.
  coin() = 500; ask(1); CHECK(w.company.size() == 1); CHECK(r.placeOutside(door) && r.companyOut()); const Id far = w.company[0]; CHECK(r.placePlayer(1).ok && w.company.empty() && c.people()[(size_t)far].inTown); wholeRegion(r);
  CHECK(r.placePlayer(0).ok); ask(1); r.advance(4 * kDay); CHECK(r.placeOutside(door) && !r.companyOut() && w.company.empty()); CHECK(r.placePlayer(0).ok); ask(1); if (r.companyFee(w.company[0]) > 0) { coin() = 3; CHECK(r.placeOutside(door) && !r.companyOut()); CHECK(c.people()[(size_t)far].alive); } wholeRegion(r); printf("%d said no before three said yes\n", no);
}

static Region hamlet(uint64_t seed) { RegionConfig c; c.seed = seed; c.towns = 1; c.villages = 2; return Region(c); }  // small enough to live a whole life in

static void lifeOf(uint64_t seed) {
  {
    Region r = hamlet(seed); r.addPlayer(1, "Ryn", "Ashford"); if (seed == 8) r.setPlayerBody(true); Lived l{r}; r.advance(9 * 60); const Town& c = r.town(1); const Id me = c.player();
    CHECK(r.homeTown() == -1); CHECK(!r.at(1).sleepAtHome().ok); CHECK(!r.at(1).workShift().ok); CHECK(!r.at(1).adopt().ok); CHECK(!r.takeHome(-1, true).ok); CHECK(!r.takeHome(0, true).ok); CHECK(!r.suit(Suit::PartWays, 3).ok); CHECK(!r.suit(Suit::AskOut, -4).ok); CHECK(r.heirs().empty()); CHECK(!r.nameHeir(12).ok && !r.handOver(12).ok);
    // A room, and what happens when nobody pays for it.
    Id room = l.house(false); CHECK(room >= 0); DeedResult d = r.takeHome(room, false); CHECK(d.ok, "%s", d.text.c_str()); CHECK(c.playerHome() == room && c.places()[(size_t)room].household == l.me().household); { Region q; CHECK(q.load(r.save())); Lived k{q}; k.coin() = 0; q.advance(16 * kDay); CHECK(q.town(1).playerHome() == room); k.coin() = 0; for (int i = 0; i < 27; ++i) { k.coin() = 0; q.advance(kDay); } CHECK(q.town(1).playerHome() == None, "nobody ever asked for the rent"); wholeRegion(q); }
    CHECK(l.job(), "nobody would hire"); const Id b = l.me().business; const float had = l.coin(); l.until(hm(9)); d = r.at(1).workShift(); r.sync(); CHECK(d.ok && l.coin() > had, "%s", d.text.c_str()); d = r.at(1).workShift(); r.sync(); CHECK(d.ok); CHECK(!r.at(1).workShift().ok, "a third shift"); CHECK(!r.at(1).workRefusal().empty());
    { Region q; CHECK(q.load(r.save())); Lived w{q}; for (int y = 0; y < 2; ++y) { w.until(hm(8)); } Town& u = q.at(1); CHECK(u.workRefusal().empty(), "%s", u.workRefusal().c_str()); const Id post = u.businesses()[(size_t)b].workplace >= 0 ? u.businesses()[(size_t)b].workplace : u.businesses()[(size_t)b].place; Id off = None; for (const Place& p : u.places()) if (p.id != post && p.id != u.businesses()[(size_t)b].place && p.usable()) off = p.id; u.placePlayer(off); CHECK(!u.workByHand(20, 1).ok); u.placePlayer(post); const float purse = w.coin(), know = w.me().skill[(int)u.businesses()[(size_t)b].kind]; int pieces = 0, remarks = 0; while (u.workRefusal().empty() && pieces < 60) { const Minute t0 = u.now(); const DeedResult z = u.workByHand(20, pieces % 3 * 0.5f); CHECK(z.ok && u.now() - t0 == 20 && u.people()[(size_t)u.player()].act.place == post, "%s", z.text.c_str()); remarks += z.text.size() > 14; ++pieces; }
      CHECK(pieces == 24 && w.coin() > purse + 5 && w.me().skill[(int)u.businesses()[(size_t)b].kind] > know, "%d pieces", pieces); CHECK(!u.workShift().ok); q.sync(); CHECK(q.load(q.save())); printf("%d pieces, %d remarks\n", pieces, remarks); }
    l.until(hm(21)); d = r.at(1).sleepAtHome(); r.sync(); CHECK(d.ok && (int)(r.now() % kDay) == hm(7), "%s", d.text.c_str()); wholeRegion(r);
    const float before = l.me().skill[(int)c.businesses()[(size_t)b].kind]; r.advance(20 * kDay); CHECK(l.me().business == b && l.me().skill[(int)c.businesses()[(size_t)b].kind] > before + 1, "they did not turn up"); r.at(1).setRegularHours(false); r.advance(20 * kDay); CHECK(l.me().business != b, "paid for nothing"); r.at(1).setRegularHours(true);
    // Somebody.
    l.coin() = 900; const Id love = l.sweetheart(); CHECK(love >= 0, "nobody would have them, %d refusals", l.refused); if (love < 0) return; CHECK(r.loveTown() == 1 && !r.suit(Suit::AskOut, love).ok); CHECK(!r.suit(Suit::Propose, love).ok, "on the first day");
    { Region q; CHECK(q.load(r.save())); q.advance(60 * kDay); CHECK(q.town(1).people()[(size_t)me].bond != Bond::Betrothed && q.town(1).people()[(size_t)me].bond != Bond::Married, "engaged without asking"); }
    CHECK(l.marry(love), "never married"); CHECK(c.people()[(size_t)love].family == "Ashford" && l.me().family == "Ashford"); CHECK(c.people()[(size_t)love].household == l.me().household); wholeRegion(r); CHECK(!r.heirs().empty());
    if (c.playerHome() < 0 || c.places()[(size_t)c.playerHome()].tw * c.places()[(size_t)c.playerHome()].th < 16) { l.coin() += 600; const Id big = l.house(true); if (big >= 0) { d = r.takeHome(big, true); CHECK(d.ok, "%s", d.text.c_str()); CHECK(c.people()[(size_t)love].household == l.me().household && c.playerHome() == big); } } CHECK(!r.at(1).leaveHome().ok);
    CHECK(!r.takeHome(l.house(true), false).ok);
    // Going away does not take the house, the family or all of the money with them.
    { const Id home = c.playerHome(); l.coin() = 500; r.travel(0); for (int k = 0; k < 9 && r.playerTown() != 0; ++k) { if (!r.facingText().empty()) r.face(Stance::Run); else r.travel(0); r.advance(60); } CHECK(r.playerTown() == 0); CHECK(l.coin() < 420 && l.coin() > 20, "%f", l.coin()); CHECK(c.playerHome() == home && r.homeTown() == 1); CHECK(!r.takeHome(l.house(true), true).ok, "two families"); r.advance(3 * kDay); for (int k = 0; k < 9 && r.playerTown() != 1; ++k) { if (!r.facingText().empty()) r.face(Stance::Run); else r.travel(1); r.advance(60); } { const Id own = c.people()[(size_t)love].business; const bool shop = own >= 0 && c.businesses()[(size_t)own].owner == love; CHECK(r.playerTown() == 1 && l.coin() > (shop ? 200 : 300), "%f", l.coin()); } wholeRegion(r); }
    // Children, if they are wanted.
    r.at(1).setHopes(false); { Region q; CHECK(q.load(r.save())); q.advance(120 * kDay); CHECK(q.town(1).people()[(size_t)me].children.size() == l.me().children.size(), "a child nobody asked for"); }
    r.at(1).setHopes(true); l.coin() = 900; l.until(hm(10)); d = r.at(1).adopt(); r.sync(); CHECK(d.ok, "%s", d.text.c_str()); CHECK(!r.at(1).adopt().ok); CHECK(!l.me().children.empty() && c.playersChild(l.me().children[0]) && c.people()[(size_t)l.me().children[0]].household == l.me().household); wholeRegion(r); CHECK(r.heirs().size() == 1, "a child cannot carry it on");
    // A business of their own.
    l.coin() = 1500; Id shop = None; for (int d2 = 0; d2 < 40 && shop < 0; ++d2) { l.until(hm(11)); for (const Business& x : c.businesses()) if (!x.civic && r.at(1).buyShop(x.id).ok) { shop = x.id; break; } else if (x.owner >= 0 && x.owner != me) { r.at(1).deed(Deed::Gift, x.owner, None, 3); } r.sync(); l.coin() = 1500; }
    CHECK(shop >= 0 && c.playerShop() == shop && c.businesses()[(size_t)shop].owner == me && l.me().business == shop); wholeRegion(r); if (shop >= 0) { const float box = c.businesses()[(size_t)shop].coin; CHECK(r.at(1).shopMoney(100).ok && c.businesses()[(size_t)shop].coin > box + 99); CHECK(!r.at(1).shopMoney(-100000).ok); int asked = 0; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.player && asked < 60) { ++asked; r.at(1).offerWork(p.id); r.sync(); } CHECK((int)c.businesses()[(size_t)shop].staff.size() <= c.businesses()[(size_t)shop].slots); for (Id s : std::vector<Id>(c.businesses()[(size_t)shop].staff)) if (s != me) { CHECK(r.at(1).dismiss(s).ok); break; } r.advance(30 * kDay); CHECK(c.playerShop() == shop, "ruined in a month"); wholeRegion(r); }
    r.advance(300 * kDay); wholeRegion(r); std::vector<uint8_t> s = r.save(); Region z; CHECK(z.load(s)); CHECK(z.hash() == r.hash()); z.advance(5 * kDay); r.advance(5 * kDay); CHECK(z.hash() == r.hash(), "a loaded life drifted");
    printf("seed %d: %d refusals, %d evenings, married %s, %zu children, %.0f coin, %s\n", (int)seed, l.refused, l.evenings, c.fullName(love).c_str(), l.me().children.size(), l.coin(), c.jobTitle(l.me()).c_str());
  }
}

// Something on the skyline wherever you stand, nothing standing where it could not, and everyone with something to say about it.
static void skyline() {
  for (uint64_t seed : {3, 5, 8, 21}) {
    Region r = region(seed); const RegionMap& m = r.map(); const std::vector<Landmark>& l = r.landmarks(); const History& h = r.history(); CHECK(l.size() > 50 && l.size() < 160, "%zu landmarks", l.size());
    std::set<std::string> names, looks; std::set<int> kinds; std::vector<int> own((size_t)r.size(), -1); std::set<int32_t> road; for (const Road& w : r.roads()) road.insert(w.cells.begin(), w.cells.end());
    for (size_t i = 0; i < l.size(); ++i) {
      const Landmark& a = l[i]; CHECK(a.id == (int)i); CHECK(names.insert(a.name).second, "two called %s", a.name.c_str()); kinds.insert((int)a.kind); looks.insert(r.landmarkText((int)i)); CHECK(!r.landmarkText((int)i).empty() && std::string(landmarkKindName(a.kind)).size() > 3);
      if (i < h.marks.size()) { CHECK((int)a.kind == (int)h.marks[i].kind && a.name == h.marks[i].name && a.x == h.marks[i].x && a.y == h.marks[i].y); continue; }
      const Land g = m.at(a.x, a.y); CHECK((g == Land::Sea) == (a.kind == LandmarkKind::Stack) && (g == Land::River) == (a.kind == LandmarkKind::Falls || a.kind == LandmarkKind::Span), "%s stands in the wrong place", a.name.c_str()); CHECK(!road.count(a.y * m.n + a.x), "%s blocks the road", a.name.c_str());
      if (raised(a.kind)) CHECK(a.year > h.from && a.year < h.to && a.house >= 0 && !r.landmarkPast((int)i).empty(), "%s was built in %d", a.name.c_str(), a.year); else CHECK(a.year == -1 && a.house == -1 && a.ruined == (a.kind == LandmarkKind::Spire));
      if (a.event >= 0) CHECK(h.events[(size_t)a.event].year < a.year && r.landmarkPast((int)i).find("after") != std::string::npos);
      for (const Site& s : r.sites()) CHECK(std::abs(s.x - a.x) + std::abs(s.y - a.y) > 1);
      for (size_t k = 0; k < i; ++k) CHECK(l[k].x != a.x || l[k].y != a.y, "two in one place");
    }
    for (const Landmark& a : l) if (a.town >= 0) { CHECK(own[(size_t)a.town] < 0); own[(size_t)a.town] = (int)a.kind; const Site& s = r.sites()[(size_t)a.town]; CHECK(std::hypot(s.x - a.x, s.y - a.y) < 11.5); }
    std::set<int> given; for (int k : own) CHECK(k >= 0 && given.insert(k).second, "a settlement with nothing of its own"); CHECK(kinds.size() >= 18, "%zu kinds", kinds.size()); CHECK(looks.size() > 30);
    // From every cell anyone can walk to there is something to walk towards, and usually more than one.
    std::vector<uint8_t> land((size_t)(m.n * m.n), 0); std::vector<int> todo{r.sites()[0].y * m.n + r.sites()[0].x}; land[(size_t)todo[0]] = 1; int all = 0, bare = 0, rich = 0;
    while (!todo.empty()) { const int c = todo.back(); todo.pop_back(); const int x = c % m.n, y = c / m.n; ++all; const size_t n = r.inSight({x + 0.5f, y + 0.5f}).size(); bare += n == 0; rich += n > 1; for (auto [i, j] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) if (m.at(x + i, y + j) != Land::Sea && !land[(size_t)((y + j) * m.n + x + i)]) { land[(size_t)((y + j) * m.n + x + i)] = 1; todo.push_back((y + j) * m.n + x + i); } }
    CHECK(bare * 200 < all, "%d of %d cells see nothing", bare, all); CHECK(rich * 10 > all * 9, "%d of %d", rich, all); printf("seed %d: %zu landmarks, %zu kinds, %d of %d cells see none, %d see several\n", (int)seed, l.size(), kinds.size(), bare, all, rich);
    std::set<std::string> said; for (int t = 0; t < r.size(); ++t) for (Id i = 0; i < 40; ++i) said.insert(r.town(t).say(i, Topic::Sights)); CHECK(said.size() > 80, "%zu things to say", said.size());
  }
  Region r = hamlet(5); CHECK(!r.visitLandmark(0).ok); r.addPlayer(1, "Ryn", "Ashford"); r.advance(10 * 60); const int n = (int)r.landmarks().size(); CHECK(!r.visitLandmark(-1).ok && !r.visitLandmark(n).ok); const std::vector<int32_t> see = r.inSight(r.playerCell()); CHECK(!see.empty());
  const int go = see[0]; const Minute t0 = r.now(); const std::string before = r.landmarkText(go); DeedResult d = r.visitLandmark(go); CHECK(d.ok, "%s", d.text.c_str()); CHECK(r.now() >= t0 + 2 * r.landmarkMinutes(go) && r.landmarks()[(size_t)go].seen == 1 && r.landmarkText(go).size() > before.size() && r.playerTown() == 1); wholeRegion(r);
  int with = 0, no = 0; for (int day = 0; day < 6 && !with; ++day) { for (int k = 0; k < 2000 && (int)(r.now() % kDay) / 60 != 18; ++k) r.advance(30); const Town& c = r.town(1); for (const Person& p : c.people()) { if (with || !p.alive || p.player || !p.inTown || p.visitor || c.age(p) < 20) continue; const Id who = p.id; for (int k = 0; k < 5; ++k) r.at(1).deed(Deed::Gift, who, None, 5); r.sync(); const Rel* q = c.findRel(who, c.player()); const float was = q ? q->affection : 0; d = r.visitLandmark(go, who); if (!d.ok) { ++no; continue; } ++with; CHECK(d.text.find("says, \"") != std::string::npos); CHECK(c.findRel(who, c.player())->affection > std::min(was, 99.0f), "%f then %f", was, c.findRel(who, c.player())->affection); CHECK(c.people()[(size_t)who].inTown && !c.people()[(size_t)who].away); break; } wholeRegion(r); }
  CHECK(with > 0, "nobody would come, %d refusals", no); CHECK(!r.visitLandmark(go, 99999).ok && !r.visitLandmark(go, r.town(1).player()).ok);
  const Landmark& far = r.landmarks().back(); CHECK(r.placeOutside({far.x + 0.5f, far.y + 0.5f}) && far.seen == 1); CHECK(!r.visitLandmark(go).ok);
  const uint64_t was = r.hash(); Region q; CHECK(q.load(r.save()) && q.hash() == was && q.landmarks().size() == r.landmarks().size() && q.landmarks().back().name == far.name); for (Id i = 0; i < 20; ++i) CHECK(q.town(0).say(i, Topic::Sights) == r.town(0).say(i, Topic::Sights));
  std::vector<Landmark>& bad = const_cast<std::vector<Landmark>&>(q.landmarks()); const int keep = bad[3].house; bad[3].house = 9999; CHECK(!Region().load(q.save())); bad[3].house = (int16_t)keep; bad[3].x = -1; CHECK(!Region().load(q.save()));
}

static void settling() { lifeOf(3); }
static void rooted() { lifeOf(8); }

// Several generations of the same name.
static void heirs() {
  Region r = hamlet(9); r.addPlayer(1, "Ryn", "Ashford"); Lived l{r}; r.advance(9 * 60); Id h = l.house(true); l.coin() = 2000; CHECK(r.takeHome(h, true).ok); const Id love = l.sweetheart(); CHECK(love >= 0 && l.marry(love)); l.until(hm(10)); r.at(1).adopt(); r.sync();
  { Region q; CHECK(q.load(r.save())); Lived k{q}; const int was = q.playerTown(); const_cast<Life&>(q.life()).dying = q.town(was).today() + 3; const Id old = q.town(was).player(); std::vector<Heir> e = q.heirs(); CHECK(e.size() == 1); CHECK(q.nameHeir(e[0].soul).ok); q.advance(5 * kDay);  // the widow
    CHECK(q.life().line.size() == 1 && q.life().line[0].name == "Ryn Ashford" && q.life().line[0].died); CHECK(!q.town(was).people()[(size_t)old].alive && !q.town(was).people()[(size_t)old].player); CHECK(k.me().id == love && k.me().family == "Ashford" && k.me().player && q.homeTown() == was); CHECK(k.me().children.size() == q.town(was).people()[(size_t)old].children.size()); wholeRegion(q); Region z; CHECK(z.load(q.save())); CHECK(z.hash() == q.hash()); z.advance(9 * kDay); q.advance(9 * kDay); CHECK(z.hash() == q.hash()); q.travel(0); q.advance(kDay); wholeRegion(q); }
  { Region q = hamlet(9); q.addPlayer(2, "Ash", "Unheard"); q.advance(3 * kDay); q.travel(0); const_cast<Life&>(q.life()).dying = 1; q.advance(kDay); Lived k{q}; CHECK(q.life().line.size() == 1 && k.me().family == "Unheard" && k.me().given != "Ash" && k.me().inTown, "nobody came"); wholeRegion(q); q.advance(30 * kDay); wholeRegion(q); }
  // The old player steps aside and is still there at breakfast.
  { Region q; CHECK(q.load(r.save())); Lived k{q}; const Id old = k.me().id; CHECK(!q.handOver(q.heirs()[0].soul).ok, "too young"); { int n = 0; k.coin() = 900; k.until(hm(12)); for (const Person& p : q.town(1).people()) if (n < 6 && p.alive && p.inTown && !p.visitor && !p.player && q.town(1).age(p) > 20 && !q.town(1).findRel(p.id, love)) { ++n; for (int g = 0; g < 3; ++g) q.at(1).deed(Deed::Gift, p.id, None, 40); } } const_cast<Person&>(k.me()).birthDay -= 30 * kDaysPerYear; const DeedResult d = q.handOver(q.heirs()[0].soul); CHECK(d.ok, "%s", d.text.c_str()); const Person& o = q.town(1).people()[(size_t)old]; CHECK(o.alive && o.inTown && !o.player && o.household == k.me().household && o.partner == k.me().id); wholeRegion(q); for (int d = 0; d < 40; ++d) { Person& w = const_cast<Person&>(o); w.birthDay = q.town(1).today() - 31 * kDaysPerYear; w.illness = 0; q.advance(kDay); } CHECK(!o.diary.empty()); CHECK(!q.town(1).say(old, Topic::Greeting).empty()); wholeRegion(q); Region z; CHECK(z.load(q.save()) && z.hash() == q.hash());
    int said = 0; for (const Person& p : q.town(1).people()) if (p.alive && p.inTown && !p.player && q.town(1).age(p) > 14 && q.town(1).say(p.id, Topic::Greeting).find("Ryn") != std::string::npos) ++said; CHECK(said > 0, "nobody remembers"); const std::vector<Heir> back = q.heirs(); CHECK(!back.empty()); const_cast<Life&>(q.life()).dying = 1; CHECK(q.handOver(o.soul).ok); CHECK(k.me().id == old && k.me().player); wholeRegion(q); q.advance(3 * kDay); wholeRegion(q); }
  printf("%d checks\n", checks);
}
// Dying, for somebody who chose not to stay dead.
static void gotup() {
  Region r = hamlet(9); r.addPlayer(1, "Ryn", "Ashford"); Lived l{r}; r.advance(9 * 60); l.coin() = 2000; CHECK(r.takeHome(l.house(true), true).ok); const Id love = l.sweetheart(); CHECK(love >= 0 && l.marry(love)); CHECK(!r.life().returns); CHECK(r.setReturns(true).ok && r.life().returns); const std::vector<uint8_t> was = r.save();
  for (int how = 0; how < static_cast<int>(DeathBy::Count); ++how) for (int away = 0; away < (how ? 1 : 2); ++away) {
    Region q; CHECK(q.load(was)); CHECK(q.life().returns); Lived k{q}; const Id me = k.me().id; if (away) { q.travel(0); q.advance(60); } Life& w = const_cast<Life&>(q.life()); w.dying = k.c().today() + 1; w.how = static_cast<DeathBy>(how); const_cast<Person&>(k.me()).injury = 0.9f; q.advance(3 * kDay);
    CHECK(w.line.empty() && w.back == 1 && !w.dying && !w.word.empty() && w.how == DeathBy::Years, "%d", how); CHECK(k.me().given == "Ryn" && k.me().alive && k.me().player && k.me().injury < 0.4f); CHECK(q.playerTown() == 1 && k.me().id == me && k.me().partner == love && q.homeTown() == 1); wholeRegion(q);
    int said = 0; for (int d = 0; d < 6; ++d) { const Town& c = q.town(1); for (const Person& p : c.people()) if (p.alive && p.inTown && !p.player) said += !c.backTalk(p).empty(); CHECK(c.backTalk(k.me()).empty()); q.advance(kDay); } CHECK(said > 2, "%d spoke of it", said);
    Region z; CHECK(z.load(q.save())); CHECK(z.hash() == q.hash()); z.advance(8 * kDay); q.advance(8 * kDay); CHECK(z.hash() == q.hash()); for (const Person& p : q.town(1).people()) CHECK(q.town(1).backTalk(p).empty(), "still talking");
    CHECK(q.setReturns(false).ok); w.dying = k.c().today() + 1; q.advance(3 * kDay); CHECK(w.line.size() == 1 && w.back == 0 && k.me().given != "Ryn"); wholeRegion(q); }
  // The very old die again and again, and it is never the end. Nor does a world without age spare somebody from the rope.
  { Region q; CHECK(q.load(was)); Lived k{q}; const_cast<Person&>(k.me()).birthDay -= 75 * kDaysPerYear; q.advance(3 * kDaysPerYear * kDay); CHECK(q.life().line.empty() && k.me().given == "Ryn" && k.me().alive); CHECK(q.life().back > 0, "never died"); wholeRegion(q); }
  for (int back = 0; back < 2; ++back) { RegionConfig g; g.seed = 9; g.towns = 1; g.villages = 2; g.aging = false; Region q(g); q.addPlayer(1, "Ash", "Unheard"); q.advance(kDay); q.setReturns(back); const_cast<Life&>(q.life()).dying = q.town(1).today() + 1; q.advance(3 * kDay); CHECK(!q.life().dying && q.life().back == back && q.life().line.size() == static_cast<size_t>(1 - back)); wholeRegion(q); }
}
static void lineage() {
  Region r = hamlet(9); Lived l{r}; r.addPlayer(1, "Ryn", "Ashford"); r.advance(9 * 60); l.coin() = 900; r.takeHome(l.house(true), true);
  std::string names; const auto text = [&] { names += l.me().given + (l.me().female ? " (f) " : " (m) "); }; text(); size_t seen = 0; int wed = 0;
  for (int y = 0; y < 5; ++y) { if (y) { const_cast<Person&>(l.me()).birthDay -= 45 * kDaysPerYear; const_cast<Life&>(r.life()).dying = l.c().today() + 20; }
    r.advance(110 * kDay); if (r.life().line.size() != seen) { seen = r.life().line.size(); text(); wholeRegion(r); } CHECK(l.me().alive && l.me().player && (l.me().inTown || r.playerOutside()));
    if (l.me().partner < 0 && l.c().age(l.me()) < 40) { l.coin() += 300; const Id w = l.sweetheart(); if (w >= 0 && l.marry(w)) ++wed; }
  }
  CHECK(seen == 4, "%zu died", seen); for (const Forebear& f : r.life().line) CHECK(!f.name.empty() && !f.heir.empty() && f.ended > f.born); wholeRegion(r); Region z; CHECK(z.load(r.save())); CHECK(z.hash() == r.hash());
  printf("%s, %d weddings, %zu forebears, %zu heirs\n", names.c_str(), wed, seen, r.heirs().size());
}

// Materials behave the same way whatever they are part of, and whatever is done to them, in any order, comes out as something.
static Thing lump(Stuff s, float size = 1) { Thing t; t.parts = {{s, 1}}; t.size = size; t.made = 100; t.how = stuffName(s); return t; }
static Thing work(Verb v, std::vector<Thing> in, Form f = Form::Raw, Heat h = Heat::Steady, float skill = 60, bool can = true, int day = 100) { Made m = workOn(v, in, f, h, skill, 0.5f, day); CHECK(m.ok == can, "%s %s: %s", verbName(v), thingName(in[0], day).c_str(), m.text.c_str()); CHECK(!m.text.empty()); return m.ok ? m.thing : in[0]; }
static void matter() {
  using S = Stuff; using V = Verb; using F = Form; const int d = 100; const auto name = [&](const Thing& t) { return thingName(t, d); };
  const Thing flour = work(V::Grind, {lump(S::Barley)}), dough = work(V::Mix, {flour, flour, flour, lump(S::Water), lump(S::Salt, 0.1f)}), bread = work(V::Bake, {work(V::Shape, {dough}, F::Loaf)}); CHECK(flour.form == F::Powder && dough.form == F::Paste && name(bread) == "barley bread", "%s", name(bread).c_str());
  CHECK(tasteOf(bread, d) > tasteOf(dough, d) + 0.3f && matterOf(bread, d).raw < 0.1f); const Thing black = work(V::Bake, {bread}, F::Raw, Heat::Fierce, 0); CHECK(black.burnt > 0.3f && tasteOf(black, d) < tasteOf(bread, d));
  const Thing cake = work(V::Bake, {work(V::Mix, {flour, flour, lump(S::Honey), lump(S::Egg), lump(S::Berries)})}); CHECK(tasteOf(cake, d) > tasteOf(bread, d) && name(cake).find("cake") != std::string::npos, "%s", name(cake).c_str());
  // salt, smoke and drink all keep things
  const Thing fish = lump(S::Fish), dried = work(V::Dry, {fish}), salted = work(V::Mix, {fish, lump(S::Salt, 0.4f)}); CHECK(rot(fish, d + 4) > 1 && rot(dried, d + 10) < 1 && rot(salted, d + 6) < 1); CHECK(matterOf(fish, d + 8).venom > matterOf(fish, d).venom + 0.2f);
  // cooking takes the poison out of some things and not out of others
  CHECK(matterOf(work(V::Boil, {lump(S::Nettle)}), d).venom < 0.02f && matterOf(work(V::Boil, {lump(S::Nightshade)}), d).venom > 0.2f); CHECK(!edible(lump(S::Oak)) && !edible(lump(S::Stone)) && edible(cake));
  // left alone, sweet things turn into drink, and in the end into something sour
  const Thing mead = work(V::Keep, {work(V::Mix, {lump(S::Honey), lump(S::Water), lump(S::Water), lump(S::Water)})}); CHECK(matterOf(mead, d).strong < 0.01f && matterOf(mead, d + 20).strong > 0.3f && thingName(mead, d + 20) == "mead" && matterOf(mead, d + 150).sour > 0.3f, "%s", thingName(mead, d + 20).c_str());
  // a little charcoal makes steel, too much makes it brittle, and tin makes copper hard
  const Thing coal = work(V::Bake, {lump(S::Oak), lump(S::Oak)}), o = lump(S::IronOre); CHECK(coal.parts[0].stuff == S::Charcoal); const Thing iron = work(V::Smelt, {o, o, o, o, o}), steel = work(V::Smelt, {o, o, o, o, o, o, coal}), cast = work(V::Smelt, {o, o, o, coal, coal, coal, coal}); CHECK(name(iron) == "iron" && name(steel) == "steel" && name(cast) == "cast iron", "%s %s %s", name(iron).c_str(), name(steel).c_str(), name(cast).c_str());
  CHECK(matterOf(steel, d).hard > matterOf(iron, d).hard && matterOf(cast, d).tough < matterOf(steel, d).tough - 0.2f); const Thing cu = lump(S::CopperOre), copper = work(V::Smelt, {cu, cu, cu, cu}), bronze = work(V::Smelt, {cu, cu, cu, cu, cu, lump(S::TinOre)}); CHECK(name(bronze) == "bronze" && matterOf(bronze, d).hard > matterOf(copper, d).hard + 0.1f);
  const auto blade = [&](const Thing& bar) { Thing b = work(V::Hammer, {bar}, F::Sword); b = work(V::Quench, {b}); b = work(V::Sharpen, {b}); return work(V::Join, {b, work(V::Carve, {lump(S::Oak)}, F::Haft)}); };
  const Thing star = lump(S::StarIron); const float wi = weaponOf(blade(iron), d), ws = weaponOf(blade(steel), d), wx = weaponOf(blade(work(V::Smelt, {star, star, star, coal})), d); CHECK(wi > 0.4f && ws > wi && wx > ws + 0.1f, "iron %.2f steel %.2f star %.2f", (double)wi, (double)ws, (double)wx); work(V::Hammer, {o}, F::Sword, Heat::Steady, 60, false);
  work(V::Smelt, {lump(S::Sand)}, F::Raw, Heat::Steady, 60, false); const Thing glass = work(V::Smelt, {lump(S::Sand), lump(S::Sand), work(V::Bake, {lump(S::Oak)}, F::Raw, Heat::Fierce), coal}, F::Raw, Heat::Fierce); CHECK(glass.form == F::Glass);
  const Thing yarn = work(V::Spin, {lump(S::Wool)}), cloth = work(V::Weave, {yarn, yarn}), red = work(V::Boil, {cloth, lump(S::Madder)}), cloak = work(V::Sew, {red}, F::Cloak); CHECK(name(cloak).find("dyed wool cloak") != std::string::npos && (thingColour(cloak, d) >> 16 & 255) > (thingColour(cloak, d) & 255) + 50, "%s", name(cloak).c_str());
  const Thing leather = work(V::Boil, {lump(S::Hide), lump(S::Oak)}); CHECK(leather.leather && guardOf(work(V::Sew, {leather, leather}, F::Shirt), d) > guardOf(cloak, d)); const Thing bowl = work(V::Shape, {lump(S::Clay)}, F::Bowl); CHECK(matterOf(work(V::Bake, {bowl}), d).hard > matterOf(bowl, d).hard + 0.2f); work(V::Boil, {lump(S::Stone)}, F::Raw, Heat::Steady, 60, false);
  // anything at all, in any order
  Rng r(99); std::vector<Thing> bag; std::set<std::string> names; for (int i = 0; i < kStuffs; ++i) bag.push_back(lump((S)i)); int made = 0;
  for (int i = 0; i < 60000; ++i) {
    const V v = (V)r.below(kVerbs); const std::vector<F>& sh = shapesFor(v); const F f = sh.empty() ? F::Raw : sh[(size_t)r.below((int)sh.size())]; const Heat h = (Heat)r.below(3); const int n = r.chance(0.5f) ? 1 : 2 + r.below(4); std::vector<Thing> in; for (int k = 0; k < n; ++k) in.push_back(bag[(size_t)r.below((int)bag.size())]);
    const float skill = r.range(0, 100), luck = r.unit(); const Made m = workOn(v, in, f, h, skill, luck, d); CHECK(!m.text.empty() && m.minutes > 0 && m.minutes <= 300); if (!m.ok || m.thing.count == 0) continue; ++made; const Thing& t = m.thing; float sum = 0; for (const Part& p : t.parts) sum += p.share; CHECK(std::fabs(sum - 1) < 0.01f && t.size > 0 && t.size < 66 && t.parts.size() <= 7, "%s %f %f %zu", verbName(v), (double)sum, (double)t.size, t.parts.size());
    const std::string a = thingName(t, d); CHECK(!a.empty() && a.size() < 90 && a.find("  ") == std::string::npos && !thingText(t, d).empty(), "%s", a.c_str()); const float w = worthOf(t, d), q = weaponOf(t, d), g = guardOf(t, d), b = beautyOf(t, d), e = tasteOf(t, d); CHECK(w > 0 && w < 6000 && q >= 0 && q < 2 && g >= 0 && g <= 1 && b >= 0 && b <= 1 && e >= -1 && e <= 1, "%s", a.c_str()); CHECK(t.work >= 0 && t.work <= 1 && t.cooked >= 0 && t.cooked <= 1 && t.burnt >= 0 && t.burnt <= 1 && t.edge >= 0 && t.edge <= 1); names.insert(a);
    if (t.size < 8) { if (bag.size() < 400) bag.push_back(t); else bag[(size_t)(kStuffs + r.below(400 - kStuffs))] = t; }
  }
  CHECK(names.size() > 500, "%zu", names.size()); printf("%d things made, %zu names\n", made, names.size());
}

// The same, in a real place: found, bought, made, used, sold and given.
static void hands() {
  using S = Stuff; using V = Verb; using F = Form; Region r = hamlet(5); CHECK(!r.gather(Ground::Fields).ok); r.addPlayer(0, "Ryn", "Ashford"); r.advance(9 * 60); const Region& cr = r; Town& c = r.at(0); const Id me = c.player(); const auto coin = [&]() -> float& { return const_cast<float&>(c.households()[(size_t)c.people()[(size_t)me].household].coin); };
  int got = 0; for (Ground g : {Ground::Fields, Ground::Woods, Ground::Water, Ground::Hills}) { const auto l = r.growing(g); if (l.empty()) { CHECK(!r.gather(g).ok); continue; } const Minute t0 = r.now(); const Stuff want = l[0].stuff; const DeedResult d = r.gather(g, want); CHECK(r.now() >= t0 + 150 && !d.text.empty()); got += d.ok; if (r.facingText().size()) break; } CHECK(got > 0 && !cr.craft().things.empty()); CHECK(!r.gather(Ground::Fields, S::StarIron).ok);
  const auto have = [&](S s, F f = F::Raw) { for (const Thing& t : cr.craft().things) if (t.form == f && t.parts[0].stuff == s) return t.id; return -1; }; const auto go = [&](PlaceKind k) { for (const Place& p : c.places()) if (p.kind == k && p.usable()) { r.at(0).goTo(p.id); r.sync(); return p.id; } return None; };
  const auto morning = [&] { r.sync(); r.advance(minutesUntil((int)(r.now() % kDay), hm(10))); };
  morning(); coin() = 500; CHECK(go(PlaceKind::Farm) >= 0); const float before = coin(); DeedResult b = r.buyStuff(S::Barley, 6); CHECK(b.ok && coin() < before && have(S::Barley) > 0, "%s", b.text.c_str()); CHECK(!r.buyStuff(S::IronOre, 1).ok); CHECK(r.make(V::Grind, {have(S::Barley)}).ok && have(S::Barley, F::Powder) > 0); const int32_t flour = have(S::Barley, F::Powder); CHECK(!r.make(V::Mix, {flour, flour, 0}).ok);
  CHECK(!r.make(V::Smelt, {flour}).ok && !r.whyNotMake(V::Weave, {}).empty()); CHECK(r.make(V::Mix, {flour, 0}).ok); r.sync(); r.advance(minutesUntil((int)(r.now() % kDay), hm(18))); CHECK(go(PlaceKind::Tavern) >= 0); int32_t dough = have(S::Barley, F::Paste); if (dough < 0) dough = have(S::Water, F::Paste); const DeedResult bake = r.make(V::Bake, {dough >= 0 ? dough : cr.craft().things.back().id}); CHECK(bake.ok, "%s", bake.text.c_str()); CHECK(!cr.craft().book.empty());
  // given to somebody, it is remembered, and eating it is good for you
  Id who = None; for (const Person& p : c.people()) if (p.alive && p.inTown && !p.visitor && c.age(p) > 20 && p.act.kind != Act::Sleep && p.id != me) { who = p.id; break; } CHECK(who >= 0); const int32_t loaf = cr.craft().things.back().id; const Rel* k0 = c.findRel(who, me); const float a0 = k0 ? k0->affection : 0; const DeedResult gift = r.giveThing(loaf, who); CHECK(gift.ok, "%s", gift.text.c_str()); CHECK(c.findRel(who, me) && c.findRel(who, me)->affection > a0); bool heard = false; for (const Memory& m : c.people()[(size_t)who].memories) { const Event* e = c.findEvent(m.event); if (e && e->kind == Ev::Made) { heard = true; CHECK(c.describe(*e).find("had made themselves") != std::string::npos, "%s", c.describe(*e).c_str()); } } CHECK(heard); CHECK(!cr.craft().kept.empty() && !c.say(who, Topic::Tastes).empty());
  // poison is not
  Craft& w = const_cast<Craft&>(r.craft()); Thing bad = lump(S::Nightshade); bad.made = c.today(); bad.id = w.next++; bad.count = 2; w.things.push_back(bad); const float ill = c.people()[(size_t)who].illness, a1 = c.findRel(who, me)->affection; const DeedResult sick = r.giveThing(bad.id, who); if (sick.ok) CHECK(c.people()[(size_t)who].illness > ill + 0.2f && c.findRel(who, me)->affection < a1 - 5, "%s", sick.text.c_str());
  const float hurt = c.people()[(size_t)me].injury; CHECK(r.useThing(bad.id).ok && c.people()[(size_t)me].injury > hurt + 0.2f); Thing tea = work(V::Boil, {lump(S::Yarrow), lump(S::Mint)}); tea.made = c.today(); tea.id = w.next++; w.things.push_back(tea); const float worse = c.people()[(size_t)me].injury; CHECK(r.useThing(tea.id).ok && c.people()[(size_t)me].injury < worse && r.craft().find(tea.id) == nullptr);
  // a good sword is worth carrying, and selling
  Thing bar = work(V::Smelt, {lump(S::IronOre), lump(S::IronOre), lump(S::IronOre), lump(S::IronOre), lump(S::IronOre), lump(S::Charcoal)}), sw = work(V::Sharpen, {work(V::Quench, {work(V::Hammer, {bar}, F::Sword)})}); sw = work(V::Join, {sw, work(V::Carve, {lump(S::Oak)}, F::Haft)}); sw.id = w.next++; w.things.push_back(sw);
  int32_t band = -1; for (const Band& q : r.wilds().bands) if (dangerous(q.kind)) { band = q.id; break; } if (band >= 0) { const float p0 = r.odds(band, Way::Fight, 0); CHECK(r.useThing(sw.id).ok && r.craft().wield == sw.id && r.odds(band, Way::Fight, 0) > p0); }
  morning(); if (go(PlaceKind::Smithy) >= 0 && r.shopRefusal().empty()) { const float pay = r.offerFor(sw.id), c0 = coin(); const DeedResult sold = r.sellThing(sw.id); CHECK(pay > 5 && sold.ok && coin() > c0 + 4 && !r.craft().find(sw.id) && r.craft().wield == -1, "%.1f %s", (double)pay, sold.text.c_str()); }
  // each great landmark has its own, once a season
  std::set<int> rare; for (const Landmark& m : r.landmarks()) if (Region::gleaning(m.kind) != S::Count && r.landmarkMinutes(m.id) < 400 && rare.empty() && r.facingText().empty()) { const DeedResult v = r.visitLandmark(m.id); if (v.ok && v.text.find("You take") != std::string::npos) { rare.insert((int)Region::gleaning(m.kind)); CHECK(have(Region::gleaning(m.kind)) > 0 && !r.glean(m.id).ok); } } CHECK(!rare.empty());
  CHECK(r.nameThing(w.things[0].id, "Old Faithful").ok || !finished(w.things[0].form)); const uint64_t h = r.hash(); Region q; CHECK(q.load(r.save()) && q.hash() == h && q.craft().things.size() == r.craft().things.size()); r.advance(3000); q.advance(3000); CHECK(q.hash() == r.hash());
  Craft& x = const_cast<Craft&>(q.craft()); const float was = x.things[0].size; x.things[0].size = -1; CHECK(!Region().load(q.save())); x.things[0].size = was; x.things[0].parts[0].stuff = (S)200; CHECK(!Region().load(q.save()));
}

// A house from a patch of nettles to the last nail, and what it is like to live in.
static void raising() {
  Region r = hamlet(5); r.addPlayer(0, "Ryn", "Ashford"); r.advance(9 * 60); Lived l{r}; l.coin() = 3000; Town& c = r.at(0); Id plot = None, other = None; for (const Place& p : c.places()) if (p.kind == PlaceKind::House && !p.built) { if (plot < 0 && r.roomsAcross(p.id) >= 2) plot = p.id; else other = p.id; } CHECK(plot >= 0 && other >= 0); if (plot < 0) return;
  CHECK(!r.whyNotBuild(plot).empty() && !r.planHouse(plot, Plan{}).ok); const float had = l.coin(), price = r.plotPrice(plot); CHECK(price > 5 && price < 300); DeedResult d = r.buyPlot(plot); CHECK(d.ok && std::fabs(l.coin() + price - had) < 0.1f, "%s", d.text.c_str()); CHECK(!r.buyPlot(other).ok && !r.buyPlot(plot).ok);
  Plan a; a.ground = {Chamber::Forge, Chamber::Kitchen}; a.upper = {Chamber::Bedroom, Chamber::Loom}; a.cellar = true; a.walls = Stuff::Stone; a.roof = Stuff::Clay; Plan b = a; b.upper = {}; CHECK(!r.planHouse(plot, b).ok); b = a; b.walls = Stuff::Honey; CHECK(!r.planHouse(plot, b).ok); b = a; b.roof = Stuff::Salt; CHECK(!r.planHouse(plot, b).ok); b = a; b.upper.assign(9, Chamber::Bedroom); CHECK(!r.planHouse(plot, b).ok); CHECK(r.planHouse(plot, a).ok);
  const int h = r.houseAt(0, plot); CHECK(h == 0); CHECK(!r.buildShift(plot).ok); Craft& w = const_cast<Craft&>(r.craft()); Thing s = lump(Stuff::Stone); s.count = 5; s.id = w.next++; w.things.push_back(s); CHECK(r.bringStuff(plot, Need::Walls).ok && r.homestead().houses[0].have[0] == 5 && w.things.empty() && !r.bringStuff(plot, Need::Walls).ok);
  for (int k = 0; k < 3; ++k) { const float cost = r.haulPrice(h, (Need)k), was = l.coin(); d = r.haulStuff(plot, (Need)k); CHECK(d.ok && cost > 1 && std::fabs(was - cost - l.coin()) < 0.1f, "%s", d.text.c_str()); } Plan late = a; late.walls = Stuff::Oak; CHECK(!r.planHouse(plot, late).ok);
  int near = 0; for (const Person& p : c.people()) if (near < 12 && c.age(p) > 18 && !p.player && !p.visitor) { c.talk(p.id, Topic::Greeting); for (Rel& q : const_cast<Person&>(p).rels) if (q.other == c.player()) { q.affection = 70; ++near; } } r.sync();
  CHECK(r.hireHands(plot, 2).ok); const float total = r.houseHours(h); int days = 0; while (!r.homestead().houses[0].done && days < 60) { l.until(hm(9)); for (int k = 0; k < 2; ++k) { const DeedResult q = r.buildShift(plot); if (days == 0) CHECK(q.ok, "%s", q.text.c_str()); } ++days; l.until(hm(23)); Region z; if (days == 2) { CHECK(!r.planHouse(plot, a).ok); CHECK(z.load(r.save()) && z.hash() == r.hash()); } }
  const Dwelling& g = r.homestead().houses[0]; CHECK(g.done && days > 3 && days < 40 && g.diary.size() > 2, "%d days", days); printf("%.0f hours, %d days\n", (double)total, days); for (const std::string& x : g.diary) printf("  %s\n", x.c_str());
  const Place& p = c.places()[(size_t)plot]; int anvils = 0, looms = 0, beds = 0; for (const Furn& f : p.furniture) { anvils += f.kind == FurnKind::Anvil; looms += f.kind == FurnKind::Loom; beds += f.kind == FurnKind::DoubleBed; CHECK(f.room >= 0 && f.room < (int)p.rooms.size()); } CHECK(p.built && p.cellar && p.floors == 2 && p.rooms.size() == 7 && anvils && looms && beds, "%zu rooms, %d %d %d", p.rooms.size(), anvils, looms, beds); CHECK(p.burns < 0.5f && p.grade > 1 && c.playerHome() == plot && c.hearth().bought);
  for (const Room& q : p.rooms) CHECK(q.w > 1 && q.h > 1 && q.x >= p.tx * kTile - 0.01f && q.y >= p.ty * kTile - 0.01f && q.x + q.w <= (p.tx + p.tw) * kTile + 0.01f && q.y + q.h <= (p.ty + p.th) * kTile + 0.01f); invariants(c);
  l.until(hm(22)); CHECK(r.at(0).sleepAtHome().ok); r.sync(); CHECK(r.whyNotMake(Verb::Smelt, {}).empty() && r.whyNotMake(Verb::Weave, {}).empty() && r.toll(Verb::Smelt) == 0, "%s", r.whyNotMake(Verb::Smelt, {}).c_str());
  const int32_t was = r.homestead().changes; CHECK(!r.changeRoom(plot, true, 0, Chamber::Study).ok && !r.changeRoom(plot, true, 1, Chamber::Forge).ok); CHECK(r.changeRoom(plot, true, 1, Chamber::Study).ok && r.homestead().changes == was + 1); for (const Furn& f : p.furniture) CHECK(f.kind != FurnKind::Loom);
  Thing ring = work(Verb::Hammer, {work(Verb::Smelt, {lump(Stuff::SilverOre)})}, Form::Ring); ring.id = w.next++; w.things.push_back(ring); const float grade = p.grade; CHECK(r.showThing(plot, ring.id).ok && p.grade > grade && !r.craft().find(ring.id)); CHECK(r.takeDown(plot, 0).ok && std::fabs(p.grade - grade) < 0.001f && !r.takeDown(plot, 0).ok); CHECK(r.showThing(plot, w.things.back().id).ok);
  Region q; CHECK(q.load(r.save()) && q.hash() == r.hash()); r.advance(20 * kDay); q.advance(20 * kDay); CHECK(q.hash() == r.hash()); for (const Household& o : c.households()) CHECK(o.home != plot || o.id == c.people()[(size_t)c.player()].household);
  const_cast<Homestead&>(q.homestead()).houses[0].place = 0; CHECK(!Region().load(q.save())); CHECK(r.at(0).leaveHome().ok); r.sync(); r.advance(2 * kDay); CHECK(r.homestead().houses.empty() && !r.craft().things.empty() && r.houseAt(0, plot) < 0);
}

static Vec2 wildSpot(const Region& r, int skip) { Vec2 best{-1, -1}; int far = 1 << 20; for (int y = 6; y < r.map().n - 6; ++y) for (int x = 6; x < r.map().n - 6; ++x) { const Vec2 c{(float)x + 0.5f, (float)y + 0.5f}; const Vec2 me = r.playerCell(); const int d = (int)((c.x - me.x) * (c.x - me.x) + (c.y - me.y) * (c.y - me.y)); if (d < far && d > skip * skip && r.map().at(x, y) != Land::Sea && r.whyNotFound(c).empty()) { far = d; best = c; } } return best; }
static int peopleIn(const Town& c) { int n = 0; for (const Person& p : c.people()) n += p.alive && p.inTown && !p.visitor && !p.player; return n; }
static void founding() {
  Region r = hamlet(5); r.addPlayer(0, "Ryn", "Ashford"); r.advance(9 * 60); Lived l{r}; const Site home = r.sites()[0]; CHECK(!r.whyNotFound({home.x + 2.5f, home.y + 0.5f}).empty() && !r.whyNotFound({-3, 5}).empty() && !r.whyNotFound({1e9f, 5}).empty()); l.coin() = 0; CHECK(!r.whyNotFound({60.5f, 60.5f}).empty()); l.coin() = 3000;
  const Vec2 spot = wildSpot(r); CHECK(spot.x > 0); const std::vector<Living> can = r.livingsAt(spot); CHECK(!can.empty() && r.foundMinutes(spot) > 20); printf("%s\n", r.groundText(spot).c_str()); const std::vector<int16_t> had = [&] { std::vector<int16_t> v; for (const OldPlace& p : r.history().places) v.push_back(p.founded); return v; }(); const std::string second = r.sites()[1].name;
  CHECK(!r.found(spot, second, can[0]).ok && !r.found(spot, "", can[0]).ok && !r.found(spot, "<b>", can[0]).ok); const int32_t t0 = r.now(); const int T = r.size(); const size_t roads = r.roads().size(); DeedResult d = r.found(spot, "Ryn's Rest", can[0]); CHECK(d.ok, "%s", d.text.c_str()); printf("%s\n", d.text.c_str());
  CHECK(r.now() > t0 && r.size() == T + 1 && (int)r.sites().size() == T + 1 && r.roads().size() == roads + 1 && r.playerTown() == T && r.town(T).name() == "Ryn's Rest" && r.history().roads.size() == r.roads().size() && r.history().places.size() == had.size() + 1); for (int i = 0; i <= T; ++i) for (int j = 0; j <= T; ++j) CHECK(i == j || r.minutesBetween(i, j) > 0, "%d to %d", i, j);
  for (const Place& p : r.town(T).places()) CHECK(p.outdoor || !p.built); { Region q; CHECK(q.load(r.save()) && q.hash() == r.hash()); }
  int most = 0, trades = 0; const int32_t changes = r.realm().changes; std::vector<int> grew;
  for (int day = 0; day < 200; ++day) { l.until(hm(9)); if (r.playerTown() == T && r.realm().list[0].project >= 0) { r.lendHand(); if (day < 60) r.lendHand(); } if (day % 30 == 29) { r.chest(60); const int n = peopleIn(r.town(T)); grew.push_back(n); int homes = 0, shops = 0; for (const Place& p : r.town(T).places()) if (p.built && !p.outdoor) ++(p.kind == PlaceKind::House ? homes : shops); printf("day %d: %d people, %d homes, %d other, chest %.0f, word %.0f, regard %.0f, hungry %d, canvas %d\n", day + 1, n, homes, shops, (double)r.town(T).treasury(), (double)r.realm().list[0].word, (double)r.regardIn(r.realm().list[0]), r.realm().list[0].hungry, r.underCanvas(T)); most = std::max(most, n); } }
  for (const std::string& x : r.realm().list[0].diary) printf("  %s\n", x.c_str());
  for (const Business& b : r.town(T).businesses()) { trades += b.open; printf("  %s, %d workers, %.0f coin\n", b.name.c_str(), (int)b.staff.size(), (double)b.coin); } int told = 0; for (int i = 0; i < T; ++i) for (const Event& e : r.town(i).events()) told += e.kind == Ev::Founded || e.origin == T; printf("told elsewhere %d, changes %d\n", told, r.realm().changes);
  { Region q; CHECK(q.load(r.save())); Lived m{q}; CHECK(q.setLaw(0, 2, false, false).ok && q.town(T).places().size() == r.town(T).places().size()); CHECK(q.raiseNext(-1).ok == false && !q.raiseNext(1 << 20).ok && !q.invite(5, 0).ok && !q.invite(-1, 0).ok && !q.callSettlers(0).ok && !q.setLaw(3, 1, true, true).ok); const std::vector<Id> can = q.couldRaise(0); for (Id p : can) CHECK(!q.town(T).places()[(size_t)p].built); if (can.size() > 1) CHECK(q.raiseNext(can.back()).ok || q.realm().list[0].project == can.back());
    const float chest = q.town(T).treasury(), purse = m.coin(); CHECK(q.chest(50).ok && std::fabs(q.town(T).treasury() - chest - 50) < 0.5f && std::fabs(purse - 50 - m.coin()) < 0.5f && !q.chest(-10000000).ok && !q.chest(0).ok); int days = 0; while (q.realm().list[0].led && days < 330) { m.until(hm(10)); if (q.town(T).treasury() > 60) q.chest(-60); q.advance(kDay); ++days; } printf("under heavy tax they chose %s after %d days\n", q.town(T).mayor() >= 0 ? q.town(T).fullName(q.town(T).mayor()).c_str() : "nobody", days); CHECK(!q.realm().list[0].led && days > 7 && !q.setLaw(0, 0, true, true).ok && !q.chest(-1).ok); q.advance(10 * kDay); Region z; CHECK(z.load(q.save()) && z.hash() == q.hash()); }
  { Region q; CHECK(q.load(r.save())); Lived m{q}; CHECK(q.travel(0).ok); m.until(hm(12)); const float word = q.realm().list[0].word; if (word < 80) CHECK(q.callSettlers(0).ok && q.realm().list[0].word > word); int asked = 0, came = 0; Town& a = q.at(0); for (size_t i = 0; i < a.people().size() && asked < 60; ++i) { const Person p = a.people()[i]; if (!p.alive || !p.inTown || p.visitor || p.player || a.age(p) < 18) continue; m.until(hm(12)); Rel& w = [&]() -> Rel& { a.talk(p.id, Topic::Greeting); for (Rel& x : const_cast<Person&>(a.people()[i]).rels) if (x.other == a.player()) return x; static Rel none; return none; }(); w.affection = 70; w.trust = 60; const DeedResult d2 = q.invite(0, p.id); CHECK(!d2.text.empty()); ++asked; came += d2.ok; if (asked < 6 || d2.ok) { if (asked < 12) printf("  %s\n", d2.text.c_str()); } } printf("asked %d, %d came\n", asked, came); CHECK(came > 0 && came < asked); q.advance(3 * kDay);
    const Id love = m.sweetheart(); if (love >= 0 && m.marry(love)) { const int32_t soul = q.town(m.T()).people()[(size_t)love].soul; m.until(hm(8)); const Id home = m.house(false); if (home >= 0) q.takeHome(home, false); q.sync(); const int32_t since = m.me().bondDay; const DeedResult f = q.bringFamily(0); printf("%s\n", f.text.c_str()); CHECK(f.ok && m.T() == T && m.me().bond == Bond::Married && m.me().bondDay == since && m.c().people()[(size_t)m.me().partner].soul == soul && m.c().people()[(size_t)m.me().partner].household == m.me().household, "%s", f.text.c_str()); Region z; CHECK(z.load(q.save()) && z.hash() == q.hash()); q.advance(30 * kDay); CHECK(m.me().partner >= 0); } else printf("nobody would have them\n"); }
  CHECK(most >= 12 && trades >= 3 && told > 0 && r.realm().changes > changes); Region q; CHECK(q.load(r.save()) && q.hash() == r.hash()); r.advance(20 * kDay); q.advance(20 * kDay); CHECK(q.hash() == r.hash());
}

// The same meetings, fought where the player stands instead of told about.
static void quarrels() {
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); r.advance(11 * 60); r.fightByHand(true); Town& t = const_cast<Town&>(r.town(r.playerTown())); const auto me = [&]() -> Person& { return const_cast<Person&>(t.people()[(size_t)t.player()]); }; const auto house = [&]() -> Household& { return const_cast<Household&>(t.households()[(size_t)me().household]); };
  CHECK(r.foesText().empty() && !r.payFoes().ok && !r.foesOver(1, Region::Bout::Won).ok); int fought = 0, shy = 0;
  for (size_t i = 0; i < t.people().size() && fought < 3; ++i) { const Person& q = t.people()[i]; if (q.id == t.player() || !q.alive || !q.inTown || t.age(q) < 20 || t.age(q) > 60) continue; const DeedResult d = r.squareUp(q.id); if (!d.ok) { ++shy; CHECK(r.foes().why == Region::Quarrel::None); continue; }
    CHECK(r.foes().why == Region::Quarrel::Brawl && r.foes().who == q.id && !r.foesText().empty() && !r.payFoes().ok && !r.squareUp(q.id).ok); const float hurt = q.injury, mine = me().injury; std::string text; CHECK(r.foesStruck(0.1f, text) > mine); const DeedResult o = r.foesOver(1, fought == 0 ? Region::Bout::Won : fought == 1 ? Region::Bout::Down : Region::Bout::Fed); CHECK(o.ok == (fought == 0) && !o.text.empty() && r.foes().why == Region::Quarrel::None); if (fought == 0) CHECK(q.injury > hurt); ++fought; me().injury = 0; }
  CHECK(fought == 3, "%d fought, %d would not", fought, shy);
  const Powers& w = r.powers(); int gang = -1; for (size_t f = 0; f < w.list.size(); ++f) if (w.list[f].kind == PowerKind::Outlaw && w.list[f].standing && w.list[f].mark >= 0) gang = (int)f; CHECK(gang >= 0); if (gang < 0) return;
  const Mark& lair = r.history().marks[(size_t)w.list[(size_t)gang].mark]; int robbed = 0; const Region::Bout ends[] = {Region::Bout::Won, Region::Bout::Down, Region::Bout::Fed};
  for (int k = 0; k < 4; ++k) { house().coin = 200; me().injury = 0; CHECK(r.placeOutside({(float)lair.x + 1, (float)lair.y})); for (int h = 0; h < 60 && r.foes().why == Region::Quarrel::None; ++h) { r.advance(20); if (r.wilds().facing >= 0) r.faced(r.wilds().facing, 0, false); } if (r.foes().why != Region::Quarrel::Robbers) continue;
    ++robbed; const Region::Foes f = r.foes(); CHECK(f.power == gang && f.count >= 1 && f.count <= 4 && f.asks >= 10 && !r.foesText().empty()); if (k == 0) printf("%s\n", r.foesText().c_str()); const float had = house().coin; if (k == 3) { CHECK(r.payFoes().ok && house().coin == had - f.asks); continue; } const DeedResult o = r.foesOver(1, ends[k]); CHECK(!o.text.empty() && (k == 0 ? house().coin >= had : k == 1 ? house().coin < had : house().coin == had)); printf("%s\n", o.text.c_str()); }
  CHECK(robbed == 4, "%d robberies", robbed); { Region z; CHECK(z.load(r.save()) && z.hash() == r.hash()); }
  CHECK(r.placePlayer(0).ok || r.playerTown() == 0); int found = 0; for (int day = 0; day < 120 && !found; ++day) { for (size_t f = 0; f < w.list.size(); ++f) const_cast<Powers&>(w).regard[f] = -80; r.advance(kDay); found = r.foes().why == Region::Quarrel::Sent; } CHECK(found, "nobody came"); if (found) { printf("%s\n", r.foesText().c_str()); house().coin = 50; const DeedResult o = r.foesOver(0, Region::Bout::Down); CHECK(house().coin < 50 && !o.text.empty()); }
  r.fightByHand(false); CHECK(r.foes().why == Region::Quarrel::None);
}
static void byHand() {
  Region r = region(7); r.addPlayer(0, "Ryn", "Ashford"); r.advance(9 * 60); const auto me = [&]() -> const Person& { const Town& t = r.town(r.playerTown()); return t.people()[(size_t)t.player()]; }; const auto house = [&]() -> Household& { return const_cast<Household&>(r.town(r.playerTown()).households()[(size_t)me().household]); };
  const auto first = [&](Beast k, int least) { for (const Band& b : r.wilds().bands) if (b.kind == k && b.count >= least) return b.id; return -1; }; const auto beside = [&](int32_t id) { const Band* b = r.wilds().find(id); return r.placeOutside({b->x, b->y}); };
  CHECK(r.inHand() == -1 && r.force() >= 1 && r.force() < 1.2f); int32_t id = first(Beast::Wolf, 3); CHECK(id >= 0); CHECK(!r.rouse(id), "from inside a town"); CHECK(beside(id)); CHECK(!r.rouse(-4)); CHECK(r.rouse(id) && !r.facingText().empty());
  { Region z; CHECK(z.load(r.save())); CHECK(z.facingText() == r.facingText() && z.hash() == r.hash()); }
  const int had = r.wilds().find(id)->count; house().pantry[(int)Good::Meat] = 1; house().pantry[(int)Good::Fish] = 0; house().pantry[(int)Good::Livestock] = 0; CHECK(!r.throwFood().ok); house().pantry[(int)Good::Meat] = 9; const DeedResult thrown = r.throwFood(); CHECK(!thrown.text.empty() && house().pantry[(int)Good::Meat] == 7 && !r.facingText().empty());
  std::string text; const float sore = me().injury; CHECK(r.mauled(0.1f, text) > sore);
  const float craft = r.wilds().craft; DeedResult d = r.faced(id, had - 1, false); CHECK(d.ok && !d.text.empty() && r.facingText().empty() && r.wilds().find(id)->count == 1 && r.wilds().craft > craft); { Region z; CHECK(z.load(r.save())); CHECK(z.hash() == r.hash()); }
  id = first(Beast::Deer, 2); CHECK(id >= 0); beside(id); CHECK(r.rouse(id) && r.facingText().empty(), "a deer stands in nobody's way"); const float meat = house().pantry[(int)Good::Meat]; d = r.faced(id, 1, false); CHECK(d.ok && house().pantry[(int)Good::Meat] > meat);
  id = first(Beast::Bear, 1); CHECK(id >= 0); beside(id); CHECK(r.rouse(id)); const Minute t0 = r.now(); d = r.faced(id, 0, true); CHECK(!d.ok && !d.text.empty() && r.now() == t0 + 150 && r.facingText().empty() && r.playerOutside() && r.wilds().find(id)); CHECK(!r.faced(-9, 1, false).ok);
  d = r.placePlayer(0); CHECK(d.ok && !r.playerOutside()); wholeRegion(r);
  // And under the ground. Whatever lives in the first hall is put there by hand.
  int mark = -1; for (size_t i = 0; i < r.depths().delves.size() && mark < 0; ++i) if (r.depths().delves[i].haunts.size() && r.delveMinutes((int)i) < 900) { mark = (int)i; } CHECK(mark >= 0); const_cast<Person&>(me()).injury = 0;
  CHECK(r.enter(mark, 0, 6).ok); Depths& w = const_cast<Depths&>(r.depths()); CHECK(w.inside == mark); Delve& v = w.delves[(size_t)mark]; CHECK(!r.deepFaced(Region::Bout::Won).ok); const auto put = [&](HauntKind k) { v.haunts[0].hall = w.at; v.haunts[0].kind = k; v.haunts[0].gone = false; w.haunt = 0; w.band = -1; };
  put(HauntKind::Spiders); CHECK(!r.deepFacing().empty()); text.clear(); const float was = me().injury; CHECK(r.deepMauled(0.1f, text) > was); d = r.deepFaced(Region::Bout::Won); CHECK(d.ok && v.haunts[0].gone && r.deepFacing().empty() && !d.text.empty());
  int next = -1; for (Gap& g : v.gaps) if (next < 0 && (g.a == w.at || g.b == w.at)) { g.shut = false; next = g.a == w.at ? g.b : g.a; } CHECK(next >= 0); put(HauntKind::Dead); const int here = w.at; CHECK(!r.deepSlip(here).ok); d = r.deepSlip(next); CHECK(d.ok && w.at == next && w.was == here && !v.haunts[0].gone && r.deepFacing().empty());
  put(HauntKind::Bats); const int light = w.light; r.deepMauled(0.01f, text); CHECK(w.light < light); CHECK(r.deepFaced(Region::Bout::Fed).ok && !v.haunts[0].gone); put(HauntKind::Keeper); d = r.deepFaced(Region::Bout::Down); CHECK(!d.ok && w.inside < 0 && !r.playerOutside()); { Region z; CHECK(z.load(r.save())); CHECK(z.hash() == r.hash()); }
}

int main(int c, char** v) {
  struct { const char* n; void (*f)(); } all[] = {{"world", world}, {"determinism", determinism}, {"save", save}, {"longrun_a", longrun_a}, {"longrun_b", longrun_b}, {"longrun_c", longrun_c}, {"society", society}, {"gossip", gossip}, {"player", player}, {"disaster", disaster}, {"fuzz", fuzz}, {"land", land}, {"roadwise", roadwise}, {"carried", carried}, {"roads", roads}, {"everywhere", everywhere}, {"past", past}, {"power", power}, {"career", career}, {"doorways", doorways}, {"wilds", wilds}, {"hunter", hunter}, {"depths", depths}, {"delver", delver}, {"wayfarer", wayfarer}, {"fellows", fellows}, {"strolling", strolling}, {"placing", placing}, {"roaming", roaming}, {"magic", magic}, {"gifted", gifted}, {"skyline", skyline}, {"matter", matter}, {"hands", hands}, {"underworld", underworld}, {"contracts", contracts}, {"crossing", crossing}, {"assize", assize}, {"faithful", faithful}, {"taming", taming}, {"friendship", friendship}, {"lantern", lantern}, {"gotup", gotup}, {"blackdog_a", blackdog_a}, {"blackdog_b", blackdog_b}, {"begin_a", begin_a}, {"begin_b", begin_b}, {"war_a", war_a}, {"war_b", war_b}, {"enlisted", enlisted}, {"stood_in_line", stoodInLine}, {"raising", raising}, {"founding", founding}, {"settling", settling}, {"rooted", rooted}, {"heirs", heirs}, {"lineage", lineage}, {"year_a", year_a}, {"believing", believing}, {"crown_a", crown_a}, {"crown_b", crown_b}, {"peoples", peoples}, {"mana", mana}, {"court_a", court_a}, {"court_b", court_b}, {"verdicts", verdicts}, {"righted", righted}, {"gallows", gallows}, {"festival", festival}, {"kindred", kindred}, {"year_b", year_b}, {"on_the_wall", onTheWall}, {"by_hand", byHand}, {"quarrels", quarrels}};
  for (auto& t : all) if (c < 2 || !strcmp(v[1], t.n)) t.f();
  printf("%d checks, %d failed\n", checks, fails); return fails ? 1 : 0;
}
