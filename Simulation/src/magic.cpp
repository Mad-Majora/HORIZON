// The gifted, the restless dead, and what neighbours do when they are afraid.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
constexpr int kHarmful = 16;  // added to a wonder's gift when it did harm
constexpr float kNeighbours = 250;
}  // namespace

const char* giftName(Gift g) { static const char* const n[] = {"mending", "the sight", "weather-calling", "speaking with the dead", "cursing", "fire"}; return n[static_cast<int>(g)]; }
const char* giftText(Gift g) {
  static const char* const n[] = {"Takes sickness and wounds out of someone. A little of it stays in you.", "Shows you what somebody is hiding. You sleep badly afterwards.", "Brings rain when you call it. It has to be taken from somewhere, and it leaves you hollow.",
    "The dead who can't rest will talk to you, and may let go. It leaves you cold for hours.", "Makes someone sicken. It always takes something from whoever does it.", "Lights the dark, keeps beasts back, and can tell a burning house to stop. It listens best when you are calm."};
  return n[static_cast<int>(g)];
}
const char* temperName(float t) { return t < -45 ? "Drives the gifted out" : t < -15 ? "Afraid of the gifted" : t < 15 ? "Of two minds about the gifted" : t < 45 ? "Glad of the gifted" : "Reveres the gifted"; }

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
  Gifted* gift(int32_t soul) { for (Gifted& g : w.gifted) if (g.soul == soul) return &g; return nullptr; }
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
  void wakeIn(Town& c, Person& p, Gift g, float power) { Gifted q; q.soul = p.soul; q.gift = g; q.power = power; q.since = today(); q.renown = c.age(p) > 30 && rng.chance(0.5f + w.temper[ix(c.index_)] * 0.005f) ? Renown::Known : Renown::Hidden; if (g == Gift::Curse && q.renown == Renown::Known) q.renown = Renown::Whispered; w.gifted.push_back(q); }
  // It favours the open-hearted and the sleepless, and the children of those who have it.
  Id chosen(const Town& c) {
    Id best = None; float top = -1; for (const Person& p : c.people_) { if (!canCarry(c, p)) continue; float s = rng.unit() + p.trait[Openness] * 0.12f + std::max(0.0f, p.trait[Worry]) * 0.1f; for (Id q : {p.mother, p.father}) if (q >= 0 && w.find(c.P(q).soul)) s += 0.5f; if (p.illness > 0.5f) s += 0.3f; if (s > top) { top = s; best = p.id; } }
    return best;
  }
  int wanted() const { int n = 0; for (int t = 0; t < r.size(); ++t) n += static_cast<int>(r.town(t).households_.size()); return std::max(kGifts + 2, n / 60); }
  Gift rarest() { int n[kGifts] = {}; for (const Gifted& g : w.gifted) ++n[static_cast<int>(g.gift)]; const int from = rng.below(kGifts); int best = from; for (int k = 1; k < kGifts; ++k) { const int g = (from + k) % kGifts; if (n[g] < n[best]) best = g; } return static_cast<Gift>(best); }
  void begin() {
    for (int t = 0; t < r.size(); ++t) { w.temper.push_back(base(t)); w.fear.push_back(8); w.seen.push_back(r.town(t).nextEvent_ - 1); }
    const int n = wanted(); for (int k = 0; k < n; ++k) {
      int t = 0; if (k > 2) { const int roll = rng.below(r.size() + 3); t = std::max(0, roll - 3); } Town& c = r.at(t); const Id i = chosen(c); if (i < 0) continue;
      const Gift g = rarest(); const float power = rng.range(18, 80); wakeIn(c, c.P(i), g, power);
    }
    for (Gifted& g : w.gifted) {  // somebody was already driven out before the player came
      int t = 0; Person* p = person(g.soul, t); if (!p || !w.exiles.empty() || g.power < 30 || g.gift == Gift::Curse || !canLeave(r.at(t), *p)) continue;
      g.renown = Renown::Known; g.wonders = 3; const int32_t since = today() - 40; banish(t, *p, false); if (!w.exiles.empty()) { w.exiles.back().since = since; w.exiles.back().until = today() + 200; }
    }
  }

  // ---------------------------------------------------------------- wonders

  // What a wonder does to the person who did it.
  void spend(Gifted& g, Person& p, float strain) { g.strain = clampf(g.strain + strain, 0, 100); g.power = std::min(100.0f, g.power + 0.4f); p.rest = clampf(p.rest - strain * 0.5f, 0, 100); if (g.strain > 70) p.health = std::max(20.0f, p.health - 3); }
  int32_t wonder(int t, Id by, Id to, Id place, Gift g, bool harm, bool open) {
    Town& c = r.at(t); const int32_t e = event(t, Ev::Wonder, by, to, place, static_cast<int>(g) + (harm ? kHarmful : 0), open ? 2 : 0); for (Id i : {by, to}) if (i >= 0 && c.P(i).inTown) c.learn(c.P(i), e, by, None, 0, 1);
    if (open) c.witness(e, place);
    return e;
  }
  void work(int t, Gifted& g, Person& p) {
    Town& c = r.at(t); if (!p.inTown || p.act.kind == Act::Jail || c.age(p) < 14 || p.injury > 0.5f || g.strain > 60) return;
    const bool open = g.renown == Renown::Known; const Id home = c.houseOf(p).home;
    switch (g.gift) {
      case Gift::Mend: {
        Id best = None; float top = 0.25f; for (const Person& q : c.people_) {
          if (!c.resident(q) || q.id == p.id || std::max(q.illness, q.injury) < 0.3f) continue;
          const Rel* k = c.findRel(p.id, q.id); const float love = q.household == p.household ? 1.2f : k ? k->affection * 0.012f : 0.0f; const float s = love + std::max(q.illness, q.injury) * 0.4f + (open ? 0.25f + p.trait[Kindness] * 0.3f : -0.5f); if (s > top) { top = s; best = q.id; }
        }
        if (best < 0 || !rng.chance(0.5f)) return;
        Person& q = c.P(best); const float by = 0.25f + g.power * 0.004f; q.illness = std::max(0.0f, q.illness - by); q.injury = std::max(0.0f, q.injury - by); p.health = std::max(20.0f, p.health - 4); if (rng.chance(0.06f)) p.illness = std::max(p.illness, 0.3f);
        const int32_t e = wonder(t, p.id, best, q.act.place, g.gift, false, open || rng.chance(0.25f)); for (Id i : c.houseOf(q).members) if (i != best && c.P(i).inTown) c.learn(c.P(i), e, p.id, None, 0, 1); c.noteLife(best, e); Rel& k = c.rel(best, p.id); k.affection = clampf(k.affection + 14, -100, 100); k.trust = clampf(k.trust + 10, -100, 100); ++g.wonders; spend(g, p, 20); return;
      }
      case Gift::Sight: {
        if (!rng.chance(0.2f)) return;
        for (size_t i = c.events_.size(); i-- > 0;) {
          const Event e = c.events_[i]; if (c.today() - static_cast<int>(e.t / kDay) > 9) break;
          const Id did = e.kind == Ev::Theft ? e.a : e.kind == Ev::Murdered && e.a < 0 ? static_cast<Id>(e.amount) - 1 : None; if (e.origin >= 0 || e.closed || did < 0 || did == p.id || did >= static_cast<Id>(c.people_.size())) continue;
          c.learn(p, e.id, did, None, 0, 0.95f); if (open) wonder(t, p.id, None, p.act.place, g.gift, false, true); ++g.wonders; spend(g, p, 25); return;
        }
        return;
      }
      case Gift::Weather: if (c.weather_.rain > 0 || (c.weather_.dryness < 0.55f && c.fires_ == 0) || !rng.chance(0.3f)) return;
        rain(c, 0.7f); { const Id sq = c.findPlace(PlaceKind::Square, None); wonder(t, p.id, None, open ? sq : p.act.place, g.gift, false, open); } ++g.wonders; spend(g, p, 45); return;
      case Gift::Dead: for (size_t i = 0; i < w.haunts.size(); ++i) if (w.haunts[i].town == t && w.haunts[i].known && rng.chance(0.15f + g.power * 0.002f)) { rest(i, p.id, open); ++g.wonders; spend(g, p, 35); return; } return;
      case Gift::Curse: {
        if (!rng.chance(0.022f - p.trait[Kindness] * 0.015f)) return;
        Id foe = None; float low = -42; for (const Rel& k : p.rels) if (k.affection < low && c.resident(c.P(k.other)) && c.age(c.P(k.other)) >= 16) { low = k.affection; foe = k.other; } if (foe < 0) return;
        curse(t, foe, p.soul, p.id); ++g.harms; p.health = std::max(20.0f, p.health - 8); spend(g, p, 40); return;
      }
      default:  // fire comes when it is not wanted
        if (p.mood < -45 && home >= 0 && !p.visitor && rng.chance(0.004f)) { c.ignite(home, None); stoke(t, p.soul, 18); ++g.harms; spend(g, p, 30); } return;
    }
  }
  void rain(Town& c, float much) { c.weather_.rain = std::max(c.weather_.rain, much); c.weather_.cloud = std::max(c.weather_.cloud, 0.85f); c.weather_.dryness = std::max(0.0f, c.weather_.dryness - 0.45f); }
  // Whoever is cursed knows only that something is wrong, and has their own idea whose doing it is.
  int32_t curse(int t, Id victim, int32_t by, Id caster) {
    Town& c = r.at(t); Person& q = c.P(victim); for (Hex& x : w.hexes) if (x.town == t && x.who == victim) { x.until = std::max(x.until, today() + 20); return -1; }
    w.hexes.push_back({static_cast<int16_t>(t), victim, by, today() + 20}); q.illness = std::max(q.illness, 0.3f);
    Id guess = None; float worst = 8; for (const Rel& k : q.rels) { const Person& o = c.P(k.other); if (!o.alive || !(o.inTown || o.away) || o.household == q.household) continue; const float s = -k.affection * 0.5f + heat(t, o.soul) + (w.find(o.soul) && w.find(o.soul)->renown == Renown::Known ? 14.0f : 0.0f); if (s > worst) { worst = s; guess = k.other; } }
    const int32_t e = event(t, Ev::Cursed, None, victim, c.houseOf(q).home, caster + 1, 2); c.learn(q, e, guess, None, 0, 1); for (Id i : c.houseOf(q).members) if (i != victim && c.P(i).inTown) c.learn(c.P(i), e, guess, victim, 1, 0.8f);
    if (guess >= 0) stoke(t, c.P(guess).player ? kPlayerSoul : c.P(guess).soul, 14);
    return e;
  }

  // ---------------------------------------------------------------- the dead who stay

  void haunt(int t, Id who, Id by) {
    Town& c = r.at(t); if (who < 0) return; const Person& p = c.P(who); if (p.visitor || p.livesIn != t || p.household < 0) return; const Id home = c.houseOf(p).home; if (home < 0) return;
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
          const int what = static_cast<int>(e.amount); const bool harm = what >= kHarmful, open = e.weight >= 2; const Gift g = static_cast<Gift>(what % kHarmful); if (doer < 0) break;
          if (e.closed) if (Gifted* q = gift(doer)) { q->strain = clampf(q->strain + 14, 0, 100); ++q->wonders; }
          if (!open) break;
          sway(t, small * (harm ? -7.0f : g == Gift::Mend ? 1.3f : g == Gift::Weather ? 1.0f : 0.4f)); stoke(t, doer, harm ? 34 : w.temper[ix(t)] < 0 ? 5 - w.temper[ix(t)] * 0.09f : 1.5f);
          if (Gifted* q = gift(doer)) if (q->renown != Renown::Known) q->renown = q->renown == Renown::Hidden ? Renown::Whispered : Renown::Known;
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
      const Rel* k = c.findRel(says, p.id); float s = heat(t, soul) - (k ? k->affection * 0.35f + k->trust * 0.1f : 0.0f) + (p.livesIn == t && (p.soul >> 20) != t ? 5.0f : 0.0f) + (p.trait[Sociability] < -0.4f ? 5.0f : 0.0f) + rng.range(0, 14); if (const Gifted* g = w.find(soul)) s += g->renown == Renown::Known ? 10.0f : g->renown == Renown::Whispered ? 6.0f : 0.0f; if (s > worst) { worst = s; whom = soul; } }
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
    for (size_t i = 0; i < w.gifted.size(); ++i) { int t = 0; if (person(w.gifted[i].soul, t)) { w.gifted[i].strain = std::max(0.0f, w.gifted[i].strain - 9); continue; } w.gifted.erase(w.gifted.begin() + static_cast<std::ptrdiff_t>(i--)); }
    for (size_t i = 0; i < w.exiles.size(); ++i) { const Exile& x = w.exiles[i]; int t = 0; const bool gone = x.soul != kPlayerSoul && !person(x.soul, t); if (gone) { w.exiles.erase(w.exiles.begin() + static_cast<std::ptrdiff_t>(i--)); continue; } if (today() >= x.until || needed(x) || (x.soul != kPlayerSoul && today() - x.since > 30 && w.temper[ix(x.town)] > 20 && rng.chance(0.03f))) { comeBack(i); --i; } }
    for (int t = 0; t < r.size(); ++t) {
      weigh(t); Town& c = r.at(t); w.temper[ix(t)] += (base(t) - w.temper[ix(t)]) * 0.004f; w.fear[ix(t)] += (12 - w.fear[ix(t)]) * 0.03f;
      if (dateOf(r.now_).weekday == kRestDay) bless(t);
      if (rng.chance(clampf(w.fear[ix(t)] * 0.00045f - w.temper[ix(t)] * 0.00015f, 0, 0.05f))) lookForSomeone(t);
      for (size_t i = 0; i < w.hexes.size(); ++i) if (w.hexes[i].town == t) { Person& p = c.P(w.hexes[i].who); if (!p.alive || today() >= w.hexes[i].until) { w.hexes.erase(w.hexes.begin() + static_cast<std::ptrdiff_t>(i--)); continue; } p.joy = clampf(p.joy - 9, 0, 100); if (p.illness < 0.42f) p.illness += 0.05f; if (p.household >= 0 && !p.player) c.houseOf(p).coin *= 0.985f; }
    }
    for (size_t i = 0; i < w.charges.size(); ++i) if (today() >= w.charges[i].due) { judge(i); --i; }
    for (size_t i = 0; i < w.gifted.size(); ++i) { int t = 0; if (Person* p = person(w.gifted[i].soul, t)) work(t, w.gifted[i], *p); }
    for (size_t i = 0; i < w.dread.size(); ++i) { w.dread[i].heat = w.dread[i].heat * 0.985f - 0.05f; if (w.dread[i].heat < 1) w.dread.erase(w.dread.begin() + static_cast<std::ptrdiff_t>(i--)); }
    if (static_cast<int>(w.gifted.size()) < wanted() && rng.chance(0.03f)) { const int t = rng.below(r.size()); Town& c = r.at(t); const Id i = chosen(c); if (i >= 0) { const Gift g = rarest(); const float power = rng.range(8, 30); wakeIn(c, c.P(i), g, power); w.gifted.back().renown = Renown::Hidden; } }
    w.strain = std::max(0.0f, w.strain - 14);
  }
  void hourly() {
    const int hour = static_cast<int>(r.now_ % kDay) / 60; if (hour == 10) morning(); if (hour == 1) night();
    for (Gifted& g : w.gifted) if (g.gift == Gift::Fire && g.strain < 50) { int t = 0; Person* p = person(g.soul, t); if (!p || !p->inTown || r.at(t).fires_ == 0) continue; Town& c = r.at(t); for (Place& pl : c.places_) if (pl.fire > 0.1f && rng.chance(0.35f)) { pl.fire = 0.05f; const bool open = g.renown == Renown::Known || p->trait[Courage] > 0.1f; wonder(t, p->id, None, open ? pl.id : p->act.place, g.gift, false, open); ++g.wonders; spend(g, *p, 45); break; } }
  }
};

// ---------------------------------------------------------------- the region's side of it

void Region::wakeMagic() { magic_ = std::make_unique<Magic>(); magic_->dice = rng_.s ^ 0x4d414749ULL; for (auto& t : towns_) t->magic_ = magic_.get(); Weave(*this).begin(); }
void Region::enchantment() { if (magic_ && !magic_->temper.empty()) Weave(*this).hourly(); }

DeedResult Region::learnFrom(Id teacher) {
  sync(); Magic& w = *magic_; if (player_ < 0) return {false, ""};
  Town& c = at(player_); const DeedResult near = c.approach(teacher); if (!near.ok) return near;
  const Person& p = c.P(teacher); if (c.asleep(p)) return {false, p.given + " is asleep."};
  const Rel* k = c.findRel(teacher, c.player_); const float like = k ? k->affection * 0.6f + k->trust * 0.6f : 0.0f; const Gifted* g = w.find(p.soul);
  if (!g || (g->renown == Renown::Hidden && like < 45)) return {false, p.given + " looks at you as if you had asked for the moon. \"I wouldn't know anything about that.\""};
  if (like < 32) return {false, "\"It isn't a trick,\" says " + p.given + ". \"I'd have to know you a good deal better.\""};
  if (w.lesson > c.today() - 3) return {false, "\"Not again so soon,\" says " + p.given + ". \"Let it settle.\""};
  const int i = static_cast<int>(g->gift); if (w.known[i] >= g->power) return {false, "\"You've had all I know,\" says " + p.given + ". They seem almost sorry."};
  return lesson(p.soul, p.given, "You sit with " + p.given + " until it gets dark. ");
}
DeedResult Region::lesson(int32_t soul, const std::string& given, const std::string& scene) {
  Magic& w = *magic_; const Gifted* g = w.find(soul); if (!g) return {false, ""}; const Gift what = g->gift; const int i = static_cast<int>(what); const bool first = w.known[i] <= 0; w.known[i] = std::min(std::max(w.known[i], g->power), first ? 12.0f : w.known[i] + 5); w.lesson = town(player_).today();
  static const char* const how[] = {"Nothing happens for hours. Then a cut on your hand closes while you are looking at it.", "They ask what is in the box. You say a blue button. You have never seen the box before.", "They tell you to stop asking and start listening. A drop falls on the table, indoors.",
    "They put out the lamp and wait. After a while there are three of you in the room.", "They show you how it is done, and then what it did to them. They want you to look at that for longer.", "They hold a candle and tell you to be calm at it. On the ninth try it lights."};
  advance(240); return {true, scene + (first ? std::string(how[i]) : "It comes more easily than last time, and costs a little less.") + (first ? " You have the beginnings of " + std::string(giftName(what)) + "." : " " + given + " nods.")};
}
int Region::hermitMinutes(int exile) const { const Magic& w = *magic_; if (player_ < 0 || exile < 0 || exile >= static_cast<int>(w.exiles.size()) || w.exiles[ix(exile)].mark < 0) return -1; return delveWalk(player_, w.exiles[ix(exile)].mark); }
DeedResult Region::visitHermit(int exile, bool learn) {
  sync(); Magic& w = *magic_; const int mins = hermitMinutes(exile); if (mins < 0) return {false, "Nobody lives there."};
  if (outside_) return {false, "Set out from a town."};
  if (depths_->inside >= 0) return {false, "Not from in here."};
  if (wilds_->facing >= 0) return {false, facingText()};
  if (mins > 720) return {false, "That is more than a day's walk. Get closer first."};
  const Exile x = w.exiles[ix(exile)]; Town& from = at(x.town); const Id who = from.localOf(x.soul); if (who < 0) return {false, "Nobody lives there."}; const std::string given = from.P(who).given, place = history_->marks[ix(x.mark)].name; const Id self = meetPlayer(x.town);
  Town& c = at(player_); const Id me = c.player_; if (c.P(me).injury > 0.6f) return {false, "You are too badly hurt to go anywhere."};
  leaveTown(); advance(mins); Rel& k = from.rel(who, self); DeedResult out; const Gifted* g = w.find(x.soul); bool still = w.exile(x.soul) != nullptr;
  if (!still) out = {false, "The fire at " + place + " is cold and " + given + " has gone. They may have been let home."};
  else {
    const bool first = k.familiarity < 1; Household& mine = c.houseOf(c.P(me)); std::string gave; for (Good f : {Good::Bread, Good::Meat, Good::Fish, Good::Vegetables}) if (gave.empty() && mine.pantry[static_cast<int>(f)] >= 1) { mine.pantry[static_cast<int>(f)] -= 1; gave = " You share what food you brought."; }
    k.affection = clampf(k.affection + (gave.empty() ? 9.0f : 16.0f), -100, 100); k.trust = clampf(k.trust + 10, -100, 100); k.familiarity = clampf(k.familiarity + 15, 0, 100); k.lastMetDay = from.today();
    const std::string meet = first ? given + " watches you come the whole way up, holding a stick. When you don't throw anything, they put it down." + gave + " They have not talked to anyone in weeks, and it all comes out at once." : given + " has seen you from a long way off and put water on." + gave;
    if (learn && g && k.affection >= 22 && w.lesson <= from.today() - 3 && w.known[static_cast<int>(g->gift)] < g->power) out = lesson(x.soul, given, meet + " ");
    else { advance(60); out = {!learn, meet + (learn ? !g || w.known[static_cast<int>(g->gift)] >= g->power ? " There is nothing left for them to teach you." : k.affection >= 22 ? " \"Let the last lesson settle first,\" they say." : " \"Come again,\" they say, when you ask to be taught. \"Then we'll see.\"" : "")}; }
  }
  advance(mins); enterTown(player_); watchPlayer(); return out;
}

std::string Region::castRefusal(Gift g) const { const Magic& w = *magic_; if (player_ < 0 || w.known[static_cast<int>(g)] <= 0) return "You don't have that in you."; if (w.strain > 70) return "You reach for it, and there is nothing there. You need to rest."; return ""; }
DeedResult Region::cast(Gift g, int target) {
  sync(); Magic& w = *magic_; if (g >= Gift::Count) return {false, ""}; if (const std::string no = castRefusal(g); !no.empty()) return {false, no};
  Town& c = at(player_); const Id me = c.player_; float& skill = w.known[static_cast<int>(g)]; const bool inside = depths_->inside >= 0;
  if (g == Gift::Fire && inside) { depths_->light += 30 + static_cast<int>(skill); w.strain += 18; skill = std::min(100.0f, skill + 1.5f); return {true, "You hold out your hand and there is light in it. It will last a while."}; }
  if (outside_ || inside || c.P(me).away) return {false, "Not here."};
  Id to = target; const bool person = g == Gift::Mend || g == Gift::Sight || g == Gift::Curse; size_t which = 0; Id at_ = c.P(me).act.place;
  if (person) {
    if (to != me) { const DeedResult near = c.approach(to); if (!near.ok) return near; } else if (g != Gift::Mend) return {false, "Not on yourself."};
    if (g == Gift::Mend && c.P(to).illness < 0.05f && c.P(to).injury < 0.05f) return {false, (to == me ? std::string("You have") : c.P(to).given + " has") + " nothing that needs mending."};
    if (g == Gift::Curse && c.age(c.P(to)) < 16) return {false, "You think better of it."};
    at_ = c.P(me).act.place;
  } else if (g == Gift::Dead) {
    while (which < w.haunts.size() && w.haunts[which].id != target) ++which;
    if (which >= w.haunts.size() || w.haunts[which].town != player_) return {false, "Nobody answers."};
    const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(w.haunts[which].place), ""} : c.goTo(w.haunts[which].place); if (!go.ok) return go; at_ = w.haunts[which].place;
  } else if (g == Gift::Weather && c.weather_.rain > 0.5f && c.fires_ == 0) return {false, "It is already raining. You feel slightly foolish."};
  else if (g == Gift::Fire && c.fires_ == 0) return {false, "You light a candle by looking at it, and blow it out again. There is nothing burning here that needs you."};
  Weave v(*this); const bool sure = to == me; const float cost[] = {24, 26, 40, 34, 34, 38}; w.strain = std::min(100.0f, w.strain + cost[static_cast<int>(g)] * (1 - skill * 0.004f)); Person& self = c.P(me); if (w.strain > 85) v.r.harm(player_, me, 0.12f);
  const bool works = v.rng.chance(0.5f + skill * 0.006f + (w.blessed > c.today() ? 0.1f : 0.0f)); skill = std::min(100.0f, skill + (works ? 2.2f : 1.2f) * (1 - skill * 0.008f)); int eyes = 0; for (Id i : c.L(at_).occupants) eyes += i != me && i != to && c.awakeHere(c.P(i), at_);
  std::string text; auto stare = [&]() { return eyes == 0 ? std::string(" Nobody else saw.") : " " + std::to_string(eyes) + (eyes == 1 ? " other person" : " others") + " saw, and nobody says anything for a moment."; };
  if (!works) { c.advance(10); return {false, g == Gift::Mend ? "You wait for it to come. It doesn't, and you are both a little embarrassed." : g == Gift::Weather ? "One cloud. It thinks about it, and moves on." : g == Gift::Dead ? "Something is in the room. It won't speak to you tonight." : g == Gift::Curse ? "You think it as hard as you can. Nothing moves, except something behind your own ribs." : g == Gift::Fire ? "You tell the fire to stop. It is not listening." : "You see a table, a coat, a dog. Nothing that means anything."}; }
  switch (g) {
    case Gift::Mend: { Person& p = c.P(to); const bool asleep = c.asleep(p) && !sure; const float by = 0.22f + skill * 0.006f; p.illness = std::max(0.0f, p.illness - by); p.injury = std::max(0.0f, p.injury - by); for (Hex& x : w.hexes) if (x.town == player_ && x.who == to) x.until -= 12; if (sure) { text = "You put your own hand where it hurts. After a while it hurts less."; break; }
      if (asleep && eyes == 0) { text = p.given + " sleeps through it. In the morning they will think they simply got better."; break; }
      const int32_t e = v.wonder(player_, me, to, at_, g, false, eyes > 0); c.noteLife(to, e); Rel& k = c.rel(to, me); k.affection = clampf(k.affection + 18, -100, 100); k.trust = clampf(k.trust + 14, -100, 100); k.familiarity = clampf(k.familiarity + 10, 0, 100); self.health = std::max(20.0f, self.health - 3); text = "Something goes out of " + p.given + " and some of it stays in you. They look at their own hands, and then at yours." + stare(); break; }
    case Gift::Sight: text = secretOf(to); break;
    case Gift::Weather: v.rain(c, 0.8f); v.wonder(player_, me, None, at_, g, false, eyes > 0); text = "You ask. The light goes yellow, then grey, and then it is raining." + stare(); break;
    case Gift::Dead: { const Haunting x = w.haunts[which]; const Person& gone = c.P(x.who); const std::string n = gone.given; const bool told = x.by >= 0 && c.P(x.by).alive; text = n + " is sitting where they used to sit. " + (told ? "\"It was " + c.fullName(x.by) + ",\" they say. \"I thought somebody should know.\"" : "\"Nobody came,\" they say. \"I waited, and nobody came.\"") + " Then the chair is only a chair." + stare(); v.rest(which, me, eyes > 0); break; }
    case Gift::Curse: { v.curse(player_, to, kPlayerSoul, me); self.health = std::max(20.0f, self.health - 8); self.joy = clampf(self.joy - 20, 0, 100); if (eyes > 0) v.wonder(player_, me, to, at_, g, true, true); text = "You say it quietly. " + c.P(to).given + " shivers and pulls their coat closed. You feel it go through you on the way out." + stare(); break; }
    default: for (Place& pl : c.places_) if (pl.fire > 0) pl.fire = 0.05f; { const Id sq = c.findPlace(PlaceKind::Square, None); v.wonder(player_, me, None, sq, g, false, true); } text = "You tell it to stop, and it lies down like a dog. Everyone with a bucket turns round to look at you."; break;
  }
  ++w.wonders; c.advance(15); return {true, text};
}
// The thing they would least like anyone to know.
std::string Region::secretOf(Id who) const {
  const Town& c = town(player_); const Person& p = c.P(who); const std::string n = p.given; const Magic& w = *magic_;
  for (size_t i = c.events_.size(); i-- > 0;) { const Event& e = c.events_[i]; if (e.origin >= 0) continue; if (e.kind == Ev::Murdered && (e.a == who || (e.a < 0 && static_cast<Id>(e.amount) - 1 == who)) && e.b >= 0) return "You see " + n + "'s hands, and what they did to " + c.fullName(e.b) + "."; if (e.kind == Ev::Cursed && static_cast<Id>(e.amount) - 1 == who && e.b >= 0) return "You see " + n + " at night, saying " + c.fullName(e.b) + "'s name over and over."; if (e.kind == Ev::Theft && e.a == who && !e.closed) return "You see " + n + " counting " + coinText(e.amount) + " that came from " + c.L(e.place).name + "."; }
  if (const Gifted* g = w.find(p.soul)) return "It is like looking into a lamp. " + n + " has it too: " + giftName(g->gift) + ".";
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

bool Region::magicSound() const {
  const Magic& w = *magic_; const int t = size(), marks = static_cast<int>(history_->marks.size()); auto num = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; auto who = [&](int q, Id i) { return q >= 0 && q < t && i >= 0 && i < static_cast<Id>(town(q).people_.size()) && town(q).P(i).household >= 0; };
  if (w.temper.size() != ix(t) || w.fear.size() != ix(t) || w.seen.size() != ix(t) || !num(w.strain, 0, 200) || w.gifted.size() > 5000) return false;
  for (float v : w.temper) if (!num(v, -100, 100)) return false;
  for (float v : w.fear) if (!num(v, 0, 100)) return false;
  for (float v : w.known) if (!num(v, 0, 100)) return false;
  auto soul = [&](int32_t s) { if (s == kPlayerSoul) return true; if (s < 0) return false; const int q = homeOf(s); if (q < 0 || q >= t) return false; const Id i = town(q).localOf(s); return i >= 0 && who(q, i); };
  auto there = [&](int q, int32_t s) { const Id i = town(q).localOf(s); return i >= 0 && i < static_cast<Id>(town(q).people_.size()) && town(q).P(i).household >= 0; };
  for (const Gifted& g : w.gifted) if (!soul(g.soul) || g.soul == kPlayerSoul || g.gift >= Gift::Count || g.renown > Renown::Known || !num(g.power, 0, 101) || !num(g.strain, 0, 101)) return false;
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
  float v = magic_->temper[static_cast<size_t>(index_)] * 0.55f + p.trait[Openness] * 24 + p.trait[Kindness] * 14 - p.trait[Worry] * 20; if (magic_->find(p.soul)) v += 55;
  for (const Memory& m : p.memories) if (const Event* e = findEvent(m.event)) { if (e->kind == Ev::Wonder && e->b == p.id) v += static_cast<int>(e->amount) >= kHarmful ? -35.0f : 45.0f; else if (e->kind == Ev::Cursed && (e->b == p.id || m.feeling < -0.4f)) v -= 30; else if (e->kind == Ev::Laid && m.firsthand) v += 10; }
  return clampf(v, -100, 100);
}
bool Town::outcast() const { return magic_ && magic_->banned(kPlayerSoul, index_) != nullptr; }
// Somebody known for mending who lives here and is at home, or None.
Id Town::mender(const Person& p) const {
  if (!magic_ || p.player || feelsMagic(p) < -18) return None;
  for (const Gifted& g : magic_->gifted) { if (g.gift != Gift::Mend || g.renown != Renown::Known || g.soul == p.soul || g.strain > 60) continue; const Id i = localOf(g.soul); if (i < 0 || !resident(P(i)) || P(i).household < 0 || houseOf(P(i)).home < 0 || !L(houseOf(P(i)).home).usable() || !awakeHere(P(i), houseOf(P(i)).home)) continue; return i; }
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
  if (const Gifted* g = w.find(p.soul)) { if (g->renown == Renown::Known) return "You'll have heard, then. Yes. It's " + std::string(giftName(g->gift)) + ", and no, it isn't free. " + (close > 26 ? "I could show you how it starts, if you're sure." : "People are kind about it in daylight."); if (close > 38) return "Can you keep something? I can... it's " + std::string(giftName(g->gift)) + ". I've not told anybody. Don't look at me like that."; return "No. Why? Who said so?"; }
  for (const Exile& x : w.exiles) if (x.town == index_ && x.soul != kPlayerSoul && past_ && x.mark >= 0) { const Id i = localOf(x.soul); if (i < 0) continue; const std::string at = past_->marks[static_cast<size_t>(x.mark)].name; if (P(i).household == p.household) return P(i).given + " is living at " + at + ", like an animal. If you go that way, take bread. Tell them the door isn't locked."; if (s % 3 == 0) return f < -10 ? "We had one. " + fullName(i) + ". We don't any more, and I sleep better." : "We drove " + fullName(i) + " out, and I stood there and let it happen. They say there's smoke at " + at + " some nights."; }
  std::vector<const Gifted*> around; for (const Gifted& g : w.gifted) if (g.renown != Renown::Hidden) { const Id i = localOf(g.soul); if (i >= 0 && resident(P(i))) around.push_back(&g); }
  if (!around.empty() && s % 5 != 0) { const Gifted& g = *around[static_cast<size_t>((s >> 9) % around.size())]; const std::string n = fullName(localOf(g.soul)); const uint64_t v = (s >> 17) % 3;
    if (g.renown == Renown::Whispered) return f < -10 ? (v == 0 ? "Watch " + n + ". I'm not saying anything. I'm saying watch." : v == 1 ? "Things happen around " + n + ". Things that shouldn't." : "Don't eat at " + n + "'s table. That's all.") : v == 0 ? "There's talk about " + n + ". I'd rather not add to it." : v == 1 ? n + " is a bit different. Leave it there, would you?" : "Some say it's " + n + ". Some said it was my aunt, too.";
    if (g.gift == Gift::Curse) return "I'd be polite to " + n + ". Very polite.";
    static const char* const good[kGifts] = {" put a hand on my boy's chest and the cough stopped. I'll not hear a word against them.", " told me where my ring was. It was in the hen house. Don't ask me how it got there.", " can ask the sky for rain. It costs them, so we only ask when we must.", " talked to my father, after. I know what he wanted to say now. That's worth more than coin.", "", " put out a roof fire from the far side of the street. I was holding a bucket. I felt a fool."};
    static const char* const bad[kGifts] = {" takes the sickness out of people. Well, where does it go? Nobody asks that.", " looks at you and knows. I cross the road.", " brings rain. So who do we thank for the drought?", " talks to the dead. Some doors are shut for a reason.", "", " lights candles by looking at them. This town is made of wood."};
    return f > 15 ? (v ? n + good[static_cast<int>(g.gift)] : "Go and see " + n + " if you need help. It's " + giftName(g.gift) + ", real as bread. Knock first, and bring something.") : f < -15 ? (v ? n + bad[static_cast<int>(g.gift)] : n + " does it openly, in front of children. One day it'll go wrong, and then we'll see.") : v ? n + " has it. " + capital(giftName(g.gift)) + ". I keep my distance and I keep my manners." : "You'll hear two stories about " + n + ". I think they're both true.";
  }
  return f > 25 ? "My mother had a touch of it. She could tell who was at the door. We didn't talk about it outside the house." : f < -20 ? "The temple says leave it alone, and so do I. It's never once ended well." : s % 5 == 0 ? "I've never seen it done. I've met plenty of people whose cousin has." : s % 5 == 1 ? "It's mostly herbs and good guessing. Mostly." : s % 5 == 2 ? "One in a hundred has a touch of it, they say. The other ninety-nine have opinions." : s % 5 == 3 ? "It runs in families. So does lying, mind." : "If I had it I'd keep it quiet. Wouldn't you?";
}

}  // namespace hz
