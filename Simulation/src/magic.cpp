// The Mana and everyone who draws on it, the restless dead, and what neighbours do when they are afraid.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string lower(std::string s) { if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') s[0] = static_cast<char>(s[0] + 32); return s; }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
constexpr int kHarmful = 16;  // added to a wonder's gift when it did harm
constexpr float kNeighbours = 250;
}  // namespace

const char* schoolName(School g) { static const char* const n[] = {"mending", "the sight", "weather-calling", "speaking with the dead", "cursing", "fire", "enchanting", "warding", "growing", "glamour"}; return n[static_cast<int>(g)]; }
const char* schoolText(School g) {
  static const char* const n[] = {"Takes sickness and wounds out of someone. A little of it stays in you.", "Shows you what somebody is hiding. You sleep badly afterwards.", "Brings rain when you call it. It has to be taken from somewhere, and it leaves you hollow.",
    "The dead who can't rest will talk to you, and may let go. It leaves you cold for hours.", "Makes someone sicken. It always takes something from whoever does it.", "Lights the dark, keeps beasts back, and can tell a burning house to stop. It listens best when you are calm.",
    "Puts a school you know into something you made, and it stays there. Enchanted things hum when they are near each other.", "Draws a line round a building. Fire, ill wishes and the restless dead have trouble crossing it.", "Makes things grow that had decided not to. The plants lean towards you for days.", "For a few hours people see you a little better than you are. It wears off, and they remember both."};
  return n[static_cast<int>(g)];
}
const char* temperName(float t) { return t < -45 ? "Drives mages out" : t < -15 ? "Afraid of magic" : t < 15 ? "Of two minds about magic" : t < 45 ? "Glad of its mages" : "Reveres its mages"; }

// Mending, growing and shielding pull one way, and cursing pulls hard the other. Nothing pulls neither.
float schoolLean(School g) { static const float n[] = {1, 0.2f, 0.15f, -0.4f, -1.6f, -0.3f, 0.1f, 0.7f, 0.9f, -0.35f}; return n[static_cast<int>(g)]; }
float potency(School g, float mana) { return 1 + clampf(schoolLean(g), -1, 1) * mana * 0.005f; }
const char* manaName(float m) { return m < -60 ? "Deep in the Dark" : m < -30 ? "Leaning Dark" : m < -10 ? "A little Dark" : m <= 10 ? "In balance" : m <= 30 ? "A little Light" : m <= 60 ? "Leaning Light" : "Deep in the Light"; }
std::string threads(School g) {
  const float l = schoolLean(g); if (l > 0.5f) return "Threads of pale gold gather at your hands, slow as dust in a sunbeam. ";
  if (l < -0.32f) return "Violet threads jerk towards your hands, black at the edges, and for a moment there is no sound at all. ";
  return g == School::Fire ? "Threads the colour of a flame gather at your hands. " : g == School::Weather ? "Threads the grey of rain gather at your hands. " : g == School::Enchant ? "Threads the colour of the thing itself gather at your hands. " : "The air shakes like heat over a road, and threads of no colour gather at your hands. ";
}

struct Weave {
  Region& r; Magic& w; Rng rng; const History& h;
  explicit Weave(Region& region) : r(region), w(*region.magic_), h(*region.history_) { rng.s = w.dice; }
  ~Weave() { w.dice = rng.s; }
  Weave(const Weave&) = delete;
  Weave& operator=(const Weave&) = delete;
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  int32_t event(int t, Ev k, Id a, Id b, Id place, int amount, int weight) { return r.at(t).happen(k, a, b, place, static_cast<float>(amount), weight); }

  // The person themselves, where they live. Null when they are dead or gone for good.
  Person* person(int32_t soul, int& t) {
    if (soul == kPlayerSoul) { t = r.player_; return t < 0 ? nullptr : &r.at(t).P(r.at(t).player_); }
    if (soul < 0) return nullptr;
    t = r.homeOf(soul); if (t < 0 || t >= r.size()) return nullptr;
    const Id i = r.at(t).localOf(soul); if (i < 0 || i >= static_cast<Id>(r.at(t).people_.size())) return nullptr;
    Person& p = r.at(t).P(i); return p.alive && (p.inTown || p.away) ? &p : nullptr;
  }
  // Every spell pulls the Mana a little, and the further it has gone the harder it is to pull further.
  void pull(School g, float by) { const float d = schoolLean(g) * by; w.mana = clampf(w.mana + d * (d * w.mana > 0 ? 1 - std::fabs(w.mana) * 0.01f : 1.0f), -99, 99); }
  // One in ten has tried it. They have a book, or an aunt.
  static bool tried(const Person& p) { return static_cast<float>(mix64(static_cast<uint64_t>(p.soul) * 977u + 3u) % 1000) < 90 + p.trait[Openness] * 60 + (isElf(p.folk) ? 200.0f : p.folk == Folk::HalfElf ? 30.0f : 0.0f); }
  Mage* mage(int32_t soul) { for (Mage& g : w.mages) if (g.soul == soul) return &g; return nullptr; }
  float base(int t) const {
    float v = 0; for (const Past& e : h.events) if (e.place == t) v += e.kind == PastKind::Saint ? 26.0f : e.kind == PastKind::Plague ? -13.0f : e.kind == PastKind::Burning ? -9.0f : e.kind == PastKind::GreatFire ? -8.0f : e.kind == PastKind::Beast ? -4.0f : 0.0f;
    return clampf(v + 8 + static_cast<float>(mix64(static_cast<uint64_t>(t) * 7919u + static_cast<uint64_t>(r.sites_[ix(t)].x * 131 + r.sites_[ix(t)].y)) % 41) - 20, -60, 60);
  }
  void stoke(int t, int32_t soul, float by) {
    for (Dread& d : w.dread) if (d.town == t && d.soul == soul) { d.heat = clampf(d.heat + by, 0, 100); return; }
    if (by > 0) w.dread.push_back({static_cast<int16_t>(t), soul, std::min(by, 100.0f)});
  }
  float heat(int t, int32_t soul) const { for (const Dread& d : w.dread) if (d.town == t && d.soul == soul) return d.heat; return 0; }
  void sway(int t, float by) { w.temper[ix(t)] = clampf(w.temper[ix(t)] + by, -100, 100); }
  void frighten(int t, float by) { w.fear[ix(t)] = clampf(w.fear[ix(t)] + by, 0, 100); }

  // ---------------------------------------------------------------- where it begins

  bool canCarry(const Town& c, const Person& p) const { return c.resident(p) && !w.find(p.soul) && c.age(p) >= 14 && c.age(p) <= 66; }
  void wakeIn(Town& c, Person& p, School g, float power) { Mage q; q.soul = p.soul; q.school = g; q.power = power; q.since = today(); q.renown = c.age(p) > 30 && rng.chance(0.5f + w.temper[ix(c.index_)] * 0.005f) ? Renown::Known : Renown::Hidden; if (g == School::Curse && q.renown == Renown::Known) q.renown = Renown::Whispered; w.mages.push_back(q); }
  // Of those who try, it comes to the open-hearted and the sleepless, and to children who were shown early.
  Id chosen(const Town& c) {
    Id best = None; float top = -1; for (const Person& p : c.people_) { if (!canCarry(c, p) || !tried(p)) continue; float s = rng.unit() + p.trait[Openness] * 0.12f + std::max(0.0f, p.trait[Worry]) * 0.1f; for (Id q : {p.mother, p.father}) if (q >= 0 && w.find(c.P(q).soul)) s += 0.5f; if (p.illness > 0.5f) s += 0.3f; if (s > top) { top = s; best = p.id; } }
    return best;
  }
  int wanted() const { int n = 0; for (int t = 0; t < r.size(); ++t) for (const Person& p : r.town(t).people_) n += r.town(t).resident(p); return std::max(kSchools + 2, n / 100); }  // one in a hundred
  // Who showed them: somebody at home, or somebody in town who is better at it than they are. Otherwise, a book.
  void taught(const Town& c, Mage& q, const Person& p) { for (Id i : {p.mother, p.father}) if (i >= 0) if (const Mage* m = w.find(c.P(i).soul); m && m->school == q.school) { q.taughtBy = m->soul; return; } for (const Mage& m : w.mages) if (m.school == q.school && m.soul != q.soul && m.power > q.power && c.localOf(m.soul) >= 0 && m.renown == Renown::Known) { q.taughtBy = m.soul; return; } }
  School rarest() { int n[kSchools] = {}; for (const Mage& g : w.mages) ++n[static_cast<int>(g.school)]; const int from = rng.below(kSchools); int best = from; for (int k = 1; k < kSchools; ++k) { const int g = (from + k) % kSchools; if (n[g] < n[best]) best = g; } return static_cast<School>(best); }
  void begin() {
    w.mana = rng.bell() * 14;
    for (int t = 0; t < r.size(); ++t) { w.temper.push_back(base(t)); w.fear.push_back(8); w.seen.push_back(r.town(t).nextEvent_ - 1); }
    const int n = wanted(); for (int k = 0; k < n; ++k) {
      int t = 0; if (k > 2) { const int roll = rng.below(r.size() + 3); t = std::max(0, roll - 3); } Town& c = r.at(t); const Id i = chosen(c); if (i < 0) continue;
      School g = rarest(); const bool proper = k < 2; if (proper && g == School::Curse) g = School::Enchant; const float power = proper ? rng.range(78, 94) : rng.range(15, 58), more = rng.range(4, 30);  // one in a thousand is a proper mage
      wakeIn(c, c.P(i), g, power); Mage& q = w.mages.back(); q.reach = proper ? 100.0f : std::min(74.0f, power + more); if (proper) q.renown = Renown::Known; taught(c, q, c.P(i));
    }
    for (Mage& g : w.mages) {  // somebody was already driven out before the player came
      int t = 0; Person* p = person(g.soul, t); if (!p || !w.exiles.empty() || g.power < 30 || g.school == School::Curse || !canLeave(r.at(t), *p)) continue;
      g.renown = Renown::Known; g.wonders = 3; const int32_t since = today() - 40; banish(t, *p, false); if (!w.exiles.empty()) { w.exiles.back().since = since; w.exiles.back().until = today() + 200; }
    }
  }

  // ---------------------------------------------------------------- wonders

  // What a wonder does to the person who did it.
  void spend(Mage& g, Person& p, float strain) { g.strain = clampf(g.strain + strain, 0, 100); g.power = std::max(g.power, std::min(g.reach, g.power + 0.4f)); p.rest = clampf(p.rest - strain * 0.5f, 0, 100); if (g.strain > 70) p.health = std::max(20.0f, p.health - 3); }
  int32_t wonder(int t, Id by, Id to, Id place, School g, bool harm, bool open) {
    pull(g, harm ? 1.6f : 0.7f); Town& c = r.at(t); const int32_t e = event(t, Ev::Wonder, by, to, place, static_cast<int>(g) + (harm ? kHarmful : 0), open ? 2 : 0); for (Id i : {by, to}) if (i >= 0 && c.P(i).inTown) c.learn(c.P(i), e, by, None, 0, 1);
    if (open) c.witness(e, place);
    return e;
  }
  void work(int t, Mage& g, Person& p) {
    Town& c = r.at(t); if (!p.inTown || p.act.kind == Act::Jail || c.age(p) < 14 || p.injury > 0.5f || g.strain > 60) return;
    const bool open = g.renown == Renown::Known; const Id home = c.houseOf(p).home;
    switch (g.school) {
      case School::Mend: {
        Id best = None; float top = 0.25f; for (const Person& q : c.people_) {
          if (!c.resident(q) || q.id == p.id || std::max(q.illness, q.injury) < 0.3f) continue;
          const Rel* k = c.findRel(p.id, q.id); const float love = q.household == p.household ? 1.2f : k ? k->affection * 0.012f : 0.0f; const float s = love + std::max(q.illness, q.injury) * 0.4f + (open ? 0.25f + p.trait[Kindness] * 0.3f : -0.5f); if (s > top) { top = s; best = q.id; }
        }
        if (best < 0 || !rng.chance(0.5f)) return;
        Person& q = c.P(best); const float by = (0.25f + g.power * 0.004f) * potency(g.school, w.mana); q.illness = std::max(0.0f, q.illness - by); q.injury = std::max(0.0f, q.injury - by); p.health = std::max(20.0f, p.health - 4); if (rng.chance(0.06f)) p.illness = std::max(p.illness, 0.3f);
        const int32_t e = wonder(t, p.id, best, q.act.place, g.school, false, open || rng.chance(0.25f)); for (Id i : c.houseOf(q).members) if (i != best && c.P(i).inTown) c.learn(c.P(i), e, p.id, None, 0, 1); c.noteLife(best, e); Rel& k = c.rel(best, p.id); k.affection = clampf(k.affection + 14, -100, 100); k.trust = clampf(k.trust + 10, -100, 100); ++g.wonders; spend(g, p, 20); return;
      }
      case School::Sight: {
        if (!rng.chance(0.2f)) return;
        for (size_t i = c.events_.size(); i-- > 0;) {
          const Event e = c.events_[i]; if (c.today() - static_cast<int>(e.t / kDay) > 9) break;
          const Id did = e.kind == Ev::Theft ? e.a : e.kind == Ev::Murdered && e.a < 0 ? static_cast<Id>(e.amount) - 1 : None; if (e.origin >= 0 || e.closed || did < 0 || did == p.id || did >= static_cast<Id>(c.people_.size())) continue;
          c.learn(p, e.id, did, None, 0, 0.95f); if (open) wonder(t, p.id, None, p.act.place, g.school, false, true); ++g.wonders; spend(g, p, 25); return;
        }
        return;
      }
      case School::Weather: if (c.weather_.rain > 0 || (c.weather_.dryness < 0.55f && c.fires_ == 0) || !rng.chance(0.3f)) return;
        rain(c, 0.7f); { const Id sq = c.findPlace(PlaceKind::Square, None); wonder(t, p.id, None, open ? sq : p.act.place, g.school, false, open); } ++g.wonders; spend(g, p, 45); return;
      case School::Dead: for (size_t i = 0; i < w.haunts.size(); ++i) if (w.haunts[i].town == t && w.haunts[i].known && rng.chance(0.15f + g.power * 0.002f)) { rest(i, p.id, open); pull(g.school, 0.7f); ++g.wonders; spend(g, p, 35); return; } return;
      case School::Curse: {
        if (!rng.chance(0.022f - p.trait[Kindness] * 0.015f)) return;
        Id foe = None; float low = -42; for (const Rel& k : p.rels) if (k.affection < low && c.resident(c.P(k.other)) && c.age(c.P(k.other)) >= 16) { low = k.affection; foe = k.other; } if (foe < 0) return;
        curse(t, foe, p.soul, p.id); ++g.harms; p.health = std::max(20.0f, p.health - 8); spend(g, p, 40); return;
      }
      case School::Enchant: {  // things that don't wear out, for people they like
        if (!rng.chance(0.10f)) return;
        Id best = None; float top = 20; for (const Household& q : c.households_) { if (q.members.empty() || q.guest || q.toolWear + q.furnitureWear < 70) continue; const Rel* k = c.findRel(p.id, q.members[0]); const float s = (q.id == p.household ? 60.0f : k ? k->affection : 0.0f) + q.toolWear * 0.2f; if (s > top) { top = s; best = q.id; } } if (best < 0) return;
        Household& q = c.households_[ix(best)]; const float much = 30 + g.power * 0.6f; q.toolWear = std::max(-60.0f, q.toolWear - much); q.furnitureWear = std::max(-60.0f, q.furnitureWear - much); if (best != p.household && q.coin > 60) { q.coin -= 9; c.houseOf(p).coin += 9; }
        const Id to = q.members[0]; wonder(t, p.id, to == p.id ? None : to, p.act.place, g.school, false, open); ++g.wonders; spend(g, p, 30); return;
      }
      case School::Ward: {
        if (!rng.chance(0.09f)) return;
        Id where = home >= 0 && c.warded(home) <= 0 ? home : None; if (where < 0) { float top = 30; for (const Rel& k : p.rels) { const Person& q = c.P(k.other); if (!c.resident(q) || q.household < 0 || c.houseOf(q).home < 0 || k.affection < top || c.warded(c.houseOf(q).home) > 0) continue; top = k.affection; where = c.houseOf(q).home; } } if (where < 0) return;
        ward(t, where, g.power * potency(g.school, w.mana)); wonder(t, p.id, None, where, g.school, false, open); ++g.wonders; spend(g, p, 30); return;
      }
      case School::Grow: {
        if (!rng.chance(0.12f)) return;
        for (Business& b : c.businesses_) if (b.kind == BizKind::Farm && b.open) { const float much = (4 + g.power * 0.12f) * potency(g.school, w.mana); b.stock[static_cast<int>(Good::Grain)] += much; b.stock[static_cast<int>(Good::Vegetables)] += much; wonder(t, p.id, b.owner == p.id ? None : b.owner, b.place, g.school, false, open); ++g.wonders; spend(g, p, 30); return; }
        return;
      }
      case School::Glamour: {  // somebody miserable has a better day than they expected
        if (!rng.chance(0.10f)) return;
        Id best = None; float low = 0; for (const Rel& k : p.rels) { Person& q = c.P(k.other); if (c.resident(q) && k.affection > 20 && q.mood < low) { low = q.mood; best = q.id; } } if (best < 0) return;
        Person& q = c.P(best); q.joy = clampf(q.joy + 35, 0, 100); q.mood = clampf(q.mood + 20, -100, 100); wonder(t, p.id, best, q.act.place, g.school, false, open); ++g.wonders; spend(g, p, 25); return;
      }
      default:  // fire comes when it is not wanted
        if (p.mood < -45 && home >= 0 && !p.visitor && rng.chance(0.004f)) { c.ignite(home, None); stoke(t, p.soul, 18); ++g.harms; spend(g, p, 30); } return;
    }
  }
  void ward(int t, Id place, float power) { const int32_t until = today() + 30 + static_cast<int32_t>(power * 0.6f); for (Warding& x : w.wards) if (x.town == t && x.place == place) { x.until = std::max(x.until, until); x.power = std::max(x.power, std::min(100.0f, power)); return; } if (w.wards.size() < 400) w.wards.push_back({static_cast<int16_t>(t), place, until, std::min(100.0f, power)}); }
  void rain(Town& c, float much) { c.weather_.rain = std::max(c.weather_.rain, much); c.weather_.cloud = std::max(c.weather_.cloud, 0.85f); c.weather_.dryness = std::max(0.0f, c.weather_.dryness - 0.45f); }
  // Whoever is cursed knows only that something is wrong, and has their own idea whose doing it is.
  int32_t curse(int t, Id victim, int32_t by, Id caster) {
    Town& c = r.at(t); Person& q = c.P(victim); for (Hex& x : w.hexes) if (x.town == t && x.who == victim) { x.until = std::max(x.until, today() + 20); return -1; }
    pull(School::Curse, 1); if (q.household >= 0) if (const float safe = c.warded(c.houseOf(q).home); safe > 0 && rng.chance(safe)) return -1;  // it breaks against the door
    w.hexes.push_back({static_cast<int16_t>(t), victim, by, today() + static_cast<int32_t>(20 * potency(School::Curse, w.mana))}); q.illness = std::max(q.illness, 0.3f);
    Id guess = None; float worst = 8; for (const Rel& k : q.rels) { const Person& o = c.P(k.other); if (!o.alive || !(o.inTown || o.away) || o.household == q.household) continue; const float s = -k.affection * 0.5f + heat(t, o.soul) + (w.find(o.soul) && w.find(o.soul)->renown == Renown::Known ? 14.0f : 0.0f); if (s > worst) { worst = s; guess = k.other; } }
    const int32_t e = event(t, Ev::Cursed, None, victim, c.houseOf(q).home, caster + 1, 2); c.learn(q, e, guess, None, 0, 1); for (Id i : c.houseOf(q).members) if (i != victim && c.P(i).inTown) c.learn(c.P(i), e, guess, victim, 1, 0.8f);
    if (guess >= 0) stoke(t, c.P(guess).player ? kPlayerSoul : c.P(guess).soul, 14);
    return e;
  }

  // ---------------------------------------------------------------- the dead who stay

  void haunt(int t, Id who, Id by) {
    Town& c = r.at(t); if (who < 0) return; const Person& p = c.P(who); if (p.visitor || p.livesIn != t || p.household < 0) return; const Id home = c.houseOf(p).home; if (home < 0 || (c.warded(home) > 0 && rng.chance(c.warded(home)))) return; if (w.mana > 10 && rng.chance(w.mana * 0.005f)) return;  // the Light lets them go
    for (const Haunting& x : w.haunts) if (x.town == t && (x.who == who || x.place == home)) return;
    if (w.haunts.size() < 60) { Haunting x; x.id = w.next++; x.town = static_cast<int16_t>(t); x.who = who; x.place = home; x.by = by; x.since = today(); w.haunts.push_back(x); }
  }
  int32_t rest(size_t i, Id by, bool open) {
    const Haunting x = w.haunts[i]; w.haunts.erase(w.haunts.begin() + static_cast<std::ptrdiff_t>(i)); Town& c = r.at(x.town); const int32_t e = event(x.town, Ev::Laid, by, x.who, x.place, 0, 2); ++w.laid; c.noteLife(by, e);
    if (c.L(x.place).household >= 0) for (Id k : c.households_[ix(c.L(x.place).household)].members) if (c.P(k).inTown) { c.learn(c.P(k), e, by, None, 0, 1); Rel& q = c.rel(k, by); if (k != by) q.trust = clampf(q.trust + 12, -100, 100); c.P(k).joy = clampf(c.P(k).joy + 15, 0, 100); }
    if (open) c.witness(e, x.place);
    if (x.by >= 0 && by >= 0 && c.P(x.by).alive) for (size_t k = c.events_.size(); k-- > 0;) if (c.events_[k].kind == Ev::Murdered && c.events_[k].b == x.who) { const int32_t m = c.events_[k].id; c.learn(c.P(by), m, x.by, None, 0, 1); break; }  // and now somebody knows
    return e;
  }
  void night() {
    for (size_t i = 0; i < w.haunts.size(); ++i) {
      Haunting& x = w.haunts[i]; Town& c = r.at(x.town); const Place& pl = c.L(x.place); if (pl.household < 0 || !pl.built) { if (today() - x.since > 60) { w.haunts.erase(w.haunts.begin() + static_cast<std::ptrdiff_t>(i--)); } continue; }
      if (today() - x.since < 3 || !rng.chance(0.4f)) continue;
      const std::vector<Id> who = c.households_[ix(pl.household)].members; bool awake = false; for (Id k : who) { Person& p = c.P(k); if (!c.present(p, x.place)) continue; awake = awake || p.player || c.age(p) > 5; p.rest = clampf(p.rest - 10, 0, 100); p.joy = clampf(p.joy - 7, 0, 100); }
      if (!awake) continue;
      if (!x.known) { x.known = true; const int32_t e = event(x.town, Ev::Haunted, None, x.who, x.place, 0, 2); for (Id k : who) if (c.present(c.P(k), x.place)) c.learn(c.P(k), e, None, None, 0, 1); frighten(x.town, 6); }
    }
  }

  // ---------------------------------------------------------------- the neighbours

  bool canLeave(const Town& c, const Person& p) const {
    if (!c.resident(p) || p.id == c.mayor_ || c.age(p) < 18 || c.age(p) > 68 || p.pregnantUntil > 0 || p.jailUntilDay > c.today() || p.household < 0) return false;
    bool child = false, other = false; for (Id i : c.houseOf(p).members) if (i != p.id && (c.P(i).inTown || c.P(i).away)) { if (c.age(c.P(i)) < 18) child = true; else other = true; } return !child || other;
  }
  int refuge(int t) const { int best = -1; float top = 1e9f; for (size_t i = 0; i < h.marks.size(); ++i) { const Mark& m = h.marks[i]; if (m.kind == MarkKind::Lair) continue; bool taken = false; for (const Exile& e : w.exiles) taken = taken || e.mark == static_cast<int>(i); for (const Band& b : r.wilds_->bands) taken = taken || (dangerous(b.kind) && b.denX == m.x && b.denY == m.y); if (taken) continue; const Site& s = r.sites_[ix(t)]; const float dx = static_cast<float>(m.x - s.x), dy = static_cast<float>(m.y - s.y), d = std::sqrt(dx * dx + dy * dy) + (m.kind == MarkKind::Shrine ? 0.0f : 25.0f); if (d < top) { top = d; best = static_cast<int>(i); } } return best; }
  void banish(int t, Person& p, bool told) {
    Town& c = r.at(t); const int m = refuge(t); if (m < 0) return;
    if (told) { const int32_t e = event(t, Ev::Banished, None, p.id, c.findPlace(PlaceKind::Gate, None), 0, 3); c.witness(e, c.findPlace(PlaceKind::Square, None)); c.noteLife(p.id, e); c.learn(p, e, None, None, 0, 1); for (Id i : c.houseOf(p).members) if (i != p.id && c.P(i).inTown) c.learn(c.P(i), e, None, None, 0, 1); }
    if (p.partner >= 0 && p.bond != Bond::Married) c.endBond(p, false);
    if (p.business >= 0) c.leaveJob(p.id, Ev::Count);
    for (Business& b : c.businesses_) if (b.owner == p.id) c.pickHeir(b, p);
    r.depart(t, p.id, Why::Exile); w.exiles.push_back({static_cast<int16_t>(t), p.soul, static_cast<int16_t>(m), today(), today() + 120 + rng.below(120)});
  }
  // Nobody keeps a parent out once there is no other.
  bool needed(const Exile& x) { int t = 0; const Person* p = x.soul == kPlayerSoul ? nullptr : person(x.soul, t); if (!p || p->household < 0) return false; const Town& c = r.town(t); bool child = false; for (Id i : c.houseOf(*p).members) { const Person& q = c.P(i); if (i == p->id || !(q.inTown || q.away)) continue; if (c.age(q) >= 18) return false; child = true; } return child; }
  void comeBack(size_t i) { const Exile x = w.exiles[i]; w.exiles.erase(w.exiles.begin() + static_cast<std::ptrdiff_t>(i)); if (x.soul == kPlayerSoul) return; int t = 0; Person* p = person(x.soul, t); if (!p || !p->away) return; r.homecome(t, p->id); Town& c = r.at(t); const Id gate = c.findPlace(PlaceKind::Gate, None); const int32_t e = event(t, Ev::CameBack, p->id, None, gate, 0, 2); c.noteLife(p->id, e); c.witness(e, gate); for (Id k : c.houseOf(*p).members) if (k != p->id && c.P(k).inTown) c.learn(c.P(k), e, None, None, 0, 1); }

  // What everything that happened today makes people think.
  void weigh(int t) {
    Town& c = r.at(t); int32_t& last = w.seen[ix(t)]; size_t k = c.events_.size(); while (k > 0 && c.events_[k - 1].id > last) --k; const size_t upto = c.events_.size(); const float small = clampf(kNeighbours / static_cast<float>(c.people_.size() + 60), 0.3f, 1.6f);
    for (; k < upto; ++k) {
      const Event e = c.events_[k]; last = e.id; if (e.origin >= 0) continue; const int32_t doer = e.a >= 0 ? (e.a == c.player_ ? kPlayerSoul : c.P(e.a).soul) : -1;
      switch (e.kind) {
        case Ev::Wonder: {
          const int what = static_cast<int>(e.amount); const bool harm = what >= kHarmful, open = e.weight >= 2; const School g = static_cast<School>(what % kHarmful); if (doer < 0) break;
          if (e.closed) if (Mage* q = mage(doer)) { q->strain = clampf(q->strain + 14, 0, 100); ++q->wonders; }
          if (!open) break;
          sway(t, small * (harm ? -7.0f : g == School::Mend ? 1.3f : g == School::Grow ? 1.1f : g == School::Weather || g == School::Ward || g == School::Enchant ? 0.8f : 0.3f)); stoke(t, doer, harm ? 34 : w.temper[ix(t)] < 0 ? 5 - w.temper[ix(t)] * 0.09f : 1.5f);
          if (Mage* q = mage(doer)) if (q->renown != Renown::Known) q->renown = q->renown == Renown::Hidden ? Renown::Whispered : Renown::Known;
          break;
        }
        case Ev::Cursed: frighten(t, 9 * small); sway(t, -3 * small); break;
        case Ev::Fever: frighten(t, 20); break;
        case Ev::HarvestFailed: frighten(t, 14); break;
        case Ev::Preyed: frighten(t, 1.5f * small); break;
        case Ev::Festival: frighten(t, -8); break;
        case Ev::Death: if (e.amount < 16) frighten(t, 6 * small); else if (e.a >= 0 && rng.chance(e.amount < 50 ? 0.35f : 0.03f)) haunt(t, e.a, None); break;  // some go too soon to believe it
        case Ev::Murdered: { frighten(t, 7 * small); const Id by = e.a >= 0 ? e.a : static_cast<Id>(e.amount) - 1; if (rng.chance(0.75f)) haunt(t, e.b, by < static_cast<Id>(c.people_.size()) ? by : None); break; }
        case Ev::Perished: if (rng.chance(0.5f)) haunt(t, e.b, None); break;
        case Ev::Laid: sway(t, 2 * small); frighten(t, -6); if (doer >= 0) stoke(t, doer, w.temper[ix(t)] < 0 ? 3.0f : 0.0f); break;
        default: break;
      }
    }
  }
  void lookForSomeone(int t) {
    Town& c = r.at(t); for (const Charge& q : w.charges) if (q.town == t) return;
    // Someone who is frightened, and someone it is easy to be frightened of.
    Id says = None; float top = 0.1f; for (const Person& p : c.people_) { if (!c.resident(p) || c.age(p) < 18 || w.find(p.soul) || p.act.kind == Act::Sleep) continue; const float s = p.trait[Worry] * 0.6f - p.trait[Kindness] * 0.5f - p.trait[Openness] * 0.2f + rng.range(0, 0.8f); if (s > top) { top = s; says = p.id; } } if (says < 0) return;
    int32_t whom = -1; float worst = 26; for (const Person& p : c.people_) {
      if (p.id == says || p.household == c.P(says).household || (!p.player && !canLeave(c, p)) || (p.player && (r.player_ != t || !p.inTown))) continue;
      const int32_t soul = p.player ? kPlayerSoul : p.soul; if (w.banned(soul, t)) continue;
      const Rel* k = c.findRel(says, p.id); float s = heat(t, soul) - (k ? k->affection * 0.35f + k->trust * 0.1f : 0.0f) + (p.livesIn == t && (p.soul >> 20) != t ? 5.0f : 0.0f) + (p.trait[Sociability] < -0.4f ? 5.0f : 0.0f) + rng.range(0, 14); if (const Mage* g = w.find(soul)) s += (g->renown == Renown::Known ? 10.0f : g->renown == Renown::Whispered ? 6.0f : 0.0f) + (g->renown != Renown::Hidden && schoolLean(g->school) < 0 ? std::max(0.0f, w.mana) * 0.3f : 0.0f); if (s > worst) { worst = s; whom = soul; } }
    if (whom < 0) return;
    int at = 0; Person* q = person(whom, at); if (!q || at != t) return;
    const Id sq = c.findPlace(PlaceKind::Square, None); const int32_t e = event(t, Ev::Accused, says, q->id, sq, 0, 3); c.learn(c.P(says), e, says, None, 0, 1); c.learn(*q, e, says, None, 0, 1); c.witness(e, sq); c.noteLife(q->id, e); w.charges.push_back({static_cast<int16_t>(t), whom, c.P(says).soul, today() + 3}); stoke(t, whom, 15); frighten(t, -10);
  }
  // Every grown neighbour has a say. Returns the share who would let them stay.
  float mercy(int t, const Person& p, float swing) {
    Town& c = r.at(t); const int32_t soul = p.player ? kPlayerSoul : p.soul; const float hot = heat(t, soul), mood = w.temper[ix(t)]; float yes = 0, all = 0;
    for (const Person& q : c.people_) { if (!c.resident(q) || c.age(q) < 18 || q.id == p.id) continue; const Rel* k = c.findRel(q.id, p.id); const float v = (k ? k->affection * 0.9f + k->trust * 0.4f + k->respect * 0.3f - k->fear * 0.5f : 0.0f) + (q.household == p.household ? 80.0f : 0.0f) + mood * 0.45f + q.trait[Kindness] * 26 + q.trait[Openness] * 10 - q.trait[Worry] * 14 - hot * 0.42f + 16 + swing + rng.range(-16, 16) + (p.faction >= 0 && q.faction == p.faction ? 30.0f : 0.0f); yes += v > 0; ++all; }
    return all > 0 ? yes / all : 1;
  }
  void clearName(int t, Person& p, int32_t accuser) {
    Town& c = r.at(t); Id hall = c.findPlace(PlaceKind::Hall, None); if (hall < 0) hall = c.findPlace(PlaceKind::Square, None); const int32_t e = event(t, Ev::Cleared, None, p.id, hall, 0, 3); c.learn(p, e, None, None, 0, 1); c.noteLife(p.id, e); c.witness(e, hall); stoke(t, p.player ? kPlayerSoul : p.soul, -60); sway(t, 4); frighten(t, -12);
    if (const Id i = c.localOf(accuser); i >= 0 && c.P(i).alive && i != p.id) { Rel& k = c.rel(p.id, i); k.affection = clampf(k.affection - 45, -100, 100); k.trust = clampf(k.trust - 50, -100, 100); }
  }
  void judge(size_t i) {
    const Charge q = w.charges[i]; w.charges.erase(w.charges.begin() + static_cast<std::ptrdiff_t>(i)); int t = 0; Person* p = person(q.soul, t); if (!p || (t != q.town && q.soul != kPlayerSoul)) return;
    if (q.soul == kPlayerSoul) { exilePlayer(q.town, 60); return; }  // they were given their days, and said nothing
    if (!p->inTown || !canLeave(r.at(t), *p) || mercy(t, *p, 0) >= 0.5f) { clearName(t, *p, q.accuser); ++w.cleared; return; }
    banish(t, *p, true); ++w.banished; stoke(t, q.soul, -100); sway(t, -2); frighten(t, -25);
  }
  void exilePlayer(int t, int days) { Town& c = r.at(t); if (c.player_ < 0) return; const Id sq = c.findPlace(PlaceKind::Square, None); const int32_t e = event(t, Ev::Banished, None, c.player_, sq, 0, 3); c.witness(e, sq); for (Exile& x : w.exiles) if (x.soul == kPlayerSoul && x.town == t) { x.until = today() + days; return; } w.exiles.push_back({static_cast<int16_t>(t), kPlayerSoul, static_cast<int16_t>(-1), today(), today() + days}); stoke(t, kPlayerSoul, -50); }

  void bless(int t) {
    Town& c = r.at(t); const Id temple = c.findPlace(PlaceKind::Temple, None); if (temple < 0 || c.L(temple).business < 0) return; Id priest = None; for (Id i : c.B(c.L(temple).business).staff) if (c.present(c.P(i), temple)) { priest = i; break; } if (priest < 0) return;
    int came = 0; for (Id i : c.L(temple).occupants) { Person& p = c.P(i); if (i == priest || !c.awakeHere(p, temple)) continue; ++came; p.joy = clampf(p.joy + 6, 0, 100); p.faith = clampf(p.faith + 8, 0, 100); for (Memory& m : p.memories) if (m.feeling < -0.4f) m.strength *= 0.97f; for (Hex& x : w.hexes) if (x.town == t && x.who == i) x.until -= 6; }
    if (came >= 4) { const int32_t e = event(t, Ev::Blessed, priest, None, temple, came, 1); c.witness(e, temple); w.fear[ix(t)] *= 0.93f; }
    for (size_t i = 0; i < w.haunts.size(); ++i) if (w.haunts[i].town == t && w.haunts[i].known && today() - w.haunts[i].since > 14 && rng.chance(0.12f)) { rest(i, priest, true); break; }
  }

  void morning() {
    // The rest of the world pulls on it too, and the Keepers of the Star pull it back the harder the further it goes.
    w.mana = clampf(w.mana + rng.bell() * 0.9f - w.mana * (0.004f + 0.012f * std::max(0.0f, std::fabs(w.mana) - 30) / 70), -99, 99);
    w.wards.erase(std::remove_if(w.wards.begin(), w.wards.end(), [&](const Warding& x) { return today() >= x.until; }), w.wards.end());
    if (const float heal = r.charmed(School::Mend), grow = r.charmed(School::Grow); r.player_ >= 0 && (heal > 0 || grow > 0)) { Town& c = r.at(r.player_); Person& p = c.P(c.player_); p.injury = std::max(0.0f, p.injury - 0.05f * heal); if (p.household >= 0) c.houseOf(p).pantry[static_cast<int>(Good::Vegetables)] += 0.4f * grow; }
    for (size_t i = 0; i < w.mages.size(); ++i) { int t = 0; if (person(w.mages[i].soul, t)) { w.mages[i].strain = std::max(0.0f, w.mages[i].strain - 9); continue; } w.mages.erase(w.mages.begin() + static_cast<std::ptrdiff_t>(i--)); }
    for (size_t i = 0; i < w.exiles.size(); ++i) { const Exile& x = w.exiles[i]; int t = 0; const bool gone = x.soul != kPlayerSoul && !person(x.soul, t); if (gone) { w.exiles.erase(w.exiles.begin() + static_cast<std::ptrdiff_t>(i--)); continue; } if (today() >= x.until || needed(x) || (x.soul != kPlayerSoul && today() - x.since > 30 && w.temper[ix(x.town)] > 20 && rng.chance(0.03f))) { comeBack(i); --i; } }
    for (int t = 0; t < r.size(); ++t) {
      weigh(t); Town& c = r.at(t); w.temper[ix(t)] += (base(t) - w.temper[ix(t)]) * 0.004f; w.fear[ix(t)] += (12 + std::max(0.0f, -w.mana) * 0.3f - w.fear[ix(t)]) * 0.03f;  // everyone is more afraid in the Dark
      if (dateOf(r.now_).weekday == kRestDay) bless(t);
      if (rng.chance(clampf(w.fear[ix(t)] * 0.00045f - w.temper[ix(t)] * 0.00015f + std::max(0.0f, w.mana - 15) * 0.0001f, 0, 0.05f))) lookForSomeone(t);
      for (size_t i = 0; i < w.hexes.size(); ++i) if (w.hexes[i].town == t) { Person& p = c.P(w.hexes[i].who); if (!p.alive || today() >= w.hexes[i].until) { w.hexes.erase(w.hexes.begin() + static_cast<std::ptrdiff_t>(i--)); continue; } p.joy = clampf(p.joy - 9, 0, 100); if (p.illness < 0.42f) p.illness += 0.05f; if (p.household >= 0 && !p.player) c.houseOf(p).coin *= 0.985f; }
    }
    for (size_t i = 0; i < w.charges.size(); ++i) if (today() >= w.charges[i].due) { judge(i); --i; }
    for (size_t i = 0; i < w.mages.size(); ++i) { int t = 0; if (Person* p = person(w.mages[i].soul, t)) work(t, w.mages[i], *p); }
    for (size_t i = 0; i < w.dread.size(); ++i) { w.dread[i].heat = w.dread[i].heat * 0.985f - 0.05f; if (w.dread[i].heat < 1) w.dread.erase(w.dread.begin() + static_cast<std::ptrdiff_t>(i--)); }
    if (static_cast<int>(w.mages.size()) < wanted() && rng.chance(0.03f)) { const int t = rng.below(r.size()); Town& c = r.at(t); const Id i = chosen(c); if (i >= 0) { const School g = rarest(); const float power = rng.range(8, 30), more = rng.range(15, 55); const bool proper = rng.chance(0.1f); wakeIn(c, c.P(i), g, power); Mage& q = w.mages.back(); q.renown = Renown::Hidden; q.reach = proper ? 100.0f : std::min(74.0f, power + more); taught(c, q, c.P(i)); } }
    w.strain = std::max(0.0f, w.strain - 14);
  }
  void hourly() {
    const int hour = static_cast<int>(r.now_ % kDay) / 60; if (hour == 10) morning(); if (hour == 1) night();
    for (Mage& g : w.mages) if (g.school == School::Fire && g.strain < 50) { int t = 0; Person* p = person(g.soul, t); if (!p || !p->inTown || r.at(t).fires_ == 0) continue; Town& c = r.at(t); for (Place& pl : c.places_) if (pl.fire > 0.1f && rng.chance(0.35f)) { pl.fire = 0.05f; const bool open = g.renown == Renown::Known || p->trait[Courage] > 0.1f; wonder(t, p->id, None, open ? pl.id : p->act.place, g.school, false, open); ++g.wonders; spend(g, *p, 45); break; } }
  }
};

// ---------------------------------------------------------------- the region's side of it

void Region::wakeMagic() { magic_ = std::make_unique<Magic>(); magic_->dice = rng_.s ^ 0x4d414749ULL; for (auto& t : towns_) t->magic_ = magic_.get(); Weave(*this).begin(); }
void Region::enchantment() { if (magic_ && !magic_->temper.empty()) Weave(*this).hourly(); }

DeedResult Region::learnFrom(Id teacher) {
  sync(); Magic& w = *magic_; if (player_ < 0) return {false, ""};
  Town& c = at(player_); const DeedResult near = c.approach(teacher); if (!near.ok) return near;
  const Person& p = c.P(teacher); if (c.asleep(p)) return {false, p.given + " is asleep."};
  const Rel* k = c.findRel(teacher, c.player_); const float like = k ? k->affection * 0.6f + k->trust * 0.6f : 0.0f; const Mage* g = w.find(p.soul);
  if (!g || (g->renown == Renown::Hidden && like < 45)) return {false, p.given + " looks at you as if you had asked for the moon. \"I wouldn't know anything about that.\""};
  if (like < 32) return {false, "\"It isn't a trick,\" says " + p.given + ". \"I'd have to know you a good deal better.\""};
  if (w.lesson > c.today() - 3) return {false, "\"Not again so soon,\" says " + p.given + ". \"Let it settle.\""};
  const int i = static_cast<int>(g->school); if (w.known[i] >= g->power) return {false, "\"You've had all I know,\" says " + p.given + ". They seem almost sorry."};
  return lesson(p.soul, p.given, "You sit with " + p.given + " until it gets dark. ");
}
DeedResult Region::lesson(int32_t soul, const std::string& given, const std::string& scene) {
  Magic& w = *magic_; const Mage* g = w.find(soul); if (!g) return {false, ""}; const School what = g->school; const int i = static_cast<int>(what); const bool first = w.known[i] <= 0; w.known[i] = std::min(std::max(w.known[i], g->power), first ? 12.0f : w.known[i] + 5); w.lesson = town(player_).today();
  static const char* const how[] = {"Nothing happens for hours. Then a cut on your hand closes while you are looking at it.", "They ask what is in the box. You say a blue button. You have never seen the box before.", "They tell you to stop asking and start listening. A drop falls on the table, indoors.",
    "They put out the lamp and wait. After a while there are three of you in the room.", "They show you how it is done, and then what it did to them. They want you to look at that for longer.", "They hold a candle and tell you to be calm at it. On the ninth try it lights.",
    "They give you two spoons and ask which one is theirs. One of them is humming.", "They draw a line on the floor with a finger and ask you to step over it. You find you would rather not.", "They plant a bean and you both look at it until it is embarrassed into moving.", "They talk to you for an hour, and only afterwards do you notice that their coat is not blue, and never was."};
  advance(240); return {true, scene + (first ? std::string(how[i]) : "It comes more easily than last time, and costs a little less.") + (first ? " You have the beginnings of " + std::string(schoolName(what)) + "." : " " + given + " nods.")};
}
int Region::hermitMinutes(int exile) const { const Magic& w = *magic_; if (player_ < 0 || exile < 0 || exile >= static_cast<int>(w.exiles.size()) || w.exiles[ix(exile)].mark < 0) return -1; return trek(delveWalk(player_, w.exiles[ix(exile)].mark)); }
DeedResult Region::visitHermit(int exile, bool learn) {
  sync(); Magic& w = *magic_; const int mins = hermitMinutes(exile); if (mins < 0) return {false, "Nobody lives there."};
  if (outside_) return {false, "Set out from a town."};
  if (depths_->inside >= 0) return {false, "Not from in here."};
  if (wilds_->facing >= 0) return {false, facingText()};
  if (mins > 720) return {false, "That is more than a day's walk. Get closer first."};
  const Exile x = w.exiles[ix(exile)]; Town& from = at(x.town); const Id who = from.localOf(x.soul); if (who < 0) return {false, "Nobody lives there."}; const std::string given = from.P(who).given, place = history_->marks[ix(x.mark)].name; const Id self = meetPlayer(x.town);
  Town& c = at(player_); const Id me = c.player_; if (c.P(me).injury > 0.6f) return {false, "You are too badly hurt to go anywhere."};
  leaveTown(); advance(mins); Rel& k = from.rel(who, self); DeedResult out; const Mage* g = w.find(x.soul); bool still = w.exile(x.soul) != nullptr;
  if (!still) out = {false, "The fire at " + place + " is cold and " + given + " has gone. They may have been let home."};
  else {
    const bool first = k.familiarity < 1; Household& mine = c.houseOf(c.P(me)); std::string gave; for (Good f : {Good::Bread, Good::Meat, Good::Fish, Good::Vegetables}) if (gave.empty() && mine.pantry[static_cast<int>(f)] >= 1) { mine.pantry[static_cast<int>(f)] -= 1; gave = " You share what food you brought."; }
    k.affection = clampf(k.affection + (gave.empty() ? 9.0f : 16.0f), -100, 100); k.trust = clampf(k.trust + 10, -100, 100); k.familiarity = clampf(k.familiarity + 15, 0, 100); k.lastMetDay = from.today();
    const std::string meet = first ? given + " watches you come the whole way up, holding a stick. When you don't throw anything, they put it down." + gave + " They have not talked to anyone in weeks, and it all comes out at once." : given + " has seen you from a long way off and put water on." + gave;
    if (learn && g && k.affection >= 22 && w.lesson <= from.today() - 3 && w.known[static_cast<int>(g->school)] < g->power) out = lesson(x.soul, given, meet + " ");
    else { advance(60); out = {!learn, meet + (learn ? !g || w.known[static_cast<int>(g->school)] >= g->power ? " There is nothing left for them to teach you." : k.affection >= 22 ? " \"Let the last lesson settle first,\" they say." : " \"Come again,\" they say, when you ask to be taught. \"Then we'll see.\"" : "")}; }
  }
  advance(mins); enterTown(player_); watchPlayer(); return out;
}

std::string Region::castRefusal(School g) const { const Magic& w = *magic_; if (player_ < 0 || w.known[static_cast<int>(g)] <= 0) return "You don't know how."; if (w.strain > 70) return "You reach for it, and there is nothing there. You need to rest."; return ""; }
// What a spell does once it has worked. `might` is how strongly it lands: a spell made of two parts does each a little less.
struct Casting {
  Region& r; Weave& v; Town& c; Id me, to, at; float skill, might; int eyes;
  std::string stare() const { return eyes == 0 ? std::string(" Nobody else saw.") : " " + std::to_string(eyes) + (eyes == 1 ? " other person" : " others") + " saw, and nobody says anything for a moment."; }
  std::string land(School g, size_t which) {
    Magic& w = v.w; Person& self = c.P(me); const int t = r.player_; const float k = might * potency(g, w.mana); const bool sure = to == me;
    switch (g) {
      case School::Mend: { Person& p = c.P(to); const bool asleep = c.asleep(p) && !sure; const float by = (0.22f + skill * 0.006f) * k; p.illness = std::max(0.0f, p.illness - by); p.injury = std::max(0.0f, p.injury - by); for (Hex& x : w.hexes) if (x.town == t && x.who == to) x.until -= 12; if (sure) { v.pull(g, 0.7f); return "You put your own hand where it hurts. After a while it hurts less."; }
        if (asleep && eyes == 0) { v.pull(g, 0.7f); return p.given + " sleeps through it. In the morning they will think they simply got better."; }
        const int32_t e = v.wonder(t, me, to, at, g, false, eyes > 0); c.noteLife(to, e); Rel& q = c.rel(to, me); q.affection = clampf(q.affection + 18, -100, 100); q.trust = clampf(q.trust + 14, -100, 100); q.familiarity = clampf(q.familiarity + 10, 0, 100); self.health = std::max(20.0f, self.health - 3); return "Something goes out of " + p.given + " and some of it stays in you. They look at their own hands, and then at yours." + stare(); }
      case School::Sight: v.pull(g, 0.7f); return r.secretOf(to);
      case School::Weather: v.rain(c, 0.8f * k); v.wonder(t, me, None, at, g, false, eyes > 0); return "You ask. The light goes yellow, then grey, and then it is raining." + stare();
      case School::Dead: { const Haunting x = w.haunts[which]; const Person& gone = c.P(x.who); const std::string n = gone.given; const bool told = x.by >= 0 && c.P(x.by).alive; const std::string text = n + " is sitting where they used to sit. " + (told ? "\"It was " + c.fullName(x.by) + ",\" they say. \"I thought somebody should know.\"" : "\"Nobody came,\" they say. \"I waited, and nobody came.\"") + " Then the chair is only a chair." + stare(); v.pull(g, 0.7f); v.rest(which, me, eyes > 0); return text; }
      case School::Curse: { const std::string n = c.P(to).given; v.curse(t, to, kPlayerSoul, me); self.health = std::max(20.0f, self.health - 8); self.joy = clampf(self.joy - 20, 0, 100); if (eyes > 0) v.wonder(t, me, to, at, g, true, true); return "You say it quietly. " + n + " shivers and pulls their coat closed. You feel it go through you on the way out." + stare(); }
      case School::Fire: { if (c.fires_ == 0) { v.pull(g, 0.3f); return "Every candle in the place lights itself, and bows."; } for (Place& pl : c.places_) if (pl.fire > 0) pl.fire = 0.05f; const Id sq = c.findPlace(PlaceKind::Square, None); v.wonder(t, me, None, sq, g, false, true); return "You tell it to stop, and it lies down like a dog. Everyone with a bucket turns round to look at you."; }
      case School::Ward: v.ward(t, at, (30 + skill * 0.7f) * k); v.wonder(t, me, None, at, g, false, eyes > 0); return "You walk once round the inside of the walls with your hand out. The draught stops. So does something else you had got used to." + stare();
      case School::Grow: {
        const float much = (6 + skill * 0.2f) * k; const Place& pl = c.L(at); std::string text;
        if (pl.business >= 0 && c.B(pl.business).kind == BizKind::Farm) { Business& b = c.B(pl.business); b.stock[static_cast<int>(Good::Grain)] += much; b.stock[static_cast<int>(Good::Vegetables)] += much; if (b.owner >= 0 && b.owner != me) { Rel& q = c.rel(b.owner, me); q.affection = clampf(q.affection + 8, -100, 100); q.trust = clampf(q.trust + 5, -100, 100); } text = "The rows stand up straight, all at once, like children who have heard the teacher."; }
        else { Household& h = c.houseOf(self); h.pantry[static_cast<int>(Good::Vegetables)] += much * 0.4f; text = "There are beans by evening. You did not plant beans."; }
        v.wonder(t, me, None, at, g, false, eyes > 0); return text + stare(); }
      case School::Glamour: w.shining = static_cast<int32_t>(r.now_ / 60) + 5; w.shine = (0.2f + skill * 0.004f) * k; v.pull(g, 0.7f); return "You look in the back of a spoon until you like what you see, and then you keep hold of it. It should last about five hours.";
      default: return "";
    }
  }
};

bool onPerson(School g) { return g == School::Mend || g == School::Sight || g == School::Curse; }

// Why it can't be tried on that, or empty.
std::string Region::castCheck(School g, int target, size_t& which) const {
  const Magic& w = *magic_; const Town& c = town(player_); const Id me = c.player_, here = c.P(me).act.place;
  if (onPerson(g)) {
    if (target == me) { if (g != School::Mend) return "Not on yourself."; }
    if (g == School::Mend && c.P(target).illness < 0.05f && c.P(target).injury < 0.05f) return (target == me ? std::string("You have") : c.P(target).given + " has") + " nothing that needs mending.";
    if (g == School::Curse && c.age(c.P(target)) < 16) return "You think better of it.";
  } else if (g == School::Dead) { which = 0; while (which < w.haunts.size() && w.haunts[which].id != target) ++which; if (which >= w.haunts.size() || w.haunts[which].town != player_) return "Nobody answers."; }
  else if (g == School::Weather && c.weather_.rain > 0.5f && c.fires_ == 0) return "It is already raining. You feel slightly foolish.";
  else if (g == School::Fire && c.fires_ == 0) return "You light a candle by looking at it, and blow it out again. There is nothing burning here that needs you.";
  else if (g == School::Enchant) return "You need something to put it into.";
  else if (g == School::Ward && (here < 0 || c.L(here).outdoor || !c.L(here).usable())) return "There are no walls here to draw it round.";
  else if (g == School::Grow) { const Place& pl = c.L(here); const bool farm = pl.business >= 0 && c.B(pl.business).kind == BizKind::Farm, own = c.playerHome() >= 0 && here == c.playerHome(); if (!farm && !own) return "Nothing here is trying to grow. Go to a farm, or home."; }
  return "";
}

DeedResult Region::cast(School g, int target) {
  sync(); Magic& w = *magic_; if (g >= School::Count) return {false, ""}; if (const std::string no = castRefusal(g); !no.empty()) return {false, no};
  Town& c = at(player_); const Id me = c.player_; float& skill = w.known[static_cast<int>(g)]; const bool inside = depths_->inside >= 0;
  if (g == School::Fire && inside) { depths_->light += 30 + static_cast<int>(skill); w.strain += 18; skill = std::min(100.0f, skill + 1.5f); return {true, "You hold out your hand and there is light in it. It will last a while."}; }
  if (outside_ || inside || c.P(me).away) return {false, "Not here."};
  if (onPerson(g) && target != me) { const DeedResult near = c.approach(target); if (!near.ok) return near; }
  size_t which = 0; if (const std::string no = castCheck(g, target, which); !no.empty()) return {false, no};
  Id at_ = c.P(me).act.place; if (g == School::Dead) { at_ = w.haunts[which].place; const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(at_), ""} : c.goTo(at_); if (!go.ok) return go; if (const std::string no = castCheck(g, target, which); !no.empty()) return {false, no}; }
  Weave v(*this); static const float cost[kSchools] = {24, 26, 40, 34, 34, 38, 36, 32, 30, 26}; w.strain = std::min(100.0f, w.strain + cost[static_cast<int>(g)] * (1 - skill * 0.004f)); if (w.strain > 85) harm(player_, me, 0.12f);
  const bool works = v.rng.chance(0.5f + skill * 0.006f + (w.blessed > c.today() ? 0.1f : 0.0f) + 0.15f * charmed(g) + (potency(g, w.mana) - 1) * 0.3f); skill = std::min(100.0f, skill + (works ? 2.2f : 1.2f) * (1 - skill * 0.008f)); int eyes = 0; for (Id i : c.L(at_).occupants) eyes += i != me && i != target && c.awakeHere(c.P(i), at_);
  static const char* const flat[kSchools] = {"You wait for it to come. It doesn't, and you are both a little embarrassed.", "You see a table, a coat, a dog. Nothing that means anything.", "One cloud. It thinks about it, and moves on.", "Something is in the room. It won't speak to you tonight.", "You think it as hard as you can. Nothing moves, except something behind your own ribs.",
    "You tell the fire to stop. It is not listening.", "", "You draw the line. A cat walks over it.", "You encourage it for an hour. A weed comes up.", "You look in the back of a spoon. It is still you."};
  if (!works) { c.advance(10); return {false, flat[static_cast<int>(g)]}; }
  const std::string text = threads(g) + Casting{*this, v, c, me, onPerson(g) ? static_cast<Id>(target) : None, at_, skill, 1, eyes}.land(g, which);
  ++w.wonders; c.advance(15); return {true, text};
}

// ---------------------------------------------------------------- books, charms, and spells nobody has cast before

DeedResult Region::study(School g) {
  sync(); Magic& w = *magic_; if (player_ < 0 || g >= School::Count) return {false, ""}; if (outside_ || depths_->inside >= 0) return {false, "Not out here. You need a table, and a lamp."};
  Town& c = at(player_); float& k = w.known[static_cast<int>(g)]; Household& mine = c.houseOf(c.P(c.player_)); const bool first = k <= 0;
  if (w.lesson >= c.today()) return {false, "You've had enough for one day. The words have started to move."};
  if (k >= 45) return {false, "You have read everything there is to read about it. The rest is practice, or somebody who knows more than the books."};
  if (first && mine.coin < 18) return {false, "A book about " + std::string(schoolName(g)) + " costs 18 coins. You don't have it."};
  if (first) { mine.coin -= 18; c.treasury_ += 18; } w.lesson = c.today(); k = std::min(45.0f, k + (first ? 5.0f : 2.5f * (1 - k * 0.012f)));
  static const char* const how[kSchools] = {"The first chapter is about washing your hands. On the last page, the cut on your thumb has closed.", "It says to look at a wall until the wall gives up. You are there some time. Then you know what is for supper next door.", "There is a diagram of a cloud, and a stern note. A single drop lands on the page.", "It says to leave a chair out. You leave a chair out. After midnight it is a little nearer the table.",
    "Somebody has written in the margin of every page: are you sure? By the end your hands are cold.", "Nine ways to light a candle, and one way to ask it. You try the tenth, and it does.", "It tells you to choose a spoon, and mean it. By morning you could pick that spoon out of a hundred.", "You chalk the line as it shows you. A moth flies up to it, and thinks again.", "You follow the steps with an onion. The onion sprouts. You feel you have been introduced.", "The book is dull and brown, until you close it. It was never brown."};
  advance(180); return {true, first ? std::string(how[static_cast<int>(g)]) + " You have the beginnings of " + schoolName(g) + "." : k >= 45 ? "You close the book for the last time. It has nothing left to tell you." : "You read until the lamp smokes. It is slower than being shown, but it goes in."};
}

float Region::charmed(School g) const {
  float best = 0; if (craft_) for (const Thing& t : craft_->things) if (t.charm == static_cast<int8_t>(g) && ((!wielded(t.form) && !worn(t.form)) || t.id == craft_->wield || t.id == craft_->wear)) best = std::max(best, static_cast<float>(t.charmed) * 0.01f);
  return best;
}

DeedResult Region::enchant(int32_t thing, School bound) {
  sync(); Magic& w = *magic_; if (bound >= School::Count || bound == School::Enchant) return {false, ""}; if (const std::string no = castRefusal(School::Enchant); !no.empty()) return {false, no};
  if (w.known[static_cast<int>(bound)] <= 0) return {false, "You can't put in what you don't have."};
  if (outside_ || depths_->inside >= 0) return {false, "You need a table, and quiet."};
  const Thing* found = craft_->find(thing); if (!found || !finished(found->form) || found->form == Form::Candle) return {false, "It has to be something made, and meant to last."};
  if (found->charm >= 0) return {false, "There is something in it already. It hums at you."};
  Thing one = *found; one.count = 1; float& skill = w.known[static_cast<int>(School::Enchant)]; const float other = w.known[static_cast<int>(bound)]; const std::string name = thingName(one, static_cast<int32_t>(now_ / kDay));
  Weave v(*this); w.strain = std::min(100.0f, w.strain + 46 * (1 - skill * 0.004f)); const bool works = v.rng.chance(0.45f + skill * 0.006f + one.work * 0.1f); skill = std::min(100.0f, skill + (works ? 2.6f : 1.4f) * (1 - skill * 0.008f));
  if (!works) { advance(120); return {false, "You hold the " + name + " and the thing you mean, one in each hand, for two hours. They don't take to each other. The " + name + " is unharmed."}; }
  one.charm = static_cast<int8_t>(bound); one.charmed = static_cast<uint8_t>(clampf((20 + skill * 0.4f + other * 0.4f) * potency(bound, w.mana), 5, 100)); one.id = craft_->next++;
  for (size_t i = 0; i < craft_->things.size(); ++i) if (craft_->things[i].id == thing) { const bool held = craft_->wield == thing, on = craft_->wear == thing; if (--craft_->things[i].count <= 0) craft_->things.erase(craft_->things.begin() + static_cast<std::ptrdiff_t>(i)); if (held) craft_->wield = one.id; if (on) craft_->wear = one.id; break; }
  craft_->things.push_back(one); v.pull(bound, 0.5f); ++w.wonders; advance(120); return {true, threads(School::Enchant) + "They go into the " + name + " one by one, and the last of them makes a sound, very low, that doesn't stop. It will hum whenever there is another one near it."};
}

std::string Region::inventRefusal(School a, School b) const {
  const Magic& w = *magic_; if (player_ < 0 || a >= School::Count || b >= School::Count) return "You can't.";
  for (School g : {a, b}) { if (g == School::Dead) return "The dead won't be hurried into anything new."; if (g == School::Enchant) return "Enchanting goes into things, and not into the air."; if (w.known[static_cast<int>(g)] < 20) return "You would need to know more about " + std::string(schoolName(g)) + " first."; }
  if (w.spells.size() >= 12) return "You have as many spells of your own as you can keep straight.";
  for (const Spell& s : w.spells) if ((s.a == a && s.b == b) || (s.a == b && s.b == a)) return "You have already made that one. You called it " + s.name + ".";
  return "";
}
DeedResult Region::invent(School a, School b, const std::string& name) {
  sync(); Magic& w = *magic_; if (const std::string no = inventRefusal(a, b); !no.empty()) return {false, no}; if (outside_ || depths_->inside >= 0) return {false, "You need a table, and quiet."}; const int32_t day = town(player_).today(); if (w.lesson >= day) return {false, "Your head is full. Try it tomorrow."};
  Spell s; for (char ch : name) if (static_cast<unsigned char>(ch) >= 32 && s.name.size() < 40) s.name += ch; if (s.name.empty()) return {false, "It wants a name before it will hold still."}; s.a = a; s.b = b; w.lesson = day; const float skill = std::min(w.known[static_cast<int>(a)], w.known[static_cast<int>(b)]); bool works; { Weave v(*this); works = v.rng.chance(0.35f + skill * 0.007f); } w.strain = std::min(100.0f, w.strain + 40); advance(300);
  if (!works) { for (School g : {a, b}) { float& k = w.known[static_cast<int>(g)]; k = std::min(100.0f, k + 0.8f); } return {false, "It nearly holds. Then the two halves of it notice each other, and there is a smell of burnt hair. You learned something, mostly about hair."}; }
  s.skill = skill * 0.5f; w.spells.push_back(s); return {true, "Some time before dawn it holds. " + std::string(a == b ? "It is " + std::string(schoolName(a)) + ", folded over on itself." : "It is part " + std::string(schoolName(a)) + " and part " + schoolName(b) + ", and it looks like you: anyone who knows you would know whose it was.") + " Nobody has ever cast " + s.name + " before."};
}
DeedResult Region::castSpell(int spell, int target) {
  sync(); Magic& w = *magic_; if (player_ < 0 || spell < 0 || spell >= static_cast<int>(w.spells.size())) return {false, ""}; Spell& s = w.spells[ix(spell)]; for (School g : {s.a, s.b}) if (const std::string no = castRefusal(g); !no.empty()) return {false, no};
  if (outside_ || depths_->inside >= 0 || at(player_).P(at(player_).player_).away) return {false, "Not here."};
  Town& c = at(player_); const Id me = c.player_; const bool person = onPerson(s.a) || onPerson(s.b); if (target < 0 || target >= static_cast<Id>(c.people_.size())) target = me;
  if (person && target != me) { const DeedResult near = c.approach(target); if (!near.ok) return near; } size_t which = 0; std::string no[2]; const School part[2] = {s.a, s.b}; for (int i = 0; i < 2; ++i) no[i] = castCheck(part[i], target, which); const int parts = s.a == s.b ? 1 : 2;
  if (!no[0].empty() && (parts == 1 || !no[1].empty())) return {false, no[0]};
  const Id at_ = c.P(me).act.place; const float skill = clampf(s.skill, 0, 100); Weave v(*this); w.strain = std::min(100.0f, w.strain + 44 * (1 - skill * 0.004f)); if (w.strain > 85) harm(player_, me, 0.12f);
  const bool works = v.rng.chance(0.45f + skill * 0.006f); s.skill = std::min(100.0f, skill + (works ? 2.6f : 1.5f) * (1 - skill * 0.008f)); ++s.cast; if (!works) { c.advance(10); return {false, capital(s.name) + " gets as far as your fingertips and forgets what it was. It is still very new."}; }
  int eyes = 0; for (Id i : c.L(at_).occupants) eyes += i != me && i != target && c.awakeHere(c.P(i), at_); std::string text; for (int i = 0; i < parts; ++i) if (no[i].empty()) text += (text.empty() ? "" : " ") + Casting{*this, v, c, me, static_cast<Id>(target), at_, skill, parts == 1 ? 1.5f : 0.8f, i + 1 < parts && no[1].empty() ? 0 : eyes}.land(part[i], which);
  ++w.wonders; c.advance(15); return {true, threads(std::fabs(schoolLean(s.a)) > std::fabs(schoolLean(s.b)) ? s.a : s.b) + text};
}

// The thing they would least like anyone to know.
std::string Region::secretOf(Id who) const {
  const Town& c = town(player_); const Person& p = c.P(who); const std::string n = p.given; const Magic& w = *magic_;
  for (size_t i = c.events_.size(); i-- > 0;) { const Event& e = c.events_[i]; if (e.origin >= 0) continue; if (e.kind == Ev::Murdered && (e.a == who || (e.a < 0 && static_cast<Id>(e.amount) - 1 == who)) && e.b >= 0) return "You see " + n + "'s hands, and what they did to " + c.fullName(e.b) + "."; if (e.kind == Ev::Cursed && static_cast<Id>(e.amount) - 1 == who && e.b >= 0) return "You see " + n + " at night, saying " + c.fullName(e.b) + "'s name over and over."; if (e.kind == Ev::Theft && e.a == who && !e.closed) return "You see " + n + " counting " + coinText(e.amount) + " that came from " + c.L(e.place).name + "."; }
  if (const Mage* g = w.find(p.soul)) return "It is like looking into a lamp. " + n + " casts, in secret or out of it: " + schoolName(g->school) + ".";
  if (c.secretive(p)) return "You see " + n + " in the dark with other people, swearing something to " + powers_->list[ix(p.faction)].name + ".";
  const Rel *love = nullptr, *hate = nullptr; for (const Rel& k : p.rels) { if (!c.P(k.other).alive || k.other == c.player_) continue; if (k.other != p.partner && k.attraction > 35 && (!love || k.attraction > love->attraction)) love = &k; if (k.affection < -30 && (!hate || k.affection < hate->affection)) hate = &k; }
  if (love) return "You see one face, over and over. " + c.fullName(love->other) + ". " + n + " has never said a word about it.";
  if (hate) return "There is something black and patient in there, and it has " + c.fullName(hate->other) + "'s name on it.";
  return p.trait[Worry] > 0.2f ? "You see a dark road and " + n + " running. It is only a dream they keep having." : "You see " + n + " at a window, perfectly content. Some people are hiding nothing at all.";
}

DeedResult Region::askBlessing() {
  sync(); Magic& w = *magic_; if (player_ < 0 || outside_) return {false, "There is no temple here."}; Town& c = at(player_); const Id temple = c.findPlace(PlaceKind::Temple, None); Person& me = c.P(c.player_); if (temple < 0) return {false, "There is no temple here."};
  const Exile* out = w.banned(kPlayerSoul, player_); const float fee = out ? 60.0f : 6.0f; Household& mine = c.houseOf(me); if (mine.coin < fee) return {false, out ? "It would take " + coinText(fee) + " to the temple before they would speak for you." : "The bowl by the door expects " + coinText(fee) + "."};
  if (!c.placed_) { const DeedResult go = c.goTo(temple); if (!go.ok) return go; } else c.placePlayer(temple);
  Id priest = None; if (c.L(temple).business >= 0) for (Id i : c.B(c.L(temple).business).staff) if (c.awakeHere(c.P(i), temple)) { priest = i; break; } if (priest < 0) return {false, "The temple is empty. Come back when somebody is there."};
  mine.coin -= fee; c.B(c.L(temple).business).coin += fee; me.faith = clampf(me.faith + 25, 0, 100); me.joy = clampf(me.joy + 10, 0, 100); w.blessed = std::max(w.blessed, c.today() + 3); for (size_t i = 0; i < w.hexes.size(); ++i) if (w.hexes[i].town == player_ && w.hexes[i].who == me.id) w.hexes[i].until = 0;
  const std::string n = c.P(priest).given; c.advance(20); if (out) { for (size_t i = 0; i < w.exiles.size(); ++i) if (w.exiles[i].soul == kPlayerSoul && w.exiles[i].town == player_) { w.exiles.erase(w.exiles.begin() + static_cast<std::ptrdiff_t>(i)); break; } return {true, n + " takes the coin, and then your arm, and walks you once around the square where everyone can see. That is all it takes. People look away first."}; }
  return {true, n + " puts a thumb to your forehead and says the old words. You don't know if it does anything. You feel lighter for three days."};
}

std::string Region::chargeText() const {
  const Magic& w = *magic_; for (const Charge& q : w.charges) if (q.soul == kPlayerSoul) { const Town& c = town(q.town); const Id i = c.localOf(q.accuser); const int d = std::max(0, q.due - c.today()); return (i >= 0 ? c.fullName(i) : std::string("Somebody")) + " has accused you of witchcraft in the square at " + c.name() + ". The town will decide " + (d <= 0 ? "today" : d == 1 ? "tomorrow" : "in " + std::to_string(d) + " days") + "."; }
  return "";
}
DeedResult Region::answerCharge(Plea plea) {
  sync(); Magic& w = *magic_; size_t i = 0; while (i < w.charges.size() && w.charges[i].soul != kPlayerSoul) ++i; if (i >= w.charges.size()) return {false, "Nobody has accused you of anything."};
  const Charge q = w.charges[i]; if (player_ != q.town || outside_ || depths_->inside >= 0) return {false, "You would have to be there to answer it."}; Town& c = at(q.town); Person& me = c.P(c.player_); Household& mine = c.houseOf(me);
  if (plea == Plea::Pay) { if (mine.coin < 40) return {false, "You don't have the 40 coins that would make this go away."}; mine.coin -= 40; c.treasury_ += 40; w.charges.erase(w.charges.begin() + static_cast<std::ptrdiff_t>(i)); Weave v(*this); v.stoke(q.town, kPlayerSoul, -15); return {true, "The coins go into the town box, and the matter goes into a drawer. Nobody has changed their mind about you."}; }
  w.charges.erase(w.charges.begin() + static_cast<std::ptrdiff_t>(i)); bool has = false; for (float k : w.known) has = has || k > 0;
  float part = 0; { Weave v(*this); part = v.mercy(q.town, me, plea == Plea::Confess ? (w.temper[ix(q.town)] > 0 ? 22.0f : -14.0f) : has && v.heat(q.town, kPlayerSoul) > 40 ? -10.0f : 6.0f); }
  const std::string said = plea == Plea::Confess ? "You tell them the truth. It is very quiet in the hall. " : has ? "You tell them they are mistaken, and watch them decide whether you are lying. " : "You tell them you have never done any such thing, which is true. "; const std::string count = std::to_string(static_cast<int>(part * 100 + 0.5f)) + " in every hundred would have you stay. ";
  if (part >= 0.5f) { Weave v(*this); v.clearName(q.town, me, q.accuser); if (plea == Plea::Confess) v.sway(q.town, 6); return {true, said + count + "You walk out by the front door."}; }
  { Weave v(*this); v.exilePlayer(q.town, 60); } return {false, said + count + "Nobody in " + c.name() + " will speak to you now, except the few who are fond of you. The temple might, for a price."};
}

// Sent away by a court, for as long as it says. An exile lives at one of the old places, like those driven out for magic.
bool Region::castOut(int t, Id who, int days) {
  Weave v(*this); Town& c = at(t); Magic& w = *magic_; if (who == c.player_) { const int32_t until = v.today() + days; for (Exile& x : w.exiles) if (x.soul == kPlayerSoul && x.town == t) { x.until = std::max(x.until, until); return true; } w.exiles.push_back({static_cast<int16_t>(t), kPlayerSoul, static_cast<int16_t>(-1), v.today(), until}); return true; }
  if (!v.canLeave(c, c.P(who))) return false;
  const size_t n = w.exiles.size(); v.banish(t, c.P(who), false); if (w.exiles.size() == n) return false; w.exiles.back().until = v.today() + days; return true;
}

bool Region::magicSound() const {
  const Magic& w = *magic_; const int t = size(), marks = static_cast<int>(history_->marks.size()); auto num = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; auto who = [&](int q, Id i) { return q >= 0 && q < t && i >= 0 && i < static_cast<Id>(town(q).people_.size()) && town(q).P(i).household >= 0; };
  if (w.temper.size() != ix(t) || w.fear.size() != ix(t) || w.seen.size() != ix(t) || !num(w.strain, 0, 200) || w.mages.size() > 5000 || !num(w.mana, -99, 99) || w.wards.size() > 400 || w.spells.size() > 12 || !num(w.shine, 0, 3)) return false;
  for (const Warding& x : w.wards) if (x.town < 0 || x.town >= t || x.place < 0 || x.place >= static_cast<Id>(town(x.town).places_.size()) || !num(x.power, 0, 100)) return false;
  for (const Spell& x : w.spells) if (x.name.empty() || x.name.size() > 40 || x.a >= School::Count || x.b >= School::Count || x.a == School::Dead || x.b == School::Dead || x.a == School::Enchant || x.b == School::Enchant || !num(x.skill, 0, 100)) return false;
  for (float v : w.temper) if (!num(v, -100, 100)) return false;
  for (float v : w.fear) if (!num(v, 0, 100)) return false;
  for (float v : w.known) if (!num(v, 0, 100)) return false;
  auto soul = [&](int32_t s) { if (s == kPlayerSoul) return true; if (s < 0) return false; const int q = homeOf(s); if (q < 0 || q >= t) return false; const Id i = town(q).localOf(s); return i >= 0 && who(q, i); };
  auto there = [&](int q, int32_t s) { const Id i = town(q).localOf(s); return i >= 0 && i < static_cast<Id>(town(q).people_.size()) && town(q).P(i).household >= 0; };
  for (const Mage& g : w.mages) if (!soul(g.soul) || g.soul == kPlayerSoul || g.school >= School::Count || g.renown > Renown::Known || !num(g.power, 0, 101) || !num(g.strain, 0, 101) || !num(g.reach, 0, 101)) return false;
  for (const Haunting& x : w.haunts) if (!who(x.town, x.who) || x.place < 0 || x.place >= static_cast<Id>(town(x.town).places_.size()) || (x.by != None && !who(x.town, x.by))) return false;
  for (const Hex& x : w.hexes) if (!who(x.town, x.who)) return false;
  for (const Dread& x : w.dread) if (x.town < 0 || x.town >= t || !soul(x.soul) || !num(x.heat, 0, 101)) return false;
  for (const Charge& x : w.charges) if (x.town < 0 || x.town >= t || !there(x.town, x.soul) || !there(x.town, x.accuser) || (x.soul == kPlayerSoul && town(x.town).player_ < 0)) return false;
  for (const Exile& x : w.exiles) if (x.town < 0 || x.town >= t || !there(x.town, x.soul) || (x.soul == kPlayerSoul ? x.mark != -1 : x.mark < 0 || x.mark >= marks)) return false;
  return true;
}

// ---------------------------------------------------------------- how it looks from the street

// How this person feels about such things: -100 would light the fire, 100 would hold their coat.
float Town::feelsMagic(const Person& p) const {
  if (!magic_ || magic_->temper.empty()) return 0;
  float v = magic_->temper[static_cast<size_t>(index_)] * 0.55f + p.trait[Openness] * 24 + p.trait[Kindness] * 14 - p.trait[Worry] * 20; if (magic_->find(p.soul)) v += 55; if (!magic_->find(p.soul) && Weave::tried(p)) v += 12;
  for (const Memory& m : p.memories) if (const Event* e = findEvent(m.event)) { if (e->kind == Ev::Wonder && e->b == p.id) v += static_cast<int>(e->amount) >= kHarmful ? -35.0f : 45.0f; else if (e->kind == Ev::Cursed && (e->b == p.id || m.feeling < -0.4f)) v -= 30; else if (e->kind == Ev::Laid && m.firsthand) v += 10; }
  return clampf(v, -100, 100);
}
float Town::warded(Id place) const { if (magic_) for (const Warding& x : magic_->wards) if (x.town == index_ && x.place == place) return clampf(0.35f + x.power * 0.006f, 0, 0.95f); return 0; }
Id Town::manaWarden() const {
  for (const Business& b : businesses_) if (b.kind == BizKind::Hall) { Id best = None; for (Id i : b.staff) if (i != b.owner && i != mayor_ && P(i).alive && ageOn(P(i), today()) >= 18 && (best < 0 || i < best)) best = i; return best; }
  return None;
}
bool Town::outcast() const { return magic_ && magic_->banned(kPlayerSoul, index_) != nullptr; }
// Somebody known for mending who lives here and is at home, or None.
Id Town::mender(const Person& p) const {
  if (!magic_ || p.player || feelsMagic(p) < -18) return None;
  for (const Mage& g : magic_->mages) { if (g.school != School::Mend || g.renown != Renown::Known || g.soul == p.soul || g.strain > 60) continue; const Id i = localOf(g.soul); if (i < 0 || !resident(P(i)) || P(i).household < 0 || houseOf(P(i)).home < 0 || !L(houseOf(P(i)).home).usable() || !awakeHere(P(i), houseOf(P(i)).home)) continue; return i; }
  return None;
}
std::string Town::magicTalk(const Person& p) const {
  if (!magic_ || magic_->temper.empty()) return "Card tricks, at the fair. That's as far as it goes here.";
  const Magic& w = *magic_; const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 211u + static_cast<uint64_t>(today() / 7)); const float f = feelsMagic(p); const Rel* me = player_ >= 0 ? findRel(p.id, player_) : nullptr; const float close = me ? me->affection * 0.6f + me->trust * 0.6f : 0;
  if (age(p) < 12) return s % 3 == 0 ? "If you spit over your left shoulder a witch can't count your teeth." : s % 3 == 1 ? "I can do magic. Close your eyes. No, keep them closed." : "Gran says the candle leans towards people who have it. I've been watching the candle.";
  if (player_ >= 0) for (const Charge& q : w.charges) if (q.soul == kPlayerSoul && q.town == index_) return close > 15 ? "They're saying it about you, you know. I told them you were only odd." : "People are talking about you. I'd have an answer ready.";
  for (const Charge& q : w.charges) if (q.town == index_) { const Id i = localOf(q.soul); if (i < 0) continue; if (i == p.id) return "They say I'm a witch. I've lived here all my life. I've held their babies."; if (P(i).household == p.household) return P(i).given + " never hurt anybody. If you have a voice in this town, use it. Please."; return "It's " + fullName(i) + " they're after now. " + (f < -10 ? "There's no smoke without fire." : "It'll be somebody else next month. It's never the ones shouting."); }
  for (const Haunting& x : w.haunts) if (x.town == index_ && x.known && L(x.place).household == p.household) return P(x.who).given + " is still in the house. I hear the chair. I say goodnight to it now, and it stops, for a bit. We need someone who can talk to them.";
  for (const Hex& x : w.hexes) if (x.town == index_ && x.who == p.id) return "Someone's wished me ill. The milk turns, I can't sleep, I can't get warm. The temple helps a little. I'd give a lot to know who.";
  if (const Mage* g = w.find(p.soul)) { if (g->renown == Renown::Known) return "You'll have heard, then. Yes. It's " + std::string(schoolName(g->school)) + ", and no, it isn't free. " + (close > 26 ? "I could show you how it starts, if you're sure." : "People are kind about it in daylight."); if (close > 38) return "Can you keep something? I can... it's " + std::string(schoolName(g->school)) + ". I've not told anybody. Don't look at me like that."; return "No. Why? Who said so?"; }
  for (const Exile& x : w.exiles) if (x.town == index_ && x.soul != kPlayerSoul && past_ && x.mark >= 0) { const Id i = localOf(x.soul); if (i < 0) continue; const std::string at = past_->marks[static_cast<size_t>(x.mark)].name; if (P(i).household == p.household) return P(i).given + " is living at " + at + ", like an animal. If you go that way, take bread. Tell them the door isn't locked."; if (s % 3 == 0) return f < -10 ? "We had one. " + fullName(i) + ". We don't any more, and I sleep better." : "We drove " + fullName(i) + " out, and I stood there and let it happen. They say there's smoke at " + at + " some nights."; }
  if (manaWarden() == p.id) return "I measure it at dawn and chalk it up in the square, like the weather. Today it's " + lower(manaName(w.mana)) + ". " + (w.mana < -25 ? "Every cruel thing anybody casts makes the next one easier. I wish they'd come and look at the board." : w.mana > 25 ? "People think that's good news. Healing's easy, and the White Vigil are polishing their boots." : "That's how I like it. Nobody thanks you for an ordinary number.");
  if (s % 7 == 2 && std::fabs(w.mana) > 22) return w.mana < 0 ? "The Mana's leaning Dark. You can feel it in the evenings. The shadows are a bit wrong." : f > 0 ? "The Mana's leaning Light. Have you seen the dawns? I've been getting up for them." : "The Mana's leaning Light, and now the White Vigil want to know what everybody's been casting.";
  if (s % 6 == 1 && Weave::tried(p)) return (s >> 11) % 2 ? "I tried it once. I had a book. I got a candle to lean, and then I got a headache, and then I got married." : "I can do one thing. I can make a spoon warm. I've never found a use for it.";
  std::vector<const Mage*> around; for (const Mage& g : w.mages) if (g.renown != Renown::Hidden) { const Id i = localOf(g.soul); if (i >= 0 && resident(P(i))) around.push_back(&g); }
  if (!around.empty() && s % 5 != 0) { const Mage& g = *around[static_cast<size_t>((s >> 9) % around.size())]; const std::string n = fullName(localOf(g.soul)); const uint64_t v = (s >> 17) % 3;
    if (g.renown == Renown::Whispered) return f < -10 ? (v == 0 ? "Watch " + n + ". I'm not saying anything. I'm saying watch." : v == 1 ? "Things happen around " + n + ". Things that shouldn't." : "Don't eat at " + n + "'s table. That's all.") : v == 0 ? "There's talk about " + n + ". I'd rather not add to it." : v == 1 ? n + " is a bit different. Leave it there, would you?" : "Some say it's " + n + ". Some said it was my aunt, too.";
    if (g.school == School::Curse) return "I'd be polite to " + n + ". Very polite.";
    static const char* const good[kSchools] = {" put a hand on my boy's chest and the cough stopped. I'll not hear a word against them.", " told me where my ring was. It was in the hen house. Don't ask me how it got there.", " can ask the sky for rain. It costs them, so we only ask when we must.", " talked to my father, after. I know what he wanted to say now. That's worth more than coin.", "", " put out a roof fire from the far side of the street. I was holding a bucket. I felt a fool.",
      " did something to my kettle. It hums. It hasn't boiled dry since.", " walked round our house with a hand on the wall. I've slept like a stone ever since.", " looked at my beans, and now I can't get in the door for beans.", " sat with me when I was low, and the whole room looked like a feast day. I knew it wasn't. I didn't mind."};
    static const char* const bad[kSchools] = {" takes the sickness out of people. Well, where does it go? Nobody asks that.", " looks at you and knows. I cross the road.", " brings rain. So who do we thank for the drought?", " talks to the dead. Some doors are shut for a reason.", "", " lights candles by looking at them. This town is made of wood.",
      " makes things hum. I don't want a spoon with opinions.", " draws lines nobody can see. I'd like to be asked before I'm kept in.", " makes things grow. Nothing should grow in January. It knows that.", " isn't as good-looking as you think. Look twice. That's all I'll say."};
    return f > 15 ? (v ? n + good[static_cast<int>(g.school)] : "Go and see " + n + " if you need help. It's " + schoolName(g.school) + ", real as bread. Knock first, and bring something.") : f < -15 ? (v ? n + bad[static_cast<int>(g.school)] : n + " does it openly, in front of children. One day it'll go wrong, and then we'll see.") : v ? n + " does it. " + capital(schoolName(g.school)) + ". I keep my distance and I keep my manners." : "You'll hear two stories about " + n + ". I think they're both true.";
  }
  return f > 25 ? "My mother had a book. She could tell who was at the door. We didn't talk about it outside the house." : f < -20 ? "The temple says leave it alone, and so do I. It's never once ended well." : s % 5 == 0 ? "I've never seen it done. I've met plenty of people whose cousin has." : s % 5 == 1 ? "It's mostly herbs and good guessing. Mostly." : s % 5 == 2 ? "One in ten tries it. One in a hundred is any use. The other ninety-nine have opinions." : s % 5 == 3 ? "We're very proud of our colleges, in Bretonnia. We'd just rather the neighbours' children went to them." : "If I could do it I'd keep it quiet. Wouldn't you?";
}

}  // namespace hz
