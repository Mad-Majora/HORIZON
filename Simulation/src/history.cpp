// Living out the centuries. Nothing here is a scripted storyline: every year people
// are born, marry and die, and the quarrels, wars and rulers come out of who they are.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
using lore::kNoble;
constexpr int kNobles = 6;

struct Maker {
  History& h; Rng r; const RegionMap& map; const std::vector<Site>& sites; const std::vector<Road>& ways; int live;
  int year = 0;
  std::vector<int32_t> alive; std::vector<int> count; std::vector<float> people; std::vector<int32_t> cameWith;
  int32_t ruler = -1, reign = -1; int councilYear = 0; bool council = false;
  struct War { bool on = false; int foe = 0, ends = 0, won = 0, lost = 0; int32_t event = -1, last = -1; } war;
  struct Beast { int32_t event = -1; int until = 0; } beast; int beasts = 0, lastPlague = -99, lastWar = -99, lastFamine = -99;
  std::vector<uint8_t> built;       // per place, bits of what stands there

  Maker(History& hh, uint64_t seed, const RegionMap& m, const std::vector<Site>& s, const std::vector<Road>& w) : h(hh), r(seed ^ 0x504153545ULL), map(m), sites(s), ways(w), live(static_cast<int>(s.size())) {}

  Figure& F(int32_t i) { return h.figures[static_cast<size_t>(i)]; }
  OldPlace& S(int i) { return h.places[static_cast<size_t>(i)]; }
  House& H(int i) { return h.houses[static_cast<size_t>(i)]; }
  bool standing(int p) { return S(p).founded > 0 && S(p).founded <= year && S(p).lost == 0; }
  int age(int32_t i) { return year - F(i).born; }
  int any(const std::vector<int>& v) { return v.empty() ? -1 : v[static_cast<size_t>(r.below(static_cast<int>(v.size())))]; }

  int32_t person(int house, bool female, int born, int home, int32_t mother = -1, int32_t father = -1) {
    Figure f; f.id = static_cast<int32_t>(h.figures.size()); f.female = female; f.house = static_cast<int16_t>(house); f.born = static_cast<int16_t>(born); f.home = static_cast<int16_t>(home); f.mother = mother; f.father = father; f.died = -1;
    for (int k = 0; k < 6; ++k) { f.given = givenName(female, r); bool clash = false; for (int32_t o : alive) clash |= F(o).house == house && F(o).given == f.given; if (!clash) break; }
    const float parents = mother >= 0 && father >= 0 ? static_cast<float>(F(mother).heart + F(father).heart) * 0.25f : 0; f.heart = static_cast<int8_t>(clampf(parents + r.bell() * 45, -100, 100));
    h.figures.push_back(f); alive.push_back(f.id); ++count[static_cast<size_t>(house)]; return f.id;
  }
  Past& note(PastKind k, int place, int weight, int32_t cause = -1) {
    Past e; e.id = static_cast<int32_t>(h.events.size()); e.kind = k; e.year = static_cast<int16_t>(year); e.place = static_cast<int16_t>(place); e.weight = static_cast<uint8_t>(weight); e.cause = cause; e.shade = static_cast<uint8_t>(r.below(60));
    h.events.push_back(e); return h.events.back();
  }
  void bury(int32_t i) {
    Figure& f = F(i); if (f.died >= 0) return; f.died = static_cast<int16_t>(year); --count[static_cast<size_t>(f.house)];
    if (f.spouse >= 0 && F(f.spouse).died < 0) F(f.spouse).spouse = f.id;  // they stay married to a memory, and may marry again
  }
  void sweep() { alive.erase(std::remove_if(alive.begin(), alive.end(), [&](int32_t i) { return F(i).died >= 0; }), alive.end()); }
  bool single(int32_t i) { return F(i).spouse < 0 || F(F(i).spouse).died >= 0; }
  bool kin(int32_t a, int32_t b) {
    const Figure &x = F(a), &y = F(b); if (x.house == y.house || x.mother == b || x.father == b || y.mother == a || y.father == a) return true;
    if (h.siblings(a, b)) return true;
    for (int32_t p : {x.mother, x.father}) for (int32_t q : {y.mother, y.father}) if (p >= 0 && q >= 0 && (p == q || h.siblings(p, q))) return true;
    return false;
  }
  int32_t pick(int house, int place, int lo, int hi, bool bold = false) {  // someone living who fits
    int32_t best = -1; int n = 0; float top = -1;
    for (int32_t i : alive) { const Figure& f = F(i); if (f.died >= 0 || i == ruler || (house >= 0 && f.house != house) || (place >= 0 && f.home != place) || age(i) < lo || age(i) > hi) continue; ++n; const float s = r.unit() + (bold ? std::fabs(static_cast<float>(f.heart)) * 0.006f : 0); if (s > top) { top = s; best = i; } }
    return n ? best : -1;
  }
  int near(int from) { int best = -1; float d = 1e9f; for (size_t i = 0; i < h.places.size(); ++i) { if (static_cast<int>(i) == from || !standing(static_cast<int>(i))) continue; const float dx = static_cast<float>(S(static_cast<int>(i)).x - S(from).x), dy = static_cast<float>(S(static_cast<int>(i)).y - S(from).y); if (dx * dx + dy * dy < d) { d = dx * dx + dy * dy; best = static_cast<int>(i); } } return best; }
  int somewhere(int kindOf = -1, Living l = Living::Market, bool byLiving = false) { std::vector<int> v; for (int i = 0; i < static_cast<int>(h.places.size()); ++i) if (standing(i) && (kindOf < 0 || static_cast<int>(S(i).kind) == kindOf) && (!byLiving || S(i).living == l)) v.push_back(i); return any(v); }

  // An open spot near a place, clear of settlements and of other landmarks.
  bool spot(int cx, int cy, int lo, int hi, bool high, int& ox, int& oy) {
    float top = -1; const int n = map.n;
    for (int y = std::max(4, cy - hi); y <= std::min(n - 5, cy + hi); ++y) for (int x = std::max(4, cx - hi); x <= std::min(n - 5, cx + hi); ++x) {
      const Land l = map.at(x, y); if (l == Land::Sea || l == Land::River || (l == Land::Mountain && !high)) continue;
      const int d = std::max(std::abs(x - cx), std::abs(y - cy)); if (d < lo) continue; bool clear = true;
      for (const OldPlace& p : h.places) clear &= std::abs(p.x - x) > 4 || std::abs(p.y - y) > 4;
      for (const Mark& m : h.marks) clear &= std::abs(m.x - x) > 4 || std::abs(m.y - y) > 3;
      if (!clear) continue;
      const float s = r.unit() + (high && (l == Land::Mountain || l == Land::Hill) ? 1.0f : 0) + (!high && (l == Land::Plain || l == Land::Meadow) ? 0.5f : 0); if (s > top) { top = s; ox = x; oy = y; }
    }
    return top >= 0;
  }
  int mark(MarkKind k, const std::string& name, int x, int y, int32_t event) { h.marks.push_back({k, name, static_cast<int16_t>(x), static_cast<int16_t>(y), event}); return static_cast<int>(h.marks.size()) - 1; }

  // ---- settling
  void lostPlaces() {
    static const char* const names[] = {"Dunmarrow", "Old Hale", "Cairnby", "Withering", "Saltreach", "Grimsdyke", "Lowen", "Askerby", "Thrale", "Nethercote"};
    const int first = r.below(10), n = 3 + r.below(3);
    for (int k = 0; k < n; ++k) {
      const int near_ = r.below(live); int x = 0, y = 0; bool ok = spot(S(near_).x, S(near_).y, 7, 14, false, x, y); if (!ok) continue;
      OldPlace p; p.name = names[(first + k * 3) % 10]; p.x = static_cast<int16_t>(x); p.y = static_cast<int16_t>(y); p.living = map.at(x, y) == Land::Forest ? Living::Logging : map.at(x, y) == Land::Hill ? Living::Mining : r.chance(0.5f) ? Living::Farming : Living::Herding; h.places.push_back(p);
    }
    people.assign(h.places.size(), 0); built.assign(h.places.size(), 0); due.assign(h.places.size(), 0); cameWith.assign(h.places.size(), -1);
    for (size_t i = 0; i < h.places.size(); ++i) due[i] = i == 0 ? h.from : h.from + (h.places[i].kind == SiteKind::Town ? 14 + r.below(70) : 35 + r.below(static_cast<int>(i) < live ? 150 : 90));
  }
  std::vector<int> due;

  void found(int p) {
    const int from = p == 0 ? -1 : near(p); int32_t who = -1; int32_t cause = -1;
    if (from >= 0) { for (int k = 0; k < 6 && who < 0; ++k) who = pick(-1, from, 21, 48); if (who < 0) who = pick(-1, -1, 21, 48); }
    for (size_t i = h.events.size(); i-- > 0 && year - h.events[i].year < 12;) { const Past& e = h.events[i]; if (e.kind == PastKind::Razed || e.kind == PastKind::Abandoned || e.kind == PastKind::Famine || (e.kind == PastKind::Flood && e.weight > 1)) { cause = e.id; break; } }
    if (who < 0) { const bool woman = r.chance(0.5f); who = person(kHouses, woman, year - 25 - r.below(12), p); }
    S(p).founded = static_cast<int16_t>(year); people[static_cast<size_t>(p)] = p == 0 ? 90.0f : 25.0f;
    Past& e = note(PastKind::Founded, p, p == 0 || S(p).kind == SiteKind::Town ? 3 : 2, cause); e.who = who; e.house = F(who).house;
    F(who).home = static_cast<int16_t>(p); if (!single(who)) F(F(who).spouse).home = static_cast<int16_t>(p);
    for (int32_t i : alive) if (F(i).mother == who || F(i).father == who) F(i).home = static_cast<int16_t>(p);
    S(p).hero = who; if (p < live && H(F(who).house).since == 0) H(F(who).house).since = static_cast<int16_t>(year);
  }
  void arrive(int house) {
    const int p = r.chance(0.45f) ? 0 : somewhere(); if (p < 0) return;
    const bool f = r.chance(0.5f); const int b1 = year - 22 - r.below(12), b2 = year - 22 - r.below(12);
    const int32_t a = person(house, f, b1, p); H(house).seat = static_cast<int16_t>(p); H(house).since = static_cast<int16_t>(year); H(house).founder = a;
    const int32_t b = person(house, !f, b2, p, -1, -1); F(a).spouse = b; F(b).spouse = a;  // the founders came as a couple under one name
    Past& e = note(PastKind::HouseCame, p, 1); e.who = a; e.house = static_cast<int16_t>(house);
  }

  // ---- lives
  void lives() {
    const size_t n = alive.size();
    for (size_t k = 0; k < n; ++k) {
      const int32_t i = alive[k]; if (F(i).died >= 0) continue; const int a = age(i);
      const float risk = a < 5 ? 0.018f : a < 40 ? 0.004f : a < 55 ? 0.012f : a < 65 ? 0.032f : a < 75 ? 0.075f : a < 86 ? 0.17f : a < 96 ? 0.35f : 0.65f;
      if (r.chance(risk)) { bury(i); continue; }
      if (a >= 19 && a < 38 && single(i) && r.chance(0.16f)) court(i, n);
      if (F(i).female && a >= 19 && a < 43 && !single(i) && !F(F(i).spouse).female && year < h.to - 17) {
        const int hh = F(F(i).spouse).house, c = count[static_cast<size_t>(hh)]; const bool heir = hh == H0();
        if (r.chance(c < 8 ? 0.34f : c < 15 ? 0.2f : heir ? 0.16f : 0.05f)) { const bool girl = r.chance(0.5f); const int32_t c2 = person(hh, girl, year, F(i).home, i, F(i).spouse); if (F(i).house == H0() && ruler == i) { --count[static_cast<size_t>(hh)]; F(c2).house = F(i).house; ++count[static_cast<size_t>(F(i).house)]; } }
      }
      if (a > 17 && single(i) && r.chance(0.006f)) { const int to = somewhere(); if (to >= 0) F(i).home = static_cast<int16_t>(to); }
    }
    sweep();
    for (int q = 0; q < kHouses; ++q) if (H(q).since > 0 && count[static_cast<size_t>(q)] < 3 && r.chance(0.5f)) {  // cousins from over the hills keep a name alive
      const bool g = r.chance(0.5f); const int b = year - 20 - r.below(10); person(q, g, b, H(q).seat >= 0 && standing(H(q).seat) ? H(q).seat : 0);
    }
  }
  int H0() { return ruler >= 0 ? F(ruler).house : -1; }
  void court(int32_t i, size_t n) {
    const size_t start = static_cast<size_t>(r.below(static_cast<int>(n))); const bool wander = r.chance(0.22f), rebel = r.chance(0.07f), same = r.chance(0.04f);
    for (size_t q = 0; q < n; ++q) {
      const int32_t j = alive[(start + q) % n]; if (j == i || F(j).died >= 0 || !single(j) || age(j) < 18 || std::abs(age(j) - age(i)) > 9) continue;
      if ((F(j).female == F(i).female) != same || (!wander && F(j).home != F(i).home) || kin(i, j)) continue;
      const float g = h.grudge(F(i).house, F(j).house); if (g > 35 && !rebel) continue;
      F(i).spouse = j; F(j).spouse = i; const int32_t w = F(i).female ? i : j, m = w == i ? j : i;
      if (i != ruler && j != ruler) { if (r.chance(0.65f)) F(w).home = F(m).home; else F(m).home = F(w).home; }
      if (g > 35) { const int32_t why = h.lastBetween(F(i).house, F(j).house); Past& e = note(PastKind::Eloped, F(i).home, 2, why); e.who = i; e.foe = j; e.house = F(i).house; e.rival = F(j).house; h.setGrudge(F(i).house, F(j).house, g + 8); }
      return;
    }
  }

  // ---- who rules
  void crown(int32_t who, PastKind k, int32_t cause, int32_t from) {
    if (ruler >= 0 && F(ruler).ruledTo == 0) F(ruler).ruledTo = static_cast<int16_t>(year);
    Past& e = note(k, 0, k == PastKind::Usurped ? 3 : 2, cause); e.who = who; e.foe = from; e.house = F(who).house; e.rival = from >= 0 ? F(from).house : static_cast<int16_t>(-1);
    ruler = who; reign = e.id; F(who).ruledFrom = static_cast<int16_t>(year); F(who).home = 0; H(F(who).house).ruled = true; H(F(who).house).standing += 6;
  }
  int32_t heirOf(int32_t late) {
    int32_t best = -1; for (int32_t i : alive) if (F(i).died < 0 && (F(i).mother == late || F(i).father == late) && age(i) >= 16 && (best < 0 || F(i).born < F(best).born)) best = i;
    if (best < 0) for (int32_t i : alive) if (F(i).died < 0 && i != late && h.siblings(i, late) && age(i) >= 16 && (best < 0 || F(i).born < F(best).born)) best = i;
    return best;
  }
  int32_t strongest(int notHouse) {  // someone from the family best placed to take over
    int best = -1; float top = -1; for (size_t q = 0; q < h.houses.size(); ++q) { if (static_cast<int>(q) == notHouse || count[q] < 2 || H(static_cast<int>(q)).since == 0) continue; const float s = static_cast<float>(count[q]) + H(static_cast<int>(q)).standing + r.range(0, 9) + (static_cast<int>(q) >= kHouses ? 4.0f : 0.0f); if (s > top) { top = s; best = static_cast<int>(q); } }
    return best < 0 ? pick(-1, -1, 20, 60) : pick(best, -1, 20, 62, true);
  }
  void endLords(int32_t cause) {
    Past& e = note(PastKind::Council, 0, 3, cause); e.foe = ruler; e.rival = static_cast<int16_t>(H0()); if (ruler >= 0 && F(ruler).ruledTo == 0) F(ruler).ruledTo = static_cast<int16_t>(year);
    ruler = -1; council = true;
  }
  void epithet(int32_t i) {
    Figure& f = F(i); int battles = 0, works = 0; for (const Past& e : h.events) { battles += e.kind == PastKind::Battle && e.who == i && e.shade % 2 == 0; works += (e.kind == PastKind::Built || e.kind == PastKind::RoadMade) && e.who == i; }
    const int years = f.ruledTo - f.ruledFrom; f.epithet = static_cast<uint8_t>(battles > 0 ? 4 : works > 1 ? 3 : years < 3 ? 5 : f.heart < -30 ? 1 : f.heart > 30 ? 2 : years > 28 ? 6 : 0);
  }
  void hall() {
    if (council) return;
    if (F(ruler).died >= 0) {
      const int32_t late = ruler; F(late).ruledTo = static_cast<int16_t>(year); epithet(late); int32_t cause = -1;
      for (size_t i = h.events.size(); i-- > 0 && h.events[i].year == year;) if (h.events[i].foe == late || ((h.events[i].kind == PastKind::Battle || h.events[i].kind == PastKind::Plague) && F(late).died == year)) { cause = h.events[i].id; break; }
      if (year >= councilYear) return endLords(cause);
      const int32_t next = heirOf(late); if (next >= 0) return crown(next, PastKind::Crowned, cause, late);
      const int32_t other = strongest(F(late).house); if (other < 0) return endLords(cause);
      crown(other, PastKind::Crowned, cause, late); h.events.back().number = 1;  // 1: there was no heir
      return;
    }
    const float hard = static_cast<float>(-F(ruler).heart) / 100.0f; H(F(ruler).house).standing += 0.05f;
    if (hard > 0.12f && r.chance(0.05f * hard + (year - lastFamine < 4 ? 0.12f : 0.0f))) {
      const int p = somewhere(1); if (p < 0) return;
      const int32_t cause = year - lastFamine < 4 ? famine : reign; const int32_t lead = pick(-1, p, 20, 60, true); if (lead < 0) return;
      Past& e = note(PastKind::Revolt, p, 2, cause); e.who = lead; e.foe = ruler; e.house = F(lead).house; e.rival = F(ruler).house; e.number = 6 + r.below(40); const int32_t id = e.id;
      if (r.chance(0.4f)) { const int32_t late = ruler; if (year >= councilYear) { F(late).ruledTo = static_cast<int16_t>(year); epithet(late); return endLords(id); } const int32_t to = r.chance(0.5f) ? lead : strongest(F(late).house); if (to >= 0) { crown(to, PastKind::Usurped, id, late); epithet(late); h.setGrudge(F(to).house, F(late).house, h.grudge(F(to).house, F(late).house) + 30); if (r.chance(0.5f)) bury(late); } }
      else { if (r.chance(0.6f)) bury(lead); h.setGrudge(F(lead).house, F(ruler).house, h.grudge(F(lead).house, F(ruler).house) + 25); }
      return;
    }
    if (r.chance(0.035f + std::max(0.0f, -hard) * 0.07f)) build(ruler, -1);
    if (year > councilYear + 14) { const int32_t c = reign; const int32_t late = ruler; F(late).ruledTo = static_cast<int16_t>(year); epithet(late); endLords(c); }
  }
  void build(int32_t who, int32_t cause) {  // number: 0 temple, 1 bridge, 2 school, 3 walls, 4 mill, 5 hall
    const int p = r.chance(0.5f) ? 0 : somewhere(); if (p < 0) return;
    const int what = S(p).kind == SiteKind::Village ? (r.chance(0.5f) ? 4 : 0) : r.below(3); if (built[static_cast<size_t>(p)] >> what & 1) return;
    built[static_cast<size_t>(p)] |= static_cast<uint8_t>(1 << what); Past& e = note(PastKind::Built, p, 1, cause); e.who = who; e.house = F(who).house; e.number = what;
  }

  // ---- families at odds
  void feuds() {
    const int all = static_cast<int>(h.houses.size());
    if (r.chance(0.23f)) {
      const int32_t a = pick(-1, -1, 18, 65, true); const int32_t b = a < 0 ? -1 : pick(-1, F(a).home, 18, 65, true);
      if (b >= 0 && F(a).house != F(b).house && !h.siblings(a, b) && F(a).spouse != b) {
        const int x = F(a).house, y = F(b).house; const float was = h.grudge(x, y), now = was + r.range(18, 48); h.setGrudge(x, y, now);
        if (was <= 35 && now > 35) { const int32_t before = h.lastBetween(x, y); Past& e = note(PastKind::FeudBegan, F(a).home, 2, before); e.who = a; e.foe = b; e.house = static_cast<int16_t>(x); e.rival = static_cast<int16_t>(y); }
      }
    }
    for (int x = 0; x < all; ++x) for (int y = x + 1; y < all; ++y) {
      const float g = h.grudge(x, y); if (g <= 0) continue; h.setGrudge(x, y, g * 0.991f - 0.05f); if (g <= 35 || !count[static_cast<size_t>(x)] || !count[static_cast<size_t>(y)]) continue;
      if (r.chance(0.02f + g * 0.0004f)) {
        const bool turn = r.chance(0.5f); const int from = turn ? x : y, on = turn ? y : x; const int32_t a = pick(from, -1, 16, 60, true); const int32_t b = a < 0 ? -1 : pick(on, F(a).home, 16, 75); if (b < 0) continue;
        const int k = r.below(10); const int32_t before = h.lastBetween(x, y);
        Past& e = note(k < 3 ? PastKind::Burning : k < 6 ? PastKind::Duel : PastKind::Murder, F(b).home, k < 3 ? 1 : 2, before); e.who = a; e.foe = b; e.house = static_cast<int16_t>(from); e.rival = static_cast<int16_t>(on); e.number = r.below(4) == 0 ? 1 : 0;  // 1: nobody was ever charged
        if (k >= 3) bury(b);
        h.setGrudge(x, y, g + r.range(8, 26));
      } else if (r.chance(0.02f)) {
        const int32_t a = pick(x, -1, 18, 40); if (a < 0 || !single(a)) continue; int32_t b = -1; for (int32_t j : alive) if (F(j).died < 0 && F(j).house == y && F(j).female != F(a).female && single(j) && j != ruler && age(j) >= 18 && std::abs(age(j) - age(a)) < 12 && !kin(a, j)) b = j; if (b < 0) continue;
        F(a).spouse = b; F(b).spouse = a; F(b).home = F(a).home; const int32_t before = h.lastBetween(x, y); Past& e = note(PastKind::MadePeace, F(a).home, 2, before); e.who = a; e.foe = b; e.house = static_cast<int16_t>(x); e.rival = static_cast<int16_t>(y); h.setGrudge(x, y, 4);
      }
    }
  }

  // ---- war
  int32_t famine = -1;
  void wars() {
    if (!war.on) {
      if (year < h.from + 28 || year - lastWar < 16 || year > h.to - 22 || !r.chance(0.035f)) return;
      war = {}; war.on = true; war.foe = r.below(lore::kFoes); war.ends = year + 1 + r.below(4); Past& e = note(PastKind::War, -1, 3); e.shade = static_cast<uint8_t>(war.foe); war.event = war.last = e.id; return;
    }
    if (year >= war.ends) {
      Past& e = note(PastKind::Peace, -1, 2, war.last); e.shade = static_cast<uint8_t>(war.foe); e.number = war.won >= war.lost; const int32_t id = e.id; war.on = false; lastWar = year;
      if (war.lost > war.won && !council && r.chance(0.5f)) { const int32_t late = ruler, to = strongest(F(late).house); if (to >= 0) { crown(to, PastKind::Usurped, id, late); epithet(late); h.setGrudge(F(to).house, F(late).house, 45); } }
      return;
    }
    const float odds = 0.5f + (council || F(ruler).heart > -20 ? 0.08f : -0.08f);
    if (war.won + war.lost == 0 || r.chance(0.8f)) {
      const int by = somewhere(); int x = 0, y = 0; if (!spot(S(by).x, S(by).y, 5, 12, false, x, y)) return;
      const bool lead = !council && age(ruler) < 62 && r.chance(0.45f); int32_t who = lead ? ruler : pick(-1, by, 20, 50, true); if (who < 0) who = pick(-1, -1, 20, 50, true); if (who < 0) return;
      static const char* const f[] = {"Crow Field", "Red Ford", "Long Meadow", "Widow's Rise", "Cold Acre", "Three Oaks", "Broken Lance", "Hangman's Lea", "Sorrow Down", "Kettle Moor"}; std::string nm; for (int k = 0; k < 10; ++k) { nm = f[r.below(10)]; bool used = false; for (const Mark& m : h.marks) used |= m.name == nm; if (!used) break; nm.clear(); } if (nm.empty()) nm = S(by).name + " Field";
      const bool won = r.chance(odds); Past& e = note(PastKind::Battle, by, 3, war.last); e.who = who; e.house = F(who).house; e.shade = static_cast<uint8_t>(war.foe * 2 + (won ? 0 : 1)); e.number = 18 + r.below(110); const int32_t id = e.id; (won ? war.won : war.lost)++;
      const int m = mark(MarkKind::Battlefield, nm, x, y, id); h.events[static_cast<size_t>(id)].mark = static_cast<int16_t>(m); war.last = id; H(F(who).house).standing += won ? 4.0f : -1.0f;
      for (int32_t i : alive) if (i != who && age(i) > 16 && age(i) < 50 && r.chance(F(i).home == by ? 0.05f : 0.015f)) bury(i);
      if (r.chance(won ? 0.14f : 0.3f)) bury(who);
      if (!won) for (int p = live; p < static_cast<int>(h.places.size()); ++p) if (standing(p) && r.chance(0.45f)) { lose(p, PastKind::Razed, id); war.last = h.events.back().id; break; }
    } else {
      const int p = r.chance(0.5f) ? 0 : somewhere(1); if (p < 0) return; Past& e = note(PastKind::Siege, p, 3, war.last); e.shade = static_cast<uint8_t>(war.foe); e.number = 3 + r.below(20); const int32_t id = war.last = e.id; const int32_t who = pick(-1, p, 18, 65, true); if (who >= 0) { h.events[static_cast<size_t>(id)].who = who; h.events[static_cast<size_t>(id)].house = F(who).house; H(F(who).house).standing += 3; }
      for (int32_t i : alive) if (F(i).home == p && r.chance(0.06f)) bury(i);
      if (!(built[static_cast<size_t>(p)] & 8) && p == 0) { built[0] |= 8; const int now = year; year += 1; Past& w = note(PastKind::Built, 0, 2, id); w.number = 3; w.who = ruler >= 0 ? ruler : who; year = now; if (w.who >= 0) w.house = F(w.who).house; }
      else { int x = 0, y = 0; if (r.chance(0.6f) && spot(S(p).x, S(p).y, 5, 11, true, x, y)) mark(MarkKind::Fort, S(p).name + " Watch", x, y, id); }
    }
    sweep();
  }
  void lose(int p, PastKind k, int32_t cause) {
    S(p).lost = static_cast<int16_t>(year); Past& e = note(k, p, k == PastKind::Razed ? 3 : 2, cause); e.shade = static_cast<uint8_t>(war.foe); e.number = static_cast<int>(people[static_cast<size_t>(p)] * r.range(0.3f, 0.8f)); const int32_t id = e.id;
    const int m = mark(MarkKind::Ruin, S(p).name, S(p).x, S(p).y, id); h.events[static_cast<size_t>(id)].mark = static_cast<int16_t>(m); const int to = near(p);
    for (int32_t i : alive) if (F(i).home == p) { if (k == PastKind::Razed && r.chance(0.35f)) bury(i); else if (to >= 0) F(i).home = static_cast<int16_t>(to); }
    for (House& q : h.houses) if (q.seat == p && to >= 0) q.seat = static_cast<int16_t>(to);
  }

  // ---- things nobody chose
  void misfortune() {
    if (year - lastFamine > 14 && r.chance(0.035f)) {
      lastFamine = year; Past& e = note(PastKind::Famine, -1, 2); float dead = 0; for (float& q : people) { const float d = q * r.range(0.02f, 0.09f); q -= d; dead += d; } e.number = std::max(5, static_cast<int>(dead)); famine = e.id; for (int32_t i : alive) if (r.chance(age(i) < 6 || age(i) > 60 ? 0.07f : 0.012f)) bury(i);
      for (int p = live; p < static_cast<int>(h.places.size()); ++p) if (standing(p) && year - S(p).founded > 25 && r.chance(0.18f)) { lose(p, PastKind::Abandoned, famine); break; }
    }
    if (year > h.from + 40 && year < h.to - 25 && year - lastPlague > 45 && r.chance(year - lastPlague > 110 ? 0.05f : 0.018f)) {
      lastPlague = year; const int worst = r.chance(0.5f) ? 0 : somewhere(); Past& e = note(PastKind::Plague, worst, 3); float dead = 0; for (size_t p = 0; p < people.size(); ++p) { const float d = people[p] * r.range(0.04f, 0.2f) * (static_cast<int>(p) == worst ? 1.6f : 1.0f); people[p] -= d; dead += d; } e.number = std::max(12, static_cast<int>(dead)); const int32_t id = e.id;
      for (int32_t i : alive) if (r.chance(F(i).home == worst ? 0.2f : 0.08f)) bury(i);
      sweep(); const int32_t s = pick(-1, worst, 20, 70); if (s >= 0 && r.chance(0.75f)) { F(s).heart = static_cast<int8_t>(std::max<int>(F(s).heart, 60)); Past& t = note(PastKind::Saint, worst, 2, id); t.who = s; t.house = F(s).house; const int32_t sid = t.id; H(F(s).house).standing += 3; int x = 0, y = 0; if (spot(S(worst).x, S(worst).y, 5, 9, false, x, y)) { const int m = mark(MarkKind::Shrine, F(s).given + "'s Rest", x, y, sid); h.events[static_cast<size_t>(sid)].mark = static_cast<int16_t>(m); } }
      for (int p = live; p < static_cast<int>(h.places.size()); ++p) if (standing(p) && r.chance(0.4f)) { lose(p, PastKind::Abandoned, id); break; }
    }
    if (r.chance(0.022f)) {
      std::vector<int> wet; for (int i = 0; i < static_cast<int>(h.places.size()); ++i) { bool w = false; for (int j = -2; j <= 2; ++j) for (int k = -2; k <= 2; ++k) w |= map.at(S(i).x + k, S(i).y + j) == Land::River; if (w && standing(i)) wet.push_back(i); }
      const int p = any(wet); if (p >= 0) { Past& e = note(PastKind::Flood, p, 1 + r.below(2)); e.number = 2 + r.below(25); const int32_t id = e.id; for (int32_t i : alive) if (F(i).home == p && r.chance(0.03f)) bury(i); if (p < live && r.chance(0.5f)) { const int32_t who = pick(-1, p, 25, 60); if (who >= 0 && !(built[static_cast<size_t>(p)] & 2)) { built[static_cast<size_t>(p)] |= 2; Past& b = note(PastKind::Built, p, 1, id); b.number = 1; b.who = who; b.house = F(who).house; } } }
    }
    if (r.chance(0.022f)) { const int p = r.chance(0.5f) ? 0 : somewhere(); if (p >= 0) { Past& e = note(PastKind::GreatFire, p, 2); e.number = 8 + r.below(60); for (int32_t i : alive) if (F(i).home == p && r.chance(0.03f)) bury(i); } }
    if (r.chance(0.022f)) { const int p = somewhere(-1, Living::Mining, true); if (p >= 0 && year - S(p).founded > 6) { Past& e = note(PastKind::MineFall, p, 2); e.number = 4 + r.below(28); const int32_t id = e.id; for (int32_t i : alive) if (F(i).home == p && age(i) > 14 && age(i) < 60 && r.chance(0.05f)) bury(i); if (p >= live && r.chance(0.6f)) lose(p, PastKind::Abandoned, id); } }
    if (beast.event < 0 && beasts < 3 && year > h.from + 20 && year < h.to - 35 && r.chance(0.02f)) {
      const int p = somewhere(); int x = 0, y = 0; if (p >= 0 && spot(S(p).x, S(p).y, 6, 14, true, x, y)) {
        static const char* const lair[] = {"Wyrm's Hollow", "The Black Den", "Howling Cleft"}; Past& e = note(PastKind::Beast, p, 2); e.shade = static_cast<uint8_t>(beasts); e.number = 3 + r.below(20); const int32_t id = e.id; const int m = mark(MarkKind::Lair, lair[beasts], x, y, id); h.events[static_cast<size_t>(id)].mark = static_cast<int16_t>(m); beast = {id, year + 1 + r.below(9)}; ++beasts; }
    }
    if (beast.event >= 0 && year >= beast.until) {
      const Past b = h.events[static_cast<size_t>(beast.event)]; int32_t who = pick(-1, b.place, 18, 48, true); if (who < 0) who = pick(-1, -1, 18, 48, true);
      if (who >= 0) { Past& e = note(PastKind::Slain, b.place, 3, b.id); e.who = who; e.house = F(who).house; e.shade = b.shade; e.mark = b.mark; F(who).epithet = 7; H(F(who).house).standing += 7; if (r.chance(0.3f)) { bury(who); e.number = 1; } beast.event = -1; }
    }
    if (r.chance(0.035f)) { std::vector<int> big; for (const Past& e : h.events) if (e.weight == 3 && e.kind != PastKind::Founded && e.kind != PastKind::War && year - e.year < 60) { bool sung = false; for (const Past& s : h.events) sung |= s.kind == PastKind::Song && s.cause == e.id; if (!sung) big.push_back(e.id); } const int about = any(big); const int32_t who = about < 0 ? -1 : pick(-1, -1, 18, 60); if (who >= 0) { Past& e = note(PastKind::Song, F(who).home, 1, about); e.who = who; e.house = F(who).house; } }
    sweep();
  }

  void nameRoads() {
    std::vector<std::string> used; h.roads.assign(ways.size(), "");
    for (size_t i = 0; i < ways.size(); ++i) {
      const int a = ways[i].a, b = ways[i].b, end = a == 0 ? b : b == 0 ? a : (S(a).kind < S(b).kind ? a : b); const int yr = std::min(h.to - 4, std::max<int>(S(a).founded, S(b).founded) + 3 + r.below(16)); std::string n;
      int32_t lord = -1; for (const Past& e : h.events) if ((e.kind == PastKind::Crowned || e.kind == PastKind::Usurped || (e.kind == PastKind::Founded && e.place == 0)) && e.year <= yr) lord = e.who; const bool ruled = lord >= 0 && (F(lord).ruledTo == 0 ? !council : F(lord).ruledTo > yr);
      static const char* const trade[] = {"the Market Road", "the Corn Road", "the Salt Road", "the Iron Road", "the Timber Road", "the Drove"};
      static const char* const more[] = {"the Pilgrims' Way", "the Old Road", "the Lantern Road", "the Long Mile", "the Widow's Way", "the Low Road", "the Carters' Way"};
      if (ruled && r.chance(0.35f)) n = std::string(F(lord).female ? "Lady " : "Lord ") + F(lord).given + "'s Road"; else n = trade[static_cast<int>(S(end).living)];
      for (int k = 0; std::find(used.begin(), used.end(), n) != used.end(); ++k) n = k < 12 ? more[r.below(7)] : "the " + S(end).name + " Road";
      used.push_back(n); h.roads[i] = n; year = yr; Past& e = note(PastKind::RoadMade, end, 1); e.number = static_cast<int>(i); if (ruled) { e.who = lord; e.house = F(lord).house; }
    }
  }
  // Once, a gate of the city was opened from the inside, and the family people blame is still rich.
  void gate() {
    int32_t siege = -1; for (const Past& e : h.events) if (e.kind == PastKind::Siege && e.place == 0 && e.year > h.from + 40 && e.year < h.to - 35) siege = e.id;
    if (siege < 0) { year = h.to - 60 - r.below(80); const int foe = r.below(lore::kFoes); Past& e = note(PastKind::Siege, 0, 3); e.shade = static_cast<uint8_t>(foe); e.number = 3 + r.below(20); siege = e.id; }
    const Past s = h.events[static_cast<size_t>(siege)]; year = s.year; int32_t who = -1; float top = -1e9f;
    for (const Figure& f : h.figures) if (f.house < kHouses && f.born <= year - 20 && f.born > year - 64 && (f.died < 0 || f.died > year) && count[static_cast<size_t>(f.house)] > 2 && H(f.house).since > 0 && H(f.house).since < year && f.id != s.who && f.house != s.house) { const float v = H(f.house).standing * 2 + static_cast<float>(count[static_cast<size_t>(f.house)]) * 0.3f + r.unit(); if (v > top) { top = v; who = f.id; } }
    if (who < 0) return;
    Past& e = note(PastKind::Gate, 0, 3, siege); e.who = who; e.house = F(who).house; e.shade = s.shade; H(e.house).standing += 9;
    for (int q = 0; q < kHouses; ++q) if (q != e.house) h.setGrudge(q, e.house, h.grudge(q, e.house) + 9);
  }
  void statues() {
    std::vector<std::string> used;
    for (int p = 0; p < live; ++p) {
      int32_t best = S(p).hero; float top = 0; for (const Past& e : h.events) { if (e.place != p || e.who < 0) continue; const float s = e.kind == PastKind::Slain ? 9.0f : e.kind == PastKind::Saint ? 8.0f : e.kind == PastKind::Battle && e.shade % 2 == 0 ? 8.5f : e.kind == PastKind::Siege ? 7.0f : e.kind == PastKind::Founded ? 5.0f : 0.0f; if (s > top) { top = s; best = e.who; } }
      S(p).hero = best; S(p).square = best < 0 ? "Market Square" : F(best).given + (S(p).kind == SiteKind::Village ? "'s Green" : "'s Square"); if (S(p).kind == SiteKind::City && best >= 0 && r.chance(0.3f)) S(p).square = H(F(best).house).name + " Square";
    }
  }

  void run() {
    h.houses.clear(); for (int i = 0; i < kHouses; ++i) { House q; q.name = familyName(i); h.houses.push_back(q); } for (int i = 0; i < kNobles; ++i) { House q; q.name = kNoble[i]; h.houses.push_back(q); }
    count.assign(h.houses.size(), 0); h.grudges.assign(h.houses.size() * h.houses.size(), 0);
    lostPlaces(); councilYear = h.to - 34 - r.below(40);
    std::vector<int> order; for (int i = 0; i < kHouses; ++i) order.push_back(i); for (size_t i = order.size() - 1; i > 0; --i) std::swap(order[i], order[static_cast<size_t>(r.below(static_cast<int>(i) + 1))]);
    std::vector<int> comes; for (int i = 0; i < kHouses; ++i) comes.push_back(i < 12 ? h.from : h.from + 2 + r.below(110)); int nobles = 1;
    year = h.from; found(0); { const int32_t f = S(0).hero; H(kHouses).seat = 0; H(kHouses).founder = f; crown(f, PastKind::Crowned, h.events[0].id, -1); h.events.back().number = 2; F(f).heart = static_cast<int8_t>(std::max<int>(F(f).heart, 10)); const int32_t w = person(kHouses + 1, !F(f).female, year - 22, 0); F(f).spouse = w; F(w).spouse = f; H(kHouses + 1).since = static_cast<int16_t>(year); H(kHouses + 1).founder = w; }
    for (; year < h.to; ++year) {
      for (int i = 0; i < kHouses; ++i) if (comes[static_cast<size_t>(i)] == year) arrive(order[static_cast<size_t>(i)]);
      for (size_t p = 1; p < h.places.size(); ++p) if (due[p] == year) found(static_cast<int>(p));
      if (nobles < kNobles - 1 && year > h.from + 25 && r.chance(0.02f)) { ++nobles; arrive(kHouses + nobles); H(kHouses + nobles).standing = 5; }
      for (size_t p = 0; p < people.size(); ++p) if (standing(static_cast<int>(p))) { const float cap = h.places[p].kind == SiteKind::City ? 900.0f : h.places[p].kind == SiteKind::Town ? 300.0f : 90.0f; people[p] += people[p] * 0.03f * (1 - people[p] / cap) + 0.2f; }
      lives(); wars(); misfortune(); feuds(); sweep(); hall(); sweep();
    }
    gate();
    // Every ruin needs its reason; nothing lost is left standing.
    year = h.to - 26; for (int p = live; p < static_cast<int>(h.places.size()); ++p) if (S(p).lost == 0 && S(p).founded > 0) { const int32_t c = famine; if (S(p).founded > year - 5) { S(p).founded = static_cast<int16_t>(year - 30); } lose(p, PastKind::Abandoned, c >= 0 && h.events[static_cast<size_t>(c)].year > S(p).founded ? c : -1); }
    if (h.from < lore::kFreed - 1 && h.to > lore::kFreed + 1) { year = lore::kFreed; note(PastKind::Freed, -1, 3); }
    nameRoads(); year = h.to;
    for (Figure& f : h.figures) if (f.died < 0) f.died = 0;
    for (size_t q = 0; q < h.houses.size(); ++q) if (static_cast<int>(q) >= kHouses) { int last = 0; for (const Figure& f : h.figures) if (f.house == static_cast<int>(q)) last = f.died == 0 ? 9999 : std::max<int>(last, f.died); if (last > 0) h.houses[q].gone = static_cast<int16_t>(last == 9999 ? h.to - 1 : last); }
    statues(); tidy();
  }
  // Put the years in order, keeping every link between events.
  void tidy() {
    std::vector<int32_t> order; for (const Past& e : h.events) order.push_back(e.id);
    std::stable_sort(order.begin(), order.end(), [&](int32_t a, int32_t b) { return h.events[static_cast<size_t>(a)].year < h.events[static_cast<size_t>(b)].year; });
    std::vector<int32_t> to(order.size()); std::vector<Past> out; for (size_t i = 0; i < order.size(); ++i) to[static_cast<size_t>(order[i])] = static_cast<int32_t>(i);
    for (int32_t o : order) { Past e = h.events[static_cast<size_t>(o)]; e.id = to[static_cast<size_t>(o)]; if (e.cause >= 0) { e.cause = to[static_cast<size_t>(e.cause)]; if (e.cause >= e.id) e.cause = -1; } out.push_back(e); }
    h.events = std::move(out); for (Mark& m : h.marks) if (m.event >= 0) m.event = to[static_cast<size_t>(m.event)];
  }
};
}  // namespace

bool History::siblings(int32_t a, int32_t b) const {
  if (a < 0 || b < 0) return false;
  const Figure &x = figures[static_cast<size_t>(a)], &y = figures[static_cast<size_t>(b)];
  return a == b || (x.mother >= 0 && x.mother == y.mother) || (x.father >= 0 && x.father == y.father);
}
int32_t History::lastBetween(int a, int b) const {
  for (size_t i = events.size(); i-- > 0;) { const Past& e = events[i]; if (((e.house == a && e.rival == b) || (e.house == b && e.rival == a)) && e.kind != PastKind::MadePeace && e.kind != PastKind::Crowned) return e.id; }
  return -1;
}
void History::make(uint64_t seed, const RegionMap& map, const std::vector<Site>& sites, const std::vector<Road>& ways, const std::string& name, int year) {
  *this = History{}; region = name; to = year; Maker m(*this, seed, map, sites, ways); from = std::max(1, year - 290);  // nobody wrote anything down before the Concord
  for (const Site& s : sites) { OldPlace p; p.name = s.name; p.kind = s.kind; p.living = s.living; p.x = static_cast<int16_t>(s.x); p.y = static_cast<int16_t>(s.y); places.push_back(p); }
  m.run(); linked.assign(figures.size(), 0);
}

// Someone for a person of today to be the child of: of the right family, the right age and, if possible, the right place.
int32_t History::parentFor(Rng& r, int house, int place, int bornYear, int32_t notThis) {
  if (linked.size() < figures.size()) linked.resize(figures.size(), 0);
  int32_t best = -1; float top = -1;
  for (const Figure& f : figures) {
    if (f.house != house || linked[static_cast<size_t>(f.id)] > 3 || siblings(f.id, notThis)) continue;
    const int a = bornYear - f.born; if (a < 19 || a > (f.female ? 42 : 56)) continue;
    if (f.died > 0 && f.died < bornYear) continue;
    const float s = r.unit() + (f.home == place ? 3.0f : 0) - static_cast<float>(linked[static_cast<size_t>(f.id)]) * 0.5f; if (s > top) { top = s; best = f.id; }
  }
  if (best < 0 || (top < 2.0f && r.chance(0.6f))) {  // nobody on record fits; add a forgotten one, and give them a parent if we can
    Figure f; f.id = static_cast<int32_t>(figures.size()); f.female = r.chance(0.5f); f.given = givenName(f.female, r); f.house = static_cast<int16_t>(house); f.home = static_cast<int16_t>(place); f.born = static_cast<int16_t>(bornYear - 20 - r.below(16)); f.died = 0; f.heart = static_cast<int8_t>(r.bell() * 40);
    int32_t up = -1; float s2 = -1; for (const Figure& g : figures) { const int a = f.born - g.born; if (g.house != house || a < 19 || a > 42 || siblings(g.id, notThis) || (notThis >= 0 && (figures[static_cast<size_t>(notThis)].mother == g.id || figures[static_cast<size_t>(notThis)].father == g.id || (g.spouse >= 0 && (figures[static_cast<size_t>(notThis)].mother == g.spouse || figures[static_cast<size_t>(notThis)].father == g.spouse)))) || (g.died > 0 && g.died < f.born)) continue; const float s = r.unit() + (g.home == place ? 1.0f : 0.0f); if (s > s2) { s2 = s; up = g.id; } }
    if (up >= 0) { const Figure& g = figures[static_cast<size_t>(up)]; (g.female ? f.mother : f.father) = up; if (g.spouse >= 0 && figures[static_cast<size_t>(g.spouse)].female != g.female && f.born - figures[static_cast<size_t>(g.spouse)].born >= 18 && f.born - figures[static_cast<size_t>(g.spouse)].born < 60 && (figures[static_cast<size_t>(g.spouse)].died == 0 || figures[static_cast<size_t>(g.spouse)].died >= f.born)) (g.female ? f.father : f.mother) = g.spouse; }
    figures.push_back(f); linked.push_back(0); best = f.id;
  }
  Figure& f = figures[static_cast<size_t>(best)]; ++linked[static_cast<size_t>(best)];
  if (f.died == 0) { int lo = std::max(bornYear + 1, f.born + 30);  // not before the last thing they are known to have done
    for (const Past& e : events) if (e.who == best || e.foe == best) lo = std::max<int>(lo, e.year);
    for (const Figure& g : figures) if (g.mother == best || g.father == best) lo = std::max<int>(lo, g.born);
    const int hi = std::min(to - 1, f.born + 84); f.died = static_cast<int16_t>(hi <= lo ? std::min(to - 1, lo) : lo + r.below(hi - lo + 1)); }
  return best;
}

}  // namespace hz
